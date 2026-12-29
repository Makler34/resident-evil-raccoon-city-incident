"""Replay both stories with ordinary inputs and six saves. The optional fourth
argument is an intact build 07 containing the archived v3/blast/three-machines tape.
No save or setting is ever read from the installation."""
from pathlib import Path
import csv, subprocess as sp, itertools, tempfile, shutil, hashlib, sys, json
from concurrent.futures import ThreadPoolExecutor

ROOMS='10D 101 100 101 102 103 104 103 104 106 105 107 105 108 109 10C 109 10A 110 200'.split()
KEYS='room cut x y z yaw hp flags ribbons inventory enemies theme slot locks actor_state'.split()
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def need(ok,*why):
 if not ok:raise AssertionError(why)
def program(game):
 return 'City.exe' if (game/'City.exe').is_file() else 'Raccoon City.exe'
def install(game,app):
 app.mkdir()
 for k in ('data','codecs'):shutil.copytree(game/k,app/k)
 for k in dict.fromkeys((program(game),'Raccoon City.exe')):
  shutil.copyfile(game/k,app/k)
  need(sha(game/k)==sha(app/k),k)
def run(app,folder,*args):
 sp.run([app/program(app),*args,'--out',folder],cwd=app,creationflags=sp.CREATE_NO_WINDOW,check=True,timeout=240)
 with (folder/'trace.tsv').open(encoding='utf-8-sig',newline='')as f:return list(csv.DictReader(f,delimiter='\t'))
def compare(pre,post,name):
 need(len(pre)==len(post),name,'length',len(pre),len(post))
 for i,(before,after) in enumerate(zip(pre,post)):
  for k in KEYS:need(before[k]==after[k],name,i,k,before[k],after[k])
def contents(path):
 return {p.name:sha(p)for p in path.glob('*.sav')}
def body(game,tape,old,folder):
 with tempfile.TemporaryDirectory(prefix='isolated-',dir=folder) as tmp:
  tmp=Path(tmp);app=tmp/'current';install(game,app)
  expected=[]
  (folder/'input.txt').write_bytes(tape.read_bytes())
  (folder/'identity.json').write_text(json.dumps({k:sha(p)for k,p in [('exe',app/program(app)),('launcher',app/'Raccoon City.exe'),('input',tape)]},indent=2),encoding='utf8')
  keys=[]
  for row in tape.read_text('utf-8-sig').splitlines():
   if row.strip() and not row.startswith('#'):
    n,key,*marks=row.split()
    keys.extend([key]*int(n))
  def order(story):
   live=tmp/story;install(game,live)
   save=live/'saves'/story
   dest=folder/story
   t=run(live,dest,'--new',story,'--intro','--input',tape)
   seq=[k for k,g in itertools.groupby(i['room']for i in t)]
   print(story,len(t)-1,' '.join(seq),flush=True)
   need(seq==ROOMS,story,seq)
   need(len(keys)==len(t)-1,story,'input length')
   need(t[-1]['page']=='0'and int(t[-1]['hp'])>0,story,'alive')
   need(all(str(k)+':1' in t[-1]['inventory'].split(',')for k in (97,98)),story,'powders')
   need([t[i-1]['page']for i,r in enumerate(t)if int(r['keys'])&8]==['1','1','3'],story,'cancel')
   idx=[i for i,r in enumerate(t)if r['event'].startswith('save-')]
   need(len(idx)==3 and len(contents(save))==3,story,'3 saves')
   original=contents(save)
   shutil.copytree(save,app/'saves'/story)
   events=[r['event']for r in t]
   need(events.count('rope-lit')==events.count('rope-control')==1,story,'rope')
   lit=events.index('rope-lit')
   need('9.3' not in t[lit-1]['flags'].split(',') and all('9.3'in r['flags'].split(',')for r in t[lit:]),story,'flag')
   need(t[lit]['cut']=='6' and events.index('rope-control')-lit==101 and events.index('rope-cut-3')-lit==89,story,'rope time')
   need(events.index('enter-109')>events.index('rope-control'),story,'passage')
   for k,i in enumerate(idx,1):
    r=t[i];name=f'{story}-{k}'
    need(r['event']==f'save-{k}' and r['room']==('100','10C','200')[k-1],name,'machine')
    need(int(r['ribbons'])==3-k and int(t[i-1]['ribbons'])==4-k,name,'one ribbon')
    need(f'{k:02}.sav' in original,name,'slot')
    post=folder/(name+'.txt')
    with post.open('x',encoding='ascii')as f:
     for code,group in itertools.groupby(keys[i:]):print(len(list(group)),code,file=f)
    sub=tmp/name;install(game,sub)
    held=sub/'saves'/story;held.mkdir(parents=True)
    for n in range(1,k+1):shutil.copyfile(save/f'{n:02}.sav',held/f'{n:02}.sav')
    before=contents(held)
    rr=run(sub,tmp/(name+'-traces'),'--load',story,str(k),'--input',post)
    compare(t[i:],rr,name)
    after=contents(held)
    need(set(after)==set(original)and all(after[q]==v for q,v in before.items()),name,'save protection')
    print(name,len(rr),'matching rows',flush=True)
    expected.append([story,k,i,r['room'],r['hp'],r['ribbons'],len(rr),len(KEYS),original[f'{k:02}.sav'],sha(tmp/(name+'-traces')/'trace.tsv')])
    need(sub.resolve()==tmp.resolve()/name and sub.resolve().is_relative_to(folder),name,'scratch path')
    shutil.rmtree(sub)
   need(contents(save)==original,'source slots')
  with ThreadPoolExecutor(max_workers=2)as pool:list(pool.map(order,['AB','BA']))
  sp.run([app/'Raccoon City.exe','--check'],cwd=folder,creationflags=sp.CREATE_NO_WINDOW,timeout=25,check=True)
  need('menu 2 items 7'in(folder/'launcher.log').read_text(encoding='utf8'),'6 slots')
  print('Six saves found, both orders',flush=True)
  with (folder/'resume.tsv').open('x',encoding='utf8',newline='')as f:
   writer=csv.writer(f,delimiter='\t')
   writer.writerow('story slot tick room hp ribbons rows fields save_sha256 replay_sha256'.split())
   writer.writerows(sorted(expected))
  if old:
   need(sha(old/'City.exe')=='9e5c1a0ca27c8258015a646f3edfbc6f82551e28d534db715aa6593799dc0c19','baseline')
   oldapp=tmp/'base';install(old,oldapp)
   with (folder/'compatibility.tsv').open('x',encoding='utf8',newline='')as f:
    writer=csv.writer(f,delimiter='\t')
    writer.writerow('story slot room hp ribbons fields old_slot_sha256'.split())
    idle=tmp/'idle.txt';idle.write_text('1 -\n',encoding='ascii')
    for story in ('AB','BA'):
     oldrun=run(oldapp,tmp/('base-'+story),'--new',story,'--intro','--input',old/'tests/v3/blast/three-machines.txt')
     records=[r for r in oldrun if r['event'].startswith('save-')]
     need(len(records)==3,story,'reference saves')
     upgraded=tmp/('up-'+story);install(game,upgraded)
     saved=upgraded/'saves'/story
     shutil.copytree(oldapp/'saves'/story,saved)
     original=contents(saved)
     for n,r in enumerate(records,1):
      dest=tmp/f'load-old-{story}-{n}'
      restored=run(upgraded,dest,'--load',story,str(n),'--input',idle)
      compare([r],restored[:1],f'07-{story}-{n}')
      need(original==contents(saved),'07 saves changed')
      writer.writerow([story,n,r['room'],r['hp'],r['ribbons'],len(KEYS),original[f'{n:02}.sav']])
     print('Three 07 slots matched on load',story,flush=True)
  need(sha(app/program(app))==sha(game/program(game))and sha(tape)==sha(folder/'input.txt'),'changed')
if __name__=='__main__':
 root=Path(sys.argv[1]).resolve(strict=True)
 dest=Path(sys.argv[2]).resolve()
 source=Path(sys.argv[3]).resolve(strict=True)if len(sys.argv)>3 else root/'tests/rc03/chapter.txt'
 baseline=Path(sys.argv[4]).resolve(strict=True)if len(sys.argv)>4 else None
 need(not dest.is_relative_to(root)and(not baseline or not dest.is_relative_to(baseline)),'use an empty output folder outside both games')
 dest.mkdir(parents=True,exist_ok=False)
 body(root,source,baseline,dest)
