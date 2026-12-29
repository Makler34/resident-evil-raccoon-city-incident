"""Import movable room props, DO1 geometry, object normals and room ESP sequences."""
from pathlib import Path
import struct,sys,json
from formats import pack,put,members,d3,u32,u16,array
import props as p
sys.path.insert(0,'E:/RC/Raccoon-City/.local/re3-6c2d39bc5e/tools')
from re3_spatial.scd import decode
out=Path(__file__).resolve().parents[1]/'data'
rooms={}
def scene(key):
    if key not in rooms:rooms[key]=members(d3.read(f'CD_DATA/STAGE1/R{key:03X}.ARD'))[8]
    return rooms[key]
def mesh(key,index):
    b=scene(key)
    assert index<b[2]
    tim,m=struct.unpack_from('<2I',b,u32(b,48)+8*index)
    return b,tim,m+u32(b,m)+8
norms={}
def normals(token,b,q,part=0):
    v,n,count=struct.unpack_from('<3I',b,q+24*part)
    count&=65535
    assert 0<count<=256 and token not in norms,(token,count,q,n)
    norms[token]=struct.pack('<III',token,1,count)+b''.join(b[q+n+i*8:q+n+i*8+6] for i in range(count))
def add(token,b,tim,q,part=0):
    normals(token,b,q,part)
    if part:
        b=bytearray(b);b[q:q+24]=b[q+part*24:q+part*24+24]
    p.emit(token,b,q,tim)
def door(id,script):
    b=d3.read(f'CD_DATA/STAGE1/DOOR{id:02X}.DO1')
    t=b.index(bytes.fromhex('1000000009000000'))
    g,= [i for i in range(0,t,4) if 0<u32(b,i+4)<12 and 40<=u32(b,i)<=t and i+u32(b,i)==t]
    j,= [i for i in range(g-4096,g,4) if i+u32(b,i)==g and i+u32(b,i+4)==t]
    code=b[j+8:g];offsets=(*struct.unpack_from('<%dH'%(u16(code,0)//2),code),len(code))
    for part in range(u32(b,g+4)):add(200000+id*16+part,b,t,g+8,part)
    for branch in [1,2]:
        seen=set()
        for i in range(offsets[branch],offsets[branch+1]-21):
            if code[i]!=0x60:continue
            op,slot,kind,typ,on,part,flags,att,*pose=struct.unpack_from('<6B2H6h',code,i)
            if slot in seen or slot>15 or part>=u32(b,g+4) or not on:continue
            print(id,branch-1,slot,part,(flags&15)if flags&256 else -1,*pose,sep='\t',file=script)
            seen.add(slot)
    return u32(b,g+4)
def firedm():
    # CORE00.ESP clip 05, sub 0 and 3. Both start at the same ten-frame
    # loop. These are attached by Em10_Firedm to the enemy skeleton.
    esp=d3.read('CD_DATA/ETC/CORE00.ESP')
    tim=d3.read('CD_DATA/ETC/CORE00.TIM')
    i=esp[:16].index(5)
    p=u32(esp,len(esp)-4*(i+1))
    count,num,clut,page=struct.unpack_from('<4H',esp,p)
    assert (count,num)==(29,19)
    cx,cy,cw,ch=struct.unpack_from('<4H',tim,12)
    pixels=u32(tim,8)+8
    px,py,pw,ph=struct.unpack_from('<4H',tim,pixels+4)
    assert cx==(clut&63)*16 and px==(page&15)*64 and cy<=clut>>6<cy+ch
    colors=struct.unpack_from('<16H',tim,20+2*cw*((clut>>6)-cy))
    saved=bytearray(struct.pack('<II16H',5,10,*colors))
    for n in range(10):
        frame,layers,duration,side=struct.unpack_from('<4B',esp,p+8+8*n)
        assert frame==n and layers==duration==1 and side==40
        u,v,dx,dy=struct.unpack_from('<BBbb',esp,p+8+8*count+4*frame)
        assert u+side<=pw*4 and v+side<=ph and u%2==0
        saved.extend(struct.pack('<Bbb',side,dx,dy))
        for row in range(v,v+side):
            pos=pixels+12+row*pw*2+u//2;saved.extend(tim[pos:pos+side//2])
    return saved
def sprites():
    clips={5:firedm()};emitters=[]
    for room,proc in ((0x108,9),(0x109,7),(0x10a,5),(0x10d,38)):
        b=scene(room);base=u32(b,76);last=u32(b,80);textures=u32(b,84)
        sheets={}
        for i in range(u32(b,textures)):
            p=textures+u32(b,textures+4+4*i)
            x,y,w,h=struct.unpack_from('<4H',b,p)
            sheets[x]=(y,w,h,b[p+8:p+8+w*h*2])
        s=u32(b,72)
        program=decode(b[s:min(x for x in struct.unpack_from('<22I',b,8) if x>s)])[0]
        entries=list(program[proc].items())
        # R108 P9 uses Esp_kill/Esp_call2 with variable scale. Import the
        # original tiles, without a persistent room emitter.
        if room==0x108:
            entries=[(ins[3],None) for pc,ins in entries if 1568<=pc<=1622 and ins[0]==0x71]+[(0x27,None)]
            assert set(p for p,_ in entries)=={0x25,0x22,0x28,0x27}
        if room==0x10d:entries.append((-1,None))
        for pc,ins in entries:
            if ins is None:
                ident=pc if pc>0 else 12;token=room*256+ident # transient burst, triggered by the scene
            else:
                if ins[0]!=0x70 or ins[1] not in {0x22,0x24,0x25,0x26}:continue
                ident=ins[1];token=room*256+ident
                size,x,y,z=struct.unpack_from('<H3h',ins,6)
                emitters.append((token,pc,size,x,y,z))
            if token in clips:continue
            index=b[base:base+16].index(ident)
            p=base+u32(b,last-4*index)
            count,total,clut,page=struct.unpack_from('<4H',b,p)
            y0,w,h,palette=sheets[(clut&63)*16]
            colors=struct.unpack_from('<16H',palette,((clut>>6)-y0)*w*2)
            y0,w,h,pixels=sheets[(page&15)*64]
            saved=bytearray(struct.pack('<II16H',token,total,*colors))
            for n in range(total):
                # 27 has two ten-frame loops separated by a FF terminator.
                frame=n+int(room==0x108 and ident==0x27 and n>=10)
                first,num,duration,side=struct.unpack_from('<4B',b,p+8+8*frame)
                assert first==n and num==1 and duration in (1,2)
                u,v,dx,dy=struct.unpack_from('<BBbb',b,p+8+8*count+4*n)
                assert u+side<=w*4 and v+side<=h and u%2==0 and side%2==0
                saved.extend(struct.pack('<Bbb',side,dx,dy))
                for row in range(v,v+side):
                    pos=row*w*2+u//2;saved.extend(pixels[pos:pos+side//2])
            clips[token]=saved
    (out/'flame.pack').write_bytes(b'ESP1'+struct.pack('<I',len(clips))+b''.join(clips.values())+struct.pack('<I',len(emitters))+b''.join(struct.pack('<6i',*s)for s in emitters))
    print(len(clips),'ESP clips,',len(emitters),'emitters')
def main():
    for line in (out/'objects.tsv').read_text(encoding='utf-8-sig').splitlines():
        token=int(line.split()[0]);b,t,q=mesh(*divmod(token,256));normals(token,b,q)
    for token in [0x10301,0x10800]:
        b,t,q=mesh(*divmod(token,256))
        for k in (0,1):normals(token+k*100000,b,q,k)
    for id in (1,3,4):
        b=d3.read(f'CD_DATA/PLD/PL00W{id:02X}.PLW');normals(id,b,array(b)[7]+8)
    pack.extend(b'RPO1');put('I',0);total=0
    with (out/'stage.tsv').open('w',encoding='utf8') as report,(out/'doorparts.tsv').open('w',encoding='utf8') as script:
        p.report=report
        for room,slots in [(0,[0]),(1,[5,6]),(3,[0]),(4,[0]),(5,[0]),(6,[1,2]),(7,[0]),(8,[1,2,3]),(12,[0]),(13,[0,1,2])]:
            for slot in slots:
                b,t,q=mesh(0x100+room,slot)
                add((0x100+room)*256+slot,b,t,q);total+=1
        for id in sorted({int(l.split()[-1]) for l in (out/'doorfx.tsv').read_text().splitlines()}):total+=door(id,script)
    struct.pack_into('<I',pack,4,total)
    (out/'stage.pack').write_bytes(pack)
    (out/'prop-light.pack').write_bytes(b'NRM1'+struct.pack('<I',len(norms))+b''.join(norms.values()))
    print(total,'parts,',len(norms),'normal arrays')
    sprites()
    (out/'prop-keys.tsv').write_bytes((out.parent/'tools/prop-keys.tsv').read_bytes())
    events=json.loads((out/'events.json').read_text(encoding='utf8'))
    with (out/'transitions.tsv').open('w',encoding='ascii') as f:
        for e in events:
            if e['kind']=='door':
                print(int(e['id'][1:4],16),e['pc'],e['transition'],e['param13']&1,sep='\t',file=f)
if __name__=='__main__':main()
