#!/usr/bin/env python3
"""Capture original descriptor packing and atlas pixels for the model banks."""
from pathlib import Path
import json
import struct
import sys
import zlib
ROOT=Path(__file__).resolve().parents[1]
ANALYSIS=ROOT.parent/'earthsiege2-reverse'
sys.path.insert(0,str(ANALYSIS/'tools'))
from game_tables import Resources
from native_models import NativeModels
from three_space import shapes


def main():
    resources=Resources()
    report=json.loads((ANALYSIS/'analysis/rendering/native-model-scenes.json').read_text())
    banks=sorted({c['bank']for c in report['builds'][0]['fixtures'] if c['bank']})
    groups=[[b]for b in banks]+[[b,'dba/wpntex.dba']for b in ['dba/light.dba','dba/medium.dba','dba/heavy.dba','dba/apocatex.dba','dba/newhercs.dba','dba/razortex.dba']]
    out=bytearray(struct.pack('<I',len(groups)));records=[]
    shape=shapes(resources.read('dts/outlaw.dts'))[0]
    for group in groups:
        n=NativeModels();n.load(shape);packing=None;count=0;items=[]
        out.extend(struct.pack('<I',len(group)))
        for bank in group:
            n.bank(resources,bank,packing);packing=n.texture_packing
            name=bank.encode()+b'\0';out.extend(struct.pack('<I',len(name)));out.extend(name)
            out.extend(struct.pack('<I',len(n.texture_descriptors)))
            for d in n.texture_descriptors:out.extend(struct.pack('<4i2h',*d))
            count=max(count,len(n.texture_pages));items.append(dict(bank=bank,descriptors=n.texture_descriptors))
        out.extend(struct.pack('<I',count));crcs=[]
        for i in range(count):
            crc=zlib.crc32(n.read(n.atlas+i*65536,65536));out.extend(struct.pack('<I',crc));crcs.append(crc)
        records.append(dict(banks=items,page_crc32=crcs))
    (ROOT/'tests/fixtures/atlas.bin').write_bytes(out)
    (ANALYSIS/'analysis/rendering/native-atlas.json').write_text(json.dumps(dict(version='cd_v1_0_1997_12_win95_e',cases=records),separators=(',',':'))+'\n')
    print(len(groups),'native atlas cases;',len(banks),'distinct banks')


if __name__=='__main__':main()
