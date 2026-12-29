"""Independent inventory tests. No game save or executable is written.
Run with Python 3.11, Windows + VS2022. Arguments: frozen Game folder, new report folder.
Reads the reference data produced by inspect_items.py. Never reads the runtime recipe table.
"""
from pathlib import Path
import collections,csv,hashlib,itertools,json,subprocess,sys,tempfile
base=Path(__file__).resolve().parent
def read(name):
 with (base/(name+'.tsv')).open('r',encoding='utf-8-sig',newline='') as f:return list(csv.DictReader(f,delimiter='\t'))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def get(r,fields):return tuple(int(r[k])for k in fields.split())
def rules():
 for game,name in ((3,'re3-mix'),(2,'re2-city')):
  for i,r in enumerate(read(name)):
   if r.get('shared')=='1':continue
   yield f'{game}/{i}',get(r,'kind first second result amount_or_old_ammo')
table=dict(rules())
maxima={int(r['id']):int(r['max'])for r in read('re3-items')}
maxima.update({int(r['city']):int(r['max'])for r in read('re2-items') if int(r['city'])>=256})
guns=set(range(1,21))|set(range(257,276))
skill=dict(get(r,'ammo skill') for r in read('re3-skill'))
rates=read('re3-rates')
def inputs():
 # All approved pairs including alternatives, with the other 6 cells occupied.
 for label,(k,a,b,out,count) in table.items():
  values=[(1,1)]
  enhanced=out in (30,31) and k==2
  exps=[0]
  group=3 if k==5 else skill[out] if k==2 else 0
  if k==0:
   max_a=maxima[a];max_b=maxima[b]
   values=[(max_a-1,1),(max_a-1,max_b),(max_a,max_b),(1,1)]
   if a in guns:values.extend([(0,max_b),(0,1)])
  if k in (3,4):values=[(n,m)for n in (0,1,maxima[a])for m in (1,maxima[b])]
  if k in (2,5):
   exps=[7,10,11,20,21,249]if enhanced else [0,2,3,5,6,7,10,11,20,21,249]
   values=[(n,1) for n in ((1,250)if k==2 else (1,2,5,6,7,250))]
  for (n,m),rev,xp in itertools.product(dict.fromkeys(values),range(2),exps):
   eq=1 if a in guns else -1
   args=(a,n,b,m,rev,int(enhanced),0,xp,group,eq,0)
   yield label,k,args,expected(k,out,count,*args)
  if k==2 and not enhanced and group in (0,1):
   for rev in range(2):
    args=(a,250,b,1,rev,1,0,6,group,-1,0)
    yield label,k,args,expected(k,out,count,*args)
 allowed={tuple(sorted((a,b)))for k,a,b,out,n in table.values()}
 for a,b in itertools.product(maxima,repeat=2):
  if tuple(sorted((a,b))) not in allowed:
   yield 'reject',-1,(a,int(a!=0),b,int(b!=0),0,0,0,0,0,-1,0),(0,a,int(a!=0),0,b,int(b!=0),0,-1,1,0,0,0,0)
 for a in maxima:
  yield 'self',-1,(a,int(a!=0),0,0,0,0,0,0,0,-1,1),(0,a,int(a!=0),0,0,0,0,-1,1,0,0,0,0)
def expected(k,out,count,a,n,b,m,rev,adv,twice,xp,group,equip,move):
 # status.c St_mix_decide, St_mix_result. Physical slots 1 and 5, prior to St_item_sort.
 exp=[0]*4;exp[group]=xp
 A=(a,n,0);B=(b,m,0);ok=1;blank=(0,0,0)
 if k==0 or k==3:
  swap=a==b and not rev
  target,src=(B,A) if swap else (A,B)
  take=min(maxima[target[0]]-target[1],src[1])
  if take<=0 or (k==3 and target[1]>0):ok=0
  else:
   dest=(out or target[0],target[1]+take,0)
   left=blank if take==src[1] else (src[0],src[1]-take,0)
   A,B=(left,dest)if swap else(dest,left)
 elif k==1:
  A,B=(blank,(out,count,0)) if a==b and not rev else ((out,count,0),blank)
 elif k==4:
  A,B=(out,m,0),((count,n,0)if n else blank)
 elif k==6:
  A,B=(20 if a==12 else a,n,1),blank
 elif k in (2,5):
  rate=next(r for r in rates if int(r['skill'])==group and xp<=int(r['max_inclusive']))
  bonus=int(rate['enhanced_rate'if out in (30,31)else'rate'])
  made=(count+(count*bonus+5*(k==2))//10)*(2 if twice else 1)
  used=1 if k==2 else min(6,n)
  if k==5:made=made*used//6
  A,B=((a,n-used,0)if n>used else blank),(out,made,0)
  if n==used and rev:A,B=B,A
  exp[group]+=1
 else:raise ValueError(k)
 return (ok,*A,*B,equip,1,*exp)
def check(app,game,out):
 cases=list(inputs())
 request=''.join(' '.join(map(str,(i,*args)))+'\n' for i,(_,_,args,_) in enumerate(cases))
 run=subprocess.run([str(app)],input=request,encoding='ascii',stdout=subprocess.PIPE,check=True)
 actual=run.stdout.splitlines();assert len(actual)==len(cases)
 summary=collections.Counter();errors=[];totals=collections.Counter();byrule=collections.Counter()
 for i,((label,k,args,ref),line)in enumerate(zip(cases,actual)):
  j,*a=map(int,line.split());assert i==j
  key=label if k==-1 else label[:1]+'/'+str(k);totals[key]+=1;byrule[label]+=1
  if tuple(a)!=ref:
   summary[key]+=1;errors.append([i,label,k,*(' '.join(map(str,z))for z in(args,ref,a))])
 assert not set(table).difference(byrule)
 out.mkdir(parents=True,exist_ok=False)
 with (out/'results.tsv').open('w',newline='',encoding='utf-8')as f:
  w=csv.writer(f,delimiter='\t',lineterminator='\n');w.writerow(['case','rule','type','input','expected','actual']);w.writerows(errors)
 record={'tests':len(cases),'mismatch':len(errors),'rows':len(table),'cases':dict(totals),'failed':dict(summary),
 'executable':sha(game/('City.exe' if (game/'City.exe').is_file() else 'Raccoon City.exe')),'world':sha(game/'src/world.h'),'observer':sha(app),'script':sha(Path(__file__)),
 'query':hashlib.sha256(request.encode()).hexdigest(),'actual':hashlib.sha256(run.stdout.encode()).hexdigest()}
 (out/'counts.json').write_text(json.dumps(record,indent=2)+'\n',encoding='utf8')
 print(len(cases),len(table),len(errors),dict(summary),flush=True)
 for err in errors[:4]:print(err)
 return int(bool(errors))
if __name__=='__main__':
 root=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve()
 with tempfile.TemporaryDirectory(prefix='RC05-combine-')as tmp:
  subprocess.run([base/'build_check.cmd',root/'src'],cwd=tmp,check=True)
  sys.exit(check(Path(tmp)/'mixcheck.exe',root,out))
