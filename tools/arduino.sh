#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# Build only. Does not detect, connect to or upload to a board.
set -eu
cd "$(dirname "$0")/.."
cli="${ARDUINO_CLI:-arduino-cli}"
compile(){
  dir="$PWD/build/ide/$1"
  mkdir -p "$dir"
  "$cli" compile --jobs 2 --fqbn "$2" --build-path "$dir" "arduino/$3"
}
compile first arduino:avr:nano:cpu=atmega168 KonaTTS168
compile compact-nano arduino:avr:nano:cpu=atmega328 KonaTTS168
compile compact-old arduino:avr:nano:cpu=atmega328old KonaTTS168
compile compact-uno arduino:avr:uno KonaTTS168
cmp build/ide/compact-nano/KonaTTS168.ino.hex build/ide/compact-old/KonaTTS168.ino.hex
cmp build/ide/compact-nano/KonaTTS168.ino.hex build/ide/compact-uno/KonaTTS168.ino.hex
compile nano arduino:avr:nano:cpu=atmega328 KonaTTS
compile old arduino:avr:nano:cpu=atmega328old KonaTTS
compile uno arduino:avr:uno KonaTTS
cmp build/ide/nano/KonaTTS.ino.hex build/ide/old/KonaTTS.ino.hex
cmp build/ide/nano/KonaTTS.ino.hex build/ide/uno/KonaTTS.ino.hex
