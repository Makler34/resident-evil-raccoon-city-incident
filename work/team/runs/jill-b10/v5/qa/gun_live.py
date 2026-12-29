"""SLUS-00923 Hard R10D. Обычные #AB+intro, реплики кнопок, без внешнего игрового кода.
run GAME NEW_DIRECTORY CITY_SHA256 [waiting] запускает. audit NEW_DIRECTORY MAIN_PATH [LONG_PATH] только читает.
Результат 1 при любом несовпадении сравниваемой последовательности. Полный обзор кадров обязателен.
"""
from trial import *
def verify_refs():
 for name,frozen in [('ps1.tsv','dbe14ee5c795a271e7049aeb6471a73eefb87ee18a8ecb1b76e5ae3c94a03d94'),('ps1-keys.tsv','87b3ee39f2903b053ac3727a460e3e7de0b964a2776247080e5171386e905997')]:
  if sha(P/'refs'/name)!=frozen:raise ValueError(name)
def seqs(start):
 verify_refs()
 for kind in ('six','long'):
  cmds=['-']*start
  for r in read(P/'refs/ps1-keys.tsv'):
   if r['path']!=kind:continue
   n=int(r['duration'])
   assert n%2==0
   cmds+=[{'R1':'Q','R1 cross':'Q+E','':'-'}[r['input']]]*(n//2)
  if kind=='six':
   # Additional observation time after the last source sample.
   cmds+=['-']*99
   for name,count in [('observe',0),('one',1),('six',6)]:
    started=0;seq=[]
    for c in cmds:
     if c=='Q+E':
      started+=1
      if started>count:c='Q'
     seq.append(c)
    points={start-1,start,*range(start+1,start+45,2),start+174}
    if name=='six':points|=set(range(start+1,start+166))
    yield name,seq,points
  else:
   yield kind,cmds,set(range(start-1,len(cmds)+1,4))|{i+2 for i,c in enumerate(cmds) if c=='Q+E'}
def cell(row):
 hp={s.split(':')[0]:s.split(':')[1] for s in row['enemies'].strip(',').split(',') if s}
 pose={s.split(':')[0]:s.split(':',1)[1] for s in row['cast'].strip(',').split(',') if s}
 return [row['yaw'],row['hp'],row['inventory'].split(',')[0].split(':')[1],row['pose'],hp.get('0','-'),pose.get('0','-'),hp.get('1','-'),pose.get('1','-')]
def audit(d,main,lng=None):
 verify_refs()
 output=Path(d);output.mkdir()
 main=Path(main)
 lng=Path(lng or main)
 assert read_digest(main)==read_digest(lng)
 paths={k:(lng if k=='long' else main)/k for k in ('observe','one','six','long')}
 prefixes={};meta0={};logs={}
 for n,folder in paths.items():
  trace=folder/'trace.tsv'
  source=folder/'input.txt'
  result=json.loads((folder/'result.json').read_text('utf8'))
  assert result['trace.tsv']==sha(trace) and result['tape']==sha(source)
  cmds=expanded(source)[0];tr=read(trace)
  idx=cmds.index('Q')
  assert dict((k,s) for k,s,_ in seqs(idx))[n]==cmds,(n,idx)
  meta0[n]={'start':idx,'trace':sha(trace),'keys':sha(source)}
  prefixes[n]=hashlib.sha256(bytes([10]).join(trace.read_bytes().splitlines()[:idx+2])).hexdigest()
  logs[n]=tr
 if len(set(prefixes.values()))!=1:raise ValueError('Different starting traces')
 start=meta0['six']['start']
 h=logs['six'][start]
 if (h['room'],h['cut'],h['scene'],h['hp'],h['mode'])!=('10D','0','0','200','0'):raise ValueError('Unmatched start')
 if logs['six'][start-1]['scene']!='0' or logs['six'][start-2]['scene']=='0':raise ValueError('Unmatched release time')
 keys=('angle','hp','ammo','pose','hp0','pose0','hp1','pose1')
 rows=[['path','tickPS1','tickWin',*[f'{k}_{system}' for k in keys for system in ('ps1','pc')],'different']]
 counts={};first={};shots={}
 for r in read(P/'refs/ps1.tsv'):
  t=int(r['tick']);case=r['path']
  i=start+(t-4760)//2
  actual=cell(logs[case][i]);ref=[r[k] for k in keys]
  ds=[k for k,x,y in zip(keys,ref,actual) if x!=y]
  for k in ds:
   k=case+'-'+k
   counts[k]=counts.get(k,0)+1
   first.setdefault(k,[t,i])
  if t in range(4802,5043 if case=='six' else 5475,48):
   shots[f'{case}-{t}']={k:[a,b] for k,a,b in zip(keys,ref,actual) if a!=b and k in ('hp0','hp1','ammo')}
  rows.append([case,t,i,*itertools.chain.from_iterable(zip(ref,actual)),','.join(ds)])
 controls={'observe':15,'one':14,'six':9,'long':0}
 ammo={k:cell(logs[k][start+(357 if k=='long' else 141)])[2] for k in controls}
 tsv(output/'compare.tsv',rows)
 failed=bool(counts) or any(int(ammo[k])!=v for k,v in controls.items())
 ids=read_digest(main)
 report=dict(exe=ids['City.exe' if 'City.exe' in ids else 'Raccoon City.exe'],records=len(rows)-1,origin=meta0,prefix=prefixes['six'],ammo=ammo,shotDifferences={k:v for k,v in shots.items() if v},differenceCounts=counts,firstPS1Windows=first,result='DIFFERENT' if failed else 'MATCH')
 write(output/'stats.json',report)
 print(report['result'],report['exe'][:8],ammo,report['shotDifferences'])
 return int(failed)
def read_digest(folder):return json.loads((folder/'frozen.json').read_text('utf8'))
def run(src,dest,exe,waiting='561'):
 verify_refs()
 t=Trial(src,dest,exe)
 for item in seqs(int(waiting)):t.run(item)
 assert meta(t.src)==t.ids
 return audit(t.base/'audit',t.base)
if __name__=='__main__':raise SystemExit({'audit':audit,'run':run}[sys.argv[1]](*sys.argv[2:]))

