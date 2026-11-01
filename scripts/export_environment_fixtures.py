#!/usr/bin/env python3
"""Export verified original sky frames, palette ranges and fog selections."""
from pathlib import Path
import hashlib
import json
import random
import struct
import sys
import zlib
ROOT=Path(__file__).resolve().parents[1];ANALYSIS=ROOT.parent/'earthsiege2-reverse'
sys.path.insert(0,str(ANALYSIS/'tools'))
from game_tables import Resources
from world_formats import world
from environment_math import ranges,fog_slice
r=Resources();cases=json.loads((ANALYSIS/'analysis/environment/native-environment.json').read_text())['fixtures'];out=bytearray(struct.pack('<I',len(cases)))
for i,c in enumerate(cases):
    pixels=(ANALYSIS/'analysis/environment/fixtures'/f'{i:03}.bin').read_bytes();assert hashlib.sha256(pixels).hexdigest()==c['sha256']
    out.extend(struct.pack('<14iI',c['width'],c['height'],c['shift'],c['world'],c['pitch'],c['roll'],*c['center'],*c['origin'],*c['bounds'],zlib.crc32(pixels)))
out.extend(struct.pack('<I',10))
for i in range(10):
    w=world(r.read(f'wld/world{i}.wld'));values=ranges(w['range_first'],w['range_last'],w['ramp_rows'])
    encoded=b''.join(struct.pack('<2h',*v)for column in values for v in column)
    out.extend(struct.pack('<4I',i,w['ramp_columns'],w['ramp_rows'],zlib.crc32(encoded)))
rng=random.Random(0xe5125a)
for _ in range(90):rng.randrange(-8000,8000);rng.randrange(-32768,32768)
out.extend(struct.pack('<I',1024))
for _ in range(1024):
    visibility=rng.randrange(1,2000000);distance=rng.randrange(-10000,visibility*2);levels=rng.randrange(1,65);slices=rng.randrange(1,17);shade=rng.randrange(256)
    out.extend(struct.pack('<5iI',distance,visibility,levels,slices,shade,fog_slice(distance,visibility,slices)))
(ROOT/'tests/fixtures/environment.bin').write_bytes(out)
print(len(cases),'sky frames, 10 palette expansions, 1024 fog selections')
