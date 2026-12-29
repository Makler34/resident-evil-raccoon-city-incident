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
def state():
    k,cut,pos,hp=sample()
    return dict(scene=k,xyz=pos,yaw=read(player+118,'h')[0]%4096,cut=cut,hp=hp,door=mem[door],floor=mem[player+0x106],key20=int(bool(word(save+1424)&(0x80000000>>20))))
def active():
    origin=pt(room)
    events=[]
    for i,raw in enumerate(read(aot,'32I')):
        p=raw&0x1fffff
        if not p or p>=0x1fffc0:continue
        act,flag=read(p,'2B')
        rec=[i,p-origin-2,act,flag]
        if act==1:
            off=p+(20 if flag&128 else 12)
            x,y,z,yaw,a,b,c,f=read(off,'4h4B')
            rec+=[roomid(a,b),[x,y,z],yaw%4096,c,f,*read(off+15,'2B')]
        events.append(rec)
    return events
def cp():
    return (ps.save(),ps.frame)
def go(q):
    ps.load(q[0]);ps.frame=q[1]
def memo():
    return dict(frame=ps.frame,**state(),actions=active())

def contact():
    assert not seed and not second
    for i in range(1,2981):ps.step(boot(i))
    while mem[door]!=0 and ps.frame<3210:ps.step()
    ps.step('',3)
    tape=T/'pads'/(run+'.json')
    assert sha(tape.read_bytes())==q['tape']
    v=q['visits'][7]
    assert v['r']=='103' and v['id']=='11B:2314'
    for k,n in j(tape):
        if ps.frame==v['frame']:break
        ps.step(k,min(n,v['frame']-ps.frame))
    assert tuple(sample())==(v['r'],v['cut'],v['pos'][:3],v['hp'])
    assert [1,13994,4,49] in active()
    p=pt(aot+4)
    assert read(p+12,'H')[0]==0
    base=pt(room)
    tables=[pt(base+off)for off in (60,64) if word(base+off)]
    ptrs=[(a+read(a,'H')[0])|0x80000000 for a in tables]
    def match():
        raw=bytes(mem[0x80000:0x100000])
        loc=[]
        for expected in ptrs:
            for a in re.finditer(re.escape(struct.pack('<I',expected)),raw):
                i=a.start()+0x80000
                if mem[i-8]&128:
                    loc.append([hex(i|0x80000000),mem[i-8],mem[i-7],hex(expected),hex(word(i+4))])
        return loc
    cp0=cp()
    log=dict(run=run,entrance=memo(),expect=list(map(hex,ptrs)),prior=match(),actor=read(p+2,'BBhhHHH'),results=[])
    for rot in [60,64,56,52,68,72,48,76,80,84,88,92,96,44,40,36,32]:
        for fwd in [0,6,12,18]:
            go(cp0)
            ps.step('left',rot)
            if fwd:ps.step('up',fwd)
            ps.step('',4)
            before=memo()
            hits=[]
            for frame in range(30):
                ps.step('x'if frame<6 else '')
                m=match()
                if m:hits.append(dict(dt=frame+1,pointers=m))
                if len(hits)>=3:break
            log['results'].append(dict(rot=rot,fwd=fwd,initial=before,after=state(),hits=hits))
            if hits:
                ps.step('',60)
                log['later']=memo()
                print(run,rot,fwd,hits[0],state(),flush=True)
                return log
    print('no match',run,log['results'][0]['initial'],flush=True)
    return log
try:savej('yard-'+run,contact())
finally:ps.close()
