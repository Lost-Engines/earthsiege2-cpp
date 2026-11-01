#!/usr/bin/env python3
"""Generate reader checks from the independent analysis readers and retained archives."""
from pathlib import Path
import hashlib
import json
import struct
import sys
import zlib

ROOT = Path(__file__).resolve().parents[1]
ANALYSIS = ROOT.parent / 'earthsiege2-reverse'
sys.path.insert(0, str(ANALYSIS / 'tools'))
from vol import Volume
from three_space import bitmaps, palette
from build_fonts import read_font
from game_tables import indexed_strings, string_groups


def decoded(key, data):
    suffix = Path(key).suffix
    if suffix in ('.dbm', '.dba', '.dci'):
        images, _ = bitmaps(data)
        return 'image', len(images), b''.join(struct.pack('<IIB', im['width'], im['height'], im['flags']) + im['pixels'] for im in images)
    if suffix == '.dpl':
        p = palette(data)
        raw = b''.join(bytes(colour[:3]) for colour in p['colours']).ljust(768, b'\0')
        raw += struct.pack('<I', len(p['ramps']))
        for ramp in p['ramps']:
            raw += struct.pack('<I', len(ramp)) + struct.pack('<' + str(len(ramp)) + 'H', *ramp)
        return 'palette', len(p['ramps']), raw
    if suffix in ('.dfn', '.hfn'):
        f = read_font(data, key)
        raw = struct.pack('<3i', f['height'], f['baseline'], f['ink_height'])
        for glyph in f['glyphs']:
            raw += struct.pack('<HH', glyph['code'], glyph['width']) + glyph['pixels']
        return 'font', len(f['glyphs']), raw
    if suffix == '.bin':
        strings = indexed_strings(data)
        return 'strings', len(strings), b''.join(x.encode('cp437') + b'\0' for x in strings)
    return 'raw', 0, b''


def main():
    volumes = [Volume(p) for p in sorted((ROOT / 'assets/game/VOL').glob('*.VOL'))]
    rows = []
    for program, mask in [('shell', 256), ('simulator', 1)]:
        chosen = {}
        for volume in sorted(volumes, key=lambda v: -v.data[8]):
            if int.from_bytes(volume.data[4:8], 'little') & mask:
                for entry in volume.entries:
                    chosen.setdefault(entry.name.lower(), (volume, entry))
        for key, (volume, entry) in sorted(chosen.items()):
            data = volume.read(entry)
            kind, count, raw = decoded(key, data)
            rows.append('\t'.join(map(str, [program, key, volume.path.name, len(data), zlib.crc32(data), kind, count, zlib.crc32(raw)])))
    (ROOT / 'tests/fixtures/resources.tsv').write_text('\n'.join(rows) + '\n')
    manifest = {p.name: {'bytes': p.stat().st_size, 'sha256': hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted((ROOT / 'assets/game/VOL').glob('*.VOL'))}
    (ROOT / 'assets/game/manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(len(rows), 'effective resources checked')


if __name__ == '__main__':
    main()
