// SPDX-License-Identifier: Apache-2.0
export default function init(js,rom,info,doc){
 const $=id=>document.getElementById(id),txt=$('text'),play=$('play'),save=$('save'),wave=$('wave'),time=$('time'),msg=$('msg'),cap=info.small?95:127;
 const say=t=>msg.textContent=t,dec=s=>s.toLocaleString('en-US');
 $('model').textContent=info.small?'初代Nano · ATmega168':'Nano 3.x / UNO R3 · ATmega328P';
 $('memory').textContent='試聴版 '+dec(rom.length)+' B　・　漢字 '+(info.small?'1,050':'1,522')+'字　・　8 kHz';
 $('notice').textContent=doc;
 let w,ctx,data,source,clock,peak=[],active=0,prev,reading=false,waiting=false,okText='';
 const image=URL.createObjectURL(new Blob([js],{type:'text/javascript'}));
 const spawn=()=>{
   w?.terminate();
   w=new Worker(image);
   w.postMessage({...info,rom});
   w.onmessage=receive;
   w.onerror=()=>{fail('このブラウザで実行できませんでした')};
 };
 function draw(){
  const W=wave.width=wave.clientWidth*2,H=wave.height=wave.clientHeight*2,g=wave.getContext('2d'),n=Math.floor((W-36)/7);
  let fraction=source?Math.min(1,(ctx.currentTime-clock)*8000/data.length):0;
  if(data&&n>0&&peak.length!==n){
    peak=Array.from({length:n},(_,i)=>{
     let max=0;for(let j=Math.floor(i*data.length/n);j<(i+1)*data.length/n&&j<data.length;j++)max=Math.max(max,Math.abs(data[j]-128));
     return Math.sqrt(max/128);
    })
  }
  for(let j=0;j<n;j++){
   const t=2+(peak[j]||0)*H*.44;
   g.fillStyle=j/n<fraction?'#003d37':'#279d90';g.fillRect(j*7+18,H/2-t,4,2*t);
  }
  time.textContent=data?(fraction*data.length/8000).toFixed(1)+' / '+(data.length/8000).toFixed(1)+' 秒':'';
 }
 new ResizeObserver(draw).observe(wave);
 function stop(){
  if(source){source.onended=null;source.stop();source.disconnect();source=null}
  cancelAnimationFrame(active);
  reading=false;play.textContent=data?'再生':'合成して再生';say(okText);draw();
 }
 function fail(s){waiting=false;stop();say(s);play.disabled=false}
 function refresh(){
  if(waiting){waiting=false;spawn()}
  data=null;peak=[];save.disabled=true;
  const size=new TextEncoder().encode(txt.value.trim().replace(/[\r\n]+/g,'、')).length;
  $('count').textContent=size+' / '+cap+' B';
  play.disabled=size>cap||!txt.value.trim();
  okText=size>cap?'文を短くしてください':'改行は「、」に変換します';stop();
 }
 function speak(){
   const b=ctx.createBuffer(1,data.length,8000);b.copyToChannel(Float32Array.from(data,x=>(x-128)/128),0);
   source=ctx.createBufferSource();source.buffer=b;source.connect(ctx.destination);source.onended=stop;
   source.start();clock=ctx.currentTime;play.textContent='停止';say('再生中');
   function move(){draw();active=requestAnimationFrame(move)}move();
 }
 function receive({data:r}){
   if(r.progress!=null){say('合成中　'+(r.progress/8000).toFixed(1)+' 秒分');return}
   waiting=false;
   if(r.error){spawn();fail('合成できませんでした');return}
   if(r.response!=='OK'||!r.pcm.length){
    const no=+r.response.split(' ')[1];
    return fail(no===3?(r.missing?'「'+r.missing+'」':'未登録の文字')+'をカナに直してください':no===6?'数字や時刻の書き方を確認してください':no===10?'再生処理が追いつきませんでした':'文を短くするか、カナで試してください')
   }
   data=r.pcm;save.disabled=false;
   okText='空きRAM 最少 '+dec(r.available)+' B';
   if(reading)speak();else stop();
 }
 play.onclick=async()=>{
   if(source)return stop();
   if(waiting){waiting=false;spawn();stop();return}
   try{
    ctx??=new AudioContext();await ctx.resume();if(play.disabled||source||waiting)return;
    if(data)return speak();
    reading=waiting=true;play.textContent='中止';say('合成中…');
    w.postMessage({text:txt.value.trim().replace(/[\r\n]+/g,'、')});
   }catch{fail('音声を再生できませんでした')}
 };
 save.onclick=()=>{
  const v=new DataView(new ArrayBuffer(44+data.length*2));
  const put=(i,s)=>new Uint8Array(v.buffer).set(new TextEncoder().encode(s),i);
  put(0,'RIFF');put(8,'WAVEfmt ');put(36,'data');
  for(const [k,n] of [[4,v.byteLength-8],[16,16],[20,65537],[24,8000],[28,16000],[32,1048578],[40,v.byteLength-44]])v.setUint32(k,n,true);
  data.forEach((s,i)=>v.setInt16(44+2*i,(s-128)*256,true));
  const a=document.createElement('a');a.download='Nano-'+(info.small?'168':'328P')+'.wav';a.href=URL.createObjectURL(new Blob([v],{type:'audio/wav'}));a.click();setTimeout(()=>URL.revokeObjectURL(a.href),60000);
 };
 txt.oninput=refresh;
 const examples=[txt.value,'ただいまの時刻は7:05です。','こんにちは、初めまして。','この赤い点を、右に動かしてみましょう。'];
 document.querySelectorAll('.examples button').forEach((b,i)=>b.onclick=()=>{txt.value=examples[i];refresh()});
 spawn();refresh();
}
