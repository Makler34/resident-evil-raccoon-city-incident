"""Repeat in a new directory. No mutations to the test inputs, game or real saves."""
from pathlib import Path
import tempfile,sys,hashlib,subprocess as sp,shutil,csv,json
here=Path(__file__).parent.resolve()
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def read(p):return list(csv.DictReader(p.open('r',encoding='utf-8-sig'),delimiter='\t'))
def inventory(root):
 paths=[q for d in ['data','src','codecs','launcher']for q in (root/d).rglob('*')if q.is_file()]
 paths.append(root/'Raccoon City.exe')
 if (root/'City.exe').is_file():paths.append(root/'City.exe')
 return {p.relative_to(root).as_posix():sha(p)for p in sorted(paths)}
def save(p,v):
 with p.open('x',encoding='utf-8')as f:json.dump(v,f,ensure_ascii=False,indent=2)
def run(root,out):
 root=root.resolve(strict=True)
 out=out.resolve()
 if out==root or out.is_relative_to(root/'data')or out.is_relative_to(root/'saves'):raise ValueError('use a separate directory')
 out.mkdir(parents=True,exist_ok=False)
 before=inventory(root);save(out/'origin.json',before)
 program='City.exe' if 'City.exe' in before else 'Raccoon City.exe'
 print(program,before[program],flush=True)
 with tempfile.TemporaryDirectory(prefix='RC-Jill-')as scratch:
  w=Path(scratch)
  for n in ('probe.cpp','compile.cmd'):shutil.copyfile(here/n,w/n)
  # Compile from the measured source tree only. This is separate from the EXE check.
  if any(k in str(root)for k in '"%!\r\n'):raise ValueError('unexpected path')
  result=sp.run(['cmd.exe','/d','/c','compile.cmd',str(root),'run'],cwd=w,stdout=sp.PIPE,stderr=sp.STDOUT,creationflags=sp.CREATE_NO_WINDOW,timeout=240)
  log=result.stdout.decode('utf-8','replace').replace(str(w),'<test>').replace(str(root),'<game>')
  (out/'probe.log').write_text(log,encoding='utf-8')
  print('Compiler and run',result.returncode)
  if result.returncode:return result.returncode
  for f in (w/'run').glob('*.tsv'):shutil.copyfile(f,out/f.name)
 if before!=inventory(root):raise RuntimeError('source changed during measurement')
 passed={}
 for key,want in [('qa3-14',16),('qa-gun',12),('qa-visibility',4)]:
  r=read(out/(key+'.tsv'))
  checked=[i for i in r if i['outcome']!='TRIGGER']
  if len(checked)!=want:raise ValueError(key)
  passed[key]=[sum(i['outcome']=='MATCH'for i in checked),len(checked)]
 q=read(out/'economy.tsv');passed['capacity']=[sum(int(x['passed'])for x in q),len(q)]
 items=read(out/'interaction.tsv')
 allowed=[r for r in items if r['allowed']=='1']
 def verified(r):
  if not all(int(r[k])for k in ['pose','prompt','applied','persisted']):return False
  if int(r['personal']):return int(r['qty_delta'])==0 and int(r['applied_again'])==1
  if int(r['id'])==164:return int(r['qty_delta'])==0 and int(r['taken'])==1
  return int(r['stored'])and not int(r['full_bag'])and not int(r['applied_again'])and int(r['qty_delta'])==max(1,int(r['amount']))
 passed['pickup']=[sum(verified(x)for x in allowed),len(allowed)]
 denied=[r for r in items if r['allowed']=='0']
 passed['locked_items']=[sum(x['applied']=='0'and x['prompt']=='0'for x in denied),len(denied)]
 doors=[r for r in read(out/'doors.tsv')if r['result']=='pending']
 passed['direct_door_target']=[sum(int(r['entered'])for r in doors),len(doors)]
 e=read(out/'grounded.tsv')
 summed=lambda k:sum(int(r[k])for r in e)
 passed['body']=[summed('dyn_reject'),summed('dynamic')]
 passed['limits']=[summed('valid')-summed('unsafe'),summed('valid')]
 slopes=read(out/'slopes.tsv')
 passed['slope_limits']=[sum(int(z['invalid'])==0 for z in slopes),len(slopes)]
 print('Confirmed narrow checks only',passed)
 report={'exe':before[program],'source_probe_sha256':sha(here/'probe.cpp'),'checks':passed,'samples':len(items),'slopes':len(slopes),'traversed':sum(int(x['crossed'])for x in slopes),'origins_requiring_recheck':summed('source_inconsistent'),'not_converged':summed('not_converged'),'blocked_start':summed('blocked_origin'),'note':'Separate diagnostic world. Does not verify travel, complete content, camera accuracy or a full playthrough.'}
 save(out/'summary.json',report)
 return int(any(a!=b or b<1 for a,b in passed.values())or summed('not_converged')or len(q)!=16 or len(items)!=180 or len(e)!=54 or len(slopes)!=1080)
if __name__=='__main__':
 if len(sys.argv)!=3:raise SystemExit('run.py GAME NEW_OUTPUT')
 raise SystemExit(run(Path(sys.argv[1]),Path(sys.argv[2])))
