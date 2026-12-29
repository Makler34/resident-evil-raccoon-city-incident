from common import *
sources()
sys.argv[1:]=[str(Q)]

def sha(b):return hashlib.sha256(b).hexdigest()
import subprocess
sys.path.insert(0,str(R3.resolve()));sys.path.insert(0,str(R2.resolve()))
from tools.re2_spatial import scd as sc2,rdt as rd2
from tools.re3_spatial import scd as sc3,decode as rd3
sys.path.insert(0,str(U.resolve()))
from inputs import Disc,u32
disc=Disc(Path("E:/RE3/disc/RE3.bin"))
def rdt3(scene):
    b=disc.read(f"CD_DATA/STAGE{scene[1]}/{scene}.ARD")
    assert len(b)==u32(b,0) and u32(b,4)==10
    pos=2048+sum((u32(b,8+8*i)+2047)&~2047 for i in range(8))
    return b[pos:pos+u32(b,72)]

from tools.re3_spatial import events
from tools.re3_spatial.decode import quad
from tools.re3_spatial.events import area
home=Path.cwd()
os.chdir(R2)
try:specs=sc2.specs()
finally:os.chdir(home)
discs=[Disc(next(Path(f"E:/RE2/disc{n}").glob("*Track 1*.bin"))) for n in (1,2)]

opnames={int(x['op'],16):x for x in rows(U/'opcodes.tsv')}
ports=src('portals')
roomids={'2':'103 11B 200 505 600 601 602 603 604 605 606 607 609 60A 60B 608 611'.split(),'3':'R110 R125 R10A R124 R111 R205 R206 R207 R211 R212 R216'.split()}
def readscript(r):
    k=r['scene']
    if r['game']=='2':
        meta=j(R2/r['origin'])
        b=discs[int(r['disc'])-1].read(meta['resource']['path'])
        procedures,notes=sc2.procedures(b,*rd2.header(b))
        code={op.at:b[op.at:op.after] for pg in procedures.values()for op in pg}
    else:
        b=rdt3(k);section=rd3.section(b,rd3.split(b),'scd')
        procedures,notes=sc3.decode(section)
        code={p:d for pr in procedures for p,d in pr.items()}
    assert not notes and sha(b)==r['rdt_sha256'] and len(code)==int(r['ops']),k
    return code

checks=[];reg=[];events=[];writes=[];links=defaultdict(set)
for r in src('resources'):
    g,n,k=r['game'],r['disc'],r['scene']
    if k not in roomids[g]:continue
    code=readscript(r)
    onto={pc:opnames[d[0]]['re'+g] for pc,d in code.items()}
    sites={int(z['pc']):z for z in ports if z['src']==k and z['disc']==n}
    assert set(sites)=={pc for pc,v in onto.items()if v in ('Door_aot_set','Door_aot_set_4p')}
    slot=defaultdict(set);promote=[];mods=[];calls=[];vars1=set();varset=[];other=[];overlap=[]
    aots={}
    for pc,d in sorted(code.items()):
        op=onto[pc]
        common=dict(game=g,disc=n,scene=k,pc=pc,op=op)
        if 'aot' in op.lower():
            idx0=d[1]
            new=d[2] if op!='Aot_on' else None
            if op in ('Door_aot_set','Door_aot_set_4p'):
                assert new==1
                amt=len(d)-18
                st,room=struct.unpack_from('BB',d,amt+8)
                target=('R'if g=='3'else '')+f'{st%9+1:X}{room:02X}'
                assert sites[pc]['dst']==target
                links[(n,k)].add(target)
                slot[idx0].add(pc)
            elif op=='Aot_reset':
                if new==1:promote.append((pc,idx0))
            elif op=='Aot_on':calls.append((pc,idx0))
            elif new==1:other.append(pc)
            if op not in ('Aot_reset','Aot_on'):aots[pc]=(idx0,new,len(d))
            reg.append(dict(**common,fields=d[4:].hex() if op not in ('Aot_reset','Aot_on') else '',slot=idx0,action=new,target=sites[pc]['dst'] if pc in sites else '',arg6=d[4:10].hex() if op=='Aot_reset'else ''))
        vi={'Save':1,'Copy':1,'Calc':3,'Calc2':2,'Member_copy':1}.get(op)
        if vi is not None:
            v=d[vi]
            vars1.add(v)
            if v in [24,25]:varset.append((pc,v))
            writes.append(dict(**common,target_type='variable',target=v,range_end=v,affected='stage'if v==24 else 'room'if v==25 else ''))
        if op=='Work_copy':
            a=pc+4+d[2];b=a+int(bool(d[3]))
            mods.append((pc,a,b))
            writes.append(dict(**common,target_type='script',target=a,range_end=b,affected=join(str(t)+'/'+onto[t]for t,x in code.items() if not (a>t+len(x)-1 or b<t))))
        if k in roomids[g]:
            if op in ['Set','Ck','Cmp','Ifel_ck','Aot_reset','Aot_on','Work_copy','Save','Copy','Calc','Calc2','Member_copy','Door_aot_set','Door_aot_set_4p','Evt_exec','Gosub']:
                events.append(dict(**common,control_bytes=d[1:6].hex(),length=len(d)))
    for pc,a,b in mods:
        for t,x in code.items():
            if b<t or a>=t+len(x):continue
            if a<=t or 'aot' in onto[t].lower() or onto[t] in ('Work_copy','Save','Copy','Calc','Calc2','Member_copy'):overlap.append([pc,t,onto[t]])
    resets=[(pc,s,sorted((p,ty)for p,(j0,ty,l) in aots.items()if j0==s and ty!=1)) for pc,s in promote]
    targets=sorted(links[n,k])
    assert not other,(k,other)
    checks.append(dict(game=g,disc=n,scene=k,instructions=len(code),slots=J({s:sorted(z) for s,z in slot.items()}),destinations=join(targets),door_count=len(sites),other_action1=join(other),reset_to1=J(resets),on=J(calls),writes=J(mods),overlap=J(overlap),variable_ids=join(sorted(vars1)),stage_room=J(varset),rdt_sha256=r['rdt_sha256']))
    if k in ['103','609','602','R110','R125','R206','R211','R212','60A']or varset or overlap:print(k,n,len(code),targets,'special',resets[:3],overlap[:3],varset[:3])
tab('static.tsv',checks)
tab('aot.tsv',reg)
tab('writers.tsv',writes)
tab('control.tsv',events)
