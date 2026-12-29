"""RE3 SLUS-00923. Read the general ESP 03 carrier texture and authored calls."""
from pathlib import Path
import struct
import sys
import hashlib
here=Path(__file__).resolve().parent
tools=here if (here/'disc.py').is_file() else next(p for p in (here.parent/'Game/tools',Path("E:/RC/Raccoon-City/Game/tools")) if (p/'disc.py').is_file())
sys.path.insert(0,str(tools))
from disc import d3,u32,members
out=here.parent/'data' if tools==here else here
root=Path('E:/RC/Raccoon-City')
sys.path.insert(0,str(root/'.local/re3-6c2d39bc5e/tools'))
from re3_spatial.scd import decode
def u16(b,k):return struct.unpack_from('<H',b,k)[0]
def smoke():
    esp=d3.read('CD_DATA/ETC/CORE00.ESP')
    tim=d3.read('CD_DATA/ETC/CORE00.TIM')
    p=u32(esp,len(esp)-4*(esp[:16].index(3)+1))
    count,tiles,clut,page=struct.unpack_from('<4H',esp,p)
    assert (p,count,tiles,clut,page)==(5020,73,16,0x7e11,0x1f)
    cx,cy,cw,ch=struct.unpack_from('<4H',tim,12)
    pixels=u32(tim,8)+8
    px,py,pw,ph=struct.unpack_from('<4H',tim,pixels+4)
    dx=((page&15)*64-px)*4
    dy=((page&16)<<4)-py
    assert (cx,cw,dx,dy)==((clut&63)*16,16,256,0)
    assert cy<=(clut>>6)<=(cy+ch-4)
    raw=bytearray(struct.pack('<4sI',b'ESP1',4))
    for variant in range(4):
        colors=struct.unpack_from('<16H',tim,20+2*cw*((clut>>6)-cy+variant))
        assert not colors[0] and all(c&32768 for c in colors[1:])
        raw+=struct.pack('<II16H',0x300+variant,16,*colors)
        for k in range(16):
            frame,layers,duration,side=struct.unpack_from('<4B',esp,p+8+8*k)
            assert frame==k and layers==duration==1 and side in (40,48,56)
            u,v,x,y=struct.unpack_from('<BBbb',esp,p+8+8*count+4*frame)
            u+=dx;v+=dy
            assert u+side<=pw*4 and v+side<=ph and u%2==0 and x==y==-side//2
            raw+=struct.pack('<Bbb',side,x,y)
            for row in range(v,v+side):
                pos=pixels+12+row*pw*2+u//2;raw+=tim[pos:pos+side//2]
    raw+=struct.pack('<I',0)
    (out/'smoke.pack').write_bytes(raw)
    print('smoke.pack',len(raw),hashlib.sha256(raw).hexdigest())
def emitters():
    rows=[]
    for room in (0x10d,0x101,0x100,0x102,0x103,0x104,0x105,0x106,0x107,0x108,0x109,0x10a,0x10c,0x110):
        blob=members(d3.read(f'CD_DATA/STAGE1/R{room:03X}.ARD'))[8]
        s=u32(blob,72)
        program=decode(blob[s:min(x for x in struct.unpack_from('<22I',blob,8) if x>s)])[0]
        for proc,script in enumerate(program):
            for pc,inst in script.items():
                if inst[0]==0x70 and inst[1]==3:
                    st,variant=inst[2:4]
                    size,x,y,z,yaw=struct.unpack_from('<H4h',inst,6)
                    rows.append((room,proc,pc,st,variant,size,x,y,z,yaw))
    assert len(rows)==50 and (259,2,1026,18,1,3072,-4867,-2000,23456,0) in rows
    (out/'smoke.tsv').write_text(''.join('\t'.join(map(str,row))+'\n' for row in rows),encoding='ascii')
    print('smoke.tsv',len(rows))
if __name__=="__main__":
    smoke()
    emitters()
