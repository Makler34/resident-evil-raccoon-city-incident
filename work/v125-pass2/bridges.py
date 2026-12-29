from common import *
d=Q/'donors'
R=idx(rows(d/'registry.tsv'),'atlas_id')
H=rows(d/'bridges.tsv')
P=out('portals');tree=out('route-index')
g=idx(out('mapping'),'atlas_id')
def label(p):return p['src']+'+'+p['pc']+'→'+p['dst']+('/d'+p['disc'] if p['disc']!='-'else '')
def dest(p):return (p['xyz'],p['dst_floor'],p['cut'],p['yaw'])
def commands(link,a,game):
    ids=set(p for r in tree if r['src']==a and r['link_id']==link and r['g']==game[-1] for p in r['pc'].split(',')if p)
    pts=[p for p in P if p['game']==game[-1] and label(p)in ids]
    assert len(pts)==len(ids)
    return pts
def info(u):
    return [dict(door=label(p),xyz=json.loads(p['xyz']),floor=int(p['dst_floor']),cut=int(p['cut']),yaw=int(p['yaw']),key=int(p['key']),lock=int(p['lock']))for p in u]
table=[]
for h in H:
    i=h['link_id']
    for w in ['a_to_b','b_to_a']:
        a,b=h[w[0]],h[w[-1]]
        m,n=R[a]['donor'],R[b]['donor']
        assert m!=n and h['seam_test']=='pending'
        so=commands(i,a,m);de=commands(i,a,n)
        outer=set(map(dest,so));inner=set(map(dest,de))
        match='design' if h['origin']=='new'else 'no_pair' if not so or not de else 'same' if outer==inner else 'some' if outer & inner else 'different'
        err=set()
        for x,y in itertools.product(so,de):
            v=tuple(i-j for i,j in zip(json.loads(y['xyz']),json.loads(x['xyz'])))
            err.add(v)
        q=dict(link_id=i,direction=w,src=a,dst=b,from_donor=m,to_donor=n,source_scenes=R[a]['physical'],target_scenes=R[b]['physical'],classification=match,original_exit=J(info(so)),destination_reference=J(info(de)),delta_xyz=J(sorted(err)),gate=h['gate'],combined='pending')
        table.append(q)
assert len(table)==24
tab('seams.tsv',table)
print(Counter(r['classification']for r in table))
for r in table:
    if r['classification']!='design':print(r['src']+r['dst'],r['classification'],r['delta_xyz'])
gems=[]
for disc in (1,2):
    for k,pc,bit in [('206',5428,31),('10C',6746,32)]:
        room=S/f'rooms/{disc}/{k}{disc-1}.json'
        row=next(i for i in j(room)['items']['records'] if i['offset']==pc)
        assert row['item']==51 and row['pickup']['bank']==8 and row['pickup']['bit']==bit
    for run in (['leon_a-evacuation','leon_b-clear'] if disc==1 else ['claire_a-evacuation','claire_b-clear']):
        v2=j(R2/f'tools/re2_spatial/runtime/visits/{run}.json')['visits']
        have=lambda r:sum(i==51 for i,n in r['bag'])
        gained=[]
        for i,(r,t) in enumerate(zip(v2,v2[1:])):
            k=r['r']
            if k not in ('206','10C'):continue
            u=out(run)[i]
            equal=(str(r['frame']),J(r['pos'][:3]))==(u['frame'],u['xyz'])
            assert equal
            f='8.31' if k=='206'else '8.32'
            if have(t)>have(r):gained.append((k,have(r),have(t)))
            gems.append(dict(run=run,disc=disc,visit=i,scene=k,frame=u['frame'],pc=5428 if k=='206'else 6746,flag=f,have=have(r),after=have(t),next_scene=t['r'],next_visit=i+1,source=f'tools/re2_spatial/runtime/visits/{run}.json'))
        equal_order=['10C','206'] if run.startswith('claire_a')else ['206','10C']
        assert gained==[(k,i,i+1)for i,k in enumerate(equal_order)]
tab('red-stones.tsv',gems)
print(len(gems),'stone intervals, 8 gains in two orders')
