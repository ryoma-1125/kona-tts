/* SPDX-License-Identifier: Apache-2.0 */
#ifndef CHIBI_EMBEDDED_KANA_H
#define CHIBI_EMBEDDED_KANA_H

#ifdef __cplusplus
extern "C" {
#endif

enum kana_error {
    KANA_EARG    = -1, /* null pointer, identical output pointers, or negative cap */
    KANA_EUTF8   = -2, /* invalid or truncated UTF-8 */
    KANA_ECHAR   = -3, /* unsupported character, kanji, or unit */
    KANA_EEMPTY  = -4, /* no pronounceable mora */
    KANA_ECAP    = -5, /* too few entries in either output array */
    KANA_ENUMBER = -6, /* malformed number, unsupported magnitude, or invalid time */
    KANA_EMARK   = -7  /* misplaced pitch mark or lengthening mark */
};

/* text: NUL-terminated UTF-8. Use phonetic kana, e.g. ワ and エ for particles.
 * ids and pitch: non-overlapping writable arrays of at least cap bytes each,
 * independent of text. No terminator is written after the returned length.
 * On success returns the shared length including BOS (1), final punctuation
 * (5/6/7), and EOS (2). Phone IDs match web/voice.mjs, before devoicing.
 * Pitch: 0 boundary, 1 low, 2 high, 3 high then drop. On error the return value
 * is negative. Ignore both output arrays on error. No allocation or mutable
 * global state is used; the function is reentrant. */
int kana_parse(const char *text, unsigned char *ids, unsigned char *pitch, int cap);

#ifdef __cplusplus
}
#endif
#endif
