// SPDX-License-Identifier: Apache-2.0
/* 8-bit acoustic network and short pulse/noise filters for ATmega168. */
#include "voice.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#define V_STORE PROGMEM
#define READ(p) pgm_read_byte(p)
#define WORD(p) pgm_read_word(p)
#else
#define V_STORE
#define READ(p) (*(const uint8_t *)(p))
#define WORD(p) (*(const uint16_t *)(p))
#endif
#ifndef MODEL
#define MODEL "net.h"
#endif
#include MODEL
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t i16;
enum{A=8,I=9,U=10,E=11,O=12,K=18,G=19,S=20,Z=21,T=22,D=23,N=24,H=25,B=26,P=27,M=28,Y=29,R=30,W=31,F=32,J=33,NN=35,CL=36,SH=37,CH=38,TS=39,KY=40,HY=42,PY=44,MY=45,NY=46};
#define ID(v) ((v)&63)
/* Phone context for vowel timing (in half frames) and devoicing.
 * Rows are indexed by the original 6-bit phone ID. The group at the left
 * of a vowel contributes -2..1, the right group contributes -4..3. */
#define EDGE(left,right,quiet) (((left)+2) | (((right)+4)<<2) | ((quiet)<<5))
static const u8 context[64] V_STORE={
 [A]=EDGE(-2,0,0),[I]=EDGE(-2,0,0),[U]=EDGE(-2,0,0),[E]=EDGE(-2,0,0),[O]=EDGE(-2,0,0),
 [0 ... 7]=EDGE(0,0,0), [13 ... 17]=EDGE(0,0,0), [Z]=EDGE(0,0,0),
 [Y]=EDGE(0,0,0), [33 ... 36]=EDGE(0,0,0), [41]=EDGE(0,0,0),
 [43]=EDGE(0,0,0), [45 ... 63]=EDGE(0,0,0),
 [K]=EDGE(-1,3,1), [G]=EDGE(1,-2,0), [S]=EDGE(0,3,1), [T]=EDGE(0,0,1),
 [D]=EDGE(1,-4,0), [N]=EDGE(1,-2,0), [H]=EDGE(0,3,1), [B]=EDGE(0,-2,0),
 [P]=EDGE(0,3,1), [M]=EDGE(0,-2,0), [R]=EDGE(0,-4,0), [W]=EDGE(0,-2,0),
 [F]=EDGE(-1,3,1), [SH]=EDGE(-1,3,1), [CH]=EDGE(-1,3,1), [TS]=EDGE(-1,3,1),
 [KY]=EDGE(0,3,1), [HY]=EDGE(0,3,1), [PY]=EDGE(0,0,1)
};
#undef EDGE
static u8 mute(u8 v){return READ(context+v)&32;}
static u8 clean(const u8 *s,u8 size,u8 *a){
 u8 n=1,prev=0;
 a[0]=1;
 for(u8 j=1;j<size;j++){
  u8 v=ID(s[j]),p=s[j]>>6,b=ID(s[j-1]),c=j+1<size?ID(s[j+1]):0;
  if(v==3)continue;
  if(v<8){
   if(n>1&&a[n-1]!=1)a[n++]=1;
   prev=0;continue;
  }
  if(v>47)v=v==48?F:v==49?T:v==50?D:v==51?K:G;
  if((v==I||v==U)&&!prev&&p!=3&&mute(b)&&(mute(c)||(v==U&&b==S&&c<8)))v+=5;
  if(v<18)prev=v>=13;
  a[n++]=(u8)(v|(p<<6));
 }
 if(a[n-1]!=1)a[n++]=1;
 return n;
}
static u8 length(u8 b,u8 a,u8 c){
 u8 v=ID(a),p=a>>6; b=ID(b);c=ID(c);
 if(v==1)return 24;
 if(v==NN)return c==1?13:b==1?12:8;
 if(v==CL)return 8;
 if(v<18){
  if(c==1)return v>=13?10:v==I||v==U?16:19;
  if(b==1)return 12;
  if(v>=13)return 9;
  u8 prior=READ(context+b),after=READ(context+c);
  u8 d=14-2*(v==I||v==U)+(p==3)+(prior&3)+((after>>2)&7);
  return d>>1;
 }
 /* First consonant of a phrase, K (18) through RY (47). */
 static const u8 onset[30] V_STORE={
  2,2,8,3,2,1,4,3,1,1,3,3,3,2,3,3,2,2,2,8,4,4,2,2,3,2,2,3,4,2
 };
 return b==1?READ(onset+(v-K)):(v==Y?3:2);
}
#ifndef NN_GAIN
#define NN_GAIN 256
#endif
#ifndef NN_HISS
#define NN_HISS 256
#endif
#ifndef NN_LEN
#define NN_LEN 100
#endif
#define MDEPTH 16
#define IND (EMB*CTX+NFEAT)
static inline __attribute__((always_inline)) int32_t dot(const s8 *w,const s8 *x,u8 l){
#ifdef __AVR__
  int32_t s;
  __asm__ volatile(
    "clr %A0\n\tclr %B0\n\tclr %C0\n\t"
    "1: lpm r18,Z+\n\tld r19,X+\n\tmuls r18,r19\n\t"
    "sbc r20,r20\n\tadd %A0,r0\n\tadc %B0,r1\n\tadc %C0,r20\n\t"
    "dec %3\n\tbrne 1b\n\t"
    "clr __zero_reg__\n\t"
    "clr %D0\n\tsbrc %C0,7\n\tcom %D0\n\t"
    : "=&r"(s),"+z"(w),"+x"(x),"+r"(l)
    : : "r18","r19","r20","r0","r1","memory","cc");
  return s;
#else
 int32_t s=0;for(u8 k=0;k<l;k++)s+=(i16)w[k]*x[k];return s;
#endif
}
static void linear(const s8 *w,const i16 *b,const s8 *x,s8 *y,u8 cols,u8 rows,u8 op){
 for(u8 i=0;i<rows;i++,w+=cols){
  int32_t r=dot(w,x,cols)+(i16)WORD(b+i);
  if(op&&r<0)r>>=3;
  /* 39 signed byte products plus a 16-bit bias fit in 16 bits after scaling. */
  i16 t=(i16)((r+64)>>7);y[i]=t< -96?-96:t>96?96:(s8)t;
 }
}
static void predict(s8 *in,s8 *y) {
 linear(w0,b0,in,y,IND,WIDTH,1);
 linear(w1,b1,y,in,WIDTH,WIDTH,1);
#if HIDDEN==3
 linear(w2,b2,in,y,WIDTH,WIDTH,1);
 linear(w3,b3,y,in,WIDTH,25,0);
#else
 linear(w2,b2,in,y,WIDTH,25,0);
 for(u8 j=0;j<25;j++)in[j]=y[j];
#endif
}
/* Precompute the rounded feature gains for the first/last five frames.
 * gain = 96 - round(0.85 * cap), scale = round(4 * gain / 3).
 * Frames after index 4 all use the final entry. */
static const u8 gains[6] V_STORE={87,71,55,39,23,14};
static const u8 scales[6] V_STORE={116,95,73,52,31,19};
static const u8 caps[6] V_STORE={10,29,48,67,86,96};
static __attribute__((noinline)) s8 *vector(s8 *x,u8 phone,u8 gain){
 const s8 *v=emb+(u16)ID(phone)*EMB;
 for(u8 k=0;k<EMB;k++)*x++=((s8)READ(v+k)*(i16)gain+64)>>7;
 return x;
}
static __attribute__((noinline)) u8 features(s8 *x,const u8 *r,u8 j,u8 d){
 u8 k=d-1-j;
 u8 b=ID(r[0])==1?1:r[-1],c=ID(r[0])==1?1:r[1];
 u8 l=j<5?j:5,h=k<5?k:5;
 u8 a=READ(caps+l),e=READ(caps+h);
 u8 left=READ(gains+l),right=READ(gains+h);
 x=vector(x,b,READ(scales+l));
 x=vector(x,*r,128);
 x=vector(x,c,READ(scales+h));
 *x++=(i16)(2*j+1)*96/d-96;
 *x++=d>=17?96:((i16)d-7)*96/10;
 *x++=a;*x++=e;*x++=j<2?j*48:96;*x++=k<2?k*48:96;
 for(u8 q=0;q<3;q++){*x++=(j==q)*96;*x++=(k==q)*96;}
 *x++=(b==1)*96;*x++=(c==1)*96;
 for(u8 q=1;q<4;q++)*x++=(*r>>6==q)*96;
 *x++=b>>6==1?left:0;*x++=b>>6==3?left:0;
 *x++=c>>6==1?right:0;*x++=c>>6==3?right:0;
 return 1;
}
static __attribute__((noinline)) i16 filter(const int8_t *w,const u16 *l,u8 n){
 int32_t s;
#ifdef __AVR__
 u8 j=n;
 __asm__ volatile(
   "clr %A0\n\tclr %B0\n\tclr %C0\n\tclr %D0\n\t"
   "1: lpm r18,Z+\n\tld r19,X+\n\tld r20,X+\n\t"
   "mulsu r18,r19\n\tsbc r21,r21\n\tadd %A0,r0\n\tadc %B0,r1\n\tadc %C0,r21\n\tadc %D0,r21\n\t"
   "muls r18,r20\n\tsbc r21,r21\n\tadd %B0,r0\n\tadc %C0,r1\n\tadc %D0,r21\n\t"
   "dec %3\n\tbrne 1b\n\tclr __zero_reg__\n\t"
   :"=&r"(s),"+z"(w),"+x"(l),"+r"(j)::"r18","r19","r20","r21","r0","r1","memory","cc");
#else
 s=0;for(u8 j=0;j<n;j++)s+=(int32_t)(s8)READ(w+j)*l[j];
#endif
 s=(s+128)>>8;
 if(n==8)return (s+32)>>6;
 return s>30000?30000:s< -30000?-30000:(i16)s;
}
static u16 amplitude(s8 x){
 static const u16 expo[16] V_STORE={32000,30643,29344,28100,26909,25768,24675,23629,22627,21668,20749,19870,19027,18221,17448,16708};
 u8 d=((u16)(96-x)*283+128)>>8;
 return WORD(expo+(d&15))>>(d>>4);
}
void voice_play(const u8 *phones,u8 count,void(*put)(u8)){
 u8 a[107];
 s8 in[IND],tmp[WIDTH<25?25:WIDTH],taps[MDEPTH]={0},hist[MDEPTH*2]={0};
 i16 pulse[32]={0},ring[32]={0};
 u16 amps[16];
 if(!phones||!put||count<3||count>104)return;
 u8 n=clean(phones,count,a);
 u16 phase=0,seed=11737,hz=268;
 u8 at=0,tail=0,third=0;
 for(u8 k=0;k<n;k++){
  u8 *r=a+k,d=!k?14:k==n-1?21:length(r[-1],*r,r[1]);
  for(u8 j=0;j<d;j++){
   u8 blank=*r==1&&j>3&&j+5<d;
   if(!blank){
    features(in,r,j,d);predict(in,tmp);
    for(u8 u=0;u<16;u++)amps[u]=amplitude(in[u]);
    /* Both transforms have a zero first row. The noise basis is symmetric. */
    for(u8 u=1;u<32;u++)pulse[u]=filter(tv+16*(u16)(u-1),amps,16)/2;
    for(u8 u=0;u<8;u++)amps[u]=amplitude(in[16+u]);
    taps[0]=0;
    for(u8 u=1;u<=8;u++){
     i16 q=filter(tn+8*(u16)(u-1),amps,8);
     s8 value=q>127?127:q< -127?-127:(s8)q;
     taps[u]=value;taps[16-u]=value;
    }
    hz=(2*hz+270+(i16)in[24]*27/16)/3;
   }
   u16 step=(hz<<3)+hz/5;
   u8 m=85;
   if(++third==3){third=0;m++;}
   for(u8 i=0;i<m;i++){
    phase+=step;
    if(!blank&&phase<step){
     for(u8 u=0;u<32;u++){
       u8 t=(at+u)&31;
       ring[t]=ring[t]+pulse[u];
     }
    }
    i16 y=ring[at];ring[at]=0;at=(at+1)&31;
    seed^=seed<<7;seed^=seed>>9;seed^=seed<<8;
    hist[tail]=hist[tail+16]=(s8)((seed>>12)-8);
    i16 acc=0;
    if(!blank){
#ifdef __AVR__
     const s8 *p=hist+tail,*f=taps;
     u8 left=16;
     __asm__ volatile(
      "clr %A0\n\tclr %B0\n\t1: ld r18,X+\n\tld r19,Z+\n\tmuls r18,r19\n\t"
      "add %A0,r0\n\tadc %B0,r1\n\tdec %3\n\tbrne 1b\n\tclr __zero_reg__"
      :"=&r"(acc),"+x"(p),"+z"(f),"+r"(left)::"r18","r19","r0","r1","memory","cc");
#else
     for(u8 h=0;h<MDEPTH;h++)acc+=(i16)taps[h]*hist[tail+h];
#endif
    }
    tail=(tail-1)&15;
    #if NN_GAIN==256 && NN_HISS==256
    int16_t sample=(int16_t)(((int32_t)y+acc)>>7);
#else
    int16_t sample=(int16_t)(((int32_t)y*NN_GAIN+(int32_t)acc*NN_HISS)>>15);
#endif
    put((u8)(sample>127?255:sample< -127?1:128+sample));
   }
  }
 }
}
