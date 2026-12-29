from common import *
old,L0,past,op=before()
M=out('mapping');L=out('links');E=out('evidence');H=out('review');A2=out('associations')
DD=idx(rows(A/'rooms.tsv'),'atlas_id')
decor=idx(L,'link_id')
N=idx(M,'atlas_id');B=idx(old,'atlas_id')
t=[];areas=[];rr=out('resources');pp=out('portals')
aspects='mapping geometry cameras doors spawns conditions'.split()
def counts(scope,group,aspect,items):
    for status,s in sorted(bucket(items,lambda r:r[1]).items()):
        t.append(dict(scope=scope,group=group,aspect=aspect,status=status,count=len(s),total=len(items),ids=join(r[0]for r in s)))
def expand(group):
    return [(e['a']+'>'+e['b'],e['a_to_b'])for e in group]+[(e['b']+'>'+e['a'],e['b_to_a'])for e in group]
for label,R in [('before',old),('city',M)]:
    for s in aspects:counts(label,'city',s,[(v['atlas_id'],v[s])for v in R])
    counts(label,'city','directions',expand(L if label=='city'else L0))
for w,s in sorted(bucket(M,lambda r:r['area']).items()):
    ids={q['atlas_id']for q in s}
    for b in aspects:counts('area',w,b,[(v['atlas_id'],v[b])for v in s])
    d=[(i,r)for i,r in expand(L) if i[:3] in ids]
    counts('area',w,'directions',d)
    aa=[q for q in L if q['a'] in ids]
    counts('area',w,'origin_review',[(r['link_id'],r['origin_review'])for r in aa])
    oldhits=len(ids-set(op))
    focus=[r for r in out('directions19')if r['src']in ids]
    areas.append(dict(area=w,district=DD[s[0]['atlas_id']]['district'],places=len(ids),re2=sum('2'in v['games']for v in s),re3=sum('3'in v['games']for v in s),before=oldhits,reviewed=len(ids)-oldhits,verified=sum(r['mapping']=='verified'for r in s),links_a=len(aa),outgoing=len(d),focus=len(focus),partly_open=join(r['src']+'→'+r['dst'] for r in focus if r['status']=='partial')))
assert [sum(q[key]for q in areas)for key in 'places re2 re3 before reviewed verified links_a outgoing focus'.split()]==[228,127,112,92,136,228,267,534,19]
tab('areas.tsv',areas)
for g in ['2','3','CITY']:
    grp=[r for r in A2 if r['game']=='RE'+g]
    for b in aspects:counts('game',g,b,[(v['atlas_id'],v[b])for v in grp])
    counts('game',g,'directions_city',[(r['src']+'>'+r['dst'],decor[r['link_id']][r['direction']])for r in dirs if r['game']==g])
for k,vs in bucket(v('projections'),lambda x:x['scenario']).items():
    for b in ['verdict']+aspects[1:]:counts('upstream_RE2',k,b,[(r['id'],r[b])for r in vs])
    run=next(f for f in ['leon_a-evacuation','claire_a-evacuation','leon_b-clear','claire_b-clear'] if f.startswith(k))
    seen=set(r['scene']for r in out(run))
    counts('RE2_controller',k,'visit_resource',[(r['id'],'seen' if r['id']in seen else 'outside_run')for r in vs])
    print(k,len(seen),len(out(run)),sum(int(q['count'])for q in out(run+'-live')))
for code in ['0','1','8','any']:
    seen={r['scene']for r in out('visits3')if code=='any'or r['heroes']==code}
    counts('RE3_recording',code,'visit_resource',[(r['scene'],'seen' if r['scene']in seen else 'outside_routes')for r in rr if r['game']=='3'])
for hero in ['jill','carlos']:
    seen={r['scene']for r in out('lab3')if r['hero']==hero and r['linked']=='1'}
    counts('RE3_controlled',hero,'visit_resource',[(r['scene'],'seen' if r['scene']in seen else 'outside_lab')for r in rr if r['game']=='3'])
for k,grp in bucket(out('visits3'),lambda r:r['route']).items():
    counts('RE3_recording',k,'visits_by_hero',[(r['visit']+'/'+r['scene'],r['heroes'])for r in grp])
tab('coverage.tsv',t)
alias=defaultdict(list)
for q in A2:
    for k in q['physical'].split(','):alias[k].append(q['atlas_id'])
uni=[]
for r in rr:
    k=r['scene']
    if len(alias[k])==1:continue
    uni.append(dict(game=r['game'],disc=r['disc'],resource=k,locations=join(alias[k]),resolution='excluded_static'if not alias[k] else 'shared',evidence='projections.tsv'if not alias[k]else 'associations.tsv',detail='Исключён из четырёх сценариев в проекциях.'if not alias[k]else ' | '.join(k+' · '+N[k]['notes']for k in alias[k])))
assert {r['resource'] for r in uni if not r['locations']}=={'11C','11D'}
assert all(x['verdict']=='excluded_static'for x in v('projections') if x['id'] in ['11C','11D'])
tab('alias-review.tsv',uni)
print('split cases',len({r['resource']for r in uni if r['locations']}),len(uni))
q=out('conditional-model')
d=out('directions19')
for r in d:
    extra=[t for t in q if t['link_id']==r['link_id']]
    assert len(extra)==83
    assert sum(t['normal']=='pass'for t in extra)==int(r['city_pass'])
    r['city_after_known']=sum(t['after']=='pass'for t in extra)
    r['key_known']=join(sorted({t['hypothetically_done']for t in extra if t['hypothetically_done']}))
tab('model19.tsv',d)
