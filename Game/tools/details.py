"""Import owner-provided SLUS-00923 room checks and original file pages. Run after scenes.py."""
from pathlib import Path
import csv
import hashlib
import itertools
import struct
import sys
import operator
import functools

game=Path(__file__).resolve().parents[1]
out=game/'data/details'
out.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,'E:/RC/Raccoon-City/.local/re3-6c2d39bc5e/tools')
from disc import d3 as disc, u32
from re3_spatial.scd import decode

def u16(b,k):
    return struct.unpack_from('<H',b,k)[0]
def write(name,data):
    with (out/name).open('w',encoding='utf-8',newline='') as f:
        for row in data:
            assert not any('\t' in str(x) or '\n' in str(x) for x in row)
            f.write('\t'.join(map(str,row))+'\n')
def room_data(room):
    raw=disc.read(f'CD_DATA/STAGE1/R{room:03X}.ARD')
    off=2048+sum((u32(raw,8+i*8)+2047)&~2047 for i in range(8))
    return raw[off:off+u32(raw,72)]
def message(data):
    chars={0:' ',1:'.',9:'"',10:'"',22:':',26:'!',58:"'",59:'-'}
    chars.update({k:chr(k+36) for k in (*range(29,55),*range(61,87))})
    chars.update({k:str(k-12) for k in range(12,22)})
    pieces=[]
    extra=[]
    i=0
    while i<len(data):
        ch=data[i]
        i+=1
        if ch==0xfe:
            return '<br>'.join(x.strip() for x in ''.join(pieces).split('\n') if x.strip()),extra,i
        if ch==0xea:
            # TEXU.TIM, y=238, 14x14 dotted initials, special glyph bank in mojidisp.c.
            pieces.append({36:'S.',37:'T.',38:'A.',39:'R.'}[data[i]])
            i+=1
        elif ch==0xfc:
            pieces.append('\n')
        elif ch in (0xf3,0xf4,0xfa,0xfd):
            extra.append(f'{ch:02x}/{data[i]:02x}')
            if ch==0xfd:pieces.append('\n')
            i+=1
        else:
            pieces.append(chars[ch])
    raise ValueError('missing FE terminator')


source=game/'data/triggers.tsv'
rows=[list(map(int,x.split('\t'))) for x in source.read_text(encoding='utf-8-sig').splitlines()]
checks=[];info=[['room','pc','aot','index','rdt_byte','bytes_to_fe','controls','sha256']]
for room in sorted({r[0] for r in rows if 0x100<=r[0]<0x200 and r[3]==4}):
    rdt=room_data(room)
    start=u32(rdt,72)
    limit=min([u32(rdt,k) for k in range(8,96,4) if u32(rdt,k)>start]+[len(rdt)])
    code={pc:x for script in decode(rdt[start:limit])[0] for pc,x in script.items()}
    messages=u32(rdt,60)
    for r in rows:
        if r[0]!=room or r[3]!=4:continue
        pc=r[1]
        ins=code[pc]
        assert ins[0] in (0x63,0x64) and ins[1]==r[2] and ins[2]==4
        idx,attrs,stop=struct.unpack_from('<HHH',ins,len(ins)-6)
        assert not attrs and idx<u16(rdt,messages)//2
        offset=messages+u16(rdt,messages+2*idx)
        text,events,n=message(rdt[offset:offset+1024])
        if not text:
            assert rdt[offset:offset+n]==bytes.fromhex("fa 02 fc fe")
            text="<br>"
        checks.append((room,pc,text))
        info.append((room,pc,r[2],idx,offset,n,','.join(events),hashlib.sha256(rdt[offset:offset+n]).hexdigest()))
assert len(checks)==len({(r[0],r[1]) for r in rows if r[0]<512 and r[3]==4})
write('checks.tsv',checks)
write('message_sources.tsv',info)

exe=disc.read('SLUS_009.23')
def rom(addr,n):
    start=addr-u32(exe,24)+2048
    return exe[start:start+n]
def tim(d):
    assert u32(d,0)==0x10 and u32(d,4) in (8,9)
    bpp=8 if u32(d,4)==9 else 4
    pal=struct.unpack_from('<'+str(1<<bpp)+'H',d,20)
    start=8+u32(d,8)
    w=u16(d,start+8)*16//bpp
    h=u16(d,start+10)
    body=d[start+12:start+u32(d,start)]
    pixels=body if bpp==8 else bytes(c for v in body for c in (v&15,v>>4))
    assert len(pixels)==w*h
    return w,h,pal,pixels
def draw(canvas,data,sprite,dy=0):
    w,h,pal,pixels=tim(data)
    u,v,sw,sh,x,y=sprite
    assert u+sw<=w and v+sh<=h
    for j in range(sh):
        for i in range(sw):
            c=pal[pixels[(v+j)*w+u+i]]
            if not c:continue
            base=((y+j+dy)*320+x+i)*3
            canvas[base:base+3]=bytes(((c>>s)&31)*255//31 for s in (10,5,0))
def bmp(canvas):
    pitch=320*3
    data=b''.join(canvas[i*pitch:(i+1)*pitch] for i in range(239,-1,-1))
    return struct.pack('<2sIHHIIiiHHIIiiII',b'BM',54+len(data),0,0,54,40,320,240,1,24,0,len(data),0,0,0,0)+data
pix=disc.read('CD_DATA/ETC/FILEGU.PIX')
floc=rom(0x800946A4+8*0x1C,8)
assert (u32(floc,4)&0xffffff,u32(floc,0))==disc.locate('CD_DATA/ETC/FILEGU.PIX')
assert rom(0x800A0BB8,8)==bytes.fromhex('01 83 85 00 01 84 a1 01')
tops=struct.unpack('<31H',rom(0x8009F26C,62))
counts=struct.unpack('<31H',rom(0x8009F2AC,62))
n=tops[-1]+counts[-1]
sizes=struct.unpack(f'<{n}I',rom(0x8009EF90,n*4))
offsets=list(itertools.accumulate(sizes,initial=0))
assert offsets[-1]==len(pix)
checksum=rom(0x8009EED8,n)
blobs=[]
for i in range(n):
    data=pix[offsets[i]:offsets[i+1]]
    assert functools.reduce(operator.xor,data[::512],0)==checksum[i],i
    blobs.append(data)
background,foreground=[struct.unpack('<6H',rom(addr,12)) for addr in [0x8009F2EC,0x8009F2F8]]
pages=[];detail=[['item','file','page','base_index','page_index','base_byte','page_byte','page_bytes','sum','bmp_sha256']]
for item,file in [(131,0),(132,28),(155,22),(160,27),(134,1)]:
    first=tops[file]
    assert first>=1
    for page in range(counts[file]):
        i=first+page
        canvas=bytearray(320*240*3)
        draw(canvas,blobs[first-1],background,-36 if file==27 else 0)
        draw(canvas,blobs[i],foreground)
        name=f'file_{item}_{page:02d}.bmp'
        image=bmp(canvas)
        (out/name).write_bytes(image)
        pages.append((item,page,name,320,240))
        detail.append((item,file,page,first-1,i,offsets[first-1],offsets[i],sizes[i],checksum[i],hashlib.sha256(image).hexdigest()))
write('file_pages.tsv',pages)
write('page_sources.tsv',detail)
print('messages',len(checks),'rooms',len({x[0]for x in checks}),'verified TIM segments',n,'pages',len(pages))

