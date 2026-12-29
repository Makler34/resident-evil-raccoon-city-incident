"""Barrel pair, RDT ESP0C and SLUS_009.23 Esp34_tbl0, Esp35_size_tbl."""
from smoke import *
def barrel_fx():
    exe=d3.read('SLUS_009.23')
    off=0x800-u32(exe,24)
    assert struct.unpack_from('<3I',exe,off+0x800986c4)==(1024,2048,4096)
    i=off+0x80098094
    k=age=0
    launch=[]
    while k<35:
        if u16(exe,i+k*16+2)==255:break
        while True:
            y,sub,pal,ofs,ax,ay,vx,vy=struct.unpack_from('<8h',exe,i+k*16)
            assert sub in (0,8,9)
            if sub: launch.append((age,sub,pal,ofs,y,ax,ay,vx,vy))
            k+=1
            if u16(exe,i+k*16+2)==0:break
        k+=1
        age+=1
    assert k==34 and len(launch)==22
    print(launch)
    records=''.join('\t'.join(map(str,row))+'\n'for row in launch)
    (out/'barrel_fx.tsv').write_bytes(records.encode())
    raw=bytearray(struct.pack('<4sI',b'ESP1',8))
    for room in [0x103,0x108]:
        b=members(d3.read(f'CD_DATA/STAGE1/R{room:X}.ARD'))[8]
        base=u32(b,76);last=u32(b,80);textures=u32(b,84)
        sheets={}
        for i in range(u32(b,textures)):
            p=textures+u32(b,textures+4+4*i)
            x,y,w,h=struct.unpack_from('<4H',b,p)
            sheets[x]=(y,w,h,b[p+8:p+8+w*h*2])
        for local,pal,first,n in [(8,0,0,16),(9,1,0,16),(10,2,0,16),(11,0,17,6)]:
            index=b[base:base+16].index(12)
            p=base+u32(b,last-4*index)
            count,total,clut,page=struct.unpack_from('<4H',b,p)
            assert (count,total)==(24,16)
            y0,w,h,palette=sheets[(clut&63)*16]
            assert 0<=(clut>>6)-y0+pal<h
            colors=struct.unpack_from('<16H',palette,((clut>>6)-y0+pal)*w*2)
            assert not colors[0] and all(c&32768 for c in colors[1:])
            y0,w,h,pixels=sheets[(page&15)*64]
            assert y0==0
            token=(room<<8)+local
            raw+=struct.pack('<II16H',token,n,*colors)
            for k in range(n):
                frame,layers,duration,side=struct.unpack_from('<4B',b,p+8+8*(first+k))
                assert frame==(min(k+6,10) if first else k) and layers==1 and duration==(2 if first or k>=11 else 1)
                u,v,dx,dy=struct.unpack_from('<BBbb',b,p+8+8*count+4*frame)
                assert u+side<=w*4 and v+side<=h and u%2==0
                assert (side,dx,dy)==(56,-32,-32)
                raw+=struct.pack('<Bbb',side,dx,dy)
                for row in range(v,v+side):
                    pos=row*w*2+u//2;raw+=pixels[pos:pos+side//2]
            print('token',hex(token),n,'seq',first,'palette',pal,[hex(c)for c in colors])
    raw+=struct.pack('<I',0)
    (out/'barrel_fx.pack').write_bytes(raw)
    print('barrel_fx.pack',len(raw),hashlib.sha256(raw).hexdigest())
if __name__=='__main__':barrel_fx()
