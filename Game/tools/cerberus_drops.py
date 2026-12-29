"""FIELD-01: read ESP 00 clips and their two original CLUTs from local media."""
from pathlib import Path
from formats import d2,d2b,d3,u16,u32
import struct,zlib

ROOT=Path(__file__).resolve().parents[1]
def export():
    out=bytearray(struct.pack('<4sI',b'ESP1',4))
    for old in (True,False):
        disc=d2 if old else d3
        esp=disc.read('COMMON/DATA/CORE00.ESP' if old else 'CD_DATA/ETC/CORE00.ESP')
        tex=disc.read('COMMON/DATA/CORE01.TIM' if old else 'CD_DATA/ETC/CORE00.TIM')
        p=u32(esp,len(esp)-4*(esp[:8].index(0)+1))
        count,tiles,clut,page=struct.unpack_from('<4H',esp,p)
        assert count==36 and tiles==32
        if old:
            assert tex==d2b.read('COMMON/DATA/CORE01.TIM')
            saves=[]
            for stem in ('leon-147600','claire-190750'):
                state=zlib.decompress((ROOT.parent/'research'/(stem+'.z')).read_bytes())
                vb=state.index(tex[5120:5376])-2048*(256+20)-896*2
                saves.append(state[vb:vb+2048*512])
            start,px,py,row=0,896,256,256
        else:
            cx,cy,cw,ch=struct.unpack_from('<4H',tex,12)
            base=u32(tex,8)+8
            px,py,pw,ph=struct.unpack_from('<4H',tex,base+4)
            start,row=base+12,pw*2
        for drool in (False,True):
            pal=2 if drool else 0
            token=0x60000+2*int(old)+pal//2
            keys=range(24,29) if drool else range(14)
            if old:
                at=((clut>>6)+pal)*2048+(clut&63)*32
                colors=saves[0][at:at+32]
                assert colors==saves[1][at:at+32]
            else:
                at=20+2*(cw*((clut>>6)+pal-cy)+(clut&63)*16-cx)
                colors=tex[at:at+32]
            assert not any(colors[:2]) and any(colors[2:])
            out+=struct.pack('<2I',token,len(keys))+colors
            for key in keys:
                frame,n,delay,side=struct.unpack_from('<4B',esp,p+8+8*key)
                assert frame<tiles and n==1 and delay==(2 if key>=13 else 1)
                u,v,x,y=struct.unpack_from('<2B2b',esp,p+8+8*count+4*frame)
                u+=((page&15)*64-px)*4
                v+=((page&16)<<4)-py
                assert not u%2 and 0<=u<=row*2-side and 0<=v<=256-side
                out+=struct.pack('<Bbb',side,x,y)
                for k in range(side):
                    a=start+(v+k)*row+u//2
                    out+=tex[a:a+side//2]
    (ROOT/'data'/'cerberus-drops.pack').write_bytes(out)
    print('cerberus-drops.pack',len(out))
if __name__=='__main__':export()
