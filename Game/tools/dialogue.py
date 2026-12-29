"""Read the stage's own XA directory. Tools run only on the owner's source disc."""
from disc import d3,u32
from pathlib import Path
import tempfile,subprocess,struct,wave
out=Path(__file__).resolve().parents[1]/'data'/'voice'
out.mkdir(parents=True,exist_ok=True)
stage=d3.read('CD_DATA/STAGE1/ESTAGE1.BIN')
# ESTAGE1 stores &voice_table at G+0x21e4. Xa_play(mode=0) reads triples of USHORT.
assert u32(stage,60)==0x2442a5d0
lba,length=d3.locate('CD_DATA/STAGE1/VOICEM1.XAS')
assert lba==56034
# First source samples past Xa_on in the recorded script tasks. Ticks at 60Hz.
marks={1:{0:7068,7:7284,8:7536,9:7728,1:8484,2:8724,3:8928,4:9300,5:9744,6:9984},
       11:{11:40836,12:41268,13:42048,20:42480,21:42780,22:42936,16:43260,17:43608,18:43716,19:43992}}
with tempfile.TemporaryDirectory() as tmp:
    for no in range(23):
        channel,start,n=struct.unpack_from('<3H',stage,0x5d0+no*6)
        assert 0<=channel<16 and start+n<=length//2048//16
        xa=Path(tmp)/'clip.str'
        with xa.open('wb') as f:
            for i in range(start,start+n):
                d3.f.seek((lba+16*i+channel)*2352)
                sector=d3.f.read(2352)
                assert sector[16:18]==bytes((1,channel))
                f.write(sector)
        name=out/('%02d.wav'%no)
        subprocess.run(['ffmpeg','-y','-v','error','-nostdin','-f','psxstr','-i',str(xa),'-vn','-map','0:a:0','-ac','2','-ar','44100','-c:a','pcm_s16le','-af','afade=t=in:d=0.005,areverse,afade=t=in:d=0.009,areverse','-map_metadata','-1','-fflags','+bitexact',str(name)],check=True)
        with wave.open(str(name)) as f:
            assert f.getframerate()==44100 and f.getsampwidth()==2 and f.getnchannels()==2
            print(no,channel,start,n,round(f.getnframes()/44100,3))
with (out/'events.tsv').open('w',encoding='ascii') as f:
    for visit,entries in marks.items():
        for no,tick in entries.items():print(visit,tick,no,sep='\t',file=f)
