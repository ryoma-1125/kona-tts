#!/bin/sh
# Compile the bare AVR applications used by the simulator. No Arduino core,
# bootloader, host paths or debug sections are included in the ROM.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/avr
compile(){
  label="$1"; mcu="$2"; max="$3"; capacity="$4"
  folder="arduino/$label"
  prefix="build/avr/$mcu"
  avr-gcc -mmcu="$mcu" -std=gnu99 -DF_CPU=16000000UL -ffunction-sections -fdata-sections \
    -flto -Os -fno-math-errno -Wall -Wextra -Werror -Wl,--gc-sections,--relax,-Map,"$prefix.map" \
    "$folder/device.c" "$folder/reader.c" "$folder/voice.c" -o "$prefix.elf"
  avr-objcopy -O binary -R .eeprom "$prefix.elf" "$prefix.bin"
  avr-nm -S -n "$prefix.elf" > "$prefix.sym"
  if grep -Eq 'timer0_millis|timer0_fract|Arduino\.h|core\.a\(' "$prefix.map"; then
    echo 'Unexpected Arduino core reference in the standalone simulator build.' >&2
    exit 1
  fi
  n=$(wc -c <"$prefix.bin" | tr -d ' ')
  test "$n" -le "$max"
  used=$(avr-size -A "$prefix.elf" | awk '$1==".data" || $1==".bss" || $1==".noinit" {x+=$2} END {print x+0}')
  test "$used" -lt "$capacity"
  printf '{"rom":%s,"ram":%s}\n' "$n" "$used" > "$prefix.json"
  echo "$mcu: $n bytes flash, $used bytes static RAM"
}
compile KonaTTS168 atmega168 14336 1024
compile KonaTTS atmega328p 30720 2048
