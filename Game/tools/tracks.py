"""Convert shot references only. No inputs, saves, HP, inventory or completed paths."""
import json
from pathlib import Path
src=Path('E:/RC/Raccoon-City/.local/re3-6c2d39bc5e/campaign/SLUS-00923/routes/main.json')
visits=json.loads(src.read_bytes())['visits']
# Position references delimit shots. The game decides when and how to play each one.
ranges={0:[(3876,4752),(5556,6696)],1:[(7020,11088)],6:[(23460,23556)],
        10:[(38412,38868)],11:[(40740,41388),(41904,44328)],13:[(53160,53388),(54360,54612)],
        16:[(57552,57588),(59244,59328)]}
with (Path(__file__).resolve().parents[1]/'data'/'cutscenes.tsv').open('w',encoding='ascii') as file:
    for visit, intervals in ranges.items():
        v=visits[visit]
        room=int(v['scene'][1:],16)
        actors=[]
        for s in v['samples']:
            actors=s.get('actors',actors)
            if not any(start<=s['tick']<=end for start,end in intervals):continue
            p=s['player']
            k=[visit,s['tick'],room,p['cut']]
            print(*k,-1,0,*p['xyz'],p['yaw'],sep='\t',file=file)
            for a in actors:
                # The alley shot masks actors individually. Keep the final open
                # poses in the earlier scene, as the runtime needs them on exit.
                if visit==0 and 5556<=s['tick']<=6696 and not a[5]:continue
                print(*k,a[0] if a[0]>=0 else 15,a[1],*a[6:10],sep='\t',file=file)
