"""Additional R108 scenarios. The pre-barrel execution is kept in chapter.py.
The original suite still reports a blocked route when it meets the new solid object.
No original checks or logs are replaced. Run this file separately on Windows."""
from pathlib import Path
import tempfile, shutil, subprocess as sp, hashlib, csv, json, itertools, sys, wave, array, os
HERE=Path(__file__).resolve().parent
PROJECT=HERE.parent
EXPECTED="10D 101 100 101 102 103 104 103 104 106 105 107 105 108 109 10A 110 200".split()
DIALOGUE=[0,7,8,9,1,2,3,4,5,6,11,12,13,20,21,22,16,17,18,19]
def require(test,label):
    if not test:raise AssertionError(label)
    print("PASS",label,flush=True)
def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def run():
    requested=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else None
    if requested:
        if requested.exists() and any(requested.iterdir()):raise RuntimeError('Choose a new test directory')
        requested.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='JillB10-') as name:
        session=Path(name)
        app=session/'game';app.mkdir()
        exe='Raccoon City.exe'
        shutil.copyfile(PROJECT/exe,app/exe)
        print(exe,digest(app/exe))
        shutil.copytree(PROJECT/'data',app/'data',ignore=shutil.ignore_patterns('*.new'))
        shutil.copytree(PROJECT/'codecs',app/'codecs')
        output=requested or session/'output'
        output.mkdir(exist_ok=True)
        s=sp.STARTUPINFO();s.dwFlags|=sp.STARTF_USESHOWWINDOW;s.wShowWindow=0
        def call(exe,*args,cwd=output,expected=0):
            p=sp.run([str(app/exe),*map(str,args)],cwd=cwd,startupinfo=s,timeout=240)
            if p.returncode!=expected:raise AssertionError(f"{exe} {args} exit {p.returncode}")
        def play(title,*args,expected=0):
            folder=output/title
            call('Raccoon City.exe',*args,'--out',folder,expected=expected)
            if expected or not (folder/'trace.tsv').is_file():return
            with (folder/'trace.tsv').open('r',encoding='utf-8-sig') as file:
                return list(csv.DictReader(file,delimiter='\t'))
        call('Raccoon City.exe','--check')
        require('menu 2 items 1' in (output/'launcher.log').read_text(),'AC-01 empty save list')
        play('engine','--test')
        play('window','--smoke')
        require((output/'window'/'window.bmp').stat().st_size>10000,'AC-01 native smoke')
        for story in ('AB','BA'):
            slot=app/'saves'/story/'01.sav'
            require(not slot.exists(),f'AC-02 {story} separate start')
            r=play(story,'--new',story,'--intro','--input',HERE/'blast/to-hall.txt')
            require(r[0]['room']=='10D' and r[0]['hp']=='200' and r[0]['scene']=='1',f'AC-02 {story} opening')
            require([k for k,_ in itertools.groupby(r,key=lambda f:f['room'])]==EXPECTED,f'AC-06 {story} rooms in order')
            require([int(f['voice']) for f in r if f['voice']!='-1']==DIALOGUE,f'AC-08 {story} XA cues in source order')
            require(set(int(f['scene']) for f in r)>=set(range(1,11)),f'AC-08 {story} scripted sections')
            with wave.open(str(output/story/'mix.wav')) as w:
                require(w.getframerate()==44100 and w.getnchannels()==2 and w.getsampwidth()==2,'AC-09 PCM format')
                levels=[];exact=[]
                for f in r:
                    if int(f['voice'])<0:continue
                    # Tick zero is the initial state, before the first sound buffer.
                    cue=(int(f['tick'])-1)*1470
                    with wave.open(str(app/'data'/'voice'/('%02d.wav'%int(f['voice'])))) as voice:
                        source=voice.readframes(44100)
                    w.setpos(cue)
                    exact.append(bool(source) and w.readframes(len(source)//4)==source)
                    w.setpos(cue)
                    levels.append(max(map(abs,array.array('h',w.readframes(18000)))))
                require(all(exact),f'AC-09 {story} first second of every line matches source PCM')
                require(min(levels)>0,f'AC-09 {story} non-silent cue windows')
            events=[f['event'] for f in r if f['event']]
            for e in ['climb','take-115','take-129','save-1','take-97','unlock-134','take-4','take-65','take-66','barricade']:
                require(e in events,f'AC-06 {story} {e}')
            # Transition logging retains the final scene marker for this tick.
            # Assert the choice itself, the original escape flag and script entry.
            exits=[i for i,f in enumerate(r) if f['event']=='scene-16-59328']
            require(len(exits)==1,f'AC-17 {story} enter retreat script')
            k=exits[0];prev=r[k-1];now=r[k]
            require(prev['room']=='110' and prev['page']=='12' and prev['cursor']=='1'
                    and '3.48' not in prev['flags'].split(',') and '3.48' in now['flags'].split(',')
                    and int(now['keys'])&8192 and now['scene']=='10',f'AC-17 {story} choose escape')
            require((output/story/'movies.tsv').read_text().count('INS01.mp4')==1,f'AC-08 {story} single film request')
            require([f['event'] for f in r if f['room']=='10D' and f['event'] in ['grab','damage-30','climb']]
                    ==['grab','damage-30','damage-30','climb'],f'AC-15 {story} release and climb')
            require('3:80,' in next(f for f in r if f['room']=='10D' and f['scene']=='0')['enemies'],
                    f'AC-15 {story} alley slot 3 after introduction')
            blasts=[i for i,f in enumerate(r) if f['event']=='barrel-2']
            require(len(blasts)==1,f'AC-19 {story} courtyard barricade barrel fired once')
            b=blasts[0]
            require('3:12,' in r[b-1]['inventory'] and '3:11,' in r[b]['inventory'] and
                    all('45.2' in f['flags'].split(',') for f in r[b:]),f'AC-19 {story} one shot and 45.2 persists')
            require(dict(pair.split(':') for pair in r[b]['enemies'].split(',') if pair)==
                    {str(i):str(hp) for i,hp in enumerate([0,0,0,89,85,0,0,0])},
                    f'AC-15 {story} blast matches SLUS-00923 t53904')
            with wave.open(str(output/story/'mix.wav')) as w:
                w.setpos((int(r[b]['tick'])-1)*1470)
                require(max(map(abs,array.array('h',w.readframes(44100))))>0,f'AC-09 {story} audible blast interval')
            require(events.count('combine')>=2 and '67:1' in r[-1]['inventory'],'AC-18 craft and prepare lighter')
            hall=next(i for i,f in enumerate(r) if f['room']=='200')
            at=r[hall]
            require([int(at[k]) for k in ('x','y','z','yaw','cut')]==[-13695,-1800,-26187,3192,0],'AC-06 hall threshold')
            require((r[-1]['x'],r[-1]['z'])!=(at['x'],at['z']) and r[-1]['page']=='0' and int(r[-1]['hp'])>0,'AC-06 hall accepts input')
            saves=[i for i,f in enumerate(r) if f['event']=='save-1']
            require(len(saves)==1 and r[saves[0]-1]['ribbons']=='3' and r[saves[0]]['ribbons']=='2' and slot.exists(),f'AC-03 {story} ribbon consumption')
            fresh=output/(story+'-after.txt')
            fresh.write_text("3 - restored\n",encoding='ascii')
            old=digest(slot)
            restored=play('reload-'+story,'--load',story,1,'--input',fresh)[0]
            keyset=('room','x','y','z','yaw','cut','hp','flags','ribbons','inventory','theme','slot','locks')
            require(all(restored[k]==r[saves[0]][k] for k in keyset) and old==digest(slot),f'AC-04 {story} restore after restart')
        call('Raccoon City.exe','--check')
        require('menu 2 items 3' in (output/'launcher.log').read_text(),'AC-04 launcher sees both saves')
        # Corrupt only a disposable copy, leaving BA intact.
        ab=app/'saves'/'AB'/'01.sav'; data=bytearray(ab.read_bytes());data[-1]^=1;ab.write_bytes(data)
        call('Raccoon City.exe','--check')
        result=(output/'launcher.log').read_text()
        require('0 1 0 ' in result and '1 1 1 ' in result,'AC-04 invalid slot isolated')
        play('bad','--load','AB',1,'--input',fresh,expected=1)
        play('valid','--load','BA',1,'--input',fresh)
        # This historical recording starts with an empty slot and no overwrite dialog.
        (app/'saves').rename(session/'previous-saves')
        r=play('stairs','--new','AB','--input',HERE/'stairs-return.txt')
        f=r[-86]
        require(r[-1]['room']=='101' and (f['x'],f['z'])!=(r[-1]['x'],r[-1]['z']) and int(r[-1]['y'])<int(f['y']),'AC-12 R101 return after turn on upper flight')
        (app/'saves').rename(session/'stairs-saves')
        for story in ('AB','BA'):
            r=play('hall-'+story,'--new',story,'--input',HERE/'around/return.txt')
            hall=[f for f in r if f['room']=='200']
            distances=[(int(f['x'])+5722)**2+(int(f['z'])+22539)**2 for f in r if f['room']=='108']
            require(distances and min(distances)>=1080**2 and not any('45.2' in f['flags'].split(',') for f in r),
                    f'AC-14 {story} pass intact barrel outside both collision radii')
            require(len(hall)>500 and hall==r[-len(hall):],f'AC-12 {story} stay inside B10')
            heights=[int(f['y']) for f in hall]
            require(min(heights)==-1800 and max(heights)==0 and
                    max(abs(a-b) for a,b in zip(heights,heights[1:]))<=180,f'AC-12 {story} B10 floor and slopes')
            saved=[i for i,f in enumerate(hall) if f['event']=='save-2']
            require(len(saved)==1 and hall[saved[0]-1]['ribbons']=='2' and hall[saved[0]]['ribbons']=='1'
                    and (app/'saves'/story/'01.sav').is_file(),f'AC-03 {story} second slot at B10')
            walk=play('hall-load-'+story,'--load',story,2,'--input',HERE/'hall-after-load.txt')
            require(len(walk)==len(hall)-saved[0] and all(x[k]==y[k] for x,y in
                    zip(walk,hall[saved[0]:]) for k in keyset),f'AC-04 {story} return from typewriter after restart')
            require(abs(int(walk[-1]['x'])+13695)<700 and abs(int(walk[-1]['z'])+26187)<700
                    and int(walk[-1]['y'])==-1800,f'AC-12 {story} back to entrance')
        call('Raccoon City.exe','--check')
        require('menu 2 items 5' in (output/'launcher.log').read_text(),'AC-04 launcher lists four saves')
        files=play('archive','--new','BA','--input',HERE/'archive.txt')
        require([f['event'] for f in files if f['event'].startswith(('file-','page-'))]==
                ['file-131','page-1','file-132','page-1','file-131','file-0','file-132'],
                'AC-19 read both manuals, turn pages and reopen personal archive')
        require(digest(output/'archive'/'coverA.bmp')!=digest(output/'archive'/'page2A.bmp')
                and digest(output/'archive'/'coverB.bmp')!=digest(output/'archive'/'page2B.bmp'),
                'AC-19 distinct rendered pages')
        def viewcase(title):
            play(title,'--new','AB','--input',HERE/'view.txt')
            loc=output/title
            return [(digest(loc/k)) for k in ('trace.tsv','mix.wav','alley.bmp')],(loc/'views.log').read_text()
        normal,_=viewcase('original')
        test=HERE/'webp-check'
        shutil.copytree(test/'Packs',app/'Packs')
        shutil.copyfile(test/'hd.tsv',app/'hd.tsv')
        swapped,log=viewcase('webp')
        require('F01/R10D/00\tRE3\tHD=1\tRE3/SHDP/2.0/hires/bgd/' in log
                and swapped[:2]==normal[:2] and swapped[2]!=normal[2],
                'AC-20 WebP and mask displayed, input path and sound unchanged')
        mask=app/'Packs/RE3/SHDP/2.0/hires/mask0/F01-R10D-00.webp'
        mask.rename(session/'withheld.webp')
        fallback,log=viewcase('no-mask')
        require('F01/R10D/00\tRE3\tHD=1\tbase\tmissing layer' in log and fallback==normal,
                'AC-20 incomplete mask restores original pixels, movement and sound')
        print('Completed scripted checks. Visual, timing, physical controller and independent review remain separate.')
if __name__=='__main__':run()
