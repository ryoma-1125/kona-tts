# SPDX-License-Identifier: Apache-2.0
from pathlib import Path
from math import *
root=Path(__file__).resolve().parents[2]/'arm/m0'
m=(root.parents[1]/'web'/'voice.bin').read_bytes();assert len(m)==8982
def array(n,k,v,cols=16):
 a=list(v)
 return 'static const '+k+' '+n+'['+str(len(a))+'] = {\n'+''.join(' '+','.join(map(str,a[i:i+cols]))+',\n' for i in range(0,len(a),cols))+'};\n'
off=0
s='/* Static integer representation of the same G network. Regenerate with tools/arm/weights.py. */\n'
for z,(rows,cols) in enumerate([(48,9),(48,69),(48,49),(48,49),(65,49)]):
 q=[2**((i-128)/10) for i in m[off:off+rows]]
 off+=rows
 x=int.from_bytes(m[off:off+(rows*cols*6+7)//8],'little');off+=(rows*cols*6+7)//8
 v=[(((x>>(6*i))&63)^32)-32 for i in range(rows*cols)]
 if not z:s+=array('embedding','short',[round(a*q[i//9]*1024) for i,a in enumerate(v)],9)
 else:
  s+=array(f'w{z}','signed char',v,cols)+array(f'q{z}','unsigned short',[round(a*32768) for a in q])
assert off==len(m)
s+=array('tail','unsigned short',[round(1024*(i/32)/(1+exp(i/32))) for i in range(257)])
s+=array('expPitch','unsigned short',[round(exp(i/256)*16384) for i in range(-256,257)])
s+=array('square','unsigned short',[round(exp(-i*i*.5)*1024) for i in range(5)])
s+=array('invDuration','unsigned short',[0]+[round(32768/i) for i in range(1,25)])
(root/'weights.inc').write_text('/* SPDX-License-Identifier: Apache-2.0 */\n'+s)
src=(root.parent/'m4f'/'voice.c').read_text()
code=src[src.index('enum {BOS='):src.index('/* Dequantize')]
(root/'plan.inc').write_text('/* SPDX-License-Identifier: Apache-2.0 */\n'+code)
