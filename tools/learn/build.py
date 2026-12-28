# SPDX-License-Identifier: Apache-2.0
"""Offline optional reproducibility test. Only the tmp directory is written."""
from pathlib import Path
import os,subprocess,sys,hashlib,re,tempfile
here=Path(__file__).resolve().parent
os.chdir(here);Path('tmp').mkdir(exist_ok=True)
subprocess.run(['node','code/render.mjs'],check=True)
for name,width,h,ctx,steps,seed,start in [('KonaTTS168',20,2,3,19000,385,.5),('KonaTTS',36,3,5,10500,117,.55)]:
 out=Path('tmp',name);out.mkdir(exist_ok=True)
 with (out/'learn.log').open('w') as log:
  subprocess.run([sys.executable,'code/train.py',name,str(width),'6',str(h),str(ctx),str(steps)],env=dict(os.environ,QSTART=str(start),SEED=str(seed),BITS='7777'),stdout=log,check=True)
 s=(out/'net.inc').read_text()
 pattern='[vn]' if name.endswith('168') else 'n'
 s=re.sub('static const uint16_t ex'+pattern+r'.*?;\n','',s,flags=re.S)
 s='// SPDX-License-Identifier: Apache-2.0\n'+s
 (out/'net.h').write_text(s)
 want=Path('../../arduino',name,'net.h').read_bytes()
 if s.encode()!=want: raise SystemExit(f'{name}: model mismatch; check the training environment.')
 print(name,'matches selected net.h:',s.encode()==want,'SHA-256:',hashlib.sha256(s.encode()).hexdigest(),flush=True)
