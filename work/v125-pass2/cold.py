from probe import *
from tools.re3_runtime.doors import sections
# All PS1 memory writes and memory cards are disabled. Rewind is local to this process.
tape=R3/'campaign/SLUS-00923/routes/main.txt'
rec=R3/'review/SLUS-00923/recordings.json'
branches=j(rec)['branches']
h=host(Run)
log('cold')
def test(site):
    br=branches[site]
    marks=br['visits'][-1]['samples']
    goal=marks[0]['tick']+48
    assert h.tick==br['fork']
    save=h.checkpoint()
    p=ram.player(h)
    source=site.split('.')[0]
    assert p['logical']==source and p['xyz']==br['visits'][0]['samples'][0]['player']['xyz']
    result=dict(site=site,route_sha=sha(tape.read_bytes()),recording_sha=sha(rec.read_bytes()),fork=p,entry=[],tests=[])
    for n,key in parse(br['pad']):
        while n and h.tick<goal:
            d=min(n,12-h.tick%12)
            h.advance(d,key)
            n-=d
            if h.tick%12==0 and h.tick>=goal-48:
                z=snap(h)
                m=next(r for r in marks if r['tick']==h.tick)['player']
                assert all(z[k]==m[k]for k in ('xyz','hp','cut','yaw','hero','floor','stop')) and z['logical']=='R10C'
                result['entry'].append(z)
        if h.tick>=goal:break
    log(site,'ready',h.tick,z['door0'],z['xyz'])
    check=h.checkpoint()
    for seq in ['ds4 w26 ux6 w5 ux6 w6 ux6 w6 ux6 w6 ux6','w2 ds6 w16 us8 ux6 w4 ux6 w6 ux6 w6 ux6','w8 ds6 w20 us8 ux6 w12 ux6 w12 ux6','r51 ux8 w5 ux8 w6 ux6 w6 ux6','l51 ux8 w5 ux8 w6 ux6 w6 ux6','w4 ds5 w24 u18 ux5 w8 ux6 w6 ux6']:
        h.rewind(check)
        trace=[]
        for n,key in parse(seq):
            h.advance(n,key); trace.append(snap(h))
        # Allow asynchronous loading. Two more samples after the requested game room appears.
        for i in range(88):
            h.advance(12)
            p=snap(h)
            if p['logical']==source and p['hp']>0 and ram.same_room(h,sections(source)):
                p['linked']=True
                trace.append(p)
                for u in range(9):
                    h.advance(36,'up' if u>=3 else '')
                    a=snap(h);a['linked']=ram.same_room(h,sections(source));trace.append(a)
                    if a['linked'] and a['xyz']!=p['xyz'] and not a['stop'] and u>=3:break
                break
        ok=p['logical']==source and trace[-1]['logical']==source and p.get('linked',False) and trace[-1].get('linked',False) and trace[-1]['xyz']!=p['xyz'] and p['hp']>0
        result['tests'].append(dict(sequence=seq,trace=trace,ok=ok))
        log(site,seq,ok,p['logical'],p['xyz'],p['cut'])
        if ok:break
    write('return-'+source+'.json',result)
    h.rewind(save)
try:
    h.advance(650)
    ram.button_sequence(h)
    assert h.tick==BOOT and ram.room_id(h)=='R10D'and flags(h)[:2]==[0,0] and ram.var(h,32)==0
    log('Hard',BOOT)
    seq=parse(txt(tape))
    sites=['R109.scd.142','R123.scd.264']
    ix=0
    for n,key in seq:
        while n:
            d=min(n,branches[sites[ix]]['fork']-h.tick)
            h.advance(d,key); n-=d
            if h.tick==branches[sites[ix]]['fork']:
                test(sites[ix]);ix+=1
                if ix==2:break
        if ix==2:break
    assert ix==2
finally:h.close()
