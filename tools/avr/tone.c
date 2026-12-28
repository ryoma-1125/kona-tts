/* SPDX-License-Identifier: Apache-2.0 */
/* Emulator-only smoke test. Encode phones deterministically in PCM to
 * check the serial receiver, FIFO, packed phone order, and sample clock. */
#include "voice.h"
void voice_play(const uint8_t *phones,uint8_t count,void (*put)(uint8_t)){
 for(uint8_t k=0;k<count;k++)put(phones[k]);
}
