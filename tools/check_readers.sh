#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
for p in 328p 168;do
 opt=
 test "$p" != 168 || opt=-DAVR_TEST_SMALL
 clang -std=c99 -Wall -Wextra -Werror -O2 -fsanitize=undefined,bounds -fsanitize-trap=all $opt tools/avr/reader_test.c -o "build/harness-$p"
 "build/harness-$p"
done
