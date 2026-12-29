"""Независимый запуск через обычную ленту. Зависимостей вне стандартной библиотеки нет."""
from pathlib import Path
import tempfile,hashlib,shutil,subprocess,csv,json,math,sys,concurrent.futures as cf,itertools,struct,zlib,time
P=Path(__file__).resolve().parent
def sha(f):
 with f.open('rb') as u:return hashlib.file_digest(u,'sha256').hexdigest()
def write(f,obj):
 f.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+chr(10),encoding='utf8')
def tsv(f,rows):
 with f.open('w',encoding='utf8',newline='') as stream:csv.writer(stream,delimiter=chr(9),lineterminator=chr(10)).writerows(rows)
def read(f):
 return list(csv.DictReader(f.open(encoding='utf-8-sig'),delimiter=chr(9)))
def meta(root):
 program='City.exe' if (root/'City.exe').is_file() else 'Raccoon City.exe'
 return {p.relative_to(root).as_posix():sha(p) for base in [root/'data',root/'codecs'] for p in base.rglob('*') if p.is_file()}|{program:sha(root/program)}
def expanded(f):
 rows=[];labels={}
 for s in f.read_text('utf-8-sig').splitlines():
  if not s.strip() or s.startswith('#'):continue
  n,k,*label=s.split();rows.extend([k]*int(n))
  if label:labels[label[0]]=len(rows)
 return rows,labels
def keys(s):return s.split()
def tape(path,cmds,ticks):
 rows=[]
 for t,k in enumerate(cmds,1):
  if rows and len(rows[-1])==2 and rows[-1][1]==k:rows[-1][0]+=1
  else:rows.append([1,k])
  if t in ticks:rows[-1].append('t'+str(t))
 path.write_text(''.join(' '.join(map(str,row))+chr(10) for row in rows),encoding='ascii')
def png(path,w,h,raw):
 def chunk(k,data):return struct.pack('>I',len(data))+k+data+struct.pack('>I',zlib.crc32(k+data))
 pix=b''.join(bytes([0])+raw[y*3*w:(y+1)*3*w] for y in range(h))
 path.write_bytes(bytes.fromhex('89504e470d0a1a0a')+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(pix,1))+chunk(b'IEND',b''))
def bmp(p):
 d=p.read_bytes();off=struct.unpack_from('<I',d,10)[0];w,h=struct.unpack_from('<ii',d,18);bpp=d[28]//8
 assert bpp in (3,4) and len(d)==off+w*abs(h)*bpp
 raw=d[off:]
 if h>0:raw=b''.join(raw[y*w*bpp:(y+1)*w*bpp] for y in range(h-1,-1,-1))
 pix=bytearray(3*w*abs(h))
 for i in range(3):pix[i::3]=raw[2-i::bpp]
 return w,abs(h),bytes(pix)
def pngdata(p):
 d=p.read_bytes();w,h=struct.unpack_from('>II',d,16);assert d[37:41]==b'IDAT'
 raw=zlib.decompress(d[41:41+struct.unpack_from('>I',d,33)[0]]);sz=3*w+1
 assert all(f==0 for f in raw[::sz])
 return w,h,b''.join(raw[y*sz+1:(y+1)*sz] for y in range(h))
class Trial:
 def __init__(self,src,dest,exe):
  self.src=Path(src).resolve()
  self.base=P/dest
  self.ids=meta(self.src)
  self.program='City.exe' if 'City.exe' in self.ids else 'Raccoon City.exe'
  assert self.ids[self.program]==exe.lower()
  self.base.mkdir()
  write(self.base/'frozen.json',self.ids)
 def run(self,params):
  name,cmds,snaps=params
  out=self.base/name
  out.mkdir()
  f=out/'input.txt';tape(f,cmds,snaps)
  with tempfile.TemporaryDirectory(dir=self.base) as tmp:
   home=Path(tmp)
   for k in ('data','codecs'):shutil.copytree(self.src/k,home/k)
   shutil.copyfile(self.src/self.program,home/self.program)
   assert meta(home)==self.ids and not (home/'saves').exists()
   args=[home/self.program,'--new','AB','--intro','--input',f,'--out',out]
   start=time.perf_counter()
   result=subprocess.run(args,cwd=home,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=240)
   info=dict(exit=result.returncode,sec=round(time.perf_counter()-start,3),tape=sha(f),steps=len(cmds),cmd=self.program+' --new AB --intro --input input.txt --out run',log=result.stdout.decode(errors='replace')[:1000])
   assert result.returncode==0,(name,info)
   assert meta(home)==self.ids
   for k in ('trace.tsv','encounters.tsv','mix.wav','movies.tsv'):
    if (out/k).exists():info[k]=sha(out/k)
   if (out/'mix.wav').exists():(out/'mix.wav').unlink()
   write(out/'result.json',info)
  frames=[['tick','bmp_sha256','raw_rgb_sha256','png_sha256','w','h']]
  for t in sorted(snaps):
   fn=out/f't{t}.bmp';dst=fn.with_suffix('.png');w,h,raw=bmp(fn);png(dst,w,h,raw)
   frames.append([t,sha(fn),hashlib.sha256(raw).hexdigest(),sha(dst),w,h])
   fn.unlink()
  tsv(out/'frames.tsv',frames)
  print(name,len(cmds),len(snaps),info['trace.tsv'][:16],flush=True)
 def runall(self,lst):
  with cf.ThreadPoolExecutor(3) as pool:list(pool.map(self.run,lst))
  assert meta(self.src)==self.ids
def endpoint(row):
 ang=int(row['yaw'])*math.pi/2048;x=int(row['x'])+620*math.cos(ang);z=int(row['z'])-620*math.sin(ang)
 return [round(x,2),round(z,2),-11390<=x<=-9590 and -22311<=z<=-20511,-11710<=x<=-9550 and -21981<=z<=-19691]
def cases(source):
 f=Path(source)/'tests/v3/blast/three-machines.txt'
 assert sha(f)=='19117c31b7d4d14837a6a2b8bcdaF82e699ded2f6891ed3f624e71fc8fceded9'.lower()
 allkeys,labels=expanded(f)
 assert labels['gate']==12211 and labels['lighter']==10790
 root=allkeys[:12211]
 assert root[-55:]==['D']*3+['W+SHIFT']*44+['D']*8
 overlap=root[:-55]+['D']*4+['W+SHIFT']*44+['D']*7
 for pos,prefix in [('door',root),('overlap',overlap)]:
  for via,action in [('E',['E']),('M',keys('TAB - S - S - S - ENTER - ENTER - ENTER'))]:
   cmds=prefix+action+['-']*80+['D']*65+['-']*3
   snaps=set(range(12209,12227))|set(range(12227,12288,4))|set(range(12288,len(cmds)+1))
   if pos=='door' and via=='M':snaps=set(range(12209,12228))|{12250,12288,len(cmds)}
   if pos=='door' and via=='E':snaps.update(range(12145,12186))
   yield pos+via,cmds,snaps
 non=overlap[:];non[10790+8:10790+14]=['-']*6
 for via,action in [('E',['E']),('M',keys('TAB - S - S - S - D - ENTER - ENTER - ENTER'))]:
  cmds=non+action+['-']*20
  yield 'empty'+via,cmds,set(range(12211,12211+len(action)+4))|{len(cmds)}
if __name__=='__main__':
 t=Trial(*sys.argv[1:]);t.runall(list(cases(t.src)))
