from directions import *
ports=src('portals')
assert len(ports)==997
cases={'103':('11B','200'),'609':('60A','60B'),'602':('600','601,603'),'R110':('11B','R10A,R111'),'R125':('11B','R111,R124'),'R206':('R212','R205,R207,R211,R216')}
ids3={r['source']:k for k,r in focus.items()}|{'R110':'A04A07','R125':'A04A07'}
roots=[];events=[]
for r in out('static'):
    k,n=r['scene'],r['disc']
    if k not in cases:continue
    dest,allowed=cases[k]
    assert not r['other_action1'] and r['destinations']==allowed
    assert all(r[key]=='[]'for key in ['stage_room','overlap','reset_to1'])
    assert dest not in allowed.split(',')
    graph=defaultdict(set)
    for p in ports:
        if p['disc']==n:graph[p['src']].add(p['dst'])
    assert graph[k]==set(allowed.split(','))
    paths={k:[k]};todo=collections.deque([k])
    while todo:
        b=todo.popleft()
        for to in sorted(graph[b]):
            if to not in paths:
                paths[to]=paths[b]+[to];todo.append(to)
    reason={'103':'no_walk_in_door_graph','602':'rejected_505_condition','609':'observed_indirect','R206':'observed_indirect_before_flood','R110':'other_game','R125':'other_game'}[k]
    roots.append(dict(link_id=ids3[k],disc=n,scene=k,sought=dest,source_ops=r['instructions'],commands=r['door_count'],destinations=allowed,direct=0,unchecked_path='>'.join(paths.get(dest,[])),assessment=reason))
assert len(roots)==9 and len(out('static'))==45
tab('addresses.tsv',roots)
tapes=['leon_a-vent','claire_a-evacuation','leon_b-clear','claire_b-clear','leon_b-lab-detour']
p2=[];loops=[];msgs=[];attempts=Counter();total=0
for name in tapes:
    d=j(Q/(name+'.json'))
    vis=j(R2/f'tools/re2_spatial/runtime/visits/{name}.json')
    assert vis['tape']==d['tape']and d['card']==vis['card']
    total+=d['through_visit']+1
    for v in d['attempts']:
        k=v['begin']['scene'];assert v['end']['scene']!=cases[k][0]
        attempts[k]+=1
    for t in d['observed']:
        k=t['scene'];s=t['start'];u=t['next'];prev=s['frame'];actual=set();states=set()
        assert vis['visits'][t['visit']]['frame']==prev and t['entry']==vis['visits'][t['visit']]['id']
        for seg in t['states']:
            assert seg['start']==prev and seg['first']['scene']==seg['last']['scene']==k
            prev=seg['until']+1
            for act in seg['actions']:
                if act[2]==1:
                    actual.add(act[4])
                    assert act[4] in cases[k][1].split(',')
                    assert any(p['disc']==str(d['disc'])and p['src']==k and int(p['pc'])==act[1] and p['dst']==act[4] for p in ports)
                if act[2]==1 or (k=='602'and act[0]==3) or (k=='103' and act[0]==1):
                    states.add(str(act[0])+'@'+str(act[1])+'='+str(act[4]if act[2]==1 else 'type'+str(act[2])))
        assert prev==t['request']and u['scene']in actual
        if k=='602'and t['entry']=='600:5530':
            assert actual=={'603'}and any(i.endswith('=type4')for i in states)
        if k=='609':
            assert (s['key20'],u['key20'])==(0,1)
        p2.append(dict(run=name,visit=t['visit'],scene=k,entry=t['entry'],from_frame=s['frame'],until=prev-1,frames=prev-s['frame'],arrival=J(s['xyz']),active=join(sorted(states)),exit=t['out'],next=u['scene'],position=J(u['xyz'])))
    for r in d['detours']:
        a=r['success'];end=a['final'];dest=next(s for s in a['trace']if s['scene']=='60A')
        assert r['first']['scene']=='60B'and r['first']['key20']==1
        assert any(p[1:3]==[4470,1]and p[4]=='60A' for p in r['first']['actions'])
        assert dest['xyz']==[-9505,0,-17209]and end['scene']=='60A' and end['xyz']!=dest['xyz']and not end['door']
        loops.append(dict(run=name,visit609=next(v['visit']for v in d['observed']if v['scene']=='609'),tail=d.get('tail',name),route='60A+1554>609+1036>60B+4470>60A',lock148='0>1',tests=len(r['tested']),from_frame=r['first']['frame'],pads=J(a['inputs']),arrival=J(dest['xyz']),walked=J(end['xyz']),hp=end['hp']))
for name in tapes[:2]:
    d=j(Q/('yard-'+name+'.json'));a=d['results'][-1]
    assert not d['prior']and len(a['hits'])>=3 and d['later']['scene']=='103'
    g=a['hits'][0];h=g['pointers'][0]
    assert h[3]in d['expect']and h[1]&128 and int(h[4],16)>int(h[3],16)
    msgs.append(dict(run=name,scene='103',pc=13994,slot=1,number=0,frame=a['initial']['frame']+g['dt'],turn=a['rot'],up=a['fwd'],pointer=h[3],expected=next(x for x in d['expect'] if x==h[3]),flag=h[1],after=d['later']['scene']))
assert len(loops)==4 and len(p2)==14
tab('re2.tsv',p2);tab('loops.tsv',loops)
freight=j(Q/'freight-claire_b-clear.json')
barriers=[]
for disc in ['1','2']:
    loc=next(r for r in src('resources')if r['scene']=='606' and r['disc']==disc)
    s=next(r for r in j(R2/loc['origin'])['geometry']['records']if r['id']=='sca-3152')
    assert s['bounds']==[-1955,-20785,14360,8200]and not s['changes']
    assert any(r['scene']=='505'and r['disc']==disc and r['pc']=='2946'and r['op']=='Cmp'and r['control_bytes']=='001b050606'for r in out('control'))
    assert not any(r['scene']=='505'and r['target']=='27' and r['target_type']=='variable'for r in out('writers'))
    for visit,rows0 in bucket(src(('leon'if disc=='1'else 'claire')+'_b-clear-live'),lambda r:r['visit']).items():
        if rows0[0]['scene']!='606':continue
        tried=[t for t in freight['trials']if disc=='2' and str(t['visit'])==visit]
        assert all(t['end']['scene']=='606' and 'next'not in t for t in tried)
        mx=max([s0['xyz'][0]for t in tried for s0 in t['trace']+[t['end']]],default=None)
        barriers.append(dict(disc=disc,visit=visit,active505_every_6=join(sorted({int(any(q[2]=='505'for q in json.loads(v['doors']))) for v in rows0})),attempts=len(tried),max_sample_x=mx,barrier=J(s['bounds']),portal_x=11383))
tab('barrier.tsv',barriers)
p3=[];refs=0
for name in ['main','fight','flood','diner']:
    d=j(Q/('ps1-'+name+'.json'));refs+=d['reference']
    assert d['sha']==sha((R3/f'campaign/SLUS-00923/routes/{name}.txt').read_bytes())
    for k,data in itertools.groupby(d['ranges'],lambda q:q['scene']):
        rows0=list(data);a=rows0[0]['first'];b=rows0[-1]['last'];seen={};count=0;targets=set()
        for item in rows0:
            s=item['first'];count+=item['last']['tick']-s['tick']+1
            for act in item['actions']:
                if act[2]==1:
                    targets.add(act[4])
                    assert any(p['src']==k and int(p['pc'])==act[1] and p['dst']==act[4] for p in ports)
                    if k in cases:assert act[4]in cases[k][1].split(',')
                if act[2]==1 or act[2]==4 and (k,act[0])in [('R211',5),('R206',14)]:
                    tag=str(act[1])+'='+str(act[4] if act[2]==1 else 'msg'+str(act[4][0]))
                    seen.setdefault(tag,s['tick'])
        p3.append(dict(run=name,scene=k,begin=a['tick'],end=b['tick'],ticks=count,hero=a['hero'],position=J(a['xyz']),active=join(sorted(targets)),first_tick=J(seen)))
for name,d in [('flood',j(Q/'hatch.json')['flood']),('main',j(Q/'street.json')['129194'])]:
    t=d['test'];a=t['initial'];b=t['hit'];c=t['later']
    assert d['success'] and a['mess']==0 and b['mess']&128 and b['pointer']==a['expected']!=a['pointer']
    assert b['dispatch']==[0x80050d28,0x80051284]and b['act']==4
    assert b['logical']==c['logical'] and (b['logical'],b['id'])in [('R211',11),('R206',23)]
    msgs.append(dict(run=name,scene=b['logical'],pc=b['pc'],slot=b['slot'],number=b['id'],frame=b['tick'],turn=t['turn'],up=t['up'],pointer=hex(b['pointer']),expected=hex(b['expected']),flag=b['mess'],after=c['logical']))
assert refs==2792
tab('re3.tsv',p3);tab('messages.tsv',msgs)
stats=dict(re2_control_visits=total,re2_tapes=len(tapes),re2_visits=len(p2),frames={k:sum(r['frames']for r in rs)for k,rs in bucket(p2,lambda q:q['scene']).items()},tries=attempts,detours=len(loops),re3_samples=refs,ticks={k:sum(r['ticks']for r in rs)for k,rs in bucket(p3,lambda q:q['scene']).items()},commands=sum(int(r['door_count'])for r in out('static')),ops=sum(int(r['instructions'])for r in out('static')),source_ops=sum(int(r['source_ops']) for r in roots),source_doors=sum(int(r['commands'])for r in roots))
savej('summary',stats)
print(stats)

yard=[]
for k in ('R110','R125'):
    r=j(R3/f'spatial/SLUS-00923/rooms/{k}.json')
    boxes=[z['bounds']for z in r['geometry']['records']if z['kind']=='collision']
    left=min(x[0]for x in boxes)
    assert len(boxes)==17 and left==-18767
    port=next(p for p in ports if p['src']=='11B'and p['dst']=='103')
    for p in ports:
        if p['dst']!=k:continue
        obs=next((x for x in p3 if x['run']=='main'and x['scene']==k),None)
        before={'R110':'R10A','R125':'R111'}
        val=obs['position']if before[k]==p['src']else''
        yard.append(dict(scene=k,from3=p['src'],pc3=p['pc'],command3=p['xyz'],observed_main=val,from2='11B+2314',command2=port['xyz'],min_box_x=left,gap_x=left-json.loads(port['xyz'])[0],paired='no'))
tab('courtyard.tsv',yard)
branches=[]
for name,first in [('leon_b-clear',182),('claire_b-clear',184)]:
    vv=j(R2/f'tools/re2_spatial/runtime/visits/{name}.json')['visits']
    s=vv[first-2:first+7]
    assert [i['r'] for i in s]=='505 600 602 603 605 603 602 601 606'.split()
    for i,r in enumerate(s):
        branches.append(dict(run=name,visit=i+first-2,scene=r['r'],entry=r['id'],frame=r['frame'],pos=J(r['pos'])))
for c in ['1','2']:
    assert any(z['scene']=='605'and z['pc']=='7204'and z['disc']==c and z['op']=='Set'and z['control_bytes']=='049101' for z in out('control'))
tab('lift.tsv',branches)
