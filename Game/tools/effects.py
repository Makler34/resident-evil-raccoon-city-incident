"""Import confirmed VAG samples from the user's SLUS-00923 data and retain locators."""
from disc import d3
import csv,struct,wave,math,hashlib,sys
from array import array
from pathlib import Path
import audioop
from functools import lru_cache
tools=Path(__file__).parent
out=tools.parent/'data'/'fx'
out.mkdir(parents=True,exist_ok=True)
table=list(csv.DictReader((tools/'sfx.tsv').open(encoding='utf8'),delimiter='\t'))
source=lru_cache(None)(d3.read)
def decode(row):
    pos=int(row['base'])+int(row['offset'])
    raw=source(row['source'])[pos:pos+int(row['bytes'])]
    assert len(raw)==int(row['bytes']) and raw[-15]&1
    data=array('h')
    last=old=0
    for i in range(0,len(raw),16):
        header,flags=raw[i:i+2]
        s=header&15
        k,l=[(0,0),(60,0),(115,-52),(98,-55),(122,-60)][header>>4]
        for b in raw[i+2:i+16]:
            for nib in (b&15,b>>4):
                value=(((nib-16 if nib>=8 else nib)<<12)>>s)+((last*k+old*l+32)>>6)
                last,old=max(-32768,min(32767,value)),last
                data.append(last)
        if flags&1:break
    rate=int(row['hz'])
    u,_=audioop.ratecv(data.tobytes(),2,1,rate,44100,None)
    return array('h',u)
def make(name,bank,key,id,report=None):
    row=next(r for r in table if int(r['bank'])==bank and r['key']==key and int(r['id'])==id and r['layer']=='0')
    v=decode(row);peak=max(map(abs,v))
    gain=min(.58*int(row['gain127'])/127,12300/max(1,peak))
    for j in range(len(v)):v[j]=round(v[j]*gain*min(1,j/30,(len(v)-j-1)/270))
    raw=audioop.tostereo(v.tobytes(),2,1,1)
    with wave.open(str(out/(name+'.wav')),'wb') as f:
        f.setparams((2,2,44100,0,'NONE','not compressed'));f.writeframes(raw)
    print(name,row['code'],key,row['source'],int(row['base'])+int(row['offset']),row['bytes'],len(v),round(peak*gain),sep='\t',file=report if report is not None else log)
if sys.argv[1:]==['--cerberus']:
    # R109's twelve VAGs also match R311 and both RE2 banks byte for byte.
    # Keep this incremental import independent of the campaign manifest.
    with (out/'cerberus.tsv').open('w',encoding='utf8') as log:
        print('clip\tcode\tkey\tfile\tstart\tbytes\tsamples\tpeak',file=log)
        for i in range(12):
            make('cerberus-'+str(i),3,'R109',i)
    raise SystemExit(0)
# R103 P12 and P17 use three existing room cues. The incremental option only
# imports these samples, leaving the installed sound archive untouched.
def street():
    with (out/'street.tsv').open('w',encoding='utf8') as log:
        print('clip\tcode\tkey\tfile\tstart\tbytes\tsamples\tpeak',file=log)
        for i in (3,4,5):
            make('street-'+str(i),2,'R103',i,log)
if sys.argv[1:]==['--street']:
    street()
    raise SystemExit(0)
with (out/'sources.tsv').open('w',encoding='utf8') as log:
    print('clip\tcode\tkey\tfile\tstart\tbytes\tsamples\tpeak',file=log)
    for cue,i in [('hurt',0),('hurt1',1),('hurt2',2),('death',3),('click',4),('cancel',5),('find',6),('error',7),('notify',8),('open-menu',9)]:
        make(cue,0,'C_02',i)
    for cue,i in [('shot',0),('empty',1),('snap',3),('reload',5)]:make(cue,1,'A_03',i)
    for cue,i in [('shot4',0),('snap4',3),('pump',4)]:make(cue,1,'A_04',i)
    make('turn',1,'A_01',6)
    make('locked',2,'R101',22);make('unlock',2,'R101',37)
    make('box',2,'R100',20);make('box-close',2,'R100',21)
    street()
    make('fire-103',2,'R103',17);make('fire-109',2,'R109',17)
    make('fire-104',2,'R104',17);make('barrel',2,'R108',19)
    make('choice',2,'R110',46)
    for key in sorted({r['key'] for r in table if r['bank']=='4'}):
        for i,prefix in enumerate(['door-','door-end-']):make(prefix+key[-2:],4,key,i)
print(len(list(out.glob("*.wav"))),'PCM files')

# Positive times are the fixed sequence clock (NTSC). Negative IDs are
# interactive event hooks, never fired just because a room has loaded.
hits=[tuple(map(int,row.split())) for row in (tools/'cue-times.tsv').read_text('utf8').splitlines() if row.strip()]
hits.extend([(0x103,-1,2,6),(0x103,-2,2,2),(0x108,-3,2,1),(0x108,-4,2,2),(0x108,-5,2,3)])
sounds=sorted(set((room,bank,id) for room,t,bank,id in hits))
data=bytearray(struct.pack('<4sI',b'SFX1',len(sounds)))
for room,bank,id in sounds:
    voices=[row for row in table if (row['key'],int(row['bank']),int(row['id']))==('R%03X'%room,bank,id)]
    if not voices:raise ValueError((room,bank,id))
    layers=[(decode(row),int(row['gain127'])/127) for row in voices]
    samples=[0.0]*max(len(v) for v,_ in layers)
    for v,gain in layers:
        for i,k in enumerate(v):samples[i]+=k*gain
    peak=max(abs(k) for k in samples)
    cap=(17200 if room==0x10d and bank==2 and id in (1,3,4) else
         4000 if room==0x101 and id in (34,35,36) else
         3100 if bank==3 and id==0 else 10900)
    gain=min(.75,cap/max(1,peak))
    n=len(samples)
    mono=array('h',(round(k*gain*min(1,i/30,(n-i-1)/270)) for i,k in enumerate(samples)))
    data+=struct.pack('<II',(room<<16)|(bank<<8)|id,n)+audioop.tostereo(mono.tobytes(),2,1,1)
(out.parent/'cuefx.pack').write_bytes(data)
(out.parent/'cue-times.tsv').write_text(''.join('%d\t%d\t%d\t%d\n'%r for r in hits),encoding='ascii')
print(len(hits),'events,',len(sounds),'sound effects')
