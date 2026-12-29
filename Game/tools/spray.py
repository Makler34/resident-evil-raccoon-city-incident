"""R10A geyser and splashes. Reuse the ESP1 envelope, separate from dark particles."""
from smoke import *
def spray():
    b=members(d3.read('CD_DATA/STAGE1/R10A.ARD'))[8]
    base=u32(b,76);last=u32(b,80);textures=u32(b,84)
    sheets={}
    for i in range(u32(b,textures)):
        p=textures+u32(b,textures+4+4*i)
        x,y,w,h=struct.unpack_from('<4H',b,p)
        sheets[x]=(y,w,h,b[p+8:p+8+w*h*2])
    s=u32(b,72)
    script=decode(b[s:min(x for x in struct.unpack_from('<22I',b,8) if x>s)])[0]
    call=script[5][400]
    assert call[:6]==bytes.fromhex('701c03010000')
    size,x,y,z,yaw=struct.unpack_from('<H4h',call,6)
    assert (size,x,y,z,yaw)==(4096,-1177,-1050,16957,1024)
    raw=bytearray(struct.pack('<4sI',b'ESP1',2))
    for ident,pal,sub,first,n in [(0x1c,1,4,17,10),(0xe,0,1,0,8)]:
        index=b[base:base+16].index(ident)
        p=base+u32(b,last-4*index)
        count,total,clut,page=struct.unpack_from('<4H',b,p)
        y0,w,h,palette=sheets[(clut&63)*16]
        colors=struct.unpack_from('<16H',palette,((clut>>6)-y0+pal)*w*2)
        assert not colors[0] and all(c&32768 for c in colors[1:])
        y0,w,h,pixels=sheets[(page&15)*64]
        assert y0==0
        token=0x10a00+ident
        raw+=struct.pack('<II16H',token,n,*colors)
        for k in range(n):
            frame,layers,duration,side=struct.unpack_from('<4B',b,p+8+8*(first+k))
            assert frame==k and layers==1 and duration==(2 if pal else 1)
            u,v,dx,dy=struct.unpack_from('<BBbb',b,p+8+8*count+4*frame)
            assert u+side<=w*4 and v+side<=h and u%2==0
            raw+=struct.pack('<Bbb',side,dx,dy)
            for row in range(v,v+side):
                pos=row*w*2+u//2;raw+=pixels[pos:pos+side//2]
        print('token',hex(token),n,'seq',first,'palette',pal,[hex(c)for c in colors])
    raw+=struct.pack('<I',0)
    (out/'spray.pack').write_bytes(raw)
    print('spray.pack',len(raw),hashlib.sha256(raw).hexdigest())
if __name__=='__main__':spray()
