"""Replay paired motions and game over from disposable typewriter saves."""
from pathlib import Path
import tempfile,sys,json,concurrent.futures as cf
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parents[2]/'v5/checks'))
from journeys import run,install,sha,need,contents
from first_play import save,keys,tape
# Story, pose family key, side, enemy slot. No tick or actor state is set.
cases={'103-held':('BA',30,3,6),'104-death':('AB',30,3,0),'105-frames':('AB',31,0,2),'108-angle6-frames':('AB',29,6,6)}
def prove(game,out,name):
 story,model,side,slot=cases[name]
 with tempfile.TemporaryDirectory(dir=out)as tmp:
  tmp=Path(tmp);app=tmp/'G';install(game,app)
  d=out/name;d.mkdir()
  p=here/'grip'/(name+'.txt')
  first=tape(d/'start.txt',keys(here/'inputs/chapter.txt')[:4410])
  intro=run(app,tmp/'opening','--new',story,'--intro','--input',d/'start.txt')
  need(intro[-1]['event']=='save-1',name,'start')
  original=contents(app/'saves'/story)
  t=run(app,tmp/'data','--load',story,'1','--input',p)
  need(original==contents(app/'saves'/story),name,'save protection')
  room=name[:3]
  j=next(i for i,row in enumerate(t) if row['event']=='grab' and row['room']==room)
  r=t[j:]
  save(d/'poses.tsv','tick room cut x y z yaw hp pose cast actor_state event page'.split(),[[x[k]for k in 'tick room cut x y z yaw hp pose cast actor_state event page'.split()]for x in r if x['event']or int(x['tick'])<=j+104])
  for f in (tmp/'data').glob('*.bmp'):
   if f.stem[1:].isdigit()and j<=int(f.stem[1:])<=j+52:(d/f.name).write_bytes(f.read_bytes())
  need(r[0]['pose']==f'3:{model}:{side}:0'and f'{slot}:2:{model}:{15 if side==6 else 12}:0'in r[0]['cast'].split(','),'pair',name)
  times=[10,40,70]if side==6 else [20,58]
  damage=5 if side==6 else 30
  for i,tick in enumerate(times,1):
   need(r[tick]['event']==f'damage-{damage}'and int(r[tick]['hp'])==int(r[0]['hp'])-i*damage,name,tick)
  need(len(set(x['pose']for x in r[:18]))>4,name,'pose')
  ev=[x['event']for x in r]
  need(ev.index('break-free')<ev.index('game-over') and r[-1]['page']=='11'and r[-1]['hp']=='0',name,'release/death')
  if side!=6:
   z=next(i for i,x in enumerate(r)if x['hp']=='0')
   need(r[z]['page']=='0'and 'break-free'in ev[z:] and 'grab'in ev[z:],name,'grace')
  return [name,story,model,slot,side,j,damage,j+ev.index('break-free'),j+ev.index('game-over'),sha(p),sha(tmp/'data/trace.tsv')]
def main(game,out):
 out.mkdir(parents=True,exist_ok=False)
 (out/'identity.json').write_text(json.dumps({k:sha(game/k)for k in ('City.exe','Raccoon City.exe')}),encoding='utf-8')
 with cf.ThreadPoolExecutor(max_workers=2)as pool:rs=list(pool.map(lambda name:prove(game,out,name),cases))
 save(out/'results.tsv','case story model slot side grab damage release death input trace'.split(),rs)
 print('Contacts',len(rs))
if __name__=='__main__':main(*(Path(p).resolve()for p in sys.argv[1:]))
