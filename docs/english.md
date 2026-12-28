# kona-tts

**13,458 bytes from UTF-8 input to Japanese speech on the original Arduino Nano.** The compact firmware includes a 1,050-kanji reader, pitch rules, a small acoustic model, waveform synthesis, serial input and PWM output. It needs no SD card, external speech IC or network connection.

The figures below come from compiled applications running in an AVR instruction simulator. Physical boards, output circuits and loudspeakers have yet to be tested. These are dedicated applications. UART, Timer1 and Timer2 are in use and Timer0 interrupts are disabled.

| Build | Target at 16 MHz | Flash | Static RAM + observed peak stack | Kanji |
|---|---|---:|---:|---:|
| Compact | ATmega168 or ATmega328P | 13,458 B | 268 + 470 B | 1,050 |
| Standard | ATmega328P | 28,718 B | 557 + 592 B | 1,522 |

The Flash figures exclude the bootloader. Stack figures are observations on five sentences. For a reproducible check see the [measurements](measurements.md) and [build instructions](build.md).

## Listen without a board

Download a single HTML file from the [release](https://github.com/ryoma-1125/kona-tts/releases/latest) and open it in a recent browser. Each page works offline, including the WAV export.

- [Compact Nano demo](https://github.com/ryoma-1125/kona-tts/releases/latest/download/kona-tts-atmega168.html) and [standard Nano demo](https://github.com/ryoma-1125/kona-tts/releases/latest/download/kona-tts-atmega328p.html) execute an AVR-GCC build of the application without the Arduino core. They convert the duty-cycle values to 8 kHz mono audio. Both matched the corresponding Arduino builds sample-for-sample on the five test sentences.
- [Browser voice G](https://github.com/ryoma-1125/kona-tts/releases/latest/download/kona-tts.html) runs directly in JavaScript at 24 kHz with editable readings and adjustable speed and pitch.

## Use with a board

1. Extract the [Arduino source ZIP](https://github.com/ryoma-1125/kona-tts/releases/latest/download/kona-tts-arduino.zip). Open the entire sketch folder in Arduino IDE. Use `KonaTTS168` for the compact build or `KonaTTS` for the standard one. Select the matching board and processor.
2. Use a suitable PWM filter and amplifier on D3. Do not drive speakers or headphones directly from a GPIO pin.
3. Upload the sketch and open the serial monitor at 38,400 baud, 8N1. After `READY`, send a short line such as `気温は23度です。` with a newline. Wait for `OK` or `ERR` before sending another line.
4. Keep lines within 95 bytes for compact or 127 bytes for standard. If the reader reports `ERR 3`, replace unsupported characters with kana.

An [Arm C99 port](../arm/README.md) includes an integer Cortex-M0+ implementation and three Cortex-M4F dictionary sizes. Their linked library sizes exclude board startup and audio drivers. The generated `probe.bin` files are for measurement only.

Project code and newly trained models are available under [Apache-2.0](../LICENSE). See [NOTICE](../NOTICE) and [provenance](provenance.md) for attribution and third-party terms.
