"""Проверка боя, возврата во двор и единственной награды с обычными ресурсами."""
from pathlib import Path
import tempfile, hashlib, csv, subprocess, shutil, itertools, sys
game=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve()
out.mkdir(parents=True,exist_ok=False)
here=Path(__file__).resolve().parent
si=subprocess.STARTUPINFO()
si.dwFlags|=subprocess.STARTF_USESHOWWINDOW
si.wShowWindow=0
def check(ok,text):
    if not ok:raise AssertionError(text)
with tempfile.TemporaryDirectory(prefix='RC-combat-') as name:
    app=Path(name)
    for k in ['codecs','data']:shutil.copytree(game/k,app/k)
    shutil.copyfile(game/'Raccoon City.exe',app/'Raccoon City.exe')
    print('EXE',hashlib.sha256((app/'Raccoon City.exe').read_bytes()).hexdigest())
    for story,card in [('AB',False),('BA',False),('AB',True),('BA',True)]:
        if card and story=='AB':(app/'saves').rename(app/'first-branch-saves')
        extra=['--intro'] if card else []
        tape=here/('both-rewards.txt' if card else 'victory-return.txt')
        f=out/(story+('-card' if card else ''))
        subprocess.run([app/'Raccoon City.exe','--new',story,*extra,'--input',tape,'--out',f],
                       cwd=app,timeout=140,check=True,startupinfo=si)
        with (f/'trace.tsv').open(encoding='utf-8-sig',newline='') as fp:
            r=list(csv.DictReader(fp,delimiter='\t'))
        seq=[k for k,g in itertools.groupby(r,lambda t:t['room'])]
        print(story,'->'.join(seq))
        check(seq[-4:]==['110','10A','110','200'],'reentry')
        exits=[i for i,t in enumerate(r) if t['room']=='110' and t['event']=='fight']
        check(len(exits)==1,'choose combat exactly once')
        c=r[exits[0]:]
        for t in c:
            if t['event'] in ['fight','nemesis-down','defeated-52','take-89','enter-110','enter-200']:
                print(t['tick'],t['event'],t['hp'],t['inventory'],t['enemies'])
        ev=[t['event'] for t in c]
        for name in ['nemesis-down','defeated-52','take-89']:
            check(ev.count(name)==1,name)
        check(ev.index('nemesis-down')<ev.index('defeated-52')<ev.index('take-89'),'reward timing')
        check(all('5.68' in t['flags'].split(',') and '89:1' in t['inventory'].split(',') for t in c[ev.index('take-89'):]),'award persistence')
        returned=c[ev.index('enter-110')]
        check('1:0' in returned['enemies'].split(','),'boss still dead')
        check(c[-1]['page']=='0' and int(c[-1]['hp'])>0 and (c[-1]['x'],c[-1]['z'])!=(c[ev.index('enter-200')]['x'],c[ev.index('enter-200')]['z']),'control in hall')
        if card:
            check(ev.count('take-55')==1 and '56:1' in returned['inventory'].split(',') and '56:1' in c[-1]['inventory'].split(','),'case pickup, Brad card, reward retained')
        print('dodge',ev.count('dodge'),'damage-35',ev.count('damage-35'),'final HP',c[-1]['hp'],'ticks',r[-1]['tick'])
