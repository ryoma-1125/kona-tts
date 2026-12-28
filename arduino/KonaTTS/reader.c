// SPDX-License-Identifier: Apache-2.0
/* Compact streamed Japanese reading for ATmega328P.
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
#include "dict.h"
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
static byte letter(H16 c){return (H16)((c|32u)-'a')<26u;}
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
/* Flash address arithmetic is explicit. No ROM pointer is dereferenced as RAM. */
static H16 pron(const byte **pp){
    const byte *p=*pp;
    H16 v=rb(p);++p;
    if(v<127)v=rh(hot+v);
    else if(v==127){v=rh(p);p+=2;}
    else{v=(H16)(((v&127)<<8)|rb(p));++p;}
    *pp=p;return v;
}
static const byte *find(H16 c,H16 *id){
    byte k=(byte)((c>>8)-0x4e);
    H16 cur=(H16)((c&0xff00u)-1),n=rh(offsetID+k);
    const byte *p=dict+rh(page+k),*end=dict+rh(page+k+1);
    while(p<end){
        const byte *e=p;
        byte h=rb(p);++p;
        if(h&63)cur+=h&63;
        else {cur+=1u+rb(p);++p;}
        if(cur>c)break;
        if(cur==c){*id=n;return e;}
        ++n;pron(&p);
        if(h&64)pron(&p);
        if(h&128)p+=1u+rb(p);
    }
    return 0;
}
static H16 key(H16 c){
    if(ishira(c))return c-0x3040;
    H16 n=0;
    if(iskanji(c))find(c,&n);
    return n;
}
static H16 reading(H16 x,H16 c,H16 y){
    H16 id;
    const byte *p=find(c,&id);
    if(!p)return 0;
    byte h=rb(p);++p;
    if(!(h&63))++p;
    H16 a=pron(&p),b=(h&64)?pron(&p):a;
    H16 out=iskanji(x)||iskanji(y)?a:b;
    if(h&128){
        H16 n0=2*key(y),n1=2*key(x)+1,t=0;
        const byte *end=p+1+rb(p);
        ++p;
        while(p<end){
            H16 k=rh(p);p+=2;
            switch(k>>14){
                case 0:t=a;break;case 1:t=b;break;case 3:t=pron(&p);break;
            }
            if((k&16383)==n0)return t;
            if((k&16383)==n1)out=t;
        }
    }
    return out;
}
static byte emit_kanji(Stream *s,H16 code){
    byte buf[5],a=(byte)(code>>14);
    H16 x=code&127,y=(code>>7)&127;
    byte n;
    if(x>=93){
        H16 pos=(x-93)*128+y;
        const byte *r=rare+3*pos;n=3;
        if(pos>=RARE3){n++;r+=pos-RARE3;}
        if(pos>=RARE4){n++;r+=pos-RARE4;}
        for(byte j=0;j<n;j++)buf[j]=rb(r+j);
    }else{
        buf[0]=(byte)x;
        if(y<93){n=y?2:1;buf[1]=(byte)y;}
        else {const byte *r=suffix+2*(y-93);buf[1]=rb(r);buf[2]=rb(r+1);n=3;}
    }
    for(byte i=0;i<n&&buf[i];i++){
        byte c=buf[i];
        if(i&&c==4){
            byte k=buf[i-1];
            static const byte e[] PROGMEM={8,17,18,27,28,38,39,45,56,57,58,65,76,7};
            for(byte j=0;j<sizeof e;j++)if(k==rb(e+j)){c=92;break;}
        }
        push(s,c);
        if(a==i+1){
            if(i+1<n&&small(buf[i+1]))++a;
            else fall(s);
        }
    }
    return n;
}
static void say(Stream *s,byte index){
    const byte *p=numerals+rb(start_word+index);
    byte c;
    while((c=rb(p))&&!s->err){push(s,c);++p;}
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
    byte cut=u==U('分')||u==U('回')||u==U('個')||u==U('点');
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
    if(d==4&&(u==U('時')||u==U('人')||u==U('年')||u==U('日')))d=W_YO;
    if(u==U('時')||u==U('日')){if(d==7)d=W_SHICHI;if(d==9)d=W_KU;}
    say(s,d);
}
static void minutes(Stream *s,H16 n){
    byte d=n%10;
    cardinal(s,n,U('分'));
    say(s,n&&(d==0||d==1||d==3||d==4||d==6||d==8)?W_PUN:W_FUN);
}
static int numeric(Stream *s,H16 c,const byte **p,H16 *last){
    byte sign=!digit(c),fraction=0;
    boundary(s,SEP);
    if(sign){say(s,c=='+'?W_PLUS:W_MINUS);c=take(p);}
    int n=field(p,c,4,0);if(n<0)return n;
    H16 u=peek(*p);
    if(u==':'){
        if(sign||n>23)return JA_NUMBER;
        take(p);int m=field(p,take(p),2,1);
        if(m<0||m>59)return JA_NUMBER;
        cardinal(s,n,U('時'));say(s,W_HOUR);
        if(m||peek(*p)==':')minutes(s,m);
        if(eat(p,':')){
            int a=field(p,take(p),2,1);
            if(a<0||a>59)return JA_NUMBER;
            cardinal(s,a,0);say(s,W_SEC);
        }
        if(peek(*p)==':')return JA_NUMBER;
        *last=U('時');
        return 0;
    }
    if(u=='/'||u=='.'){
        const byte *q=*p;take(&q);
        if(digit(peek(q))){
            if(u=='/'){
                int b=field(&q,take(&q),4,0);
                if(b<=0||peek(q)=='/')return JA_NUMBER;
                cardinal(s,b,0);say(s,W_BUNNO);
            }else{
                cardinal(s,n,'.');say(s,W_TEN);
                do{
                    if(++fraction>6)return JA_NUMBER;
                    say(s,(byte)(take(&q)-'0'));
                }while(digit(peek(q)));
            }
            *p=q;
        }
    }
    *last='0';
    const byte *q=*p;
    while(eat(&q,' ')){}
    u=take(&q);
    if(u==INVALID)return JA_UTF8;
    byte word=255;
    if(u=='%'||u==U('度')||u==0x2103||u==0xb0){
        word=u=='%'?W_PCT:W_DEG;
        if(u==0xb0&&!eat(&q,'C'))eat(&q,'c');
    }else if(u==U('秒'))word=W_SEC;
    else if(u==U('円'))word=W_YEN;
    else if(fraction)return 0;
    else if(u==U('時'))word=W_HOUR;
    else if(u==U('分')){
        const byte *r=q;
        if((eat(&r,U('の'))||eat(&r,U('ノ')))&&digit(peek(r))){
            if(!n)return JA_NUMBER;
            cardinal(s,n,0);say(s,W_BUNNO);q=r;
        }else minutes(s,n);
    }else if(u==U('個'))word=W_KO;
    else if(u==U('回'))word=W_KAI;
    else if(u==U('点'))word=W_TEN;
    else if(u==U('年'))word=W_YEAR;
    else if(u==U('行'))word=W_GYO;
    else if(u==U('人')){
        if(n==1||n==2)say(s,n==1?W_HITORI:W_FUTARI);else word=W_PERSON;
    }else if(u==U('月')){
        if(n<1||n>12)return JA_NUMBER;
        if(n==4||n==7||n==9)say(s,n==4?W_SHI:n==7?W_SHICHI:W_KU);
        else cardinal(s,n,0);
        say(s,W_MONTH);
    }else if(u==U('日')){
        if(n>=1&&n<=10&&(n!=1||*last==U('月')))say(s,W_TSUITACHI+n-1);
        else if(n==14||n==20||n==24)say(s,n==14?W_JUYOKKA:n==20?W_HATSUKA:W_NIJUYOKKA);
        else word=W_DAY;
    }else{
        cardinal(s,n,0);*last='0';return 0;
    }
    if(word!=255){if(!fraction)cardinal(s,n,u);say(s,word);}
    if(u==U('秒')||u==U('分')||u==U('時')||u==U('日')){
        if(eat(&q,U('間')))say(s,W_KAN);
        if(eat(&q,U('半')))say(s,W_HAN);
        if(eat(&q,U('後')))say(s,W_FIVE);else if(eat(&q,U('前')))say(s,W_MAE);
    }
    *p=q;*last=u;
    return 0;
}
int16_t read_ja(const char *text,byte *phones,byte cap){
    if(!text||!phones||(const byte*)text==phones)return JA_BAD_ARG;
    Stream st;
    Stream *s=&st;
    s->out=phones;s->n=0;s->cap=cap;s->hold=s->drop=s->at=s->last=s->prev=0;s->sep=SEP;s->err=0;
    put(s,BOS,0);
    const byte *p=(const byte *)text;
    H16 x=0,c=take(&p);
    byte count=0;
    while(c&&!s->err){
        if(c==INVALID)return JA_UTF8;
        if(digit(c)||c=='+'||c=='-'||c==0x2212){
            int r=numeric(s,c,&p,&x);if(r<0)return r;
            count=0;c=take(&p);continue;
        }
        H16 y=take(&p);
        if(y==INVALID)return JA_UTF8;
        if(c==0x3005&&iskanji(x))c=x;
        if(y==0x3005&&iskanji(c))y=c;
        if(iskanji(c)||ishira(c)||iskata(c)||letter(c)){
            if(count&&(iskanji(c)||iskata(c))&&
                ((ishira(x)&&x!=U('お')&&x!=U('ご'))||(iskanji(c)&&iskata(x))||
                (iskata(c)&&iskanji(x))||(iskanji(c)&&count>8))){boundary(s,SEP);count=0;}
            if(iskanji(c)){
                H16 value=reading(x,c,y);
                if(!(value&0x3fff))return JA_UNSUPPORTED;
                count+=emit_kanji(s,value);
            }else if(letter(c)){
                const byte *r=alpha+5*((c|32u)-'a');
                byte limit=5;
                if(digit(x)){
                    for(byte i=0;i<sizeof(si)/sizeof(si[0]);i++){
                        const byte *z=si[i];
                        if(rb(z)==c&&(!rb(z+1)||rb(z+1)==y)){
                            if(rb(z+1))y=take(&p);
                            r=z+2;limit=7;break;
                        }
                    }
                }
                for(byte i=0;i<limit&&rb(r+i);i++){push(s,rb(r+i));++count;}
            }else{
                H16 v=ishira(c)?c+96:c;
                if(c==U('は')&&(iskanji(x)||iskata(x)||(ishira(x)&&!((x==U('お')&&y==U('よ'))||(x==U('ご')&&y==U('ん')))&&y!=U('ず')&&y!=U('じ'))))v=U('ワ');
                if(c==U('へ')&&(iskanji(x)||iskata(x)||x==U('の')||x==U('と')||x==U('に')))v=U('エ');
                if(c==U('を'))v=U('オ');
                push(s,(byte)(v-0x30a0));
                if((c==U('ま')&&(y==U('す')||y==U('し')))||(c==U('せ')&&y==U('ん'))||
                   (c==U('し')&&y==U('い'))||(c==U('で')&&y==U('す')))fall(s);
                ++count;
            }
        }else{
            count=0;
            if(c=='\''||c==0x2019)fall(s);
            else if(c=='/'||c==' '||c=='\t'||c==0x3000||c==0x30fb)boundary(s,SEP);
            else if(c=='!'||c=='?')boundary(s,c=='!'?EX:Q);
            else if(c==0x3001||c==0x3002||c=='_'||c==','||c=='.'||c=='\n'||c=='\r'||c==0x2026)boundary(s,PAUSE);
            else if(c!='('&&c!=')'&&c!=0x300c&&c!=0x300d)return JA_UNSUPPORTED;
        }
        x=c;c=y;
    }
    flush(s,0);
    if(s->err)return s->err;
    if(s->n==1)return JA_EMPTY;
    put(s,s->sep>=Q?s->sep:PAUSE,0);put(s,EOS,0);
    return s->err?s->err:s->n;
}
