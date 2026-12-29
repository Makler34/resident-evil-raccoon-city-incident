"""Added controls for RC04. Run in a new directory, without modifying an installation.
python -B first_play.py Game NEW_DIRECTORY
"""
from pathlib import Path
import sys, csv, json, shutil, tempfile, subprocess, hashlib, struct, itertools
HERE=Path(__file__).parent.resolve()
def digest(p):
    with p.open('rb') as f: return hashlib.file_digest(f,'sha256').hexdigest()
def require(value,*args):
    if not value: raise AssertionError(args)
def save(p,fields,rows):
    with p.open('x',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f,delimiter='\t',lineterminator='\n');w.writerow(fields);w.writerows(rows)
def keys(p):
    seq=[]
    for line in p.read_text('utf-8-sig').splitlines():
        if line.strip() and not line.startswith('#'):
            n,k,*_=line.split()
            seq.extend([k]*int(n))
    return seq
def tape(p,seq):
    with p.open('x',encoding='ascii')as f:
        for k,it in itertools.groupby(seq):
            print(len(list(it)),k,file=f)
def background(root):
    # Read the base image supplied with the game. The two brick strips at
    # issue have no overlay animation, no player, no target and no HUD.
    raw=(root/'data/rooms.pack').read_bytes()
    require(raw[:4]==b'RPD3','pack')
    idx=4
    def u32():
        nonlocal idx
        n=struct.unpack_from('<I',raw,idx)[0];idx+=4
        return n
    def blob():
        nonlocal idx
        count=u32()
        idx+=count
        return memoryview(raw)[idx-count:idx]
    for _ in range(u32()):
        room=u32()
        blob()
        for cut in range(u32()):
            pic=blob()
            blob()
            if room==0x105 and cut==4:
                require(len(pic)==320*240*4,'R105/04')
                return bytes(pic)
    raise ValueError('missing F12/R105/04')
def wall(pic):
    # Integer bilinear interpolation 320x240 -> 960x720, same pixel centres as the game.
    def lerp(a,b,w):return (a*(256-w)+b*w)>>8
    for y in range(310,461):
        j=(y+2)//3-1;wy=(y+2)%3*85
        for x in range(792,891):
            i=(x+2)//3-1;wx=(x+2)%3*85
            off=(j*320+i)*4
            for c in range(3):
                a=off+c
                yield lerp(lerp(pic[a],pic[a+4],wx),lerp(pic[a+1280],pic[a+1284],wx),wy)
def brick_counts(path,region):
    buf=path.read_bytes()
    require(buf[:2]==b'BM'and struct.unpack_from('<iiHH',buf,18)==(960,-720,1,32),'BMP format')
    first=struct.unpack_from('<I',buf,10)[0]
    hits=[0,0];i=0
    for y in range(310,461):
        p=first+4*(960*y+792)
        for x in range(792,891):
            if buf[p:p+3]!=region[i:i+3]: hits[int(x>=830)]+=1
            i+=3;p+=4
    return hits
def execute(app,dst,story,p,out):
    dst.mkdir(parents=True,exist_ok=False)
    with tempfile.TemporaryDirectory(dir=out)as tmp:
        tmp=Path(tmp);local=tmp/'G';local.mkdir()
        for file in ('City.exe','Raccoon City.exe'):
            shutil.copyfile(app/file,local/file)
            require(digest(app/file)==digest(local/file),'copy',file)
        for folder in ('data','codecs'): shutil.copytree(app/folder,local/folder)
        work=tmp/'log'
        subprocess.run([local/'City.exe','--new',story,'--intro','--input',p,'--out',work],
                       cwd=local,timeout=240,check=True,creationflags=subprocess.CREATE_NO_WINDOW)
        for f in work.glob('*.bmp'):shutil.copyfile(f,dst/f.name)
        with (work/'trace.tsv').open(encoding='utf-8-sig')as f:rows=list(csv.DictReader(f,delimiter='\t'))
        (dst/'hashes.json').write_text(json.dumps({f.name:digest(f) for f in work.glob('*')if f.is_file()},indent=2),encoding='utf8')
        return rows
def keep(dst,rows,which):
    names='tick room cut x y z yaw hp keys page mode event target flags inventory ribbons locks enemies actor_state pose cast'.split()
    save(dst/'sample.tsv',names,([r[n]for n in names]for r in rows if which(r)))
def main(app,out):
    out.mkdir(exist_ok=False,parents=True)
    identity={a:digest(app/a)for a in ['City.exe','Raccoon City.exe','data/rooms.pack']}
    (out/'identity.json').write_text(json.dumps(identity,indent=2),encoding='utf8')
    results=[]
    def record(label,ok,*why):
        results.append([label,int(ok),' '.join(map(str,why))])
        print(label,'PASS' if ok else 'FAIL',*why,flush=True)
    yard=HERE/'inputs/yard.txt'
    region=bytes(wall(background(app)))
    rows=[]
    for story in ['AB','BA']:
        d=out/('yard-'+story)
        r=execute(app,d,story,yard,out)
        events=[x['event']for x in r]
        keep(d,r,lambda x:x['event']or x['room']=='105' and x['cut']in ('3','4','5'))
        window=[t for t,x in enumerate(r)if x['room']=='105' and x['cut']=='4']
        frames=sorted(int(p.stem[1:])for p in d.glob('t*.bmp')if int(p.stem[1:])in window)
        ok=len(frames)>=8 and 9459 in frames and any(t<9107 for t in frames)
        for t in frames:
            count=brick_counts(d/f't{t}.bmp',region)
            slots={pair.split(':')[0] for pair in r[t]['enemies'].strip(',').split(',')if pair}
            ok=ok and not any(count) and {'1','2','3'}<=slots
            rows.append([story,t,*count,r[t]['enemies'],r[t]['actor_state']])
        record(story+'-wall',ok,len(frames),'frames',sum(i[2]+i[3]for i in rows if i[0]==story),'unexpected pixels')
        expected=['door-572','enter-108','door-230','enter-105','unlock-156','door-532','enter-103','door-148','enter-105']
        j=0
        for e in events:
            if j<len(expected)and e==expected[j]:j+=1
        record(story+'-lock156',j==len(expected)and events.count('unlock-156')==1 and r[-1]['room']=='105' and '156'in r[-1]['locks'].split(',') and r[-1]['page']=='0',j,'events')
    save(out/'wall.tsv','story tick changed_left changed_right enemies actor_state'.split(),rows)
    # Check first legal tick after a door. The control route reaches 4466 without saving.
    seq=keys(yard)
    for scenario,k,hold in [('held','W+SHIFT',True),('action-held','W+SHIFT+E',True),('released','-',False)]:
        path=out/(scenario+'.txt')
        tape(path,seq[:4009]+['W+SHIFT+E']*3+[k]*200)
        d=out/scenario
        r=execute(app,d,'AB',path,out)
        keep(d,r,lambda x:int(x['tick'])>=4009)
        before=r[4190];after=r[4191]
        ok=r[4010]['event']=='door-4466'and r[4177]['event']=='enter-100' and after['room']=='100'
        ok=ok and all(x['page']=='0'and not x['event'].startswith('door-')for x in r[4177:])
        point=lambda x:(x['x'],x['z'])
        if hold:ok=ok and point(before)!=point(after) and after['mode']=='2'
        else:ok=ok and all(point(x)==point(before)for x in r[4191:])
        record('door-'+scenario,ok,point(before),point(after),after['mode'])
    require(all(digest(app/n)==v for n,v in identity.items()),'build changed')
    save(out/'results.tsv',['scenario','pass','observed'],results)
    return 0 if all(i[1] for i in results)else 1
if __name__=='__main__':sys.exit(main(*(Path(p).resolve()for p in sys.argv[1:])))
