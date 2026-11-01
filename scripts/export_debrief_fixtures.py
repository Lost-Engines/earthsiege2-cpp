#!/usr/bin/env python3
"""Capture the original debrief loader, including conditional text and RNG."""
from pathlib import Path
import json
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
ANALYSIS = ROOT.parent / 'earthsiege2-reverse'
sys.path.insert(0, str(ANALYSIS / 'tools'))
from native_campaign import CampaignReference


def main():
    records = []
    output = bytearray(b'\0' * 4)
    def block(data):
        output.extend(struct.pack('<I', len(data)))
        output.extend(data)
    for path in sorted((ANALYSIS / 'analysis/missions/compiled/seed0').glob('c[1-5]_*.json')):
        compiled = json.loads(path.read_text())
        native = CampaignReference('cd_v1_1_1997_09')
        native.bind(0x41d2c3, 115)
        native.bind(0x413386, 76)
        for won in [0, 1]:
            for losses in [(0, 0, 0), (1, 0, 1), (0, 2, 0), (2, 1, 3)]:
                flags = [compiled['flags_after'].get(str(i), 0) for i in range(1000)]
                flags[0] = won
                flags[8:11] = losses
                native.put(native.address(0x482af8), '1000h', *flags)
                before = bytes.fromhex(compiled['rng_after'])
                native.write(native.address(0x482325), before)
                name = 'msn/' + path.stem + '.msn'
                native.write(native.scratch + 0x1000, name.replace('/', '\\').encode() + b'\0')
                native.native(0x41d2c3, native.scratch + 0x1000)
                lines = native.get(native.address(0x48407c), '30h') + native.get(native.address(0x4840ba), 'h')
                after = native.read(native.address(0x482325), 114)
                text = bytes(native.outputs['data/mission.str'])
                assert native.get(native.address(0x482af8), '1000h') == tuple(flags)
                block(name.encode() + b'\0')
                output.extend(struct.pack('<1000h', *flags))
                output.extend(before + after)
                output.extend(struct.pack('<31h', *lines))
                block(text)
                records.append(dict(mission=name, won=bool(won), losses=losses, lines=lines, flags={i:v for i,v in enumerate(flags) if v}, rng_before=before.hex(), rng_after=after.hex(), text_bytes=len(text)))
    struct.pack_into('<I', output, 0, len(records))
    (ROOT / 'tests/fixtures/debriefs.bin').write_bytes(output)
    (ANALYSIS / 'analysis/campaign/native-debrief-text.json').write_text(json.dumps(dict(version='cd_v1_1_1997_09', cases=records), separators=(',', ':')) + '\n')
    print(len(records), 'original debrief cases;', len(output), 'fixture bytes')


if __name__ == '__main__':
    main()
