"""Import the supplied SLUS-00923 weapon records and CORE00 effect tiles."""
from pathlib import Path
import struct
from disc import d3, u32, members

out = Path(__file__).resolve().parents[1] / 'data'

def weapons():
    exe = d3.read('SLUS_009.23')
    base = u32(exe,24) - 2048
    groups = []
    for item in (1,3,4,18,19):
        # Pl_wep_data[0] -> 32 byte records, containing a pointer to a
        # table of per-target damage records packed into 10/5/5 bit fields.
        p = u32(exe,0x8e3b4) - base + 32*(item-1)
        assert p == 0x8e134 + 32*(item-1)
        by_enemy = u32(exe,p+28) - base
        for enemy in range(16,64):
            offset = u32(exe,by_enemy+4*(enemy-16)) - base + 8*(item-1)
            assert offset>0
            raw,cnt,kind = struct.unpack_from('<IHH',exe,offset)
            unpack = lambda word,bits: [(word>>i*bits) & ((1<<bits)-1) for i in range(3)]
            groups.append((item,enemy,*struct.unpack_from('<6h3H',exe,p+6),
                           *unpack(raw,10),*unpack(cnt,5),*unpack(kind,5)))
    assert next(g for g in groups if g[:2]==(3,30))[-9:-6]==(16,14,13)
    (out/'weapons.tsv').write_text(''.join('\t'.join(map(str,g))+'\n' for g in groups), encoding='ascii', newline='\n')

def fragments():
    # Keep one normal per original polygon, before GT4 triangulation.
    exe = d3.read('SLUS_009.23')
    distances = struct.unpack_from('<30h',exe,0x89288+60)
    with (out/'barrel_parts.tsv').open('w',encoding='ascii',newline='\n') as f:
        print(*distances,sep='\t',file=f)
        for room,slot in ((0x103,1),(0x108,0)):
            r = members(d3.read(f'CD_DATA/STAGE1/R{room:03X}.ARD'))[8]
            tmd = u32(r,u32(r,48)+8*slot+4)
            base = tmd+u32(r,tmd)+8
            _,norms,n,tri,quad,poly = struct.unpack_from('<6I',r,base+24)
            for size,count,offset in ((3,poly&65535,tri),(4,poly>>16,quad)):
                for i in range(count):
                    start = base+offset+i*size*4
                    first = r[start+(7 if size==3 else 10)]
                    assert first<n
                    xyz = struct.unpack_from('<3h',r,base+norms+8*first)
                    print(room,size,*xyz,sep='\t',file=f)

def effects():
    esp = d3.read('CD_DATA/ETC/CORE00.ESP')
    tim = d3.read('CD_DATA/ETC/CORE00.TIM')
    cx,cy,cw,ch = struct.unpack_from('<4H',tim,12)
    pixels = u32(tim,8)+8
    px,py,pw,ph = struct.unpack_from('<4H',tim,pixels+4)
    clips = [(0,0,14),(1,0,3),(1,8,4),(1,13,8),(2,0,8),(2,9,8)]
    raw = bytearray(struct.pack('<4sI',b'ESP1',len(clips)))
    for index,(effect,start,n) in enumerate(clips):
        p = u32(esp,len(esp)-4*(esp[:16].index(effect)+1))
        count,tiles,clut,page = struct.unpack_from('<4H',esp,p)
        assert start+n<=count and cx==(clut&63)*16 and cy<=(clut>>6)<cy+ch
        colors = struct.unpack_from('<16H',tim,20+2*cw*((clut>>6)-cy))
        assert not colors[0]
        raw += struct.pack('<II16H',0x40000+index,n,*colors)
        for k in range(start,start+n):
            frame,layers,duration,side = struct.unpack_from('<4B',esp,p+8+8*k)
            assert frame<tiles and layers==1 and duration>0 and side%2==0
            u,v,x,y = struct.unpack_from('<BBbb',esp,p+8+8*count+4*frame)
            u += ((page&15)*64-px)*4
            v += ((page&16)<<4)-py
            assert u>=0 and v>=0 and u%2==0 and u+side<=pw*4 and v+side<=ph
            raw += struct.pack('<Bbb',side,x,y)
            for row in range(v,v+side):
                pos = pixels+12+row*pw*2+u//2
                raw += tim[pos:pos+side//2]
    raw += struct.pack('<I',0)
    (out/'combat.pack').write_bytes(raw)
if __name__ == '__main__':
    weapons()
    fragments()
    effects()
