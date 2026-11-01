#!/usr/bin/env python3
"""Export complete original model and billboard frame checksums and inputs."""
from pathlib import Path
import hashlib
import json
import struct
import sys
import zlib
ROOT=Path(__file__).resolve().parents[1]
ANALYSIS=ROOT.parent/'earthsiege2-reverse'
sys.path.insert(0,str(ANALYSIS/'tools'))
from bitmap_math import draw
from game_tables import Resources
from model_math import rotation
from model_draw_math import flat_frame
from three_space import bitmaps
cases=json.loads((ANALYSIS/'analysis/rendering/native-model-scenes.json').read_text())['builds'][0]['fixtures']
sprites=json.loads((ANALYSIS/'analysis/rendering/native-billboards.json').read_text())['builds'][0]['fixtures']
out=bytearray(struct.pack('<I',len(cases)+len(sprites)))
resources=Resources()
for case in cases+sprites:
    if 'cell' not in case:
        frame=(ANALYSIS/'analysis/rendering/models'/f'{case["id"]}.bin').read_bytes()
    else:
        frames,tail=bitmaps(resources.read(case['bank']));assert not tail
        frame=bytearray([123]*320*240)
        for q in case['quads']:
            f=frames[q['bitmap']]
            draw(q['points'],q['uv'],f['pixels'],f['width'],f['height'],frame,320,240)
        case=dict(case,world=0,width=320,height=240,shading=1,angles=case['camera_angles'],model=flat_frame(rotation(case['model_angles'])))
    assert hashlib.sha256(frame).hexdigest()==case['sha256']
    for key in ['id','resource','bank']:
        text=(case[key] or '').encode()+b'\0'
        out.extend(struct.pack('<I',len(text)));out.extend(text)
    values=[case[key]for key in ['root','world','width','height','shading']]+[case.get('cell',-1)]+case['position']+case['angles']+case['model']
    out.extend(struct.pack('<26i',*values));out.extend(struct.pack('<I',zlib.crc32(frame)))
(ROOT/'tests/fixtures/models.bin').write_bytes(out)
print(len(cases),'original polygon model frames and',len(sprites),'sprite frames')
