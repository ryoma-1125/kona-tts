/* SPDX-License-Identifier: Apache-2.0 */
/* Command line demonstration. host.c is not compiled into the microcontroller. */
#ifdef KONA_INTEGER
#include "../m0/voice.h"
#define SAMPLE_RATE 12000u
#else
#include "voice.h"
#define SAMPLE_RATE 24000u
#endif
#include "kana/kana.h"
#include "kanji/kanji.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct file { FILE *f; unsigned samples; int failed; };
static void emit(const short *x, int n, void *opaque) {
    struct file *b=opaque;
    if(n!=128||fwrite(x,sizeof(short),n,b->f)!=(size_t)n)b->failed=1;
    b->samples+=n;
}
static void le(FILE *f,unsigned v,int n) { for(int j=0;j<n;++j){fputc(v&255,f);v>>=8;} }
static void header(FILE *f,unsigned len) {
    fseek(f,0,SEEK_SET);
    fwrite("RIFF",1,4,f);le(f,36+len*2,4);fwrite("WAVEfmt ",1,8,f);le(f,16,4);le(f,1,2);le(f,1,2);
    le(f,SAMPLE_RATE,4);le(f,SAMPLE_RATE*2,4);le(f,2,2);le(f,16,2);fwrite("data",1,4,f);le(f,len*2,4);
}
int main(int argc,char **argv) {
    if(argc!=3){fprintf(stderr,"usage: %s 'text' new.wav\n",argv[0]);return 1;}
    char marked[1024]; const char *str=argv[1];
#ifndef G_KANA_ONLY
    int l=kanji_read(str,marked,sizeof marked);
    if(l<0){fprintf(stderr,"kanji_read: %d\n",l);return 1;}
    str=marked;
#else
    (void)marked;
#endif
    unsigned char ids[224],acc[224];
    int n=kana_parse(str,ids,acc,224);
    if(n<0){fprintf(stderr,"kana_parse: %d\n",n);return 1;}
    void *work=malloc(g_bytes());
    if(!work)return 1;
    memset(work,0xa5,g_bytes());
    struct file out={fopen(argv[2],"wbx"),0,0};
    if(!out.f){perror(argv[2]);free(work);return 1;}
    header(out.f,0);
    int rc=g_say(work,argv[1],emit,&out);
    header(out.f,out.samples);
    if(ferror(out.f))out.failed=1;
    if(fclose(out.f))out.failed=1;
    free(work);
    if(rc||out.failed){fprintf(stderr,"g_say: %d, IO: %d\n",rc,out.failed);return 1;}
    printf("%s\n%u samples, workspace %u B\n",str,out.samples,g_bytes());
    return 0;
}
