#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# Native command-line demos for a little-endian host. No board is accessed.
set -eu
cd "$(dirname "$0")"
mkdir -p out/host
compile(){
  id=$1; dict=$2; shift 2
  "${CC:-cc}" -std=c99 -O2 -ffp-contract=off -DKONA_HOST_SQRT "-DKANJI_DATA=\"$dict.inc\"" \
    m4f/host.c m4f/kana/kana.c m4f/kanji/kanji.c "$@" -lm -o "out/host/$id"
}
compile M0-small dict-small -DKONA_INTEGER m0/m0.c m0/dsp/dsp.c
compile M4F-small dict-small m4f/voice.c
compile M4F-medium dict-medium m4f/voice.c
compile M4F-large dict m4f/voice.c
