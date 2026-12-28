// SPDX-License-Identifier: Apache-2.0
import {board} from './machine.mjs'
let send,config;
self.onmessage=({data})=>{
 try{
  if(data.rom){
    config=[data.rom,data.small,data.ram];send=board(...config);
    return;
  }
  const result=send(data.text,progress=>postMessage({progress}));
  if(result.response==='ERR 3') result.missing=[...new Set([...data.text].filter(c=>/\p{Script=Han}/u.test(c)&&board(...config)(c,null,true).response==='ERR 3'))].join('・');
  postMessage(result,[result.pcm.buffer])
 }catch(e){postMessage({error:String(e)})}
};
