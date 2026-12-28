# SPDX-License-Identifier: Apache-2.0
"""Check desktop synthesis and, if present, the size probes from arm/build.sh."""
from pathlib import Path
import hashlib, json, subprocess, tempfile, wave

root = Path(__file__).resolve().parents[1]
out = root / 'arm/out'
subprocess.run([root / 'arm/host.sh'], check=True)
data = json.loads((root / 'docs/measurements/arm.json').read_text())['probes']
with tempfile.TemporaryDirectory() as folder:
    for name, spec in data.items():
        binary = out / name / 'probe.bin'
        if binary.exists():
            blob = binary.read_bytes()
            assert len(blob) <= 50000
            exact = hashlib.sha256(blob).hexdigest() == spec['sha256']
            print(name, len(blob), 'linked bytes, reference binary match:', exact)
        cases = spec.get('runs', [data['M4F-large']])
        for i, case in enumerate(cases):
            target = Path(folder) / f'{name}-{i}.wav'
            subprocess.run([out / 'host' / name, case['input'], target],
                           stdout=subprocess.DEVNULL, check=True)
            with wave.open(str(target), 'rb') as wav:
                assert wav.getnchannels() == 1 and wav.getsampwidth() == 2
                assert wav.getframerate() == case.get('rate_Hz', 24000)
                assert wav.getnframes() == case['samples']
                pcm = wav.readframes(wav.getnframes())
                assert hashlib.sha256(pcm).hexdigest() == case['pcm_sha256'], (name, i)
            if name == 'M0-small' and i == 2:
                assert target.read_bytes() == (root / 'samples/m0/sensor.wav').read_bytes()
        if name == 'M4F-large':
            target = Path(folder) / 'letter.wav'
            subprocess.run([out / 'host' / name, '白い封筒に、切手を貼ってください。', target],
                           stdout=subprocess.DEVNULL, check=True)
            assert target.read_bytes() == (root / 'samples/m4f/letter.wav').read_bytes()
        print(name, 'host PCM OK')
