"""RE3 R103 prop 1 and R108 prop 0 from their own RDT/TIM. No merged donors."""
from pathlib import Path
import props as p
from formats import d3,members,u32,pack,put,struct
out=Path(__file__).resolve().parent
if out.name=='tools':out=out.parent
out=out/'data'
pack.extend(b'RPO1');put('I',4)
with (out/'barrels.tsv').open('w',encoding='utf8') as report:
    p.report=report
    for key,idx in [(0x103,1),(0x108,0)]:
        r=members(d3.read(f'CD_DATA/STAGE1/R{key:03X}.ARD'))[8]
        assert idx<r[2]
        tim,tmd=struct.unpack_from('<2I',r,u32(r,48)+8*idx)
        assert tim and tmd
        g=tmd+u32(r,tmd)
        print(hex(key),idx,tim,tmd,u32(r,g+4))
        assert u32(r,g+4)==2
        # The offsets in both descriptors share the first descriptor's base.
        p.emit(key*256+idx,r,g+8,tim)
        alt=bytearray(r)
        alt[g+8:g+32]=r[g+32:g+56]
        p.emit(100000+key*256+idx,alt,g+8,tim)
(out/'barrels.pack').write_bytes(pack)
print(len(pack),'bytes')
