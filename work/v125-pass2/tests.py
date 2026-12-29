from pathlib import Path
import subprocess as sp, json, os, sys,time
out=Path(__file__).parent/'tests'; out.mkdir(exist_ok=True)
root=Path.cwd()
re2=root/'.local/re2-5cbaac5a2d';re3=root/'.local/re3-6c2d39bc5e'
tests=[('handoff-before',root,'python -B tools/handoff.py check'),('re2',re2,'python -B -m tools.re2_spatial verify --offline --root spatial/RE2-DualShock-USA'),('tests2',re2,'python -B -m unittest discover -s tests/re2_spatial -v'),('import',re3,'python -B import_re3.py --check')]
for s in ('spatial','story','runtime'):tests.append((s,re3,f'python -B -m tools.re3_{s} verify --offline --root {s}/SLUS-00923'))
tests.extend([('audit',re3,'python -B -m tools.re3_audit.check'),('tests3',re3,'python -B -m unittest -bv'),('short',root,'node tools/replay.cjs'),('rules',root,'node work/v125/rules.cjs . '+str(out/'rules.tsv')),('full',root,'node tools/replay.cjs --full')])
results=[]
for name,wd,cmd in tests:
 if len(sys.argv)>1 and name not in sys.argv[1:]: continue
 t=time.time()
 with (out/(name+'.log')).open('wb') as log:
  k=sp.run(cmd.split(),cwd=wd,stdout=log,stderr=sp.STDOUT,env={**os.environ,"PYTHONUTF8":"1","PYTHONDONTWRITEBYTECODE":"1","GIT_OPTIONAL_LOCKS":"0"})
 print(name,k.returncode,round(time.time()-t,1),flush=True)
 results.append([name,str(wd.relative_to(root)),cmd.replace(str(out),'[output]'),k.returncode])
 (out/'run.json').write_text(json.dumps(results,indent=2))
