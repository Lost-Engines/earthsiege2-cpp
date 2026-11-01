#!/usr/bin/env python3
"""Retain ES2 tables and checks from native captures and verified analysis math."""
from pathlib import Path
import json
import random
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
ANALYSIS = ROOT.parent / 'earthsiege2-reverse'
sys.path.insert(0, str(ANALYSIS / 'tools'))
from pe_reference import Reference
from model_math import rotation, point, compose, euler
from hit_math import inverse
from simulation_math import integrate, countdown, approach, magnitude2, magnitude3, multiply
from world_formats import Random


def main():
    original = Reference(ANALYSIS / 'installs/cd_v1_0_1997_12_win95_e/DBSIM.EXE')
    tables = [
        ('cosine_table', 'int16_t', '1025h', 0x4a25dc),
        ('arctangent_table', 'uint8_t', '513B', 0x4a1c4c),
        ('arcsine_low', 'uint16_t', '449H', 0x4a1e54),
        ('arcsine_high', 'uint16_t', '513H', 0x4a05d4 + 3584 * 2),
    ]
    values = {}
    text = '// Original ES2 DBSIM 1.0 integer lookup data. Regenerate with scripts/export_math_fixtures.py.\n#pragma once\n#include <array>\n#include <cstdint>\n\nnamespace earthsiege2 {\n\n'
    for name, kind, fmt, address in tables:
        values[name] = struct.unpack('<' + fmt, original.read(address, struct.calcsize('<' + fmt)))
        data = values[name]
        text += f'// DBSIM VA {address:#x}.\ninline std::array<{kind}, {len(data)}> constexpr {name}{{\n'
        text += ''.join('  ' + ', '.join(map(str, data[i:i+16])) + ',\n' for i in range(0, len(data), 16)) + '};\n\n'
    text += '} // namespace earthsiege2\n'
    (ROOT / 'src/simulation/original_tables.h').write_text(text)
    seed = struct.unpack('<56h', original.read(0x4a6958, 112))
    p = ROOT / 'src/simulation/random_state.cpp'
    text = p.read_text()
    start = text.index('    // original ES2')
    stop = text.index('\n  },', start)
    text = text[:start] + '    // original ES2 DBSIM 1.0 table at 0x4a6958, with taps 24 and 55\n' + ''.join('    ' + ', '.join(str(v & 65535) for v in seed[i:i+8]) + ',\n' for i in range(0, 56, 8)).rstrip() + text[stop:]
    text = text.replace('/// DBSIM 0x47cb18:', '/// Original generator:')
    p.write_text(text)
    out = bytearray()
    def emit(*items):
        out.extend(struct.pack('<' + str(len(items)) + 'i', *items))
    native = json.loads((ANALYSIS / 'analysis/models/native-math.json').read_text())
    emit(len(native['cases']))
    for row in native['cases']:
        emit(*row['angles'], *row['basis'], row['type'], *row['vector'])
    rng = random.Random(0xE52C)
    emit(4096)
    def frame(t): return [*t['basis'], t['type'], *t['translation']]
    for i in range(4096):
        a = [rng.randrange(-32768, 32768) for _ in range(3)]
        b = [rng.randrange(-32768, 32768) for _ in range(3)]
        if i % 8 == 0: a[:2] = [0, 0]
        if i % 8 == 1: a = [0, 0, 0]
        ta = [rng.randrange(-2000000, 2000000) for _ in range(3)]
        tb = [rng.randrange(-2000000, 2000000) for _ in range(3)]
        p = [rng.randrange(-2000000, 2000000) for _ in range(3)]
        at, bt = rotation(a), rotation(b)
        at['translation'], bt['translation'] = ta, tb
        emit(*a, *b, *ta, *tb, *p, *frame(compose(at, bt)), *point(p, at), *frame(inverse(at)), *euler(at, values['arctangent_table'], values['arcsine_low'], values['arcsine_high']))
    emit(4096)
    for i in range(4096):
        rate, delta, value, target, step = [rng.randrange(-32768, 32768) for _ in range(5)]
        xyz = [rng.randrange(-2147483648, 2147483648) for _ in range(3)]
        emit(rate, delta, value, target, step, *xyz, integrate(rate, delta), countdown(value, delta), countdown(xyz[0], delta, 32), *approach(value, target, step), magnitude2(*xyz[:2]), magnitude3(*xyz), multiply(xyz[0], xyz[1], 16))
    random_state = Random(seed)
    emit(8192)
    emit(*[random_state.next() for _ in range(8192)])
    (ROOT / 'tests/fixtures/math.bin').write_bytes(out)
    print(len(native['cases']), 'native transforms, 8192 derived arithmetic cases, 8192 RNG draws')


if __name__ == '__main__':
    main()
