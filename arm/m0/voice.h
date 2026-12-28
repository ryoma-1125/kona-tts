/* SPDX-License-Identifier: Apache-2.0 */
#ifndef G_SPEECH_H
#define G_SPEECH_H
#ifdef __cplusplus
extern "C" {
#endif
/* Each instance uses caller-supplied workspace, aligned to 4 bytes.
 * No heap, mutable globals, files, floating-point library or OS calls.
 * G is a 12 kHz mono signed 16-bit PCM synthesizer.
 * sink() must consume or copy its 128-sample block before returning.
 * Return 0 on success; negative on bad input, unsupported symbols or length.
 * The UTF-8 input uses kanji or phonetic kana, with supported numbers and units.
 */
typedef void (*g_sink)(const short *pcm, int n, void *opaque);
unsigned g_bytes(void);
int g_say(void *work, const char *text, g_sink sink, void *opaque);
#ifdef __cplusplus
}
#endif
#endif
