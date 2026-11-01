#!/usr/bin/env python3
"""Capture original bare/equipped actors at ten distances and detail settings."""
from pathlib import Path
import hashlib
import json
import struct
import sys
import zlib
ROOT=Path(__file__).resolve().parents[1]
ANALYSIS=ROOT.parent/'earthsiege2-reverse'
sys.path.insert(0,str(ANALYSIS/'tools'))
from native_actor_draw import NativeActorDraw
from game_tables import Resources
from animation_math import AnimationThread
from walking_math import poses
from model_draw_math import composite
resources=Resources()
catalogue=json.loads((ANALYSIS/'analysis/models/catalogue.js').read_text().split('=',1)[1].rstrip(';\n'))
rows=[r for r in catalogue if r['profile']]
n=NativeActorDraw();out=bytearray(struct.pack('<I',len(rows)*2));digest=hashlib.sha256();reports=[];workspace=[]
for ri,row in enumerate(rows):
    stock={int(k):v['weapon']for k,v in(row['loadout'] or {}).get('slots',{}).items()}
    if not stock:stock={m['slot']:[3,10,17][m['index']%3]for m in row['mounts']if m['mount']<4}
    for fitted in [False,True]:
        fit=stock if fitted else {};bank='/'.join(row['bank'].split('/')[1:]);stem=row['key'].split('/')[-1].split('.')[0]
        n.load_actor(resources,row['key'],fit,bank);world=ri%10;n.environment(resources,world)
        animation=next(x for x in n.roots_data[0]['extras']if x['type']=='animation_list')
        sequence=next((int(s)for s in row['profile']['sequence_roles']if int(s)<len(animation['sequences'])),0)
        thread=AnimationThread(animation);thread.seek(sequence,4096);n.pose(poses(animation,thread.locals()))
        for text in [stem,bank]:
            text=text.encode()+b'\0';out.extend(struct.pack('<I',len(text)));out.extend(text)
        out.extend(struct.pack('<I',len(fit)))
        for slot,weapon in fit.items():out.extend(struct.pack('<2h',slot,weapon))
        out.extend(struct.pack('<3i',sequence,world,10))
        for test in range(10):
            bias=test%5;radius=abs(n.roots_data[0]['radius']);distance=max(500,radius*[2,3,5,8,12,20,35,60,100,180][test]);position=[0,-distance,n.roots_data[0]['centre'][2]];angles=[0,0,10000 if fitted else-10000]
            n.camera(position,[0,0,0]);n.clear(123);n.shading(test%3)
            actual=n.draw_actor(angles,bias=bias,scale=2000)
            expected=composite(n.commands,n.texture_pages,resources.read(f'rmp/world{world}.rmp')[8:],n.ramps,n.width,n.height,bytes([123]*n.width*n.height),workspace)
            assert actual==expected
            digest.update(actual);crc=zlib.crc32(actual)
            out.extend(struct.pack('<9iI',bias,test%3,*position,*angles,n.selected_roots[0],crc))
            reports.append(dict(stem=stem,fitted=fitted,test=test,crc32=crc,lod=n.selected_roots[0],eye=n.lod_inputs[-1]))
            if '--frames' in sys.argv:
                directory=ANALYSIS/'analysis/rendering/actor-cpp-fixtures';directory.mkdir(exist_ok=True)
                (directory/f'{stem}-{int(fitted)}-{test}.bin').write_bytes(actual)
        print(stem,'fitted'if fitted else'bare','matches',flush=True)
reference=json.loads((ANALYSIS/'analysis/rendering/native-actors.json').read_text())['builds'][0]['sha256']
assert digest.hexdigest()==reference,(digest.hexdigest(),reference)
(ROOT/'tests/fixtures/actors.bin').write_bytes(out)
(ANALYSIS/'analysis/rendering/native-actor-frames.json').write_text(json.dumps(reports,separators=(',',':'))+'\n')
print(len(reports),'complete actor frames;',digest.hexdigest())
