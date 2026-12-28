// SPDX-License-Identifier: Apache-2.0
// Offline-only labels for a second student. The 8-bit firmware never runs this model.
import fs from 'node:fs';
const code=fs.readFileSync('../../web/voice.mjs','utf8');
const mod=await import('data:text/javascript;base64,'+Buffer.from(code+'\nexport{plan,predict,names}').toString('base64'));
const b=fs.readFileSync('../../web/voice.bin');
const dest='tmp/';
const opt={pitch:268,range:.88};
function frames(layer,no){
 const p=mod.plan(layer,opt),f=mod.predict(layer,b,opt);
 let input=0;const a=new Float32Array(f.length*80);
 for(let i=0;i<p.length;i++){
  const s=p[i],before=i>0?p[i-1]:p[0],after=p[Math.min(p.length-1,i+1)];
  const co=[before.id===1||s.id===1?1:p[i-2].id,before.id,s.id,after.id,after.id===1||s.id===1?1:p[i+2].id,before.p,s.p,after.p];
  for(let j=0;j<s.d;j++){
   const pos=input*80;
   a.set([no,i,j,s.d,...co,layer.symbols.includes('?'),p.length,f.length,input],pos);
   a.set(f[input].subarray(0,64),pos+16);
   a[pos+15]=f[input][64];
   input++;
  }
 }
 return [a,p];
}
const tr=fs.openSync(dest+'training.f32','w');
let seq=0;
for (const file of ['natural','train']){
 let lines=fs.readFileSync('inputs/'+file+'.txt','utf8').trim().split('\n');
 for(const line of lines){
  const arr=line.trim().split(' ').map(t=>t.split(':'));
  const layer={symbols:arr.map(([s])=>'AIUEO'.includes(s)?s.toLowerCase():s),pitch:arr.map(([,a])=>+a)};
  const [r]=frames(layer,seq++);fs.writeSync(tr,r);
 }
}
console.log('Total utterances',seq);
