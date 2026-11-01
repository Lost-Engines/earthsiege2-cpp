#!/usr/bin/env python3
"""Export original visible regions, grid transforms and terrain visit order."""
from pathlib import Path
import json
import struct
ROOT=Path(__file__).resolve().parents[1];ANALYSIS=ROOT.parent/'earthsiege2-reverse'
cases=json.loads((ANALYSIS/'analysis/rendering/native-terrain-scenes.json').read_text())['builds'][0]['fixtures'];out=bytearray(struct.pack('<I',len(cases)))
for c in cases:
    scene=json.loads((ANALYSIS/'analysis/missions/scenes/seed0'/f'{c["mission"]}.json').read_text());ground=json.loads((ANALYSIS/'analysis/missions'/scene['terrain']).read_text());region=c['region']
    values=[int(c['id'].endswith(('p0','p4'))),c['width'],c['height'],ground['width'],ground['height'],ground['cell_shift'],ground['height_scale']*255,c['terrain_detail'],*c['position'],*c['angles'],int(region['visible']),region['radius']]
    out.extend(struct.pack('<16i',*values))
    out.extend(struct.pack('<I',len(region['region'])))
    for p in region['region']:out.extend(struct.pack('<2i',*p))
    out.extend(struct.pack('<9i',*region['origin'],*region['step_x'],*region['step_y']))
    out.extend(struct.pack('<I',len(c['cells'])))
    for p in c['cells']:out.extend(struct.pack('<2i',*p))
(ROOT/'tests/fixtures/regions.bin').write_bytes(out)
print(len(cases),'original visible regions and cell walks')
