/* SPDX-License-Identifier: Apache-2.0 */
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
