"""Convert authored room objects, hand meshes and texture pages to the shared model format."""
from formats import *
from pathlib import Path
import csv,hashlib
tools=Path(__file__).parent
out=tools.parent/'data'
def surface(raw,tim,remap):
    assert struct.unpack_from('<II',raw,tim)==(16,9)
    offset=u32(raw,tim+8)
    width,height=struct.unpack_from('<HH',raw,tim+16+offset)
    width*=2
    assert width<=384 and height<=256
    result=bytearray(1568+384*256)
    result[:20]=raw[tim:tim+20]
    struct.pack_into('<I',result,8,1548)
    for k,index in enumerate(remap):
        assert (k<3 and 0<=index<(offset-12)//512)
        src=tim+20+index*512
        result[20+k*512:532+k*512]=raw[src:src+512]
    for j in range(height):
        src=tim+20+offset+j*width
        result[1568+j*384:1568+j*384+width]=raw[src:src+width]
    return result
def hand(raw,tim):
    # The hand and base page come from the resident Jill PLD.
    pl=d3.read('CD_DATA/PLD/PL00.PLD')
    texture=surface(pl,array(pl)[-1],[0,1,2])
    offset=u32(raw,tim+8)
    w,h=struct.unpack_from('<HH',raw,tim+16+offset)
    assert w==28 and h==32
    # Remap the weapon palette into the free third slot for the small patch.
    texture[1044:1556]=raw[tim+20:tim+532]
    for j in range(h):
        src=tim+20+offset+j*56
        tgt=1568+(j+224)*384+200
        texture[tgt:tgt+56]=raw[src:src+56]
    return texture
def emit(token,r,base,tim):
    verts,_,count,tri,quad,poly=struct.unpack_from('<6I',r,base)
    count&=65535
    assert 0<count<=256
    points=[struct.unpack_from('<3h',r,base+verts+i*8) for i in range(count)]
    faces=[];colors=[]
    for size,n,uv in [(3,poly&65535,tri),(4,poly>>16,quad)]:
        for i in range(n):
            pos=base+uv+i*size*4
            ids=[r[pos+a] for a in ((7,10,11) if size==3 else (10,11,14,15))]
            assert max(ids)<count
            pal=(u16(r,pos+2)>>6)-480
            page=(r[pos+6]&15)*128
            if pal not in colors:colors.append(pal)
            clut=colors.index(pal)
            if token<256:clut=2 if page+r[pos]>=200 and r[pos+1]>=224 else pal
            face=[(ids[j],page+r[pos+4*j],r[pos+4*j+1],clut) for j in range(size)]
            assert all(p[1]<384 and 0<=p[3]<3 for p in face)
            faces.append(face[:3])
            if size==4:faces.append([face[1],face[3],face[2]])
    put('IIi6h',token,1,-1,*([0]*6))
    chunk(surface(r,tim,colors) if token>=256 else hand(r,tim))
    put('I',len(points))
    for p in points:put('3h2BHB',*p,0,0,0,0)
    put('I',len(faces))
    for face in faces:
        for p in face:put('BHBb',*p)
    put('II6hI3H',1,1,*([0]*10))
    print(token,count,len(faces),*[f'{min(xs)}..{max(xs)}' for xs in zip(*points)],sep='\t',file=report)
if __name__=='__main__':
    rows=[list(map(int,r.split())) for r in (tools/'transforms.tsv').read_text('utf-8-sig').splitlines() if r]
    pack.extend(b'RPO1');put('I',len(rows)+3)
    with (out/'bounds.tsv').open('w',encoding='utf8') as report:
        for row in rows:
            token=row[0]
            key,idx=divmod(token,256)
            r=members(d3.read(f'CD_DATA/STAGE1/R{key:03X}.ARD'))[8]
            assert idx<r[2]
            tim,tmd=struct.unpack_from('<2I',r,u32(r,48)+8*idx)
            assert tim and tmd
            g=tmd+u32(r,tmd)
            assert u32(r,g+4)==1
            emit(token,r,g+8,tim)
        for id in (1,3,4):
            r=d3.read(f'CD_DATA/PLD/PL00W{id:02X}.PLW')
            offs=array(r)
            emit(id,r,offs[7]+8,offs[8])
    (out/'objects.tsv').write_bytes((tools/'transforms.tsv').read_bytes())
    (out/'objects.pack').write_bytes(pack)
    print(len(rows),'room models + 3 hand meshes,',len(pack),'bytes',hashlib.sha256(pack).hexdigest())
