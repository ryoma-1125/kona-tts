/* SPDX-License-Identifier: Apache-2.0 */
#ifndef TINY_JA_KANJI_H
#define TINY_JA_KANJI_H
#ifdef __cplusplus
extern "C" {
#endif

/* Convert UTF-8 Japanese text into UTF-8 kana with optional prosody marks.
   The output and input must be disjoint. capacity includes the trailing NUL.
   Success returns the byte length excluding that NUL. Negative values mean
   failure; when writable, out is an empty string after an error.
   No heap, OS services or writable global state required. */
enum {
    KANJI_INVALID = -10,      /* invalid pointer, capacity, or UTF-8 */
    KANJI_UNKNOWN = -11,      /* no reading; replace the input character with kana */
    KANJI_NO_SPACE = -12      /* output including NUL would exceed capacity */
};
int kanji_read(const char *text, char *out, int capacity);

#ifdef __cplusplus
}
#endif
#endif
