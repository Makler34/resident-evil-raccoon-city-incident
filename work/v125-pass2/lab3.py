from probe import *
from tools.re3_runtime.doors import sections,external,contact
from tools.re3_runtime.ram import same_room,action,setup,HERO,ready,await_init
portals=[p for p in out('portals')if p['game']=='3']
ex=external()
actual=idx([r for r in out('resources') if r['game']=='3'],'scene')
assert len(ex)==14
for k in ex:
    r=ex[k]
    assert int(actual[k]['scd_start'])==r['sections']['scd']['offset']
    assert {(p['pc'],p['exit']['logical'],J(p['exit']['position']))for p in r['door_sites']}=={(int(p['pc']),p['dst'],p['xyz'])for p in portals if p['src']==k}
def via(a):
    b=a['dst']
    return dict(previous=int(a['src'][1:],16),exit=dict(resource=b,stage=int(b[1])-1,room=int(b[2:],16),cut=int(a['cut']),position=json.loads(a['xyz']),angle=int(a['yaw']),floor=int(a['dst_floor'])))
def do_probe(k,hero,t,st):
    sec=sections(k)
    h.rewind(boot)
    enter=via(t)
    ignored=setup(h,k,hero,enter,st)
    assert not ignored
    info=await_init(h,sec)
    result=dict(scene=k,hero=hero,entry=t['src']+':'+t['pc'],inputs=J(st),loaded=int(info['linked'] and info['logical']==k and info['hero']==HERO[hero] and info['easy']==info['alt']==0),init=info['tick'],linked=0,xz_move=0,live='',actors='',xyz='',hp='',cut='',stop='',changes='')
    data.append(result)
    if not result['loaded']:return
    ready(h,sec)
    if not same_room(h,sec)or ram.room_id(h)!=k:return
    loc=ram.player(h)
    regs=[a for i in range(32)if (a:=action(h,i,sec['scd']['length']))['action']==1]
    result.update(linked=1,live=join(str(a['slot'])+'@'+str(a['pc'])for a in regs),actors=join(f"{a['slot']}@{a['type']}"for a in ram.actors(h,range(16))),xyz=J(loc['xyz']),hp=loc['hp'],cut=loc['cut'],stop=loc['stop'])
    cp=h.checkpoint()
    h.advance(36,'up')
    after=ram.player(h)
    result['xz_move']=int(after['logical']==k and after['xyz'][::2]!=loc['xyz'][::2])
    result['changes']=J(after['xyz'])
    if k not in ex:return
    for p in portals:
        if p['src']!=k or p['dst']==k or not any(a['pc']==int(p['pc']) and a['slot']==int(p['slot'])for a in regs):continue
        dst=p['dst']
        d=dict(floor=int(p['src_floor']),exit=dict(logical=dst))
        test=dict(scene=k,hero=hero,entry=result['entry'],inputs=J(st),pc=p['pc'],target=dst,key=p['key'],lock=p['lock'],rule_xyz=p['xyz'],rule_cut=p['cut'],transfer=0,same_xyz=0,same_cut=0,pose='',arrived='',arrived_cut='',player='',trace='')
        tries=[]
        xs,zs=zip(*json.loads(p['vertices']))
        point=[sum(xs)//4,-1800*d['floor'],sum(zs)//4]
        # Inputs in an isolated guest only. No unlock writes, actor/door calls or save files.
        for yaw in [0,1024,2048,3072]:
            h.rewind(cp)
            x=contact(h,d,point,yaw,sections(dst))
            tries.append(x)
            if x['loaded']:
                a=x['end']
                test.update(transfer=1,same_xyz=int(J(a['xyz'])==p['xyz']),same_cut=int(str(a['cut'])==p['cut']),pose=J([point,yaw]),arrived=J(a['xyz']),arrived_cut=a['cut'],player=a['hero'])
                break
        test['trace']=J(tries)
        tests.append(test)
h=host(Host)
data=[];tests=[]
try:
    ram.button_sequence(h)
    ram.start_gate(h)
    boot=h.checkpoint()
    for k in sorted([*ex,'R101','R206','R50D','R50E','R50F','R305','R311','R303','R30D']):
        incoming=[p for p in portals if p['dst']==k and p['src']!=k]
        assert incoming,k
        for hero in HERO:
            for t in incoming:
                presets=[{}]
                if k=='R10C':
                    presets=[{'flag.3.9':int(t['src']=='R123'),'flag.3.28':n}for n in [0,1]]
                if k=='R10F':
                    presets=[{'flag.3.9':n}for n in [0,1]]
                if k=='R206':presets=[{}, {'flag.3.9':1}]
                for s in presets:do_probe(k,hero,t,s)
        log(k,sum(r['linked']for r in data if r['scene']==k),sorted({r['pc'] for r in tests if r['scene']==k and r['transfer']}))
        tab('lab3.tsv',data)
        if tests:tab('contacts.tsv',tests)
finally:h.close()
