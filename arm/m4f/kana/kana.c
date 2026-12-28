/* SPDX-License-Identifier: Apache-2.0 */
/*
 * UTF-8 Japanese kana and spoken device readings, C99.
 * Compatible with the pre-devoicing phone inventory in web/voice.mjs.
 * Local implementation. No heap, mutable static storage, libc calls, or FP.
 */
#include "kana.h"

#ifndef KANA_NUMBERS
#define KANA_NUMBERS 1
#endif
#ifndef KANA_HALF_WIDTH
#define KANA_HALF_WIDTH 1
#endif

typedef unsigned char byte;
enum {
    BOS=1, EOS=2, SP=3, PAUSE=5, Q, EX, A, I, U, E, O,
    K=18, G, S, Z, T, D, N, H, B, P, M, Y, R, W, F, J, V, NASAL, STOP,
    SH, CH, TS, KY, GY, HY, BY, PY, MY, NY, RY, FY, TY, DY, KW, GW
};
typedef struct {
    byte *ids, *pitch;
    int n, cap, error;
    byte sep, held, last, no, down;
    int mora;
} State;

/* Decode one Unicode scalar, with limited normalization for the embedded
 * phonetic alphabet. A continuation is inspected only after confirming that
 * the previous byte was non-NUL. */
static int take(const byte **src) {
    const byte *p=*src;
    unsigned u=*p;
    if(!u)return 0;
    ++p;
    if(u>=128) {
        unsigned n,low;
        if(u<194||u>244)return KANA_EUTF8;
        if(u<224){u&=31;n=1;low=128;}
        else if(u<240){u&=15;n=2;low=2048;}
        else {u&=7;n=3;low=65536;}
        do {
            unsigned b=*p++;
            if((b&192)!=128)return KANA_EUTF8;
            u=(u<<6)|(b&63);
        } while(--n);
        if(u<low || (u>=0xd800&&u<=0xdfff) || u>0x10ffff)return KANA_EUTF8;
        if(u>=0x3041&&u<=0x3096)u+=96;
        if(u>=0xff01&&u<=0xff5e)u-=0xfee0;
#if KANA_HALF_WIDTH
        if(u>=0xff61&&u<=0xff9f) {
            static const unsigned short hw[]={
             0x3002,0x300c,0x300d,0x3001,0x30fb,0x30f2,0x30a1,0x30a3,
             0x30a5,0x30a7,0x30a9,0x30e3,0x30e5,0x30e7,0x30c3,0x30fc,
             0x30a2,0x30a4,0x30a6,0x30a8,0x30aa,0x30ab,0x30ad,0x30af,
             0x30b1,0x30b3,0x30b5,0x30b7,0x30b9,0x30bb,0x30bd,0x30bf,
             0x30c1,0x30c4,0x30c6,0x30c8,0x30ca,0x30cb,0x30cc,0x30cd,
             0x30ce,0x30cf,0x30d2,0x30d5,0x30d8,0x30db,0x30de,0x30df,
             0x30e0,0x30e1,0x30e2,0x30e4,0x30e6,0x30e8,0x30e9,0x30ea,
             0x30eb,0x30ec,0x30ed,0x30ef,0x30f3,0x3099,0x309a
            };
            u=hw[u-0xff61];
        }
#endif
    }
    *src=p;
    return (int)u;
}

static void put(State *s,int id,int pitch) {
    if(s->n>=s->cap){s->error=KANA_ECAP;return;}
    s->ids[s->n]=(byte)id; s->pitch[s->n++]=(byte)pitch;
}

/* A stored mora is (optional onset, nucleus), encoded as onset*5 + (a..o);
 * the two non-vowel moras and compounds are handled separately. */
#define V5(c,v) ((c)*5+(v)-A)
#define ROW5(c) V5(c,A),V5(c,I),V5(c,U),V5(c,E),V5(c,O)
#define PAIR(c,d,v) V5(c,v),V5(d,v)
#define ROW2(c,d) PAIR(c,d,A),PAIR(c,d,I),PAIR(c,d,U),PAIR(c,d,E),PAIR(c,d,O)
#define LAB(v) V5(H,v),V5(B,v),V5(P,v)
static const byte kana[]={
    /* U+30A0-relative. 255 is the neutral slot, 253/254 are ッ/ン. */
    255,0,0,1,1,2,2,3,3,4,4,
    ROW2(K,G),
    PAIR(S,Z,A),PAIR(SH,J,I),PAIR(S,Z,U),PAIR(S,Z,E),PAIR(S,Z,O),
    PAIR(T,D,A), PAIR(CH,J,I), 253, PAIR(TS,Z,U), PAIR(T,D,E), PAIR(T,D,O),
    ROW5(N), LAB(A),LAB(I),V5(F,U),V5(B,U),V5(P,U),LAB(E),LAB(O), ROW5(M),
    PAIR(Y,Y,A),PAIR(Y,Y,U),PAIR(Y,Y,O), ROW5(R),
    PAIR(W,W,A),1,3,4,254,V5(V,U),V5(K,A),V5(K,E),
    V5(V,A),V5(V,I),V5(V,E),V5(V,O)
};

/* Accept a yoon or foreign sound after the previous held syllable.
 * Return whether the second character has been consumed. */
static int flush(State *s,int next) {
    int c=s->held;
    if(!c || s->error)return 0;
    s->held=0;
    int on=0,v,joined=0;
    if(c==92){
        if(!s->last||s->sep){s->error=KANA_EMARK;return 0;}
        v=s->last;
    }else{
        int b=kana[c];
        if(b==253)v=STOP;
        else if(b==254)v=NASAL;
        else{
            on=b/5; v=A+b%5;
            int sv=0;
            if((next&1)&&next<=9)sv=A+(next>>1);
            if(next==67||next==69||next==71)sv=A+next-67;
            if(next==78)sv=A;
            if(sv){
                if(v==I&&on>=K&&on<=R){
                    static const byte pal[]={KY,GY,S,Z,T,D,NY,HY,BY,PY,MY,Y,RY};
                    on=pal[on-K];
                }
                else if(v==U&&(on==K||on==G))on+=KW-K;
                else if(c==6)on=W;
                else if(c==4)on=Y;
                else if(next>=67){
                    if(on==F)on=FY;
                    if(v==E&&(on==T||on==D))on+=TY-T;
                }
                if(on){v=sv;joined=1;}
            }
            if(c==6 && s->last==O && !s->sep && !s->no){on=0;v=O;}
        }
    }
    int first=s->sep!=0;
    if(first&&s->n>1)put(s,s->sep==SP?SP:PAUSE,0);
    if(first)s->down=0;
    s->sep=0; s->mora=s->n;
    int h=first||s->down?1:2;
    if(on)put(s,on,h);
    put(s,v,h);
    if(v!=STOP)s->last=(byte)v;
    s->no=(byte)(c==46&&!joined); /* ノウ retains its second vowel. */
    return joined;
}

static void push(State *s,int c) {
    if(!flush(s,c)){
        if(c==78)s->error=KANA_EMARK;
        else s->held=(byte)c;
    }
}

#if KANA_NUMBERS
#include "numbers.inc"
#endif

int kana_parse(const char *text,byte *ids,byte *pitch,int cap) {
    if(!text||!ids||!pitch||ids==pitch||cap<0)return KANA_EARG;
    State st;
    State *s=&st;
    s->ids=ids;s->pitch=pitch;s->n=0;s->cap=cap;s->error=0;
    s->sep=SP;s->held=s->last=s->no=s->down=0;s->mora=0;
    put(s,BOS,0);
    const byte *p=(const byte *)text;
    while(!s->error){
        int c=take(&p);
        if(c<=0){if(c<0)return c;break;}
        if((c>=0x30a1&&c<=0x30fa)||c==0x30fc){push(s,c-0x30a0);continue;}
#if KANA_HALF_WIDTH
        if(c==0x3099||c==0x309a){
            int q=s->held;
            if(q>=47&&q<=59&&(q-47)%3==0)s->held+=(byte)(c-0x3098);
            else if(c==0x3099&&((q>=11&&q<=33&&(q&1))||q==36||q==38||q==40))++s->held;
            else if(c==0x3099&&q==6)s->held=84;
            else return KANA_EMARK;
            continue;
        }
#endif
#if KANA_NUMBERS
        if(digit(c)||c=='-'||c==0x2212||c=='+'){
            /* A numeric field begins a fresh accent phrase after a drop.
             * A preceding kanji reader may have assigned another accent
             * after this field (for example ノコ'リ5分デ'ス). */
            if(s->down&&!s->sep){
                flush(s,0);
                if(s->error)break;
                s->sep=SP;
            }
            int err=number(s,c,&p); if(err)return err;
            continue;
        }
#endif
        flush(s,0);
        if(s->error)break;
        if(c=='\''||c==0x2019){
            if(s->sep||s->down||!s->mora)return KANA_EMARK;
            for(int i=s->mora;i<s->n;++i)s->pitch[i]=3;
            s->down=1; s->no=0;
        }
        else if(c=='/'||c==' '||c=='\t'||c==0x3000){
            if(!s->sep)s->sep=SP;
        }
        else if(c=='_'||c==0x3001||c==0x3002||c==','||c=='.'||c=='\n'||c=='\r')s->sep=PAUSE;
        else if(c=='?'||c=='!')s->sep=c=='?'?Q:EX;
        else return KANA_ECHAR;
    }
    flush(s,0);
    if(s->error)return s->error;
    if(s->n==1)return KANA_EEMPTY;
    put(s,s->sep>=Q?s->sep:PAUSE,0);
    put(s,EOS,0);
    return s->error?s->error:s->n;
}
