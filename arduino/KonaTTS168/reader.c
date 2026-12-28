// SPDX-License-Identifier: Apache-2.0
/* Compact streamed Japanese reading for ATmega168.
 * No heap and no full sentence of intermediate kana: the lexicon emits
 * morae directly to the capacity-checked phone encoder.
 * Derived from the KonaTTS ARM reader, including the original dictionary
 * codes and Japanese JA-L1-1 phone numbering. See NOTICE for provenance.
 */
#include "reader.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#define rb(p) pgm_read_byte(p)
#define rh(p) pgm_read_word(p)
#else
#define PROGMEM
#define rb(p) (*(const uint8_t *)(p))
#define rh(p) ((uint16_t)rb(p) | (uint16_t)((uint16_t)rb((const uint8_t*)(p)+1)<<8))
#endif
typedef uint8_t byte;
typedef uint16_t H16;
#define U(c) ((H16)L##c)
#include "lexicon.h"
#include "numbers.h"

typedef struct {
    byte *out;
    byte n,cap,hold,sep,drop,at,last,prev;
    int8_t err;
} Stream;
enum {
    BOS=1, EOS=2, SEP=3, PAUSE=5, Q, EX, A, I, U, E, O,
    K=18, G, S, Z, T, D, N, H, B, P, M, Y, R, W, F, J, V, NASAL, STOP,
    SH, CH, TS, KY, GY, HY, BY, PY, MY, NY, RY, FY, TY, DY, KW, GW
};
#define INVALID 0xffffu
#define UNKNOWN 0xfffeu
/* Strict UTF-8, no conversion of unsupported characters to silence. */
static H16 take(const byte **src){
    const byte *p=*src;
    H16 c=*p;
    if(!c)return 0;
    ++p;
    if(c>127){
        if(c<194||c>244)return INVALID;
        byte n=c<224?1:c<240?2:3,first=(byte)c;
        c&=n==1?31:n==2?15:7;
        if((first==224&&*p<160)||(first==237&&*p>=160)||
           (first==240&&*p<144)||(first==244&&*p>=144))return INVALID;
        do{byte b=*p++;if((b&192)!=128)return INVALID;c=(H16)((c<<6)+(b&63));}while(--n);
        if(first>=240)return UNKNOWN;
        if(c>=0xff01&&c<=0xff5e)c-=0xfee0;
    }
    *src=p;return c;
}
static byte iskanji(H16 c){return (H16)(c-0x4e00u)<0x5200u;}
static byte ishira(H16 c){return (H16)(c-0x3041u)<86u;}
static byte iskata(H16 c){return (H16)(c-0x30a1u)<90u||c==0x30fc;}
static byte digit(H16 c){return (H16)(c-'0')<10u;}
static byte small(byte k){return ((k&1)&&k<=9)||k==67||k==69||k==71||k==78;}

static void put(Stream *s,byte id,byte pitch){
    if(s->n>=s->cap){s->err=JA_FULL;return;}
    s->out[s->n++]=(byte)(id|(pitch<<6));
}
#define V5(c,v) ((c)*5+(v)-A)
#define ROW5(c) V5(c,A),V5(c,I),V5(c,U),V5(c,E),V5(c,O)
#define PAIR(c,d,v) V5(c,v),V5(d,v)
#define ROW2(c,d) PAIR(c,d,A),PAIR(c,d,I),PAIR(c,d,U),PAIR(c,d,E),PAIR(c,d,O)
#define LAB(v) V5(H,v),V5(B,v),V5(P,v)
static const byte kana[] PROGMEM={
    255,0,0,1,1,2,2,3,3,4,4, ROW2(K,G),
    PAIR(S,Z,A),PAIR(SH,J,I),PAIR(S,Z,U),PAIR(S,Z,E),PAIR(S,Z,O),
    PAIR(T,D,A),PAIR(CH,J,I),253,PAIR(TS,Z,U),PAIR(T,D,E),PAIR(T,D,O),
    ROW5(N),LAB(A),LAB(I),V5(F,U),V5(B,U),V5(P,U),LAB(E),LAB(O),ROW5(M),
    PAIR(Y,Y,A),PAIR(Y,Y,U),PAIR(Y,Y,O),ROW5(R),
    PAIR(W,W,A),1,3,4,254,V5(V,U),V5(K,A),V5(K,E),
    V5(V,A),V5(V,I),V5(V,E),V5(V,O)
};
static byte flush(Stream *s,byte next){
    byte c=s->hold;
    if(!c||s->err)return 0;
    s->hold=0;
    byte on=0,v,join=0;
    if(c==92){
        if(!s->last||s->sep){s->err=JA_MARK;return 0;}
        v=s->last;
    }else{
        byte b=rb(kana+c);
        if(b>=253)v=b==253?STOP:NASAL;
        else{
            on=b/5;v=A+b%5;
            if(small(next)){
                if(v==I&&on>=K&&on<=R){
                    static const byte pal[] PROGMEM={KY,GY,S,Z,T,D,NY,HY,BY,PY,MY,Y,RY};
                    on=rb(pal+(on-K));
                }else if(v==U&&(on==K||on==G))on+=KW-K;
                else if(c==6)on=W;
                else if(c==4)on=Y;
                else if(next>=67){
                    if(on==F)on=FY;
                    if(v==E&&(on==T||on==D))on+=TY-T;
                }
                if(on){v=next<=9?A+(next>>1):next==78?A:A+next-67;join=1;}
            }
            if(c==6&&s->last==O&&!s->sep&&s->prev!=46){on=0;v=O;}
        }
    }
    if(s->sep&&s->n>1)put(s,s->sep==SEP?SEP:PAUSE,0);
    if(s->sep)s->drop=0;
    s->at=s->n;
    byte h=s->sep||s->drop?1:2;
    if(on)put(s,on,h);
    put(s,v,h);
    if(v!=STOP)s->last=v;
    s->prev=join?next:c;s->sep=0;
    return join;
}
static void push(Stream *s,byte c){
    if(s->err)return;
    if(c==0||c==91||c>92){s->err=JA_UNSUPPORTED;return;}
    if(!flush(s,c)){
        if(c==78)s->err=JA_MARK;
        else s->hold=c;
    }
}
static void boundary(Stream *s,byte mark){
    flush(s,0);
    if(!s->sep||mark>SEP)s->sep=mark;
}
static void fall(Stream *s){
    flush(s,0);
    if(s->err)return;
    if(s->sep||!s->at){s->err=JA_MARK;return;}
    if(!s->drop){
        for(byte i=s->at;i<s->n;i++)s->out[i]|=192;
        s->drop=1;s->prev=0;
    }
}
/* One packed delta and one or two variable-length flash-only spellings.
 * Codes 1..92 continue, 93..184 end a literal, and 185+ end a phrase. */
static const byte *skip(const byte *p){
    while(rb(p)<93)++p;
    return p+1;
}
static const byte *lookup(H16 c,byte solo){
    H16 val=0x4dff;
    const byte *p=words;
    while(p<words+sizeof words){
        byte code=rb(p);++p;
        if(code&127)val+=code&127;else{val+=rh(p);p+=2;}
        if(val==c)return solo&&(code&128)?skip(p):p;
        if(val>c)break;
        p=skip(p);
        if(code&128)p=skip(p);
    }
    return 0;
}
static void speak_word(Stream*s,const byte*p){
    byte v;
    while((v=rb(p))<93){push(s,v);++p;}
    if(v<185)push(s,v-92);
    else{
        const byte *a=endings+(byte)(2*(v-185));
        push(s,rb(a));
        byte r=rb(a+1);
        push(s,r&127);if(r&128)push(s,6);
    }
}

static const byte *pair(H16 x,H16 y){
    const byte *r=compounds;
    while(r<compounds+sizeof compounds){
        if(rh(r)==x&&rh(r+2)==y)return r+4;
        r=skip(r+4);
    }
    return 0;
}

static void say(Stream *s,byte index){
    speak_word(s,numerals+rb(start_word+index));
}
static H16 peek(const byte *p){return take(&p);}
static byte eat(const byte **p,H16 c){
    const byte *q=*p;if(take(&q)!=c)return 0;*p=q;return 1;
}
static int field(const byte **p,H16 c,byte max,byte fixed){
    if(!digit(c))return JA_NUMBER;
    int n=0;byte i=0;
    do{
        if(++i>max)return JA_NUMBER;
        n=n*10+(int)c-'0';
        if(!digit(peek(*p)))break;
        c=take(p);
    }while(1);
    return fixed&&i<max?JA_NUMBER:n;
}
static void cardinal(Stream *s,H16 n,H16 u){
    if(!n){say(s,u==U('時')||u=='.'?W_REI:W_ZERO);return;}
    byte k=(byte)(n/1000),h=(byte)(n/100%10),t=(byte)(n/10%10),d=n%10;
    byte cut=u==U('分')||u==U('回')||u==U('個');
    if(k){
        if(k>1)say(s,k==8?W_HAK:k);
        say(s,k==3?W_ZEN:W_SEN);
    }
    if(h){
        if(h>1)say(s,h==8?W_HAK:h==6?W_ROK:h);
        byte q=(h==6||h==8)?1:h==3?2:0;
        say(s,(cut&&!t&&!d?W_HYAK:W_HYAKU)+q);
    }
    if(t){if(t>1)say(s,t);say(s,cut&&!d?W_JUK:W_JU);}
    if(!d)return;
    if(cut&&(d==1||d==8||(d==6&&u!=U('点'))))d=d==1?W_IK:d==6?W_ROK:W_HAK;
    if(d==4&&(u==U('時')))d=W_YO;
    if(u==U('時')){if(d==7)d=W_SHICHI;if(d==9)d=W_KU;}
    say(s,d);
}
static void minutes(Stream *s,H16 n){
    byte d=n%10;
    cardinal(s,n,U('分'));
    say(s,n&&(d==0||d==1||d==3||d==4||d==6||d==8)?W_PUN:W_FUN);
}
static int numeric(Stream*s,H16 c,const byte **p){
    byte sign=!digit(c),fraction=0;
    boundary(s,SEP);
    if(sign){say(s,c=='+'?W_PLUS:W_MINUS);c=take(p);}
    int n=field(p,c,4,0);if(n<0)return n;
    if(eat(p,':')){
        if(sign||n>23)return JA_NUMBER;
        int m=field(p,take(p),2,1);
        if(m<0||m>59)return JA_NUMBER;
        cardinal(s,n,U('時'));say(s,W_HOUR);
        if(m||peek(*p)==':')minutes(s,m);
        if(eat(p,':')){
            int b=field(p,take(p),2,1);
            if(b<0||b>59)return JA_NUMBER;
            cardinal(s,b,0);say(s,W_SEC);
        }
        return 0;
    }
    const byte *q=*p;
    if(eat(&q,'.')&&digit(peek(q))){
        cardinal(s,n,'.');say(s,W_TEN);
        do{
            if(++fraction>6)return JA_NUMBER;
            say(s,take(&q)-'0');
        }while(digit(peek(q)));
        *p=q;
    }
    q=*p;
    while(eat(&q,' ')){}
    H16 u=take(&q);byte word=255;
    if(u=='%'||u==0xb0||u==0x2103||u==U('度')){
        word=u=='%'?W_PCT:W_DEG;
        if(u==0xb0)eat(&q,'C');
    }else if(u==U('秒'))word=W_SEC;
    else if(fraction)return 0;
    else if(u==U('分'))minutes(s,n);
    else if(u==U('時'))word=W_HOUR;
    else if(u==U('個'))word=W_KO;
    else if(u==U('回'))word=W_KAI;
    else {cardinal(s,n,0);return 0;}
    if(word!=255){if(!fraction)cardinal(s,n,u);say(s,word);}
    if(u==U('秒')||u==U('分')||u==U('時')){
        if(eat(&q,U('間')))say(s,W_KAN);
        if(eat(&q,U('半')))say(s,W_HAN);
        if(eat(&q,U('後')))say(s,W_FIVE);
    }
    *p=q;
    return 0;
}
int16_t read_ja(const char *text,byte *phones,byte cap){
    if(!text||!phones||(const byte*)text==phones)return JA_BAD_ARG;
    Stream st;
    Stream*s=&st;
    s->out=phones;s->n=0;s->cap=cap;s->hold=s->drop=s->at=s->last=s->prev=0;s->sep=SEP;s->err=0;
    put(s,BOS,0);
    const byte *p=(const byte *)text;
    H16 x=0,c=take(&p);
    while(c&&!s->err){
        if(c==INVALID)return JA_UTF8;
        if(digit(c)||c=='+'||c=='-'||c==0x2212){
            int r=numeric(s,c,&p);if(r<0)return r;
            x=U('数');c=take(&p);continue;
        }
        H16 y=take(&p);
        if(y==INVALID)return JA_UTF8;
        if(iskanji(c)){
            const byte *r=pair(c,y);
            if(!iskanji(x))boundary(s,SEP);
            if(r){x=y;c=take(&p);speak_word(s,r);continue;}
            r=lookup(c,!iskanji(x)&&!iskanji(y));
            if(!r)return JA_UNSUPPORTED;
            speak_word(s,r);
        }else if(ishira(c)||iskata(c)){
            H16 v=ishira(c)?c+96:c;
            if(c==U('は')&&x&&!(x==U('お')&&y==U('よ'))&&!(x==U('ご')&&y==U('ん')))v=U('ワ');
            if(c==U('へ')&&iskanji(x))v=U('エ');
            push(s,(byte)(v-0x30a0));
        }else if(c=='\'')fall(s);
        else if(c=='/'||c==' '||c==0x3000)boundary(s,SEP);
        else if(c=='!'||c=='?')boundary(s,c=='!'?EX:Q);
        else if(c==0x3001||c==0x3002||c=='_'||c==','||c=='.'||c=='\n'||c=='\r')boundary(s,PAUSE);
        else return JA_UNSUPPORTED;
        x=c;c=y;
    }
    flush(s,0);
    if(s->err)return s->err;
    if(s->n==1)return JA_EMPTY;
    put(s,s->sep>=Q?s->sep:PAUSE,0);put(s,EOS,0);
    return s->err?s->err:s->n;
}
