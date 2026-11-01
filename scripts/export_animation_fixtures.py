#!/usr/bin/env python3
"""Package captured native animation states without requiring an emulator to test."""
from pathlib import Path
import json
import struct
ROOT=Path(__file__).resolve().parents[1]
ANALYSIS=ROOT.parent/'earthsiege2-reverse'


def main():
    data=json.loads((ANALYSIS/'analysis/models/native-animation.json').read_text())
    fixtures=data['fixtures'];out=bytearray(struct.pack('<I',len(fixtures)));snapshots=0
    def ints(*values):out.extend(struct.pack('<'+str(len(values))+'i',*values))
    for fixture in fixtures:
        name=fixture['key'].encode()+b'\0';ints(len(name));out.extend(name);ints(fixture['root'],len(fixture['cases']))
        for case in fixture['cases']:
            ints(len(case['ops']))
            for op,snapshot in zip(case['ops'],case['snapshots']):
                kind,*args=op
                ints(['set','target','rate','step','seek','seed'].index(kind))
                if kind=='seed':ints(*args[0])
                else:ints(*args)
                out.extend(struct.pack('<23h',*snapshot['state']))
                for key in ['root','world']:out.extend(struct.pack('<9hBB3i',*snapshot[key]))
                ints(snapshot['elapsed'],len(snapshot['locals']))
                out.extend(struct.pack('<'+str(len(snapshot['locals']))+'h',*snapshot['locals']))
                snapshots+=1
    (ROOT/'tests/fixtures/animation.bin').write_bytes(out)
    print(len(fixtures),'animation lists;',snapshots,'snapshots;',len(out),'bytes')


if __name__=='__main__':main()
