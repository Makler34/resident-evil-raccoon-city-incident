"""SLUS-00923. Export authored EDD/EMR from the owner's PLD, PLW, EMD and room banks."""
import struct
import hashlib
import csv
import sys
import collections
from pathlib import Path
tools=Path(__file__).resolve().parent
out=tools.parent/'data'
out.mkdir(exist_ok=True)
from disc import d3,d2,u32,directory,members
rooms=[0x100+i for i in [*range(17),*range(0x1d,0x26)]]
def array(b):return struct.unpack_from('<%dI'%u32(b,4),b,u32(b,0))
def u16(b,i):return struct.unpack_from('<H',b,i)[0]
def sha(b):return hashlib.sha256(b).hexdigest()
def save(name,rows,head=None):
    with (out/name).open('w',encoding='utf-8',newline='') as stream:
        writer=csv.writer(stream,delimiter='\t',lineterminator='\n')
        if head:writer.writerow(head.split())
        writer.writerows(rows)
def sources():
    for path in sorted(directory(d3,'CD_DATA/PLD')):
        if path not in ['PL00.PLD','PL00CH.PLD'] and not (path.startswith('PL00W') and path.endswith('.PLW')):continue
        name='CD_DATA/PLD/'+path
        d=d3.read(name);t=array(d)
        key=-1 if path=='PL00.PLD' else -2 if path=='PL00CH.PLD' else int(path[5:7],16)
        yield 0,key,d,t[0],t[1],None,(name,-1,0)
        if key>=0 and len(t)>6:
            yield 0,100+key,d,t[5],t[6],(t[2],t[3]),(name,-1,5)
    for room in rooms:
        name=f'CD_DATA/STAGE1/R{room:03X}.BIN'
        try:blob=d3.read(name)
        except KeyError:continue
        for i,d in enumerate(members(blob)):
            tag=blob[12+8*i:16+8*i]
            if tag[0] or tag[1] or not tag[3]:continue
            if tag[3]<128:
                o=array(d)
                for k in (2,4,6):
                    ed,em=o[k:k+2]
                    if em-ed>4:
                        yield k//2,tag[3],d,ed,em,None,(name,i,k)
                if o[12]-o[11]>4:
                    yield 6,tag[3],d,o[11],o[12],(o[9],o[10]),(name,i,11)
                continue
            links={}
            for j in range(d[4]):
                kan,ed=struct.unpack_from('<II',d,u32(d,0)+8*j)
                links[u32(d,kan)]=(ed,kan+4,j)
            for mask,(ed,em,j) in links.items():
                bones=u16(d,em+4)
                if mask==1<<24 and bones==7:continue
                if mask==1<<16 and bones==9:
                    low,lem,_=links[1<<24]
                    key=room if i==0 else room+0x10000
                    yield 5,key,d,ed,em,(low,lem),(name,i,j)
                else:
                    assert 0<mask<=0x10000 and i in (0,1)
                    # R122 has a single 15-section track bound to bit 16. Keep that bit via an auxiliary key.
                    key=(room<<16)|(mask if mask<65536 else 0xc000)|(0x8000 if i else 0)
                    yield 4,key,d,ed,em,None,(name,i,j)

def sequence(d,ed,index):
    n,ofs,base=struct.unpack_from('<HHH',d,ed+8*index)
    assert not ofs&1
    refs=struct.unpack_from(f'<{n}H',d,ed+ofs)
    return ofs,base,refs
def pose(d,em,base,ref):
    _,ofs,bones,stride=struct.unpack_from('<4H',d,em)
    size=3*bones
    assert stride>=8+(12*size+7)//8 and not stride&3 and not ref&0x100
    pos=em+ofs+(ref&255)*stride+base*stride
    assert pos+stride<=len(d)
    raw=int.from_bytes(d[pos+8:pos+stride],'little')
    return struct.unpack_from('<4h',d,pos)+tuple((raw>>(12*j))&4095 for j in range(size))
def interp(left,right,rate):
    # md_sub.c Hokan_key_set, Hokan_spd_set and joint.c J_seq_hokan.
    # em_sub.c Spd_get2 uses this interpolation for XZ. Keep Y travel and root height separate.
    for i,(a,b) in enumerate(zip(left,right)):
        delta=b-a
        if i>=4:
            if delta>2048:delta-=4096
            if delta< -2048:delta+=4096
        value=a+((delta*rate)>>8)
        yield (value&4095) if i>=4 else value
def legs(d,ed,em,index,j):
    _,base,refs=sequence(d,ed,index)
    assert not refs[j]&0x100
    rec=em+(u16(d,em+2)&~3)+(base+(refs[j]&255))*32  # sub.c Leg_ik_kan
    v=int.from_bytes(d[rec+8:rec+20],'little')
    result=[]
    for k in range(2):
        a,b,c,z=[(v>>(12*(4*k+q)))&4095 for q in range(4)]
        result.extend((0,a,0,0,0,0,b,c,z))
    return result,struct.unpack_from('<6h',d,rec+20)
def frames(d,ed,em,index,leg=None):
    ofs,base,refs=sequence(d,ed,index)
    keyframes=[None if ref&0x100 else pose(d,em,base,ref) for ref in refs]
    if leg:
        lo,lm,li=leg
        assert u16(d,lo+8*li)==len(refs) and u16(d,em+4)==9 and u16(d,lm+4)==7
    for j,ref in enumerate(refs):
        frame=keyframes[j]
        if frame is None:
            l,r=j-1,j+1
            while l>=0 and keyframes[l] is None:l-=1
            while r<len(refs) and keyframes[r] is None:r+=1
            assert l>=0 and r<len(refs),(ed,index,j)
            frame=tuple(interp(keyframes[l],keyframes[r],ref&255))
        x,y,z,height,*angles=frame
        feet=()
        if leg:
            joints,feet=legs(d,lo,lm,li,j)
            angles.extend(joints)
        yield struct.pack(f'<6hI{len(angles)}H{len(feet)}h',height,0,0,x,y,z,ref,*angles,*feet)
def export():
    payload=bytearray(b'ACT1'+bytes(4))
    records=[];banks=[];seen={};hist=collections.Counter();interp_rows=collections.Counter()
    for family,key,d,ed,em,leg,locator in sources():
        split=int(leg is not None)
        cnt=u16(d,ed+2)//8
        bones=15 if leg else u16(d,em+4)
        sig=sha(d)
        banks.append([family,key,*locator,ed,em,*(leg or (-1,-1)),cnt,bones,split,sig])
        keys=(family,key)
        if keys in seen:
            assert seen[keys]==sig,(keys,locator)
            continue
        seen[keys]=sig
        for index in range(cnt):
            offset,base,refs=sequence(d,ed,index)
            n=len(refs)
            if not n:continue
            legs3=(*leg,index%4 if family==5 else index) if leg else None
            try:
                content=b''.join(frames(d,ed,em,index,legs3))
            except Exception:
                print('Failed',locator,family,key,index,ed,em,bones,n)
                raise
            assert len(content)==n*(16+6*bones+split*12)
            q=sum(1 for ref in refs if ref&256)
            at=len(payload)
            payload+=struct.pack('<6i',family,key,index,split,bones,n)+content
            records.append([family,key,index,split,bones,n,q,at,*locator,ed,em,ed+offset,base,
                            legs3[2] if legs3 else -1,sha(content)])
            hist[family]+=1;interp_rows[family]+=q
    struct.pack_into('<I',payload,4,len(records))
    (out/'action.pack').write_bytes(payload)
    save('actions.tsv',records,'family key move split bones count hokan at path member section edd emr sequence base legs sha256')
    save('banks.tsv',banks,'family key path member section edd emr led lem slots bones split sha256')
    print(len(banks),'bindings',len(records),'motions',sum(row[5]for row in records),'frames',hist,interp_rows,len(payload),'bytes',sha(payload))
if __name__=='__main__':export()

