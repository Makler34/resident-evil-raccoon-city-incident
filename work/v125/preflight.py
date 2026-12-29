from pathlib import Path as P
from concurrent.futures import ThreadPoolExecutor
import json, csv, hashlib, subprocess, time, sys, os, re
R=P(sys.argv[1]).resolve()
W=P(sys.argv[2]).resolve() if len(sys.argv)>2 else P(__file__).parent
assert W!=R/'work' and not W.is_relative_to(R/'source') and not W.is_relative_to(R/'atlas')
O=W/'v125'/'tests'
O.mkdir(exist_ok=True,parents=True)
A=R/'work/preflight/20261226-202826/logs'
def t(p):
 with open(p, encoding="utf-8-sig") as f:return list(csv.DictReader(f,delimiter='\t'))
pins={'re2':'5cbaac5a2d0038ab3b09050f3f9b1be71eb30207','re3':'b8fcbf42223139a34607d4966418710c49a24820'}
C={k:R/'.local'/(k+'-'+rev[:10]) for k,rev in pins.items()}
def check(g):
 files=[f for f in t(A/'files.tsv') if f['repo']==g]
 bad=[f['path'] for f in files if hashlib.sha256((C[g]/f['path']).read_bytes()).hexdigest()!=f['sha256']]
 assert not bad, bad
 return len(files)
def job(g):
 where=C.get(g,R)
 tasks=[]
 if g=="city":tasks=[('quick',['node','tools/replay.cjs']),('check-initial',[sys.executable,'-B','tools/handoff.py','check'])]
 elif g=='re2':
  tasks=[('verify','-m tools.re2_spatial verify --offline --root spatial/RE2-DualShock-USA'),('unittest','-m unittest discover -s tests/re2_spatial -v')]
 else:
  tasks=[('import','import_re3.py --check')]+[(a,'-m tools.re3_'+a+' verify --offline --root '+a+'/SLUS-00923') for a in 'spatial story runtime campaign review experiments behaviour encounters checks trials outcomes followup'.split()]+[('branches','tools/re3_branches.py'),('consequences','tools/re3_consequences.py'),('unittest','-m unittest -bv')]
 results=[]
 for name,args in tasks:
  if isinstance(args,str):args=[sys.executable,'-B',*args.split()]
  tm=time.time()
  run=subprocess.run(args,cwd=where,capture_output=True,env={**os.environ,'PYTHONUTF8':'1','PYTHONDONTWRITEBYTECODE':'1'})
  data=(run.stdout+b'\n'+run.stderr).decode('utf8','replace')
  data=data.replace(str(where),'.').replace(str(P.home()),'%USERPROFILE%')
  (O/(g+'-'+name+'.txt')).write_text(data,'utf8')
  desc=[g,name,' '.join(['python' if cmd==sys.executable else cmd for cmd in args]),run.returncode,round(time.time()-tm,2)]
  results.append(desc)
  print(desc,flush=True)
 return results
before={k:check(k) for k in C}
with ThreadPoolExecutor(3) as pool:out=list(pool.map(job,['city','re2','re3']))
assert before=={k:check(k) for k in C}
with (O/'runs.tsv').open('w',encoding='utf8',newline='') as f:
 w=csv.writer(f,delimiter='\t',lineterminator='\n')
 w.writerow(['group','test','command','exit','seconds'])
 w.writerows(sum(out,[]))
(O/'sources.json').write_text(json.dumps({'pinned':pins,'files':before,'verified_against':'work/preflight/20261226-202826/logs/files.tsv'},indent=2),'utf8')
assert all(d[3]==0 for d in sum(out,[]))
