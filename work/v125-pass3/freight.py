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

def observe():
    assert second
    ps.card(card)
    for i in range(1,2701):ps.step(boot(i))
    while mem[door]!=0 and ps.frame<3210:ps.step()
    ps.step('',3)
    tape=T/'pads'/(run+'.json')
    assert sha(tape.read_bytes())==q['tape']
    seq=iter(j(tape));left=0;key=''
    def advance(target):
        nonlocal left,key
        while ps.frame<target:
            if not left:key,left=next(seq)
            used=min(left,target-ps.frame)
            ps.step(key,used);left-=used
    log=dict(run=run,arrivals=[],trials=[])
    for vi,item in enumerate(q['visits']):
        advance(item['frame'])
        k,cut,pos,hp=sample()
        assert (ps.frame,k,cut,pos,hp)==(item['frame'],item['r'],item['cut'],item['pos'][:3],item['hp']),(run,vi,ps.frame,k,cut,pos,hp)
        if k in ['505','606','600','602']:
            log['arrivals'].append(dict(visit=vi,state=memo(),previous=read(stage+6,'H')[0]))
            savej('freight-'+run,log)
        if k!='606':continue
        print('visit',vi,ps.frame,round(time.perf_counter()-time0,1),flush=True)
        s=cp()
        if not any(r[2:3]==[1]and r[4]=='505'for r in active()):break
        for offset in [0,36,72,132,180]:
            for turn,n in [('',0),('left',2),('left',4),('left',6),('right',4),('right',8),('left',10),('right',12)]:
                go(s)
                if offset:ps.step('',offset)
                if n:ps.step(turn,n)
                path=[]
                rec=dict(visit=vi,wait=offset,turn=turn,n=n,trace=path)
                log['trials'].append(rec)
                for i in range(100):
                    st0=state()
                    x,y,z0=st0['xyz']
                    if i%10==0:path.append(st0)
                    if mem[door] or st0['scene']!='606':break
                    off=math.atan2(-( -17100-z0),11700-x)*4096/(2*math.pi)
                    delta=(off-st0['yaw']+2048)%4096-2048
                    key0='up square'+(' x'if i%2 else '')
                    if i>=6 and abs(delta)>68:key0+=(' left' if delta<0 else ' right')
                    ps.step(key0,4)
                rec['end']=state()
                if not mem[door] and sample()[0]=='606':continue
                for i in range(180):
                    ps.step('',6)
                    if mem[door]==0 and sample()[0]!='606':break
                rec['next']=memo();rec['previous']=read(stage+6,'H')[0]
                print('exit',vi,offset,turn,n,sample()[0],rec['previous'],flush=True)
                if sample()[0]=='505':
                    for i in range(125):
                        ps.step('x'if i%2 else '',8)
                        if i%12==0:path.append(memo())
                        if sample()[0]=='606'and not mem[door]:break
                    rec['last']=memo()
                    savej('freight-'+run,log)
                    return
            savej('freight-'+run,log)
        go(s)
        if vi>=210:break
    savej('freight-'+run,log)
try:
    if not seed:observe();sys.exit(0)
    for i in range(1,2701 if second else 2981):ps.step(boot(i))
    while mem[door]!=0 and ps.frame<3210:ps.step()
    ps.step('',3)
    assert sample()[0]==('104' if second else '100')and word(st)>>30==(disc-1)*2+int(second)
    if seed:make()
    
finally:ps.close()
