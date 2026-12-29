"""Convert authored narration and startup screens for the Windows launcher."""
from disc import d3
from pathlib import Path
import tempfile,subprocess,struct,sys
tools=Path(__file__).resolve().parent
out=tools.parent/'data'
def run(*a,**kw):return subprocess.run(list(map(str,a)),check=True,**kw)
def encode(pictures):
    with tempfile.TemporaryDirectory() as tmp:
        work=Path(tmp)
        for i in [0,1]:
            name='OPENING%d.DAT'%i
            (work/name).write_bytes(d3.read('CD_DATA/ETC/'+name))
        b=d3.read('SLUS_009.23')
        channel,start,n=struct.unpack_from('<3H',b,0x878e8+6*19)
        assert (channel,start,n)==(2,0,1031)
        lba=d3.locate('CD_DATA/VOICE/VOICES0.XAS')[0]
        with (work/'voice.str').open('wb') as voice:
            for i in range(start,start+n):
                d3.f.seek((lba+8*i+channel)*2352)
                sector=d3.f.read(2352)
                assert sector[16:18]==bytes((1,channel))
                voice.write(sector)
        with subprocess.Popen([str(pictures)],stdout=subprocess.PIPE,cwd=tmp) as proc:
            run('ffmpeg','-hide_banner','-nostdin','-v','error','-y','-f','rawvideo','-s','320x240','-r','60','-pix_fmt','rgb24','-i','pipe:0','-f','psxstr','-i','voice.str','-map','0:v:0','-map','1:a:0','-af','apad','-ar','44100','-c:a','aac','-b:a','192k','-c:v','libx264','-preset','fast','-crf','12','-pix_fmt','yuv420p','-t','55.50','-movflags','+faststart',out/'PROLOGUE.mp4',stdin=proc.stdout,cwd=tmp)
            assert proc.wait()==0
        # The installed project has its own interactive title. Show only the matching
        # US base title, never the Mercenaries picture or a guest game menu.
        cmd=['ffmpeg','-hide_banner','-nostdin','-v','error','-y']
        for pic in ('WARNU','CAPCOM','TITLEU_0'):
            cmd+=['-loop','1','-framerate','30','-t','3','-i',str(out/'screens'/(pic+'.bmp'))]
        vf=';'.join('[%d:v]format=yuv420p,fade=in:n=15,fade=out:s=75:n=15[s%d]'%(i,i) for i in range(3))
        run(*cmd,'-filter_complex',vf+';[s0][s1]concat=n=2:v=1:a=0[boot];[s2]null[title]','-map','[boot]','-c:v','libx264','-crf','11',out/'BOOT.mp4','-map','[title]','-c:v','libx264','-crf','11',out/'TITLE.mp4')
if __name__=='__main__':
    if len(sys.argv)!=2:raise SystemExit('Run tools/opening.cmd to prepare the converter')
    encode(Path(sys.argv[1]).resolve(strict=True))
