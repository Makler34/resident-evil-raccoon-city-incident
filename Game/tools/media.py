"""Import the owner's video and previously captured PCM. No guest code runs."""
from pathlib import Path
import ctypes as ct
import subprocess as sp
import tempfile, sys, struct, hashlib, json
from concurrent.futures import ThreadPoolExecutor
P=Path
from disc import d3
dest=Path(__file__).resolve().parents[1]/'data'
dest.mkdir(exist_ok=True)
def bank():
    dll=ct.WinDLL("kernel32",use_last_error=True)
    lib=dll.LoadLibraryExW
    lib.argtypes=[ct.c_wchar_p,ct.c_void_p,ct.c_uint];lib.restype=ct.c_void_p
    h=lib("E:/RC/Demo1.3.3/Demo1.exe",None,2) # LOAD_LIBRARY_AS_DATAFILE
    if not h: raise ct.WinError(ct.get_last_error())
    def fn(name,*args):
        f=getattr(dll,name)
        f.argtypes=[ct.c_void_p]*len(args); f.restype=ct.c_void_p
        r=f(*args)
        if not r:raise ct.WinError(ct.get_last_error())
        return r
    r=fn('FindResourceW',h,201,10)
    pcm=ct.string_at(fn('LockResource',fn('LoadResource',h,r)),fn('SizeofResource',h,r))
    fn('FreeLibrary',h)
    assert pcm[:4]==b'RCA2'
    k=4
    for _ in range(42):k+=4+4*struct.unpack_from('<I',pcm,k)[0]
    assert k==len(pcm)
    (dest/'audio.bank').write_bytes(pcm)
    print('PCM',len(pcm),hashlib.sha256(pcm).hexdigest())
def export(item):
    name,lba,length,tmp,preview=item
    base=P(tmp)/name
    with open('E:/RE3/disc/RE3.bin','rb') as f:
        f.seek(lba*2352)
        raw=f.read((length//2048)*2352)
    src=base.with_suffix('.str')
    src.write_bytes(raw)
    cmd=['ffmpeg','-hide_banner','-nostdin','-v','error','-y','-f','psxstr','-i',str(src)]
    if preview:
        sp.run(cmd+['-vf','select=eq(n\\,48)+eq(n\\,140)+eq(n\\,225),scale=200:150,tile=3x1:padding=2','-frames:v','1',str(P(preview)/(name+'.png'))],check=True)
        return
    target=dest/(name+'.mp4')
    sp.run(cmd+['-map','0:v:0','-map','0:a:0','-vf','setsar=1','-c:v','libx264','-preset','fast','-crf','12','-pix_fmt','yuv420p','-c:a','aac','-b:a','192k','-ar','44100','-movflags','+faststart',str(target)],check=True)
    m=json.loads(sp.check_output(['ffprobe','-v','error','-show_entries','stream=codec_name,avg_frame_rate,duration,nb_frames,width,height,channels','-of','json',str(target)]))
    print(name,lba,m['streams'])
    assert len(m['streams'])==2
    return dict(name=name,lba=lba,sha256_source=hashlib.sha256(raw).hexdigest(),streams=m['streams'],sha256=hashlib.sha256(target.read_bytes()).hexdigest())
if __name__=="__main__":
    preview=sys.argv[2] if '--preview' in sys.argv else None
    if not preview:bank()
    names=['OPN','INS01','INS02','INS03','INS04','ROOPNE'] if preview else sys.argv[1:] or ['OPN','ROOPNE','INS01']
    with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(max_workers=4) as pool:
        entries=list(pool.map(export,[(n,*d3.locate('CD_DATA/ZMOVIE/'+n+'.STR'),tmp,preview) for n in names]))
    if not preview:(dest/'movies.json').write_text(json.dumps(entries,indent=2),encoding='utf-8')
