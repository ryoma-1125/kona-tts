// SPDX-License-Identifier: Apache-2.0
/*
 * kona-tts | ATmega328P, 16 MHz
 * Serial Monitor at 38400 baud, Newline. Wait for READY before sending a
 * short UTF-8 line and wait for OK or ERR before sending the next line.
 * D3 is PWM. Use a suitable external audio circuit.
 * The firmware owns the UART and timers 1 and 2. Timer 0 interrupts are off.
 */
extern "C" void tts_device(void);
void setup() { tts_device(); }
void loop() {}
