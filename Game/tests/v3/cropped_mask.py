"""Cropped TIM regression. Non-production WebP fixture built from the same donor."""
import hashlib,shutil,struct,subprocess,tempfile,sys
from pathlib import Path
src=Path(sys.argv[1]).resolve()
out=Path(sys.argv[2]).resolve()
out.mkdir(parents=True,exist_ok=False)
si=subprocess.STARTUPINFO()
si.dwFlags|=subprocess.STARTF_USESHOWWINDOW
si.wShowWindow=0

def read_cut():
    with (src/'data/rooms.pack').open('rb') as f:
        def u():return struct.unpack('<I',f.read(4))[0]
        if f.read(4)!=b'RPD3':raise ValueError('pack')
        for _ in range(u()):
            room=u();f.seek(u(),1)
            for i in range(u()):
                if room==0x10d and i==11:return f.read(u()),f.read(u())
                f.seek(u(),1);f.seek(u(),1)
    raise ValueError('R10D/11')
def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def webp(name,w,h,pixels):
    path=app/'Packs/RE3/SHDP/2.0'/name
    path.parent.mkdir(parents=True,exist_ok=True)
    subprocess.run(['ffmpeg.exe','-nostdin','-v','error','-f','rawvideo','-pix_fmt','bgra','-s',f'{w}x{h}',
        '-i','pipe:0','-vf','scale=iw*2:ih*2:flags=neighbor','-c:v','libwebp','-lossless','1',
        '-frames:v','1',path],input=pixels,check=True,startupinfo=si,timeout=60)
    return f'{name} {w*2} {h*2} {digest(path)}'
def play(name):
    folder=out/name
    subprocess.run([app/'Raccoon City.exe','--new','AB','--intro','--input',out/'input.txt','--out',folder],
                   cwd=app,check=True,startupinfo=si,timeout=60)
    log=next(x for x in (folder/'views.log').read_text().splitlines() if x.startswith('F01/R10D/11'))
    print(name,log)
    return log,[digest(folder/k) for k in ('trace.tsv','mix.wav','fire.bmp')]
def check(ok,label):
    if not ok:raise AssertionError(label)
    print('PASS',label)

with tempfile.TemporaryDirectory(prefix='RC-tim-') as name:
    app=Path(name)
    for k in ['data','codecs']:shutil.copytree(src/k,app/k)
    shutil.copyfile(src/'Raccoon City.exe',app/'Raccoon City.exe')
    print('City',digest(app/'Raccoon City.exe'))
    (out/'input.txt').write_text('307 - fire\n',encoding='ascii')
    _,base=play('base')
    bg,tim=read_cut()
    start=20+struct.unpack_from('<I',tim,8)[0]
    words,h=struct.unpack_from('<HH',tim,start-4);w=2*words
    check((w,h,len(tim)-start)==(176,48,176*48),'R10D/11 TIM dimensions')
    mask=b''.join(b'\xff\xff\xff\xff' if v else bytes(4) for v in tim[start:])
    albedo=webp('hires/bgd/fixture.webp',320,240,bg)
    coverage=webp('hires/mask0/fixture.webp',w,h,mask)
    binding=f'view RE3/SHDP/2.0 F01/R10D/11 PS1-US {albedo} {coverage}\n'
    (app/'hd.tsv').write_text(binding,encoding='ascii')
    log,comp=play('complete')
    check('hires/mask0/fixture.webp' in log and comp[:2]==base[:2] and comp[2]!=base[2],
          'cropped TIM accepted, frame changed, input and mix preserved')
    (app/'hd.tsv').write_text(binding.replace(' 352 96 ',' 512 96 '),encoding='ascii')
    log,again=play('incompatible')
    check('base\tmask layout' in log and again==base,'false 256-texel pitch rejected, exact fallback')
    print('Only verifies the loader. No third-party artwork included.')
