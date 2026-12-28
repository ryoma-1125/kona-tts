#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# Compare an Arduino IDE application, a phoneme probe and unthrottled synthesis.
set -eu
cd "$(dirname "$0")/.."
./tools/arduino.sh
compile(){
  suffix="$1"; shift
  avr-gcc -mmcu="$mcu" -std=gnu99 -DF_CPU=16000000UL -ffunction-sections -fdata-sections \
    -flto -Os -fno-math-errno -Wall -Wextra -Werror -Wl,--gc-sections,--relax \
    -o "build/$suffix-$id.elf" -I"$dir" "$@"
}
for id in 168 compact-328p 328p; do
  mcu=atmega${id#compact-}
  if [ "$id" != 328p ]; then dir=arduino/KonaTTS168; else dir=arduino/KonaTTS; fi
  compile probe "$dir/device.c" "$dir/reader.c" tools/avr/tone.c
  compile raw tools/avr/raw.c "$dir/voice.c"
  node tools/avr/check_elf.mjs "$id"
done
