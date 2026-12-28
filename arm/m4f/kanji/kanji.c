/* SPDX-License-Identifier: Apache-2.0 */
/* Compact Japanese G2P. ROM-only, no dynamic allocation or libc calls.
 * Adjacent-character scores are distilled offline, not inferred by a text
 * network or a device-specific dictionary. See ../../../docs/provenance.md. */
#include <stdint.h>
#include "kanji.h"
#ifndef KANJI_DATA
#define KANJI_DATA "dict.inc"
#endif
#include KANJI_DATA

typedef uint8_t B;
typedef uint16_t H;
typedef struct { B *p; int room; unsigned last; } Writer;
static unsigned take(const B **s) {
    const B *p=*s;
    unsigned c=*p, min, n;
    if (!c) return 0;
    ++p;
    if (c>=128) {
        if (c<194 || c>244) return ~0u;
        if (c<224){c&=31; min=128; n=1;}
        else if (c<240){c&=15; min=2048; n=2;}
        else {c&=7; min=65536; n=3;}
        do {
            unsigned v=*p++;
            if ((v&192)!=128) return ~0u;
            c=c*64+(v&63);
        } while (--n);
        if (c<min || c-0xd800<2048 || c>0x10ffff) return ~0u;
        if (c-0xff01<=93) c-=0xfee0;
        if (c==0x20bb7)c=L'吉';
        if (c==L'髙')c=L'高';
        if (c==L'﨑')c=L'崎';
    }
    *s=p;
    return c;
}
static void put(Writer *w,unsigned c) {
    int n=c<128?1:c<2048?2:3;
    if(w->room<=n){w->room=0;return;}
    w->room-=n;
    if(n==3)*w->p++=(B)(224|(c>>12));
    if(n>1){*w->p++=(B)((n==3?128:192)|((c>>6)&63));c=128|(c&63);}
    *w->p++=(B)c;
}
static int has(const H *set,unsigned c){
    while(*set){if(*set++==c)return 1;}
    return 0;
}
static const H units[]={L'年',L'月',L'日',L'行',L'人',L'点',L'円',L'時',L'分',L'秒',L'個',L'回',L'度',0};
static const H clockpart[]={L'年',L'月',L'日',L'時',L'分',L'秒',0};
static const H post[]={L'後',L'前',L'間',L'半',0};
static const H eRow[]={L'エ',L'ケ',L'ゲ',L'セ',L'ゼ',L'テ',L'デ',L'ネ',L'ヘ',L'ベ',L'ペ',L'メ',L'レ',L'ェ',0};
static const H yoon[]={L'ャ',L'ュ',L'ョ',L'ァ',L'ィ',L'ゥ',L'ェ',L'ォ',L'ヮ',0};
static int kanji(unsigned c){return c-0x4e00<=0x51ff;}
static int hira(unsigned c){return c-0x3041<=85;}
static int kata(unsigned c){return c-0x30a1<=89 || c==0x30fc;}
static int digit(unsigned c){return c-'0'<=9;}
static H word(const B *p){return (H)(p[0]|p[1]<<8);}

/* A common reading of a kanji uses a one-byte code. A rare reading
 * consumes two bytes, or three if it carries a later pitch descent. */
static H pron(const B **src) {
    const B *p=*src;
    H v=*p++;
    if(v<127)v=hot[v];
    else if(v==127){v=word(p);p+=2;}
    else v=(H)(((v&127)<<8)|*p++);
    *src=p;
    return v;
}
/* Each page covers at most 256 characters in the original Unicode block.
 * The first ID and data offset are stored, followed by deltas internal to
 * this page. Skip context matches by their byte length. */
static const B *find_entry(unsigned c,unsigned *index){
    unsigned k=(c>>8)-0x4e,cp=(c&~255u)-1,n=offsetID[k];
    const B *p=dict+page[k],*end=dict+page[k+1];
    while(p<end){
        const B *base=p;
        unsigned h=*p++,d=h&63;
        cp+=d?d:(unsigned)(*p++)+1;
        if(cp>c)break;
        if(cp==c){*index=n;return base;}
        n++;pron(&p);
        if(h&64)pron(&p);
        if(h&128)p+=1+*p;
    }
    return 0;
}
static unsigned neighbor(unsigned c){
    if(hira(c))return c-0x3040;
    if(!kanji(c))return 0;
    unsigned id;
    return find_entry(c,&id)?id:0;
}
/* Context keys pack a direction bit and a dense neighbor id. The top
 * pair of bits selects primary, standalone, previous, or new reading. */
static H lookup(unsigned prev,unsigned c,unsigned next){
    unsigned id;
    const B *p=find_entry(c,&id);
    if(!p)return 0;
    unsigned h=*p++;
    if(!(h&63))++p;
    H a=pron(&p),b=(h&64)?pron(&p):a;
    H r=kanji(prev)||kanji(next)?a:b;
    if(h&128){
        unsigned n0=2*neighbor(next),n1=2*neighbor(prev)+1;
        const B *end=p+1+*p;
        ++p;
        H t=0;
        while(p<end){
            unsigned k=word(p);p+=2;
            switch(k>>14){
            case 0:t=a;break;
            case 1:t=b;break;
            case 3:t=pron(&p);break;
            }
            if((k&16383)==n0)return t;
            if((k&16383)==n1)r=t;
        }
    }
    return r;
}
/* 2 accent bits and a 7+7 bit pronunciation code. A common suffix occupies
 * one code. Remaining readings are in the bounded five-symbol overflow pool. */
static int convert(const B *p,Writer *w){
    unsigned x=0,c=take(&p),count=0,drop=0,tail=0;
    while(c){
        unsigned y=take(&p),a=0;
        B scratch[4];const B *r=scratch;int limit=3;
        if(c==~0u||y==~0u)return KANJI_INVALID;
        if(c==' '&&digit(x)&&(has(units,y)||(y|32)-'a'<=25)){c=y;continue;}
        if(c==0x3005&&kanji(x))c=x;
        if(y==0x3005&&kanji(c))y=c;
        if((digit(x)&&has(units,c))||(tail&&has(post,c))){
            put(w,c);tail=has(clockpart,c)||c==L'間'||c==L'半';
        }else{
            tail=0;
            if(kanji(c)||hira(c)||kata(c)||(c|32)-'a'<=25){
                if(count&&((kanji(c)||kata(c))&&
                    ((hira(x)&&x!=L'お'&&x!=L'ご')||(kanji(c)&&kata(x))||(kata(c)&&kanji(x))||(kanji(c)&&count>8)))){
                    put(w,'/');count=drop=0;
                }
                if(kanji(c)){
                    H t=lookup(x,c,y);
                    if(!t)return KANJI_UNKNOWN;
                    a=t>>14;
                    unsigned u=t&127,v=(t>>7)&127;
                    if(u>=93){
                        unsigned pos=(u-93)*128+v;
                        r=rare+3*pos;
                        if(pos>=RARE3){++limit;r+=pos-RARE3;}
                        if(pos>=RARE4){++limit;r+=pos-RARE4;}
                    }
                    else{
                        scratch[0]=(B)u;
                        if(v<93){scratch[1]=(B)v;scratch[2]=0;}
                        else {unsigned j=(v-93)*2;scratch[1]=suffix[j];scratch[2]=suffix[j+1];}
                    }
                }else if((c|32)-'a'<=25){
                    r=alpha+5*((c|32)-'a');limit=5;
                    if(digit(x)){
                        for(unsigned j=0;j<sizeof(si)/sizeof(si[0]);j++){
                            const B *unit=si[j];
                            if(unit[0]==c&&(!unit[1]||unit[1]==y)){
                                if(unit[1])y=take(&p);
                                r=unit+2;limit=7;break;
                            }
                        }
                    }
                }else{
                    unsigned z=hira(c)?c+96:c;
                    if(c==L'は'&&(kanji(x)||kata(x)||(hira(x)&&!(x==L'お'&&y==L'よ')&&y!=L'ず'&&y!=L'じ')))z=L'ワ';
                    if(c==L'へ'&&(kanji(x)||kata(x)||x==L'の'||x==L'と'||x==L'に'))z=L'エ';
                    if(c==L'を')z=L'オ';
                    if((c==L'ま'&&(y==L'す'||y==L'し'))||(c==L'せ'&&y==L'ん')||(c==L'し'&&y==L'い')||(c==L'で'&&y==L'す'))a=1;
                    scratch[0]=(B)(z-0x30a0);scratch[1]=0;
                }
                for(int i=0;i<limit&&r[i];i++){
                    unsigned z=0x30a0+r[i];
                    if(i&&z==L'イ'&&has(eRow,w->last))z=0x30fc;
                    put(w,z);w->last=z;++count;
                    if(!drop&&a&&(unsigned)i+1==a){
                        if(i+1<limit&&r[i+1]&&has(yoon,0x30a0+r[i+1]))++a;
                        else{put(w,'\'');drop=1;}
                    }
                }
            }else{
                if(c==0x3001||c==0x3002||c=='\n'||c=='\r'||c==','||c==0x2026)c='_';
                if(c==0x3000)c=' ';
                if(c==L'°'&&(y|32)=='c'){put(w,c);c='C';y=take(&p);}
                if(c=='?')c=0xff1f;
                if(c=='!')c=0xff01;
                if(c=='\''||c==0x2019){if(!drop)put(w,'\'');drop=1;}
                else if(c==L'「'||c==L'」'||c=='('||c==')'||c==L'・'||c==L'『'||c==L'』'){}
                else if(digit(c)||c=='+'||c=='-'||c==L'−'||c==':'||c=='.'||c==L'℃'||c=='%'||c=='C'||c=='_'||c=='/'||c==' '||c=='\t'||c==0xff1f||c==0xff01||c-0xff61<=62||c==0x3099||c==0x309a){
                    put(w,c);count=drop=0;
                }else return KANJI_UNKNOWN;
            }
        }
        if(!w->room)return KANJI_NO_SPACE;
        x=c;c=y;
    }
    *w->p=0;
    return 0;
}
int kanji_read(const char *text,char *out,int capacity){
    if(!out||capacity<1||out==text)return KANJI_INVALID;
    out[0]=0;
    if(!text)return KANJI_INVALID;
    Writer w;w.p=(B *)out;w.room=capacity;w.last=0;
    int r=convert((const B *)text,&w);
    if(r<0){out[0]=0;return r;}
    return capacity-w.room;
}
