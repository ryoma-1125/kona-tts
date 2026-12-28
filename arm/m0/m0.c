/* SPDX-License-Identifier: Apache-2.0 */
/* 12 kHz Cortex-M0+ variant. Q10 frame network. No floating-point instructions
 * or soft-float calls. The learned parameters are the same as preset G.
 * Interface documented in voice.h, except the sample rate is 12000 Hz. */
#include "dsp/dsp.h"
#include "../m4f/kana/kana.h"
#include "../m4f/kanji/kanji.h"
typedef unsigned char Byte;
typedef unsigned int U;
typedef void (*g_sink)(const short*,int,void*);
#include "weights.inc"
#define G_MAX_PHONES 192
typedef struct {
 Byte ids[G_MAX_PHONES],pitches[G_MAX_PHONES],durations[G_MAX_PHONES];
 int phones,frames,question;
 int made,phone,within,run;
 union {
  char text[1024];
  struct {
   Dsp dsp;
   short buf[128];
   short x[2][68],spec[5][64],lf[8];
  } v;
 } u;
} Work;
#include "plan.inc"
static int limit(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
/* silu(t)=max(t,0)-|t|/(1+exp(|t|)); the residual is tiny outside [-8,8]. */
static void linear(const signed char* w,const unsigned short* scale,const short* x,short *y,int cols,int rows,int act){
  for(int k=0;k<rows;k++){
    int s=0;
    /* All input widths are multiples of four. Bias is the last code. */
    for(int j=0;j<cols;j+=4){
      s+=x[j]*w[j]+x[j+1]*w[j+1]+x[j+2]*w[j+2]+x[j+3]*w[j+3];
    }
    s+=w[cols]*1024;
    w+=cols+1;
    /* Bound before the signed product, also for unseen strings. */
    int t=(((limit(s,-6500000,6500000)+16)>>5)*scale[k]+512)>>10;
    int a=t<0?-t:t;
    if(act)t=(t>0?t:0)-(a<=8192?tail[(a+16)>>5]:0);
    y[k]=(short)limit(t,-32000,32000);
  }
}
static int cap(int i){return i<5?(1024*(2*i+1)+5)/10:1024;}
static int bell(int i){return i<5?square[i<0?-i:i]:0;}
static void predict(Work *w,int t){
    const int i=w->phone,j=w->within,n=w->phones;
    const Byte *s=w->ids,*p=w->pitches;
    int z=s[i],b=i>0?i-1:0,c=i+1<n?i+1:n-1;
    int d=w->durations[i],e=d-j-1;
    int l=cap(j),r=cap(e);
    int gates[5]={666-l/2,1024-((870*l+512)>>10),1024,1024-((870*r+512)>>10),666-r/2};
    Byte phones[5]={s[b]==1||z==1?1:s[i-2],s[b],s[i],s[c],s[c]==1||z==1?1:s[i+2]};
    short *x=w->u.v.x[0],*y=w->u.v.x[1],*m=w->u.v.spec[t%5];
    for(int q=0;q<5;q++){
        const short *v=embedding+9*phones[q];
        for(int k=0;k<9;k++)x[q*9+k]=(gates[q]*v[k]+512)>>10;
    }
    x[45]=(((2*j+1)*invDuration[d]+16)>>5)-1024;
    x[46]=limit(d-7,-6,10)*1024/6;
    x[47]=l;x[48]=r;x[49]=j<2?j*512:1024;x[50]=e<2?e*512:1024;
    x[51]=bell(j-2);x[52]=bell(e-2);x[53]=(!j)*1024;x[54]=(!e)*1024;
    x[55]=bell(j-4);x[56]=bell(e-4);x[57]=j<9?(j*1024+512)/9:1024;x[58]=e<9?(e*1024+512)/9:1024;
    x[59]=(s[b]==1)*1024;x[60]=(s[c]==1)*1024;
    x[61]=(p[i]==1)*1024;x[62]=(p[i]==2)*1024;x[63]=(p[i]==3)*1024;
    x[64]=p[b]==1?gates[1]:0;x[65]=p[b]==3?gates[1]:0;
    x[66]=p[c]==1?gates[3]:0;x[67]=p[c]==3?gates[3]:0;
    int silent=z==1&&!((s[b]!=1&&j<4)||(s[c]!=1&&e<5));
    int fade=z!=1?0:silent?-120:-3*(j<e?j:e);
    if(!silent){
     linear(w1,q1,x,y,68,48,1);
     linear(w2,q2,y,x,48,48,1);
     linear(w3,q3,x,y,48,48,1);
     linear(w4,q4,y,x,48,65,0);
     for(int k=0;k<64;k++){
        int v=k<44?4*x[k]-34*256:(7*x[k])/2-44*256;
        m[k]=(short)limit(limit(v,-90*256,k<44?2560:-3072)+fade*256,-30720,2560);
     }
    }else{for(int k=0;k<64;k++)m[k]=-30720;x[64]=0;}
    w->u.v.lf[t&7]=(short)(limit(x[64]/3,-563,614)+72-((limit(w->run,0,150)*978)>>10));
    if(z!=1)w->run++;
    if(++w->within==d){w->within=0;w->phone++;if(z==1)w->run=0;}
}
static unsigned hz(const Work *w,int frame){
    int sum=0;
    for(int j=-3;j<=3;j++)sum+=w->u.v.lf[limit(frame+j,0,w->frames-1)&7]*(4-(j<0?-j:j));
    int tailPart=limit(frame+36-w->frames,0,15);
    int v=(sum*901>>14)+(w->question?276:-108)*tailPart/15;
    return (expPitch[256+limit((v+2)>>2,-256,256)]*268u+32)>>6;
}
unsigned g_bytes(void){return sizeof(Work);}
int g_say(void *work,const char *text,g_sink sink,void *opaque){
 Work *w=work;
 if(!w||!text||!sink||((__UINTPTR_TYPE__)work&3))return -1;
#ifndef G_KANA_ONLY
 int count=kanji_read(text,w->u.text,sizeof(w->u.text));
 if(count<0)return count;
 text=w->u.text;
#endif
 int n=kana_parse(text,w->ids,w->pitches,G_MAX_PHONES);
 if(n<0)return n;
 if(n<3||w->ids[0]!=1||w->ids[n-1]!=2)return -1;
 plan(w,n);
 if(w->phones<=2)return -4;
 w->made=w->phone=w->within=w->run=0;
 dsp_init(&w->u.v.dsp);
 for(int t=0;t<w->frames;t++){
  while(w->made<=t+4&&w->made<w->frames){predict(w,w->made);w->made++;}
  dsp_block(&w->u.v.dsp,w->u.v.spec[t%5],hz(w,t),hz(w,t+1<w->frames?t+1:t),w->u.v.buf);
  sink(w->u.v.buf,128,opaque);
 }
 return 0;
}
