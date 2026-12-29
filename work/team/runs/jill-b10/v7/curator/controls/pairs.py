"""Replay the PS1 gate contexts in a disposable Windows diagnostic build."""
from pathlib import Path
import tempfile,hashlib,subprocess as sp,sys,shutil,csv
here=Path(__file__).parent.resolve()
def need(x,*args):
 if not x:raise ValueError(args)
def sha(f):
 with f.open('rb') as z:return hashlib.file_digest(z,'sha256').hexdigest()
def read(p):
 with p.open(encoding='utf-8-sig',newline='')as f:return list(csv.DictReader(f,delimiter='\t'))
def main(game,ref,out,photos=False):
 need(not out.is_relative_to(game),'separate folder')
 out.mkdir(parents=True,exist_ok=False)
 docs=[ref/f'wire-{n}.tsv'for n in ('pairs','enemies','steps')]
 states,actors,timeline=map(read,docs)
 digest=[(q.name,sha(q))for q in docs+[game/('City.exe' if (game/'City.exe').is_file() else 'Raccoon City.exe'),here/'pairs.cpp',Path(__file__)]]
 with (out/'identity.tsv').open('x',encoding='utf8',newline='')as f:csv.writer(f,delimiter='\t').writerows([('file','sha256'),*digest])
 contexts={};start={};groups=['natural','anchor','edge','edge66','unlit']
 with (out/'rooms.txt').open('x',encoding='ascii')as f:
  for tag in groups:
   a,b=[next(r for r in states if r['branch']==tag+'-'+op)for op in ('action','menu')]
   need({k:v for k,v in a.items()if k!='branch'}=={k:v for k,v in b.items() if k!='branch'},tag,'start')
   def get(q):return [tuple(int(r[k])for k in 'slot type x y z yaw hp'.split()) for r in actors if r['branch']==q['branch']and r['dt']=='0']
   e=get(a)
   need(e==get(b) and [r[0]for r in e]==list(range(8)),tag,'actor state')
   kit=[int(x) for pair in a['inventory'].split(',')for x in pair.split(':')]
   flags=[list(map(int,p.split('.')))for p in a['flags'].split(',')]
   need(len(kit)==16 and all(0<=q<15 or q==45 for q,j in flags)and all(0<=j<256 for q,j in flags))
   print(tag,*(int(a[k])for k in 'x y z yaw cut hp'.split()),*kit,len(flags),*(v for pair in flags for v in pair),len(e),file=f)
   for r in e:print(*r,file=f)
   contexts[tag]=a;start[tag]=e
 with tempfile.TemporaryDirectory(prefix='pair-',dir=out)as tmp:
  tmp=Path(tmp)
  for a,b in [(here/'compile.cmd','compile.cmd'),(here/'pairs.cpp','probe.cpp'),(out/'rooms.txt','rooms.txt')]:shutil.copyfile(a,tmp/b)
  need(not set(str(game))&set('"%!\n\r'))
  p=sp.run(['cmd.exe','/d','/c','compile.cmd',str(game),'run'],cwd=tmp,capture_output=True,timeout=240,creationflags=sp.CREATE_NO_WINDOW)
  if p.returncode:raise RuntimeError(p.returncode,(p.stdout+p.stderr).decode('utf8','replace')[-1000:])
  for q in (tmp/'run').glob('*'):
   if q.suffix=='.tsv' or (photos and q.suffix=='.bmp'):shutil.copyfile(q,out/q.name)
 data=read(out/'matched.tsv')
 seen=read(out/'enemies.tsv')
 need(len(data)==20 and len(seen)==40)
 for tag in groups:
  obs=[tuple(int(r[k])for k in 'slot type x y z yaw hp state'.split())for r in seen if r['setup']==tag]
  need(obs==[(*r[:-1],max(0,r[-1]),3 if r[-1]<0 else 1)for r in start[tag]],tag,'enemy mapping')
 failures=0
 with (out/'paired-results.tsv').open('x',encoding='utf8',newline='')as f:
  writer=csv.writer(f,delimiter='\t');writer.writerow('case story start paired_ps1 camera6_ps1 camera6_pc lit_ps1 lit_pc item_kept status'.split())
  for r in data:
   a=contexts[r['setup']];branch=r['setup']+'-'+('action' if r['path']=='0' else 'menu')
   tr=[s for s in timeline if s['branch']==branch]
   start_ok=all(r[k]==a[k] for k in 'x y z cut yaw hp'.split()) and r['inventory'].strip(',')==a['inventory']and r['F67']==a['F44.67'] and r['F66']==a['F44.66']
   lit=any(s['9.3']=='1'for s in tr);six=any(s['cut']=='6'for s in tr)
   match=(start_ok and len(tr)>200 and lit==(int(r['lit'])>=0)and six==(int(r['first6'])>=0)and r['item_left']=='1'and (not lit or r['entered']=='1'))
   failures+=int(not match)
   writer.writerow([branch,('AB','BA')[int(r['order'])],start_ok,a['state_sha256'],int(six),r['first6'],int(lit),r['lit'],r['item_left'],'MATCH' if match else 'REVIEW'])
 print('Same PS1 branch state including eight slots per case.',len(data)-failures,'of',len(data),'match trigger and retained item.')
 return int(failures!=0)
if __name__=='__main__':raise SystemExit(main(*[Path(p).resolve()for p in sys.argv[1:4]],'--photos'in sys.argv))
