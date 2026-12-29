from common import *
import tempfile,time
T=R2/'tools/re2_spatial/runtime'
sys.path.insert(0,str(R2.resolve()))
from tools.re2_spatial.runtime.core import PSX
runtime=Path(os.environ.get('RE2_RUNTIME','E:/RE2/work/trace'))
run=sys.argv[1]
seed=run.startswith('seed')
disc=int(run[-1])if seed else 1 if run.startswith('leon')else 2
second='_b-'in run
q=None if seed else j(T/'visits'/(run+'.json'))
if second:
    with tempfile.TemporaryDirectory(prefix='rc125-card-') as tmp:
        fn=Path(tmp)/'control'
        subprocess.run([sys.executable,'-B',__file__,'seed'+str(3-disc),str(fn)],check=True)
        card=fn.read_bytes()
        assert sha(card)==q['card'],(sha(card),q['card'])
time0=time.perf_counter()
ps=PSX(runtime,Path(f'E:/RE2/disc{disc}'),Path(tempfile.mkdtemp(prefix='rc125-core-')))
# Per-disc symbols from re2_spatial/runtime/engine.py loc(). Only the synthetic B prerequisite
# is generated in isolation, using make_card("empty"). Campaign input is controller-only.
mem=ps.ram
save,sysf,door,aot=(n-72*(disc-1)for n in (0xD44A4,0xCFB74,0xDF348,0xCE558))
st=sysf+100;room=st-0x18B4;stage=save+888;player=st+32
def read(addr,fmt):return struct.unpack_from('<'+fmt,mem,addr)
def word(a):return read(a,'I')[0]
def pt(a):return word(a)&0x1fffff
def roomid(a,b):return f'{a+1:X}{b:02X}'
def boot(i):
    if second:
        if i>360 and (i%37)<3 and (i<750 or i>1900):return 'start'
        return 'x' if i>860 and i<1850 and i%110<5 else ''
    if i<550:return 'start' if i>360 and i%37<3 else ''
    if i in range(830,835):return 'down'
    if any(n<=i<n+4 for n in (870,1040,1170,1300,1450,1600)):return 'x'
    return 'start' if i>=1700 and i%59<3 else ''
def sample():
    a,b,cut=read(stage,'3h')
    return roomid(a,b),cut,list(read(player+56,'3i')),read(player+0x156,'h')[0]
def make():
    assert not word(save+1416) and not word(save+1420)
    struct.pack_into('<I',mem,sysf,word(sysf)|0x200000)
    for i in range(1,16001):
        ps.step('start' if i%150<4 and i<9000 else 'x' if i%130<5 else '')
        if i%100==0 and ps.card()[8192:8194]==b'SC':
            ps.step('',240);break
    b=ps.card()
    assert b[8192:8194]==b'SC'
    with Path(sys.argv[2]).open('xb') as f:f.write(b)
def state():
    k,cut,pos,hp=sample()
    return dict(scene=k,xyz=pos,yaw=read(player+118,'h')[0]%4096,cut=cut,hp=hp,door=mem[door],floor=mem[player+0x106],key20=int(bool(word(save+1424)&(0x80000000>>20))))
def active():
    origin=pt(room)
    events=[]
    for i,raw in enumerate(read(aot,'32I')):
        p=raw&0x1fffff
        if not p or p>=0x1fffc0:continue
        act,flag=read(p,'2B')
        rec=[i,p-origin-2,act,flag]
        if act==1:
            off=p+(20 if flag&128 else 12)
            x,y,z,yaw,a,b,c,f=read(off,'4h4B')
            rec+=[roomid(a,b),[x,y,z],yaw%4096,c,f,*read(off+15,'2B')]
        events.append(rec)
    return events
def cp():
    return (ps.save(),ps.frame)
def go(q):
    ps.load(q[0]);ps.frame=q[1]
def memo():
    return dict(frame=ps.frame,**state(),actions=active())
def challenge():
    # Limited probes only at authentic positions. Never reposition the character or modify flags.
    back=cp()
    docs=[]
    for turn in ('','left','right','down'):
        go(back);s=memo()
        pads=[]
        steps=[(turn,32),('x',6),('',6),('up x',6),('up',6),('x',6),('',6),('up x',6),('up',6),('x',6),('',12)]
        for key,n in steps:
            ps.step(key,n);pads.append([key,n])
            if mem[door] or sample()[0]!=s['scene']:break
        row=dict(frame=s['frame'],pads=pads,begin=s,end=memo())
        if row['end']['door']or row['end']['scene']!=s['scene']:
            ps.step('',450);row['late']=state()
        docs.append(row)
    go(back)
    return docs
def loop():
    # Walk back from the actual arrival out of 609 to the second office through 60B.
    back=cp()
    tested=[]
    best=None
    for wait in [12,36,72,132,180]:
        if best:break
        for turn,amount in [('left',42),('right',42),('left',50),('right',50),('left',32),('right',32),('left',26),('right',26),('left',38),('right',38),('left',58),('right',58)]:
            go(back);pads=[];path=[]
            def step(key,n):
                ps.step(key,n);pads.append([key,n]);path.append(state())
            step('',wait);step(turn,amount)
            for i in range(13):
                step('up square'+(' x'if i>=3 and i%2 else ''),6)
                if mem[door] or sample()[0]!='60B':break
            trial=dict(wait=wait,turn=turn,amount=amount,first=path[1],end=path[-1])
            tested.append(trial)
            if mem[door]or sample()[0]!='60B':
                for i in range(120):
                    step('',6)
                    if mem[door]==0 and sample()[0] in ('60A','609'):break
                trial['late']=state()
                if sample()[0]=='60A':
                    step('',60);step('up',72)
                    best=dict(inputs=pads,trace=path,final=memo());break
    go(back)
    return dict(first=memo(),tested=tested,success=best)
def leon_vent():
    checkpoint=cp()
    log=dict(baseline=memo(),paths=[])
    def stream(name,scene):
        tape=T/'pads'/(name+'.json')
        ref=j(T/f'visits/{name}.json')
        assert ref['tape']==sha(tape.read_bytes())
        v=ref['visits']
        i=next(i for i,s in enumerate(v[:-1]) if s['r']==scene and v[i+1]['r']==('609' if scene=='60A' else '60B'))
        l=v[0]['frame']
        return [s for s,n in j(tape)for _ in range(n)][v[i]['frame']-l:v[i+1]['frame']-l]
    for name in ['leon_a-vent','claire_b-clear','claire_a-evacuation']:
        go(checkpoint)
        path=dict(input_route=name,trace=[],entered=False)
        log['paths'].append(path)
        keys=stream(name,'60A')
        key0=None
        for dt,b in enumerate(keys+['x'if (i//6)%2 else ''for i in range(600)]):
            ps.step(b)
            r=state()
            z0=[a for a in active()if a[0]==1 or a[2]==1]
            key=(r['scene'],r['door'],r['cut'],z0)
            if key0!=key or dt%60==0:path['trace'].append(dict(t=dt,state=r,doors=z0));key0=key
            if r['scene']=='609' and r['door']==0 and active() and any(a[2]==1 and a[4]=='60B' for a in active()):
                path['entered']=True;path['enter']=memo();break
            if r['scene']=='60B' and r['door']==0:break
        print('leon B alternate',name,path['entered'],r['scene'],r['hp'],flush=True)
        savej('leon-b-vent',log)
        if path['entered']:
            path['attempts']=challenge()
            path['out']=[]
            for dt,b in enumerate(stream('leon_a-vent','609')+['x'if(i//8)%2 else ''for i in range(420)]):
                ps.step(b);r=state()
                if dt%12==0:path['out'].append(dict(t=dt,state=r,doors=[a for a in active()if a[2]==1]))
                if r['scene']=='60B'and r['door']==0:break
            path['last']=memo()
            if r['scene']=='60B':path['loop']=loop()
            savej('leon-b-vent',log)
            break
    go(checkpoint)
def runpad():
    tape=T/'pads'/(run+'.json')
    assert sha(tape.read_bytes())==q['tape']
    seq=iter(j(tape));left=0;key=''
    def advance(target):
        nonlocal left,key
        while ps.frame<target:
            if not left:key,left=next(seq)
            used=min(left,target-ps.frame)
            ps.step(key,used);left-=used
    vs=q['visits']
    watch={'103','602','609'}
    last=len(vs)-1
    doc=dict(run=run,disc=disc,tape=q['tape'],card=q['card'],observed=[],attempts=[],detours=[])
    for vi,item in enumerate(vs[:last+1]):
        advance(item['frame'])
        k,cut,pos,hp=sample()
        assert (ps.frame,k,cut,pos,hp)==(item['frame'],item['r'],item['cut'],item['pos'][:3],item['hp']),(run,vi,ps.frame,k,cut,pos,hp)
        origin=pt(room)
        assert [pt(origin+d)-origin if word(origin+d) else 0 for d in (72,76,80)]==item['sections']
        if vi<last:continue
        assert k=='609' and item['id']=='60A:1554'
        doc['attempts']=challenge()
        first=memo()
        row=dict(visit=vi,scene=k,entry=item['id'],start=first,states=[])
        doc['observed'].append(row)
        seq0=cp()
        for name in ['leon_a-vent','claire_a-evacuation','claire_b-clear']:
            go(seq0)
            ref=j(T/f'visits/{name}.json')
            path=T/f'pads/{name}.json'
            assert sha(path.read_bytes())==ref['tape']
            vv=ref['visits']
            ind=next(i for i,s in enumerate(vv)if s['r']=='609')
            keys=[b for b,n in j(path)for _ in range(n)][vv[ind]['frame']-vv[0]['frame']:vv[ind+1]['frame']-vv[0]['frame']]
            doc['tail']=name
            row['states']=[]
            prev=None
            for b in keys+['x'if (i//6)%2 else ''for i in range(500)]:
                s=state()
                if s['door']or s['scene']!='609':break
                events=active()
                val=(s['scene'],s['cut'],s['door'],s['floor'],s['key20'],events)
                if val!=prev:
                    row['states'].append(dict(start=ps.frame,until=ps.frame,first=s,last=s,actions=events))
                    prev=val
                else:row['states'][-1].update(until=ps.frame,last=s)
                ps.step(b)
            row['request']=ps.frame
            for step_index in range(780):
                if not mem[door]and sample()[0]=='60B'and any(x[2]==1 and x[4]=='60A'for x in active()):break
                ps.step('')
            row.update(next=memo(),out='609:1036' if sample()[0]=='60B'else'')
            print(name,sample(),flush=True)
            savej(run,doc)
            if sample()[0]=='60B':
                ps.step('',3)
                detour=loop()
                doc['detours'].append(detour)
                print('loop',run,len(detour['tested']),bool(detour['success']),flush=True)
                break
        break
    doc['through_visit']=last
    savej(run,doc)
    print('PASS',run,len(doc['observed']),len(doc['attempts']),flush=True)
try:
    if second:ps.card(card)
    for i in range(1,2701 if second else 2981):ps.step(boot(i))
    while mem[door]!=0 and ps.frame<3210:ps.step()
    ps.step('',3)
    assert sample()[0]==('104' if second else '100')and word(st)>>30==(disc-1)*2+int(second)
    if seed:make()
    else:runpad()
finally:ps.close()
