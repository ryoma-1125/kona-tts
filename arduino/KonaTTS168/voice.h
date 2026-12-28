// SPDX-License-Identifier: Apache-2.0
#ifndef JAPANESE_VOICE_H
#define JAPANESE_VOICE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* 8 kHz, unsigned 8-bit mono, silence = 128. Input bytes: accent<<6 | phone. */
void voice_play(const uint8_t *phones, uint8_t count, void (*put)(uint8_t));
#ifdef __cplusplus
}
#endif
#endif
