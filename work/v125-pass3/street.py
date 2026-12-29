from probe import *
from tools.re3_runtime.doors import sections
D0=R3/'campaign/SLUS-00923/routes'
areas={'R110','R125','R206','R211','R212','R10A','R124','R111','R205','R207','R216'}
sec={k:sections(k)for k in areas}
index={p['src']+'+'+p['pc']:p for p in src('portals')if p['game']=='3'}
tapes={}
def tape(name):
    if name not in tapes:
        steps=parse(txt(D0/(name+'.txt')))
        tapes[name]=[b for n,b in steps for i in range(n)]
    return tapes[name]
def actions(k):
    root=h.read(ram.SCRIPT)
    events=[]
    for i in range(32):
        p=h.read(ram.G+0x2158+i*4)
        if not 0x80010000<=p<0x801fffd0:continue
        act,flag=h.read(p,'B'),h.read(p+1,'B')
        pc=p-root-2
        q=[i,pc,act,flag]
        if act==1:
            raw=p+(20 if flag&128 else 12)
            dest=f"R{h.read(raw+8,'B')+1}{h.read(raw+9,'B'):02X}"
            q+=[dest,[h.read(raw+x,'h')for x in [0,2,4]],h.read(raw+6,'H')%4096,*[h.read(raw+x,'B')for x in [10,11,15,16]]]
        elif act==4:
            q+=[[h.read(p+(20 if flag&128 else 12)+x,'B')for x in range(6)]]
        events.append(q)
    return events
def snap3():
    k=ram.room_id(h)
    if k not in sec or not ram.same_room(h,sec[k]):return None
    r=ram.player(h)
    r['actions']=actions(k)
    return r
def enter(name):
    a=j(D0/(name+'.json'))
    seen={s['tick']:(vv['scene'],s['player']) for vv in a['visits'] if vv['scene']in areas for s in vv['samples']}
    return dict(name=name,sha=sha((D0/(name+'.txt')).read_bytes()),ranges=[],captures=[],reference=0),seen
def jump(name,hi):
    cmds=tape(name)
    assert h.tick<=hi<=BOOT+len(cmds)
    for k,g in itertools.groupby(cmds[h.tick-BOOT:hi-BOOT]):
        h.advance(len(list(g)),k)
def run(name,hi,doc,seen):
    cmds=tape(name)
    last=None
    while h.tick<hi:
        h.advance(1,cmds[h.tick-BOOT])
        s=snap3()
        if h.tick in seen:
            k,orig=seen[h.tick]
            assert s and s['logical']==k and all(s[i]==v for i,v in orig.items() if i!='var32'),(h.tick,name,k,s,orig)
            doc['reference']+=1
        if not s:last=None;continue
        k=s['logical']
        inside=0
        if k=='R211':
            x,y,z=s['xyz']
            inside=int(-15218<=x<=-12878 and -18117<=z<=-16317 and s['floor']==0)
        if k=='R206':
            x,y,z=s['xyz']
            inside=int((x-16147)**2+(z+10359)**2<=1400**2)
        event=s.pop('actions')
        key=(k,s['hero'],s['cut'],s['floor'],s['stop'],inside,event)
        if last!=key:
            doc['ranges'].append(dict(scene=k,first=s,last=s,actions=event,inside=inside))
            last=key
        else:doc['ranges'][-1]['last']=s
    log(name,h.tick,len(doc['ranges']),doc['reference'])
def probe(source,doc,reason):
    backup=h.checkpoint()
    for seq in ['x6 w12 x6 w20 x6 w20 x6 w18 x6 w40','ds6 w22 ux8 w10 x6 w10 x6 w60','l24 ux8 w10 x6 w10 x6 w60','r24 ux8 w10 x6 w10 x6 w60']:
        h.rewind(backup)
        row=dict(label=reason,seq=seq,first=snap3(),trace=[])
        if not row['first'] or row['first']['logical']!=source:break
        for n,b in parse(seq):
            h.advance(n,b);row['trace'].append(snap3())
        if ram.room_id(h)!=source or not ram.same_room(h,sec[source]):
            h.advance(460);row['trace'].append(snap3());row['destination']=ram.room_id(h)
        doc['captures'].append(row)
    h.rewind(backup)

M=0x800D4590+0x75C8
def detail(k):
    slot,i=(14,23)if k=='R206'else(5,11)
    r=ram.player(h)
    if r['logical']!=k or not ram.same_room(h,sec[k]):return {}
    a=h.read(ram.G+0x2158+slot*4)
    if not 0x80010000<=a<0x801fff00:return {}
    t=h.read(h.read(ram.ROOM)+0x3c)
    r.update(slot=slot,act=h.read(a,'B'),id=h.read(a+12,'H'),pc=a-h.read(ram.SCRIPT)-2,
        flags=[ram.flag(h,3,f)for f in [18,49,50]],mess=h.read(M,'B'),pointer=h.read(M+8),expected=t+h.read(t+2*i,'H'),dispatch=[h.read(0x8009e0bc+4*x)for x in [1,4]])
    return r
def interact(k):
    s=detail(k);c=h.checkpoint()
    log(k,s)
    trials=[]
    for rot in [-30,-24,-36,-18,-42,-12,0,6,-6,-48,-54,-60,12,18,24,30,36,42,48,54,60,66,-66]:
        for fwd in (12,18,24,30,36,42,48,54,6,0):
            h.rewind(c)
            if rot:h.advance(abs(rot),'left'if rot>0 else'right')
            if fwd:h.advance(fwd,'up')
            h.advance(8)
            a=detail(k)
            if not a or a['mess']&128:continue
            rec=dict(turn=rot,up=fwd,initial=a)
            trials.append(rec)
            for i in range(32):
                h.advance(1,'cross' if i<8 else '')
                if h.read(M,'B')&128:
                    b=detail(k);rec['hit']=b
                    if b and b['pointer']==a['expected'] and b['act']==4 and b['id']==(23 if k=='R206'else 11):
                        h.advance(65);rec['later']=detail(k)
                        log('hit',k,len(trials),rot,fwd,b)
                        return dict(start=s,n=len(trials),success=True,test=rec)
                    break
    return dict(start=s,n=len(trials),success=False,hits=[x for x in trials if x.get('hit')][:2],sample=trials[:2])
def job():
    h.advance(650)
    ram.button_sequence(h)
    assert h.tick==BOOT and flags(h)[:2]==[0,0] and h.ram.readonly
    doc={}
    for tick in (129194,129169,129148,129245):
        jump('main',tick)
        checkpoint=h.checkpoint()
        doc[tick]=interact('R206')
        savej('street',doc)
        if doc[tick]['success']:break
        h.rewind(checkpoint)
h=host(Run)
try:job()
finally:h.close()
