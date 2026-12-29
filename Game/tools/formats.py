"""Readers from local Demo1.3.3/sources/assets.py. Only Jill and original game models."""
from disc import *
pack=bytearray()
def u16(b,i):return struct.unpack_from('<H',b,i)[0]
def array(b):return struct.unpack_from('<%dI'%u32(b,4),b,u32(b,0))
def sld(b):
 n=u32(b,0);stream=bytearray();i=4
 for _ in range(n):
    k=b[i];i+=1
    if k&128:
        k&=127;stream+=b[i:i+k];i+=k
    else:
        z=k*256+b[i];i+=1
        for j in range((z>>11)+2):stream.append(stream[-4-(z&2047)])
 assert stream[:2]==b'\20\0' and u32(stream,4)==9
 return stream
def sld2(src):
 # RE2 tools/sld/sld.c. Stream header, literal runs and 2 KiB history.
 n=u32(src,0);stream=bytearray();i=6
 while True:
    c=src[i];i+=1
    if c==255:break
    k=c&15
    if c&16:
        size=16-k
        if not k:size+=src[i];i+=1
        stream.extend(src[i:i+size]);i+=size
    else:
        dist=2048-((c>>5)*256+src[i]);i+=1
        size=k+3
        if k==15:size+=src[i];i+=1
        for _ in range(size):stream.append(stream[-dist])
 assert len(stream)==n and stream[:2]==b'\x10\0', (n,len(stream))
 return stream

def put(fmt,*v):pack.extend(struct.pack('<'+fmt,*v))
def chunk(data):put('I',len(data));pack.extend(data)

def model(label,b,tex,edd,emr,mesh,skin,ds,clips):
 rel,frm,bones,stride=struct.unpack_from('<4H',b,emr)
 assert 1<=bones<=17
 print(label,bones,rel,frm,stride)
 parents=[-1]*bones
 for i in range(bones):
    count,offset=struct.unpack_from('<HH',b,emr+rel+i*4)
    for child in b[emr+rel+offset:emr+rel+offset+count]:
        assert child>i and child<bones
        parents[child]=i
 assert -1 not in parents[1:]
 put('I',bones)
 mask=u32(b,skin) if skin else 0
 ptr=skin+8

 for i,p in enumerate(parents):
    put('i',p)
    off=struct.unpack_from('<3h',b,emr+8+i*6)
    bias=struct.unpack_from('<3h',b,skin+u16(b,skin+4)+i*6) if skin else (0,0,0)
    put('6h',*off,*bias)
 chunk(tex)
 base=mesh+(8 if ds else 12)
 prims=0
 for i in range(bones):
    if ds:
        v,n,c,t,q,np=struct.unpack_from('<6I',b,base+i*24)
        c&=65535
    else:
        v,c,n,nv,_,_,_=struct.unpack_from('<7I',b,base+i*56)
    weights={}
    if mask&(1<<i):
        links=struct.unpack_from('<3H',b,ptr)
        for group,offset in enumerate(links):
            if not offset:continue
            ix=ptr+offset
            while b[ix]!=255:
                a,m=b[ix:ix+2];ix+=2
                if group==2:
                    for j in range(3):
                        vid,w=b[ix:ix+2];ix+=2
                        weights[vid]=a,m,w
                else:
                    for vid in b[ix:ix+m*3]:
                        if vid==255:continue
                        if group==0: weights[vid]=a,a,0
                        else:weights[vid]=weights[vid][0],a,64
                    ix+=m*3
        ptr+=8
        assert set(range(c))<=weights.keys(),(label,i,c,len(weights))
    put('I',c)
    for k in range(c):
        pos=struct.unpack_from('<3h',b,base+v+8*k)
        a,h,w=weights.get(k,(i,i,0))
        # SKIN uses the same fixed-point weights on mesh zero as on
        # every other mesh. Group 1 is the half sum (64 << 5).
        w*=32
        assert a<bones and h<bones and w<=4096
        put('3h2BHB',*pos,a,h,w,int(bool(weights)))
    tris=[]
    for face in [3,4]:
        if ds:
            num=np&65535 if face==3 else np>>16
            uv=base+(t if face==3 else q)
        else:
            _,_,_,_,inds,num,uv=struct.unpack_from('<7I',b,base+i*56+28*(face-3))
            uv+=base
        for z in range(num):
            start=uv+4*face*z
            if ds:
                ids=[b[start+a] for a in ([7,10,11] if face==3 else [10,11,14,15])]
            else:
                ids=[u16(b,base+inds+z*face*4+4*j+2) for j in range(face)]
            assert max(ids)<c,(label,i,c,ids)
            page=(b[start+6]&15)*128
            pal=(u16(b,start+2)>>6)-480
            assert pal in (0,1,2),(label,i,pal)
            points=[(ids[j],page+b[start+4*j],b[start+4*j+1],pal) for j in range(face)]
            assert max(x[1] for x in points)<384
            tris.append(points[:3])
            if face==4:tris.append([points[1],points[3],points[2]])
    put('I',len(tris));prims+=len(tris)
    for tri in tris:
        for point in tri:put('BHBb',*point)
 print('triangles',prims)
 put('I',len(clips))
 write_clips(label,ds,clips,bones)
def write_clips(label,ds,clips,bones):
 disc3=ds
 for clip in clips:
    src,ed,em,index=clip[:4]
    legs=len(clip)>4
    ds = disc3 or legs
    count,seq=struct.unpack_from('<2H',src,ed+index*(8 if ds else 4))
    fr0=u16(src,ed+index*8+4) if ds else 0
    assert 0<count<400,(label,index,count)
    put('I',count)
    for j in range(count):
        ref=(u16 if ds else u32)(src,ed+seq+j*(2 if ds else 4))
        frame=(ref&(255 if ds else 4095))+fr0
        pos=em+u16(src,em+2)+frame*u16(src,em+6)
        if ds:
            x,y,z,height=struct.unpack_from('<4h',src,pos)
            ox=oz=0
        else:
            ox,height,oz,x,y,z=struct.unpack_from('<6h',src,pos)
        # Keep translation in PS1 units. Spd_get takes consecutive differences at runtime.
        put('6hI',height,ox,oz,x,y,z,ref)
        bit=pos+(8 if ds else 12)
        for a1 in range((9 if legs else bones)*3):
            k1=(12*a1)//8
            v=(u16(src,bit+k1)>>(12*a1%8))&4095
            put('H',v)
        if legs:
            led,lem,li=clip[4:]
            nc,ofs,base=struct.unpack_from('<3H',src,led+li*8)
            assert nc==count and bones==15
            rec=lem+(u16(src,lem+2)&~3)+(base+src[led+ofs+2*j])*32
            # Leg_ik_kan: two sets of four 12-bit angles, then targets in eighths.
            v=int.from_bytes(src[rec+8:rec+20],'little')
            for side in range(2):
                angles=[(v>>(12*(side*4+q)))&4095 for q in range(4)]
                put('9H',0,angles[0],0,0,0,0,*angles[1:])
            pack.extend(src[rec+20:rec+32])
def stairs(room):
 # room.c Rbj_set. Bit 16 attaches the nine upper body joints, bit 24 the lower body.
 rbj=members(d3.read('CD_DATA/STAGE1/'+room+'.BIN'))[0]
 links={}
 for i in range(rbj[4]):
    kan,edd=struct.unpack_from('<II',rbj,u32(rbj,0)+8*i)
    links[u32(rbj,kan)]=(edd,kan+4)
 top=links[1<<16];low=links[1<<24]
 assert u16(rbj,top[1]+4)==9 and u16(rbj,low[1]+4)==7
 return [(rbj,*top,i,*low,i%4) for i in (0,1,2,3,12,13,14,15)]

def player(d,p,ds):
 b=d.read(p+'.PLD');w=d.read(p+'W00.PLW')
 u=array(b);o=array(w)
 weapon=lambda ix:(w,o[0],o[1],ix)
 base=lambda ix:(b,u[0],u[1],ix)
 clips=[weapon(i) for i in range(9)]
 if ds:clips += [weapon(9),weapon(10),base(0),weapon(11),weapon(12)] + stairs('R114')
 else:clips += [base(0),base(9),base(1),base(0),base(0)] + stairs('R114')
 if ds:
    # Separate reference run for a previously recorded R114 approach.
    # This clip is only used by the recorded-input test, never selected by normal play.
    ref=d3.read(p+'W04.PLW')
    k=array(ref)
    clips+=[(ref,k[0],k[1],1)]
 # The run-up sequence (including IK foot targets) differs on the upper flight.
 clips += stairs('R118')
 if not ds:clips+=steps2(d,int(p[2]))
 model(p,b,b[u[-1]:u32(b,0)],u[0],u[1],u[2],u[3] if ds else 0,ds,clips)

def collection(d,p,ds):
 # Every native PLD and compatible PLW sequence. Some RE2 .PLW slots are empty.
 table=[]
 def append(b,ed,em,bank,legs=None):
    total=u16(b,ed+2)//(8 if ds else 4)
    for k in range(total):
        x=(b,ed,em,k)
        if legs:
            low,kan=legs
            assert u16(b,low+8*k)==u16(b,ed+8*k),(p,bank,k)
            x+=low,kan,k
        table.append((bank,k,int(bool(legs)),x))
 b=d.read(p+'.PLD');t=array(b)
 append(b,t[0],t[1],-1)
 parent,stem=p.rsplit('/',1)
 for path in sorted(directory(d,parent)):
    if not path.startswith(stem+'W')or not path.endswith('.PLW'):continue
    data=d.read(parent+'/'+path);t=array(data)
    if len(t)<2 or u16(data,t[1]+4)!=15:continue
    bank=int(path[5:7],16)
    append(data,t[0],t[1],bank)
    if ds and len(t)>6:
        append(data,t[5],t[6],bank,(t[2],t[3]))
 print('Animations',p,len(table))
 put('I',len(table))
 for b,k,part,clip in table:
    put('iII',b,k,part)
    write_clips(p,ds,[clip],15)

