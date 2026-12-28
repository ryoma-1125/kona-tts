// SPDX-License-Identifier: Apache-2.0
/* Serial text enters the actual Arduino AVR ELF image. Each OCR2B payload
 * byte is compared with a separately linked, unthrottled synthesis.
 * Neither the voice nor the lexicon is computed by the host. */
import {readFileSync as read,writeFileSync as write,mkdirSync}from'node:fs';
import {createHash} from 'node:crypto';
import {run,wav} from './emu.mjs';
import {strict as assert}from'node:assert';
const id=process.argv[2];
assert(['168','compact-328p','328p'].includes(id));
const small=id==='168', compact=id!=='328p', sampleId=compact?'168':'328p';
const board=small?'first':compact?'compact-old':'old',name=compact?'KonaTTS168':'KonaTTS';
const stem='build/ide/'+board+'/'+name+'.ino';
const out='build/measurements/'+id;
const sha=b=>createHash('sha256').update(b).digest('hex');
const load=f=>read(f),hex=load(stem+'.hex');
if(!small)for(const port of ['uno','nano']){
 const other=(compact?'compact-':'')+port;
 assert.deepEqual(hex,load('build/ide/'+other+'/'+name+'.ino.hex'));
}
mkdirSync(out,{recursive:true});
const labels=['気温は−3.5℃、湿度は68%です。','ただいまの時刻は7:05です。','初代ナノで日本語を読みます。','この赤い点を、右に動かしてみましょう。','こんにちは、初めまして。'];
const abbr=['sensor','clock','intro','graph','greeting'];
const names=read('web/voice.mjs','utf8').match(/const names='([^']+)'/)[1].split(' ');
const summary={tool:'AVR8js 0.21.2',architecture:small?'ATmega168':'ATmega328P',hz:16_000_000,rate:8000,hexSHA256:sha(hex),limit:small?14336:30720,rows:[],negative:[]};
for(const [i,text]of labels.entries()){
 const reader=run('build/probe-'+id+'.elf',{mode:'uart',text,small});
 assert.match(reader.report.serial,/PLAY\r\nOK$/,reader.report.serial);
 const phones=reader.samples;
 assert.equal(phones[0],1);assert.equal(phones.at(-1),2);
 assert(phones.every(v=>(v&63)<names.length));
 const raw=run('build/raw-'+id+'.elf',{phones,small});
 const timed=run(stem+'.elf',{mode:'uart',text,small});
 const a=raw.report,b=timed.report;
 console.log(id,abbr[i],b.samples,b.serial.trim().split("\n").at(-1),b.freeSRAM,b.meanSampleCycles,b.d3Hz,(a.cyclesPerAudioSecond/1e6).toFixed(3)+' Mcycles/s');
 assert.match(b.serial,/PLAY\r\nOK$/,JSON.stringify(b));
 assert(b.flash<=summary.limit&&b.freeSRAM>100);
 assert(b.samples>=(i===0?17000:8000),'Utterance unexpectedly short');
 assert(Math.abs(b.meanSampleCycles-2000)<.01);
 assert(Math.abs(b.timerIntervals-2000)<.01);
 assert(b.minSampleCycles>1950&&b.maxSampleCycles<2050);
 assert(Math.abs(b.d3Hz-62500)<125);
 assert(a.cyclesPerAudioSecond<16000000,'slower than real time');
 assert.deepEqual(Buffer.from(timed.samples),Buffer.from(raw.samples));
 let maxLag=0,low=0,peak=0,sq=0;
 for(let i=0;i<raw.times.length;i++){
  let d=raw.times[i]-raw.times[0]-i*2000;
  low=Math.min(low,d);maxLag=Math.max(maxLag,d-low);
  const v=raw.samples[i]-128;peak=Math.max(peak,Math.abs(v));sq+=v*v;
 }
 const rms=Math.sqrt(sq/b.samples);
 assert(peak>10&&rms>2);
 const outWav=wav(timed.samples),file=abbr[i]+'.wav';
 write(out+'/'+file,outWav);
 summary.rows.push({text,file,phoneIDs:phones,phonemes:phones.map(v=>names[v&63]).join(' '),rms,peak,pcmSHA256:sha(Buffer.from(timed.samples)),wavSHA256:sha(outWav),synthesisCyclesPerSecond:a.cyclesPerAudioSecond,estimatePrebuffer:Math.ceil(maxLag/2000),rawSamples:a.samples,byteExact:true,...b});
 write(out+'/run.json',JSON.stringify(summary,null,2)+'\n');
}
for(const [s,code] of [['🙂',3],['。',4],['12:99',6],['1'.repeat(compact?96:128),8],['カ'.repeat(110),8],['サカナ\0イヌ',2]]){
 const got=run(stem+'.elf',{mode:'uart',text:s,small,limit:2e6});
 assert.equal(got.report.serial.split('\r\n').at(-1),'ERR '+code);
 assert.equal(got.samples.length,0);
 summary.negative.push({s,code});
}
write(out+'/run.json',JSON.stringify(summary,null,2)+'\n');
const expected=JSON.parse(read('docs/measurements/avr-'+id+'.json','utf8'));
for (const [i,r] of summary.rows.entries()) {
 const ref=expected.rows[i];
 assert.equal(r.text,ref.text);
 assert.equal(r.wavSHA256,ref.wavSHA256,'WAV regression: '+r.file);
 assert.equal(sha(read('samples/'+sampleId+'/'+r.file)),ref.wavSHA256);
}
if (summary.hexSHA256===expected.hexSHA256) assert.deepEqual(summary,expected);
else console.warn('Different compiler output. See '+out+'/run.json for fresh measurements.');
console.log(id,'All serial, PWM, raw comparison, memory and error tests passed');
