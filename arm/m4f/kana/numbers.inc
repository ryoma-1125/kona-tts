/* SPDX-License-Identifier: Apache-2.0 */
/* Read the small, fixed numeric vocabulary directly into the mora stream.
 * These UTF-8 constants contain only katakana; there is no temporary sentence. */
static void say(State *s,const char *kana_word) {
    const byte *p=(const byte*)kana_word;
    while(*p&&!s->error)push(s,take(&p)-0x30a0);
}
static int digit(int c){return (unsigned)(c-'0')<10;}
static int peek(const byte *p){return take(&p);}
static int consume(const byte **p,int c) {
    const byte *q=*p;
    if(take(&q)!=c)return 0;
    *p=q;return 1;
}
static void unit_digit(State *s,int n){
    static const char *const d[]={"ゼロ","イチ","ニ","サン","ヨン","ゴ","ロク","ナナ","ハチ","キュー"};
    say(s,d[n]);
}

/* Small fields are consumed with a fixed digit limit, so n never overflows. */
static int field(const byte **p,int c,int max,int *value){
    if(!digit(c))return c<0?c:KANA_ENUMBER;
    int n=0,i=0;
    do{
        if(++i>max)return KANA_ENUMBER;
        n=n*10+c-'0';
        if(!digit(peek(*p)))break;
        c=take(p);
    }while(1);
    *value=n;return i;
}
static int tens_pair(const byte **p){
    int n;
    int w=field(p,take(p),2,&n);
    return w<0?w:w==2&&n<60?n:KANA_ENUMBER;
}
static void four(State *s,int n,int counter){
    int k=n/1000,h=n/100%10,t=n/10%10,d=n%10;
    if(k){
        if(k==3)say(s,"サンゼン");
        else if(k==8)say(s,"ハッセン");
        else {if(k>1)unit_digit(s,k);say(s,"セン");}
    }
    int contract=counter==L'分'||counter==L'回'||counter==L'個'||counter==L'点';
    if(h){
        if(h==6||h==8)say(s,h==6?"ロッ":"ハッ");
        else if(h!=1)unit_digit(s,h);
        int last=contract&&!t&&!d;
        if(h==6||h==8)say(s,last?"ピャッ":"ピャク");
        else if(h==3)say(s,last?"ビャッ":"ビャク");
        else say(s,last?"ヒャッ":"ヒャク");
    }
    if(t){
        if(t!=1)unit_digit(s,t);
        say(s,contract&&!d?"ジュッ":"ジュー");
    }
    if(!d)return;
    if(contract&&(d==1||d==8||(d==6&&counter!=L'点')))
        say(s,d==1?"イッ":d==6?"ロッ":"ハッ");
    else if(d==4&&(counter==L'時'||counter==L'人'||counter==L'年'||counter==L'日'))say(s,"ヨ");
    else if((d==7||d==9)&&(counter==L'時'||counter==L'日'))say(s,d==7?"シチ":"ク");
    else unit_digit(s,d);
}
static void integer(State *s,int n,int counter){
    if(!n){say(s,counter==L'時'||counter=='.'?"レイ":"ゼロ");return;}
    if(n>=10000){four(s,n/10000,0);say(s,"マン");n%=10000;}
    four(s,n,counter);
}
static void minute(State *s,int n){
    int k=n%10;
    integer(s,n,L'分');
    say(s,n&&(k==0||k==1||k==3||k==4||k==6||k==8)?"プン":"フン");
}
static void hour(State *s,int n){integer(s,n,L'時');say(s,"ジ");}
static void second(State *s,int n){integer(s,n,0);say(s,"ビョー");}
static void year(State *s,int n){integer(s,n,L'年');say(s,"ネン");}
static void month(State *s,int n){
    if(n==4||n==7||n==9)say(s,n==4?"シ":n==7?"シチ":"ク");
    else integer(s,n,0);
    say(s,"ガツ");
}
static void day(State *s,int n,int date){
    static const char *const d[]={"ツイタチ","フツカ","ミッカ","ヨッカ","イツカ",
                                  "ムイカ","ナノカ","ヨーカ","ココノカ","トーカ"};
    if(n==1&&!date)say(s,"イチニチ");
    else if(n>=1&&n<=10)say(s,d[n-1]);
    else if(n==14||n==24)say(s,n==14?"ジューヨッカ":"ニジューヨッカ");
    else if(n==20)say(s,"ハツカ");
    else {integer(s,n,L'日');say(s,"ニチ");}
}
static int valid_date(int y,int m,int d){
    static const byte md[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return m>=1&&m<=12&&d>=1&&d<=md[m-1]+(m==2&&!(y%4)&&(y%100||!(y%400)));
}
static int is_duration_suffix(const byte **p,State *s) {
    if(consume(p,L'間'))say(s,"カン");
    if(consume(p,L'半'))say(s,"ハン");
    if(consume(p,L'後'))say(s,"ゴ");
    else if(consume(p,L'前'))say(s,"マエ");
    return 0;
}
/* If a counter follows the number, absorb it. Restrict phrases like 1:70 and
 * 7:2 to errors rather than producing a plausible but wrong announcement. */
static int number(State *s,int c,const byte **p) {
    int sign=!digit(c);
    if(sign){say(s,c=='+'?"プラス":"マイナス");c=take(p);}
    int n,yy=0;
    int w=field(p,c,8,&n);
    if(w<0)return w;
    c=peek(*p);
    if(c==':'){
        if(sign||w>2||n>23)return KANA_ENUMBER;
        take(p);
        int m=tens_pair(p);
        if(m<0)return m;
        hour(s,n);
        if(m)minute(s,m);
        if(consume(p,':')){
            int z=tens_pair(p);
            if(z<0)return z;
            if(!m)minute(s,0);
            second(s,z);
        }
        if(peek(*p)==':')return KANA_ENUMBER;
        return is_duration_suffix(p,s);
    }
    if(c=='/'||c==0x2044||(c=='-'&&w==4)){
        const byte *q=*p;
        take(&q);
        if(digit(peek(q))){
            int b;
            int t=field(&q,take(&q),8,&b);
            if(t<0)return t;
            if(consume(&q,c)){
                int d;
                int j=field(&q,take(&q),2,&d);
                if(j<0)return j;
                if(sign||w!=4||!n||t>2||!valid_date(n,b,d)||peek(q)==c)return KANA_ENUMBER;
                year(s,n);month(s,b);day(s,d,1);
            }else{
                if(!b||c=='-')return KANA_ENUMBER;
                integer(s,b,0);say(s,"ブンノ");integer(s,n,0);
            }
            *p=q;return 0;
        }
    }
    int decimal=0;
    if(c=='.'){
        const byte *q=*p;
        take(&q);
        if(digit(peek(q))){
            integer(s,n,'.');say(s,"テン");
            do{
                if(++decimal>8)return KANA_ENUMBER;
                unit_digit(s,take(&q)-'0');
            }while(digit(peek(q)));
            const byte *r=q;
            if(consume(&r,'.')&&digit(peek(r)))return KANA_ENUMBER;
            *p=q;
        }
    }
    /* Whitespace between a quantity and its unit is optional. */
    const byte *q=*p;
    while(consume(&q,' ')||consume(&q,0x3000)){}
    c=take(&q);
    if(c<0)return c;
    if(!decimal&&c==L'年'){
        year(s,n);
        const byte *r=q;
        int m;
        if(digit(peek(r))&&field(&r,take(&r),2,&m)>0&&consume(&r,L'月')){
            yy=n; n=m; c=L'月'; q=r;
        }else{
            *p=q;return is_duration_suffix(p,s);
        }
    }
    if(c==L'℃'||c==L'度'||c==L'°'||c=='%'){
        if(!decimal)integer(s,n,0);
        if(c==L'°'&&!consume(&q,'C'))consume(&q,'c');
        say(s,c=='%'?"パーセント":"ド");
    }else if(c==L'秒'||c==L'円'){
        if(!decimal)integer(s,n,0);
        say(s,c==L'秒'?"ビョー":"エン");
    }else if(decimal)return 0;
    else if(c==L'時')hour(s,n);
    else if(c==L'分'){
        const byte *r=q;
        if(consume(&r,L'ノ')&&digit(peek(r))){
            if(!n)return KANA_ENUMBER;
            integer(s,n,0);say(s,"ブンノ");q=r;
        }else minute(s,n);
    }else if(c==L'個'||c==L'回'||c==L'点'){
        integer(s,n,c);say(s,c==L'個'?"コ":c==L'回'?"カイ":"テン");
    }else if(c==L'人'){
        if(n==1||n==2)say(s,n==1?"ヒトリ":"フタリ");
        else {integer(s,n,c);say(s,"ニン");}
    }else if(c==L'月'){
        if(!n||n>12)return KANA_ENUMBER;
        month(s,n);
        const byte *r=q;
        if(digit(peek(r))){
            int d;
            int j=field(&r,take(&r),2,&d);
            if(j>0&&consume(&r,L'日')){
                if(!valid_date(yy,n,d))return KANA_ENUMBER;
                day(s,d,1);q=r;
            }
        }
    }else if(c==L'日')day(s,n,0);
    else if(c==L'行'){integer(s,n,0);say(s,"ギョー");}
    else {integer(s,n,0);return 0;}
    *p=q;
    if(c==L'時'||c==L'分'||c==L'秒'||c==L'日'||c==L'月'||c==L'年')
        return is_duration_suffix(p,s);
    return 0;
}
