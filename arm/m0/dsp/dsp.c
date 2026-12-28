/* SPDX-License-Identifier: Apache-2.0 */
/* Integer-only source/filter synthesizer at 12 kHz, 128 samples per frame.
 * Target: 32-bit int, little-endian Cortex-M0+, arithmetic right shift.
 * All mutable state is in Dsp. No division, allocation or math library calls.
 */
#include "dsp.h"
#if __SIZEOF_INT__!=4 || __SIZEOF_SHORT__!=2
#error Require 32-bit int and 16-bit short
#endif
typedef struct { unsigned short period,peak,dc; } Source;
typedef struct { unsigned char v,vf,n,nf; short c,s; signed char vg,ng; unsigned char ip,ik; } Band12;
#include "dsp_tables.inc"

#define INLINE static inline __attribute__((always_inline))
INLINE int round1(int x){return x>>1;}
INLINE int mult1(int x){return x>>13;}
INLINE int mult(int x){return x>>12;}
/* Natural input -> bit-reversed bins. Each radix-4 layer is divided by 2. */
INLINE void dif4(int *z,int d){
    int stride=64/d;
    for(int i=0;i<512;i+=8*d){
        int *x=z+i;
        for(int j=0;j<d;j++,x+=2){
            int e=x[0]+x[4*d],g=x[0]-x[4*d],m=x[2*d]+x[6*d],u=x[2*d]-x[6*d];
            int f=x[1]+x[4*d+1],h=x[1]-x[4*d+1],n=x[2*d+1]+x[6*d+1],v=x[2*d+1]-x[6*d+1];
            x[0]=round1(e+m);x[1]=round1(f+n);
            if(d==1){
              x[2]=round1(e-m);x[3]=round1(f-n);
              x[4]=round1(g+v);x[5]=round1(h-u);
              x[6]=round1(g-v);x[7]=round1(h+u);
            }else{
              int t=j*stride;
              int a=trig[2*t],c=(short)a,s=a>>16,r=e-m,w=f-n;
              x[2*d]=mult1(c*r+s*w);x[2*d+1]=mult1(c*w-s*r);
              a=trig[t];c=(short)a;s=a>>16;r=g+v;w=h-u;
              x[4*d]=mult1(c*r+s*w);x[4*d+1]=mult1(c*w-s*r);
              a=trig[3*t];c=(short)a;s=a>>16;r=g-v;w=h+u;
              x[6*d]=mult1(c*r+s*w);x[6*d+1]=mult1(c*w-s*r);
            }
        }
    }
}
static void forward(int *z){
    dif4(z,64);dif4(z,16);dif4(z,4);dif4(z,1);
}
INLINE void dit4(int *z,int d){
    int stride=64/d;
    for(int i=0;i<256;i+=8*d){
        int *x=z+i;
        for(int j=0;j<d;j++,x+=2){
            int t=j*stride;
            int a=trig[2*t],c=(short)a,s=a>>16,r=x[2*d],n=x[2*d+1];
            int cr=mult(c*r-s*n),ci=mult(c*n+s*r);
            a=trig[t];c=(short)a;s=a>>16;r=x[4*d];n=x[4*d+1];
            int br=mult(c*r-s*n),bi=mult(c*n+s*r);
            a=trig[3*t];c=(short)a;s=a>>16;r=x[6*d];n=x[6*d+1];
            int dr=mult(c*r-s*n),di=mult(c*n+s*r);
            int e=x[0]+cr,g=x[0]-cr,f=x[1]+ci,h=x[1]-ci;
            int p=br+dr,q=bi+di,u=br-dr,v=bi-di;
            int sh=d!=1;
            x[0]=(e+p)>>sh;x[1]=(f+q)>>sh;
            x[2*d]=(g-v)>>sh;x[2*d+1]=(h+u)>>sh;
            x[4*d]=(e-p)>>sh;x[4*d+1]=(f-q)>>sh;
            x[6*d]=(g+v)>>sh;x[6*d+1]=(h-u)>>sh;
        }
    }
}
static void backward(int *z){
    z[1]=z[3]=0;
    for(int i=0;i<128;i++){
        int a=trig[inv[i]>>1],c=(short)a,s=a>>16;
        int r=z[i*4],x=z[i*4+2],n=z[i*4+1],y=z[i*4+3];
        int dr=r-x,di=n-y;
        z[i*2]=mult1((r+x)*4096-s*dr-c*di);
        z[i*2+1]=mult1((n+y)*4096+c*dr-s*di);
    }
    dit4(z,1);dit4(z,4);dit4(z,16);
    for(int i=0;i<128;i+=2){
        int a=trig[i],c=(short)a,s=a>>16,r=z[i+128]>>1,n=z[i+129]>>1;
        int xr=(c*r-s*n)>>11,xi=(c*n+s*r)>>11;
        z[i+128]=z[i]-xr;z[i+129]=z[i+1]-xi;
        z[i]+=xr;z[i+1]+=xi;
    }
}

INLINE int gain(const short *p,int f,int bias){
    int q=p[0]+(((p[1]-p[0])*f)>>8)+32*bias;
    int i=q>=-80*256?((q+80*256+32)>>6):0;
    return powtab[i>383?383:i];
}
INLINE int cap(int x){
    if(__builtin_expect((unsigned)(x+16384)>32767,0))x=x<0?-16383:16383;
    return x;
}
static void filter(int *restrict z,const short *m){
    z[0]=z[1]=z[2]=z[3]=0;
    for(const Band12 *t=band;t!=band+127;t++){
        int *p=z+2*t->ip,*k=z+2*t->ik;
        int vg=gain(m+t->v,t->vf,t->vg),ng=gain(m+t->n,t->nf,t->ng);
        int pr=(((p[0]+k[0])>>3)*vg)>>10;
        int pi=(((p[1]-k[1])>>3)*vg)>>10;
        int nr=(((p[1]+k[1])>>3)*ng)>>10;
        int ni=(((k[0]-p[0])>>3)*ng)>>10;
        int x=cap(((t->c*pr-t->s*pi)>>10)+nr);
        int y=cap(((t->s*pr+t->c*pi)>>10)+ni);
        p[0]=k[0]=x;p[1]=y;k[1]=-y;
    }
}
/* A continuous phase places symmetric band-limited impulses at pitch periods.
   For each frame, adjacent table rows interpolate the period, pulse height and DC. */
INLINE unsigned clamp_hz(unsigned v){return v<80*256?80*256:v>=848*256?848*256-1:v;}
INLINE int lerp(int a,int b,int q){return a+(((b-a)*q+2048)>>12);}
static void excite(Dsp *d,unsigned h0,unsigned h1){
    h0=clamp_hz(h0);h1=clamp_hz(h1);
    int hz=(int)((h0+h1)/2);
    int delta=((int)h1-(int)h0)*1398>>7;
    unsigned inc=h0*1398u+((h0*3321u)>>15),phase=d->phase,rng=d->rng;
    const Source *p=source+((hz>>12)-5);
    int f=hz&4095;
    int period=lerp(p[0].period,p[1].period,f);
    int peak=lerp(p[0].peak,p[1].peak,f);
    int dc=lerp(p[0].dc,p[1].dc,f);
    for(int i=0;i<128;i++){
        phase+=inc;inc+=delta;
        unsigned dist=(phase>>31)?(0u-phase):phase;
        unsigned t=(((dist>>16)*period)+(1u<<18))>>19;
        int v=(t<192?(peak*pulse_shape[t]+8192)>>14:0)-dc;
        rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
        int n=((int)(rng&255)+(int)((rng>>8)&255)+(int)((rng>>16)&255)-382)*11;
        d->z[2*i]=(d->pulse[i]*win[i]+1024)>>11;
        d->z[2*i+1]=(d->noise[i]*win[i]+1024)>>11;
        d->z[2*i+256]=(v*win[i+128]+1024)>>11;
        d->z[2*i+257]=(n*win[i+128]+1024)>>11;
        d->pulse[i]=(short)v;d->noise[i]=(short)n;
    }
    d->phase=phase;d->rng=rng;
}
INLINE short compress(int x){
    int mag=x<0?-x:x;
    int i=mag>>9;
    int y=i>=24?sat[24]:sat[i]+(((sat[i+1]-sat[i])*(mag&511)+256)>>9);
    return (short)(x<0?-y:y);
}
INLINE int windowed(int x,int w){return (x*w+1024)>>11;}
static void produce(Dsp *d,short *pcm){
    for(int i=0;i<128;i++){
        pcm[i]=compress(d->overlap[i]+windowed(d->z[i],win[i]));
        d->overlap[i]=windowed(d->z[i+128],win[i+128]);
    }
}
void dsp_init(Dsp *d){
    d->phase=0;d->rng=8615487;
    for(int i=0;i<128;i++){d->pulse[i]=0;d->noise[i]=0;d->overlap[i]=0;}
}
void dsp_block(Dsp *d,const short *spectrum,unsigned hz0,unsigned hz1,short *pcm){
    excite(d,hz0,hz1);
    forward(d->z);
    filter(d->z,spectrum);
    backward(d->z);
    produce(d,pcm);
}
