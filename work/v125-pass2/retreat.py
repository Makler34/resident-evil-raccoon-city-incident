from probe import *
from tools.re3_runtime.doors import sections
route=R3/'campaign/SLUS-00923/routes/main.txt'
tape=parse(txt(route))
def replay(lo,hi):
    f=BOOT
    for n,key in tape:
        m=min(hi,f+n)-max(lo,f)
        if m>0:yield m,key
        f+=n
        if f>=hi:return
h=host(Run)
def status():
    r=ram.player(h)
    r['bag']=[v for v in inventory(h)if v[0]]
    r['actors']=[[a[k] for k in ('slot','type','hp','xyz','yaw')]for a in ram.actors(h,range(16))if a['hp']>0 and a['gate']]
    room=r['logical']
    if room in ('R112','R111','R113','R125','R124','R21A','R218','R200'):
        r['linked']=ram.same_room(h,sections(room))
        r['doors']=[a['pc'] for i in range(8)if (a:=ram.action(h,i,sections(room)['scd']['length']))['action']==1]
    return r
def play(seq,record=None):
    for n,key in seq:
        if record is None:h.advance(n,key);continue
        while n:
            step=min(n,8)
            h.advance(step,key);n-=step
            if h.tick-record[-1]['tick']>=6:record.append(status())
def ammo():return sum(x for i,x in inventory(h) if i==6)
def countcombo(r):
    ids=[a[1] for a in r['actors']]
    return bool(52 in ids and sum(i in (16,17,18,19,20,21,23,47) for i in ids)>=3)
def run():
    h.advance(650)
    ram.button_sequence(h)
    assert h.tick==BOOT and flags(h)[:2]==[0,0]
    fork=92348
    play(replay(BOOT,fork))
    st=status()
    log('office',st['logical'],st['bag'],st['xyz'],st['yaw'])
    assert st['logical']=='R113'and ammo()==4
    setup=[st]
    for i in range(6):
        play(parse('b30 bx36 b80 w50'))
        setup.append(status())
        if ammo()==0:break
    log('left',ammo(),setup[-1]['logical'],setup[-1]['xyz'],setup[-1]['yaw'])
    result=dict(sha=sha(route.read_bytes()),fork=fork,spend='b30 bx36 b80 w50',setup=setup,trials=[])
    write('retreat.json',result)
    if ammo()!=0:return
    play(replay(fork,93060))
    enter=status()
    log('entry',enter['logical'],enter['xyz'],enter['hp'],enter['bag'])
    result['entry']=enter;write('retreat.json',result)
    if enter['logical']!='R112':return
    snap=h.checkpoint()
    base=[(2,'right'),*replay(93192,93690),(12,'up square')]
    history=[enter]
    play(base,history)
    point=status()
    log('turn',point['xyz'],point['yaw'],point['hp'],point['bag'])
    base_save=h.checkpoint()
    result.update(base=base,walk=history)
    f=0
    best=99999
    seen=set()
    for delta,n in itertools.product([0,-6,-12,-18,-24,-30,-36,-42,-48,-54,-60,6,12,24,36],[16,28,40,52,68,84]):
        h.rewind(base_save)
        seq=([(abs(delta),'right' if delta<0 else 'left')] if delta else [])+[(n,'up square')]
        trail=[point];play(seq,trail)
        now=status()
        x,y,z=now['xyz']
        dist=math.dist([x,z],[-5795,-9923])
        if dist<best:
            best=dist
            log('approach',delta,n,now['xyz'],now['yaw'])
        if dist>2600 or (x,z,now['yaw'])in seen:continue
        seen.add((x,z,now['yaw']))
        check=h.checkpoint()
        for turn in [0,-12,12,24,-24,36,-36]:
            h.rewind(check)
            sequence=([(abs(turn),'left' if turn>0 else 'right')]if turn else [])+parse('ux6 w6 ux6 w14 x6')
            path=trail.copy();play(sequence,path)
            if ram.room_id(h)=='R112'and ram.same_room(h,sections('R112')) and not h.read(0x800cc858)&0x00400000:
                continue
            play([(438,'')])
            p=status()
            f+=1
            ok=p['logical']=='R111' and p.get('linked') and p['hp']>0
            result['trials'].append(dict(delta=delta,n=n,turn=turn,exit=bool(ok),scene=p['logical'],hp=p['hp']))
            if not ok:continue
            log('exited',p['tick'],p['logical'],p['hp'],p['xyz'])
            result.update(exit=p,sequence=seq+sequence+[(438,'')],tail=path)
            write('retreat.json',result)
            a=h.checkpoint()
            for extra in [60,84,108,132,156,180,210,240,264,288]:
                h.rewind(a)
                track=[p]
                play([(extra,'')]+list(replay(94226,98950)),track)
                candidate=sorted({x['logical']for x in track if x.get('linked')})
                if len(candidate)>len(result.get('rooms',[])):
                    result.update(after=track,wait=extra,rooms=candidate)
                    write('retreat.json',result)
                    log('after',extra,candidate,track[-1]['hp'])
                if 'R21A'in candidate:break
            return
    write('retreat.json',result)
try:run()
finally:h.close()
