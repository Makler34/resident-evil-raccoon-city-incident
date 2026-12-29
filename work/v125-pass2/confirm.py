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
h=host(__import__("tools.re3_campaign.trace",fromlist=["Console"]).Console)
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
    # Entire branch from boot in the read-only Console. No retries or restored checkpoints.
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
    branch=j(Q/'parking.json')
    assert h.tick==branch['fork']
    h.advance(branch['before'])
    play(replay(98950,100264))
    seq=branch['inputs']
    onward=[status()]
    play(seq,onward)
    assert onward==branch['trace']
    h.advance(494)
    assert status()==branch['arrival']
    last=[status()]
    play(replay(101094,104210),last)
    assert last==branch['after']
    assert last[-1]['logical']=='R21B' and last[-1]['hp']==116 and [51,1]in last[-1]['bag'] and [6,0] in last[-1]['bag']
    write('confirmed.json',dict(boot=BOOT,source_sha=q['sha'],formation=q['formation'],health=[q['entry']['hp'],q['exit']['hp'],cont[-1]['hp'],last[-1]['hp']],visits=list(dict.fromkeys(r['logical'] for r in trace+cont+onward+last if r.get('linked'))),garage=branch['arrival'],office=last[-1],steps=len(trace)+len(cont)+len(onward)+len(last)))
    log('PASS',last[-1]['logical'],last[-1]['hp'],last[-1]['bag'])
try:run()
finally:h.close()
