from common import *
sources()
snapshot()
sys.argv[1:]=[str(Q)]
P=Path
from pathlib import Path as P
def sha(b):return hashlib.sha256(b).hexdigest()
import subprocess
sys.path.insert(0,str(R3.resolve()));sys.path.insert(0,str(R2.resolve()))
from tools.re2_spatial import scd as sc2,rdt as rd2
from tools.re3_spatial import scd as sc3,decode as rd3
sys.path.insert(0,str(U.resolve()))
from inputs import Disc,u32
disc=Disc(P("E:/RE3/disc/RE3.bin"))
def rdt3(scene):
    b=disc.read(f"CD_DATA/STAGE{scene[1]}/{scene}.ARD")
    assert len(b)==u32(b,0) and u32(b,4)==10
    pos=2048+sum((u32(b,8+8*i)+2047)&~2047 for i in range(8))
    return b[pos:pos+u32(b,72)]

from tools.re3_spatial import events
from tools.re3_spatial.decode import quad
from tools.re3_spatial.events import area
home=P.cwd()
os.chdir(R2)
try:specs=sc2.specs()
finally:os.chdir(home)
discs=[Disc(next(P(f"E:/RE2/disc{n}").glob("*Track 1*.bin"))) for n in (1,2)]
def cameras(b):
    pos=u32(b,36)
    return [struct.unpack_from('<H6i',b,pos+32*i+2)for i in range(b[1])]
def walls(b,game):
    off=u32(b,32)
    count=u32(b,off+(4 if game=='2' else 0))-1
    assert 0<=count<1024
    a=[]
    for i in range(count):
        v=off+16*(i+1)
        if game=='2':
            x,z,w,d=struct.unpack_from("<hhHH",b,v)
            a.append((x,z,x+w,z+d))
        else:a.append(struct.unpack_from('<4h',b,v))
    return a
stats=[];portals=[];action=[];items=[];more=[];cross=[];details=[];views={};bounds={}
old={(x['game'],x['disc'],x['id']):x for x in dr}
opnames={int(x['op'],16):x for x in rows(U/'opcodes.tsv')}
known={x['scene']:x for x in rows(D/'rooms.tsv')}
def inspect(g,n,k,b,code,gaps,scd0,fn,origin,meta,doorconditions):
    key=(g,n,k)
    cams=views[key]=cameras(b)
    boxes=bounds[key]=walls(b,g)
    doors=[];sp=[];it=[];reset=[];invoke=[];other=[]
    for pc,d in sorted(code.items()):
        op=d[0]
        if op in ((59,104) if g=='2' else (97,98)):
            assert len(d) in [32,40]
            x,y,z,yaw,level,room,cut,floor=struct.unpack_from('<3hH4B',d,len(d)-18)
            dest=('R' if g=='3' else '')+f'{level+1:X}{room:02X}'
            rid=k+(':' if g=='2' else '.scd.')+str(pc)
            raw=old.get((g,n,rid))
            if raw:
                assert raw['dst']==dest.lstrip('R') and json.loads(raw['landing_xyz'])==[x,y,z] and int(raw['key'])==d[-2],rid
            if len(d)==32:
                px,pz,w,h=struct.unpack_from('<hhHH',d,6)
                vertices=[[px,pz],[px,pz+h],[px+w,pz+h],[px+w,pz]]
            else:vertices=quad(d,6)
            a=dict(game=g,disc=n,src=k,pc=pc,rdt_offset=scd0+pc,handler=opnames[op]['re'+g],slot=d[1],action=d[2],src_floor=d[4],vertices=J(vertices),dst=dest,xyz=J([x,y,z]),yaw=yaw%4096,cut=cut,dst_floor=floor,lock=d[-3],key=d[-2],reset='',invoke='',gate=J(doorconditions.get(pc,{})),first_pass=int(bool(raw)))
            portals.append(a);doors.append(a)
        if op in ((78,105,141) if g=='2' else (103,104)):
            if g=='3':
                assert len(d)in (22,30)
                it.append((pc,d[-8],d[4],struct.unpack_from('<hh',d,6)))
        if op in ((68,142) if g=='2' else (125,)):sp.append(pc)
        if op==(70 if g=='2' else 101):reset.append((pc,d[1],d[2]))
        if op==(71 if g=='2' else 102):invoke.append((pc,d[1]))
        if op in ((44,103) if g=='2' else (99,100)) and d[2]==1:other.append(pc)
    for x in doors:
        x.update(reset=join(str(a)+'='+str(t) for a,s,t in reset if s==x['slot']),invoke=join(a for a,s in invoke if s==x['slot']))
    if g=='2':
        it=[(r['offset'],r['item'],r.get('floor',''),[r['args'].get('X'),r['args'].get('Z')]) for r in meta['items']['records']]
        assert {a['pc']for a in doors}=={r['offset']for r in meta['doors']['records']}
    for pc,item,floor,xz in it:
        items.append(dict(game=g,disc=n,scene=k,pc=pc,item=item,floor=floor,xz=J(xz)))
    stats.append(dict(game=g,disc=n,scene=k,source=fn,origin=origin,rdt_sha256=sha(b),scd_start=scd0,ops=len(code),notes=len(gaps),doors=len(doors),exits=join(sorted({x['dst']for x in doors})),other_action1=join(other),reset_to1=join(a for a,s,t in reset if t==1),walls=len(boxes),cameras=len(cams),zones=sum(x['kind']=='zone'for x in meta['cameras']['records']),spawns=len(sp),spawn_pc=join(sp),item_ids=join(sorted({a[1]for a in it}))))
for r in rs:
    if r['game']!='2' or r['mode']!='story':continue
    k,n=r['logical'],r['disc']
    meta=j(R2/r['path'])
    fp=meta['resource']['path']
    b=discs[int(n)-1].read(fp)
    assert sha(b)==meta['resource']['sha256']
    procedures,notes=sc2.procedures(b,*rd2.header(b))
    codes={op.at:b[op.at:op.after] for pg in procedures.values() for op in pg}
    inspect('2',n,k,b,codes,notes,0,fp,r['path'],meta,{x['offset']:x['condition']for x in meta['doors']['records']})
print('2',len(stats),len(portals),flush=True)

actual=sorted(f[:-4] for i in range(1,6)for f in disc.folder(disc.locate(f'CD_DATA/STAGE{i}')) if f.endswith('.ARD'))
assert len(actual)==130
extra=j(R3/'story/SLUS-00923/evidence.json')['external']
for k in actual:
    b=rdt3(k)
    ind=rd3.split(b)
    section=rd3.section(b,ind,'scd')
    proc,notes=sc3.decode(section)
    code={p:d for pr in proc for p,d in pr.items()}
    fp=f'CD_DATA/STAGE{k[1]}/{k}.ARD#8'
    # No model or texture data is extracted. Member groups are not used in any conclusion.
    meta=events.build(k,dict(members=[]),{},b,{})
    cond={x['pc']:x['condition']for x in meta['doors']['records']}
    assert set(cond)=={pc for pc,d in code.items() if d[0] in (97,98)}
    origin='local-only'
    if k in known:
        ref=known[k]
        assert sha(b)==ref['rdt_sha256'] and len(code)==int(ref['decode_count']) and sha(section)==ref['scd_sha256']
        origin='decomp/audit/SLUS-00923/rooms.tsv'
    if k in extra:
        a=extra[k]['ard']
        blob=disc.read(a['path'])
        assert sha(blob)==a['sha256'] and blob[a['offset']:a['offset']+a['length']]==b
        assert extra[k]['rid']==b[1] and extra[k]['sca']==len(walls(b,'3'))
        assert {x['pc'] for x in extra[k]['door_sites']}==set(cond)
        origin='story/SLUS-00923/evidence.json#/external/'+k
    if k not in known or k in ['R116','R117']:
        for block in ['geometry','cameras','doors','spawns','conditions']:
            for entry in meta[block]['events' if block=='conditions' else 'records']:
                r={i:v for i,v in entry.items()if i not in ('matching_blocks','occlusion','visibility','resource')}
                details.append(dict(scene=k,block=block,kind=r['kind'],offset=r['offset'],record=J(r)))
    inspect('3','-',k,b,code,notes,u32(b,72),fp,origin,meta,cond)
for a,b in itertools.combinations(sorted(views),2):
    if a[0]==b[0]=='2' and a[1]!=b[1]:continue
    m=set(views[a])&set(views[b])
    defs=set(bounds[a])&set(bounds[b])
    if not m and len(defs)<4:continue
    cross.append(dict(game1=a[0],disc=a[1],src=a[2],game2=b[0],dst=b[2],distinct_equal_cameras=len(m),same_camera_index=sum(x==y for x,y in zip(views[a],views[b])),camera_pairs=join(f'{i}:{k}' for i,x in enumerate(views[a]) for k,y in enumerate(views[b]) if x==y),shared_xz=len(defs),equal_xz_array=int(bounds[a]==bounds[b])))
for name,table in [('resources',stats),('portals',portals),('items',items),('overlap',cross),('supplement',details)]:tab(name+'.tsv',table)
print(len(stats),len(portals),len(items),len(cross),len(details),Counter((r['game'],r['notes'])for r in stats))
