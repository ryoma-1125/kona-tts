// SPDX-License-Identifier: Apache-2.0
#ifndef TINY_AVR_READER_H
#define TINY_AVR_READER_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum read_result { JA_BAD_ARG=-1, JA_UTF8=-2, JA_UNSUPPORTED=-3, JA_EMPTY=-4, JA_FULL=-5, JA_NUMBER=-6, JA_MARK=-7 };
/* Input: NUL-terminated UTF-8 in RAM. Output: nonoverlapping RAM area,
 * one byte per phone with stress in bits 7:6, id in bits 5:0.
 * Return BOS..EOS count (including punctuation and both endpoints), or
 * negative on error. Never use phones after an error. */
int16_t read_ja(const char *text,uint8_t *phones,uint8_t cap);
#ifdef __cplusplus
}
#endif
#endif
