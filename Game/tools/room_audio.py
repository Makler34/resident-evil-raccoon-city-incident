"""Package complete user-supplied BGM files with their matching PCM banks, unchanged.
Neither optional instruments nor sequences are obtained from outside the room archives.
"""
from pathlib import Path
import struct,hashlib
from disc import d3,members,u32
out=Path(__file__).resolve().parents[1]/'data'
def controls():
    import sys
    sys.path.insert(0,'E:/RC/Raccoon-City/.local/re3-6c2d39bc5e/tools')
    from re3_spatial.scd import decode
    commands={}
    # Room-script gain and pan automation. Only the camera switch, never a
    # condition from a different branch of the script, supplies a cut index.
    for room,program in ((1,17),(4,20),(5,21),(7,49),(9,14),(10,8),(13,42)):
        b=members(d3.read(f'CD_DATA/STAGE1/R1{room:02X}.ARD'))[8];s=u32(b,72)
        code=decode(b[s:min(x for x in struct.unpack_from('<22I',b,8)if x>s)])[0][program]
        cut=None
        for pc,d in code.items():
            if d[0]==0x15:cut=struct.unpack_from('<h',d,4)[0]
            elif d[0]==0x1b:cut=None
            elif cut is not None and d[0]==0x78 and d[2]==0:
                commands[(room+256,cut,d[1],d[3]-1)]=(d[4],d[5])
    for room,pc in ((2,56),(3,198),(6,130),(8,98),(8,104),(9,426),(9,442),(10,452),(10,470),(16,270)):
        b=members(d3.read(f'CD_DATA/STAGE1/R1{room:02X}.ARD'))[8];s=u32(b,72)+pc
        d=b[s:s+6];assert d[0]==0x78 and not d[2]
        commands[(room+256,-1,d[1],d[3]-1)]=(d[4],d[5])
    with (out/'automix.tsv').open('w',encoding='utf8')as f:
        for index,value in sorted(commands.items()):print(*index,*value,sep='\t',file=f)
def collect():
    controls()
    entries={}
    report=[]
    for room in (0x10d,0x101,0x100,0x102,0x103,0x104,0x105,0x106,0x107,0x108,0x109,0x10a,0x10c,0x110):
        file=f'CD_DATA/STAGE1/R{room:03X}.ARD'
        data=d3.read(file);a=members(data)
        for i in [0,2,4,6]:
            sub=i>=4
            id=data[15+i*8]&63
            if id==63:continue
            key=id+64*int(sub)
            b,v=a[i:i+2]
            end=u32(b,0)
            if sub:end+=u32(b,end)
            assert len(v)==u32(b,end) and len(b)==end+u32(b,end+4)
            assert end>=12 and len(v)%16==0
            pieces=struct.pack('<2I',key,len(b))+b+struct.pack('<I',len(v))+v
            if key in entries:assert pieces==entries[key]
            entries[key]=pieces
            report.append((file,i,i+1,key,len(b),len(v),hashlib.sha256(b).hexdigest(),hashlib.sha256(v).hexdigest()))
    (out/'ambience.pack').write_bytes(b'BGM1'+struct.pack('<I',len(entries))+b''.join(entries.values()))
    with (out/'ambience.tsv').open('w',encoding='utf-8')as f:
        print('source\theader\tbank\tid\theader_bytes\tbank_bytes\theader_sha256\tbank_sha256',file=f)
        for r in report:print(*r,sep='\t',file=f)
    print(len(entries),'complete local audio banks,',len(report),'validated source pairs')
if __name__=='__main__':collect()
