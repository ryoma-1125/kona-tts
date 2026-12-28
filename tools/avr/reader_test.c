/* SPDX-License-Identifier: Apache-2.0 */
/* Host-only UTF-8 reader checks. */
#ifdef AVR_TEST_SMALL
#include "../../arduino/KonaTTS168/reader.c"
#define LIMIT 104
#else
#include "../../arduino/KonaTTS/reader.c"
#define LIMIT 160
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int sequence(const char *text,byte *b){
    return read_ja(text,b,LIMIT);
}
static void compare(const char* text,const char* kana_text){
    byte a[LIMIT],b[LIMIT],phones[LIMIT+2];
    int x=sequence(text,a),y=sequence(kana_text,b),i=0,j=0;
    if(x<=0||y<=0){fprintf(stderr,"unexpected error %s %d, %s %d\n",text,x,kana_text,y);assert(0);}
    while(i<x&&j<y){
        if(a[i]==SEP){i++;continue;}
        if(b[j]==SEP){j++;continue;}
        if((a[i]&63)!=(b[j]&63)){
            fprintf(stderr,"mismatch %s [%d]=%u %s [%d]=%u\n",text,i,a[i]&63,kana_text,j,b[j]&63);
            assert(0);
        }
        i++;j++;
    }
    assert(i==x&&j==y);
    for(int k=0;k<=x;k++){
       memset(phones,0xa5,sizeof phones);
       int code=read_ja(text,phones+1,(byte)k); if(code!=(k==x?x:JA_FULL)){fprintf(stderr,"bounds %s cap=%d got=%d expected=%d\n",text,k,code,k==x?x:JA_FULL);assert(0);}
       assert(phones[0]==0xa5&&phones[k+1]==0xa5);
    }
}
static void bad(const char *text,int expected){
    byte a[LIMIT];int n=sequence(text,a);
    if(n!=expected){fprintf(stderr,"unexpected status %s %d, expected %d\n",text,n,expected);assert(0);}
}
static void test(void){
    compare("こんにちは、初めまして。","コンニチワ、ハジメマシテ。");
    compare("今日はいい天気ですね。","キョーワイイテンキデスネ。");
    compare("朝ごはん","アサゴハン");
    compare("音が聞こえますか？","オトガキコエマスカ？");
    compare("音声合成のテストです。","オンセーゴーセーノテストデス。");
    compare("現在の温度は23.5度です。","ゲンザイノオンドワニジューサンテンゴドデス。");
    compare("気温は−3.5℃、湿度は68%です。","キオンワマイナスサンテンゴド、シツドワロクジューハチパーセントデス。");
#ifndef AVR_TEST_SMALL
    compare("センサーの電圧は3.3Vです。","センサーノデンアツワサンテンサンボルトデス。");
#endif
    compare("タイマーを3分に設定します。","タイマーオサンプンニセッテーシマス。");
    compare("残り5分です。","ノコリゴフンデス。");
    compare("3分後にお知らせします。","サンプンゴニオシラセシマス。");
    compare("１時間２分３秒","イチジカンニフンサンビョー");
    compare("7:04","シチジヨンプン");
    compare("０８：０５：０７","ハチジゴフンナナビョー");
    compare("14:00","ジューヨジ");
#ifndef AVR_TEST_SMALL
    compare("2026年12月28日","ニセンニジューロクネンジューニガツニジューハチニチ");
    compare("1/4を小数にすると、0.25です。","ヨンブンノイチオショースーニスルト、レイテンニゴデス。");
#endif
    compare("6回、8回、10回、100回","ロッカイ、ハッカイ、ジュッカイ、ヒャッカイ");
    compare("1個、2個、3個、4個","イッコ、ニコ、サンコ、ヨンコ");
    compare("300、600、800、3000、8000","サンビャク、ロッピャク、ハッピャク、サンゼン、ハッセン");
    compare("温度は25°Cです。","オンドワニジューゴドデス。");
    compare("初代ナノで日本語を読みます。","ショダイナノデニホンゴオヨミマス。");
#ifndef AVR_TEST_SMALL
    compare("1人、2人、4人","ヒトリ、フタリ、ヨニン");
#endif
    bad("🙂",JA_UNSUPPORTED);bad("あ🙂い",JA_UNSUPPORTED);
    bad("\xc0\x80",JA_UTF8);bad("\xe3\x81",JA_UTF8);bad("\xed\xa0\x80",JA_UTF8);
    bad("\xf4\x90\x80\x80",JA_UTF8);bad("23:60",JA_NUMBER);bad("23:02:98",JA_NUMBER);
#ifndef AVR_TEST_SMALL
    bad("1/0",JA_NUMBER);
#endif
    bad("12345",JA_NUMBER);bad("ー",JA_MARK);bad("？？？",JA_EMPTY);
    bad("",JA_EMPTY);bad("おは\x81",JA_UTF8);bad("123.2345678",JA_NUMBER);
    byte trial[162];char input[111];unsigned seed=3493001;
    for(unsigned t=0;t<120000;t++){
        int n=t%110;
        for(int idx=0;idx<n;idx++){
            seed=seed*1664525u+1013904223u;
            input[idx]=(char)(t%2?seed>>24:(unsigned)"0123456789%-+/.: "[seed%17]);
        }
        input[n]=0;
        int cap=seed%(LIMIT+1);
        trial[0]=trial[cap+1]=0xa5;
        int k=read_ja(input,trial+1,(byte)cap);
        assert(k<0||(k>=4&&k<=cap));
        assert(trial[0]==0xa5&&trial[cap+1]==0xa5);
    }
    int count=0;
    for(H16 k=0x4e00;k<0xa000;k++){
#ifdef AVR_TEST_SMALL
        if(lookup(k,1)){
#else
        H16 idx;
        if(find(k,&idx)){
#endif
            char text[]={(char)(224|(k>>12)),(char)(128|(k>>6&63)),(char)(128|(k&63)),0};
            int n=sequence(text,trial);
            if(n<=0){fprintf(stderr,"Kanji U+%04x %s failed with %d\n",k,text,n);assert(0);}
            assert(trial[0]==BOS&&trial[n-2]==PAUSE&&trial[n-1]==EOS);
            ++count;
        }
    }
    #ifdef AVR_TEST_SMALL
    assert(count==1050);
#else
    assert(count==1522);
#endif
    printf("host tests OK: %d kanji, 120000 bounded fuzz cases, paired readings, malformed UTF-8 and numeric errors\n",count);
}
int main(int argc,char **argv){
    if(argc==1){test();return 0;}
    for(int i=1;i<argc;i++){
        byte a[LIMIT];int n=sequence(argv[i],a);
        printf("%d",n);
        for(int j=0;j<n;j++)printf(" %u",a[j]);
        putchar('\n');
    }
    return 0;
}
