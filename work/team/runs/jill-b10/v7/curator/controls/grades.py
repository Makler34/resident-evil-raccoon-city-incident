"""Cross-check Windows routes against donor geometry. Read-only except for a new output folder."""
from pathlib import Path
import csv,sys,json,itertools
here=Path(__file__).resolve().parent
def read(p):
    with p.open('r',encoding='utf-8-sig',newline='')as f:return list(csv.DictReader(f,delimiter='\t'))
def flat(p):
    return json.loads(p.read_text(encoding='utf-8-sig'))
def require(b,*why):
    if not b:raise AssertionError(why)
def check(path,raw,ramps,out):
    rooms={'101':{6:'101_6',10:''},'102':{5:'102_5'},'103':{23:'103_23'},
           '104':{3:'',10:'104_10_12',11:'104_11',12:'104_10_12',27:''},
           '105':{0:'',18:''},'106':{0:'map',12:'106_12',27:'106_27',28:'106_28',29:'106_29'},
           '108':{1:'slope',2:'slope'},'200':{3:'',5:'',43:''}}
    places=[r for r in read(path) if r['physical'] in rooms and r['source']=='sca'
            and r['kind'] in {'stairs','slope'} and r['atlas']]
    expected={(room,i)for room,p in rooms.items()for i in p}
    # R105 #1 overlaps #0 and is disabled for ordinary player traversal.
    require({(p['physical'],int(p['sca']))for p in places}==expected|{('105',1)},'review new or missing geometry')
    runs=raw/'v7-chapter'
    exe=flat(runs/'identity.json')['exe']
    ids=flat(raw/'v7-vertical/identity.json')
    require(ids['City.exe' if 'City.exe' in ids else 'Raccoon City.exe']==exe and {r['exe_sha256'] for r in read(ramps/'slopes.tsv')}=={exe},'different executables')
    output=[];sampled=[]
    for story in ['AB','BA']:
        traces={'':read(runs/story/'trace.tsv'),'slope':read(ramps/(story+'.tsv'))}
        for room,i in sorted(expected):
            tags=[r for r in places if r['physical']==room and r['sca']==str(i)]
            require(len({(r['corners_xz'],r['y0'],r['y1'])for r in tags})==1,'variants',tags)
            spot=tags[0];tag=rooms[room][i]
            if tag not in traces:traces[tag]=read(raw/'v7-vertical'/(story+'-'+tag+'.tsv'))
            points=[tuple(map(int,v.split(',')))for v in spot['corners_xz'].split()]
            def inside(row):
                x,z=int(row['x']),int(row['z'])
                cross=[(u-a)*(z-b)-(v-b)*(x-a)for(a,b),(u,v)in zip(points,points[1:]+points[:1])]
                return min(cross)>=0 or max(cross)<=0
            low,high=spot['y0'],spot['y1']
            last=None;progress=set()
            for j,r in enumerate(traces[tag]):
                if r['room']!=room:last=None;continue
                if r['y'] not in (low,high):continue
                if last is not None and r['y']!=traces[tag][last]['y']:
                    segment=traces[tag][last:j+1]
                    match=[f for f in segment[1:-1] if inside(f)]
                    if len(match)>=2 and any(int(f['keys'])&384 for f in segment):
                        action='up'if r['y']==high else 'down'
                        start=segment[0];progress.add(action)
                        cuts=','.join(c for c,_ in itertools.groupby(f['cut']for f in segment))
                        diffs=[abs(int(a['y'])-int(b['y']))for a,b in zip(segment,segment[1:])]
                        ident='|'.join(t['id']for t in tags)
                        output.append([story,spot['atlas'],ident,tag or 'chapter',action,start['tick'],r['tick'],cuts,start['y'],r['y'],len(match),max(diffs),exe])
                        for f in segment:sampled.append([story,ident,tag or 'chapter',*[f[k]for k in 'tick room cut x y z yaw keys mode page pose'.split()]])
                last=j
            require(progress=={'up','down'},story,room,i,progress)
    out.mkdir(exist_ok=False,parents=True)
    for name,fields,rows in [('crossings','order atlas place tape move enter leave cuts y_from y_to inside_samples max_dy city_sha256',output),
                             ('positions','order place tape tick room cut x y z yaw keys mode page pose',sampled)]:
        with (out/(name+'.tsv')).open('x',encoding='utf-8-sig',newline='')as f:
            w=csv.writer(f,delimiter='\t',lineterminator='\n');w.writerow(fields.split());w.writerows(rows)
    print('stairways and inclines',len(expected),'both directions and stories','crossings',len(output),'states',len(sampled))
if __name__=='__main__':check(*(Path(x).resolve() for x in sys.argv[1:]))
