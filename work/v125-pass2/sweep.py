from probe import *
from tools.re3_runtime.doors import sections
from tools.re3_runtime.ram import same_room,action,setup,HERO,ready,await_init
portals=[p for p in out('portals')if p['game']=='3']
def via(a):
    b=a['dst']
    return dict(previous=int(a['src'][1:],16),exit=dict(resource=b,stage=int(b[1])-1,room=int(b[2:],16),cut=int(a['cut']),position=json.loads(a['xyz']),angle=int(a['yaw']),floor=int(a['dst_floor'])))
def grab():
    p=ram.player(h)
    if p['logical'] in ['R106','R10F','R121','R10A']:
        sec=sections(p['logical'])
        p['linked']=same_room(h,sec)
        if p['linked']:
            p['doors']=[str(i)+'@'+str(a['pc']) for i in range(32)if (a:=action(h,i,sec['scd']['length']))['action']==1]
            p['bag']=[q for q in inventory(h)if q[0]]
            p['state']=ram.flag(h,3,9)
    return p
def wait_door(dst,acts):
    begin=ram.room_id(h)
    for i in range(128):
        b='cross'if i%2==0 and ram.room_id(h)==begin else ''
        h.advance(8,b)
        if i%6==0:acts.append([i,ram.room_id(h),h.read(ram.SCRIPT)])
        if ram.room_id(h)==dst and same_room(h,sections(dst)):return i
    return -1
def run(k,hero,with_key):
    h.rewind(boot)
    src={'R106':'R104','R121':'R11F','R10A':'R109'}[k]
    t=next(p for p in portals if p['src']==src and p['dst']==k)
    st={'flag.3.9':int(k=='R121')}
    d=next(p for p in portals if p['src']==k and p['dst']=='R10F')
    assert not setup(h,k,hero,via(t),st)
    info=await_init(h,sections(k))
    assert info['linked']and info['logical']==k and info['easy']==info['alt']==0
    ready(h,sections(k))
    start=grab()
    r=dict(scene=k,entry=src+'+'+t['pc'],hero=hero,door=d['pc'],lock=d['lock'],key=d['key'],insert=with_key,st=st,start=start,walk=[],tests=[])
    if not start.get('linked') or d['slot']+'@'+d['pc'] not in start['doors']:return r
    if with_key:
        p=h.read(0x800D23B4)
        bag=inventory(h)
        assert not any(i==int(d['key']) for i,n in bag)
        i=next(i for i,v in enumerate(bag) if v==[0,0])
        h.put(p+4*i,int(d['key']),'B')
        h.put(p+4*i+1,1,'B')
    xs,zs=zip(*json.loads(d['vertices']))
    y=int(d['src_floor'])
    ram.place(h,[sum(xs)//4,-1800*y,sum(zs)//4],0,y)
    # From here: input and read-only observation. No calling actions or writing locks.
    r['before']=grab()
    r['ticks8']=wait_door('R10F',r['walk'])
    r['first']=grab()
    if r['ticks8']<0:return r
    h.advance(144)
    r['inside']=grab()
    assert r['inside']['linked'] and r['inside']['logical']=='R10F'
    cp=h.checkpoint()
    target=(-15242,-20793)
    def score(p):return round(math.hypot(p[0]-target[0],p[2]-target[1]))
    def sweep(base):
        h.rewind(base)
        poses=[]
        for turn in range(-48,53,6):
            h.rewind(base)
            if turn:h.advance(abs(turn),'left'if turn<0 else 'right')
            for n in range(10,101,10):
                h.advance(10,'up square')
                p=ram.player(h)
                poses.append([score(p['xyz']),turn,n,p['xyz'],p['yaw']])
        return poses
    s=sweep(cp)
    r['sweep']=s
    log('closest',min(s),'ends',[(t[1],t[3][::2])for t in s if t[2]==100])
    for pre in ('r12 us92','r6 us98','r18 us98','r12 us116','us104','r14 us76'):
        h.rewind(cp)
        for n,b in parse(pre):h.advance(n,b)
        mid=h.checkpoint()
        best=sorted(sweep(mid))
        log(pre,best[0])
        r['tests'].append([pre,best[:3]])
        for sc,t,n,xyz,yaw in best[:4]:
            if sc>1250:break
            h.rewind(mid)
            if t:h.advance(abs(t),'left'if t<0 else 'right')
            h.advance(n,'up square')
            assert ram.player(h)['xyz']==xyz
            a=[]
            if wait_door('R106',a)>=0:
                r['result']=[pre,t,n,xyz,grab(),a]
                log('found',pre,t,n,xyz)
                return r
    return r
h=host(Host)
try:
    ram.button_sequence(h)
    ram.start_gate(h)
    boot=h.checkpoint()
    r=run('R10A','jill',True)
    write('boutique-sweep.json',r)
finally:h.close()
