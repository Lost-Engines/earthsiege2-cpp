#!/usr/bin/env python3
"""Package original VSHELL mission outputs, flags and RNG state for C++ checks."""
from pathlib import Path
import json
import struct

ROOT = Path(__file__).resolve().parents[1]
ANALYSIS = ROOT.parent / 'earthsiege2-reverse'


def main():
    files = sorted((ANALYSIS / 'analysis/missions/compiled').glob('seed*/*.json'))
    files += sorted(p for p in (ANALYSIS / 'analysis/missions/continuity').glob('*/*.json') if not p.stem.endswith('-scene'))
    output = bytearray(struct.pack('<I', len(files)))
    def block(data):
        output.extend(struct.pack('<I', len(data)))
        output.extend(data)
    for path in files:
        case = json.loads(path.read_text())
        stem = path.parent.name if 'continuity' in path.parts else path.stem
        block(('msn/' + stem + '.msn').encode() + b'\0')
        inputs = case['inputs']
        output.extend(struct.pack('<hh', inputs['stage'], inputs['difficulty']))
        for name in ['flags', 'flags_after']:
            flags = inputs[name] if name == 'flags' else case[name]
            output.extend(struct.pack('<1000h', *[flags.get(str(i), 0) for i in range(1000)]))
        output.extend(bytes.fromhex(inputs['rng']))
        output.extend(bytes.fromhex(case['rng_after']))
        output.extend(struct.pack('<H', len(case['conditions'])))
        for condition in case['conditions']:
            output.extend(struct.pack('<7h', *condition))
        output.extend(struct.pack('<h', case['movie']))
        block(path.with_suffix('.dat').read_bytes())
        block(path.with_suffix('.str').read_bytes())
    (ROOT / 'tests/fixtures/missions.bin').write_bytes(output)
    print(len(files), 'complete native mission compilations;', len(output), 'fixture bytes')


if __name__ == '__main__':
    main()
