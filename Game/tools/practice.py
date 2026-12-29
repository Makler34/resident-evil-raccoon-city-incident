"""Pack the supplied EMS/BIN actors and EDD/EMR motion banks for F2.
The two CDEMD archive indices are read from each matching PS-X executable.
"""
from pathlib import Path
import csv,hashlib,struct,collections
a=Path(__file__).resolve().parents[1]/'data'
f=a/'f2'
# Omit arena controllers, opening-only limbs, props, mounted attacks and G5.
# Emit the identical exclusion table for the runtime reader of older banks.
excluded={2:{0x23,0x2c,0x2d,0x2f,0x36,0x37},
          3:{0x2d,0x30,0x33,0x37,0x38,0x39,0x3a,0x3b,0x3e,0x3f}}
from disc import d2,d2b,d3,directory,u32,members
from formats import u16,array
def sha(x):return hashlib.sha256(x).hexdigest()
def save(name,head,rows):
    p=a/name
    p.parent.mkdir(parents=True,exist_ok=True)
    with p.open('w',encoding='utf-8',newline='') as stream:
        w=csv.writer(stream,delimiter='\t',lineterminator='\n')
        if head:w.writerow(head.split())
        w.writerows(rows)
def actors2(all_sources=True):
    for side,(disc,fmt,base) in enumerate([(d2,'00748',570868),(d2b,'00756',570800)]):
        exe=disc.read(f'SLUS_{fmt[:3]}.{fmt[3:]}')
        for idx in (range(2) if all_sources else [side]):
            path=f'PL{side}/PLD/CDEMD{idx}.EMS'
            blob=disc.read(path)
            entries=[(sector*2048,size) for sector,size in struct.iter_unpack('<II',exe[base+idx*2700:base+idx*2700+2400])]
            assert len(entries)==300,len(entries)
            for k,(off,length) in enumerate(entries):
                if k%4!=3 or not length:continue
                kind=16+k//4
                texoff,texlen=entries[k-1]
                tex=blob[texoff:texoff+texlen]
                d=blob[off:off+length]
                assert len(d)==length and u32(d,4)==8,(idx,k,length,d[:8].hex())
                yield 2,kind,fmt,path,k,off,tex,d
def actors3():
    for stage in range(1,8):
        prefix=f'CD_DATA/STAGE{stage}'
        for file in sorted(directory(d3,prefix)):
            if not file.endswith('.BIN'):continue
            path=f'{prefix}/{file}'
            blob=d3.read(path)
            if u32(blob,4)>255:continue
            data=members(blob)
            off=2048
            for i,d in enumerate(data):
                tag=blob[12+8*i:16+8*i]
                if not tag[0] and not tag[1] and 0<tag[3]<128:
                    assert u32(d,4)>=15,(path,i,tag,d[:8].hex())
                    yield 3,tag[3],'00923',path,i,off,data[i-1],d
                off+=(len(d)+2047)&~2047
def groups(all_sources=False):
    acc=collections.defaultdict(dict)
    locs=[]
    for reader in (actors2(all_sources),actors3()):
        for game,em,disc,path,idx,off,tim,emd in reader:
            ht,hm=sha(tim),sha(emd)
            acc[game,em].setdefault((ht,hm),(disc,path,idx,tim,emd))
            locs.append([game,em,disc,path,idx,off,len(emd),ht,hm])
    return acc,locs
E2={0x4a:'Marvin Zombie',0x10:'Police Zombie',0x11:'Brad Zombie',0x12:'Male Zombie',0x13:'Female Zombie',0x15:'Test Subject Zombie',0x16:'Scientist Zombie',0x17:'Naked Zombie',0x18:'Civilian Zombie',0x1e:'Civilian Zombie',0x1f:'Civilian Zombie',0x20:'Cerberus',0x21:'Crow',0x22:'Licker',0x23:'Alligator',0x24:'Evolved Licker',0x25:'Giant Spider',0x26:'Baby Spider',0x27:'G Embryo',0x28:'G Adult',0x29:'Cockroach',0x2a:'Tyrant (Mr. X)',0x2b:'Super Tyrant',0x2c:'Tyrant Claws (part)',0x2d:'Zombie Arms',0x2e:'Ivy',0x2f:'Vine',0x30:'William Birkin G1',0x31:'William Birkin G2',0x33:'William Birkin G3',0x34:'William Birkin G4',0x36:'William Birkin G5',0x37:'Birkin G5 Tentacle',0x39:'Poison Ivy',0x3a:'Giant Moth',0x3b:'Maggot'}
E3={**{i:'Male Zombie' for i in range(16,32)},0x11:'Female Zombie',0x12:'Heavy Zombie',0x13:'Female Zombie',0x14:'Police Zombie',0x18:'Naked Zombie',0x1b:'Scientist Zombie',0x1c:'Female Zombie',0x1d:'Police Zombie',0x20:'Cerberus',0x21:'Crow',0x22:'Hunter Beta',0x23:'Drain Deimos',0x24:'Hunter Gamma',0x25:'Giant Spider',0x26:'Baby Spider',0x27:'Larva',0x28:'Brain Sucker',0x2d:'Zombie Arms',0x2f:'Marvin Zombie',0x30:'Grave Digger',0x32:'Sliding Worm',0x33:'Grave Digger (tunnels)',0x34:'Nemesis I',0x35:'Nemesis I (tentacle)',0x36:'Nemesis II',0x37:'Nemesis II Tentacle',0x38:'Nemesis III',0x39:'Nemesis III Tentacle',0x3a:'Nemesis II (script)',0x3b:'Nemesis I Tentacle',0x3e:'Helicopter',0x3f:'Helicopter'}
def en(g,k,rev,style):
    # The disc marker identifies a CDEMD archive, not a separate encounter or an English subtitle.
    suffix=('L'if rev==0 else'C') if g==2 else chr(65+rev)
    return f'{(E2 if g==2 else E3)[k]} {k:02X}-{suffix}{style+1}'
def category(g,k):
    if g==2:
        if k in (0x36,0x37):return 'excluded-G5'
        if k in (0x3e,0x3f):return 'prop'
        if k==0x2c:return 'part-script'
        if k in (0x26,0x27,0x3b):return 'small'
        if k in (0x23,0x28,0x2a,0x2b,0x30,0x31,0x33,0x34,0x3a):return 'boss'
        if k in E2:return 'enemy'
        return 'character'
    if k==0x2c:return 'body'
    if k==0x40:return 'character-static'
    if k in (0x37,0x39,0x3b):return 'part-attack'
    if k in (0x26,0x27,0x32):return 'small'
    if k in (0x3e,0x3f):return 'machine'
    if k==0x3a:return 'boss-script'
    if k in (0x30,0x33,0x34,0x35,0x36,0x38):return 'boss'
    if k in E3:return 'enemy'
    return 'character'
def styles(g,k):
    # Suffixes are mesh/texture selectors, not spawn numbers or story branches.
    if g==2:return range({0x12:4,0x1f:3}.get(k,1))
    return range({16:4,19:2,22:8,23:4,24:2,25:8,26:5,27:8,28:2,29:3,30:8,31:8}.get(k,1))
def extra(k,v,parts):
    def setbones(bones,vertices):
        assert len(bones)==len(vertices)
        for i,j in zip(bones,vertices):parts[i]=13,j
    # bio3_re/src/enemy/em10.c:224..265 and em16.c:267..479
    if k==0x17:
        if v&1:setbones([0,2,3,5,6],range(5))
        if v&2:setbones([8,9,10,12,13],range(5,10))
    if k==0x13 and v==1:setbones(range(15),range(15))
    if k==0x18 and v==1:setbones(range(11),[0,10,*range(1,10)])
    if k==0x19:
        if v in (1,3):setbones(range(6,11),range(4,9))
        if v==1:setbones([1],[1])
        if v==2:setbones([0,1,2,4],range(4))
        if v==6:setbones(range(11),range(19,30))
        if v==7:setbones(range(11),[9,30,*range(10,19)])
    if k==0x1a:
        if v in (1,3):setbones([1],[1])
        if v in (2,3):setbones([0,*range(2,11)],[0,*range(2,11)])
        if v==4:setbones(range(11),range(11,22))
    if k==0x1b:
        if v in (2,3):setbones([0,2,4],[1,2,3])
        if v in (3,5):setbones([1],[0])
        if v in (1,3,5):setbones(range(6,11),[15,16,12,18,14])
        if v in (1,4):setbones([1],[23])
        if v in (4,5):setbones([0,2,3,4,5],[17,19,20,21,22])
        if v in (6,7):setbones(range(11),range(4,15))
    return parts
import actions,formats,variants
def P(fmt,*args):return struct.pack('<'+fmt,*args)
def I(*v):return P(f'{len(v)}i',*v)
def sized(b):return I(len(b))+b
def U(fmt,d,o):return struct.unpack_from('<'+fmt,d,o)
def binding(g,k,v,d,o,nb):
    h=4096
    m=o[3 if g==3 else 2]
    if g==3:
        if k in (17,18) or (k,v) in ((25,6),(26,4),(29,1),(31,6),(31,7)):h=0xed4
        if k==0x2f:h=0xe86
        if k==28 or (k,v) in ((25,6),(26,4),(29,1),(31,6),(31,7)):m=o[5]
        return h,m,extra(k,v,variants.parts(k,v,nb))
    if k in (0x13,0x1e):h=3686
    return h,m,[(7,i)for i in range(nb)]
def model(g,k,v,d,tex,token,first):
    o=array(d);e=o[3 if g==3 else 2]
    rel,_,nb,_=U('4H',d,e)
    height,offsets,bindings=binding(g,k,v,d,o,nb)
    assert 1<=nb<=32,nb
    parents=[-1]*nb
    for i in range(nb):
        n,j=U('HH',d,e+rel+i*4)
        for t in d[e+rel+j:e+rel+j+n]:
            assert i<t<nb and parents[t]==-1,('skeleton',i,t,nb)
            parents[t]=i
    assert -1 not in parents[1:],('missing parent',parents)
    m=bytearray(I(nb));norm=bytearray(I(1,token,nb));flags=u32(d,o[0]) if g==3 else 0;skinptr=o[0]+8
    for i,p in enumerate(parents):
        bias=U('3h',d,o[0]+u16(d,o[0]+4)+6*i) if flags else (0,0,0)
        m+=P('i6h',p,*U('3h',d,offsets+8+6*i),*bias)
    palettes=(u32(tex,8)-12)//512
    width=u16(tex,u32(tex,8)+16)*2
    assert len(tex)==20+u32(tex,8)+width*256 and 1<=palettes<=6,('TIM',len(tex),width,palettes)
    m+=sized(tex);total=triangles=maxv=0
    for i,(section,num) in enumerate(bindings):
        base=o[section]+(8 if g==3 else 12)
        if g==3:
            vp,np,count,tp,qp,fc=U('6I',d,base+num*24);count&=65535;nc=count
        else:vp,count,np,nc=U('4I',d,base+num*56)
        weights={}
        if flags&(1<<i):
            for category,link in enumerate(U('3H',d,skinptr)):
                if not link:continue
                q=skinptr+link
                while d[q]!=255:
                    bone,amt=d[q:q+2];q+=2
                    if category==2:
                        for _ in range(3):
                            vid,w=d[q:q+2];q+=2
                            if vid!=255:weights[vid]=(bone,amt,w)
                    else:
                        for vid in d[q:q+amt*3]:
                            if vid==255:continue
                            weights[vid]=(bone,bone,0)if not category else(weights[vid][0],bone,64)
                        q+=amt*3
            skinptr+=8
            assert set(range(count))<=weights.keys(),('skin',i,count,len(weights))
        verts={};tri=bytearray()
        for sides in (3,4):
            if g==3:faces,uv=((fc&65535,tp) if sides==3 else (fc>>16,qp))
            else:indices,faces,uv=U('3I',d,base+num*56+28*(sides-3)+16)
            for fi in range(faces):
                pos=base+uv+4*sides*fi
                page=(d[pos+6]&15)*128
                pal=(u16(d,pos+2)>>6)-480
                assert 0<=pal<palettes,('CLUT',pal,palettes)
                if g==2 and k==0x12:
                    if i==8 and v&1:pal,page=2,256
                    if i!=8 and v&2:pal=2 if i in (11,14) else 3;page=128*pal
                if g==2 and k==0x1f and i not in (8,11,14):pal=v+1;page=128*pal
                pts=[]
                for j in range(sides):
                    if g==3:vi=ni=d[pos+((7,10,11) if sides==3 else (10,11,14,15))[j]]
                    else:ni,vi=U('2H',d,base+indices+4*(fi*sides+j))
                    assert vi<count and ni<nc,('ids',i,vi,count,ni,nc)
                    normal=d[base+np+8*ni:base+np+8*ni+6]
                    remap=verts.setdefault((vi,normal),len(verts))
                    tx=page+d[pos+4*j];ty=d[pos+4*j+1]
                    assert 0<=tx<width and remap<256,('tex',width,tx,remap)
                    pts.append(P('BHBb',remap,tx,ty,pal))
                tri+=b''.join(pts[:3])
                if sides==4:tri+=pts[1]+pts[3]+pts[2]
        maxv=max(maxv,len(verts));total+=len(verts)
        m+=I(len(verts));norm+=I(len(verts))
        for vi,normal in verts:
            b1,b2,w=weights.get(vi,(i,i,0))
            assert max(b1,b2)<nb and w<=128,('weights',nb,b1,b2,w)
            m+=P('3h2BHB',*U('3h',d,base+vp+8*vi),b1,b2,w*32,int(bool(weights)))
            norm+=normal
        triangles+=len(tri)//15
        m+=I(len(tri)//15)+tri
    assert len(first)==16+6*nb
    m+=I(1,1)+first
    return height,sized(m)+sized(norm),[nb,maxv,total,triangles,palettes,width]
def banks(g,d,token):
    o=array(d);rows=[];payload=bytearray(b'ACT1'+I(0));first=None
    for family in [1,2,3]:
        ix=family*2-int(g==2)
        ed,em=o[ix:ix+2]
        if em-ed<=4:continue
        n=u16(d,ed+2)//(8 if g==3 else 4)
        nb=u16(d,em+4)
        for move in range(n):
            num=u16(d,ed+move*(8 if g==3 else 4))
            if not num:continue
            if g==3:frames=b''.join(actions.frames(d,ed,em,move))
            else:
                formats.pack.clear()
                formats.write_clips(f'{token}:{family}:{move}',False,[(d,ed,em,move)],nb)
                frames=bytes(formats.pack[4:])
            size=16+6*nb
            assert len(frames)==num*size
            if first is None:first=frames[:size]
            rows.append([token,family,move,nb,num,ed,em,len(payload),sha(frames)])
            payload+=I(family,token,move,0,nb,num)+frames
    assert first
    struct.pack_into('<I',payload,4,len(rows))
    return first,payload,rows
def one(g,k,v,tex,d,var=None):
    token=g*1000000+k*1000+v
    first,motions,clips=banks(g,d,token)
    scale,modeldata,meta=model(g,k,v if var is None else var,d,tex,token,first)
    data=b'F2A1'+modeldata+motions
    return token,scale,data,clips,meta
def re2hits(disc,name,table):
    exe=disc.read(name)
    base=u32(exe,24)-2048
    for enemy in range(16,64):
        first=u32(exe,table+(enemy-16)*4)-base
        for form in range(2 if enemy==0x34 else 1):
            for i in range(19):
                pos=first+20*(i+19*form)
                dmg,sub,*heights=struct.unpack_from('<II6h',exe,pos)
                yield [enemy,form,i+1,*[(dmg>>j)&1023 for j in (0,10,20)],
                       *[(sub>>j)&7 for j in (0,3,6)],*[(sub>>j)&127 for j in (9,16,23)],*heights]
def re2hold(disc,name,side,table):
    # CDEMD overlay 100, Em29 Hold_tbl, 32 signed part transforms.
    sector,size=struct.unpack_from('<II',disc.read(name),table+100*8)
    source=disc.read(f'PL{side}/PLD/CDEMD{side}.EMS')
    assert size==7932 and 7464+32*14<=size
    start=sector*2048+7464
    return [[i,*row] for i,row in enumerate(struct.iter_unpack('<7h',source[start:start+32*14]))]

def produce():
    f.mkdir(exist_ok=True)
    records=[]
    acc,_=groups(True)
    total=0
    for (g,k),revs in sorted(acc.items()):
        if k in excluded[g]:continue
        cat=category(g,k)
        if cat in ('character','character-static','body','prop','excluded-G5'):continue
        for rev,(_,(_,_,_,tex,d)) in enumerate(revs.items()):
            for var in styles(g,k):
                sel=100*rev+var
                token,h,data,clips,meta=one(g,k,sel,tex,d,var)
                (f/f'{token}.pack').write_bytes(data)
                records.append([token,g,k,sel,h,en(g,k,rev,var)])
                total+=len(clips)
    save('f2/index.tsv','',records)
    hits=list(re2hits(d2,'SLUS_007.48',0x972c8))
    assert hits==list(re2hits(d2b,'SLUS_007.56',0x97284))
    save('f2/weapon2.tsv','',hits)
    hold=re2hold(d2,'SLUS_007.48',0,570868)
    assert hold==re2hold(d2b,'SLUS_007.56',1,570800+2700)
    save('f2/hold29.tsv','',hold)
    profile=Path(__file__).with_name('encounters.tsv').read_bytes()
    rows=[]
    for line in profile.splitlines():
        g,k=map(int,line.split()[:2])
        if k not in excluded[g]:rows.append(line)
    profile=b''.join(line+b'\n' for line in rows)
    ids={tuple(map(int,line.split()[:2]))for line in rows}
    assert ids=={tuple(r[1:3])for r in records}
    (f/'profile.tsv').write_bytes(profile)
    print('F2',len(records),'models',total,'actions',len(ids),'profiles')
    inc=a.parent/'src'/'practice_filter.inc'
    inc.parent.mkdir(parents=True,exist_ok=True)
    inc.write_text('// Generated by tools/practice.py\n'+
        ''.join(f'case (({g}<<8)|0x{k:02x}):\n' for g in sorted(excluded) for k in sorted(excluded[g]))+
        ' return true;\ndefault:return false;\n',encoding='ascii')

if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser()
    parser.add_argument('--output',type=Path,help='New root for a clean data/f2 and src/practice_filter.inc')
    args=parser.parse_args()
    if args.output:
        a=args.output/'data'
        a.mkdir(parents=True,exist_ok=False)
        f=a/'f2'
    produce()
