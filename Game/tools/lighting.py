"""LIT1. Room lights in RDT order, then original 12-bit normals in mesh order."""
from actions import d2,d3,struct,array,members,u16,u32,out,rooms,sha,save,tools
import ast
def actors():
    source=ast.parse((tools/'scenes.py').read_text(encoding='utf-8-sig'))
    for node in source.body:
        if isinstance(node,ast.Assign) and isinstance(node.targets[0],ast.Name) and node.targets[0].id=='actors':
            return ast.literal_eval(node.value)
    raise RuntimeError('No matching actor table')
def roomdata(num):
    return d2.read('PL0/RDT/ROOM2000.RDT') if num==0x200 else members(d3.read(f'CD_DATA/STAGE1/R{num:03X}.ARD'))[8]
def cutzones(d,room,c):
    light=u32(d,44)
    if room==0x200:
        p=light+c*40
        yield c,p,bytes(8)+d[p:p+40]
    else:
        cnt,off=struct.unpack_from('<HH',d,light+4+c*4)
        assert 1<=cnt<=64 or (room,c,cnt)==(0x11f,15,0)
        for i in range(cnt):
            z=light+off+i*12
            key=u16(d,z)
            p=light+u32(d,light)+40*key
            yield key,p,d[z+4:z+12]+d[p:p+40]
def meshes():
    d=d3.read('CD_DATA/PLD/PL00.PLD');t=array(d)
    yield 0,'PL00.PLD',d,t[2]+8,u16(d,t[1]+4)
    for code,room,i in actors():
        d=members(d3.read(f'CD_DATA/STAGE1/{room}.BIN'))[i];t=array(d)
        yield code,f'{room}.BIN#{i}',d,t[14]+8,u16(d,t[3]+4)
def run():
    output=bytearray(b'LIT1')
    def put(*vals):output.extend(struct.pack(f'<{len(vals)}i',*vals))
    put(len(rooms)+1)
    zones=[]
    total=0
    for room in [*rooms,0x200]:
        d=roomdata(room)
        put(room,d[1]);total+=d[1]
        for c in range(d[1]):
            entries=list(cutzones(d,room,c));put(len(entries))
            for j,(key,p,data) in enumerate(entries):
                values=struct.unpack('<2h2H16B9h3H',data)
                assert 0<=values[4]<16,(room,c,key,values)
                zones.append([f'{room:03X}',c,j,int(j==len(entries)-1),key,p,*values])
                output.extend(data)
    save('lights.tsv',zones,'room cut zone default index rdt_offset x z width depth mag mode0 mode1 mode2 r0 g0 b0 r1 g1 b1 r2 g2 b2 red green blue x0 y0 z0 x1 y1 z1 x2 y2 z2 l0 l1 l2')
    objects=list(meshes());put(len(objects))
    normals=[];verts=0
    for code,source,d,base,bones in objects:
        put(code,bones)
        for j in range(bones):
            v,n,count=struct.unpack_from('<III',d,base+j*24)
            count&=65535;put(count);verts+=count
            assert base+n+8*count<=len(d)
            ns=[struct.unpack_from('<3h',d,base+n+k*8) for k in range(count)]
            data=b''.join(struct.pack('<3h',*vec) for vec in ns)
            normals.append([code,source,j,count,base+n,len(output),max([max(abs(v)for v in vec) for vec in ns]+[0]),sha(data)])
            output.extend(data)
    save('normals.tsv',normals,'model path bone vertices src_offset pack_offset peak sha256')
    (out/'lighting.pack').write_bytes(output)
    print(total,'cuts',len(zones),'zones',len(objects),'models',verts,'normals',len(output),'bytes',sha(output))
if __name__=='__main__':run()

