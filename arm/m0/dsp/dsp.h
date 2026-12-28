/* SPDX-License-Identifier: Apache-2.0 */
#ifndef G_DSP12_H
#define G_DSP12_H
#ifdef __cplusplus
extern "C" {
#endif

/* All state is owned by the caller. 3,080 bytes, alignment 4 on ARMv6-M. */
typedef struct {
    int z[512], overlap[128];
    short pulse[128], noise[128];
    unsigned phase, rng;
} Dsp;

/* Reset before every utterance. Each block consumes 64 signed Q8.8 dB
 * entries (44 periodic bands followed by 20 noise bands) and two Q8 Hz
 * pitch knots. Output: 128 signed 16-bit samples at 12 kHz, one hop late.
 * There must be at least one silent trailing frame. */
void dsp_init(Dsp *d);
void dsp_block(Dsp *d, const short *spectrum, unsigned hz0, unsigned hz1, short *pcm);

#ifdef __cplusplus
}
#endif
#endif
