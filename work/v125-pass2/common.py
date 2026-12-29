from pathlib import Path
import collections,csv,sys,os,re,hashlib,json,math,struct,itertools
from collections import Counter,defaultdict
csv.field_size_limit(50000000)
def txt(p):return Path(p).read_text('utf-8-sig')
def j(p):return json.loads(Path(p).read_bytes())
def rows(p):return list(csv.DictReader(open(p,encoding='utf-8-sig',newline=''),delimiter='\t'))
W=Path('work'); V=W/'v125'; U=W/'engine-review'; A=Path('source'); R2=Path('.local/re2-5cbaac5a2d');R3=Path('.local/re3-6c2d39bc5e');D=R3/'decomp/audit/SLUS-00923'

import subprocess
Q=Path(__file__).resolve().parent
assert __debug__ and (A/'edges.tsv').is_file(), 'Run with python -B from Raccoon-City'
SN=Q/'before'
def sha(b):return hashlib.sha256(b).hexdigest()
def tab(filename,data):
    data=list(data)
    if not data:raise ValueError(filename)
    with (Q/filename).open('w',encoding='utf-8',newline='') as f:
        d=csv.DictWriter(f,fieldnames=data[0].keys(),delimiter='\t',lineterminator='\n')
        d.writeheader()
        d.writerows(data)
def J(x):return json.dumps(x,ensure_ascii=False,sort_keys=True,separators=(',',':'))
def out(name):return rows(Q/(name+'.tsv'))
def v(name):return rows(V/(name+'.tsv'))
def join(xs):return ','.join(map(str,xs))
def bucket(items,key):
    result=defaultdict(list)
    for r in items:result[key(r)].append(r)
    return result
def idx(items,key):return {r[key]:r for r in items}
def z(x,n=185):return str(x)[:n]
pins={'2':'5cbaac5a2d0038ab3b09050f3f9b1be71eb30207','3':'6c2d39bc5ec8fb4a9168f0bbe3b31e3e3dbd1f20'}
def git(p,*args):
    return subprocess.check_output(['git','--no-optional-locks','-c','safe.directory='+p.resolve().as_posix(),'-C',str(p),*args],text=True).strip()
def sources():
    for g,p in [('2',R2),('3',R3)]:
        assert git(p,'rev-parse','HEAD')==pins[g]
        assert not git(p,'status','--porcelain','--untracked-files=no')
        if g=='3':
            assert git(p,'rev-parse','HEAD:third_party/bio3_re')==git(p,'rev-parse','646b2b3f15aeb61b636c431f56843c31c127142e^{tree}')
            print('RE3 diff from previous snapshot:',git(p,'diff','--shortstat','b8fcbf42223139a34607d4966418710c49a24820','HEAD','--','spatial','story','runtime','campaign','experiments') or 'identical')
base=['mapping.tsv','links.tsv','evidence.tsv','PROGRESS.md']
def snapshot():
    SN.mkdir(exist_ok=True)
    for file in base:
        path=SN/file
        if not path.exists():
            with path.open('xb') as f:f.write((W/file).read_bytes())
res=v('associations')
dirs=v('directions')
dr=v('doors')
rs=v('resources')
S=R2/'spatial/RE2-DualShock-USA'
ass={(q['game'][-1],q['atlas_id']):q for q in res}
def before():
    m,L,ev=[rows(SN/file) for file in base[:3]]
    op=[x['atlas_id']for x in m if x['mapping']!='verified']
    assert (len(m),len(L),len(ev),len(op))==(228,267,6631,136)
    return m,L,ev,op
