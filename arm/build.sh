#!/bin/sh
# Build libraries and linked size probes only. No hardware access.
set -eu
cd "$(dirname "$0")"

c="arm-none-eabi"
base="-mthumb -std=c99 -ffreestanding -fno-builtin -fno-unwind-tables -ffunction-sections -fdata-sections -fno-inline-functions-called-once"
build(){
 id=$1;cpu=$2;dict=$3;target=$4;shift 4
 dir=out/$id
 mkdir -p "$dir"
 objects=""
 for f in "$@" m4f/kana/kana.c m4f/kanji/kanji.c;do
  o="$dir/$(basename "$f" .c).o"
  "$c-gcc" $base $cpu -c "$f" "-DKANJI_DATA=\"$dict.inc\"" -o "$o"
  objects="$objects $o"
 done
 "$c-ar" rcsD "$dir/libg.a" $objects
 "$c-gcc" $cpu -nostdlib -Wl,--gc-sections,--build-id=none -T"$target/layout.ld" $objects -lgcc -o "$dir/probe.elf"
 "$c-objcopy" -O binary "$dir/probe.elf" "$dir/probe.bin"
 test -z "$("$c-nm" -u "$dir/probe.elf")"
 wc -c "$dir/probe.bin"
}
fast="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -Os -fno-math-errno -ffp-contract=off -fno-asynchronous-unwind-tables"
build M4F-small "$fast" dict-small m4f m4f/voice.c
build M4F-medium "$fast" dict-medium m4f m4f/voice.c
build M4F-large "$fast" dict m4f m4f/voice.c
build M0-small "-mcpu=cortex-m0plus -mthumb -mfloat-abi=soft -Oz" dict-small m0 m0/m0.c m0/dsp/dsp.c
