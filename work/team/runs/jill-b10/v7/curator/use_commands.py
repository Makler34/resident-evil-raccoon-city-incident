"""QA3-14. Сценарий без подмены состояния и без фиксированного такта прибытия.
Входной маршрут читается без изменений. Диагностические ветки записываются отдельно.
Параметры game, выходная папка, SHA-256 City.exe, лента от --new AB --intro.
"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'v5/qa'))
from trial import *
def contact(r,sign,margin=16):
    x,z,door,wire=endpoint(r)
    if not door or wire!=sign:return False
    return min(x+11390,-9590-x,z+22311,-20511-z,abs(z+21981))>=margin
def valid(r):
    flags=set(r['flags'].strip(',').split(','))
    return (r['room']=='108' and int(r['y'])==0 and int(r['hp'])>0 and r['page']=='0' and r['scene']=='0'
            and '3.37' in flags and '9.3' not in flags and '67:1' in r['inventory'].split(','))
def choose(seq,trace):
    # Prefer the nearest valid naturally reached point. If needed, test keys for one real turn.
    allow=[]
    for i,r in enumerate(trace):
        if not valid(r):continue
        if not (-11840<=int(r['x'])<=-9030 and -22900<=int(r['z'])<=-19950):continue
        if r['keys'] not in ('0','4096','2048','128','640'):continue
        def angles(sign):
            choices=[]
            for j in range(-43,44):
                p=r|dict(yaw=str(int(r['yaw'])+48*j))
                if contact(p,sign):
                    held=(r['keys']==('4096' if j>0 else '2048'))
                    steps=abs(j)+(0 if held or not j else 1)
                    choices.append((steps,j))
            if not choices:return None
            n,j=min(choices)
            return ['D' if j>0 else 'A']*n
        a,b=angles(False),angles(True)
        if a is None or b is None:continue
        score=abs(int(r['x'])+9691)+abs(int(r['z'])+22513)+abs(int(r['yaw'])-2419)/3+len(a)+len(b)
        allow.append((score,i,a,b))
    if not allow:return None
    _,pivot,a,b=min(allow)
    return pivot,a,b
def run(src,dest,exe,tapeFile):
    t=Trial(src,dest,exe)
    file=Path(tapeFile)
    cmds,_=expanded(file)
    routehash=sha(file)
    # No archived labels are carried into test filenames.
    t.run(('path',cmds,set()))
    trace=read(t.base/'path/trace.tsv')
    assert trace[0]['tick']=='0'
    checks={}
    def proof(reason):
        write(t.base/'results.json',dict(build=exe,routeSHA256=routehash,checks=checks,reason=reason,
                    manual=['Check two inspection messages and the invalid item line.',
                            'Check the real camera, flame, actors, first use and return.']))
    def block(reason):
        proof(reason);raise SystemExit(reason)
    sol=choose(cmds,trace)
    if sol is None:block('BLOCKED. Input must reach a position with filled lighter and both angles accessible in R108.')
    pivot,a,b=sol
    initial=trace[pivot];index=initial['inventory'].split(',').index('67:1')
    print('pivot',pivot,initial['x'],initial['z'],initial['yaw'],len(a),len(b),'slot',index,flush=True)
    branches=[];start={}
    menu=['TAB','-']+['S','-']*(index//2)+['D','-']*(index%2)+['ENTER']+['-']*6+['ENTER']
    for group,angle in [('outer',a),('inner',b)]:
        path=cmds[:pivot]+angle;first=len(path)
        for action in ['use','bag']:
            seq=path+(['E'] if action=='use' else menu)
            at=len(seq)
            if group=='outer':
                seq+=['-']*10
                ticks={first,at,at+1,at+10}
            elif action=='use':
                seq+=['-']*35+['E']+['-']*39+['E']+['-']*20
                ticks={first,at,at+2,at+20,at+36,at+55,at+76,at+90}
            else:
                seq+=['-']*138+['E']+['-']*185
                ticks={first,*range(at,at+30),*range(at+31,at+90,5),*range(at+90,at+114),at+138,at+139,len(seq)}
            label=group+'-'+action
            start[label]=(first,at)
            branches.append((label,seq,ticks))
    with cf.ThreadPoolExecutor(4) as pool:list(pool.map(t.run,branches))
    records=[]
    for g in ('outer','inner'):
        traces=[];frame=[];prefix=[];actions=[]
        for act in ('use','bag'):
            k=g+'-'+act
            f=t.base/k
            first,at=start[k]
            logs=read(f/'trace.tsv')
            assert len(logs)>first and logs[:pivot+1]==trace[:pivot+1],k
            r=logs[first]
            traces.append(logs);actions.append(at)
            frame.append(sha(f/f't{first}.png'))
            prefix.append(hashlib.sha256(bytes([10]).join((f/'trace.tsv').read_bytes().splitlines()[:first+2])).hexdigest())
            records.append(dict(name=k,parent=pivot,tick=first,action=at,point=endpoint(r),state=r,trace_sha256=prefix[-1],png_sha256=frame[-1]))
        write(t.base/'states.json',records)
        checks[g+'-equal-state']=prefix[0]==prefix[1] and frame[0]==frame[1]
        checks[g+'-position']=valid(r) and contact(r,g=='inner',1)
        if not all(checks[a] for a in [g+'-equal-state',g+'-position']):block('BLOCKED. Position or state no longer reproducible, inspect states.json.')
        e,m=traces
        ae,am=actions
        def lit(row):return '9.3' in row['flags'].split(',')
        checks[g+'-action-no-fire']=not any(map(lit,e[first:]))
        checks[g+'-inventory-retained']=all('67:1' in row['inventory'].split(',') for row in m[first:])
        if g=='outer':
            checks['outer-action-street']=all(row['cut']==r['cut'] and row['scene']=='0' and row['page']=='0' for row in e[first:])
            checks['outer-menu-refused']=not any(map(lit,m[first:])) and m[-1]['page']=='1' and m[-1]['cursor']==str(index)
        else:
            checks['inner-action-read']=e[ae+20]['cut']=='6' and e[ae+55]['cut']=='6' and e[ae+90]['cut']==r['cut'] and e[ae+90]['page']=='0'
            checks['manual-67']=not lit(m[am+7]) and lit(m[am+8]) and m[am+8]['cut']=='6'
            checks['logical-cut-back']=m[am+96]['cut']=='6' and m[am+97]['cut']=='3'
            checks['door-becomes-available']=m[am+139]['event']=='door-262' and m[-1]['room']=='109'
            frames={int(r['tick']):r['raw_rgb_sha256'] for r in read(t.base/'inner-bag/frames.tsv')}
            checks['visible-hold']=len({frames[q] for q in range(am+98,am+111)})==1 and frames[am+111]!=frames[am+110]
    assert sha(file)==routehash and meta(t.src)==t.ids
    print(checks)
    proof('Independent visual review also required.')
    return int(not all(checks.values()))
if __name__=='__main__':raise SystemExit(run(*sys.argv[1:]))
