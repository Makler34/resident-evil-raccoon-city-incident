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
    write('egress.json',result)
    if ammo()!=0:return
    play(replay(fork,93060))
    enter=status()
    log('entry',enter['logical'],enter['xyz'],enter['hp'],enter['bag'])
    result['entry']=enter;write('egress.json',result)
    if enter['logical']!='R112':return
    snap=h.checkpoint()
    for i,(wait,angle,extra) in enumerate(itertools.product([0,24,52,84,108,132,165,204],[0,2,-2,4,-4,6,-6],[0,12])):
        h.rewind(snap)
        commands=[]
        if wait:commands.append((wait,''))
        if angle:commands.append((abs(angle),'right' if angle>0 else 'left'))
        commands.extend(replay(93192,93690))
        if extra:commands.append((extra,'up square'))
        commands+=parse('ux8 w8 ux6 w24')
        trace=[enter]
        play(commands,trace)
        near=status()
        play([(390,'')])
        end=status()
        success=end['logical']=='R111' and end.get('linked')and end['hp']>0
        simultaneous=sum(countcombo(r) and r['logical']=='R112' for r in trace)
        row=dict(index=i,wait=wait,angle=angle,extra=extra,room=end['logical'],end_hp=end['hp'],xyz=near['xyz'],best_distance=int(min(math.dist([r['xyz'][0],r['xyz'][2]],[-5602,-9900])for r in trace if r['logical']=='R112')),simultaneous=simultaneous,exit=bool(success))
        result['trials'].append(row)
        if i%10==0 or success:log('trial',row);write('egress.json',result)
        if success:
            result['walk']=trace+[end]; result['commands']=commands
            if simultaneous:break
    if result.get('walk') and result['trials'][-1]['exit']:
        # Wait until a movement input actually advances the player. Restore just before it.
        for _ in range(155):
            state=h.checkpoint();before=status();h.advance(2,'up square')
            if status()['xyz']!=before['xyz']:
                h.rewind(state);break
        trail=[status()]
        play(replay(94226,98950),trail)
        result['after']=trail
        log('after',sorted({x['logical']for x in trail}),trail[-1]['xyz'])
    write('egress.json',result)
try:run()
finally:h.close()
