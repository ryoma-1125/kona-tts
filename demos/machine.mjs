// SPDX-License-Identifier: Apache-2.0
// Virtual UART → AVR CPU timers → 8-bit duty values. One virtual board per session.
// Import only the peripherals used by the standalone build. Timer0 is disabled.
import {CPU} from 'avr8js/dist/esm/cpu/cpu.js';
import {avrInstruction} from 'avr8js/dist/esm/cpu/instruction.js';
import {AVRTimer,timer1Config,timer2Config} from 'avr8js/dist/esm/peripherals/timer.js';
import {AVRUSART,usart0Config} from 'avr8js/dist/esm/peripherals/usart.js';
export function board(rom,small,ram){
 const memory=small?1024:2048,flash=small?16384:32768;
 const bytes=new Uint8Array(flash);bytes.fill(255);bytes.set(rom);
 const cpu=new CPU(new Uint16Array(bytes.buffer),memory);
 cpu.data.fill(165,256);
 new AVRTimer(cpu,timer1Config);new AVRTimer(cpu,timer2Config);
 const uart=new AVRUSART(cpu,usart0Config,16000000);
 let probe=false,state=0,message='',response='',seq,idx,pcm,lowest=memory+255,prev,start,first,lo,hi;
 const key=timer2Config.OCRB,base=cpu.writeHooks[key];
 cpu.writeHooks[key]=(...args)=>{
   if(state===2){
     pcm.push(args[0]&255);
     if(!prev)first=cpu.cycles;
     else {lo=Math.min(lo,cpu.cycles-prev);hi=Math.max(hi,cpu.cycles-prev);}
     prev=cpu.cycles;
   }
   return base?.(...args);
 };
 function next(){
  if(idx<seq.length&&!uart.writeByte(seq[idx++]))throw Error('UART');
 }
 uart.onRxComplete=()=>{if(idx<seq.length)cpu.addClockEvent(next,1)};
 const write=()=>{cpu.addClockEvent(next,uart.cyclesPerChar+1);start=cpu.cycles;state=1;};
 uart.onByteTransmit=b=>{
  if(b!==10){message+=String.fromCharCode(b);return}
  const s=message.trim();message='';
  if(s==='READY')write();
  else if(s==='PLAY'){if(probe){response='OK';state=3}else state=2;}
  else if(s==='OK'||s.startsWith('ERR')){response=s;state=3;}
 };
 return (text,onProgress,check=false)=>{probe=check;
  seq=new TextEncoder().encode(text+'\n');
  pcm=[];idx=prev=start=first=hi=0;lo=65535;response='';
  if(state===3)write();
  let guard=cpu.cycles+420e6,step=cpu.cycles+8e6;
  while(cpu.cycles<guard&&state!==3){
    avrInstruction(cpu);cpu.tick();
    if(state&&cpu.SP<lowest)lowest=cpu.SP;
    if(cpu.cycles>=step){onProgress?.(pcm.length);step+=8e6;}
  }
  if(!response)throw Error('timeout');
  if(pcm.at(-1)===128)pcm.pop();
  return {pcm:Uint8Array.from(pcm),response,low:lo,high:hi,available:lowest+1-256-ram,delay:(first-start)/16000,cycles:cpu.cycles-start};
 };
}
