"""Additional live lock attempts and crossing after R104 stairs."""
import sys,tempfile,csv,json,concurrent.futures as cf
from pathlib import Path
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parents[2]/'v5/checks'))
from journeys import run,install,sha,need
from first_play import save
cases={'130':('10A',132,114),'134':('101',4506,115),'156':('103',148,None),
 '157':('106',342,None),'164':('106',414,128),'shops':('104',112,None)}
def live(game,out,story,case):
 room,pc,key=cases[case]
 with tempfile.TemporaryDirectory(dir=out)as tmp:
  tmp=Path(tmp);app=tmp/'game';install(game,app)
  tape=here/'locks'/(case+'.txt')
  t=run(app,tmp/'raw','--new',story,'--intro','--input',tape)
  indices=[i for i,r in enumerate(t) if r['room']==room and 'door-'+str(pc)+','in r['target'] and int(r['keys'])&1 and not int(t[i-1]['keys'])&1]
  need(indices,story,case,'attempt')
  when=indices[-1];a=t[when-1];b=t[when];end=t[-1]
  need(int(end['hp'])>0 and end['page']=='0',case,'alive')
  if case=='shops':
   events=[r['event']for r in t[when:]]
   need([e for e in events if e.startswith(('door-','enter-'))]==['door-112','enter-103','door-108','enter-104'],case,'route')
   need(end['room']=='104'and end['y']=='0',case,'landing')
  else:
   if key is not None:need(not any(s.startswith(str(key)+':')for s in a['inventory'].split(',')),case,'inventory')
   need(b['sfx']=='13' and case not in a['locks'].split(','),case,'locked',b['sfx'])
   need(all(r['room']==room and r['locks']==a['locks']and r['inventory']==a['inventory']and not r['event'].startswith(('door-','unlock-')) for r in t[when:]),case,'denied')
  fields='tick room cut x y z yaw keys target event sfx inventory locks'.split()
  save(out/(story+'-'+case+'.tsv'),fields,[[r[k]for k in fields]for r in t[when-2:]])
  return [story,case,room,pc,when,b['sfx'],end['room'],end['hp'],sha(tape),sha(tmp/'raw/trace.tsv')]
def main(game,out):
 out.mkdir(parents=True,exist_ok=False)
 (out/'identity.json').write_text(json.dumps({k:sha(game/k)for k in ('City.exe','Raccoon City.exe')}),encoding='utf-8')
 with cf.ThreadPoolExecutor(max_workers=3)as pool:
  jobs=[pool.submit(live,game,out,s,c)for s in ('AB','BA')for c in cases]
  result=[j.result()for j in jobs]
 save(out/'results.tsv','story case room pc tick cue end hp input_sha256 trace_sha256'.split(),result)
 print('Locks and shops',len(result))
if __name__=='__main__':main(*(Path(p).resolve()for p in sys.argv[1:]))
