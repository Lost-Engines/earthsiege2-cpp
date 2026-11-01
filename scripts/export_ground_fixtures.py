#!/usr/bin/env python3
"""Capture complete original sky/terrain frames and ground draw commands."""
from pathlib import Path
import hashlib,json,struct,sys,zlib
ROOT=Path(__file__).resolve().parents[1];ANALYSIS=ROOT.parent/'earthsiege2-reverse';sys.path.insert(0,str(ANALYSIS/'tools'))
from check_scene import load
from check_terrain import pack
from native_scene import NativeScene
from game_tables import Resources
missions=['c1_01','c2_06','c3_03','c4_07','c5_05'];out=bytearray(struct.pack('<I',len(missions)));zones=[]
for name in missions:
    scene,z=load(name);zones.append(z);out.extend(struct.pack('<4I',z['width'],z['height'],z['cell_shift'],z['height_scale']));out.extend(pack(z))
r=Resources();cases=json.loads((ANALYSIS/'analysis/rendering/native-terrain-scenes.json').read_text())['builds'][0]['fixtures'];out.extend(struct.pack('<I',len(cases)));report=[]
for case in cases:
    key=case['id'];reset=key.endswith(('p0','p4'));z=zones[missions.index(case['mission'])]
    if reset:
        n=NativeScene('cd_v1_1_1997_09_win95_e',case['width'],case['height']);n.load_ground(r,z,case['world'])
    n.camera(case['position'],case['angles'],case['terrain_detail']);from world_formats import world
    n.sky(world(r.read(f'wld/world{case["world"]}.wld')));pixels=n.ground()
    commands=[c for c in n.polygons if c['kind'] in ('near','far_input')]
    values=[int(reset),missions.index(case['mission']),case['world'],case['width'],case['height'],case['terrain_detail'],*case['position'],*case['angles']]
    out.extend(struct.pack('<12i2I',*values,zlib.crc32(pixels),len(commands)))
    for c in commands:
        assert c['mode']==1 and not c['transparent']
        out.extend(struct.pack('<9i',*c['cell'],c['texture'],c['bias'],c['shades'][0],c['kind']=='near',c['quadratic'],len(c['points']),0))
        for p,uv in zip(c['points'],c['uv']):out.extend(struct.pack('<5i',*p,*uv))
    path=ANALYSIS/'analysis/rendering/terrain-cpp';path.mkdir(exist_ok=True)
    (path/f'{key}.bin').write_bytes(pixels)
    (path/f'{key}.json').write_text(json.dumps(commands))
    report.append(dict(id=key,crc32=zlib.crc32(pixels),sha256=hashlib.sha256(pixels).hexdigest(),commands=len(commands),matches_previous=hashlib.sha256(pixels).hexdigest()==case['sha256']))
    print(key,len(commands),'commands',flush=True)
(ROOT/'tests/fixtures/ground.bin').write_bytes(out)
(ANALYSIS/'analysis/rendering/native-ground-cpp-frames.json').write_text(json.dumps(dict(version=n.version if hasattr(n,'version')else'cd_v1_1_1997_09_win95_e',fixtures=report),indent=2)+'\n')
print(len(cases),'original frames;',sum(c['matches_previous']for c in report),'unchanged since previous capture')
