"""Reproducible, offline Raccoon City pass. Output is a new work-like folder, never the originals."""
from pathlib import Path as P
import json,csv,sys,hashlib,collections as co, re,subprocess,itertools,math,os
from collections import Counter as Count, defaultdict as Group
HERE=P(__file__).resolve().parent
R=P(sys.argv[1]).resolve(); W=P(sys.argv[2]).resolve()
assert W!=R/'work' and not W.is_relative_to(R/'source') and not W.is_relative_to(R/'atlas')
D=W/'v125';D.mkdir(exist_ok=True,parents=True)
A=R/'work/preflight/20261226-202826';L=A/'logs'
pins={'2':'5cbaac5a2d0038ab3b09050f3f9b1be71eb30207','3':'b8fcbf42223139a34607d4966418710c49a24820'}
C={g:R/'.local'/('re'+g+'-'+p[:10]) for g,p in pins.items()}
S=C['2']/'spatial/RE2-DualShock-USA';T=S/'runtime'
G,H,M,K=[C['3']/k/'SLUS-00923' for k in ('spatial','story','runtime','campaign')]
def j(f):return json.loads(f.read_bytes())
def rows(f):
 with f.open('r',encoding='utf-8-sig',newline='') as h:
  reader=csv.DictReader(h,delimiter='\t')
  assert len(reader.fieldnames)==len(set(reader.fieldnames)),f
  return list(reader)
def J(v):return json.dumps(v,ensure_ascii=False,separators=(',',':'))
def val(x):return J(x) if type(x) in (dict,list,tuple) else '' if x is None else str(x)
def tab(file,fields,data):
 p=file if isinstance(file,P) else D/(file+'.tsv')
 fields=fields.split() if isinstance(fields,str) else list(fields)
 with p.open('w',encoding='utf8',newline='') as f:
  w=csv.writer(f,delimiter='\t',lineterminator='\n');w.writerow(fields)
  for row in data:
   line=[val(row[x]) for x in fields] if isinstance(row,dict) else [val(x) for x in row]
   assert len(line)==len(fields) and not any('\t' in x or '\n' in x or '\r' in x for x in line),(p,line[:3])
   w.writerow(line)
def keyed(data,k):
 seq={r[k]:r for r in data}
 assert len(seq)==len(data)
 return seq
def join(vals):return ','.join(map(str,vals))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
for row in rows(L/'SHA256SUMS.tsv'):
 assert sha(A/row['path'])==row['sha256'],row['path']
for row in rows(L/'files.tsv'):
 assert sha(C[row['repo'][-1]]/row['path'])==row['sha256'],row['path']
atlas=j(R/'source/atlas-data.json')
room=keyed(rows(R/'source/rooms.tsv'),'atlas_id')
edge=keyed(rows(R/'source/edges.tsv'),'link_id')
assert len(room)==228 and len(edge)==267
anchors={};rev=Group(list)
for text in (HERE/'anchors.txt').read_text('utf-8-sig').splitlines():
 g,n,codes,rank,note=text.split(' ',4)
 ids=codes.split(',')
 assert (g,n) not in anchors and g in room[n]['games']
 anchors[g,n]=(ids,rank,note)
 for i in ids:rev[g,i].append(n)
assert set(anchors)=={(g,n) for n,d in room.items() for g in d['games']}
def sid(g,a):return ('R' if g=='3' else '')+a
def rel(g,p):return p.relative_to(C[g]).as_posix()
def fmt(g,ss):return join(sid(g,s) for s in ss)
def bscope(g):return 'Dual Shock USA · Original/Normal' if g=='2' else 'SLUS-00923 · Hard'
subprocess.run(['node',str(HERE/'rules.cjs'),str(R),str(D/'rules.tsv')],check=True)
rules=Group(Count);why=Group(Count)
for row in rows(D/'rules.tsv'):
 key=(row['link_id'],row['from'])
 rules[key][row['rule']]+=1
 why[key][row['stop'] or row['story'] or row['title'] or 'свободно в базовой проверке']+=1
assert len(rules)==534 and all(sum(v.values())==83 for v in rules.values())
# Check named sources separately from the geometry. Comments are interpretation, not measurements.
roomh='Bio2/room/ROOM.H'
label={}
for num,line in enumerate((C['2']/roomh).read_text('utf-8-sig',errors='replace').splitlines(),1):
 m=re.match(r'#define ROOM_([0-9A-F]{3})\s',line)
 if m:label[m[1]]=(num,line.split('//')[-1].strip())
C2sc=rows(S/'coverage.tsv');assert len(C2sc)==len(set((r['scenario'],r['id']) for r in C2sc))==500
c3=keyed(rows(K/'coverage.tsv'),'scene')
assert len(c3)==155 and set(c3)=={p.stem for p in (G/'rooms').glob('*.json')}=={p.stem for p in (H/'rooms').glob('*.json')}=={p.stem for p in (M/'rooms').glob('*.json')}
# Story header contains doors twice, never consume with DictReader.
with (H/'coverage.tsv').open(encoding='utf-8-sig') as f:
 t=list(csv.reader(f,delimiter='\t'))
 assert [i for i,x in enumerate(t[0]) if x=='doors']==[3,15] and len(t)==156
 tab('story-doors','scene status count',((v[0],v[3],v[15]) for v in t[1:]))
obs2=rows(T/'continuous.tsv');run2=keyed(rows(L/'re2-controller.tsv'),'run')
nat=keyed(rows(L/'re2-natural.tsv'),'B_run')
targets={(e['scenario'],e['room']):e for e in rows(L/'re2-targets.tsv')}
obs3=keyed(rows(L/'doors.tsv'),'site')
assert len(obs3)==325
traces=Group(list); trace3=Group(list); vis3=Group(list);travel=[];slotStat=Group(Count)
for z in rows(T/'actors.tsv'):slotStat[z['scenario'],z['room']][z['match']]+=1
for ln,r in enumerate(obs2,2):
 a,b=r['source'],r['room']
 run=r['run']
 assert r['door'].split(':')[0]==a
 method='A с начала' if run2[run]['card']=='clean' else 'B · контрольная карта'
 if run in nat:method+=' · также повторено до 214 по карте A'
 if run2[run]['bonus_branch']=='1':method+=' · ветка с бонусом'
 tr=(r['scenario'],a,b,r['door'],method,run,r['step'],r['cut'],r['hp'],r['active'],r['foes'],ln)
 traces[a,b].append(tr);travel.append(tr)
tab('observed-re2','scenario src dst door tape_origin run step cut hp active foes continuous_line',travel)
# Original, unexpanded local visit number: shared prefixes are NOT counted a second time.
pairs_seen=set();joined=[];main_keys=[];departures=Group(list)
vislog=[];points=Group(list);changes3=Group(set);campaignActors=Group(set)
for path in sorted((K/'routes').glob('*.json'),key=lambda p:(p.stem!='main',p.name)):
 route=j(path);seq=route['visits'];prev=None;bag=None
 part=route['shared']
 block=main_keys[:part]+[(v['scene'],hashlib.sha256(J(v).encode()).hexdigest(),len(v['samples'])) for v in seq]
 if path.stem=='main':main_keys=block
 for h,(code,vsha,ns) in enumerate(block):
  dest=''
  if h+1<len(block):
   dest,sha2,_=block[h+1];identity=(h,vsha,sha2)
   if identity in pairs_seen:continue
   pairs_seen.add(identity)
   departures[code[1:],dest[1:]].append((path.stem,h))
  joined.append((path.stem,h,code,dest,ns,'main' if h<part else path.stem,h if h<part else h-part))
 if part:prev=block[part-1][0][1:]
 for i,v in enumerate(seq):
  k=v['scene'];a=k[1:];samples=v['samples']
  if not samples:continue
  pp=[(h,x['player'],x['tick']) for h,x in enumerate(samples) if x.get('player') and 'xyz' in x['player']]
  actors=sorted(set(p['hero'] for _,p,_ in pp))
  trail=[p['xyz'] for _,p,_ in pp]
  cams=[v for v,_ in itertools.groupby(p['cut'] for _,p,_ in pp)]
  moved=sum(1 for x,y in zip(trail,trail[1:]) if x!=y)
  inv=[]
  for h,x in enumerate(samples):
   if 'inventory' not in x:continue
   now={item for item,qty in x['inventory'] if item}
   if bag is not None and bag!=now:inv.append([h,sorted(now-bag),sorted(bag-now)])
   bag=now
  pos=trail[0] if trail else None
  visit=[path.stem,i,route['shared'],k,v['external'],actors,samples[0]['tick'],samples[-1]['tick'],len(pp),moved,pos,trail[-1] if trail else None,cams,inv]
  vislog.append(visit);vis3[a].append(visit);campaignActors[a].update(actors)
  if prev:trace3[prev,a].append((path.stem,i-1,i,actors))
  prev=a
  if trail and (not points[a] or len(trail)>len(points[a])):points[a]=trail
assert len(joined)==339 and sum(v[4] for v in joined)==74963
tab('forks-re3','route expanded_visit scene next_scene samples source_json local_visit',joined)
tab('observed-re3','route local_visit shared_prefix scene external hero_codes tick_in tick_out samples changed_xyz first_xyz last_xyz cuts inventory_delta_sample_add_remove',vislog)
print('visits',len(vislog),'external',len(set(vis3)-{s[1:] for s in c3}))
# One row per on-disc definition. Runtime visits are linked by door PC, not merely by target label.
raw={};phys=Group(list);exits=Group(list);incoming=Group(list);sites={};db={};visual={};reverse=[]
def put(g,a,disc,ob,file,mode):
 key=(g,a,disc) if mode=="story" else (g,a,disc,mode);assert key not in raw,key;raw[key]=ob
 if mode=='story':phys[g,a].append(key)
 recs={x:ob[x]['records'] for x in ('geometry','cameras','doors','spawns')}
 typed=lambda x,k:[o for o in recs[x] if o['kind']==k]
 col=typed('geometry','collision');area=typed('geometry','route_area');cam=typed('cameras','camera');zones=typed('cameras','zone')
 spawned=recs['spawns'];doors=recs['doors']
 db[key]={'file':rel(g,file),'n':[len(t) for t in (col,area,cam,zones,doors,spawned)],
  'dynamic':sum(bool(x.get('changes')) for x in col),'pairs':{tuple(q['position']+q['target']) for q in cam}}
 locs=rev[g,a] if mode=='story' else []
 reverse.append([g,disc,ob['id'],a,mode,join(locs),label.get(a,('',''))[1] if g=='2' else '',*db[key]['n'],db[key]['dynamic'],db[key]['file'],pins[g]])
 if mode!='story':return
 for i,d in enumerate(doors):
  b=d['exit']['room'] if g=='2' else d['exit']['logical'][1:]
  pc=str(d['offset'] if g=='2' else d['pc'])
  target=d['exit']
  name=a+':'+pc if g=='2' else d['id']
  z=obs3.get(name)
  assert g=='2' or z and z['to']==sid(g,b),(a,b,name,z)
  records=sorted({x[0] for x in traces[a,b] if x[3]==name and x[0].startswith('leon' if disc=='1' else 'claire')}) if g=='2' else []
  ev=[g,a,b,disc,name,i,d.get('script',d.get('proc')),d.get('slot'),d.get('floor'),d.get('vertices'),d.get('key'),d.get('lock'),target.get('position'),target.get('floor'),target.get('angle'),target.get('cut'),join(records),z['hero'] if z else '',z['strength'] if z else '',z['mode'] if z else '',z['forced'] if z else '',z['cold'] if z else '',db[key]['file'],f'/doors/records/{i}',pins[g]]
  exits[g,a,b].append(ev);incoming[g,b].append(ev);sites[g,a,disc,pc]=ev
 # Compact inspection view: no artwork, all coordinates in native X/Z. Preserve discontinuities.
 code='2/'+disc+'/'+a if g=='2' else '3/'+a
 visual[code]={'c':[[v['bounds'],v['shape'],int(bool(v.get('changes'))),v.get('floor')] for v in col],
 'a':[v['xz_extent'] for v in area], 'd':[[v.get('vertices'),sid(g,v['exit']['room'] if g=='2' else v['exit']['logical'][1:]),v.get('offset'),v.get('key')] for v in doors],
 's':[[v.get('position'),v.get('slot'),v.get('type')] for v in spawned],
 'z':[[v['vertices'],v['source'],v['target'],v['role']=='switch'] for v in zones], 'p':[[v['cut'],v['position'],v['target']] for v in cam]}
for z in rows(S/'inventory.tsv'):
 d=z['disc'];file=S/'rooms'/d/(z['id']+'.json');x=j(file)
 assert x['id']==z['id']
 put('2',z['base'],d,x,file,z['set'])
for k,s in c3.items():
 f=G/'rooms'/(k+'.json');x=j(f);assert x['id']==k
 put('3',k[1:],'-',x,f,'story' if int(s['visits']) else 'extra')
tab('resources','game disc physical logical mode atlas_ids room_h collisions route_areas cameras zones doors spawns changed_boxes path sha',reverse)
tab('doors','game src dst disc id index proc slot floor vertices key lock landing_xyz landing_floor yaw cut observed_re2 hero3 method3 trial3 forced3 cold3 path locator sha',itertools.chain.from_iterable(exits.values()))
assert len(reverse)==655
print('resources',len(reverse),'doors',sum(map(len,exits.values())))


unresolved=[]
for row in reverse:
 g,d,actual,a,mode,listing=row[:6]
 if not listing:unresolved.append([g,d,actual,mode,'Альтернативный комплект RDT, вне Original/Normal' if mode=='battle' else ('Дополнительная сцена вне 116 кампании' + (' · нет записей collision, отсутствие движения не доказывает тупик' if actual=='R600' else '')) if mode=='extra' else 'Исключение во всех четырёх сценариях по verdict=excluded_static. Не склеивать с похожей сценой.'])
for g,a in sorted(rev):
 if not phys[g,a]:
  assert g=='3' and incoming[g,a]
  unresolved.append([g,'-',sid(g,a),'external','Цель команды вне 155 ресурсов. '+('Есть визит.' if a in vis3 else 'Нет визита в 18 сериях.')+' Кандидаты '+join(rev[g,a])])
tab('unmatched','game disc physical category reason',unresolved)
# Keep exact shared camera pairs as two distinct records from distinct games.
pairs=[]; overlap={};other=Group(list)
for key in db:
 if key[0]!='2' or key not in phys['2',key[1]]:continue
 for z in [s for s in db if len(s)==3 and s[0]=='3' and s[1][0]<'6']:
  match=db[key]['pairs']&db[z]['pairs']
  if not match:continue
  overlap[key,z[1]]=len(match)
  for v in sorted(match):
   def cut_ids(q):return [x['cut'] for x in raw[q]['cameras']['records'] if x['kind']=='camera' and tuple(x['position']+x['target'])==v]
   pairs.append((key[2],key[1],z[1],cut_ids(key),cut_ids(z),v[:3],v[3:]))
tab('camera-pairs','disc re2 re3 cuts2 cuts3 position target',pairs)
# The player may occupy the same scene under different conditions, even with the same preceding room.
contexts=[];scenarios=[];stat=Group(Count);legs=[];routeByKey=Group(list);unknown_legs=[]
for r in C2sc:
 sc,a,d=r['scenario'],r['id'],r['disc'];file=S/'scenarios'/sc/(a+'.json');z=j(file)
 assert (z['id'],str(z['disc']),z['rdt'],z['scenario'])==(a,d,r['rdt'],sc)
 key='2',a,d;met=stat[key];hits=Count();reach=targets.get((sc,a),{}).get('provenance',r['verdict'])
 assert all(raw[key][k]['status']==r[k] for k in ('geometry','doors','cameras'))
 for via,setup in z['setup'].items():
  pp='/setup/'+via
  hits['ctx']+=1
  reg=setup['registered'];walk=setup['clearance'];mp=setup['mask_paths']
  hits['walk']+=len(walk);hits['mask']+=len(mp)
  contexts.append(['2',a,d,sc,via,pp,setup['cut_in'],setup['start_area'],list(reg),setup['spawns'],len(setup['pass']['outcomes']),setup['changes'],setup.get('stop'),setup.get('excluded_source'),rel('2',file)])
  for pc in sorted(set(reg)|set(walk)|set(mp)):
   door=sites.get(('2',a,d,pc))
   f=walk.get(pc,{});line=f.get('line',[])
   if not door:unknown_legs.append([sc,a,via,pc])
   leg=[sc,a,d,via,pc,door[2] if door else '',pc in reg,pc in mp,pc in walk,f.get('floor'),line,f.get('probe'),f.get('correction'),mp.get(pc),setup['excluded_source'],pp,rel('2',file)]
   legs.append(leg)
   if line:
    routeByKey[key].append((sc,via,pc,line,f.get('probe'),setup['excluded_source']))
 met.update(hits)
 scenarios.append([a,d,r['rdt'],sc,r['verdict'],reach,r['geometry'],r['cameras'],r['doors'],r['spawns'],r['conditions'],hits['ctx'],hits['mask'],hits['walk'],dict(slotStat[sc,a]),rel('2',file),join(rev['2',a])])
tab('projections','id disc rdt scenario verdict best_origin geometry cameras doors spawns conditions entries masks clearances slot_matches path atlas',scenarios)
tab('paths-re2','scenario id disc via to_pc raw_dst registered mask clearance floor line_xz contact_xz correction mask_path excluded_source pointer path',legs)
tab('unclassified-pc','scenario id via pc',unknown_legs)
print('extra pc',len(unknown_legs),'paths',len(legs),sum(l[8] for l in legs))
runtime3=[]; profiles=[]
for scene in sorted(c3):
 a=scene[1:];file=M/'rooms'/(scene+'.json');obj=j(file);story=j(H/'rooms'/(scene+'.json'));key='3',a,'-'
 assert scene==obj['id']==story['id']
 met=stat[key];met['ctx']=len(obj['states'])
 for i,s in enumerate(obj['states']):
  pp='/states/'+str(i)
  contexts.append(['3',a,'-',s['hero'],s['via'],pp,'','',[w.get('pc') for w in s['doors']],[[k['slot'],k['type']] for k in s['actors']],'',s['masks'],s['loaded'],s['init'].get('previous'),rel('3',file)])
  met['actors']+=len(s['actors'])
 for i,p in enumerate(story['profiles']):
  profiles.append([scene,i,p.get('hero'),p.get('door'),p.get('spawn'),p.get('mask'),rel('3',H/'rooms'/(scene+'.json')),f'/profiles/{i}'])
 for i,v in enumerate(obj['trace']):
  runtime3.append([scene,v['hero'],v['context'],v['tick'],v['pcs'],v['match'],rel('3',file),f'/trace/{i}'])
tab('entries','game scene disc scenario_or_hero via pointer cut area door_pcs setup_spawns_or_runtime_slots outcomes changes_or_masks stop_or_loaded excluded_source_or_init_previous path',contexts)
tab('profiles-re3','scene index hero doors spawns masks path pointer',profiles)
tab('trace-re3','scene hero context tick pcs match path pointer',runtime3)
for key,ls in routeByKey.items():
 visual['2/'+key[2]+'/'+key[1]]['w']=[z for z in ls if not z[-1]]
print('contexts',Count(z[0] for z in contexts),'profiles',len(profiles),len(runtime3))
# Export spatial primitives with original semantics. No collision mask is turned into an unconditional wall.
def features(kind):
 for key in sorted(db):
  if len(key)!=3:continue
  g,a,d=key
  if key not in phys[g,a]:continue
  ob=raw[key]
  for i,v in enumerate(ob[kind]['records']):
   if kind=='geometry' and v['kind']=='sound_surface':continue
   yield [g,d,sid(g,a),v.get('kind'),v['id'],v.get('slot'),v.get('proc',v.get('script')),v.get('floor'),v.get('position'),v.get('changes'),v,db[key]['file'],f'/{kind}/records/{i}']
for kind in ['geometry','cameras','spawns']:
 tab(kind,'game disc physical type id slot procedure floor position changes record path pointer',features(kind))


# Factual observations and interpretation: evidence for an original names its own file + exact locator.
mcols='mapping geometry cameras doors spawns conditions'.split()
lcols='origin_review a_to_b b_to_a'.split()
mrows=keyed(rows(R/'work/mapping.tsv'),'atlas_id');lrows=keyed(rows(R/'work/links.tsv'),'link_id')
proof=[];eids=Group(list)
def cite(n,g,scope,physical,aspect,txt,mark,cond,f,loc,why):
 typ='room' if n in room else 'link'
 obj=(typ,n);i=len(eids[obj])+1;code=('R' if typ=='room' else 'L')+n+'-'+str(i).zfill(3)
 assert txt and loc and why and cond and mark!='pending'
 if g=='CITY':game='CITY';commit='';path=f
 else:
  game='RE'+g;commit=pins[g];path=f
  assert (C[g]/path).is_file()
 proof.append([code,typ,n,game,scope,physical,aspect,txt,mark,cond,commit,path,loc,why]);eids[obj].append(code)
def city(n,k,txt,mark,why,cond='Принадлежность атласу 1.24. Физический ID требует отдельной проверки.'):
 f='rooms' if n in room else 'edges'
 cite(n,'CITY','1.24 · '+('каталог' if n in room else 'правила'),'',k,txt,mark,cond,'source/'+f+'.tsv',('atlas_id=' if n in room else 'link_id=')+n,why)
ng=Group(list)
for eid,e in edge.items():
 if e['kind'] not in ['base','xref']:continue
 for g in e['g']:
  for a,b in [(e['a'],e['b']),(e['b'],e['a'])]:ng[g,a].append(b)
def nbs(g,n,ids):
 matches=[];obs=[]
 for b in ng[g,n]:
  for a,tgt in itertools.product(ids,anchors[g,b][0]):
   if a==tgt:continue
   if exits[g,a,tgt] or exits[g,tgt,a]:matches.append(b)
   if (traces[a,tgt] or traces[tgt,a]) if g=='2' else (departures[a,tgt] or departures[tgt,a]):obs.append(b)
 return sorted(set(matches)),sorted(set(obs))
def scope(g,a,d):
 if g=='2':return bscope(g)+' · диск '+d+(' · Леон A/B' if d=='1' else ' · Клэр A/B')
 return bscope(g)+' · '+({'jill':'Джилл','carlos':'Карлос'}.get(c3.get(sid(g,a),{}).get('heroes'),'герой по визиту'))+' · общий ресурс'
def grade(g,n):
 ids,rank,note=anchors[g,n]
 matches,obs=nbs(g,n,ids)
 if n in ('E18','E19'):return 'conflict'
 if rank=='c':return 'candidate'
 if rank=='p' or len(ids)!=1:return 'partial' if (obs or matches) else 'candidate'
 a=ids[0]
 if g=='3':
  b=anchors['2',n][0][0]
  if min(overlap.get((('2',b,d),a),0) for d in '12')<5:return 'partial'
 # Retain uncertainties when the anchor comes from a related zone, not a directly resolvable room.
 if len(rev[g,a])>1 or not matches or not obs:return 'partial'
 if g=='2' and (not label.get(a) or n in ['A03','B26','B43','E08','E09','E33']):return 'partial'
 return 'verified'
def collapse(values):
 v=set(values)
 if len(v)==1:return next(iter(v))
 if 'conflict' in v:return 'conflict'
 if 'partial' in v or 'verified' in v:return 'partial'
 if 'candidate' in v:return 'candidate'
 return 'unknown'
matches_table=[];roomview={};rpd=[];grades={};projections=Group(list)
for x in scenarios:projections[x[0],x[1]].append(x)
def agstatus(g,n):
 ids,rank,note=anchors[g,n]
 keys=[k for a in ids for k in phys[g,a]]
 mapping=grade(g,n)
 weak=mapping in ('candidate','conflict')
 def status(k):
  if not keys:
   return ('candidate' if weak else 'partial') if k in ['doors','conditions'] and any(incoming[g,a] for a in ids) else 'unknown'
  if weak:return 'candidate'
  if k=='spawns' and all(db[key]['n'][5]==0 for key in keys):return 'partial'
  return 'partial'
 return {'mapping':mapping,**{k:status(k) for k in mcols[1:]}}
for n,row in mrows.items():
 rr=room[n];assert all(row[k]==rr[k] for k in ['atlas_id','area','games','name'])
 notes=[];vlist=[]
 city(n,'mapping',rr['name']+' · '+rr['floors']+' · '+' | '.join(v for v in [rr['re2_title'],rr['re3_title']] if v),'candidate','Справочные названия и этажи задают гипотезу. Координаты схемы не используются как XZ.')
 for g in rr['games']:
  ids,rank,note=anchors[g,n];mx,seen=nbs(g,n,ids)
  result=agstatus(g,n);grades[g,n]=result;mark=result['mapping']
  addition='';shots=''
  if g=='3' and rr['games']=='23':
   two=anchors['2',n][0][0]
   cmp={a:[overlap.get((('2',two,d),a),0) for d in '12'] for a in ids}
   shots=' '.join(sid(g,k)+'='+join(s) for k,s in cmp.items())
   addition=(' Совпадения различных пар позиции и цели с '+two+' по дискам 1, 2: '+shots+'.') if any(phys[g,a] for a in ids) else ' Сравнение камер недоступно.'
   rpd.append([n,rr['floors'],two,fmt(g,ids),shots if any(phys[g,a] for a in ids) else 'нет геометрии',grade('2',n),mark,note])
  joins='Совместимые соседи по командам '+(join(mx) or 'не найдены')+'. По последовательности визитов '+(join(seen) or 'нет')+'.'
  notes.append('RE'+g+' '+fmt(g,ids)+' · '+note+addition)
  matches_table.append([n,rr['area'],rr['floors'],'RE'+g,fmt(g,ids),*[result[k] for k in mcols],join(mx),join(seen),shots,note])
  vlist.append(dict(g=g,ids=ids,grade=mark,note=note+addition,near=mx,seen=seen))
  for a in ids:
   if g=='2':
    lineno,symbol=label[a]
    cite(n,g,bscope(g)+' · оба диска · общий ID',a,'mapping',symbol,'candidate' if mark!='conflict' else 'conflict','Метка из комментария к константе. Нужна проверка по соседям.',roomh,'L'+str(lineno)+' ROOM_'+a,note)
   if not phys[g,a]:
    x=incoming[g,a][0];frm=x[1];sc=scope(g,frm,'-')
    direct='Направление в '+sid(g,a)+' задано из '+sid(g,frm)+' · '+x[4]+'. Визитов в исходных фрагментах '+str(len(vis3[a]))+'.'
    for k in mcols:
     fact=direct if k in ['mapping','doors'] else ('Доступность по команде входа не переносится на соседей.' if k=='conditions' else 'Внешняя цель отсутствует в 155 пространственных JSON. Нет набора '+k+'.')
     cite(n,g,sc,sid(g,a),k,fact,result[k],'Контроль входа. За границей набора нет собственной статической сцены.',x[22],x[23]+'/exit',note+' '+joins)
    continue
   for key in phys[g,a]:
    _,_,disc=key;meta=db[key];x=raw[key];id0=x['id'];sc=scope(g,a,disc);f=meta['file']
    c,areas,cams,zones,doors,spawns=meta['n']
    dest=sorted(set(sid(g,e['exit']['room'] if g=='2' else e['exit']['logical'][1:]) for e in x['doors']['records']))
    xy=' Сцена общая для гипотез '+join(rev[g,a])+'.' if len(rev[g,a])>1 else ''
    limit='Факт о записях данного ресурса. Проверка команд зависит от входа и флагов.'+xy
    cite(n,g,sc,id0,'mapping','Назначения '+(join(dest) or 'нет')+'. '+joins+addition,mark,limit,f,'/doors/records',note)
    sw=sum(r.get('role')=='switch' for r in x['cameras']['records'])
    facts={
     'geometry':(f'Коллизии {c}, области {areas}, записи с изменениями {meta["dynamic"]}.','Слои высоты, маски, радиус и временные препятствия требуют проверки по входу.'),
     'cameras':(f'Камеры {cams}, зоны {zones}, из них switch {sw}.'+addition,'Направление взгляда не гарантирует видимость за перекрытием.'),
     'doors':(f'Определений {doors}. Цели '+(join(dest) or 'нет')+'.','Адрес выхода, команда открытия, активный слот и реальный переход различаются.'),
     'spawns':(f'Команд создания {spawns}.','Команда не равна видимому врагу. Включая пустые списки и небоевые сущности.'),
     'conditions':('Статус слоя '+str(x['conditions']['status'])+'.','Для части процедур и состояний нет полного вывода. См. entries.tsv и отдельные профили.')}
    for k,(msg,why0) in facts.items():
     cite(n,g,sc,id0,k,msg,result[k],limit,f,'/'+k+('/records' if k!='conditions' else ''),why0)
    if g=='2':
     for rec in projections[a,disc]:
      scope2=bscope(g)+' · '+rec[3]+' · диск '+disc
      cite(n,g,scope2,id0,'conditions',f'{rec[4]} / {rec[5]}. Входов setup {rec[11]}, маршрутов по маскам {rec[12]}, статических линий {rec[13]}.',result['conditions'],'Разделять чистый старт, контрольную карту и подготовленные флаги.',rec[15],'/setup','Пути по маскам не дают габаритов свободного прохода. Детали в paths-re2.tsv.')
    else:
     cite(n,g,sc,id0,'conditions','Состояний '+str(stat[key]['ctx'])+', записей слотов '+str(stat[key]['actors'])+'.',result['conditions'],'Диагностические загрузки по героям и входам учитываются отдельно от кампании.',rel(g,M/'rooms'/(id0+'.json')),'/states','Каждый контекст разделён в entries.tsv. Подстановки предыдущей комнаты требуют проверки.')
     cite(n,g,sc,id0,'spawns','Профили исполнения и отложенные ветви скриптов.',result['spawns'],'Применимость к конкретному входу проверяется отдельно.',rel(g,H/'rooms'/(id0+'.json')),'/profiles','Ссылки на процедуры и профили см. profiles-re3.tsv и trace-re3.tsv.')
   if g=='3' and vis3[a]:
    v=vis3[a][0];file=K/'routes'/(v[0]+'.json')
    cite(n,g,bscope(g)+' · '+v[0]+' · коды героя '+join(v[5]),sid(g,a),'cameras','Первый XYZ '+J(v[10])+', последовательность cut '+join(v[12])+'.','partial' if mark!='candidate' else 'candidate','Локальный индекс фрагмента без добавления общего префикса.',rel(g,file),f'/visits/{v[1]}/samples','Это наблюдение ракурса в визите. Для внешней сцены геометрия камеры остаётся неизвестной.')
 for k in mcols:row[k]=collapse([grades[g,n][k] for g in rr['games']])
 row['notes']=' | '.join(notes)
 roomview[n]={'id':n,'area':rr['area'],'name':rr['name'],'floors':rr['floors'],'district':rr['district'],'mark':row['mapping'],'sources':vlist,'edges':[]}
tab('associations','atlas_id area floors game physical mapping geometry cameras doors spawns conditions compatible_adjacent observed_adjacent pairs note',matches_table)
tab('common','atlas_id floors re2 re3 shared_camera_pairs_per_disc status2 status3 reason',rpd)
print('mapping',Count(r['mapping'] for r in mrows.values()))


# Test each ordered direction independently. Never infer reverse travel from a forward command.
dirrows=[];routefacts=[];order=['pass','lock','story','stop'];contexts_dir=Group(list)
for eid,x in edge.items():
 rr=lrows[eid];left,right=x['a'],x['b'];kind=x['kind']
 assert (left,right)==(rr['a'],rr['b'])
 sourceclass={'base':'verified','new':'design','guess':'candidate','xref':'partial','event':'na'}[kind]
 orig={'base':'Связь исходного справочного графа','new':'Авторский переход','guess':'Предположение о ходе спутника','xref':'Дополнение из второго справочника','event':'Смена управления, физической двери не требует'}[kind]
 city(eid,'origin_review',orig+' · '+x['g']+' · '+kind,sourceclass,x['reason'] or x['note'] or 'Проверено происхождение строки по g и kind. Оценки направлений независимы.')
 rr['origin_review']=sourceclass
 notes=[]
 for col,start,end in [('a_to_b',left,right),('b_to_a',right,left)]:
  dr=start+'→'+end;tag=rules[eid,start];counts=[tag[t] for t in order]
  memo=dr+' · '+join(counts)+' /83 (база, замок, сюжет, запрет)'
  brief=('Флаги '+(x['flags'] or 'нет')+'. '+x['note']).strip()
  cite(eid,'CITY','1.24 · mix · две истории, 83 независимых состояния','',col,memo,'partial' if kind not in ['event','new'] else sourceclass,'Сброс defaults() на каждом шаге. Без накопления инвентаря и истории открытий.','atlas/Raccoon-City.html','baseCheck(e,from), e.id='+eid+', from='+start,brief+' Выборка состояний в v125/rules.tsv.')
  per=[];lines=[]
  for g in (['CITY'] if kind in ['new','event'] else list(x['g'])):
   distinct=[];names=[];logged=[];dialog=[];pcvis=[];controlled=[];same=[];unknown=[];count=0
   if g=='CITY':
    mark='na' if kind=='event' else 'design'
    msg='Передача управления. Не моделировать физическую дверь.' if kind=='event' else 'Проектный переход. Координаты стыка, перепад высот и свободная зона приземления не установлены.'
    city(eid,col,dr+' · '+msg,mark,brief+' '+(x['reason'] or 'Нет оснований переносить в оригинал.'))
   else:
    good=all(grades[g,n]['mapping'] in ['verified','partial'] for n in [start,end])
    for a,b in itertools.product(anchors[g,start][0],anchors[g,end][0]):
     if a==b:same.append(sid(g,a));continue
     distinct.append((a,b));sour=sid(g,a);dest=sid(g,b);pair=sour+'→'+dest
     pathEdges=exits[g,a,b]
     if not phys[g,a]:unknown.append(sour)
     for e in pathEdges:
      name=e[4];disc=e[3]
      names.append(name+('/d'+disc if g=='2' else ''))
      if e[18]=='controlled':controlled.append(name)
      if e[18]=='recorded' or e[16]:pcvis.append(name)
      sc=scope(g,a,disc)
      subj=' · '.join(v for v in [pair,name,'cut '+str(e[15]),'XYZ '+J(e[12]),e[16],e[18],e[19],'forced='+e[20] if e[20] else ''] if v)
      cite(eid,g,sc,sour,col,subj,'candidate' if not good or same else 'partial','Условия в '+name+' и локальном состоянии. Принадлежность подзоне не следует из ID.',e[22],e[23],dr+' · команда направления. Флаги, замок, слот и сценарии проверяются отдельно в doors.tsv и entries.tsv.')
      if g=='3':
       routefacts.append([eid,col,dr,'3',sour,dest,name,e[17],e[18],e[19],e[20],e[21],'work/preflight/20261226-202826/logs/doors.tsv'])
     if g=='2':
      group=Group(list)
      for obs in traces[a,b]:group[obs[0]].append(obs)
      for sc0,lst in sorted(group.items()):
       # Pick a reproducible example, retaining all run/step observations in observed-re2.tsv.
       sample=min(lst,key=lambda q:(q[5] not in nat,run2[q[5]]['bonus_branch']!='0',q[5],int(q[6])))
       _,_,_,name,method,run,step,cut,hp,active,foes,ln=sample
       ref=run+'/'+step
       count+=len(lst);logged.append(pair+' '+ref)
       cite(eid,g,bscope(g)+' · '+sc0,sour,col,pair+' · '+name+' · '+ref+' · cut '+cut+', HP '+hp+', слотов '+active,'partial' if good else 'candidate',method+'. Визиты с общими префиксами. Точный кадр указан в ленте.',rel(g,T/'continuous.tsv'),'L'+str(ln)+' run='+run+',step='+step,dr+' · записана загрузка. Прохождение со всеми вариантами ключей не установлено.')
       routefacts.append([eid,col,dr,'2',sour,dest,name,sc0,method,'input','',ref,rel(g,T/'continuous.tsv')])
     elif departures[a,b]:
      route,step=departures[a,b][0];count+=len(departures[a,b]);logged.append(pair+' '+route+'/'+str(step))
      full=next(u for u in joined if u[0]==route and u[1]==step)
      local=full[6];source=full[5]
      cite(eid,g,bscope(g)+' · '+route+' · '+scope(g,a,'-').split(' · ')[2],sour,col,pair+' · '+route+' визит '+str(step)+' → '+str(step+1),'partial' if good else 'candidate','Последовательность визитов по развёрнутому маршруту. Контакт с конкретным PC проверяется отдельно.',rel(g,K/'routes'/(source+'.json')),f'/visits/{local}/scene',dr+' · цель следующего визита и источник префикса в forks-re3.tsv. Последовательность может быть сюжетной.')
    if kind=='guess':mark='candidate';msg='Гипотеза о лазе, исключена из проверенного пути. '+('Общий ресурс '+join(same)+'.' if same else '')
    elif same:
     mark='candidate';msg='Общий ресурс '+join(same)+'. Нужна граница подзон. Не засчитывать самопереход.'
    elif (logged or pcvis) and good:mark='partial';msg='Наблюдается последовательность визитов или подтверждён адрес. Охват состояний ограничен.'
    elif names or logged:
     mark='candidate';msg='Нужна проверка входа.' if not controlled else 'Есть управляемый опыт. Нужен вход без вмешательства.'
    else:
     mark='unknown';msg=('Источник вне 155 ресурсов '+join(unknown)+'.' if unknown else 'Нет прямого адреса или последовательности для выбранной пары. Проверить скрипт, состояние и границы зон.')
    if not good and mark!='unknown':msg+=' Есть спорная привязка.'
    if not (names or logged) or mark in ['candidate','unknown']:
     city(eid,col,dr+' · RE'+g+' · '+msg,mark,'Проверены '+join(sid(g,a)+'→'+sid(g,b) for a,b in distinct)+(' и общие ID '+join(same) if same else '')+'. Отсутствие команды не доказывает запрет.',brief)
   per.append(mark)
   dirrows.append([eid,col,start,end,g,kind,x['flags'],mark,join(names),join(sorted(set(pcvis))),join(controlled),join(same),count,join(logged),*counts,msg])
   lines.append(('Город' if g=='CITY' else 'RE'+g)+' · '+msg+(' '+join(names) if names else '')+(' · '+logged[0] if logged else ''))
  rr[col]=collapse(per)
  notes.append(dr+' · '+' / '.join(lines))
  roomview[start]['edges'].append(dict(to=end,id=eid,flags=x['flags'],kind=kind,status=rr[col],counts=counts,why=lines,cond=x['note'] or x['reason']))
 rr['notes']=' | '.join(notes)
tab('directions','link_id direction src dst game kind flags status door_ids pc_recorded controlled same_resource visits examples base_pass base_lock base_story base_stop limit',dirrows)
tab('witnesses','link_id direction segment game src dst door actor method experiment forced example source',routefacts)
print('directions',Count(r[k] for r in lrows.values() for k in lcols[1:]),len(dirrows))


# Independent geometric test: min Chebyshev separation between each axial segment and each raw box.
checklines=[];errors=[];distinctwalk=set()
for sc,a,disc,via,pc,dst,ok,mask,has,floor,line,probe,correction,maskpath,excluded,pp,p in legs:
 if not has:continue
 assert line and all(len(q)==2 for q in line)
 key=('2',a,disc);margins=[]
 for p0,p1 in zip(line,line[1:] or line):
  ax,az=p0;bx,bz=p1
  assert ax==bx or az==bz
  for x in raw[key]['geometry']['records']:
   if x['kind']!='collision' or not x['mask']&32768 or not x['floor'] & (1<<floor):continue
   l,t,w,h=x['bounds']
   dist=max(l-max(ax,bx),min(ax,bx)-(l+w),t-max(az,bz),min(az,bz)-(t+h),0)
   margins.append((dist-450,x['id']))
 gap,closest=min(margins)
 e=sites['2',a,disc,pc]
 xs,zs=zip(*e[9])
 contact=min(xs)<probe[0]<max(xs) and min(zs)<probe[1]<max(zs)
 offset=sum(abs(c-d) for c,d in zip(probe,line[-1]))
 step_ok=offset in [0,620] and (probe[0]==line[-1][0] or probe[1]==line[-1][1])
 static=gap>0 and contact and step_ok
 if not static:errors.append((sc,a,via,pc,gap,contact,offset))
 distinctwalk.add((disc,a,via,pc,J(line)))
 checklines.append([sc,a,disc,via,pc,dst,floor,gap,closest,offset,int(contact),int(static),int(excluded),int(bool(correction)),p,pp+'/clearance/'+pc])
tab('clearance','scenario room disc via pc dst floor box_margin nearest_sca probe_offset probe_inside static_ok excluded_source corrected_start source pointer',checklines)
print('Static checks',len(checklines),len(distinctwalk),'errors',len(errors),errors[:2])
# Directly compare consecutive recorded RE3 visits with decoded landings, without inferring the active PC from proximity.
moves=[];rpdtrace=[]
for f in sorted((K/'routes').glob('*.json'),key=lambda f:(f.stem!='main',f.name)):
 seq0=j(f)
 if f.stem=='main':main=seq0['visits']
 seq=main[:seq0['shared']]+seq0['visits']
 for name,i,src,dst,ns,_,_ in joined:
  if name!=f.stem or not dst:continue
  p0=seq[i]['samples'][-1];p1=seq[i+1]['samples'][0];q=p1['player']
  sx,sy=src[1:],dst[1:]
  cand=[z for z in exits['3',sx,sy] if z[12]==q['xyz']]
  exact=[z[4] for z in cand if z[14]==q['yaw'] and z[15]==q['cut'] and z[13]==q['floor']]
  normalized=[z[4] for z in cand if (z[14]&4095)==q['yaw'] and z[15]==q['cut'] and z[13]==q['floor']]
  observed=[e[4] for e in exits['3',sx,sy] if e[21]==name+'/'+str(i)]
  moves.append([name,i,src,dst,p0['tick'],p1['tick'],q['hero'],q['xyz'],q['yaw'],q['floor'],q['cut'],join(r[4] for r in cand),join(exact),join(observed),join(normalized)])
  if sx in ('114','115','118','119','11A','116','117') and name in ('main','police'):
   vv=seq[i]['samples'];cseq=[c for c,_ in itertools.groupby(r['player']['cut'] for r in vv)]
   z0=vv[0]['player'];z1=vv[-1]['player']
   rpdtrace.append([name,i,src,dst,z0['xyz'],z1['xyz'],z0['hp'],z1['hp'],cseq,join(observed),join(exact),join(normalized)])
tab('landings-re3','route expanded_visit src dst t_out t_in hero xyz yaw floor cut matching_xyz matching_xyz_yaw_floor_cut cold_pc pc_yaw12',moves)
tab('rpd-visits','route expanded_visit src dst begin_xyz end_xyz hp_in hp_out cuts cold_pc next_matching_pc next_pc_yaw12',rpdtrace)
print('Landings',len(moves),sum(bool(z[11]) for z in moves),sum(bool(z[12]) for z in moves))
# Audit what can be checked in another campaign: a complete handoff to the armory, not the ending of B.
checks=[]
for r in nat.values():
 run=r['B_run'];last=int(r['B_steps'])
 t2=[z for z in obs2 if z['run']==run and int(z['step']) in [last-1,last]]
 assert len(t2)==2 and [(z['source'],z['room']) for z in t2]==[('211','214'),('214','211')] and r['locker']=='0' and r['control']=='5'
 assert int(t2[-1]['arrival'])==int(r['exit_tick'])
 checks.append([r['first'],r['second'],r['save_tick'],run,r['B_steps'],t2[0]['door'],t2[1]['door'],r['exit_tick'],r['locker'],r['control'],r['card']])
 cite('B38','2',bscope('2')+' · '+r['first']+' → '+r['second'],'211,214','mapping',f'Вход {t2[0]["door"]}, выход {t2[-1]["door"]}. После выбора обоих предметов A наблюдался kind=0, контроль 5.','verified','Серия до выхода из 214. Сохранение и результат в work/preflight/20261226-202826/logs/re2-natural.tsv, B_run='+run+'.',rel('2',T/'continuous.tsv'),'run='+run+',step='+str(last-1)+'..'+str(last),'Вместе с меткой ROOM_214 и смежностью 211. Другие выборы не переносить из диагностических опытов.')
tab('rpd-handoff','A B save_tick B_run through_step door_in door_out exit_tick locker control card_hash',checks)
for n in ('E18','E19'):
 for disc in '12':
  ob=raw['2','60A',disc];slot=next(i for i,e in enumerate(ob['items']['records']) if e.get('item')==97)
  cite(n,'2',scope('2','60A',disc),ob['id'],'mapping','Предмет 97 в 60A. В ITEM.H:144 это Lab Card Key. В атласе карта в E18.','conflict','Проверка базового ресурса. Наличие команды не доказывает выдачу.',db['2','60A',disc]['file'],f'/items/records/{slot}/item','Названия Private room A и B в ROOM.H:134–135 дают обратное соответствие к E18 и E19. Нужна проверка по входу и терминалу.')
 for a in ('609','60A'):
  cite(n,'2',bscope('2')+' · оба диска',a,'mapping',label[a][1],'conflict','Сопоставление по букве против привязки по находке.',roomh,'L'+str(label[a][0])+' ROOM_'+a,'Обе альтернативы сохранены. Не менять расположение предметов.')
 cite(n,'2',bscope('2')+' · код предмета','60A','mapping','ITEM_97 · Lab Card Key','conflict','Номер предмета, не номер флага.','Bio2/item/ITEM.H','L144 ITEM_97','Проверять в связке с координатой выдачи и регистрацией в B.')
 city(n,'mapping','E18 · 2129 · Lab Card Key. Конфликт буквы и содержимого.','conflict','Второй блок атласа не содержит 2129. Для E19 связь косвенная.')
for n in ['B18','B34','B28','B19','B17','B10','B29','B06']:
 a=anchors['2',n][0][0];b=anchors['3',n][0][0]
 for d in '12':
  key='2',a,d
  amount=overlap[key,b]
  assert amount>=5
  cite(n,'2',scope('2',a,d),raw[key]['id'],'mapping',f'{amount} разных совпадающих пар position и target со сценой R{b}.','verified','Точное равенство шести координат. Сопоставление с индексами в v125/camera-pairs.tsv.',db[key]['file'],'/cameras/records','Сравнение с RE3 и соседями. Не равенство всех камер, стен или триггеров.')
 cite(n,'3',scope('3',b,'-'),'R'+b,'mapping','Совпадение геометрии ряда камер с '+a+' на обоих дисках.','verified','Сравнение только записей camera, без проекции и масок перекрытия.',db['3',b,'-']['file'],'/cameras/records','Независимый контроль топологии. Списки ракурсов в camera-pairs.tsv.')
for n in ('B18','B19','B34','C26'):
 a=anchors['2',n][0][0]
 for i,r in enumerate(rows(T/'switches.tsv'),2):
  if r['room']!=a:continue
  cite(n,'2',bscope('2')+' · '+r['scenario'],a,'conditions',f'Флаг {r["bank"]}.{r["bit"]} · {r["before_n"]} → {r["test_n"]} · {r["effect"]}.','partial','Диагностика, вход '+r['entry']+'.',rel('2',T/'switches.tsv'),'L'+str(i),'Изменение числа слотов не устанавливает видимого врага или перенос между играми.')
  break
for i in [542,642]:
 scn=j(G/'rooms/R114.json');ix=next(k for k,r in enumerate(scn['spawns']['records']) if r['pc']==i)
 cite('B18','3',scope('3','114','-'),'R114','spawns',f'PC {i} · тип 52 · слот 0 · [25186,0,7462].','partial','Два кандидата для одного слота, сравн. runtime/SLUS-00923/rooms/R114.json /states/2/actors.',rel('3',G/'rooms/R114.json'),f'/spawns/records/{ix}','Совпадение нельзя считать двумя противниками. Нужно наблюдение выбора процедуры.')
for typ,entries,cols in [('room',mrows,mcols),('link',lrows,lcols)]:
 for n,r in entries.items():
  r['evidence_ids']=join(eids[typ,n])
tab(W/'mapping.tsv',next(iter(mrows.values())).keys(),mrows.values())
tab(W/'links.tsv',next(iter(lrows.values())).keys(),lrows.values())
tab(W/'evidence.tsv','evidence_id target_type target_id game scope physical_id aspect finding status conditions commit path locator reasoning',proof)
print('proof',len(proof))


# RPD test compares silhouettes as data, never treating a bounding box as an exact shape.
def normalize(g,t):
 x,z,r,b=t
 return (x,z,x+r,z+b) if g=='2' else (x,z,r,b)
def boxes(key):
 return {normalize(key[0],x['bounds']) for x in raw[key]['geometry']['records'] if x['kind']=='collision'}
compare=[]
for n,fl,two,three,stats2,_,_,note in rpd:
 for a in three.split(','):
  for d in '12':
   k=('2',two,d);q=('3',a[1:],'-')
   if q not in db:
    compare.append([n,d,two,a,len(boxes(k)),'','','','Нет ресурса'])
    continue
   b1,b2=boxes(k),boxes(q)
   compare.append([n,d,two,a,len(b1),len(b2),len(b1&b2),overlap.get((k,q[1]),0),sorted(b1&b2)])
tab('rpd-bounds','atlas_id disc re2 re3 bounds2 bounds3 common_bounds camera_pairs shared_xz',compare)
# Make the room inspector portable: only the selected measurement series, no disk content or artwork.
records3={f.stem:j(f)["visits"] for f in (K/"routes").glob("*.json")}
for a,vs in vis3.items():
 if '3/'+a not in visual:continue
 st=visual['3/'+a]
 st['w']=[]
 for v in vs:
  o=records3[v[0]][v[1]]
  p=[(x['player']['xyz'],x['player']['cut']) for x in o['samples'] if 'player' in x]
  if not p:continue
  # The trail is sampled. A gap > 2,500 units is deliberately left disconnected.
  st['w'].append([v[0],v[1],v[5],[[u[0],u[2],cut] for u,cut in p],None,False])
for n,rv in roomview.items():
 for v in rv['sources']:
  a=v['ids'][0]
  if v['g']=='2':v['state']={x:[(sc0[3],sc0[4],sc0[5]) for disc in '12' for sc0 in projections[x,disc]] for x in v['ids']}
  else:v['state']=[(sid('3',k),c3.get('R'+k,{}).get('heroes','внешняя цель'),len(vis3[k]))for k in v['ids']]
  v['ext']={a:vis3[a] for a in v['ids'] if v['g']=='3' and ('3',a,'-') not in db}
 rv['ref']=rr0=room[n]['re2_title']+' / '+room[n]['re3_title']
 rv['stat']=[mrows[n][q] for q in mcols];rv['ev']=len(eids['room',n])
 rv['cmp']=[w[:8] for w in compare if w[0]==n and w[1]=='1']
for key in list(visual):
 g=key[0];a=key.split('/')[-1];d=key.split('/')[1] if g=='2' else '-'
 ob=raw[g,a,d];item=visual[key];item['file']=db[g,a,d]['file'];item['codes']=rev[g,a]
 for door in item['d']:door.append(rev[g,door[1].removeprefix('R')])

def namescope(i):return str(i['scope'])
content={'floors':{k:v['name'] for k,v in atlas['floors'].items()},'rooms':roomview,'geom':visual,'pins':pins,'stats':dict(Count(r['mapping']for r in mrows.values()))}
html=(HERE/'inspector.template.html').read_text('utf-8-sig')
assert html.count('@@PAYLOAD@@')==1
(D/'index.html').write_text(html.replace('@@PAYLOAD@@',J(content).replace('</','<\\/')),'utf8')


# Totals use their own denominator. Per-game room rows count the eleven shared locations twice.
cover=[]
def counts(kind,scope0,items,aspects,idcol):
 for k0 in aspects:
  freq=Count(r[k0] for r in items)
  for level,amount in sorted(freq.items()):
   cover.append([kind,scope0,k0,level,amount,len(items),join(r[idcol] for r in items if r[k0]==level)])
def source_rows(name):return rows(D/(name+'.tsv'))
ass=source_rows('associations');pr=source_rows('projections');drs=source_rows('directions')
for area in ['*',*sorted(set(r['area'] for r in room.values()))]:
 ok_area=lambda n:area=='*' or room[n]['area']==area
 counts('atlas','area='+area,[r for n,r in mrows.items() if ok_area(n)],mcols,'atlas_id')
 for g in ('RE2','RE3'):
  counts(g,'area='+area,[r for r in ass if r['game']==g and ok_area(r['atlas_id'])],mcols,'atlas_id')
 counts('links','area_of_a='+area,[r for r in lrows.values() if ok_area(r['a'])],lcols,'link_id')
 counts('outgoing','area_of_src='+area,[dict(x,arrow=x['src']+'>'+x['dst']) for x in
  [dict(src=r[a],dst=r[b],status=r[k]) for r in lrows.values() for k,a,b in [('a_to_b','a','b'),('b_to_a','b','a')]] if ok_area(x['src'])],['status'],'arrow')
for g in ['2','3','CITY']:
 these=[dict(r,arrow=r['src']+'>'+r['dst']) for r in drs if r['game']==g]
 counts('directions',g,these,['status'],'arrow')
for sc in sorted(set(r['scenario'] for r in pr)):
 counts('upstream_RE2',sc,[r for r in pr if r['scenario']==sc],['verdict',*mcols[1:]],'id')
for who in ['jill','carlos']:
 tests=[r for r in source_rows('entries') if r['game']=='3' and r['scenario_or_hero']==who]
 counts('upstream_RE3',who,[dict(r,key=r['scene']+'/'+r['via']+r['pointer']) for r in tests],['stop_or_loaded'],'key')
counts('RE3_campaign','raw_visits',[dict(r,key=r['route']+'/'+r['local_visit']) for r in source_rows('observed-re3')],['hero_codes','external'],'key')
tab('coverage','unit scope aspect status count denominator ids',cover)
tab('overlaps','game scene atlas_ids reasons',[
 [g,sid(g,a),join(x),' | '.join(n+' '+anchors[g,n][2] for n in x)] for (g,a),x in sorted(rev.items()) if len(x)>1])
tab('review','priority aspect id from to status game source detail',[
 ['P0' if n in ['B18','B34','B02','B19','B12'] or r['mapping']=='conflict' else 'P1' if r['mapping']=='candidate' or 'unknown' in [r[k] for k in mcols] else 'P2','mapping',n,'','',r['mapping'],r['games'],'mapping.tsv',r['notes']] for n,r in mrows.items() if r['mapping']!='verified']+[
 ['P0' if r['status']=='unknown' else 'P1','direction',r['link_id'],r['src'],r['dst'],r['status'],r['game'],'directions.tsv',r['limit']] for r in drs if r['status'] in ['unknown','candidate','design']])
# Physical support for proposed links, taking both ends separately and never extrapolating across games.
design=[]
for row in drs:
 if row['status']!='design':continue
 n1,n2=row['src'],row['dst']
 def locs(n):
  return ' | '.join('RE'+g+' '+fmt(g,anchors[g,n][0])+' '+grades[g,n]['mapping'] for g in room[n]['games'])
 def assoc(n):
  return [(g,a) for g in room[n]['games'] for a in anchors[g,n][0]]
 direct=[d[4] for g,a in assoc(n1) for h,b in assoc(n2) if g==h and a!=b for d in exits[g,a,b]]
 common=sorted(set(assoc(n1))&set(assoc(n2)))
 reason=('Разные системы координат. ' if not any(g==h for g,a in assoc(n1) for h,b in assoc(n2)) else 'Нужно выбрать точные вход и сторону. ')
 design.append([row['link_id'],n1,n2,room[n1]['floors'],room[n2]['floors'],locs(n1),locs(n2),join(direct),join(sid(g,a) for g,a in common),row['base_pass'],row['flags'],edge[row['link_id']]['note'],reason+'Проверить XYZ, перепад высоты, свободное место, момент отсечки и выход после возврата.'])
tab('design','link src dst floors_src floors_dst possible_src possible_dst same_game_pc same_resource base_pass_of_83 flags city_note missing',design)
risks=[]
for route0,i,out0 in [('main',20,'R118'),('police',20,'R115'),('main',26,'R117'),('main',28,'R113')]:
 tape=j(K/'routes'/(route0+'.json'));ix=i-tape['shared']
 z=tape['visits'][ix];samples=z['samples'];first=samples[0];last=samples[-1]
 assert z['scene']=='R114'
 where=next(q for q in rpdtrace if q[0]==route0 and q[1]==i)
 assert where[3]==out0
 risks.append(['RPD-'+route0+'-'+str(i),'P0','RE3','Hard · Джилл · '+route0+' / '+str(i),'B18','R113' if i==20 else 'R118' if i==26 else 'R117',out0,where[4],where[5],where[8],where[6],where[7],first['inventory'],first['actors'],'Наличие преследования и видимость каждого слота не определены.',str(first['tick'])+'..'+str(last['tick']),rel('3',K/'routes'/(route0+'.json')),'/visits/'+str(ix)+'/samples','Сверить первый и последний отсчёты и следующий визит. Соседние кадры между отсчётами не восстановлены.','main/20 и police/20 дают две ветви. Доступность из более позднего состояния требует отдельной проверки.','partial','Наблюдался выход. Нет гарантии безопасности следующей комнаты и отхода без боезапаса.'])
u=next(r for r in obs2 if r['run']=='leon_a-evacuation' and r['step']=='22')
w=next(r for r in obs2 if r['run']==u['run'] and r['step']=='23')
risks.append(['RPD-LA','P0','RE2','Original/Normal · Леон A · '+u['run'],'B18',u['door'],w['door'],'по двери [-23650,0,-8000]','нет измерения','вход '+u['cut']+', сосед '+w['cut'],u['hp'],w['hp'],u['items'],'foes на входе '+u['foes'],'Погоня не установлена.',u['arrival']+'..'+w['arrival'],rel('2',T/'continuous.tsv'),'run='+u['run']+',step=22..23','Сопоставить строки 427–428, затем 207 в clearance.tsv, вход 10C:6302.','PC 3894 ведёт в 208 по статике. Диагностическую линию не засчитывать как отход.','partial','Потеря 30 HP за интервал между входами. Видимость и причина потери неизвестны.'])
risks.append(['RPD-ZERO','P0','CITY','Обе истории · J · шаги 1 и 2','B18','B06 либо B34, проверять отдельно','B02, B19 либо B34','не задано','не задано','проверить на смене','не задано','не задано','по условию 0 патронов','по условию 3 зомби впереди','по условию Немезис сзади','нет замера','source/timeline.tsv','branch=0,1 step=1,2','Снять на одном входе позиции, движение, состояние окна до и после, замки, задержки и управление. Удержать пустой боезапас до восстановления контроля в следующем узле.','Сопоставить пути к R115, R117 и R118 по отдельности. Для каждого продолжить до обязательной цели.','unknown','Постановка проверки. Совместное появление, доступный отступ и тупик не доказаны.'])
tab('risks','id priority game story room entry exit first_xyz last_xyz cuts hp_in hp_next inventory actors pursuit ticks source locator reproduce alternative status limit',risks)

# Pair each observed camera change with raw switch records in its own room.
cuts=[]
for name,vis in sorted(records3.items()):
 for ix,z in enumerate(vis):
  scene=z['scene'];key=('3',scene[1:],'-');seq=z['samples']
  switches=[o for o in raw[key]['cameras']['records'] if o.get('role')=='switch'] if key in raw else []
  for i,(before,after) in enumerate(zip(seq,seq[1:]),1):
   if 'player' not in before or 'player' not in after:continue
   p0,p1=before['player'],after['player']
   if p0['cut']==p1['cut']:continue
   ids=[r['id'] for r in switches if (r['source'],r['target'])==(p0['cut'],p1['cut'])]
   cuts.append([name,ix,scene,p1['hero'],before['tick'],after['tick'],p0['cut'],p1['cut'],p0['floor'],p1['floor'],p0['xyz'],p1['xyz'],p0['hp'],p1['hp'],join(ids),'external' if key not in raw else 'pair' if ids else 'unresolved',rel('3',K/'routes'/(name+'.json')),f'/visits/{ix}/samples/{i}'])
tab('cut-changes-re3','route local_visit scene hero t0 t1 cut0 cut1 floor0 floor1 xyz0 xyz1 hp0 hp1 matching_switch_ids comparison path next_pointer',cuts)
print('Observed cuts',Count(r[15] for r in cuts))
# Seven RE2 changes per branch plus three interludes. Never equate a change with resuming a save.
switches=[]
timeline=rows(R/'source/timeline.tsv')
for branch in '01':
 steps=[r for r in timeline if r['branch']==branch]
 for a,b in zip(steps,steps[1:]):
  if a['actor']==b['actor']:continue
  ab=all(r['actor'] in ['LA','LB','CA','CB'] for r in (a,b))
  switches.append([branch,a['step'],a['actor'],a['label'],b['step'],b['actor'],b['label'],'RE2_AB' if ab else 'city'])
 assert Count(r[-1] for r in switches if r[0]==branch)=={'RE2_AB':7,'city':3}
tab('handoff-city','branch step0 actor0 label0 step1 actor1 label1 kind',switches)


# Resolve all citations against the actual pinned tree, never against a newer file at the same path.
def locate(o,s):
 assert s.startswith('/')
 for part in s[1:].split('/'):
  name=part.replace('~1','/').replace('~0','~')
  o=o[int(name)] if isinstance(o,list) else o[name]
 return o
def integrity():
 files=Group(list);stat0=Count();expected=Group(set);act=Group(set)
 for typ,records,cols in [('room',mrows,mcols),('link',lrows,lcols)]:
  for n,row in records.items():
   assert all(row[k]!='pending' for k in cols)
   expected[typ,n]=set(cols)
   assert row['evidence_ids'].split(',')==eids[typ,n]
 assert len(proof)==len(set(r[0] for r in proof))==sum(map(len,eids.values()))
 for code,typ,n,game,role,scene,aspect,txt,mark,cond,commit,path,loc,why in proof:
  root=R if game=='CITY' else C[game[-1]]
  assert (root/path).is_file()
  if game!='CITY':assert commit==pins[game[-1]]
  act[typ,n].add(aspect);files[root/path].append((code,n,loc))
 assert expected==act,[(k,expected[k]-act[k]) for k in expected if act[k]!=expected[k]][:20]
 for f,group in files.items():
  if f.suffix=='.json':
   o=j(f)
   for code,n,s in group:
    try:locate(o,s)
    except Exception as exc:raise ValueError((str(f),code,s)) from exc
    stat0['JSON Pointer']+=1
  else:
   lines=f.read_text('utf-8-sig',errors='replace').splitlines()
   for code,n,s in group:
    if s.startswith('L'):
     num=int(re.match(r'L(\d+)',s)[1]);assert 0<num<=len(lines)
     if 'run=' in s:
      run,step=re.search(r'run=(.*),step=(\d+)',s).groups()
      assert lines[num-1].split('\t')[1:3]==[run,step],(code,s)
     if 'ROOM_' in s:assert s.split()[1] in lines[num-1],s
     if 'ITEM_' in s:assert '97' in lines[num-1],s
     stat0['line']+=1
    elif s.startswith('run='):
     run,lo,hi=re.match(r'run=(.*),step=(\d+)\.\.(\d+)',s).groups()
     assert sum(r['run']==run and int(lo)<=int(r['step'])<=int(hi) for r in obs2)==int(hi)-int(lo)+1
     stat0['run']+=1
    elif s.startswith('baseCheck('):
     assert 'e.id='+n in s and n in edge and any('function baseCheck(' in z for z in lines)
     assert s.split('from=')[-1] in [edge[n]['a'],edge[n]['b']]
     stat0['function']+=1
    else:
     assert s.split('=')[-1]==n and any(z.startswith(n+'\t') for z in lines),s
     stat0['table_id']+=1
 assert len(mrows)==228 and len(lrows)==267 and len(ass)==239
 assert len(design)==26 and len(rpd)==11 and len(checks)==2 and len(moves)==321
 assert not errors and len(checklines)==1130
 assert all(int(x['base_pass'])+int(x['base_lock'])+int(x['base_story'])+int(x['base_stop'])==83 for x in drs)
 assert sum(bool(z[-1]) for z in moves)==261
 assert len({(d[0],d[1],d[4]) for d in dirrows})==554
 tab('integrity','check count',[*stat0.items(),['sources',len(files)],['evidence',len(proof)],['aspects',sum(len(x) for x in act.values())],['static_fail',len(errors)],['yaw12',sum(bool(z[-1]) for z in moves)]])
 print('Resolved',stat0,'sources',len(files))
integrity()
