#!/usr/bin/env python3
"""Export complete terrain arrays and native height/pad/flatten comparisons."""
from pathlib import Path
import json
import random
import struct
import sys
import zlib
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
ANALYSIS=ROOT.parent/'earthsiege2-reverse'
sys.path.insert(0,str(ANALYSIS/'tools'))
from game_tables import Resources
from world_formats import zone,materials,formations,paint_pad,mark_footprint,flatten,surfaces
from check_terrain import pack
from native_terrain import NativeTerrain
r=Resources();mat=materials(r.read('dat/mat0.dat'))['materials'];forms=formations(r.read('dat/bforms.dat'),'base')
seed=json.loads((ANALYSIS/'analysis/missions/native-terrain.json').read_text())['random_table']
keys=sorted(k for k in r.entries if k.startswith('dat/zone'))
n=NativeTerrain('cd_v1_1_1997_09_win95_e');out=bytearray(struct.pack('<I',len(keys)));rng=random.Random(0x46e07c);records=[]
for key in keys:
    z=zone(r.read(key),r.read(key.replace('dat/','dba/').replace('.dat','.dba')),mat,seed);packed=pack(z)
    n.config(z['width'],z['height'],z['cell_shift'],z['height_scale'],mat);n.cells=0x24000000;n.marks=0x24200000;n.put(n.grid+0xec,'II',n.cells,n.marks);n.set_cells(packed)
    _,near,far,_,_=surfaces(z['raw'],z['cell_shift'],z['height_scale'])
    sun=np.array([-3104,-1472,-2228],np.int64)
    overflow=(near.astype(np.int64)@sun*256<-0x80000000)|(far.astype(np.int64)@sun*256<-0x80000000)
    for y,x in np.argwhere(overflow):
        offset=int((x+y*z['width'])*16)
        assert n.surface(int(x),int(y))==packed[offset:offset+16]
    for _ in range(32):
        x=rng.randrange(z['width']);y=rng.randrange(z['height']);offset=(x+y*z['width'])*16
        assert n.surface(x,y)==packed[offset:offset+16]
    sx=z['width']<<z['cell_shift'];sy=z['height']<<z['cell_shift']
    points=[[-1,0],[0,-1],[0,0],[sx,0],[0,sy],[sx-1,sy-1],[sx-1,0],[sx-1,1<<z['cell_shift']]]
    points += [[rng.randrange(sx),rng.randrange(sy)]for _ in range(256)]
    text=key.encode()+b'\0';out.extend(struct.pack('<I',len(text)));out.extend(text);out.extend(struct.pack('<II',zlib.crc32(packed),len(points)))
    results=[]
    for p in points:
        value=n.query(*p);out.extend(struct.pack('<3i',*p,value));results.append([*p,value])
    records.append(dict(resource=key,surface_crc32=zlib.crc32(packed),queries=results))
    print(key,'surface and',len(points),'native heights',flush=True)
pads=[(shift,i)for shift in [13,14]for i,f in enumerate(forms)if f['material']>=0];out.extend(struct.pack('<I',len(pads)))
for shift,i in pads:
    raw=r.read('dat/zone123.dat');a,b,_,scale=struct.unpack('<4i',raw);header=struct.pack('<4i',a,b,shift,scale)
    z=zone(header,r.read('dba/zone123.dba'),mat,seed);n.config(z['width'],z['height'],shift,scale,mat);n.cells=0x24000000;n.marks=0x24200000;n.put(n.grid+0xec,'II',n.cells,n.marks);n.set_cells(pack(z));n.write(n.marks,bytes(z['width']*z['height']))
    position=[750000,750000,0];paint_pad(z,position,forms[i],mat);n.paint(position,forms[i])
    for point,radius in [([760000,740000,0],8500),([735001,757001,0],2600)]:mark_footprint(z,point,radius);n.mark(point,radius)
    marks=z['marks'].tobytes();assert n.read(n.marks,len(marks))==marks
    flatten(z);heights=n.flattened();assert heights==z['raw'].tobytes()
    out.extend(struct.pack('<4I',shift,i,zlib.crc32(marks),zlib.crc32(pack(z))))
(ROOT/'tests/fixtures/terrain.bin').write_bytes(out)
(ANALYSIS/'analysis/missions/native-height-queries.json').write_text(json.dumps(dict(version='cd_v1_1_1997_09_win95_e',zones=records),separators=(',',':'))+'\n')
print(len(keys),'zones;',len(keys)*264,'original height queries;',len(pads),'pad/flatten cases')
