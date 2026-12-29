"""Проверка трёх реальных машинок с чистыми слотами. Скопированные программы из Game."""
import csv, subprocess, shutil, tempfile, hashlib, gzip, itertools, sys
from pathlib import Path
here=Path(__file__).resolve().parent
game=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else here.parents[3]/'Game'
out=Path(sys.argv[2]).resolve()
out.mkdir(parents=True,exist_ok=False)
def require(cond,case):
    if not cond: raise AssertionError(case)
def checksum(p):return hashlib.sha256(p.read_bytes()).hexdigest()
si=subprocess.STARTUPINFO()
si.dwFlags|=subprocess.STARTF_USESHOWWINDOW
si.wShowWindow=0
def play(name,*opt):
    d=out/name
    subprocess.run([app/'Raccoon City.exe',*opt,'--out',d],cwd=app,timeout=160,check=True,startupinfo=si)
    with (d/'trace.tsv').open(encoding='utf-8-sig',newline='') as f:
        return list(csv.DictReader(f,delimiter='\t'))
with tempfile.TemporaryDirectory(prefix='RC-machines-') as tmp:
    app=Path(tmp)
    shutil.copyfile(game/'Raccoon City.exe',app/'Raccoon City.exe')
    for k in ['codecs','data']:shutil.copytree(game/k,app/k)
    print('City',checksum(app/'Raccoon City.exe'),flush=True)
    tape=here/'three-machines.txt'
    for story in ['AB','BA']:
        route=play(story,'--new',story,'--intro','--input',tape)
        rooms=[r for r,g in itertools.groupby(route,key=lambda x:x['room'])]
        print(story,'->'.join(rooms),len(route)-1,flush=True)
        require(rooms=='10D 101 100 101 102 103 104 103 104 106 105 107 105 108 109 10C 109 10A 110 200'.split(),'room order')
        markers=[(i,r) for i,r in enumerate(route) if r['event'].startswith('save-')]
        require(len(markers)==3,'three saves')
        require([route[i-1]['page'] for i,f in enumerate(route) if int(f['keys'])&8]==['1','1','3'],'Esc only closes inventory and storage')
        for n,(index,row) in enumerate(markers,1):
            slot=app/'saves'/story/('%02d.sav'%n)
            print(story,index,row['room'],row['event'],row['ribbons'],'left',flush=True)
            require(slot.is_file() and row['room']==('100','10C','200')[n-1] and row['event']==f'save-{n}' and
                    int(row['ribbons'])==3-n and int(route[index-1]['ribbons'])==4-n,'location slot spend')
        require(route[-1]['room']=='200' and route[-1]['page']=='0' and int(route[-1]['hp'])>0,'alive in hall')
        require(all(f'{i}:1,' in route[-1]['inventory'] for i in [97,98]),'both powders kept')
        for n,(index,row) in enumerate(markers,1):
            slot=app/'saves'/story/('%02d.sav'%n);old=checksum(slot)
            remaining=[];skip=index
            for line in tape.read_text('utf8').splitlines():
                duration,buttons,*marks=line.split()
                dur=int(duration)
                if skip>=dur:skip-=dur;continue
                remaining.append(str(dur-skip)+' '+buttons)
                skip=0
            name=story+'-reload-'+str(n)
            post=out/(name+'.txt')
            post.write_text('\n'.join(remaining)+'\n','ascii')
            d=out/name
            # Further slots already exist for this history. A fresh copy isolates each resumption.
            used=app/'saves'/story
            cut=app/(name+'-original')
            used.rename(cut)
            used.mkdir()
            for k in range(1,n+1):
                before_slot=cut/('%02d.sav'%k)
                shutil.copyfile(before_slot,used/before_slot.name)
            restored=play(name,'--load',story,str(n),'--input',post)
            require(old==checksum(slot),'source save unchanged')
            keys='room cut x y z yaw hp flags ribbons inventory enemies theme slot locks actor_state'.split()
            require(len(restored)==len(route)-index,'continuation length')
            for i,(before,after) in enumerate(zip(route[index:],restored)):
                for key in keys:
                    require(before[key]==after[key],f'{name} tick {i} field {key}: {before[key]} != {after[key]}')
            for k in range(n+1,4):
                later=used/('%02d.sav'%k)
                require(later.is_file(),'later slot not written')
            used.rename(app/(name+'-verified'))
            cut.rename(used)
            print(name,len(restored),'matching rows',flush=True)
    subprocess.run([app/'Raccoon City.exe','--check'],cwd=out,timeout=20,check=True,startupinfo=si)
    require('menu 2 items 7' in (out/'launcher.log').read_text(),'six records and back')
    print('Six saves found in launcher across both stories')
