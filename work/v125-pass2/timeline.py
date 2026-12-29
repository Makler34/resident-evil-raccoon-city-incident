from common import *
import statistics
P=out('portals')
a3=idx(rows(D/'doors.tsv'),'site')
a2=rows(S/'runtime/continuous.tsv')
observed=v('observed-re2')
assert len(a2)==len(observed)
for w in observed:
    r=a2[int(w['continuous_line'])-2]
    assert (w['src'],w['dst'],w['run'],w['step'],w['door'])==(r['source'],r['room'],r['run'],r['step'],r['door'])
# Incoming slot activity is surfaced with its scope, including the negative controls.
seen=idx([r for r in v('observed-re3') if r['route']=='main'],'local_visit')
all3={(r['route'],int(r['local_visit'])):r for r in v('observed-re3')}
folder=R3/'campaign/SLUS-00923/routes'
results=[];segments=[];risks=[]
active=defaultdict(set)
keys={p['src']+'.scd.'+p['pc']:p for p in P if p['game']=='3'}
pairs=defaultdict(list)
for path in sorted(folder.glob('*.json')):
    obj=j(path)
    for vi,vv in enumerate(obj['visits']):
        k=vv['scene']
        t=vv['samples']
        ref=all3[path.stem,vi]
        assert k==ref['scene'] and len(t)==int(ref['samples']) and t[0]['tick']==int(ref['tick_in'])
        actors=set();doorpc=set();prev=None;state={};peak=0;chase=0;combo=0;any3=0;hp=[];free=0;xy=0;added=set();lost=set();prevbag=None;first=None
        for n,s in enumerate(t):
            state.update(s)
            p=s['player'];f=p['floor'];cut=p['cut'];hp.append(p['hp'])
            hero=p['hero']
            pm=p['xyz']
            if prev is not None and not p['stop']and pm[::2]!=prev[::2]:xy+=1
            prev=pm
            free+=not p['stop']
            now={i for i,x in state['inventory'] if i}
            if prevbag is not None:added.update(now-prevbag);lost.update(prevbag-now)
            prevbag=now
            live=[a for a in state['actors'] if a[5] and a[4]>0]
            enemies=[a[1] for a in live]
            actors.update(enemies)
            z=sum(x in (16,17,18,19,20,21,23,47) for x in enemies);n52=52 in enemies
            peak=max(peak,z);chase+=n52;combo+=int(n52 and z>=3)
            any3+=int(n52 and sum(x!=52 for x in enemies)>=3)
            if n52 and z>=3 and first is None:first=J([s['tick'],pm,hp[-1],live,state['inventory']])
            opened=sorted({b for a,b,c in state['doors'] if b is not None and c==1})
            doorpc.update(opened); active[k].update(opened)
            code=(f,cut,hero)
            if not n or code!=last:
                segments.append(dict(route=path.stem,visit=vi,scene=k,hero=hero,floor=f,cut=cut,tick=s['tick'],end=s['tick'],xyz=J(pm),last=J(pm),samples=1))
                last=code
            else:
                segments[-1].update(end=s['tick'],last=J(pm),samples=segments[-1]['samples']+1)
        if k in ('R110','R125','R111','R112','R113','R114','R115','R116','R117','R118','R119','R11A'):
            risks.append(dict(route=path.stem,visit=vi,scene=k,samples=len(t),active_52=chase,peak_zombie=peak,simultaneous_52_three_zombie=combo,simultaneous_52_three_others=any3,first=first or '',inventory=J(t[0]['inventory']),hp_in=hp[0],hp_out=hp[-1],start=t[0]['tick'],end=t[-1]['tick']))
        def axis(i):return [a['player']['xyz'][i]for a in t]
        results.append(dict(route=path.stem,visit=vi,expanded=int(ref['shared_prefix'])+vi,scene=k,heroes=join(sorted({s['player']['hero']for s in t})),samples=len(t),open_input_bit=free,moved_xz=xy,begin=t[0]['tick'],end=t[-1]['tick'],entry_xyz=J(t[0]['player']['xyz']),exit_xyz=J(t[-1]['player']['xyz']),min_y=min(axis(1)),max_y=max(axis(1)),floors=join(sorted({s['player']['floor'] for s in t})),cuts=ref['cuts'],doors=join(sorted(doorpc)),positive_hp_gated_types=join(sorted(actors)),hp_min=min(hp),hp_end=hp[-1],add=join(sorted(added)),lost=join(sorted(lost))))
        if vi:pairs[obj['visits'][vi-1]['scene'],k].append(f'{path.stem}/{vi}')
assert len(results)==len(all3)
tab('visits3.tsv',results)
tab('windows3.tsv',segments)
tab('risk-rpd.tsv',risks)
print('visits',len(results),'samples',sum(r['samples']for r in results),'windows',len(segments),'rpd',len(risks),[sum(r[c]for r in risks)for c in ['samples','active_52','simultaneous_52_three_zombie','simultaneous_52_three_others']])
# Cross-check decoded commands against audit, contact methods and run sequences.
reg=[]
for k,r in keys.items():
    p=a3.get(k,{})
    i=r['src'];dest=r['dst']
    if p:assert (p['target'],p['slot'],p['key'],p['op'])==(dest,r['slot'],r['key'],'61' if r['handler']=='Door_aot_set'else '62')
    lab=[t for t in out('contacts')if t['scene']==i and t['pc']==r['pc']]
    reg.append(dict(site=k,scene=i,slot=r['slot'],target=dest,key=r['key'],lock=r['lock'],active_route=int(int(r['pc'])in active[i]),pair_examples=join(pairs[i,dest]),audit_method=p.get('mode',''),audit_hero=p.get('hero',''),forced=p.get('force',''),observed=p.get('observed',''),audit_compare=p.get('compare',''),contact=len(lab),loaded=sum(int(t['transfer'])for t in lab),same_xyz=sum(int(t['same_xyz'])for t in lab),same_cut=sum(int(t['same_cut'])for t in lab)))
assert set(a3)<=set(keys)
tab('doors3.tsv',reg)
print('doors',len(reg),sum(x['active_route']for x in reg),len(a3),sum(bool(x['contact']) for x in reg))
