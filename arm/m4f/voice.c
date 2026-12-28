/* SPDX-License-Identifier: Apache-2.0 */
/* Small streaming Japanese speech synthesizer. Apache-2.0.
 * G preset. Six-bit prediction, 24 kHz, 128 PCM samples per callback.
 * Input conventions follow chibi-tts JA-L1-1. See NOTICE for provenance.
 * All floating point operations are binary32. No libm/heap/speaker service.
 */
#include "voice.h"
#ifdef KONA_HOST_SQRT
#include <math.h>
#endif
#include "kana/kana.h"
#include "kanji/kanji.h"
#if __SIZEOF_INT__ != 4 || __SIZEOF_SHORT__ != 2 || __SIZEOF_FLOAT__ != 4
#error This port requires 32-bit int, IEEE-754 binary32 and 16-bit short.
#endif
typedef unsigned char Byte;
typedef unsigned int U;
typedef struct { unsigned short voiced, noise, phase; signed char vg, ng; } Band;
#include "tables.inc"

#define NFFT 512
#define HALF 256
#define HOP 128
#ifndef G_MAX_PHONES
#define G_MAX_PHONES 224
#endif
typedef struct {
    Byte ids[G_MAX_PHONES], pitches[G_MAX_PHONES], durations[G_MAX_PHONES];
    int phones, frames, question;
    int made, phone, within, run;
    U phase, random;
    float frame[6][64], lf[8];
    float x[2][68];
    /* The temporary UTF-8 reading is dead before the first FFT. */
    union { char text[1024]; float re[NFFT]; } u;
    float im[NFFT], ola[NFFT];
    short pulses[NFFT], noise[NFFT], block[HOP];
} Work;

static float bound(float x,float a,float b) {return x<a?a:x>b?b:x;}
static float mix(float a,float b,float t) {return a+(b-a)*t;}
/* Reduced polynomial on [-1/2, +1/2]. */
static float power2(float x) {
    x=bound(x,-90.f,90.f);
    int n=(int)(x+(x<0.f?-.5f:.5f));
    union { U u; float f; } s; s.u=(U)(127+n)<<23;
    float z=(x-n)*.69314718056f;
    return s.f*(1.f+z*(1.f+z*(.5f+z*(.1666666667f+z*(.0416666667f+z*(.00833333333f+z*.00138888889f))))));
}
static float ex(float x){return power2(1.44269504f*x);}
static float root(float x){
#if defined(__arm__) && defined(__ARM_FP) && (__ARM_FP & 4)
    float f; __asm__("vsqrt.f32 %0, %1":"=t"(f):"t"(x));return f;
#elif defined(KONA_HOST_SQRT)
    return sqrtf(x);
#else
    union {U u;float f;} v;v.f=x;v.u=0x5f375a86u-(v.u>>1);
    float y=v.f;
    for(int i=0;i<3;++i)y*=1.5f-.5f*x*y*y;
    return x*y;
#endif
}
static float sin32(U phase) {
    U j=phase>>23;
    return mix(sine[j],sine[(j+1)&511],(float)(phase&8388607u)*(1.f/8388608.f))*(1.f/32767.f);
}
static float noise(Work *w) {
    U x=w->random;x^=x<<13;x^=x>>17;x^=x<<5;w->random=x;
    return (float)(int)x*(1.f/2147483648.f);
}
enum {BOS=1,EOS=2,SEP=3,PAU=5,QUEST=6,A=8,I=9,U_V=10,E=11,O=12,
      K=18,G=19,S=20,Z=21,T=22,D=23,NN=24,HH=25,B=26,P=27,M=28,Y=29,R=30,W=31,F=32,J=33,
      NAS=35,CL=36,SH=37,CH=38,TS=39,KY=40,HY=42,PY=44,MY=45,NY=46};
static int voiceless(int z){
    return z==K||z==KY||z==S||z==SH||z==T||z==TS||z==CH||z==HH||z==HY||z==P||z==PY||z==F;
}
static int weak(int z){return z==I||z==U_V;}
static int vowel(int z){return z>=A&&z<=O;}
static void plan(Work *w,int count){
    Byte *s=w->ids,*p=w->pitches,*d=w->durations;
    int flat=1,mora=0,last=0,prev=1,n=1;
    w->question=0;
    for(int i=0;i<count;++i){if(p[i]>1)flat=0;if(s[i]==QUEST)w->question=1;}
    /* Compact in place. Keep the unmodified input symbol for the next step. */
    for(int i=1;i<count;i++){
        int b=prev,z=s[i],c=i+1<count?s[i+1]:0,j=p[i];prev=z;
        if(z==SEP){mora=0;continue;}
        if(z<8){
            mora=last=0;
            if(n>1&&s[n-1]!=1){s[n]=1;p[n]=0;d[n++]=24;}
            continue;
        }
        if(z>=48){static const Byte base[5]={F,T,D,K,G};z=base[z-48];}
        if(flat||!j)j=(mora%6&&mora%6<=4)?2:1;
        if(vowel(z)||z==NAS)mora++;
        int follow=(c==S||c==SH||c==HH)&&i+3<count&&weak(s[i+2])&&voiceless(s[i+3]);
        if(weak(z)&&voiceless(b)&&j!=3&&!last&&((voiceless(c)&&!follow)||((c==PAU||c==EOS)&&z==U_V&&b==S)))z+=5;
        if(z>=8&&z<18)last=z>=13;
        int twice=4;
        if(z<18){
            twice=20-2*weak(z)+(j==3)-2*vowel(b)+(b==G||b==D||b==NN);
            if(b==K||b==CH||b==TS||b==SH||b==F)twice--;
            if(c==K||c==S||c==SH||c==P||c==F||c==HH||c==CH||c==TS||c==KY||c==HY)twice+=3;
            if(c==NN||c==G||c==W||c==B||c==M)twice-=2;
            if(c==D||c==R)twice-=4;
            if(z>=13)twice=18;
        }else if(z==NAS||z==CL)twice=16;
        else if(z==Y)twice=6;
        s[n]=(Byte)z;p[n]=(Byte)j;d[n++]=(Byte)twice;
    }
    if(n>1&&s[n-1]==1)n--;
    s[0]=1;p[0]=0;d[0]=14;
    s[n]=1;p[n]=0;d[n]=21;
    int total=35;
    for(int i=1;i<n;i++){
        int z=s[i],begin=s[i-1]==1;
        if(z!=1){
            int h=d[i];
            if(z==NAS||z<18){
                if(s[i+1]==1)h=z==NAS?26:z>12?20:weak(z)?32:40;
                if(begin&&h<24)h=24;
                h=(h*97+100)/200;
                if(h<5)h=5;
            }else if(begin)h=(z==S||z==SH)?8:(z==TS||z==CH||z==NN||z==NY)?4:
                 (z==J||z==Z||z==M||z==MY||z==HH||z==R||z==F||z==HY)?3:(z==D||z==B||z==P)?1:2;
            else h/=2;
            d[i]=(Byte)h;
        }
        total+=d[i];
    }
    w->frames=total;w->phones=n+1;
}
/* Dequantize while taking the dot product: no expanded copy of the model. */
static int signed6(const Byte *p,int j) {
    int t=j*6; p+=t>>3;
    int u=(((int)p[1]<<8)|p[0])>>(t&7);
    return ((u&63)^32)-32;
}
static float scale(Byte b){return power2(((int)b-128)*.1f);}
/* Four coefficients use exactly three bytes. The next byte belongs to the
   following group, or to the row bias (the final group is never last). */
static const Byte *linear(const Byte *w,int rows,int cols,const float *x,float *y,int act){
    const Byte *a=w+rows;
    int i=0;
    for(int k=0;k<rows;k++){
        float t=0.f;
        int offset=(i*6)&7;
        const Byte *src=a+((i*6)>>3);
        for(int j=0;j<cols;j+=4,src+=3){
            U q=((U)src[0]|((U)src[1]<<8)|((U)src[2]<<16)|((U)src[3]<<24))>>offset;
            t+=((int)((q&63)^32)-32)*x[j];
            t+=((int)((q>>6 &63)^32)-32)*x[j+1];
            t+=((int)((q>>12&63)^32)-32)*x[j+2];
            t+=((int)((q>>18&63)^32)-32)*x[j+3];
        }
        i+=cols;
        t=(t+signed6(a,i++))*scale(w[k]);
        y[k]=act?t/(1.f+ex(-t)):t;
    }
    return a+((i*6+7)>>3);
}
static float edge(int x) {return bound((x+.5f)*.2f,0.f,1.f);}
static float bell(int x) {return ex(-.5f*x*x);}
static void predict(Work *w,int t){
    const int i=w->phone,j=w->within,n=w->phones;
    const Byte *s=w->ids,*p=w->pitches;
    int z=s[i],b=i>0?i-1:0,c=i+1<n?i+1:n-1;
    int d=w->durations[i],e=d-j-1;
    float l=edge(j),r=edge(e);
    float gates[5]={.65f-.5f*l,1.f-.85f*l,1.f,1.f-.85f*r,.65f-.5f*r};
    Byte phones[5]={s[b]==1||z==1?1:s[i-2],s[b],s[i],s[c],s[c]==1||z==1?1:s[i+2]};
    float *x=w->x[0],*y=w->x[1],*m=w->frame[t%6];
    for(int q=0;q<5;q++){
        int id=phones[q];float a=gates[q]*scale(weights[id]);
        for(int k=0;k<9;k++)x[q*9+k]=a*signed6(weights+48,9*id+k);
    }
    x[45]=(2*j+1.f)/d-1.f;x[46]=bound((d-7.f)/6.f,-1.f,10.f/6.f);
    x[47]=l;x[48]=r;x[49]=j<2?j*.5f:1.f;x[50]=e<2?e*.5f:1.f;
    x[51]=bell(j-2);x[52]=bell(e-2);x[53]=!j;x[54]=!e;
    x[55]=bell(j-4);x[56]=bell(e-4);
    x[57]=j<9?(j+.5f)/9.f:1.f;x[58]=e<9?(e+.5f)/9.f:1.f;
    x[59]=s[b]==1;x[60]=s[c]==1;x[61]=p[i]==1;x[62]=p[i]==2;x[63]=p[i]==3;
    x[64]=p[b]==1?gates[1]:0.f;x[65]=p[b]==3?gates[1]:0.f;
    x[66]=p[c]==1?gates[3]:0.f;x[67]=p[c]==3?gates[3]:0.f;
    const Byte *q=linear(weights+372,48,68,x,y,1);
    q=linear(q,48,48,y,x,1);q=linear(q,48,48,x,y,1);linear(q,65,48,y,x,0);
    int silent=z==1&&!((s[b]!=1&&j<4)||(s[c]!=1&&e<5));
    float fade=z!=1?0.f:silent?-120.f:-3.f*(j<e?j:e);
    for(int k=0;k<64;k++)m[k]=bound(k<44?x[k]*16.f-34.f:x[k]*14.f-44.f,-90.f,k<44?10.f:-12.f)+fade;
    w->lf[t&7]=bound(x[64]/3.f,-.55f,.6f)+.07f-.14f*bound(w->run/150.f,0.f,1.f);
    if(z!=1)w->run++;
    if(++w->within==d){w->within=0;w->phone++;if(z==1)w->run=0;}
}

static float hz(const Work *w,int frame) {
    float sum=0.f;
    for(int j=-3;j<=3;j++){
        int idx=frame+j;
        if(idx<0)idx=0;
        if(idx>=w->frames)idx=w->frames-1;
        sum+=w->lf[idx&7]*(4-(j<0?-j:j));
    }
    float end=bound(1.f-(w->frames-frame-21)/15.f,0.f,1.f);
    return 268.f*ex(.88f*sum/16.f+(w->question?.27f:-.105f)*end);
}
/* A block is generated once even though four successive windows use it. */
static void excitation(Work *w,int base){
    int q=base>>8;
    while(w->made<=q+4&&w->made<w->frames){predict(w,w->made);w->made++;}
    float a=hz(w,q),b=q+1<w->frames?hz(w,q+1):a;
    for(int j=0;j<HOP;j++){
        int t=base+j,k=t&511;
        float f=mix(a,b,(t&255)*(1.f/256.f));
        w->phase+=(U)(f*(4294967296.f/24000.f)+.5f);
        float m=11200.f/f;
        int n=(int)m;
        U angle=w->phase>>1;
        float s=sin32(angle);
        float p=(s<.00001f?n:.5f*sin32((U)(2*n+1)*angle)/s-.5f);
        p+=(m-n)*sin32((U)(2*n+2)*angle+0x40000000u);
        w->pulses[k]=(short)bound(p*root(2.f/m)*2048.f,-32767.f,32767.f);
        float y=noise(w);y+=noise(w);y+=noise(w);
        w->noise[k]=(short)(8192.f*y);
    }
}
static void fft(float *a,float *b,int sign){
    for(int i=1,j=0;i<NFFT;i++){
#if defined(__arm__) && defined(__ARM_ARCH_7EM__)
        U rev;
        __asm__("rbit %0, %1" : "=r"(rev): "r"(i));
        j=(int)(rev>>23);
#else
        int m=HALF;
        while(j&m){j^=m;m>>=1;}
        j^=m;
#endif
        if(j>i){
            float z=a[i];a[i]=a[j];a[j]=z;
            z=b[i];b[i]=b[j];b[j]=z;
        }
    }
    for(int h=1;h<NFFT;h*=2){
        int step=HALF/h;
        for(int i=0;i<NFFT;i+=h*2)for(int j=i,k=0;j<i+h;j++,k+=step){
            float c=sine[k+128]*(1.f/32767.f),s=sign*sine[k]*(1.f/32767.f);
            int u=j+h;
            float r=c*a[u]-s*b[u],m=c*b[u]+s*a[u];
            a[u]=a[j]-r;b[u]=b[j]-m;a[j]+=r;b[j]+=m;
        }
    }
}
static float window(int i){return .5f-.5f*(sine[(i+128)&511]*(1.f/32767.f));}
static float interp(float *a,float *b,int u,int cap,int blend){
    int i=u>>10;int j=i<cap?i+1:i;
    float r=a[i],s=a[j];
    if(blend){r=.5f*(r+b[i]);s=.5f*(s+b[j]);}
    return mix(r,s,(u&1023)*(1.f/1024.f));
}
static void render_frame(Work *w,int pos){
    float *a=w->u.re,*b=w->im;
    for(int j=0;j<NFFT;j++){
        int raw=pos+j-HALF,k=raw&511;
        float h=raw>=0&&raw<w->frames*256?window(j):0.f;
        a[j]=w->pulses[k]*h*(1.f/2048.f);b[j]=w->noise[k]*h*(1.f/8192.f);
    }
    fft(a,b,-1);
    int q=pos>>8;
    float *x=w->frame[q%6], *y=q+1==w->frames?x:w->frame[(q+1)%6];
    for(int j=0;j<=HALF;j++){
        int k=(-j)&511;
        const Band *c=filters+j;
        float h=interp(x,y,c->voiced,43,pos&128);
        float n=interp(x+44,y+44,c->noise,19,pos&128);
        float vg=power2((h+c->vg/32.f)*.166096405f);
        float ng=power2((n+c->ng/32.f)*.166096405f);
        U angle=(U)c->phase<<16;
        float sn=sin32(angle),cs=sin32(angle+0x40000000u);
        float pr=(a[j]+a[k])*.5f*vg,pi=(b[j]-b[k])*.5f*vg;
        float nr=(b[j]+b[k])*.5f*ng,ni=(a[k]-a[j])*.5f*ng;
        float f=j<4?j*.25f:1.f;
        a[j]=a[k]=f*(pr*cs-pi*sn+nr);
        float im=f*(pr*sn+pi*cs+ni);
        b[j]=im;b[k]=-im;
    }
    fft(a,b,1);
    for(int j=0;j<NFFT;j++){
        int t=pos+j-HALF;
        if(t>=0&&t<w->frames*256)w->ola[t&511]+=a[j]*window(j)*(1.f/768.f);
    }
}
static void deliver(Work *w,int start,g_sink sink,void *context){
    for(int j=0;j<HOP;j++){
        int k=(start+j)&511;
        /* A fixed saturating gain lets the first block play before the last
           exists. Whole-utterance peak normalization would require a full pass. */
        float z=w->ola[k]; w->ola[k]=0.f;
        float y=1.f-2.f/(1.f+ex(2.1f*z));
        w->block[j]=(short)(31000.f*y);
    }
    sink(w->block,HOP,context);
}

unsigned g_bytes(void){return sizeof(Work);}
int g_say(void *work,const char *text,g_sink sink,void *opaque){
    Work *w=(Work*)work;
    if(!work||!text||!sink||((__UINTPTR_TYPE__)work&7u))return -1;
    int count;
#ifndef G_KANA_ONLY
    int len=kanji_read(text,w->u.text,sizeof(w->u.text));
    if(len<0)return len;
    text=w->u.text;
#endif
    count=kana_parse(text,w->ids,w->pitches,G_MAX_PHONES);
    if(count<0)return count;
    if(count<3||count>G_MAX_PHONES||w->ids[0]!=1||w->ids[count-1]!=2)return -1;
    for(int j=0;j<count;j++)if(w->ids[j]>=53||w->pitches[j]>3)return -3;
    plan(w,count);
    if(w->phones<=2)return -4;
    w->made=w->phone=w->within=w->run=0;w->phase=0;w->random=8615487;
    for(int k=0;k<NFFT;k++){w->pulses[k]=w->noise[k]=0;w->ola[k]=0.f;}
    int samples=w->frames*256;
    excitation(w,0);
    for(int i=0;i<samples;i+=HOP){
        if(i+128<samples)excitation(w,i+128);
        render_frame(w,i);
        if(i>=HALF)deliver(w,i-HALF,sink,opaque);
    }
    deliver(w,samples-HALF,sink,opaque);
    deliver(w,samples-HOP,sink,opaque);
    return 0;
}
