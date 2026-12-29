"""D35. Inspect actual playback from two ordinary save slots, not just the UI state."""
from pathlib import Path
import tempfile,shutil,hashlib,subprocess,csv,itertools,struct,wave,sys,math
from array import array
game=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve()
out.mkdir(parents=True,exist_ok=False)
here=Path(__file__).parent
si=subprocess.STARTUPINFO()
si.dwFlags|=subprocess.STARTF_USESHOWWINDOW
si.wShowWindow=0

def check(ok,label):
    if not ok:raise AssertionError(label)
def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def play(name,keys,*args):
    tape=out/(name+'.txt')
    tape.write_text(''.join(f'{len(list(g))} {key}\n' for key,g in itertools.groupby(keys)),encoding='ascii')
    subprocess.run([app/'Raccoon City.exe',*args,'--input',tape,'--out',out/name],cwd=app,timeout=140,check=True,startupinfo=si)
    with (out/name/'trace.tsv').open(encoding='utf-8-sig',newline='') as f:return list(csv.DictReader(f,delimiter='\t'))
def compare(name,theme):
    # The complete local sound bank is already part of the application.
    # Check correlation after the initial crossfade without exporting any track.
    with wave.open(str(out/name/'mix.wav'),'rb') as audio:
        y=array('h',audio.readframes(44100*4))[44100*2::32]
    scores={}
    with (game/'data/audio.bank').open('rb') as f:
        f.seek(4)
        for i in range(29):
            n=struct.unpack('<I',f.read(4))[0]
            if i not in (27,28):f.seek(4*n,1);continue
            x=array('h',f.read(44100*4*4))[44100*2::32]
            f.seek(4*(n-44100*4),1)
            scores[i-24]=sum(a*b for a,b in zip(x,y))/max(1,math.sqrt(sum(a*a for a in x)*sum(b*b for b in y)))
    print(name,'correlation',scores)
    check(scores[theme]>.98 and abs(scores[7-theme])<.2,'actual PCM vs selected recording')
keys=[]
for line in (here/'blast/three-machines.txt').read_text('utf8').splitlines():
    n,k,*_=line.split();keys.extend([k]*int(n))
# Three additional out-and-back trips to the warehouse, using only controller input.
detour=(['-']*80+['F']+['-']*32+['E']+['-']*184)*6
with tempfile.TemporaryDirectory(prefix='RC-save-audio-') as name:
    app=Path(name)
    for k in ['codecs','data']:shutil.copytree(game/k,app/k)
    shutil.copyfile(game/'Raccoon City.exe',app/'Raccoon City.exe')
    print('City',digest(app/'Raccoon City.exe'))
    for order,way in [('AB',keys[:4390]),('BA',keys[:4191]+detour+keys[4191:4390])]:
        r=play(order,way,'--new',order,'--intro')
        entered=[int(t['theme']) for t in r if t['event']=='enter-100']
        print(order,'entry choices',entered)
        check(entered==([4] if order=='AB' else [4,4,4,3]),'fixed test stream, repeat allowed, reroll at reentry')
        check(sum(t['event']=='save-1' for t in r)==1,'typewriter')
        check(all(int(t['theme'])==entered[-1] for t in r[-195:]),'movement, camera, ink and typewriter')
        save=app/'saves'/order/'01.sav';old=digest(save)
        name='load-'+order
        q=play(name,['-']*130+['ESC']+['-']*15+['ESC']+['-']*15,'--load',order,'1')
        check(old==digest(save) and any(t['page']=='10' for t in q) and q[-1]['page']=='0','pause without saving')
        check(all(int(t['theme'])==entered[-1] for t in q),'keep selected theme on load and pause')
        compare(name,entered[-1])
    print('PASS D35 original recordings, repeat, new selection, two loads and pause')
