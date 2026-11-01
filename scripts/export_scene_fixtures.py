#!/usr/bin/env python3
"""Export independent mission placement snapshots and flattened terrain checksums."""
from pathlib import Path
import base64,json,struct,sys,zlib
import numpy as np
ROOT=Path(__file__).resolve().parents[1];ANALYSIS=ROOT.parent/'earthsiege2-reverse';sys.path.insert(0,str(ANALYSIS/'tools'))
from check_terrain import pack
M=ANALYSIS/'analysis/missions';catalogue=json.loads((M/'catalogue.json').read_text());cases=[]
for mission in catalogue['missions']:
    for c in mission['compilations']:cases.append((f'{mission["name"]}-seed{c["seed"]}',M/Path(c['url']).with_suffix('.dat'),M/c['scene'],None))
p=M/'captured/new-campaign';cases.append(('captured-new-campaign',p/'script.dat',p/'scene.json',p/'player.mec'))
out=bytearray(struct.pack('<I',len(cases)))
def ints(*v):out.extend(struct.pack('<'+str(len(v))+'i',*map(int,v)))
def blob(b):out.extend(struct.pack('<I',len(b)));out.extend(b)
def string(s):blob(s.encode()+b'\0')
for name,script,scene_path,squad in cases:
    scene=json.loads(scene_path.read_text());z=json.loads((M/scene['terrain']).read_text());shape=(z['height'],z['width'])
    z['raw']=np.frombuffer(base64.b64decode(z['heights']),np.uint8).reshape(shape);z['materials']=np.frombuffer(base64.b64decode(z['materials']),np.uint8).reshape(shape)
    string(name);blob(script.read_bytes());blob(squad.read_bytes()if squad else b'');ints(scene['world'],scene['zone']);out.extend(struct.pack('<I',zlib.crc32(pack(z))))
    ints(len(scene['groups']),len(scene['actors']))
    for g in scene['groups']:
        ints(g['kind'],g['side'],g['formation'],g['route'],g['deployment'],g['heading'],*g['position'],*g['source_position'],*g['orders'],len(g['actors']),*g['actors'])
    for a in scene['actors']:
        ints(a['kind'],a['group'],a['slot'],a['roster'],a['side'],a['condition'],a['heading'],a['waiting'],*a['position'],a['root'],a['radius'],a['ride'])
        string(a['model']);string(a['bank']or'');ints(len(a['group_memberships']),*a['group_memberships'])
        pairs=list((int(k),v)for k,v in(a['cells']or{}).items());ints(len(pairs))
        for k,v in pairs:ints(k,v)
        pairs=list((int(k),v)for k,v in a['fit'].items());ints(len(pairs))
        for k,v in pairs:ints(k,v)
(ROOT/'tests/fixtures/scenes.bin').write_bytes(out);print(len(cases),'mission assembly snapshots')
