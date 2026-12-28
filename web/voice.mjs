// SPDX-License-Identifier: Apache-2.0
// Frozen student voice: local phone neighbourhood -> log spectral filter pair.
// The teacher is needed only for training. This module does not perform file I/O.
const names='<pad> <bos> <eos> <sp> <unk> _ ? ! a i u e o A I U E O k g s z t d n h b p m y r w f j v N cl sh ch ts ky gy hy by py my ny ry fy ty dy kw gw'.split(' ');
const {min,max,round,floor,abs,exp,sin,cos,sqrt,PI,log1p,log}=Math;
const clamp=(x,a,b)=>max(a,min(b,x)),mix=(a,b,f)=>a+(b-a)*f;
const vec=n=>new Float32Array(n);
function reader(bytes){
 let p=0,bits=bytes.length===8982?6:5;
 function matrix(r,c) {
  const rows=[];
  let k=(p+r)*8;
  for(let i=0;i<r;i++){
   const a=vec(c),step=2**((bytes[p+i]-128)/10);
   for(let j=0;j<c;j++,k+=bits){
    const q=k>>3;
    a[j]=((((bytes[q]|bytes[q+1]<<8)>>(k&7))<<(32-bits))>>(32-bits))*step;
   }
   rows.push(a);
  }
  p=(k+7)>>3;
  return rows;
 }
 const E=matrix(48,9),L=[matrix(48,69),matrix(48,49),matrix(48,49),matrix(65,49)];
 if(p!==bytes.length)throw Error('Wrong voice length');
 return {E,L};
}
function step(l,x,act){
 const a=vec(l.length),n=x.length;
 for(let j=0;j<a.length;j++){
  const w=l[j];let s=w[n];for(let i=0;i<n;i++)s+=w[i]*x[i];
  a[j]=act?s/(1+exp(-s)):s;
 }
 return a;
}
function plan(layer,opt){
 const a=[],s=layer.symbols,p=layer.pitch||[];
 const flat=!p.some(v=>v>1);let mora=0;
 const nv=x=>/^(k|ky|s|sh|t|ts|ch|h|hy|p|py|f)$/.test(x);
 let last=false;
 for(let i=0;i<s.length;i++){
  let z=s[i],b=s[i-1],c=s[i+1],j=p[i];
  if(z==='<sp>'){mora=0;continue;}
  if(names.indexOf(z)<8){
   mora=0;last=false;
   if(a.length&&a.at(-1).id!==1)a.push({id:1,p:0,d:24});
   continue;
  }
  if(names.indexOf(z)>=48)z=z[0];
  if(flat||!j)j=mora%6?mora%6>4?1:2:1;
  if(/^[aiueoIUN]$/.test(z))mora++;
  if((z==='u'||z==='i')&&nv(b)&&j!==3&&!last&&
    ((nv(c)&&!(/^(s|sh|h)$/.test(c)&&/^[iu]$/.test(s[i+2])&&nv(s[i+3])))||
      ((c==='_'||c==='<eos>')&&z==='u'&&b==='s')))z=z.toUpperCase();
  if(/^[aiueoIU]$/.test(z))last=z==='I'||z==='U';
  const id=names.indexOf(z);
  let d=2;
  if(id<18){
   d=10-(id===9||id===10)+.5*(j===3);
   if(/^[aiueo]$/.test(b))d-=1.0;
   if(/^(g|d|n)$/.test(b))d+=.5;
   if(/^(k|ch|ts|sh|f)$/.test(b))d-=.5;
   if(/^(k|s|sh|p|f|h|ch|ts|ky|hy)$/.test(c))d+=1.5;
   if(/^(n|g|w|b|m)$/.test(c))d-=1;
   if(/^(d|r)$/.test(c))d-=2;
   if(id>=13)d=9;
  }else if(z==='N'||z==='cl')d=8;
  else if(z==='y')d=3;
  a.push({id,p:j||1,d});
 }
 if(a.at(-1)?.id===1)a.pop();
 a.unshift({id:1,p:0,d:14});
 a.push({id:1,p:0,d:21});
 for(let i=1;i<a.length-1;i++){
   const {id}=a[i];
   if(a[i-1].id===1&&id>=18&&id!==35){
    const n=names[id];
    a[i].d=/^(s|sh)$/.test(n)?8:/^(ts|ch|n|ny)$/.test(n)?4:/^(j|z|m|my|h|r|f|hy|ry)$/.test(n)?3:/^(d|b|p)$/.test(n)?1:2;
   }
   if((id<18&&id>7)||id===35){
    if(a[i+1].id===1)a[i].d=id===35?13:id>12?10:([9,10].includes(id)?16:20);
    if(a[i-1].id===1)a[i].d=max(12,a[i].d);
    a[i].d=max(5,round(a[i].d*(opt.len||.97)));
   }
 }
 return a;
}
function predict(layer,bytes,opt){
 const {E,L}=reader(bytes),a=plan(layer,opt),out=[],x=vec(68);
 let seen=0;
 for(let i=0;i<a.length;i++){
  const {id,p,d}=a[i],b=a[i-1]||a[0],c=a[i+1]||a.at(-1);
  const phones=[b.id===1||id===1?1:a[i-2].id,b.id,id,c.id,c.id===1||id===1?1:a[i+2].id];
  for(let j=0;j<d;j++){
   const e=d-j-1,f=(j+.5)/d,l=min(1,(j+.5)/5),r=min(1,(e+.5)/5);
   const g=[.65-.5*l,1-.85*l,1,1-.85*r,.65-.5*r];
   let t=0;
   for(let z=0;z<5;z++)for(let k=0;k<9;k++)x[t++]=E[phones[z]][k]*g[z];
   x.set([2*f-1,clamp(d-7,-6,10)/6,l,r,min(1,j/2),min(1,e/2),
       exp(-.5*(j-2)**2),exp(-.5*(e-2)**2),j===0,e===0,
       exp(-.5*(j-4)**2),exp(-.5*(e-4)**2),min(1,(j+.5)/9),min(1,(e+.5)/9),
       b.id===1,c.id===1,p===1,p===2,p===3,(b.p===1)*g[1],(b.p===3)*g[1],(c.p===1)*g[3],(c.p===3)*g[3]],t);
   let m=x;for(let z=0;z<4;z++)m=step(L[z],m,z<3);
   const silent=id===1&&!(b.id!==1&&j<4||c.id!==1&&e<5);
   const fade=id!==1?0:silent?-120:-3*min(j,e);
   for(let z=0;z<64;z++)m[z]=clamp(z<44?m[z]*16-34:m[z]*14-44,-90,z<44?10:-12)+fade;
   const fall=clamp(seen/150,0,1);
   m[64]=clamp(m[64]/3,-.55,.6)+.07-.14*fall;
   out.push(m);if(id!==1)seen++;
  }
  if(id===1)seen=0;
 }
 const F=out.map(m=>m[64]);
 const q=layer.symbols.includes('?');
 for(let j=0;j<F.length;j++){
   let p=0;for(let i=-3;i<=3;i++)p+=F[clamp(i+j,0,F.length-1)]*(4-abs(i))/16;
   const e=F.length-j-21;
   out[j][64]=(opt.pitch||390)*exp(p*(opt.range||.86)+(q?.27:-.105)*clamp(1-e/15,0,1));
 }
 return out;
}
const N=512,H=N/2,T=128,rate=24000;
const tw=vec(N),wi=vec(N),hz=vec(H+1),rev=vec(N);
for(let i=0;i<N;i++){
 tw[i]=cos(2*PI*i/N);wi[i]=(1-tw[i])*.5;
 if(i<=H)hz[i]=log1p(i*rate/N/1200)/log(11);
 let v=0;for(let b=1;b<N;b*=2)v=v*2+!!(i&b);
 rev[i]=v;
}
function fft(a,b,sg=-1){
 for(let i=0;i<N;i++){
  const j=rev[i];if(j>i){let t=a[j];a[j]=a[i];a[i]=t;t=b[j];b[j]=b[i];b[i]=t}
 }
 for(let d=1;d<N;d*=2)for(let i=0;i<N;i+=d*2)for(let j=i,k=0;j<i+d;j++,k+=H/d){
  const c=tw[k],s=sg*tw[(k-N/4+N)%N],u=j+d,r=c*a[u]-s*b[u],m=c*b[u]+s*a[u];
  a[u]=a[j]-r;b[u]=b[j]-m;a[j]+=r;b[j]+=m;
 }
}
function render(fr,opt){
 const speed=clamp(opt.speed||1,.68,1.48),len=round(fr.length*256/speed),x=vec(len),y=vec(len),out=vec(len);
 let seed=8615487,phi=0;
 const rnd=()=>{seed^=seed<<13;seed^=seed>>>17;seed^=seed<<5;return seed/2147483648};
 for(let j=0;j<len;j++){
  const p=j*speed/256,i=min(fr.length-1,floor(p)),f=mix(fr[i][64],fr[min(i+1,fr.length-1)][64],p-i);
  phi=(phi+f/rate)%1;const m=11200/f,n=floor(m),t=PI*phi;
  x[j]=((abs(sin(t))<1e-6?n:sin((2*n+1)*t)/sin(t)*.5-.5)+(m-n)*cos((2*n+2)*t))*sqrt(2/m);
  y[j]=rnd()+rnd()+rnd();
 }
 const A=vec(N),B=vec(N),nv=opt.noise??2,bright=opt.bright??3;
 const soft=opt.soft||0,disp=opt.disp||0,warp=opt.warp||1;
 const vocalBand=vec(H+1),vGain=vec(H+1),noiseGain=vec(H+1),phaseC=vec(H+1),phaseS=vec(H+1);
 for(let j=0;j<=H;j++){
   const f=j*rate/N;
   vocalBand[j]=43*log1p(f/warp/1200)/log(11);
   const softness=soft*(.75*clamp((f-1500)/2100,0,1)+.6*clamp((f-4800)/4000,0,1));
   vGain[j]=bright*(min(1,f/2800)-.3)-softness;
   noiseGain[j]=nv-soft*clamp((f-4400)/4000,0,1);
   const ph=disp*(f/3600)**1.55;
   phaseC[j]=cos(ph);phaseS[j]=sin(ph);
 }
 for(let pos=0;pos<len;pos+=T){
  const j0=pos*speed/256,i=min(floor(j0),fr.length-1),a=fr[i],b=fr[min(i+1,fr.length-1)],blend=j0-i;
  for(let j=0;j<N;j++){
   const i=pos+j-H;
   A[j]=(x[i]||0)*wi[j];B[j]=(y[i]||0)*wi[j];
  }
  fft(A,B);
  for(let j=0;j<=H;j++){
   const idx=(N-j)%N,f=j*rate/N;
   const iq=min(43,vocalBand[j]),u=floor(iq),v=min(u+1,43),c=iq-u;
   const ir=hz[j]*19+44,w=floor(ir),z=min(w+1,63),r=ir-w;
   const vg=10**((mix(mix(a[u],b[u],blend),mix(a[v],b[v],blend),c)+vGain[j])/20);
   const ng=10**((mix(mix(a[w],b[w],blend),mix(a[z],b[z],blend),r)+noiseGain[j])/20);
   const pr=(A[j]+A[idx])*.5*vg,pi=(B[j]-B[idx])*.5*vg;
   const vr=pr*phaseC[j]-pi*phaseS[j],vi=pr*phaseS[j]+pi*phaseC[j];
   const nr=(B[j]+B[idx])*.5*ng,ni=(A[idx]-A[j])*.5*ng;
   const t=min(1,j/4);
   A[j]=A[idx]=t*(vr+nr);
   B[j]=t*(vi+ni);B[idx]=-B[j];
  }
  fft(A,B,1);
  for(let j=0;j<N;j++){
    const i=pos+j-H;if(i>=0&&i<len)out[i]+=A[j]*wi[j]/(1.5*N);
  }
 }
 let peak=.01;for(let i=0;i<len;i++){out[i]=Math.tanh((opt.saturate||1.05)*out[i]);peak=max(peak,abs(out[i]));}
 for(let i=0;i<len;i++)out[i]*=.93/peak;
 return out;
}
export function synth(layer,voiceBytes,opt={}){
 return render(predict(layer,voiceBytes,opt),opt);
}
