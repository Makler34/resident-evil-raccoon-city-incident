"""Selectable zombie meshes from original EMD, preserving the bone and texture associations."""
import ast,sys,struct,collections
from actions import d3,members,u16,u32,array,rooms,sha,save,out,sources
import formats
def parts(kind,variant,bones):
    selected=[(14,j) for j in range(bones)]
    def apply(bones,extras):
        assert len(bones)==len(extras)
        for bone,n in zip(bones,extras):selected[bone]=(13,n)
    # em10.c:206..221; em16.c:189..266,362..445.
    v=variant&7
    if kind==16:
        if v in (1,3):apply([0,2,5],[0,1,2])
        if v in (2,3):apply([8,9,10,12,13],[3,4,5,6,7])
    if kind==31:
        if v in (1,3):apply([0,2,4,1],[1,2,3,0])
        if v in (4,5):
            apply([0,2,4],[9,10,11])
            if v==5:apply([1],[0])
        if v in (6,7):apply(range(11),range(12,23))
        if v==7:apply([0,2,4],[23,24,25])
    if kind in (22,30):
        if v in (2,3):apply([0,2,4],[0,1,2])
        if v in (1,3,5):apply(range(6,11),range(3,8))
        if v in (4,5):apply([0,2,3,4,5],[8,9,10,11,12])
        if v in (6,7):apply([0,2,3,4,5],range(13,18))
        if v in (1,3,5,6,7):apply([1],[18])
    if kind==29:
        if v==2:apply([1],[11])
        if v==1:apply(range(11),range(11))
    return selected
def bindings():
    """Look up authored records at the offsets decoded by scenes.py. Reject stale or foreign offsets."""
    index=out/'spawns.tsv'
    if not index.exists():
        raise FileNotFoundError('Build data/spawns.tsv with tools/scenes.py first.')
    result=[]
    scripts={}
    for row in index.read_text(encoding='utf-8-sig').splitlines():
        room,pc,slot,kind,floor,x,y,z,yaw,bit=map(int,row.split('\t'))
        if room not in scripts:
            d=members(d3.read(f'CD_DATA/STAGE1/R{room:03X}.ARD'))[8]
            start=u32(d,72)
            scripts[room]=d[start:min(x for x in struct.unpack_from('<22I',d,8) if x>start)]
        seq=scripts[room]
        cmd=seq[pc:pc+24]
        if len(cmd)!=24 or (cmd[0],cmd[2],cmd[3],cmd[11])!=(0x7d,slot&255,kind,bit):
            raise ValueError(f'Spawn offset mismatch at R{room:03X}+{pc}')
        if struct.unpack_from('<3hH',cmd,12)!=(x,y,z,yaw) or cmd[8]!=(floor&255):
            raise ValueError(f'Spawn position mismatch at R{room:03X}+{pc}')
        # Sce_em_set initializes Add_dir to zero. Follow an immediate Work_set + Member_set(Add_dir).
        add=0
        if seq[pc+24:pc+27]==bytes([0x47,3,slot&255]) and seq[pc+28:pc+30]==bytes([0x40,21]):
            add=u16(seq,pc+30)
        result.append([room,pc,kind,cmd[10],u16(cmd,4),add])
    return result
def models():
    seen=set()
    for family,key,d,ed,em,leg,(path,i,k) in sources():
        if family!=1 or key>31 or key in seen:continue
        seen.add(key)
        tex=members(d3.read(path))[i-1]
        yield key,d,tex,array(d),u16(d,em+4)
def sections(d,a,types):
    for section,index in types:
        base=a[section]+8
        assert index<u32(d,base-4)
        v,n,c,t,q,np=struct.unpack_from('<6I',d,base+index*24)
        yield base,v,n,c&65535,t,q,np
def faces(t,q,np):
    for count,offset,length in [(np&65535,t,12),(np>>16,q,16)]:
        for i in range(count):
            yield offset+i*length,length

def manual_model(kind,var,d,tex,a,bones,binding):
    from actions import frames
    from formats import put,chunk,pack
    em=a[3]
    height=4096
    if kind==17 or (kind==29 and var==1) or (kind==31 and var in (6,7)):height=0xed4
    if u32(d,a[0]):
        assert binding==[(14,i)for i in range(bones)]
        formats.model(f'EMD{kind}.{var}',d,tex,a[2],em,a[14],a[0],True,[(d,a[2],em,0)])
        return height
    offsets=a[5] if kind==28 or kind==29 and var==1 or kind==31 and var in (6,7) else em
    rel=u16(d,em)
    parents=[-1]*bones
    for i in range(bones):
        count,offset=struct.unpack_from('<HH',d,em+rel+i*4)
        for child in d[em+rel+offset:em+rel+offset+count]:
            assert i<child<bones
            parents[child]=i
    assert -1 not in parents[1:]
    put('I',bones)
    for i,p in enumerate(parents):
        put('i6h',p,*struct.unpack_from('<3h',d,offsets+8+i*6),0,0,0)
    chunk(tex)
    palettes=(u32(tex,8)-12)//512
    width=u16(tex,u32(tex,8)+16)*2
    assert len(tex)==20+u32(tex,8)+width*256 and 2<=palettes<=6
    for i,(base,v,n,count,t,q,np) in enumerate(sections(d,a,binding)):
        assert count<=256
        put('I',count)
        for k in range(count):
            put('3h2BHB',*struct.unpack_from('<3h',d,base+v+8*k),i,i,0,0)
        put('I',(np&65535)+2*(np>>16))
        for ofs,length in faces(t,q,np):
            p=base+ofs
            ids=[d[p+j] for j in ([7,10,11]if length==12 else [10,11,14,15])]
            page=(d[p+6]&15)*128
            pal=(u16(d,p+2)>>6)-480
            assert max(ids)<count and 0<=pal<palettes
            for j in ([0,1,2]if length==12 else [0,1,2,1,3,2]):
                u=page+d[p+4*j];v=d[p+4*j+1]
                assert u<width
                put('BHBb',ids[j],u,v,pal)
    put('II',1,1)
    pack.extend(next(frames(d,a[2],em,0)))
    return height
def run():
    from formats import put,chunk,pack
    info=bindings()
    save('variants.tsv',info)
    models_to_emit=[]
    for kind,d,tex,a,bones in models():
        variants={v for room,pc,k,v,enemy_type,ad in info if k==kind and not v&8}
        if kind in (22,30,31,29):variants.update(range(8))
        if kind==16:variants.update(range(4))
        for var in sorted(variants):
            assert 0<=var<8
            token=0x10000+kind*256+var
            models_to_emit.append((token,kind,var,d,tex,a,bones,parts(kind,var,bones)))
    pack.clear()
    pack.extend(b'VAR1')
    put('I',len(models_to_emit))
    report=[]
    for token,kind,var,d,tex,a,bones,binding in models_to_emit:
        put('I',token)
        height=manual_model(kind,var,d,tex,a,bones,binding)
        report.append([token,kind,var,height,bones,(u32(tex,8)-12)//512,' '.join(f'{j}/{k}'for j,k in binding)])
    put('I',len(models_to_emit))
    for token,kind,var,d,tex,a,bones,binding in models_to_emit:
        put('II',token,bones)
        for base,v,n,count,t,q,np in sections(d,a,binding):
            put('I',count)
            for k in range(count):
                put('3h',*struct.unpack_from('<3h',d,base+n+k*8))
    save('variant-index.tsv',report,'token type variant scale bones palettes segments')
    (out/'variants.pack').write_bytes(pack)
    print(len(info),'spawn bindings',len(models_to_emit),'variants',len(pack),'bytes',sha(pack))
if __name__=='__main__':run()

