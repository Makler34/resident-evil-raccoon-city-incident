"""Produce a local, searchable crosswalk without touching the Atlas or game data."""
import csv, io, json, hashlib, sys, argparse
from pathlib import Path
from collections import Counter, defaultdict
HERE=Path(__file__).resolve().parent
def read(p):
 with p.open(encoding="utf-8-sig",newline="") as src:
  rows=csv.DictReader(src,delimiter='\t')
  for i,r in enumerate(rows,2):
   if None in r or None in r.values():raise ValueError((p,i))
   yield r
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def tsv(rows):
 stream=io.StringIO()
 writer=csv.DictWriter(stream,fieldnames=rows[0].keys(),delimiter='\t',lineterminator='\n')
 writer.writeheader()
 writer.writerows(rows)
 return stream.getvalue()
def code(s):
 return s.strip().upper().removeprefix('R')
def keys(row):
 for game in ['RE2','RE3']:
  for token in row[game.lower()+'_candidates'].split(','):
   if token.strip():yield (game,code(token))
def main():
 ap=argparse.ArgumentParser(description=__doc__)
 ap.add_argument('--check',action='store_true')
 ap.add_argument('--room',help='Atlas ID or physical room')
 ap.add_argument('--sources',type=Path,default=HERE.parent/'team/runs/jill-b10/v6/research/climbs')
 ap.add_argument('--registry',type=Path,default=HERE.parent/'donors/registry.tsv')
 args=ap.parse_args()
 places=args.sources/'places.tsv'
 rooms=args.sources/'rooms.tsv'
 notes=HERE/'notes.tsv'
 how={r['id']:r for r in read(notes)}
 geom=args.sources/'geometry.tsv'
 shapes={(r['game'],r['disc'],r['variant'],r['sca']):r for r in read(geom)}
 geo_fields='rotated corners_xz low_x low_z high_x high_z yaw_up yaw_down'.split()
 atlas=list(read(args.registry))
 if len({r['atlas_id']for r in atlas})!=len(atlas) or not atlas:raise ValueError('atlas_id')
 donors=defaultdict(list)
 reference=defaultdict(list)
 for r in atlas:
  chosen={(r['donor'],code(s))for s in r['physical'].split(',')if s.strip()}
  if not chosen or not chosen.issubset(set(keys(r))):raise ValueError(('donor',r))
  for k in keys(r):(donors if k in chosen else reference)[k].append(r['atlas_id'])
 byRoom=defaultdict(list)
 coverage=defaultdict(list)
 records=[]
 seen=set()
 for r in read(rooms):
  k=r['game'],code(r['physical'])
  coverage[k].append(r['disc']+'/'+r['variant'])
 for r in read(places):
  k=r['game'],code(r['physical'])
  if r['id'] in seen or not r['id'] or not r['kind'] or not r['locator']:raise ValueError(('source',r))
  if r['disc']+'/'+r['variant'] not in coverage[k]:raise ValueError(('unregistered variant',r))
  seen.add(r['id'])
  row={'atlas':','.join(donors.get(k,[])),'compare_only':','.join(reference.get(k,[])),**r}
  shape=shapes.get((r['game'],r['disc'],r['variant'],r['sca']),{})if r['source']=='sca'else {}
  if r['source']=='sca' and not shape:raise ValueError(('geometry',r['id']))
  row.update({name:shape.get(name,'')for name in geo_fields})
  row.update({name:how.get(r['id'],{}).get(name,'') for name in ('practice','trace')})
  records.append(row)
  byRoom[k].append(row)
 if set(how)-seen:raise ValueError(('unknown notes',set(how)-seen))
 overview=[]
 for r in atlas:
  selected=[(r['donor'],code(i))for i in r['physical'].split(',') if i]
  src=[z for k in selected for z in byRoom[k]]
  count=Counter(x['kind'] for x in src)
  ids=[item for k in selected for item in coverage[k]]
  missing=[k[1] for k in selected if not coverage[k]]
  overview.append({k:r[k]for k in ('atlas_id','name','district','donor','physical')}|
   {'variants':','.join(ids),'source_gap':','.join(missing),'rows':len(src),
    'kinds':' '.join(f'{key}={count[key]}' for key in sorted(count)),
    'compare_only':','.join(g+'/'+room for g,room in keys(r)if (g,room)not in selected)})
 # Control shared rooms explicitly. The original owner choice always wins.
 for atlas_id,game,room in [('B10','RE2','200'),('B34','RE2','10C'),('F13','RE3','106')]:
  if atlas_id not in donors[game,room]:raise ValueError(atlas_id)
 for k in ['101','106','108','10D']:
  if not byRoom['RE3',k]:raise ValueError(k)
 if args.room:
  needle=args.room.upper()
  for r in overview:
   if needle==r['atlas_id'] or code(needle) in map(code,r['physical'].split(',')):print(r)
  for r in records:
   if needle in r['atlas'].split(',') or code(needle)==code(r['physical']):print(r['id'],r['kind'],r['confidence'],r['condition'],r['locator'])
  if not args.check:return
 counts=Counter(r['game']+' '+r['kind'] for r in records)
 audit={'inputs':{k:sha(p) for k,p in [('registry.tsv',args.registry),('places.tsv',places),('rooms.tsv',rooms),('geometry.tsv',geom),('notes.tsv',notes)]},
  'atlas':len(atlas),'room_variants':sum(map(len,coverage.values())),'locations_with_rows':sum(bool(x['rows']) for x in overview),
  'locations_with_missing_donor_data':[x['atlas_id'] for x in overview if x['source_gap']],
  'rows':len(records),'by_kind':dict(sorted(counts.items())),'by_game':dict(Counter(r['game']for r in records)),
  'confidence':dict(Counter(r['confidence']for r in records)),'without_active_donor':sum(not r['atlas']for r in records)}
 def table(rows):return [list(rows[0]),*[list(r.values()) for r in rows]]
 data=json.dumps([overview,table(records)],ensure_ascii=False,separators=(',',':')).replace('<',r'\u003c')
 page=(HERE/'page.template.html').read_text('utf-8').replace('/*DATA*/null',data)
 outputs={'places.tsv':tsv(records),'atlas.tsv':tsv(overview),'index.html':page,'audit.json':json.dumps(audit,ensure_ascii=False,indent=2)+'\n'}
 for key,text in outputs.items():
  file=HERE/key
  if args.check:
   if not file.exists() or file.read_text('utf-8')!=text:raise ValueError('Out of date: '+key)
  else:file.write_text(text,encoding='utf-8',newline='\n')
 print(json.dumps(audit,ensure_ascii=False))
if __name__=='__main__':main()
