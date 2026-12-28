// New compact Japanese mora / pitch conversion for kona-tts. Adapted from the
// chibi-tts conventions and mame-tts tables. See NOTICE for upstream credits.
// SPDX-License-Identifier: Apache-2.0
// Japanese mora segmentation, pitch marks and conversion to the JA-L1-1 phone inventory.
const rows='アイウエオ カキクケコ ガギグゲゴ サ-スセソ ザ-ズゼゾ タ--テト ダ--デド ナニヌネノ ハヒ-ヘホ バビブベボ パピプペポ マミムメモ ヤ-ユ-ヨ ラリルレロ ワ ヷヸヴヹヺ -シ -ジ -ヂ -チ --ツ --ヅ --フ -ヰ-ヱヲ ァィゥェォ ャ-ュ-ョ'.split(' ');
const names=' k g s z t d n h b p m y r w v sh j j ch ts z f   y'.split(' ');
const one={ン:['N'],ッ:['cl']};
const vow='aiueo';
rows.forEach((row,i)=>[...row].forEach((k,j)=>one[k]=[names[i],vow[j]].filter(Boolean)));
export function phonemes(input){
 let text=input.normalize('NFKC').replace(/[ぁ-ゖ]/g,c=>String.fromCharCode(c.charCodeAt(0)+96)).replace(/[、。!?.,\n]/g,'_').replace(/\s+/g,'/');
 const symbols=['<bos>'],pitch=[0];
 let mark='',last;
 for(let part of text.split(/([_/])/)){
  if(part==='_'||part==='/'){if(mark!=='_')mark=part;continue}
  const list=[];let fall=0;
  for(let i=0;i<part.length;i++){
   const c=part[i];
   if(c==="'"){fall=list.length;continue}
   let m=one[c];if(c==='ー'&&last)m=[last];if(!m)continue;
   const k='ァィゥェォャュョヮ'.indexOf(part[i+1]);
   let cons=m[0];
   if(k>=0){
     if('キギニヒビピミリ'.includes(c))cons+='y';
     else if(c==='ク'||c==='グ')cons+='w';
     else if(c==='ウ')cons='w';
     else if(c==='イ')cons='y';
     else if('フテデ'.includes(c)&&k>=5)cons+='y';
     if(!vow.includes(cons)&&!['N','cl'].includes(cons)){m=[cons,'aiueoauoa'[k]];i++}
   }
   if(c==='ウ'&&last==='o'&&list.length&&/[^ノ]'?$/.test(part.slice(0,i)))m=[last];
   list.push(m);if(m[0]!=='cl')last=m.at(-1);
  }
  if(!list.length)continue;
  if(symbols.length>1){symbols.push(mark==='_'?'_':'<sp>');pitch.push(0)}
  mark='';
  list.forEach((m,j)=>{
    const p=fall===j+1?3:(!j||fall&&j>=fall)?1:2;
    for(let s of m){symbols.push(s);pitch.push(p)}
  })
 }
 if(symbols.length===1)return null;
 symbols.push(/[?？]$/.test(input)?'?':/[!！]$/.test(input)?'!':'_','<eos>');pitch.push(0,0);
 return {symbols,pitch};
}
