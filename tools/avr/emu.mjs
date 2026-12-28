// SPDX-License-Identifier: Apache-2.0
// AVR simulator for raw code and PWM tests. No serial device access.
import avr from 'avr8js';
import {writeFileSync as save} from 'node:fs';
import {execFileSync} from 'node:child_process';
import {pathToFileURL} from 'node:url';
import {resolve} from 'node:path';
const {CPU,AVRTimer,AVRIOPort,AVRUSART,timer0Config,timer1Config,timer2Config,portBConfig,portDConfig,usart0Config,avrInstruction}=avr;
const hz=16000000,sr=8000;
const isr=timer1Config.compAInterrupt;
export function wav(samples) {
 const a=Buffer.alloc(44+samples.length*2);
 const u16=(p,v)=>a.writeUInt16LE(v,p),u32=(p,v)=>a.writeUInt32LE(v,p);
 a.write('RIFF');u32(4,a.length-8);a.write('WAVEfmt ',8);u32(16,16);u16(20,1);u16(22,1);
 u32(24,sr);u32(28,sr*2);u16(32,2);u16(34,16);a.write('data',36);u32(40,a.length-44);
 for(let i=0;i<samples.length;i++)a.writeInt16LE((samples[i]-128)*256,44+i*2);
 return a;
}
export function firmware(elf,flash=32768){
 const symbols=execFileSync('avr-nm',['--defined-only','-n',elf],{encoding:'utf8'});
 const syms=Object.fromEntries([...symbols.matchAll(/^([0-9a-f]+) (\w) (\S+)$/gmi)].map(([,a,,n])=>[n,parseInt(a,16)]));
 const bytes=execFileSync('avr-objcopy',['-O','binary','-R','.eeprom',elf,'/dev/stdout'],{maxBuffer:65536});
 if(!bytes.length||bytes.length>flash)throw Error('Flash size '+bytes.length);
 const program=new Uint16Array(flash/2);program.fill(65535);new Uint8Array(program.buffer).set(bytes);
 return {program,syms,flash:bytes.length,ram:(syms._end??syms.__bss_end??0x800100)-0x800100};
}
export function run(elf,{limit=500000000,text=null,mode='probe',phones=null,small=false}={}){
 const mem=small?1024:2048;
 const fw=firmware(elf,small?16384:32768);
 const cpu=new CPU(fw.program,mem);
 const main=fw.syms.main>>1;
 const portD=new AVRIOPort(cpu,portDConfig),portB=new AVRIOPort(cpu,portBConfig);
 let d3Rises=0,d3Start=0,d3End=0;
 portD.addListener((v,old)=>{if(stage===1&&(v&8)&&!(old&8)){if(!d3Rises)d3Start=cpu.cycles;d3End=cpu.cycles;d3Rises++;}});
 const t0=new AVRTimer(cpu,timer0Config);
 const t1=new AVRTimer(cpu,timer1Config);
 const t2=new AVRTimer(cpu,timer2Config);
 const uart=new AVRUSART(cpu,usart0Config,hz);
 const buffer=Buffer.from(text===null?'':text+'\n'),samples=[],times=[];
 let serial='',minSp=mem+255,maxPc=0,started=false,stage=0,end=0,at=0,readStart=0,readEnd=0;
 let sent=false,line='';
 const hook=cpu.writeHooks[timer2Config.OCRB];
 cpu.writeHooks[timer2Config.OCRB]=(...args)=>{
   if(mode==='probe'||stage===1){samples.push(args[0]&255);times.push(cpu.cycles)}
   return hook?.(...args);
 };
 cpu.writeHooks[0x3e]=v=>{
   if(mode!=='probe')return false;
   if(v===1)stage=1,readEnd=cpu.cycles;
   if(v===2)end=cpu.cycles;
   return false;
 };
 function next(){
  if(at<buffer.length&&!uart.writeByte(buffer[at++]))throw Error('UART was not ready');
 }
 uart.onRxComplete=()=>{if(at<buffer.length)cpu.addClockEvent(next,1)};
 uart.onByteTransmit=b=>{
  serial+=String.fromCharCode(b);
  if(b===10){
   const s=line.trim();line='';
   if(s==='READY'&&!sent){
     sent=true;cpu.addClockEvent(next,uart.cyclesPerChar+1);readStart=cpu.cycles;
   }else if(s.startsWith('PLAY')){
     stage=1;readEnd=cpu.cycles;
   }else if(s.startsWith('OK')||s.startsWith('ERR')){end=cpu.cycles;}
  }else line+=String.fromCharCode(b);
 };
 cpu.data.fill(0xa5,256);
 if(phones){
  if(!fw.syms.raw_input||phones.length<1||phones.length>160)throw Error('Expected 1..160 phones and raw_input test harness.');
  cpu.data.set([phones.length,...phones],fw.syms.raw_input-0x800000);
 }
 let timings=[];
 while(cpu.cycles<limit&&!end){
   if(!started&&cpu.pc===main)started=true;
   if(started){
    const p=cpu.SP;
    if(p<minSp)minSp=p;
    if(cpu.pc===isr)timings.push(cpu.cycles);
   }
   if(cpu.pc>maxPc)maxPc=cpu.pc;
   avrInstruction(cpu);
   cpu.tick();
 }
 if(!end)throw Error('Cycle limit at '+cpu.cycles+' UART '+JSON.stringify(serial)+' samples='+samples.length+' SP='+cpu.SP);
 if(mode==='uart'&&samples.at(-1)===128){samples.pop();times.pop();}
 const dif=times.slice(1).map((v,i)=>v-times[i]);
 const duration=samples.length/sr;
 return {samples,times,cpu,fw,report:{
   model:small?"ATmega168":"ATmega328P",flash:fw.flash,staticRAM:fw.ram,minSP:minSp,peakStack:mem+255-minSp,freeSRAM:minSp+1-256-fw.ram,cycles:end,samples:samples.length,duration,msToFirst:times.length?(times[0]-readStart)/16000:null,
   cyclesPerAudioSecond:duration?(end-readEnd)/duration:null,
   d3Rises,d3Hz:d3Rises>1?hz*(d3Rises-1)/(d3End-d3Start):null,
   timerIntervals:timings.length>1?(timings.at(-1)-timings[0])/(timings.length-1):null,
   meanSampleCycles:dif.length?(times.at(-1)-times[0])/dif.length:null,
   minSampleCycles:dif.length?dif.reduce((x,y)=>Math.min(x,y)):null,maxSampleCycles:dif.length?dif.reduce((x,y)=>Math.max(x,y)):null,
   serial:serial.trim(),maxPc,baud:uart.baudRate
 }};
}
if(import.meta.url===pathToFileURL(resolve(process.argv[1]||'.')).href){
 const [path,out,text]=process.argv.slice(2);
 const {samples,report}=run(path,{mode:text===undefined?'probe':'uart',text:text??null,small:process.env.MCU==='atmega168'});
 if(out&&samples.length)save(out,wav(samples));
 console.log(JSON.stringify(report,null,2));
}
