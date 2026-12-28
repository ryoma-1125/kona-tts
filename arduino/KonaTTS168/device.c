// SPDX-License-Identifier: Apache-2.0
/* Stand-alone ATmega168 at 16 MHz. No Arduino core or heap required.
 * The D3 signal is the duty cycle of timer 2, not a speaker driver.
 * Send one UTF-8 line over UART only after READY or OK/ERR.
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "reader.h"
#include "voice.h"

#if F_CPU != 16000000UL
#error "This board profile assumes 16 MHz"
#endif

#define TEXT_SIZE 96
#define MAX_PHONES 104
static char line[TEXT_SIZE];
static uint8_t phones[MAX_PHONES];
static void serial_p(PGM_P p){
    uint8_t c;
    while((c=pgm_read_byte(p++))!=0){
        while(!(UCSR0A & _BV(UDRE0))){}
        UDR0=c;
    }
}
#define tx(x) serial_p(PSTR(x))
static void serial_error(uint8_t e){

    tx("ERR ");
    if(e==10){tx("10");}
    else{
        while(!(UCSR0A & _BV(UDRE0))){}
        UDR0=(uint8_t)('0'+e);
    }
    tx("\r\n");
}
static int16_t receive(void){
    uint8_t n=0,bad=0;
    for(;;){
        uint8_t flags;
        do{flags=UCSR0A;}while(!(flags&_BV(RXC0)));
        uint8_t c=UDR0;
        if(flags&(_BV(DOR0)|_BV(FE0)|_BV(UPE0)))bad=9;
        if(c=='\n'||c=='\r'){
            if(!n&&!bad)continue;
            if(bad)return -(int16_t)bad;
            line[n]=0;
            return read_ja(line,phones,MAX_PHONES);
        }
        if(!c)bad=2;
        if(n>=TEXT_SIZE-1)bad=8;
        else line[n++]=(char)c;
    }
}

#ifdef MEASURE_UNTHROTTLED
static void output(uint8_t v){OCR2B=v;}
static uint8_t play(uint8_t n){GPIOR0=1;voice_play(phones,n,output);GPIOR0=2;return 0;}
#else
static volatile uint8_t fifo[64],head,tail,underrun,draining;
ISR(TIMER1_COMPA_vect){
    uint8_t t=tail;
    if(t!=head){
        OCR2B=fifo[t];tail=(t+1)&63;
    }else{
        OCR2B=128;
        if(draining)TIMSK1=0;
        else underrun=1;
    }
}
static void start(void){
    TCNT1=0;
    TIFR1=_BV(OCF1A);
    TIMSK1=_BV(OCIE1A);
    TCCR1B=_BV(WGM12)|_BV(CS10);
}
static void output(uint8_t v){
    uint8_t h=head,next=(h+1)&63;
    while(next==tail){}
    fifo[h]=v;head=next;
    if(next==48&&!TIMSK1)start();
}
static uint8_t play(uint8_t n){
    head=tail=underrun=draining=0;
    voice_play(phones,n,output);
    cli();
    draining=1;
    if(!TIMSK1&&head!=tail)start();
    sei();
    while(TIMSK1){}
    TCCR1B=0;
    return underrun?10:0;
}
#endif
int main(void){
    cli();
    /* This dedicated firmware does not call delay() or millis(). */
    TIMSK0=0;
    /* Standard speed 38400 baud, actual 38461.5 baud. */
    UCSR0A=0;UBRR0H=0;UBRR0L=25;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    DDRD|=_BV(DDD3);
    TCCR2A=_BV(COM2B1)|_BV(WGM21)|_BV(WGM20);
    OCR2B=128;
    TCCR2B=_BV(CS20);
    TCCR1A=TCCR1B=TIMSK1=0;
    OCR1A=1999;
    sei();
    tx("READY\r\n");
    for(;;){
        int16_t n=receive();
        if(n<0){serial_error((uint8_t)-n);continue;}
        tx("PLAY\r\n");
        uint8_t e=play((uint8_t)n);
        if(e)serial_error(e);
        else tx("OK\r\n");
    }
}
