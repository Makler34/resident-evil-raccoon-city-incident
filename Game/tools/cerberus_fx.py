"""Reproduce the PS1 RE2 EM20 particles for the F2 weapon experiments."""
from pathlib import Path
import struct,zlib
from formats import d2,d2b,u32

def build():
    root=Path(__file__).resolve().parents[1]
    b=d2.read('COMMON/DATA/CORE00.ESP')
    tex=d2.read('COMMON/DATA/CORE01.TIM')
    assert tex==d2b.read('COMMON/DATA/CORE01.TIM') and len(tex)==65536
    states=[]
    # CONFIG.C:370-372. The raw TIM occupies VRAM 896,256 at 128x256.
    # Its CLUT is separate. Verify all rows against both local PS1 captures.
    for save in ('leon-147600','claire-190750'):
        state=zlib.decompress((root.parent/'research'/(save+'.z')).read_bytes())
        vb=state.index(tex[5120:5376])-2048*(256+20)-896*2
        assert all(state[vb+2048*(256+r)+1792:vb+2048*(257+r)]==tex[r*256:r*256+256] for r in (3,20,45,94,124,170,193,201))
        states.append(state[vb:vb+2048*512])
    raw=bytearray(struct.pack('<4sI',b'ESP1',4))
    for token,effect,shift,keys in ((0x50000,6,0,range(3)),(0x50001,6,0,range(4,7)),(0x50002,4,1,range(8)),(0x50003,5,0,range(10))):
        a=u32(b,len(b)-4-4*b[:8].index(effect))
        n,k,clut,page=struct.unpack_from('<4H',b,a)
        off=((clut>>6)+shift)*2048+(clut&63)*32
        colors=states[0][off:off+32]
        assert colors==states[1][off:off+32] and any(colors) and not any(colors[:2])
        raw+=struct.pack('<2I',token,len(keys))+colors
        for i in keys:
            frame,layers,duration,side=struct.unpack_from('<4B',b,a+8+i*8)
            assert frame<k and layers==duration==1 and side%2==0
            u,v,x,y=struct.unpack_from('<2B2b',b,a+8+n*8+4*frame)
            u+=((page&15)*64-896)*4
            assert u%2==0 and 0<=u<=512-side and 0<=v<=256-side
            raw+=struct.pack('<Bbb',side,x,y)
            for row in range(v,v+side):
                p=row*256+u//2
                raw+=tex[p:p+side//2]
    (root/'data'/'cerberus-fx.pack').write_bytes(raw)
if __name__=='__main__':build()
