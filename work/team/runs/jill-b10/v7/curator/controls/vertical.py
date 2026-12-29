"""RC04, additional vertical movement checks. Regular input, no state injection."""
import sys,json,csv,tempfile,itertools,concurrent.futures as cf
from pathlib import Path
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parents[2]/'v5/checks'))
from journeys import run,install,sha,need
from first_play import save
# Ordered heights in the same room. In RE3 a floor is 1800 units.
runs={'101_6':(3730,[1,2,1]),'102_5':(5220,[2,0,2]),'103_23':(5521,[0,1,0]),
 '104_10_12':(7550,[2,1,0,1,2]),'104_11':(7745,[2,0,2]),
 '106_12':(8200,[1,0,1]),'106_27':(8375,[1,2,1]),'106_28':(8270,[1,2,1]),'106_29':(8250,[1,2,1])}
def sample(frame):return [frame[k]for k in 'tick room cut x y z yaw hp keys mode pose page event'.split()]
def walk(game,out,tape,story):
 tag=tape.stem;name=story+'-'+tag;tag=tag.removeprefix('hold_')
 with tempfile.TemporaryDirectory(dir=out)as tmp:
  tmp=Path(tmp);app=tmp/'game';install(game,app)
  trace=run(app,tmp/'raw','--new',story,'--intro','--input',tape)
  key=tag.split('edge')[0]
  start=runs[key][0]if key in runs else {'return':741,'alley':741,'warehouse':3658,'crate':8300,'crate_hold':8300,'map':8300}.get(key,12260)
  start+={'101_6': 0, '101_6edge81': 0, '102_5': 73, '103_23': 73, '103_23edge81': 73, '104_10_12': 107, '104_11': 107, '106_12': 107, '106_12edge81': 107, '106_27': 107, '106_28': 107, '106_29': 107, 'alley': 0, 'crate': 107, 'crate_hold': 107, 'east': 142, 'hold_east': 142, 'hold_north': 142, 'hold_south': 142, 'hold_west': 142, 'map': 107, 'miss': 142, 'north': 142, 'return': 0, 'south': 142, 'warehouse': 0, 'west': 142}[tape.stem]
  seq=trace[start:]
  log=sha(tmp/'raw/trace.tsv')
  save(out/(name+'.tsv'),'tick room cut x y z yaw hp keys mode pose page event'.split(),[sample(r)for r in seq])
  events=[r['event']for r in seq]
  cuts=','.join(x for x,_ in itertools.groupby(r['cut'] for r in seq))
  last=seq[-1]
  why='';metrics=[]
  def ev(event):
   need(events.count(event)==1,name,event,events.count(event))
   return seq[events.index(event)]
  def levels(q,heights):
   pos=0
   for j,h in enumerate(heights):
    idx=next((i for i in range(pos,len(q))if int(q[i]['y'])==h*-1800),None)
    need(idx is not None,'missing height',h,[(r['tick'],r['y'])for r in q[::50]])
    if j:
     rows=q[pos-1:idx+1]
     diffs=[abs(int(x['y'])-int(y['y']))for x,y in zip(rows,rows[1:])]
     need(sum(d!=0 for d in diffs)>5 and max(diffs)<500,'step',max(diffs),h)
     need(any(int(row['keys'])&384 for row in rows),'no control')
     need(any(row['mode'] in ('10','14','15') for row in rows),'no stair motion')
     metrics.append('dy<='+str(max(diffs)))
    metrics.append(q[idx]['tick']+'@'+q[idx]['y'])
    pos=idx+1
  try:
   need(len(seq)>2 and int(last['hp'])>0,'alive')
   if key in runs:
    need(all(r['room']==key[:3]and r['page']=='0'for r in seq),'left room')
    levels(seq,runs[key][1])
    if key=='104_10_12':
     need(int(ev('grab')['tick'])<int(ev('break-free')['tick'])<int(last['tick']),'contact')
   elif key=='warehouse':
    need('read-484'in events and 'climb'not in events and all(r['room']=='101'and r['y']=='-1800'for r in seq),'truck F3.9=0',list(filter(None,events)))
   elif key=='miss':need('climb'not in events and all(r['room']=='108'and r['y']=='0'for r in seq),'early press')
   else:
    room='10D'if key in ('return','alley')else '106'if key in ('map','crate','crate_hold')else '108'
    need(all(r['room']==room for r in seq),'room')
    a=ev('climb');b=ev('on-container')
    need(int(a['tick'])<int(b['tick'])and int(b['y'])==int(a['y'])-1800 and int(a['keys'])&1,'up')
    if key=='north':
     need('descend'not in events and all(r['y']=='-1800'for r in seq[events.index('on-container'):]),'closed side')
     need(any(int(r['keys'])&1 and 700<=int(r['yaw'])<=1400 for r in seq[events.index('on-container'):]),'north facing')
    elif key=='crate_hold':need('descend'not in events and last['y']=='-3600','held')
    else:
     down=ev('descend')
     end=ev('scene-0-5556'if key=='alley'else 'landed')
     need(int(b['tick'])<int(down['tick'])<int(end['tick'])and end['y']==a['y'],'down')
     if key=='return':need(int(end['x'])>int(down['x'])+500 and 'scene-0-5556'not in events,'R10D return')
     if key!='alley':
      need(last['page']=='0'and (end['x'],end['z'])!=(last['x'],last['z']),'control after landing')
     if key in ('east','south','west'):
      axis,sign={'east':('x',1),'south':('z',1),'west':('x',-1)}[key]
      need((int(end[axis])-int(down[axis]))*sign>500,'side')
     if key=='map':
      see=ev('inspect-1034');opened=ev('map-164')
      need(int(b['tick'])<int(see['tick'])<int(opened['tick'])<int(down['tick']),'read')
      need(see['inventory']==opened['inventory']==last['inventory'],'map inventory')
      flight=seq[events.index('map-164'):events.index('descend')]
      levels(flight,[2,5,2])
      need({'11','12'}<={r['cut']for r in flight},'camera')
  except (AssertionError,ValueError,KeyError,StopIteration)as e:why=str(e)[:380]or type(e).__name__
  return [name,int(not why),start,last['tick'],last['room'],last['hp'],cuts,' '.join(metrics),' '.join(filter(None,events)),why,sha(tape),log]
def main(game,out):
 out.mkdir(parents=True,exist_ok=False)
 identity={k:sha(game/k)for k in ('City.exe','Raccoon City.exe','data/rooms.pack','data/action.pack')}
 (out/'identity.json').write_text(json.dumps(identity,indent=2),encoding='utf-8')
 tests=sorted((here/'steps').glob('*.txt'))
 need(set(runs)|set('map warehouse alley north south east west return crate miss crate_hold hold_south hold_north hold_east hold_west'.split())<={t.stem for t in tests},'missing tests')
 with cf.ThreadPoolExecutor(max_workers=3)as pool:
  jobs=[pool.submit(walk,game,out,t,st)for st in ['AB','BA']for t in tests]
  results=[job.result()for job in jobs]
 save(out/'results.tsv','case pass start end room hp cameras check events issue tape_sha256 trace_sha256'.split(),results)
 need(all(sha(game/k)==v for k,v in identity.items()),'build changed')
 for r in results:
  if not r[1]:print(r[0],r[9][:180])
 print('Vertical checks',sum(r[1] for r in results),'of',len(results))
 return int(any(not row[1]for row in results))
if __name__=='__main__':sys.exit(main(*(Path(k).resolve()for k in sys.argv[1:])))
