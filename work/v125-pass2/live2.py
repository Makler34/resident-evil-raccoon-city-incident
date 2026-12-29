from common import *
import tempfile,time
T=R2/'tools/re2_spatial/runtime'
sys.path.insert(0,str(R2.resolve()))
from tools.re2_spatial.runtime.core import PSX
runtime=Path(os.environ.get('RE2_RUNTIME','E:/RE2/work/trace'))
run=sys.argv[1]
seed=run.startswith('seed')
disc=int(run[-1])if seed else 1 if run.startswith('leon')else 2
second='_b-'in run
q=None if seed else j(T/'visits'/(run+'.json'))
if second:
    with tempfile.TemporaryDirectory(prefix='rc125-card-') as tmp:
        fn=Path(tmp)/'control'
        subprocess.run([sys.executable,'-B',__file__,'seed'+str(3-disc),str(fn)],check=True)
        card=fn.read_bytes()
        assert sha(card)==q['card'],(sha(card),q['card'])
time0=time.perf_counter()
ps=PSX(runtime,Path(f'E:/RE2/disc{disc}'),Path(tempfile.mkdtemp(prefix='rc125-core-')))
# Per-disc symbols from re2_spatial/runtime/engine.py loc(). Only the synthetic B prerequisite
# is generated in isolation, using make_card("empty"). Campaign input is controller-only.
mem=ps.ram
save,sysf,door,aot=(n-72*(disc-1)for n in (0xD44A4,0xCFB74,0xDF348,0xCE558))
st=sysf+100;room=st-0x18B4;stage=save+888;player=st+32
def read(addr,fmt):return struct.unpack_from('<'+fmt,mem,addr)
def word(a):return read(a,'I')[0]
def pt(a):return word(a)&0x1fffff
def roomid(a,b):return f'{a+1:X}{b:02X}'
def boot(i):
    if second:
        if i>360 and (i%37)<3 and (i<750 or i>1900):return 'start'
        return 'x' if i>860 and i<1850 and i%110<5 else ''
    if i<550:return 'start' if i>360 and i%37<3 else ''
    if i in range(830,835):return 'down'
    if any(n<=i<n+4 for n in (870,1040,1170,1300,1450,1600)):return 'x'
    return 'start' if i>=1700 and i%59<3 else ''
def sample():
    a,b,cut=read(stage,'3h')
    return roomid(a,b),cut,list(read(player+56,'3i')),read(player+0x156,'h')[0]
def make():
    assert not word(save+1416) and not word(save+1420)
    struct.pack_into('<I',mem,sysf,word(sysf)|0x200000)
    for i in range(1,16001):
        ps.step('start' if i%150<4 and i<9000 else 'x' if i%130<5 else '')
        if i%100==0 and ps.card()[8192:8194]==b'SC':
            ps.step('',240);break
    b=ps.card()
    assert b[8192:8194]==b'SC'
    with Path(sys.argv[2]).open('xb') as f:f.write(b)
def runpad():
    tape=T/'pads'/(run+'.json')
    assert sha(tape.read_bytes())==q['tape']
    seq=iter(j(tape));left=0
    def advance(target):
        nonlocal left,key
        while ps.frame<target:
            if not left:key,left=next(seq)
            used=min(left,target-ps.frame)
            ps.step(key,used);left-=used
    key=''
    visits=q['visits']
    watch={'103','219','500','501','602','609','700','20E','616','60A','401','403','307','305','30B','600','606','509','60F','11A','11B','102','118','119','703','704','608','611'}
    result=[];changes=[];observations=0
    doors={(p['src'],int(p['pc'])):p for p in out('portals') if p['disc']==str(disc)}
    for vi,item in enumerate(visits):
        advance(item['frame'])
        k,cut,pos,hp=sample()
        assert (ps.frame,k,cut,pos,hp)==(item['frame'],item['r'],item['cut'],item['pos'][:3],item['hp']),(run,vi,ps.frame,k,cut,pos,hp,item['r'])
        origin=pt(room)
        assert [pt(origin+d)-origin if word(origin+d) else 0 for d in (72,76,80)]==item['sections']
        result.append(dict(run=run,visit=vi,scene=k,entry=item.get('id','start'),frame=ps.frame,xyz=J(pos),hp=hp,cut=cut))
        if vi%35==0:
            print(run,vi,k,ps.frame,round(time.perf_counter()-time0,2),flush=True)
            tab(run+'.tsv',result)
            if changes:tab(run+'-live.tsv',changes)
        if k not in watch:continue
        until=visits[vi+1]['request'] if vi+1<len(visits)else item['frame']+1
        prev=None
        while ps.frame<until:
            # Door type, pointer, destination and cut as held by the running engine.
            active=[]
            for n,raw in enumerate(read(aot,'32I')):
                p=raw&0x1fffff
                if not p or p>0x1fffc0 or mem[p]!=1:continue
                pc=p-origin-2
                off=p+(20 if mem[p+1]&128 else 12)
                a,b,c=read(off+8,'3B')
                who=doors.get((k,pc))
                active.append([n,pc,roomid(a,b),c,who['dst'] if who else '?'])
            loc,cut,pos,hp=sample()
            val=(loc,cut,J(active))
            if val!=prev:
                changes.append(dict(run=run,visit=vi,scene=k,frame=ps.frame,until=ps.frame,count=1,logical=loc,cut=cut,xyz=J(pos),hp=hp,doors=val[2]))
                prev=val
            else:
                changes[-1].update(until=ps.frame,count=changes[-1]['count']+1)
            observations+=1
            if ps.frame==until-1:break
            advance(min(ps.frame+6,until-1))
    tab(run+'.tsv',result)
    tab(run+'-live.tsv',changes)
    print('OK',run,len(result),observations,round(time.perf_counter()-time0,2),flush=True)
try:
    if second:ps.card(card)
    for i in range(1,2701 if second else 2981):ps.step(boot(i))
    while mem[door]!=0 and ps.frame<3210:ps.step()
    ps.step('',3)
    assert sample()[0]==('104' if second else '100')and word(st)>>30==(disc-1)*2+int(second)
    if seed:make()
    else:runpad()
finally:ps.close()
