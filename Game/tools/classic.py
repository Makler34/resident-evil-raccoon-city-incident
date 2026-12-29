"""Import the retail HUD, title and the map pieces relevant to Jill's chapter.
All pixel data, map anchors, status sprites and ECG samples come from the discs.
Coordinates are in the 320 x 240 framebuffer, before the NTSC viewport crop.
"""
from pathlib import Path
from struct import unpack_from, pack
from disc import d3, d2, d2b, u32

out = Path(__file__).resolve().parents[1] / 'data' / 'classic.pack'
def etc(name):
    return d3.read('CD_DATA/ETC/' + name)

def tim(data, p=0):
    magic, fmt = unpack_from('<II', data, p)
    assert magic == 16 and fmt in (2, 8, 9)
    p += 8
    palettes = []
    if fmt & 8:
        size, x, y, w, h = unpack_from('<I4H', data, p)
        assert size == 12 + w*h*2
        palettes = [unpack_from(f'<{w}H', data, p+12+i*2*w) for i in range(h)]
        p += size
    size, x, y, words, h = unpack_from('<I4H', data, p)
    assert size == 12 + words*h*2
    raw = data[p+12:p+size]
    if fmt == 8:
        raw = expand4(raw)
    if fmt == 2:
        raw = unpack_from(f'<{words*h}H', raw)
    return words * (1 if fmt == 2 else 4 if fmt == 8 else 2), h, raw, palettes

def expand4(raw):
    return bytes(n for b in raw for n in (b & 15, b >> 4))

def rgba(c, semi=False):
    if not c:
        return 0
    a = 128 if semi and c & 32768 else 255
    return ((a << 24) | ((c & 31)*255//31 << 16) |
            (((c >> 5) & 31)*255//31 << 8) | ((c >> 10) & 31)*255//31)

images = {}
parts = []
def add(key, w, h, raw, pal=None, semi=False):
    assert key not in images and len(raw) == w*h
    colors = [rgba(v, semi) for v in pal] if pal else None
    data = [colors[i] if colors else rgba(i) for i in raw]
    images[key] = pack(f'<3I{len(data)}I', key, w, h, *data)

def sheet(key, source, start=0, selected=(0,)):
    w, h, raw, palettes = tim(source, start)
    for p in selected:
        add(key+p, w, h, raw, palettes[p] if palettes else None)
    return palettes

main = sheet(1, etc('STMAIN0U.TIM'), selected=(0, 2))
sheet(10, etc('STMOJIU.TIM'), selected=range(9))
sheet(20, etc('FILEI.TIM'))
# Box_frame_spr and Box_scroll_* source. CLUT 14, page 0x86 in
# SLUS-00923 R100. The box texture belongs to the room archive.
warehouse = d3.read('CD_DATA/STAGE1/R100.ARD')
assert warehouse[276568:276576] == pack('<II', 16, 9)
sheet(21, warehouse, 276568)
add(22, 320, 240, unpack_from('<76800H', etc('TYPE00.PIX')))
title = etc('TITLEU.DAT')
sheet(30, title)
sheet(31, title, 307240)
item = etc('ITEMI.PIX')
assert len(item) == 134*2048
for i in range(134):
    add(100+i, 40, 30, item[i*2048:i*2048+1200], main[1])

large = etc('ITEMG.PIX')
for i in range(134):
    sheet(2000+i,large,i*10240)
w,h,letters,pal = tim(etc('FONTST0U.TIM'))
# Mess_print: GetClut(0x100, 0x1e0 + 2 * color). TEXU owns the active
# CLUT at (256,480); FONTST0U supplies the indexed glyphs. 16 colours
# per 4-bit font palette, but 32 CLUT entries per TEXU TIM row.
text_colors = etc('TEXU.TIM')
assert unpack_from('<4H',text_colors,12) == (256,480,32,30)
for color in range(5):
    clut = unpack_from('<16H',text_colors,20+color*2*32*2)
    add(50+color,w,h,letters,clut)

# ST_SPR_DEF: U,V,W,H,X,Y. For the frame TIM at tpage 1B add 128 to U.
exe = d3.read('SLUS_009.23')
def from_text(address, n):
    p = address - 0x80010000 + 0x800
    return exe[p:p+n]
def defs(address, n):
    return from_text(address, n*12)
sprites = b''.join([
    defs(0x8009F890, 3),  # condition and Jill
    defs(0x8009F8CC, 5),  # equipped weapon and inventory frames
    defs(0x8009F908, 7),  # eight-slot bottom edge
    defs(0x8009FF8C, 3),  # FILE, MAP, EXIT
    defs(0x800A0004, 4),  # condition labels
    defs(0x8009FD7C, 8),  # message frame
    defs(0x8009F9D4, 1), defs(0x8009FBC0, 1),
    defs(0x8009FF68, 3),
    defs(0x8009fbcc, 12), defs(0x8009ffb0, 7), defs(0x8009fe6c, 16),
])
assert len(sprites) == 70*12 and unpack_from('<6h',sprites)==(0,0,64,64,8,16)
wave = bytearray()
for i, addr in enumerate(unpack_from('<4I',from_text(0x800A0174,16))):
    wave.extend(from_text(0x800A0150 + i*6, 6))
    wave.extend(from_text(addr, 74*2))

def crop(raw, pitch, x, y, w, h):
    return b''.join(raw[i*pitch+x:i*pitch+x+w] for i in range(y, y+h))

# status.c Map_part_set. Import only the town, precinct exterior and RE2 hall,
# without the remaining floor plans or any actors, items or scenario events.
town = etc('MAP_U.MAP')
def map_area(data, rooms, legend):
    count, info, n, anchor, size, atlas, n2, compass, n3 = unpack_from('<9I',data)
    assert count == 4 and u32(data,info) >= len(rooms)
    sheet(legend, data, compass)
    pitch, _, image, palette = tim(data, atlas)
    assert pitch == 512
    if legend == 40:
        add(43,64,8,crop(image,pitch,0,240,64,8),palette[3])
    flags = []
    for field in (8,12,16):  # ST_MAP_DATA lists Mark, Hide, Door
        pos=anchor+u32(data,anchor+field)
        entries={}
        while data[pos]!=255:
            room,part,no,kind=unpack_from('<4B',data,pos)
            entries[(room,part)]=no|(kind<<8)
            pos+=4
        flags.append(entries)
    for room, logical in rooms:
        px, py, bx, bz = unpack_from('<4h', data, anchor+32+room*8)
        offset, base, marks = unpack_from('<IHH', data, info+4+room*8)
        for j in range(base+marks):
            if legend == 41 and j < base and j != 0:
                continue
            # The physical Uptown map also contains the silhouettes of
            # adjacent streets. They do not reveal doors or play state.
            if logical >= 0x1000 and j >= base:
                continue
            u, v, r, b, x, y, clut, page = unpack_from('<4BhhBBxx',data,info+offset+12*j)
            w, h = r-u+1, b-v+1
            key = 1000+3*len(parts)
            sprite = crop(image,pitch,u+(page>>1)*256,v,w,h)
            door = int(j >= base)
            slot=j-base if door else j
            masks=[a.get((room,slot),-1) for a in flags]
            parts.append((logical, door, slot, key, x,y,px,py,bx,bz,*masks))
            for ix, delta in enumerate((0,2,5)):
                if clut == 7 or (door and delta == 5):
                    delta = 0
                add(key+ix,w,h,sprite,palette[clut+8*(page&1)+delta],not door)

map_area(town[:0x12000], [(r, 0x100+r if r < 16 else 0x1000+r) for r in range(65)
                              if not 0x11 <= r <= 0x1a], 40)
map_area(town[0x52800:0x64800], [(0,0x110)], 41)
# RE2 MAP_INFO.H: 2000,2001 use the same hall graphic and reference mark.
hall = d2.read('COMMON/DATA/MAPS.PIX')[0x20000:0x28000]
assert hall == d2b.read('COMMON/DATA/MAPS.PIX')[0x20000:0x28000]
sprite = crop(expand4(hall), 256,0,112,92,90)
pal = tim(town,u32(town,20))[3]
assert set(sprite) <= {0,1,3,4}
add(42,92,90,sprite,[0,pal[2][2],0,pal[4][3],pal[0][3]],True)
parts.append((0x200,0,0,42,127,92,118,169,-28000,-28000,-1,-1,-1))

with out.open('wb') as f:
    f.write(pack('<4sII',b'CUI2',len(images),len(parts)))
    f.write(sprites)
    f.write(wave)
    f.write(from_text(0x80098dd0,174))
    for base,size,count in [(0x800996E4,0x26d0,151), (0x8009bee4,0x8dc,194),
                             (0x80098e88,0x7cc,72), (0x800A0328,0x64,10)]:
        raw = from_text(base, size)
        ix = unpack_from(f'<{count}H',from_text(base+size,2*count))
        assert list(sorted(ix))==list(ix) and ix[0]==0 and ix[-1]<=size
        for start,end in zip(ix, (*ix[1:],size)):
            f.write(pack('<H',end-start))
            f.write(raw[start:end])
    for part in parts:
        f.write(pack('<13i',*part))
    for image in images.values():
        f.write(image)
print(out.name, out.stat().st_size, len(images), 'sprites,',len(parts),'map pieces')
