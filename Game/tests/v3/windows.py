"""Independent window and two-layer loader checks. Uses only synthetic test WebP from v2."""
from pathlib import Path
import tempfile, hashlib, subprocess, shutil, sys
game=Path(sys.argv[1]).resolve()
out=Path(sys.argv[2]).resolve()
out.mkdir(parents=True,exist_ok=False)
here=Path(__file__).resolve().parent.parent
si=subprocess.STARTUPINFO()
si.dwFlags|=subprocess.STARTF_USESHOWWINDOW
si.wShowWindow=0

def digest(file):
    with file.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def require(ok,msg):
    if not ok:raise AssertionError(msg)
    print('PASS',msg,flush=True)
def play(title,*args):
    subprocess.run([app/'Raccoon City.exe',*args,'--out',out/title],cwd=app,timeout=140,check=True,startupinfo=si)
def viewcase(title):
    play(title,'--new','AB','--input',here/'view.txt')
    loc=out/title
    return [digest(loc/k) for k in ('trace.tsv','mix.wav','alley.bmp')],(loc/'views.log').read_text()

with tempfile.TemporaryDirectory(prefix='RC-window-') as name:
    session=Path(name)
    app=session/'game'
    for k in ['codecs','data']:shutil.copytree(game/k,app/k)
    k='Raccoon City.exe'
    shutil.copyfile(game/k,app/k)
    print(k,digest(app/k))
    subprocess.run([app/'Raccoon City.exe','--check'],cwd=out,timeout=30,check=True,startupinfo=si)
    require('menu 2 items 1' in (out/'launcher.log').read_text(),'AC-01 empty save list')
    play('window','--smoke')
    require((out/'window/window.bmp').stat().st_size>1000000,'AC-01 Windows render')
    normal,_=viewcase('original')
    test=here/'webp-check'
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
    print('A genuine HD texture pack remains a separate requirement.')
