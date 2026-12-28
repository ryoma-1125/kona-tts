/* SPDX-License-Identifier: Apache-2.0 */
/* Profile a pre-packed phone sequence with no UART, rate limiter, or FIFO.
 * The host emulator supplies the sequence by replacing global bytes at boot.
 * This is a test harness, not the playback firmware. */
#include <avr/io.h>
#include "voice.h"
uint8_t raw_input[161] __attribute__((section(".noinit")));
static void collect(uint8_t v){OCR2B=v;}
int main(void){
    if(raw_input[0]&&raw_input[0]<=160){
        GPIOR0=1;
        voice_play(raw_input+1,raw_input[0],collect);
    }
    GPIOR0=2;
    for(;;){}
}
