# SPDX-License-Identifier: Apache-2.0
"""Build immutable integer tables. The target has no dependencies on Python or float."""
from math import log10, sin,cos,pi,sqrt,log1p,log,tanh
from pathlib import Path
def table(name,typ,items,n=14):
 rows=[str(x) for x in items]
 return 'static const '+typ+' '+name+'['+str(len(rows))+']={\n'+''.join(' '+','.join(rows[i:i+n])+',\n'for i in range(0,len(rows),n))+'};\n'
def sinc(x):return sin(pi*x)/(pi*x) if x else 1
def clamp(x):return min(1,max(0,x))
out='/* Generated offline by gen_dsp.py. */\n'
out+=table('trig','int',((round(sin(pi*i/128)*4096)<<16)|(round(cos(pi*i/128)*4096)&65535)for i in range(192)))
out+=table('win','unsigned short',(round(sin(pi*i/256)*2048)for i in range(256)))
out+=table('inv','unsigned char',(int(format(i,'08b')[::-1],2) for i in range(128)))
out+=table('powtab','unsigned short',(min(16384,round(4096*10**((i/4-80)/20)))for i in range(384)))
out+=table('sat','unsigned short',(round(31000*tanh(1.05*i/8))for i in range(25)))
out+=table('pulse_shape','short',(round(16384*sinc(i/32)*sinc(i/192))for i in range(192)))
out+=table('source','Source',('{%d,%d,%d}'%(round(12000*256/f),round(2048*6000/sqrt(5600*f)),round(1024*sqrt(f/5600)))for f in range(80,849,16)),4)
rows=[]
for k in range(1,128):
 f=k*12000/256
 v=min(43*256-1,round(43*256*log1p(f/.93/1200)/log(11)))
 n=min(19*256-1,round(19*256*log1p(f/1200)/log(11)))
 soft=4*(.75*clamp((f-1500)/2100)+.6*clamp((f-4800)/4000))
 vh=3*(min(1,f/2800)-.3)-soft
 nh=2-4*clamp((f-4400)/4000)
 theta=1.7*(f/3600)**1.55
 low=20*log10(min(1,k/4))
 rev=lambda j:int(format(j,'08b')[::-1],2)
 rows.append('{%d,%d,%d,%d,%d,%d,%d,%d,%d,%d}'%(v>>8,v&255,44+(n>>8),n&255,round(cos(theta)*1024),round(sin(theta)*1024),round((vh+low)*8),round((nh+low)*8),rev(k),rev(256-k)))
out+=table('band','Band12',rows,3)
(Path(__file__).resolve().parents[2]/'arm/m0/dsp/dsp_tables.inc').write_text('/* SPDX-License-Identifier: Apache-2.0 */\n'+out)
