// SPDX-License-Identifier: Apache-2.0
import {create} from './sound.mjs';
export default function init(voice,dict,license,size){
 const $=id=>document.getElementById(id),field=$('original'),kana=$('reading'),wave=$('wave'),play=$('play'),save=$('save'),msg=$('message'),time=$('time'),speed=$('speed'),pitch=$('pitch'),reset=$('auto'),tones=[...document.querySelectorAll('.tone button')],warn=$('warning');
 const engine=create(voice,dict),rate=24000;
 let x,ctx,source,start,req,delay,auto,missing,mode=2,version=0,peaks=[];
 $('weight').textContent=size.toLocaleString('en-US')+' B · オフライン';
 $('credit').textContent=license;
 function view(){
   play.innerHTML='<svg viewBox="0 0 24 24" fill="currentColor"><path d="'+(source?'M5 5H19V19H5Z':'M6 3L21 12 6 21Z')+'"/></svg>'+(source?'停止':'再生');
   msg.textContent=source?'再生中':x?'24 kHz ・ モノラル':'日本語を入力してください';
   play.disabled=save.disabled=!x;
   draw();
 }
 function draw(){
   const w=wave.clientWidth,h=wave.clientHeight;
   if(!w)return;
   wave.width=2*w;wave.height=2*h;
   const g=wave.getContext('2d');g.scale(2,2);
   const pos=source?Math.min(1,(ctx.currentTime-start)*rate/x.length):0;
   const n=Math.floor(w/4);
   if(x&&peaks.length!==n)peaks=Array.from({length:n},(_,i)=>{
      let v=0;
      for(let j=Math.floor(i*x.length/n);j<Math.floor((i+1)*x.length/n);j++)v=Math.max(v,Math.abs(x[j]));
      return Math.sqrt(v);
   });
   for(let i=0;i<n;i++){
     g.fillStyle=i/n<pos?'#193bb9':'#7086d9';
     let r=1+(h-4)*(peaks[i]||0)*.5;
     g.fillRect(i*w/n,h/2-r,2.4,2*r);
   }
   time.textContent=x?((source?pos*x.length/rate:0).toFixed(1)+' / '+(x.length/rate).toFixed(1)+' 秒'):'';
 }
 new ResizeObserver(draw).observe(wave);
 function stop(){
   version++;
   if(source){source.onended=null;source.stop();source.disconnect();source=null}
   cancelAnimationFrame(req);
 }
 function render(){
   const lines=kana.value.split(/(?<=[。！？?!\n])/).filter(s=>/[ぁ-ヺ]/.test(s));
   try{
     if(lines.length){
       const parts=lines.map(s=>engine.audio(s.trim(),+speed.value/100,2**(pitch.value/12),mode));
       const len=parts.reduce((n,b)=>n+b.length,0);
       if(len){
        x=new Float32Array(len);let j=0;
        for(let b of parts){x.set(b,j);j+=b.length;}
       }
     }
     view();
   }catch(e){x=null;view();msg.textContent='文を短くして試してください'}
 }
 function change(restore=false,wait=200){
   clearTimeout(delay);stop();x=null;peaks=[];
   $('counter').textContent=field.value.length+' / 240';
   if(restore){
     const absent=new Set();
     auto=field.value.replace(/\r?\n/g,'。').split(/(?<=[。！？?!])/).map(s=>{
       const y=engine.read(s,c=>absent.add(c)).replace(/クダサイ(?=[！？]?$)/,"クダサ'イ");
       return y+(!y||/[！？!?]$/.test(y)?'':'。');
     }).join('');
     missing=[...absent].join('・');
     kana.value=auto;
   }
   reset.disabled=kana.value===auto;
   $('speedValue').value=(speed.value/100).toFixed(2)+'倍';
   $('pitchValue').value=(pitch.value>0?'+':'')+pitch.value+' 半音';
   const stray=kana.value.match(/[^ぁ-ゖァ-ヺー?!！？，。、.,\s\/'_]/g);
   warn.textContent=reset.disabled&&missing?'「'+missing+'」を読み飛ばしました。原文をカナに直してください。':stray?'読みの欄はカナで入力してください。':kana.value.length>720?'文を短くしてください。':'';
   view();
   if(stray||kana.value.length>720)return;
   msg.textContent='音声を準備中…';
   delay=setTimeout(render,wait);
 }
 async function begin(at=0){
   if(!x)return;
   stop();
   try{
     ctx??=new AudioContext();
     const tag=version;
     await ctx.resume();
     if(tag!==version)return;
     const b=ctx.createBuffer(1,x.length,rate);b.copyToChannel(x,0);
     source=ctx.createBufferSource();source.buffer=b;source.connect(ctx.destination);
     start=ctx.currentTime-at*b.duration;
     source.onended=()=>{source.disconnect();source=null;cancelAnimationFrame(req);view()};
     source.start(0,at*b.duration);view();
     const move=()=>{draw();req=requestAnimationFrame(move)};move();
   }catch(e){stop();view();msg.textContent='音声を再生できませんでした'}
 }
 play.onclick=()=>{if(source){stop();view()}else begin()};
 wave.onclick=e=>begin(Math.max(0,Math.min(.99,e.offsetX/wave.clientWidth)));
 save.onclick=()=>{
   if(!x)return;
   let data=new Uint8Array(44+2*x.length),d=new DataView(data.buffer);
   const str=(i,s)=>data.set(new TextEncoder().encode(s),i),short=(i,k)=>d.setInt16(i,k,true),long=(i,k)=>d.setUint32(i,k,true);
   str(0,'RIFF');long(4,data.length-8);str(8,'WAVEfmt ');long(16,16);short(20,1);short(22,1);
   long(24,rate);long(28,2*rate);short(32,2);short(34,16);str(36,'data');long(40,2*x.length);
   x.forEach((v,i)=>short(44+i*2,Math.round(32767*Math.max(-1,Math.min(1,v)))));
   const a=document.createElement('a');a.download='読み上げ_'+('EFG'[mode])+'_'+Date.now()+'.wav';a.href=URL.createObjectURL(new Blob([data],{type:'audio/wav'}));a.click();setTimeout(()=>URL.revokeObjectURL(a.href),60000);
 };
 for(let ctl of [field,kana,speed,pitch]){
   ctl.oninput=e=>{if(!e.isComposing)change(ctl===field,ctl.type==='range'?130:240)};
   ctl.oncompositionend=()=>change(ctl===field);
 }
 tones.forEach((t,i)=>t.onclick=()=>{
   mode=i;pitch.value=0;tones.forEach((b,j)=>b.setAttribute('aria-pressed',j===i));change(false,0);
 });
 $('normal').onclick=()=>{pitch.value=0;speed.value=100;change(false,0)};
 reset.onclick=()=>change(true,0);
 const examples=[field.value,'この赤い点を、右に動かしてみましょう。','ねえ、あの雲、うさぎに見えない？','1/4を小数にすると、0.25です。','となりの客は、よく柿を食べる客だ。'];
 document.querySelectorAll('.example button').forEach((b,i)=>b.onclick=()=>{field.value=examples[i];change(true,0)});
 onpagehide=()=>{stop();view()};
 document.addEventListener('keydown',e=>{if(e.key==='Escape'){stop();view()}});
 change(true,0);
}
