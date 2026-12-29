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
    if h.tick>99664 and not 0x80010000 < h.read(0x800D23B4)<0x801ff000:return dict(tick=h.tick,logical=r['logical'],hp=r['hp'],linked=False,bag=None)
    r['bag']=[v for v in inventory(h)if v[0]]
    r['actors']=[[a[k] for k in ('slot','type','hp','xyz','yaw')]for a in ram.actors(h,range(16))if a['hp']>0 and a['gate']]
    room=r['logical']
    if room in ('R112','R111','R113','R125','R124','R21A','R218','R200','R201','R21B','R202'):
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
    # Rerun from boot and branch in memory before leaving the alley.
    q=j(Q/'zero.json')
    h.advance(650);ram.button_sequence(h)
    assert h.tick==BOOT and flags(h)[:2]==[0,0] and sha(route.read_bytes())==q['sha']
    play(replay(BOOT,q['fork']))
    assert status()==q['setup'][0]
    for s in q['setup'][1:]:
        play(parse(q['spend']))
        assert status()==s
    play(replay(q['fork'],93060))
    assert status()==q['entry'] and ammo()==0
    trace=[status()]
    for n,key in q['commands']:
        for _ in range(n):
            h.advance(1,key)
            if h.tick%2==0:trace.append(status())
    assert status()==q['exit']
    for sample in q['formation']:
        assert sample in trace
    cont=[status()]
    play([(q['wait'],'')]+list(replay(94226,98950)),cont)
    assert cont==q['after']
    s=h.checkpoint()
    log('fork',h.tick,cont[-1]['logical'])
    doc=dict(fork=h.tick,attempts=[])
    for wait in [0,6,12,24,36,48,60,90,120,180,210,270,330]:
        h.rewind(s)
        if wait:h.advance(wait)
        play(replay(98950,100264))
        save=h.checkpoint()
        for delta in [0,-4,-8,4,8,-12,12]:
            h.rewind(save)
            seq=[(18+delta,'right')]+list(replay(100282,100558))+parse('ux8 w8 ux6 w14 x6')
            trace=[status()]
            play(seq,trace)
            last=trace[-1]
            row=dict(before=wait,delta=delta,room=last['logical'],hp=last['hp'],end=last.get('xyz'),exit=False)
            doc['attempts'].append(row)
            if ram.room_id(h)=='R200' and not h.read(0x800cc858)&0x00400000 and ram.same_room(h,sections('R200')):continue
            h.advance(494)
            arrived=status()
            if arrived['logical']!='R201' or not arrived.get('linked'):continue
            row.update(exit=True)
            after=[arrived]
            play(replay(101094,104210),after)
            rooms=sorted({x['logical']for x in after if x.get('linked')})
            log('exit',row,rooms,after[-1]['hp'],after[-1]['bag'])
            if len(rooms)>len(doc.get('rooms',[])):
                doc.update(before=wait,delta=delta,inputs=seq,trace=trace,arrival=arrived,after=after,rooms=rooms)
                write('parking.json',doc)
            if 'R21B'in rooms:return
    write('parking.json',doc)
try:run()
finally:h.close()
