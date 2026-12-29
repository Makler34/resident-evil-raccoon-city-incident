"""Convert only the PS1 US stills associated with the opening and end of play."""
from disc import d3,u32
from pathlib import Path
import struct
out=Path(__file__).resolve().parents[1]/'data'/'screens'
out.mkdir(parents=True,exist_ok=True)
def write(stem,src):
    assert struct.unpack_from('<II',src)==(16,2)
    assert struct.unpack_from('<HH',src,16)==(320,240)
    # Windows 16-bit BI_RGB DIB, vertically flipped.
    pixels=bytearray(153600)
    for i,(v,) in enumerate(struct.iter_unpack('<H',src[20:153620])):
        v=((v&31)<<10)|(v&992)|((v>>10)&31)
        struct.pack_into('<H',pixels,((239-i//320)*320+i%320)*2,v)
    bmp=struct.pack('<2sIHHIIiiHHIIiiII',b'BM',153654,0,0,54,40,320,240,1,16,0,153600,0,0,0,0)
    (out/(stem+'.bmp')).write_bytes(bmp+pixels)
for name in ['WARNU','CAPCOM','CONTINUE']:
    write(name,d3.read('CD_DATA/ETC/'+name+'.TIM'))
for name in ['TITLEU','OPENING1']:
    b=d3.read('CD_DATA/ETC/'+name+'.DAT')
    for i in range(2):write(name+'_'+str(i),b[153620*i:153620*(i+1)])
