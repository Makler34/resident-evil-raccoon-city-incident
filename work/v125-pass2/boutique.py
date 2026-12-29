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
    paths=['r10 us38 l15 us21 ux6','r10 us40 l15 us24 ux6','r10 us42 l12 us22 ux6','r10 us38 l20 us23 ux6','r10 us40 l14 us17 ux6','r10 us38 l18 us19 ux6','r10 us34 l18 us25 ux6','r10 us36 ux6','r10 us44 ux6','us22 r22 us22 ux6','us26 r28 us20 ux4','r9 us37 ux6','r11 us39 ux6','us26 r23 us24 ux5','r10 us48 ux6','us22 r17 us27 ux6','us30 r26 us18 ux6'] if k=='R10A' else ['ds6 w22 us10 ux4','ds6 w22 r12 us10 ux4','ds6 w22 l12 us10 ux4','r40 us10 ux6','l62 us10 ux6','ds6 w22 l14 u10 ux6','ds6 w24 r15 u10 ux6','ds6 w25 r15 us13 ux4','ds6 w25 l15 us13 ux4']
    for seq in paths:
        h.rewind(cp)
        u=dict(seq=seq,trace=[],walk=[])
        r['tests'].append(u)
        for n,key in parse(seq):
            h.advance(n,key);u['trace'].append(grab())
        dst='R121' if r['inside']['state']else 'R106'
        u['ticks8']=wait_door(dst,u['walk'])
        if u['ticks8']>=0:
            u['landing']=grab()
            h.advance(144)
            u['ready']=grab()
            h.advance(48,'up')
            u['moved']=grab()
            r['back']=dst
            break
    return r
h=host(Host)
try:
    ram.button_sequence(h)
    ram.start_gate(h)
    boot=h.checkpoint()
    trials=[]
    for k in (['R10A'] if 'alt' in sys.argv else ['R106','R121']):
        for hero in ['jill','carlos']:
            for key in [False,True]:
                r=run(k,hero,key)
                trials.append(r)
                log(k,hero,key,r.get('ticks8'),r.get('back'),r.get('first',{}).get('logical'))
                write('boutique-alt.json'if k=='R10A'else 'boutique.json',trials)
finally:h.close()
