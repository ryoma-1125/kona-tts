# SPDX-License-Identifier: Apache-2.0
"""Train an 8-bit student directly from the in-house G spectrum targets."""
import os
os.environ.update(OMP_NUM_THREADS='1',OPENBLAS_NUM_THREADS='1',VECLIB_MAXIMUM_THREADS='1')
import sys,math,random,json,time
from pathlib import Path
import numpy as np
import torch
import torch.nn as nn
import torch.nn.functional as F
torch.set_num_threads(1);torch.set_num_interop_threads(1)
torch.manual_seed(int(os.getenv("SEED",117)));np.random.seed(117)
root=Path(__file__).resolve().parents[1];tmp=root/'tmp';tag=sys.argv[1]
W,E,H,CTX,STEPS=map(int,sys.argv[2:7])
dest=tmp/tag;dest.mkdir(exist_ok=True)
N=32;M=16
VV=N//2;NN=M//2;DIM=VV+NN+1
def interp(x,off,num,idx):
 i=np.floor(idx).astype(int).clip(0,num-1);j=(i+1).clip(0,num-1)
 return x[:,off+i]*(1-(idx-i))+x[:,off+j]*(idx-i)
def target(x,n,harm):
 # Half-bin samples, applying G's tilt and high frequency rolloff.
 f=(np.arange(n//2)+.5)*8000/n
 if harm:
  return interp(x,16,44,43*np.log1p(f/(.93*1200))/np.log(11))+3*(np.minimum(f/2800,1)-.3)-3*np.clip((f-1500)/2100,0,1)
 r=interp(x,60,20,19*np.log1p(f/1200)/np.log(11))+2
 # Gently fold a small amount of the >4 kHz sibilant energy into the last band.
 r[:,-2:]=np.maximum(r[:,-2:],np.max(x[:,75:80],axis=1)[:,None]+np.array([-10,-5]))
 return r
def embeddata(x):
 ids=x[:,4:9].astype('i8');pos=x[:,2];d=x[:,3];e=d-1-pos
 l=np.minimum(1,(pos+.5)/5);r=np.minimum(1,(e+.5)/5)
 gates=np.stack([.65-.5*l,1-.85*l,np.ones_like(l),1-.85*r,.65-.5*r],1)
 # Shared fixed-point features, no float evaluation on the device.
 t=[2*(pos+.5)/d-1,np.clip((d-7)/10,-1,1),l,r,np.minimum(1,pos/2),np.minimum(1,e/2),
     pos==0,e==0,pos==1,e==1,(pos==2),(e==2),
     (ids[:,1]==1),(ids[:,3]==1),(x[:,10]==1),(x[:,10]==2),(x[:,10]==3),
     (x[:,9]==1)*gates[:,1],(x[:,9]==3)*gates[:,1],(x[:,11]==1)*gates[:,3],(x[:,11]==3)*gates[:,3]]
 if CTX==3:ids=ids[:,1:4];gates=gates[:,1:4]
 a=target(x,N,True);b=target(x,M,False)
 # 1 unit = 40 dB, unvoiced offset centered at -48 dB. F0 as a centered linear value.
 t1=np.concatenate([(a.clip(-72,8)+32)/40,(b.clip(-84,-4)+44)/40,((x[:,15:16]-270)/162).clip(-1,1)],1)
 # Increased weight on formants and the release of consonants.
 wt=np.concatenate([.20+1.3/(1+np.exp(-(a+32)/7)),.18+2/(1+np.exp(-(b+42)/6)),np.where(a.max(1)>-30,.35,.018)[:,None]],1)
 wt*=(1.+.24*((x[:,6]>=18)&(x[:,6]!=35))+.12*(pos<2))[:,None]
 X=np.round(np.stack(t,1)*96)
 return [torch.tensor(ids,dtype=torch.long),torch.tensor(np.rint(gates*96),dtype=torch.float32),torch.tensor(X,dtype=torch.float32),torch.tensor(t1,dtype=torch.float32),torch.tensor(wt,dtype=torch.float32)]
data=np.fromfile(tmp/'training.f32','<f4').reshape(-1,80)
ids=np.where((data[:,6]!=1)|((data[:,2]<4)|(data[:,3]-data[:,2]<5)))[0]
data=data[ids]
tr=torch.tensor(np.where((data[:,0]%17)!=4)[0]);va=torch.tensor(np.where((data[:,0]%17)==4)[0])
A,B,X,T,WT=embeddata(data)
features=X.shape[1];dims=[features+E*CTX]+[W]*H+[DIM]
Q=96
qbits=[int(c) for c in os.getenv('BITS','7'*(H+1))]
def fake(x,s,low,high):
 tls=(x*s).round().clamp(low,high)/s
 return x+(tls-x).detach()
class MLP(nn.Module):
 def __init__(self):
  super().__init__();self.E=nn.Embedding(48,E);nn.init.uniform_(self.E.weight,-.58,.58)
  self.m=nn.ModuleList(nn.Linear(a,b) for a,b in zip(dims,dims[1:]))
 def forward(self,i,quant=False):
  em=self.E.weight.clamp(-1,1)
  if quant:em=fake(em,Q,-96,96)
  v=F.embedding(A[i],em)*B[i,:,None]/Q
  if quant:v=fake(v,Q,-96,96)
  h=torch.cat([v.flatten(1),X[i]/Q],1)
  for j,z in enumerate(self.m):
   q=1<<qbits[j]
   w=z.weight.clamp(-127/q,127/q)
   b=z.bias
   if quant:w=fake(w,q,-127,127);b=fake(b,q*Q,-32767,32767)
   h=F.linear(h,w,b)
   if j+1<len(self.m):
    # Capped symmetric leaky rectification to retain speech detail.
    h=F.leaky_relu(h,negative_slope=.125).clamp(-1,1)
   if quant:h=fake(h,Q,-96,96)
  return h
m=MLP()
def ne(a,sz=1):return np.round(a.detach().numpy()*sz).astype('int32')
def export():
 lines=[f'#define WIDTH {W}',f'#define EMB {E}',f'#define CTX {CTX}',f'#define HIDDEN {H}',f'#define NFEAT {features}']
 def emit(name,val,t='int8_t',n=18):
  a=val.astype('i4').ravel();lines.append(f'static const {t} {name}[] V_STORE={{')
  for k in range(0,len(a),n):lines.append(','.join(map(str,a[k:k+n]))+',')
  lines.append('};')
 emit('emb',ne(m.E.weight.clamp(-1,1),Q),n=E)
 for j,z in enumerate(m.m):
  q=1<<qbits[j]
  lines.append(f'#define Q{j} {qbits[j]}')
  emit(f'w{j}',ne(z.weight,q).clip(-127,127),n=z.weight.shape[1])
  emit(f'b{j}',ne(z.bias,Q*q).clip(-32767,32767),'int16_t')
 # Fixed transform samples the rectangular bins at their centers.
 for nm,n,vo in [('tv',N,True),('tn',M,False)]:
  f=(np.arange(n//2)+.5)*8000/n
  angle=1.7*(f/3600)**1.55 if vo else 0
  w=np.cos(2*np.pi*(np.arange(n)[:,None]-n//2)*f/8000+angle)
  w*=((np.hanning(n+1)[:-1]**.32))[:,None]
  w[:,0]*=.55;w[:,-1]*=.6
  quantized=np.rint(w*127)
  if tag=='KonaTTS168':
   # Elide the zero row and store the symmetric half of the noise basis.
   assert (quantized[0]==0).all()
   if nm=='tn':
    assert np.array_equal(quantized[1:n//2],quantized[n//2+1:][::-1])
    quantized=quantized[1:n//2+1]
   else:
    quantized=quantized[1:]
  emit(nm,quantized,n=n//2)
 # Integer amplitude of the log prediction; double resolution for the audible range.
 for nm,bias in [('exv',-32),('exn',-44)]:
  db=np.arange(-96,97)*40/96+bias
  emit(nm,np.rint(10**((db-bias-40)/20)*32000),'uint16_t')
 (dest/'net.inc').write_text('\n'.join(lines)+'\n')
 torch.save(m.state_dict(),dest/'net.pth')
print('hidden dims',dims,'total',sum(p.numel() for p in m.parameters()),'frames',len(tr),flush=True)
opt=torch.optim.AdamW(m.parameters(),lr=.005,betas=(.9,.99),weight_decay=.005)
log=[];best=1e6;t0=time.time()
for j in range(STEPS):
 z=j/STEPS;quant=j>=STEPS*float(os.environ.get('QSTART','.50'))
 for g in opt.param_groups:g['lr']=.0035*min(1,(j+1)/120)*(.04+.96*(.5+.5*math.cos(z*math.pi)))
 i=tr[torch.randint(0,len(tr),(640,))]
 o=m(i,quant);e=T[i]-o
 loss=(WT[i]*((e.square()+.0025).sqrt()-.05)).mean()
 opt.zero_grad(set_to_none=True);loss.backward();opt.step()
 if j%1000==0 or j==STEPS-1:
  with torch.no_grad():
   a=m(va,True)
   mae=((T[va]-a).abs()*WT[va]).mean(0)
   val=mae.mean().item()
   print(j,round(time.time()-t0,1),round(val,5),mae[:VV].mean().item(),mae[VV:-1].mean().item(),flush=True)
   if val<best:best=val;export()
