# SPDX-License-Identifier: Apache-2.0
"""Exercise g_bytes and g_say in the actual linked Arm probes, without board I/O."""
import hashlib
import json
from pathlib import Path
import wave

import unicorn as uc
from unicorn import arm_const as reg
from elftools.elf.elffile import ELFFile

ROOT = Path(__file__).resolve().parents[2]
FLASH, RAM, GATE, TEXT = 0x08000000, 0x20000000, 0x10010000, 0x10020000
CALLBACK = GATE + 8
ARGS = [reg.UC_ARM_REG_R0, reg.UC_ARM_REG_R1, reg.UC_ARM_REG_R2, reg.UC_ARM_REG_R3]


def render(folder, integer, text):
    with (folder / 'probe.elf').open('rb') as f:
        elf = ELFFile(f)
        symbols = elf.get_section_by_name('.symtab')
        addresses = {n: symbols.get_symbol_by_name(n)[0]['st_value']
                     for n in ('g_bytes', 'g_say')}
        segments = [s for s in elf.iter_segments() if s['p_type'] == 'PT_LOAD']
        assert len(segments) == 1 and segments[0]['p_vaddr'] == FLASH
        image = segments[0].data()
    assert image == (folder / 'probe.bin').read_bytes() and len(image) <= 50000
    cpu = uc.Uc(uc.UC_ARCH_ARM, uc.UC_MODE_THUMB | uc.UC_MODE_MCLASS)
    cpu.ctl_set_cpu_model(reg.UC_CPU_ARM_CORTEX_M0 if integer else reg.UC_CPU_ARM_CORTEX_M4)
    capacity = 8192 if integer else 16384
    cpu.mem_map(FLASH, 65536, uc.UC_PROT_READ | uc.UC_PROT_EXEC)
    cpu.mem_map(GATE, 4096, uc.UC_PROT_READ | uc.UC_PROT_EXEC)
    cpu.mem_map(TEXT, 4096, uc.UC_PROT_READ)
    cpu.mem_map(RAM, capacity, uc.UC_PROT_READ | uc.UC_PROT_WRITE)
    cpu.mem_write(FLASH, image)
    cpu.mem_write(CALLBACK, bytes.fromhex('7047'))  # bx lr
    cpu.mem_write(TEXT, text.encode('utf-8') + bytes(1))
    cpu.mem_write(RAM, bytes([165]) * capacity)
    top = RAM + capacity
    cpu.reg_write(reg.UC_ARM_REG_SP, top)
    cpu.reg_write(reg.UC_ARM_REG_XPSR, 0x01000000)
    audio = bytearray()

    def collect(m, address, size, _):
        p, count, tag = [m.reg_read(r) for r in ARGS[:3]]
        assert count == 128 and tag == 42 and RAM <= p <= top - 2 * count
        audio.extend(m.mem_read(p, 2 * count))

    def invoke(name, *params):
        cpu.reg_write(reg.UC_ARM_REG_LR, GATE | 1)
        for register, value in zip(ARGS, params):
            cpu.reg_write(register, value)
        cpu.emu_start(addresses[name] | 1, GATE, timeout=30_000_000)
        assert cpu.reg_read(reg.UC_ARM_REG_PC) == GATE
        assert cpu.reg_read(reg.UC_ARM_REG_SP) == top
        return cpu.reg_read(reg.UC_ARM_REG_R0)

    cpu.hook_add(uc.UC_HOOK_CODE, collect, begin=CALLBACK, end=CALLBACK)
    length = invoke('g_bytes')
    assert length == (4868 if integer else 11268)
    work = RAM + 16
    assert invoke('g_say', work, TEXT, CALLBACK | 1, 42) == 0
    for address in [RAM, work + length]:
        assert cpu.mem_read(address, 16) == bytes([165]) * 16
    return audio


def test():
    refs = json.loads((ROOT / 'docs/measurements/arm.json').read_text())['probes']
    for name, ref in refs.items():
        folder = ROOT / 'arm/out' / name
        integer = name == 'M0-small'
        cases = ref.get('runs', [refs['M4F-large']])
        for case in cases:
            audio = render(folder, integer, case['input'])
            assert len(audio) == case['samples'] * 2
            assert hashlib.sha256(audio).hexdigest() == case['pcm_sha256']
        if name == 'M4F-large':
            speech = render(folder, False, '白い封筒に、切手を貼ってください。')
            with wave.open(str(ROOT / 'samples/m4f/letter.wav'), 'rb') as w:
                assert w.getframerate() == 24000 and w.readframes(w.getnframes()) == speech
        print(name, 'Arm PCM and workspace guards OK', flush=True)


if __name__ == '__main__':
    test()
