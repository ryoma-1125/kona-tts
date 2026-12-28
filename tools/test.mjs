// SPDX-License-Identifier: Apache-2.0
// No serial port, device or network needed. Run ./tools/firmware.sh first.
import assert from 'node:assert/strict';
import {readFileSync as read} from 'node:fs';
import {createHash} from 'node:crypto';
import {build} from 'esbuild';
import {create} from '../web/sound.mjs';
const sha = b => createHash('sha256').update(b).digest('hex');
const data = f => JSON.parse(read(f, 'utf8'));
const engine = create(read('web/voice.bin'), read('web/reader.bin'));
const example = data('docs/measurements/avr-168.json').rows[0].text;
const reading = engine.read(example);
assert.match(reading, /マイナスサンテンゴド/);
const pcm = engine.audio(reading);
const reference = read('samples/web/sensor.wav');
assert.equal(reference.readUInt32LE(24), 24000);
assert.equal(44 + pcm.length * 2, reference.length);
let delta = 0;
for (const [i,v] of pcm.entries()) {
  const sample = Math.round(32767 * Math.max(-1, Math.min(1, v)));
  delta = Math.max(delta, Math.abs(reference.readInt16LE(44 + i*2) - sample));
}
assert(delta <= 2, 'Unexpected change in G voice');
for (const [text,part] of [
  ['1/4を小数にすると、0.25です。','ヨンブンノイチ'],
  ['1/4に集合しましょう。','イチガツヨッカ'],
  ['2³は8です。','ニノサンジョー']
]) assert(engine.read(text).replace(/['/]/g,'').includes(part));
console.log('Web G voice and reading OK, '+pcm.length+' samples');

await build({entryPoints:['demos/machine.mjs'],format:'esm',bundle:true,outfile:'build/machine.mjs'});
const {board} = await import('../build/machine.mjs');
for (const id of ['168','328p']) {
  const file = 'build/avr/atmega'+id;
  const test = data('docs/measurements/avr-'+id+'.json');
  const {rom,ram} = data(file+'.json');
  const bytes = read(file+'.bin');
  assert.equal(bytes.length, rom);
  assert(rom <= test.limit);
  const send = board(bytes, id==='168', ram);
  let count = 0, free = Infinity;
  for (const r of test.rows) {
    const audio = send(r.text);
    assert.equal(audio.response,'OK');
    assert(audio.available > 0 && audio.low > 1950 && audio.high < 2050);
    assert.equal(sha(audio.pcm), r.pcmSHA256, r.file);
    const wav = read('samples/'+id+'/'+r.file);
    assert.equal(sha(wav), r.wavSHA256);
    assert.equal(wav.length,44 + 2*audio.pcm.length);
    for (const [i,v] of audio.pcm.entries()) {
      assert.equal(wav.readInt16LE(44 + 2*i),(v-128)*256);
    }
    count += audio.pcm.length;
    free = Math.min(free,audio.available);
  }
  for (const {s,code} of test.negative) {
    const rejected = send(s);
    assert.equal(rejected.response, 'ERR '+code);
    assert.equal(rejected.pcm.length,0);
  }
  console.log(test.architecture+' standalone OK, '+count+' samples, '+free+' bytes free, '+test.negative.length+' invalid inputs rejected');
}
