"""Walk, climb, check the scene at the target, then trigger gameplay actions."""
from runtime import *
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0,str(CONTROLS))
import first_play as fp
import vertical as old
import lock_routes as doors
import contacts

def walk(data):
    game,out,release,story,source=data
    tag=source.stem.removeprefix('hold_')
    key=tag.split('edge')[0]
    name=story+'-'+source.stem
    room=(key[:3] if key in old.runs else '10D' if key in ('return','alley') else
          '101' if key=='warehouse' else '106' if key in ('map','crate','crate_hold') else '108')
    path=record(out/(name+'.txt'),align(tape(source),release))
    with tempfile.TemporaryDirectory() as td:
        tmp=Path(td)
        t=play(fresh(game,tmp/'run'),tmp/'trace',story,path)
        log=sha(tmp/'trace/trace.tsv')
    # For paths with a return via the same room, select the last arrival, not a time constant.
    visits=[i for i,r in enumerate(t) if r['room']==room and (not i or t[i-1]['room']!=room)]
    require(visits,name+' нет входа в '+room)
    start=locate(t,name,lambda r:r['room']==room and r['page']=='0' and r['scene']=='0'
                 and r['mode']!='-1',visits[-1],3200)
    if room=='104':
        # The return visit starts before two pickups. Reach the stair landing after the second one.
        picked=event(t,'take-65',room,start,1800)
        start=locate(t,'площадка над лестницей',lambda r:r['room']==room and r['page']=='0' and r['y']=='-3600',picked,240)
    seq=t[start:]
    table(out/(name+'.tsv'),'tick room cut x y z yaw hp keys mode pose page event',map(old.sample,seq))
    events=[r['event']for r in seq]
    ensure(all(r['room']==room for r in seq) and int(seq[-1]['hp'])>0,name+' уход с места')
    def one(ev):
        ensure(events.count(ev)==1,name+' '+ev)
        return events.index(ev)
    def levels(segment, heights):
        pos=0
        for n,h in enumerate(heights):
            hit=locate(segment,name+' высота '+str(h),lambda r:int(r['y'])==-1800*h,pos,1600)
            if n:
                v=segment[pos-1:hit+1]
                dy=[abs(int(a['y'])-int(b['y']))for a,b in zip(v,v[1:])]
                ensure(sum(d>0 for d in dy)>5 and max(dy)<500 and any(int(r['keys'])&384 for r in v)
                       and any(r['mode'] in ('10','14','15') for r in v),name+' непрерывность и управление')
            pos=hit+1
    if key in old.runs:
        ensure(all(r['page']=='0'for r in seq),name+' меню')
        levels(seq,old.runs[key][1])
        if key=='104_10_12':
            ensure(one('grab')<one('break-free')<len(seq)-1,name+' освобождение')
    elif key in ('warehouse','miss'):
        ensure('climb'not in events and all(r['y']==('-1800' if key=='warehouse'else '0') for r in seq)
               and (key!='warehouse' or 'read-484'in events),name+' запрет')
    else:
        a,b=one('climb'),one('on-container')
        ensure(a<b and int(seq[b]['y'])==int(seq[a]['y'])-1800 and int(seq[a]['keys'])&1,name+' подъём')
        if key=='north':
            ensure('descend'not in events and all(r['y']=='-1800' for r in seq[b:]) and
                   any(int(r['keys'])&1 and 700<=int(r['yaw'])<=1400 for r in seq[b:]),name+' закрытый край')
        elif key=='crate_hold':
            ensure('descend'not in events and seq[-1]['y']=='-3600',name+' удержание')
        else:
            c=one('descend')
            e=one('scene-0-5556'if key=='alley' else 'landed')
            ensure(b<c<e and seq[e]['y']==seq[a]['y'],name+' спуск')
            if key=='return':
                ensure(int(seq[e]['x'])>int(seq[c]['x'])+500 and 'scene-0-5556'not in events,name+' разворот')
            if key!='alley':
                ensure(seq[-1]['page']=='0'and any(seq[-1][k]!=seq[e][k]for k in ('x','z')),name+' управление')
            if key in ('east','south','west'):
                axis,sign={'east':('x',1),'south':('z',1),'west':('x',-1)}[key]
                ensure((int(seq[e][axis])-int(seq[c][axis]))*sign>500,name+' направление')
            if key=='map':
                see,opened=one('inspect-1034'),one('map-164')
                ensure(b<see<opened<c and seq[see]['inventory']==seq[opened]['inventory']==seq[-1]['inventory'],name+' карта')
                levels(seq[opened:c],[2,5,2])
                ensure({'11','12'}<={r['cut']for r in seq[opened:c]},name+' ракурсы')
    return [name,start,len(t)-1,room,' '.join(filter(None,events)),sha(path),log]

def vertical(game,out,release):
    d=out/'v7-vertical'
    d.mkdir()
    dump(d/'identity.json', {k:sha(game/k)for k in (*programs(game),'data/rooms.pack','data/action.pack')})
    sources=sorted((CONTROLS/'steps').glob('*.txt'))
    require(len(sources)==27,'состав вертикальных проверок')
    tasks=[(game,d,release[s],s,source)for s in ('AB','BA') for source in sources]
    with ThreadPoolExecutor(max_workers=3) as pool:
        jobs=[pool.submit(walk,task)for task in tasks]
        results=[]
        errors={}
        for task,job in zip(tasks,jobs):
            try:
                results.append(job.result())
            except Exception as e:
                errors[task[3]+'-'+task[4].stem]=repr(e)
    table(d/'results.tsv','case begin end room events input trace',results)
    dump(d/'incomplete.json',errors)
    require(not errors,'см. v7-vertical/incomplete.json '+str(errors)[:200])
    return '54 подхода в обеих историях, включая контроль отказа','v7-vertical/results.tsv'

def slopes(game,out,release):
    d=out/'v7-incline'
    d.mkdir()
    proofs=[]
    for story in ('AB','BA'):
        path=record(d/(story+'.txt'),align(tape(CONTROLS/'incline/slope.txt'),release[story]))
        with tempfile.TemporaryDirectory()as name:
            tmp=Path(name)
            t=play(fresh(game,tmp/'g'),tmp/'log',story,path)
            log=sha(tmp/'log/trace.tsv')
        k=event(t,'enter-108','108')
        # A detour before these ramps may pass another grade. Select the controlled approach.
        start=locate(t,'площадка 108',lambda r:r['room']=='108'and r['y']=='0'and r['mode']!='-1',k,240)
        require(t[-1]['room']=='108','выход раньше последнего замера')
        seq=t[start:]
        table(d/(story+'.tsv'),'tick room cut x y z yaw hp keys mode pose page event', map(old.sample,seq))
        edges=[]
        for r in seq:
            if r['y'] in ('0','-400') and (not edges or r['y']!=edges[-1]['y']):
                edges.append(r)
        ensure([r['y']for r in edges]==['0','-400','0','-400','0'] and all(r['room']=='108'for r in seq),'высоты '+str([(e['x'],e['y'])for e in edges]))
        x=[int(r['x'])for r in edges]
        ensure(x[1]>-13690 and x[2]<-14490 and x[3]<-11075 and x[4]>-10275 and int(t[-1]['x'])>x[4] and t[-1]['page']=='0','направления')
        proofs.append([story,','.join(r['tick']for r in edges),','.join(r['y']for r in edges),sha(path),log,sha(game/cli(game))])
    table(d/'slopes.tsv','story ticks heights input_sha256 trace_sha256 exe_sha256',proofs)
    return 'Два склона в обе стороны в двух историях','v7-incline/slopes.tsv'

def locks(game,out,release):
    loc=out/'locks'
    loc.mkdir()
    doors.here=out
    for key in doors.cases:
        seed=SEED/'extra/locks/130.txt' if key=='130' else CONTROLS/f'locks/{key}.txt'
        record(loc/(key+'.txt'),align(tape(seed),release['AB']))
    with ThreadPoolExecutor(max_workers=2)as pool:
        jobs=[pool.submit(doors.live,game,out,s,key)for s in ('AB','BA')for key in doors.cases]
        result=[j.result() for j in jobs]
    table(out/'locks.tsv','story case room target tick sound end hp input trace',result)
    ensure(len(result)==12,'замки')
    return 'Проверены 12 подходов к закрытым и доступным дверям','locks.tsv'

def grips(game,out,raw):
    evidence=[]
    for name,(story,model,side,slot)in contacts.cases.items():
        first=raw/'v7-chapter'/story/'trace.tsv'
        require(first.exists(),'нет маршрута к машинке')
        pilot=rows(first)
        i=event(pilot,'save-1','100')
        require(pilot[i-1]['page']=='6' and 'aot-94,'in pilot[i-1]['target'],'машинка')
        file=record(out/(name+'-start.txt'),tape(raw/'v7-chapter/input.txt')[:i])
        with tempfile.TemporaryDirectory() as td:
            d=Path(td)
            app=fresh(game,d/'game')
            opening_trace=play(app,d/'intro',story,file)
            prefix(pilot,opening_trace,i)
            save=app/'saves'/story/'01.sav'
            before=sha(save)
            trace=play(app,d/'grip',story,CONTROLS/'grip'/(name+'.txt'),1)
            ensure(sha(save)==before,'самопроизвольное изменение слота')
            j=event(trace,'grab',name[:3])
            t=trace[j:]
            ensure(t[0]['pose']==f'3:{model}:{side}:0'and f'{slot}:2:{model}:{15 if side==6 else 12}:0'in t[0]['cast'].split(','),'позы захвата')
            amount=5 if side==6 else 30
            for hit,k in enumerate([10,40,70] if side==6 else [20,58],1):
                ensure(t[k]['event']==f'damage-{amount}' and int(t[k]['hp'])==int(t[0]['hp'])-amount*hit,'урон при захвате')
            end=event(t,'break-free')
            death=event(t,'game-over')
            ensure(len({q['pose'] for q in t[:18]})>4 and end<death and t[-1]['page']=='11'and t[-1]['hp']=='0','освобождение и гибель')
            if side!=6:
                z=locate(t,'0 HP',lambda r:r['hp']=='0')
                ensure(t[z]['page']=='0'and all(any(v['event']==key for v in t[z:])for key in ('grab','break-free')),'после последнего захвата')
            evidence.append([name,story,i,j,j+end,j+death,amount,sha(d/'grip/trace.tsv')])
    table(out/'holds.tsv','case story save grab release death damage trace',evidence)
    ensure(len(evidence)==4,'набор захватов')
    return 'Четыре захвата, позы, урон, освобождение и гибель','holds.tsv'

def yard(game,out,release):
    evidence=[]
    pilots={}
    region=bytes(fp.wall(fp.background(game)))
    required=['door-572','enter-108','door-230','enter-105','unlock-156','door-532','enter-103','door-148','enter-105']
    for story in ('AB','BA'):
        seq=align(tape(CONTROLS/'inputs/yard.txt'),release[story])
        pilot=trial(game,story,record(out/(story+'-yard.txt'),seq))
        pilots[story]=(pilot,seq)
        k=0
        for ev in required:
            k=event(pilot,ev,None,k,15000)
        ensure(sum(r['event']=='unlock-156'for r in pilot)==1 and pilot[-1]['room']=='105'
               and '156'in pilot[-1]['locks'].split(',')and pilot[-1]['page']=='0','замок 156')
        candidates=[i for i,r in enumerate(pilot) if r['room']=='105' and r['cut']=='4']
        require(len(candidates)>=10,'ракурс стены')
        # Both ends of the shot, regular in-between samples and the previous two points of interest.
        indices={candidates[i*(len(candidates)-1)//9] for i in range(10)}
        start=event(pilot,'enter-105','105')
        for i in (start+97,start+657):
            if i in candidates:
                indices.add(i)
        with tempfile.TemporaryDirectory() as td:
            tmp=Path(td)
            path=record(out/(story+'-wall.txt'),seq,{i:'w'+str(i)for i in indices})
            t=play(fresh(game,tmp/'run'),tmp/'wall',story,path)
            prefix(pilot,t,len(pilot)-1)
            for i in sorted(indices):
                picture=tmp/'wall'/f'w{i}.bmp'
                count=fp.brick_counts(picture,region)
                ids={x.split(':')[0] for x in t[i]['enemies'].split(',')if x}
                evidence.append([story,i,*count,t[i]['enemies'],sha(picture)])
                ensure(not any(count)and {'1','2','3'}<=ids,'стена на шаге '+str(i))
    table(out/'wall.tsv','story tick left right enemies image',evidence)
    # First legal step after the door transition. Re-find the target in each delayed approach.
    results=[]
    for story,(pilot,seq) in pilots.items():
        door=event(pilot,'door-4466','101')
        pos=target(pilot,'101','door-4466',door-40,40)
        require(pos<door,'не увидели дверь перед нажатием')
        for name,key,delay in [('held','W+SHIFT',0),('held-e','W+SHIFT+E',0),('released','-',0),('late','W+SHIFT',22)]:
            path=record(out/(story+'-'+name+'-approach.txt'),seq[:pos]+['-']*(1+delay))
            approach=trial(game,story,path)
            prefix(pilot,approach,pos)
            ready=target(approach,'101','door-4466',pos+1+delay,0)
            t=after_state(game,story,approach,tape(path),ready,['W+SHIFT+E']*3+[key]*200,out/(story+'-'+name+'-door.txt'))
            opened=event(t,'door-4466','101',ready,1)
            enter=event(t,'enter-100','100',opened,190)
            free=locate(t,'возврат управления',lambda r:r['mode']!='-1'and r['page']=='0',enter,30)
            point=lambda r:(r['x'],r['z'])
            ensure(opened==ready+1 and enter-opened==167 and free-enter==14 and
                   all(r['room']=='100'and r['page']=='0'and not r['event'].startswith('door-') for r in t[enter:]),'переход')
            if key=='-':
                ensure(all(point(r)==point(t[free-1])for r in t[free:]),'движение без ввода')
            else:
                ensure(point(t[free])!=point(t[free-1]) and t[free]['mode']=='2','задержка движения')
            results.append([story,name,delay,pos,opened,enter,free,*point(t[free-1]),*point(t[free])])
    table(out/'door.tsv','story case delay target opened entered control x0 z0 x1 z1',results)
    return 'Стена и замок, четыре варианта прохода в каждой истории, включая отложенное нажатие','door.tsv'

def grades(out,raw):
    for name in ('v7-vertical','v7-incline'):
        require((out/name).is_dir(),'нет '+name)
    require((raw/'v7-chapter/identity.json').is_file(),'нет основной записи')
    # Assemble a read-only input view for the original geometric oracle.
    with tempfile.TemporaryDirectory()as name:
        d=Path(name)
        for story in ('AB','BA'):
            dest=d/'v7-chapter'/story
            dest.mkdir(parents=True)
            shutil.copyfile(raw/'v7-chapter'/story/'trace.tsv',dest/'trace.tsv')
        shutil.copyfile(raw/'v7-chapter/identity.json',d/'v7-chapter/identity.json')
        shutil.copytree(out/'v7-vertical',d/'v7-vertical')
        invoke(CONTROLS/'grades.py',[ROOT/'work/climbs/places.tsv',d,out/'v7-incline',out/'grades'],out/'grades.log')
    results=rows(out/'grades/crossings.tsv')
    ensure(len({(q['order'],q['place'],q['move'])for q in results})==84,'недостаточно направлений')
    return f'Две истории, 21 участок в обе стороны, {len(results)} проходов','grades/crossings.tsv'
