"""Verify the document persists, the player does not consume it and saves preserve the route."""
from pathlib import Path
import tempfile,sys,csv,json,itertools,shutil,concurrent.futures as cf
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parents[1]/'v5/checks'))
from journeys import run,install,sha,need,contents,compare,ROOMS
from first_play import save,keys
def write(p,seq,marks):
 with p.open('x',encoding='ascii')as f:
  s=0
  for i,key in enumerate(seq,1):
   if i in marks or i==len(seq)or seq[i]!=key:
    print(i-s,key,*([marks[i]]if i in marks else []),file=f);s=i
 return p
def ui():
 return ['-']*7+['M','-','ENTER']+['-']*12+['PGUP']+['-']*11+['D']*4+['-','F','-','M']+['-']*3
def clips(tick):
 return {tick+i:k for i,k in [(9,'desk'),(21,'scale'),(38,'pan'),(41,'back')]}
def main(game,out):
 out.mkdir(parents=True,exist_ok=False)
 path=here/'inputs/map-chapter.txt'
 seq=keys(path)
 need(seq[8583]=='ENTER'and seq[8585]=='M','map control')
 (out/'identity.json').write_text(json.dumps({k:sha(game/k)for k in ('City.exe','Raccoon City.exe')}|{'input':sha(path)},indent=2),encoding='utf-8')
 def play(story):
  with tempfile.TemporaryDirectory(dir=out)as tt:
   tmp=Path(tt);app=tmp/'game';install(game,app)
   data=out/story;data.mkdir()
   # Store both overview scales, the same view at the second machine
   # before and after restoring, plus the end of B10.
   script=write(data/'live.txt',seq[:14024]+ui()+seq[14024:]+ui(),{8452:'reach',8491:'ledge',8584:'notice',8585:'area',8750:'top',8928:'ground',**clips(14024),len(seq)+len(ui())+9:'hall'})
   t=run(app,tmp/'live','--new',story,'--intro','--input',script)
   need([k for k,_ in itertools.groupby(r['room']for r in t)]==ROOMS,story,'route')
   need(t[-1]['page']=='0'and int(t[-1]['hp'])>0,story,'end')
   events=[r['event']for r in t];a=events.index('inspect-1034');b=events.index('map-164')
   need(t[a]['room']=='106'and t[a]['y']=='-3600'and t[b]['inventory']==t[a]['inventory'],'map location',story)
   need(t[b-1]['page']=='5'and events.count('read-map')==events.count('map-164')==1,story,'pages')
   need(t[a]['town_map']=='0' and t[b]['town_map']=='1',story,'personal')
   need('7.249'in t[b]['flags'].split(',') and '7.249'not in t[a]['flags'].split(','),story,'flag')
   i=events.index('save-2')
   need(i==14024 and events.count('save-3')==1 and t[i]['room']=='10C',story,'slots',i)
   need(len(contents(app/'saves'/story))==3,'all slots')
   newer=tmp/'resume';install(game,newer)
   slots=newer/'saves'/story;slots.mkdir(parents=True)
   shutil.copyfile(app/'saves'/story/'02.sav',slots/'02.sav')
   origin=contents(slots)
   tape=write(data/'after-slot.txt',ui(),clips(0))
   z=run(newer,tmp/'reload','--load',story,'2','--input',tape)
   compare(t[i:i+len(z)],z,story+' map comparison')
   need(origin==contents(slots) and z[0]['town_map']=='1' and '7.249'in z[0]['flags'].split(',')and len(z)==len(ui())+1,'slot')
   need(z[-1]['page']=='0'and all(z[k]['page']=='5'for k in clips(0)),'control')
   # Read the same notice a second time without granting a second map.
   second=write(data/'again.txt',seq[:b]+['-']*16+['E']+['-']*32+['ENTER','-','M']+['-']*9,{b+50:'second'})
   y=run(newer,tmp/'again','--new',story,'--intro','--input',second)
   need([u['event']for u in y].count('read-map')==2 and y[-1]['page']=='0'and y[-1]['inventory']==t[b]['inventory'],story,'repeat')
   for stage,rows in [('live',t),('reload',z),('again',y)]:
    folder=tmp/stage
    save(data/(stage+'.tsv'),'tick room cut x y z yaw keys page event inventory flags town_map'.split(),[[r[k]for k in 'tick room cut x y z yaw keys page event inventory flags town_map'.split()]for r in rows if r['event'] or r['page']=='5' or r is rows[-1]])
    for p in folder.glob('*.bmp'):shutil.copyfile(p,data/(stage+'-'+p.name))
   pairs=[]
   for name in clips(0).values():
    pairs.append([story,name,sha(data/('live-'+name+'.bmp')),sha(data/('reload-'+name+'.bmp'))])
   print(story,'R106 read twice, slot 2 restored, B10',len(t)-1,flush=True)
   need(all(i==j for _,_,i,j in pairs)and len({r[2]for r in pairs})>=3,'views after restore',pairs)
   return pairs
 with cf.ThreadPoolExecutor(max_workers=2)as pool:res=list(pool.map(play,['AB','BA']))
 save(out/'frames.tsv','story view live restored'.split(),sum(res,[]))
if __name__=='__main__':main(*(Path(p).resolve()for p in sys.argv[1:]))
