// SPDX-License-Identifier: Apache-2.0
// Three voicings share one student model. Default G was selected by listening.
import {synth} from './voice.mjs';
import {read} from './reader.mjs';
import {phonemes} from './phonemes.mjs';
const presets=[
  {pitch:390,soft:5.8,disp:1.5},
  {pitch:312,soft:3.4,warp:.958,disp:1.5},
  {pitch:268,soft:4,warp:.93,disp:1.7,range:.88}
];
export function create(voice,dict){
 return {
  read:(s,unknown)=>read(s,dict,unknown),
  audio:(s,speed=1,height=1,mode=2)=>{
   let layer=phonemes(s),p=presets[mode];
   return layer?synth(layer,voice,{...p,pitch:p.pitch*height,speed}):new Float32Array(0)
  }
 };
}
