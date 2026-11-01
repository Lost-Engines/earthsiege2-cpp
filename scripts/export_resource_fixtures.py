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
from three_space import bitmaps, palette, shapes
from build_fonts import read_font
from game_tables import indexed_strings, string_groups


def model_fingerprint(objects):
    out = []
    def scalar(*values): out.extend(values)
    def array(values):
        scalar(len(values))
        for value in values:
            if isinstance(value, (list, tuple)): scalar(*value)
            else: scalar(value)
    def animation(a):
        scalar(len(a['sequences']))
        for seq in a['sequences']:
            scalar(seq['tag'], seq['tick'], seq['priority'], seq['ground_movement'])
            array(seq['frames']); array(seq['part_list']); array(seq['transform_indices'])
        array(a['transitions']); array(a['transforms']); array(a['defaults']); array(a['relations'])
    def part(o):
        scalar(o['tag'])
        if o['type'] == 'null': return
        scalar(o['transform'], o['id'], o['radius'], *o['centre'])
        if 'parts' in o:
            scalar(len(o['parts']))
            for child in o['parts']: part(child)
        if 'node_transforms' in o:
            array(o['cell_frame_counts']); array(o['node_transforms'])
            extras = o.get('extras', [])
            scalar(len(extras))
            for a in extras: animation(a)
            if 'collision' in o:
                c = o['collision']; scalar(c['columns'], c['rows'], *c['origin'], c['cell_shift'])
                scalar(*c['heights']); array(c['cells'])
        if 'distances' in o: array(o['distances'])
        if 'animation_sequence' in o: scalar(o['animation_sequence'])
        if 'bitmap' in o: scalar(o['bitmap'], o['x_offset'], o['y_offset'])
        if 'bsp_transforms' in o:
            scalar(len(o['bsp']))
            for row, t in zip(o['bsp'], o['bsp_transforms']): scalar(*row, t if t < 32768 else t - 65536)
        if 'points' in o:
            array(o['indices']); array(o['points'])
            scalar(len(o['colours']))
            for c in o['colours']:
                v = c[0] | c[1] << 8
                scalar(v if v < 32768 else v - 65536, c[2] | c[3] << 8)
            scalar(len(o['polygons']))
            for f in o['polygons']:
                scalar(f['tag'], f['normal'], f['centre_index'], f['vertex_count'], f['vertex_list'], f.get('colour_index', -1), f.get('normal_list', -1))
            array(o.get('bsp', []))
        assert not o.get('unparsed_tail'), o
    scalar(len(objects))
    for o in objects: part(o)
    return struct.pack('<' + str(len(out)) + 'i', *out)


def decoded(key, data):
    suffix = Path(key).suffix
    if suffix in ('.dts', '.dgs'):
        objects = shapes(data)
        return 'model', len(objects), model_fingerprint(objects)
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
    if suffix == '.str':
        groups = string_groups(data)
        raw = bytearray(struct.pack('<I', len(groups)))
        for group in groups:
            raw.extend(struct.pack('<I', len(group)))
            for item in group:
                raw.extend(item['text'].encode('cp437') + b'\0')
                raw.extend(struct.pack('<I', len(item['attributes'])))
                raw.extend(bytes(item['attributes']))
        return 'groups', len(groups), raw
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
