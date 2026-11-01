#!/usr/bin/env python3
"""Package pixel references after checking them against captured native hashes."""
from pathlib import Path
import hashlib
import json
import struct
import sys
import zlib
ROOT = Path(__file__).resolve().parents[1]
ANALYSIS = ROOT.parent / 'earthsiege2-reverse'
sys.path.insert(0, str(ANALYSIS / 'tools'))
from raster_math import fill, line, bands
from texture_math import draw as affine
from perspective_math import draw as perspective


def main():
    out = bytearray(b'\0' * 4)
    count = 0
    def ints(*values):
        out.extend(struct.pack('<' + str(len(values)) + 'i', *values))
    def checked(pixels, record):
        assert hashlib.sha256(pixels).hexdigest() == record['sha256'], (count, record)
        out.extend(struct.pack('<I', zlib.crc32(pixels)))
    def records(name):
        return json.loads((ANALYSIS / 'analysis/rendering' / name).read_text())['builds'][0]
    for kind, rows in [(0, records('native-solid.json')['solid_cases']), (1, records('native-model-raster.json')['lines']), (2, records('native-model-raster.json')['contours'])]:
        for case in rows:
            width,height = 320,240
            points,bounds = case['points'],case['bounds']
            pixels = bytearray([0 if kind < 2 else 123]) * (width*height)
            ints(kind,width,height,*bounds,len(points))
            for p in points: ints(*p)
            if kind == 2:
                ints(*case['colours'])
                for band in bands(points,case['colours']):fill(band['points'],band['colour'],pixels,width,height,bounds)
            else:
                ints(case['colour'])
                if kind == 0:fill(points,case['colour'],pixels,width,height,bounds,orient=True)
                else:line(*points,case['colour'],pixels,width,height,bounds)
            checked(pixels,case);count += 1
    page=bytes((x*7+y*11)&255 if (x+y)%5 else 0 for y in range(256) for x in range(256))
    remap=bytes((v+row*7)&255 for row in range(32) for v in range(256))
    for case in records('native-texture.json')['frames']:
        ints(3,320,240,*case['bounds'],len(case['points']))
        for p in case['points']:ints(*p)
        ints(case['mode'],case['shade'],int(case['transparent']))
        pixels=affine(case['points'],page,remap,bounds=case['bounds'],mode=case['mode'],shade=case['shade'],transparent=case['transparent'])
        checked(pixels,case);count += 1
    workspace=[];previous=None
    for case in records('native-perspective.json')['frames']:
        width,height=case['width'],case['height']
        if previous != width:workspace=[];previous=width
        ints(4,width,height,*case['bounds'],len(case['points']))
        for p,uv,shade in zip(case['points'],case['uv'],case['shades']):ints(*p,*uv,shade)
        ints(case['focal_shift'],case['near'],case['mode'],int(case['quadratic']),int(case['transparent']))
        pixels=perspective(case['points'],case['uv'],page,remap,width=width,height=height,bounds=case['bounds'],shift=case['focal_shift'],shades=case['shades'],mode=case['mode'],quadratic=case['quadratic'],transparent=case['transparent'],near=case['near'],workspace=workspace)
        checked(pixels,case);count += 1
    struct.pack_into('<I',out,0,count)
    (ROOT / 'tests/fixtures/raster.bin').write_bytes(out)
    print(count,'native raster cases;',len(out),'fixture bytes')


if __name__ == '__main__':main()
