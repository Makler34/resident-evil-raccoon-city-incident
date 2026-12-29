from pathlib import Path
import tempfile,hashlib,subprocess,shutil,os,csv,json
Q=Path(__file__).resolve().parent
S=Q.parent;R=Q.parents[5]
W=R/'.local/jill-b10-builds/cerberus/unified/qa'
F=Q/'final';F.mkdir(exist_ok=True)
sha=lambda p: hashlib.file_digest(open(p,'rb'),'sha256').hexdigest()
read=lambda p:p.read_text('utf-8-sig')
js=lambda p:json.loads(read(p))
def tb(p):
 with p.open(encoding='utf-8-sig')as f:return list(csv.DictReader(f,delimiter='\t'))
def save(name,lines):
 with (F/name).open('w',encoding='utf-8',newline='')as f:csv.writer(f,delimiter='\t',lineterminator='\n').writerows(lines)
assert sha(S/'plan.json')=='07200c024322f85d73cee81e2633b5898f1d872ecd4b47497fb451f2e58b5dfb'
for k,v in js(S/'plan.json')['inputs'].items():assert sha(S/k)==v
release=js(S/'release.json'); files=release['files'];pkg=js(S/'package.json')['files'];old=js(S/'package-2.json')['files']
assert {k for k in old.keys()|pkg.keys() if old.get(k)!=pkg.get(k)}=={'src/view.h','Raccoon City.exe'}
main,clean=map(Path,(release['main'],release['clean']))
assert main==R/'Game'and clean==R.parent/'Raccoon City'
assert set(files)<=set(pkg) and all(v==pkg[k] for k,v in files.items())
assert all('saves' not in Path(k).parts for k in pkg)
x='Raccoon City.exe';check=[['scope','verified','exe','hash']]
for name,base,src in (('clean',clean,files),('main',main,pkg)):
 assert [a.name for a in base.glob('*.exe')]==[x]
 if name=='clean':assert set(p.relative_to(base).as_posix() for p in base.rglob('*') if p.is_file())==set(src)
 for k,v in src.items():
  p=base/k;assert p.resolve().is_relative_to(base.resolve()) and sha(p)==v,k
 check.append([name,len(src),x,sha(base/x)])
print('verified',check,flush=True)
lines=[['id','command','code','rows','event','room','hp','scene','seed','end_hp','slot','trace_sha256','stage2_equal']]
events=[['case','tick','room','hp','event','page','scene','x','z','yaw','seed','inventory','slot']]
os.environ['TEMP']=os.environ['TMP']=str(W)
with tempfile.TemporaryDirectory(dir=W,prefix='rc-one-')as tmp:
 tmp=Path(tmp);app=tmp/'app'
 for k,v in files.items():
  assert (app/k).resolve().is_relative_to(app)
  (app/k).parent.mkdir(exist_ok=True,parents=True);shutil.copyfile(clean/k,app/k)
  assert sha(app/k)==v
 check.append(['isolated',len(files),x,sha(app/x)])
 save('composition.tsv',check)
 def launch(name,args,source,err=''):
  d=tmp/name;d.mkdir()
  p=subprocess.run([app/x,*args.split(),'--input',source,'--out',d],cwd=app,creationflags=subprocess.CREATE_NO_WINDOW,timeout=44)
  print(name,p.returncode,flush=True)
  cmd=args+' --input '+source.name
  if err:
   assert p.returncode==1 and read(d/'error.log').strip()==err and not (d/'trace.tsv').exists()
   lines.append([name,cmd,1,0,err]+['-']*8);return
  assert p.returncode==0
  trace=d/'trace.tsv';data=tb(trace);a=data[0];prev=W/'play'/name/'trace.tsv'
  assert not read(d/'movies.tsv').strip()
  lines.append([name,cmd,0,len(data),a['event'],a['room'],a['hp'],a['scene'],a['seed'],data[-1]['hp'],a['slot'],sha(trace),int(sha(prev)==sha(trace)) if prev.exists()else '-'])
  for i,r in enumerate(data):
   if i in (0,len(data)-1,13,17) or r['event'] in ('grab','break-free','test-restore','shot','defeated-30'):
    events.append([name,*[r[k]for k in events[0][1:]]])
  return data
 direct=F/'direct.txt';direct.write_text('3 -\n','ascii')
 for branch in ('AB','BA'):
  for intro in (False,True):
   a=launch(('intro' if intro else 'new')+branch,'--new '+branch+(' --intro' if intro else ''),direct)
   assert len(a)==4 and a[0]['room']=='10D' and a[0]['hp']=='200'and a[0]['scene']==str(int(intro))and a[0]['page']=='0'
 launch('invalid','--load AB 0',direct,'Invalid slot')
 launch('empty','--load BA 1',direct,'Save damaged or missing')
 hashes={}
 for branch in ('AB','BA'):
  slot=Path('saves')/branch/'01.sav';src=W/'play/windows'/slot
  digest=next(v['sha256']for v in tb(S/'curator/final/routes.tsv')if v['story']==branch and v['slot']=='1')
  assert sha(src)==digest;hashes[slot]=digest
  (app/slot).parent.mkdir(exist_ok=True,parents=True)
  shutil.copyfile(src,app/slot)
  a=launch('load'+branch,'--load '+branch+' 1',Q/'play'/('load'+branch+'.txt'))
  assert a[0]['event']=='load'and a[13]['page']=='1'and a[17]['page']=='0' and lines[-1][-1]==1
 for name in ('pair','escape','gun','end233','end234','finish','late'):
  data=launch(name,'--new AB'+('' if name=='pair' else ' --intro'),Q/'play'/(name+'.txt'))
  assert lines[-1][-1]==1,name
  if name=='pair':
   st=tb(tmp/name/'cerberus-state.tsv')
   hits=[r for r in tb(tmp/name/'cerberus-contact.tsv')if r['check']=='7']
   first,end=[next(i for i,r in enumerate(data)if r['event']==ev)for ev in ('grab','break-free')]
   assert {h['donor']for h in hits}=={'2','3'}
   sample=[['model','tick','before','after','grab','released','updates']]
   for h in hits:
    s=[v for v in st if v['actor']==h['actor']and first<=int(v['tick'])<=end]
    assert [int(r['tick'])for r in s]==list(range(first,end+1))and all(r['dogSteps']=='1'and r['heroBusy']=='2'for r in s)
    sample.append([h['donor'],h['tick'],h['hpBefore'],h['hpAfter'],first,end,len(s)])
   save('pair.tsv',sample)
 save('slots.tsv',[['test_slot','before','after']]+[[slot.as_posix(),h,sha(app/slot)]for slot,h in hashes.items()])
 assert all(sha(app/slot)==h for slot,h in hashes.items())
 save('runs.tsv',lines);save('events.tsv',events)
