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
    write('zero.json',result)
    if ammo()!=0:return
    play(replay(fork,93060))
    enter=status()
    log('entry',enter['logical'],enter['xyz'],enter['hp'],enter['bag'])
    result['entry']=enter;write('zero.json',result)
    if enter['logical']!='R112':return
    snap=h.checkpoint()
    ref=j(Q/'retreat.json')
    base=ref['base']
    def facing(p):
        a=p['yaw']*math.pi/2048
        forward=lambda e:round((e[3][0]-p['xyz'][0])*math.cos(a)-(e[3][2]-p['xyz'][2])*math.sin(a))
        ahead=[e for e in p['actors'] if e[1] in (16,17,18,19,20,21,23,47) and forward(e)>0]
        chaser=[e for e in p['actors'] if e[1]==52 and forward(e)<0]
        return len(ahead)==3 and bool(chaser) and not p['stop'] and p.get('linked') and p['logical']=='R112'
    best=0
    for theta in [12,10,14,8,16,6]:
        for delay in (0,2,4,6,8,10,12,14,16,20,24,30,40,52,60,74,90):
            h.rewind(snap)
            split=base[:18]+[(theta,'right')]+([(delay,'')]if delay else [])+[(theta,'left')]
            trac=[enter]
            play(split,trac)
            if theta==12 and delay==0:log('inspect',[(r['tick'],r['yaw'],r['xyz'],len(r['actors']))for r in trac[-5:]])
            if not any(facing(r) for r in trac):continue
            log('formation',theta,delay,[(r['tick'],r['yaw'])for r in trac if facing(r)][:3])
            play(base[18:],trac)
            mid=status()
            fork2=h.checkpoint()
            if mid['xyz'][0]<-10000:continue
            for extra,yaw in [(16,12),(30,12),(0,12),(16,0),(0,0),(16,-12),(36,0),(40,18)]:
                h.rewind(fork2)
                tail=([(extra,'up square')] if extra else [])+([(abs(yaw),'left'if yaw>0 else 'right')]if yaw else [])+ref['sequence'][2:]
                trail=trac.copy()
                play(tail[:-1],trail)
                if ram.room_id(h)=='R112'and ram.same_room(h,sections('R112'))and not h.read(0x800cc858)&0x00400000:continue
                h.advance(438)
                end=status()
                ok=end['logical']=='R111'and end.get('linked') and end['hp']>0
                result['trials'].append(dict(theta=theta,delay=delay,extra=extra,yaw=yaw,hp=end['hp'],room=end['logical'],ok=ok))
                if not ok:continue
                log('exited',end['tick'],end['hp'])
                cmds=split+base[18:]+tail
                follow=h.checkpoint()
                for extra_wait in [60,84,108,132,156,180,210,240,264,288]:
                    h.rewind(follow)
                    after=[end]
                    play([(extra_wait,'')]+list(replay(94226,98950)),after)
                    rooms=sorted({x['logical']for x in after if x.get('linked')})
                    if len(rooms)>best:
                        result.update(formation=[r for r in trail if facing(r)],exit=end,commands=cmds,walk=trail,after=after,wait=extra_wait,rooms=rooms)
                        write('zero.json',result)
                        best=len(rooms)
                        log('after',rooms,after[-1]['hp'])
                    if 'R21A'in rooms:return
                if best>=2:return
    write('zero.json',result)
try:run()
finally:h.close()
