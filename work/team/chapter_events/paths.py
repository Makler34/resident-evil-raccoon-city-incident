"""Independent paths. The trace of each path drives the next actions and the save boundaries."""
from runtime import *

PATHS = {'chapter':'v7-chapter', 'detour':'v7-detour','map-chapter':'v7-map-chapter'}

def baseline(game, out, raw):
    raw.mkdir()
    release={s:opening(game,out,s) for s in ('AB','BA')}
    require(release['AB']==release['BA'], 'нужны раздельные маршруты двух вступлений')
    for scenario,name in PATHS.items():
        path=record(out/(scenario+'.txt'),align(tape(ROUTES/(scenario+'.txt')),release['AB']))
        log=out/(scenario+'.log')
        folder=raw/name
        code=py(V5/'checks/journeys.py',[game,folder,path],log)
        if code==0:
            shutil.copyfile(folder/'resume.tsv',out/(scenario+'-slots.tsv'))
        for story in ('AB','BA'):
            f=folder/story/'trace.tsv'
            if not f.exists():
                continue
            t=rows(f)
            fields='tick room cut x y z hp keys page scene target event ribbons inventory town_map'.split()
            table(out/f'{scenario}-{story}.tsv',' '.join(fields),
                  ([r[k] for k in fields] for i,r in enumerate(t) if r['event'] or i==len(t)-1))
        print(scenario,code,read(log)[-120:],flush=True)

if __name__=='__main__':
    game,out,raw=map(lambda p:Path(p).resolve(),sys.argv[1:])
    out.mkdir()
    baseline(game,out,raw)

def single(raw, scenario, story):
    f=raw/PATHS[scenario]
    require((f/'resume.tsv').exists(), f'маршрут не завершён, см. {scenario}.log')
    return rows(f/story/'trace.tsv')

def route(raw,out,name):
    proof=[]
    resume=out/f'{name}-slots.tsv'
    require(resume.exists(),f'маршрут {name}, см. {name}.log')
    saves=rows(resume)
    ensure({(r['story'],r['slot'])for r in saves}=={(s,str(k))for s in ('AB','BA') for k in range(1,4)},'слоты')
    for s in ('AB','BA'):
        t=single(raw,name,s)
        a=event(t,'enter-108','108')
        c=event(t,'rope-control','108',a,2500)
        ensure(sum(r['event']=='barrel-2' for r in t)==(name!='detour'),'бочка')
        ensure('45.2' not in t[c]['flags'].split(',') if name=='detour' else '45.2' in t[c]['flags'].split(','),'состояние бочки')
        door=event(t,'door-4466','101')
        pos=target(t,'101','door-4466',max(0,door-150),150)
        ensure(pos<=door and int(t[door]['keys'])&1 and t[door-1]['scene']=='0','нажатие у двери')
        event(t,'enter-100','100',door,250)
        for k,(room,pc) in enumerate(zip(('100','10C','200'),('94','216','9748')),1):
            saved=event(t,f'save-{k}',room)
            ready=locate(t,f'машинка {room}',lambda r:r['room']==room and r['page']=='6'
                         and 'aot-'+pc in r['target'].split(','),max(0,saved-220),220)
            ensure(ready<saved and t[saved]['ribbons']==str(3-k) and t[saved-1]['page']=='6','сохранение')
            rec=next(r for r in saves if r['story']==s and int(r['slot'])==k)
            ensure(int(rec['tick'])==saved and rec['fields']=='15' and int(rec['rows'])==len(t)-saved,'загрузка')
            end=locate(t,'выход после записи',lambda r:r['room']!=room,saved,2300) if k<3 else len(t)-1
            ensure(t[end]['event'].startswith('enter-') if k<3 else t[end]['room']=='200','выход')
            distance=max(max(abs(int(r[v])-int(t[saved][v])) for v in ('x','z')) for r in t[saved:end])
            ensure(distance>1000,'нет движения после отхода')
            proof.append([s,k,room,ready,saved,end,t[end]['room'],distance,rec['replay_sha256']])
    file=name+'-events.tsv'
    table(out/file,'story slot room ready saved end destination travel replay_sha256',proof)
    return 'Обе истории, три машинки, шесть загрузок и выходы проверены',file

def release_check(raw,out,name):
    # Identical donor positions, corpse pose and four transitions as in v5/checks/exits.py.
    details=[]
    def zero(r,k):
        return next((v for v in r[k].split(',') if v.startswith('0:')), '-')
    for s in ('AB','BA'):
        t=single(raw,name,s)
        releases=[i for i in range(1,len(t)) if t[i-1]['scene']!='0' and t[i]['scene']=='0'
                  and t[i]['room'] in ('104','107','108')]
        require([t[i]['room']for i in releases]==['104','107','107','108'],'нет четырёх переходов')
        for n,i in enumerate(releases):
            r=t[i]
            last=zero(t[i-1],'script_poses')
            pos=[int(r[k])for k in ('x','y','z','yaw','cut')]
            if n==0:
                ok=pos==[5411,-3600,-16704,2767,3] and '3.27'in r['flags'].split(',')
            elif n==1:
                ok=t[i-1]['scene']=='5' and '5.98'not in r['flags'].split(',') and '0:100'in r['enemies'].split(',')
            elif n==2:
                ok=(pos==[-17039,0,-20457,989,1] and last=='0:2:20:3:59' and '5.98'in r['flags'].split(',')
                    and len(t[i:i+12])==12 and all('0:0'in v['enemies'].split(',')and zero(v,'cast')==last for v in t[i:i+12]))
            else:
                ok=r['event']=='rope-control'and r['cut']=='3'and '9.3'in r['flags'].split(',')
            details.append([s,i,r['room'],*pos,last,zero(r,'cast'),r['enemies'],int(ok)])
    file='release-'+name+'.tsv'
    table(out/file,'story tick room x y z yaw cut before after enemies match',details)
    ensure(all(r[-1] for r in details),'Состояние при возврате управления, см. '+file)
    return 'Две истории, по четыре перехода, проверены положение Джилл и неподвижность погибшего',file

def supplement(game,raw,out):
    evidence=[]
    for name in ('chapter','detour'):
        route(raw,out,name)
        for s in ('AB','BA'):
            t=single(raw,name,s)
            for room,heights in [('101',[-1800,-3600,-7200]),('200',[-1800,0,-1800])]:
                j=locate(t,'начало лестницы',lambda r:r['room']==room and r['scene']=='0' and r['page']=='0' and r['y']==str(heights[0]))
                for h in heights[1:]:
                    k=locate(t,'конец лестницы',lambda r:r['room']==room and int(r['y'])==h,j,2000)
                    steps=[(abs(int(t[i]['y'])-int(t[i-1]['y'])),t[i]['keys'])for i in range(j+1,k+1)]
                    ensure(all(r['room']==room for r in t[j:k+1]) and sum(d>0 for d,_ in steps)>10 and
                           max(d for d,_ in steps)<500 and any(d and int(key) for d,key in steps),'лестница '+room)
                    evidence.append([s,name,room,j,k,'stairs',h,max(d for d,_ in steps)])
                    j=k
            if name!='chapter':
                continue
            seq=tape(out/'chapter.txt')
            for item,room,pc,value in [(115,'100',178,'115:1'),(4,'104',752,'4:7')]:
                at=event(t,'inspect-'+str(pc),room)
                require(target(t,room,'aot-'+str(pc),at-6,6)<=at,'точка осмотра')
                prompt=locate(t,'запрос',lambda r:r['page']=='8',at,38)
                yes=locate(t,'принять',lambda r:r['keys']=='8192' and r['page']=='8',prompt,55)
                give=event(t,f'take-{item}',room,yes,40)
                close=locate(t,'закрытие',lambda r:r['page']=='0',give,35)
                ensure(give-yes==10 and t[close]['keys']=='8192','отдельное подтверждение и выдача')
                ensure(all(value not in r['inventory'].split(',') for r in t[at:give]),'ранняя выдача')
                ensure(all(r['inventory'].split(',').count(value)==1 for r in t[give:close+27]),'выдача предмета')
                cancel=after_state(game,s,t,seq,yes-1,['ESC']+['-']*31,out/f'{s}-{item}-cancel.txt')
                ensure(cancel[yes]['page']=='0' and all(r['inventory']==t[at]['inventory'] and
                       f'take-{item}'!=r['event'] for r in cancel[yes:]),'отказ')
                for trace,action,end in [(t,'take',close),(cancel,'cancel',yes)]:
                    poses=[int(r['pose'].split(':')[-1])for r in trace[at:end+27] if r['pose'].startswith('0:-1:5:')]
                    if item==4:
                        ensure([k for k,_ in itertools.groupby(poses)]==list(range(25))+list(range(23,-1,-1))
                               and all(r['pose']=='0:-1:5:24' for r in trace[prompt:end]) and
                               trace[end+26]['pose'].startswith('0:3:2:'),'наклон и вставание')
                    else:
                        ensure(not poses,'подбор стоя')
                    evidence.append([s,name,room,at,end,action,str(item),trace[end]['inventory']])
    table(out/'supplement.tsv','story route room begin end action target result',evidence)
    return 'Два пути, обе истории. Загрузки, лестницы, подбор стоя и с наклоном, согласие и отказ','supplement.tsv'

def map_test(game,raw,out):
    sys.path[:0]=[str(V6),str(V5/'checks')]
    import map_save
    route(raw,out,'map-chapter')
    seq=tape(out/'map-chapter.txt')
    proof=[]
    for s in ('AB','BA'):
        pilot=single(raw,'map-chapter',s)
        a=event(pilot,'inspect-1034','106')
        b=event(pilot,'map-164','106',a,120)
        i=event(pilot,'save-2','10C',b,9000)
        require(pilot[b-1]['page']=='5' and pilot[a]['y']=='-3600' and pilot[a]['town_map']=='0','место карты')
        ensure(pilot[b]['town_map']=='1' and pilot[b]['inventory']==pilot[a]['inventory'] and
               '7.249'in pilot[b]['flags'].split(',')and '7.249'not in pilot[a]['flags'].split(','),'карта при чтении')
        with tempfile.TemporaryDirectory() as td:
            d=Path(td)
            ui=map_save.ui()
            path=record(out/f'{s}-map-live.txt',seq[:i]+ui+seq[i:]+ui,map_save.clips(i))
            app=fresh(game,d/'game')
            live=play(app,d/'live',s,path)
            prefix(pilot,live,i)
            ensure(sum(r['event']=='read-map' for r in live)==sum(r['event']=='map-164' for r in live)==1,'чтение')
            ensure([k for k,_ in itertools.groupby(r['room']for r in live)]==map_save.ROOMS and
                   len(list((app/'saves'/s).glob('*.sav')))==3 and live[-1]['page']=='0' and
                   int(live[-1]['hp'])>0 and any(r['event']=='save-3'for r in live),'холл')
            restore=fresh(game,d/'restore')
            saves=restore/'saves'/s
            saves.mkdir(parents=True)
            shutil.copyfile(app/'saves'/s/'02.sav',saves/'02.sav')
            before=map_save.contents(saves)
            z=play(restore,d/'reload',s,record(out/f'{s}-map-reload.txt',ui,map_save.clips(0)),2)
            map_save.compare(live[i:i+len(z)],z,s)
            ensure(map_save.contents(saves)==before and z[0]['town_map']=='1'and '7.249'in z[0]['flags'].split(',')
                   and len(z)==len(ui)+1 and z[-1]['page']=='0'and all(z[k]['page']=='5'for k in map_save.clips(0)),'загрузка карты')
            y=after_state(game,s,pilot,seq,b,['-']*16+['E']+['-']*32+['ENTER','-','M']+['-']*9,out/f'{s}-map-again.txt')
            ensure(sum(r['event']=='read-map'for r in y)==2 and y[-1]['page']=='0'
                   and y[-1]['inventory']==pilot[b]['inventory']and y[-1]['town_map']=='1','повторное чтение')
            for mark in map_save.clips(0).values():
                proof.append([s,b,i,mark,sha(d/'live'/(mark+'.bmp')),sha(d/'reload'/(mark+'.bmp'))])
    table(out/'map.tsv','story read save view live reload',proof)
    ensure(all(a==b for *_,a,b in proof) and all(len({r[-1]for r in proof if r[0]==s})>=3 for s in ['AB','BA']),'виды карты')
    return 'Обе истории, повторное чтение и восемь пар изображений после загрузки','map.tsv'

def music(game,out,raw):
    from array import array
    import struct, wave, math
    proof=[]
    for s,want in [('AB',[4]),('BA',[4,4,4,3])]:
        pilot=single(raw,'chapter',s)
        seq=tape(out/'chapter.txt')
        arrived=event(pilot,'enter-100','100')
        ready=locate(pilot,'возврат управления в кабинете',lambda r:r['mode']!='-1' and r['page']=='0',arrived,32)
        saved=event(pilot,'save-1','100',ready,440)
        path=seq[:ready]
        if s=='BA':
            path+=(['-']*80+['F']+['-']*32+['E']+['-']*184)*6
        path+=seq[ready:saved+10]
        with tempfile.TemporaryDirectory() as td:
            d=Path(td)
            app=fresh(game,d/'game')
            t=play(app,d/'new',s,record(out/(s+'-music.txt'),path))
            prefix(pilot,t,ready)
            choices=[int(r['theme'])for r in t if r['event']=='enter-100']
            require(len(choices)==len(want),'не все посещения кабинета')
            save=event(t,'save-1','100')
            ensure(choices==want and all(int(r['theme'])==want[-1] for r in t[save-184:]),'порядок тем')
            f=app/'saves'/s/'01.sav'
            h=sha(f)
            pause=['-']*130+['ESC']+['-']*15+['ESC']+['-']*15
            z=play(app,d/'resume',s,record(out/(s+'-music-reload.txt'),pause),1)
            ensure(h==sha(f) and any(t['page']=='10' for t in z)and z[-1]['page']=='0'
                   and all(int(t['theme'])==want[-1]for t in z),'пауза и продолжение')
            # Same comparison as v7/save_music. Keep only the score, no audio.
            with wave.open(str(d/'resume/mix.wav'),'rb')as a:
                y=array('h',a.readframes(44100*4))[44100*2::32]
            scores={}
            with (game/'data/audio.bank').open('rb') as bank:
                bank.seek(4)
                for idx in range(29):
                    n=struct.unpack('<I',bank.read(4))[0]
                    if idx not in (27,28):
                        bank.seek(4*n,1)
                        continue
                    x=array('h',bank.read(44100*4*4))[44100*2::32]
                    bank.seek(4*(n-44100*4),1)
                    scores[idx-24]=sum(a*b for a,b in zip(x,y))/max(1,math.sqrt(sum(a*a for a in x)*sum(b*b for b in y)))
            proof.append([s,ready,save,choices,scores[3],scores[4],h])
            ensure(scores[want[-1]]>.98 and abs(scores[7-want[-1]])<.2,'звучащая тема')
    table(out/'music.tsv','story control save entries match3 match4 slot',proof)
    return 'Две загрузки и пауза, проверена фактически звучащая запись в каждой истории','music.tsv'
