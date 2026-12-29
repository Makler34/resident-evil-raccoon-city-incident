"""Assemble the first chapter locally from owner-supplied assets, never from a guest executable."""
from formats import *
import json, csv, hashlib, subprocess, sys, tempfile, shutil
ROOT=P("E:/RC/Raccoon-City")
TOOLS=ROOT/".local/re3-6c2d39bc5e/tools"
sys.path.insert(0,str(TOOLS))
from re3_spatial.scd import decode
from re3_spatial.events import event_record
out=P(__file__).resolve().parents[1]/'data'
out.mkdir(exist_ok=True)
rooms=[0x100+i for i in [*range(17),*range(0x1d,0x26)]]+[0x200]
reg=list(csv.DictReader((ROOT/'work/donors/registry.tsv').open(encoding='utf-8-sig'),delimiter='\t'))
links=[];doors=[];spawns=[];triggers=[];events=[]
def table(name,rows):
    (out/name).write_text(''.join('\t'.join(map(str,row))+'\n' for row in rows),encoding='utf8')
def encode_rows(num,name,rdt):
    start=u32(rdt,72)
    r=rdt[start:min(x for x in struct.unpack_from('<22I',rdt,8) if x>start)]
    ins,gaps=decode(r)
    if gaps:raise ValueError((name,gaps))
    for proc,code in enumerate(ins):
        for pc,d in code.items():
            op=d[0]
            if op in (0x67,0x68):
                a=event_record(name,dict(pc=pc,proc=proc),bytes([op-4])+d[1:-2],{})
                a.update(dict(zip(('item','quantity','bit','object','flags'),struct.unpack('<HHHBB',d[-8:]))))
                a.update(kind='item',length=len(d))
            elif op in (0x61,0x62,0x63,0x64,0x65,0x66,0x7d,0x7a,0x6e):
                a=event_record(name,dict(pc=pc,proc=proc),d,{})
            else:continue
            a['raw']=d.hex()
            events.append(a)
            if op==0x7d:
                spawns.append([num,pc,a['slot'],a['type'],a['floor'],*a['position'],a['angle'],a['persistence']])
            if 'vertices' not in a:continue
            q=[v for coords in a['vertices'] for v in coords]
            if a['kind']=='door':
                z=a['exit'];target=int(z['logical'][1:],16)
                # The only cross-game doorway ends on the RE2 200 entrance mark.
                if num in [0x110,0x125] and target==0x111:
                    target=0x200;z=dict(position=[-13695,-1800,-26187],angle=-904,cut=0,floor=1)
                links.append([num,pc,a['transition']])
                doors.append([num,target,pc,a['slot'],a['floor'],*q,a['key'],a['lock'],*z['position'],z['floor'],z['angle'],z['cut']])
            else:
                triggers.append([num,pc,a['slot'],a['action'],a['floor'],*q,*[a.get(k,-1) for k in ('item','quantity','bit','object','flags')]])
def room_data(num):
    if num==0x200:
        name="200"
        room=d2.read('PL0/RDT/ROOM2000.RDT')
        data=d2.read('COMMON/BSS/ROOM200.BSS')
        assert u32(room,36)==100 and room[9748:9752]==bytes((44,5,9,49))
        x,z,w,h=struct.unpack_from('<hhHH',room,9754)
        triggers.append([num,9748,5,8,1,x,z,x,z+h,x+w,z+h,x+w,z,-1,-1,-1,-1,-1])
    else:
        name=f'R{num:03X}'
        room=members(d3.read('CD_DATA/STAGE1/'+name+'.ARD'))[8]
        data=d3.read('CD_DATA/STAGE1/'+name+'.BSS')
        assert u32(room,36)==96
        encode_rows(num,name,room)
    return name,room,data
def export_room(num,name,room,data):
    donor='RE2' if num==0x200 else 'RE3'
    entry=next(r for r in reg if name in r['physical'].split(',') and r['donor']==donor)
    assert entry['hd_enabled_by_default']=='true' and entry['hd_profile']==donor
    count=room[1]
    assert len(data)==count*65536
    put('I',num)
    # Headers, cameras, mask groups, collision, lighting. No game script in the pack.
    end=u32(room,72) if num!=0x200 else min(u32(room,i) for i in (60,64,68,72) if u32(room,i))
    chunk(room[:end]);put('I',count)
    with tempfile.TemporaryDirectory() as t:
        for i in range(count):(P(t)/('bg%02d.bs'%i)).write_bytes(data[i*65536:(i+1)*65536])
        bg=subprocess.check_output(['ffmpeg.exe','-nostdin','-v','error','-f','image2','-video_size','320x240','-c:v','mdec','-i',str(P(t)/'bg%02d.bs'),'-frames:v',str(count),'-pix_fmt','bgra','-f','rawvideo','-'])
    assert len(bg)==320*240*4*count
    for i in range(count):
        raw=data[i*65536:(i+1)*65536]
        pixels=bg[307200*i:307200*(i+1)]
        mask=u32(room,u32(room,36)+32*i+28)
        tex=b''
        if mask not in (0,0xffffffff) and u32(room,mask)!=0xffffffff:
            assert mask<end,(name,i,mask,end)
            n=(len(raw.rstrip(b'\0'))+3)&~3
            assert u32(raw,n-4)==1,(name,i,n,u32(raw,n-4))
            off=u32(raw,n-8)
            tex=(sld2 if num==0x200 else sld)(raw[off:])
        chunk(pixels);chunk(tex)
        manifest.append(dict(id=f"{entry['atlas_id']}/{name}/{i:02}",room=name,donor=donor,cut=i,atlas=entry['atlas_id'],hd=True,source='PS1-US',profile=donor,override=None,reason='no verified matching package',maskBytes=len(tex),sourceSha256=hashlib.sha256(raw).hexdigest()))
    print(name,entry['atlas_id'],count,'cuts')
def surface(tex):
    # The source has 1–4 palette rows and 1–4 pages. The renderer keeps 3 pages.
    p=u32(tex,8)
    width,height=struct.unpack_from('<2H',tex,16+p)
    width*=2
    assert height==256 and width in (128,256,384,512,640,768)
    data=bytearray(1568+384*256)
    data[:20]=tex[:20];struct.pack_into('<I',data,8,1548)
    for i in range(min(3,(p-12)//512)):data[20+i*512:532+i*512]=tex[20+i*512:532+i*512]
    for y in range(height):
        k=20+p+y*width
        data[1568+y*384:1568+y*384+min(width,384)]=tex[k:k+min(width,384)]
    return data
actors=[
    (1,'R101',7),(2,'R110',6),(3,'R101',9),(4,'R104',8),(5,'R110',8),
    (6,'R10D',6),(7,'R102',10),(8,'R107',10),(9,'R107',14),(10,'R107',18),(11,'R109',5),
    (12,'R101',11),(13,'R10D',10),(14,'R108',6),(15,'R105',6)]
def models():
    put('I',1+len(actors))
    put('I',0);player(d3,'CD_DATA/PLD/PL00',True)
    for ident,room,n in actors:
        m=members(d3.read('CD_DATA/STAGE1/'+room+'.BIN'))
        b=m[n];u=array(b)
        put('I',ident)
        clips=[]
        # Sections 6/7 are partner tracks, e.g. 15-bone victim even in a 17-bone dog file.
        for j in (2,4):
            if u[j+1]-u[j]<=4:continue
            assert u16(b,u[j+1]+4)==u16(b,u[3]+4)
            for i in range(u16(b,u[j]+2)//8):clips.append((b,u[j],u[j+1],i))
        print('token',ident,'motions',len(clips))
        model(f'{room}/{n}',b,surface(m[n-1]),u[2],u[3],u[14],u[0] if u32(b,u[0]) else 0,True,clips)
    collection(d3,'CD_DATA/PLD/PL00',True)
def tables():
    table('doorfx.tsv',links);table('doors.tsv',doors);table('triggers.tsv',triggers);table('spawns.tsv',spawns)
    (out/'events.json').write_text(json.dumps(events,separators=(',',':')),encoding='utf8')
    shutil.copyfile(ROOT/'work/hd-packs/profiles.json',out/'profiles.json')
    print(len(doors),'doors',len(triggers),'triggers',len(spawns),'spawn declarations')
if __name__=='__main__':
    manifest=[]
    if '--models' in sys.argv:
        models();sys.exit()
    rows=[(q,*room_data(q)) for q in rooms]
    tables()
    if '--tables' in sys.argv:sys.exit()
    pack.extend(b'RPD3');put('I',len(rooms))
    for row in rows:export_room(*row)
    (out/'views.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=1),encoding='utf8')
    models()
    (out/('rooms.new' if '--staging' in sys.argv else 'rooms.pack')).write_bytes(pack)
    print(len(manifest),'views, bytes',len(pack),hashlib.sha256(pack).hexdigest())
