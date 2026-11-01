#!/usr/bin/env python3
"""Export the mixed-pool cases already verified against all original builds."""
from pathlib import Path
import hashlib,json,random,struct,sys
ROOT=Path(__file__).resolve().parents[1];ANALYSIS=ROOT.parent/'earthsiege2-reverse';sys.path.insert(0,str(ANALYSIS/'tools'))
from scene_order_math import pick,cell_draw,submit
out=bytearray(struct.pack('<I',256));digest=hashlib.sha256();rng=random.Random(0x42841c)
def ints(*v):out.extend(struct.pack('<'+str(len(v))+'i',*v))
def ids(values):ints(len(values),*values)
def nullable(v):return -1 if v is None else v
for i in range(256):
    shift=rng.choice([10,12,13]);c=dict(shift=shift,dimensions=[64,64],camera=[rng.randrange(16<<shift,48<<shift),rng.randrange(16<<shift,48<<shift),rng.randrange(0,12001)],bounds=[16,16,48,48],face=rng.choice([None,True,False]),attached=rng.choice([None,12,13,14]),distance=rng.choice([20000,40000,80000]));objects=[]
    for j in range(60):
        pool=j//6;tag=[9,5,7,6,3,2,1,4,4,0][pool];position=[v+rng.randrange(-50000,50001)for v in c['camera']];position[2]=rng.randrange(0,10001)
        if j%5==0:position=[c['camera'][0]+1000,c['camera'][1]+1000,0]
        objects.append(dict(id=j,pool=pool,tag=8 if pool==5 and j&1 else tag,position=position,radius=rng.choice([0,500,6999,7000,10000]),body_radius=rng.choice([0,500,1000]),aim_height=rng.choice([None,0,1000,2000]),waiting=bool(j%11==0),hidden=bool(j%4==0),owner=rng.choice([None,7,8])if pool in[2,5]else 13 if pool==8 else None))
    ints(c['shift'],*c['dimensions'],*c['camera'],*c['bounds'],nullable(c['face']),nullable(c['attached']),c['distance']);ints(len(objects))
    for o in objects:ints(o['id'],o['pool'],o['tag'],*o['position'],o['radius'],o['body_radius'],nullable(o['aim_height']),o['waiting'],o['hidden'],nullable(o['owner']))
    for o in objects[:8]:ints(*(pick(c,o['position'],o['radius'])or[-1,-1]))
    submission=submit(c,objects);digest.update(json.dumps(submission,sort_keys=True).encode());ints(len(submission['buckets']));draws=[]
    for b in submission['buckets']:
        ints(*b['cell']);ids(b['objects']);entries=cell_draw(c,objects,b['objects']);draws+=entries;ints(len(entries))
        for e in entries:ints(e['id'],int(e['kind']=='ground'),*e.get('position',[0,0,0]),e.get('radius',0),e.get('distance',0))
    ids(submission['outside']);ints(len(submission['cached']))
    for key,value in submission['cached'].items():ints(int(key),*(value or[-1,-1]))
    digest.update(json.dumps(draws,sort_keys=True).encode())
report=json.loads((ANALYSIS/'analysis/rendering/native-scene-order.json').read_text())
assert all(b['sha256']==digest.hexdigest()for b in report['builds']),(digest.hexdigest(),[b['sha256']for b in report['builds']])
(ROOT/'tests/fixtures/scene-order.bin').write_bytes(out);print('256 mixed-pool cases reproduce all four original report digests')
