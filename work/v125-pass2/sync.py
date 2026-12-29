from common import *
m,L,ev,OP=before()
N=idx(m,'atlas_id');B=idx(L,'link_id')
C={line.split(' ',1)[0]:line.split(' ',1)[1]for line in txt(Q/'cases.txt').splitlines()}
assert set(C)==set(OP)
P=out('portals');RR=out('resources');U3=out('visits3');L3=out('lab3')
G={(r['game'],r['atlas_id']):r for r in out('graph')}
pr=idx(rows(A/'rooms.tsv'),'atlas_id')
old2=v('observed-re2')
runs=['leon_a-evacuation','claire_a-evacuation','leon_b-clear','claire_b-clear']
vis2=sum((out(a)for a in runs),[]);live=sum((out(a+'-live')for a in runs),[])
assert len(vis2)==978
assert sum(int(r['count'])for r in live)==66720
P2={(p['disc'],p['src'],p['pc']):p for p in P if p['game']=='2'}
def evidence(x,aspect,state,scope,physical,reason,cond,path,locator,why,g='CITY'):
    key=x.get('atlas_id')or x['link_id']
    kind='room'if 'atlas_id'in x else 'link'
    code='P2-'+key+'-'+str(x['evidence_ids'].count(',')+2)
    ev.append(dict(evidence_id=code,target_type=kind,target_id=key,game=g,scope=scope,physical_id=physical,aspect=aspect,finding=reason,status=state,conditions=cond,commit=pins.get(g[-1],''),path=path,locator=locator,reasoning=why))
    x['evidence_ids']+=','+code
def city(x,aspect,state,physical,finding,cond,file,loc,why,scope='Сверка 1.25 с атласом 1.24'):
    evidence(x,aspect,state,scope,physical,finding,cond,'work/v125-pass2/'+file,loc,why)
bits='geometry cameras doors spawns conditions'.split()
changes={'C03':'30B','C24':'400','D08':'504,506,509,600','E35':'600','J02':'R510','F38':'R20F'}
zonekey=dict(B09='20E · вход 7146, выход 5910',B11='20E · вход 7178, выход 5942',C03='30B · участок к 305, ракурсы 4–6 и 8',C04='305 · уровни мостков',C05='307 · входы 212 / 30D',C06='307 · сторона 305',C08='30B · узел у 302',C14='401 · Y −7200',C15='403 · Y −7200',C24='400 · нижний ярус, выход +5478',C31='401 · Y 0',C32='403 · Y 0',D08='504 / 506 / 509 · сторона кабины в 600',E14='606 · стык шахты и лифта',E22='616 · развилка 612 / 617',E26='616 · подход от 60E',E35='600 · остановка B',F23='R20C / R215 · передний вагон',F24='R20C / R215 · задний вагон',F29='R201 · этаж 9',F46='R201 · этаж 0',F33='R20A · этаж 0',F34='R20A · этаж 4',F36='R20F · этаж 8',F38='R20F · этаж 0, выход к R207',H05='R302 · R30F/R317 со стороны холла',H08='R301 · R30F/R317 со стороны часовни',J02='R510 · после падения, ракурсы 7–9',J10='R510 · верх 10–12',J15='R503 · этаж 2',J26='R503 · этаж 10',J24='R502 · этаж 0',J30='R502 · этаж 3')
limits={}
bounds={'C03':'Нет отдельной загрузки внутри 30B. Установлена сторона лаза, не точная линия на полу. Пунктирные связи остаются гипотезами.','C24':'Доказан нижний подход со стороны 400. Реакция воды и состояние заслонки не определены.','D08':'Стык кабины в 600 общий с E35. Габариты движущейся платформы не выведены из названия ресурса.','F38':'Запись альтернативы с усиленным снаряжением. Не использована для оценки выживаемости.','F06':'Условный опыт с заданным ключом и начальной позицией. Получение бонусного ключа в истории не доказано.'}
gameFacts=[];review=[];routing=[]
ext=j(R3/'story/SLUS-00923/evidence.json')['external']
traces2=bucket(live,lambda i:i['scene'])
traces3=bucket(U3,lambda i:i['scene'])
def pathg(g,p):
    return p.relative_to({'2':R2,'3':R3}[g]).as_posix()
for row in res:
    g=row['game'][-1];a=row['atlas_id'];r=N[a]
    if a not in OP or row['mapping']=='verified':continue
    ids=changes.get(a,row['physical']).split(',')
    pt=join(ids)
    old=row['mapping']; row['physical']=pt
    meta=[w for w in RR if w['scene']in ids]
    assert len(meta)==len(ids)*(2 if g=='2'else 1)
    gr=G.get((g,a),{})
    if not gr:assert a=='C03'
    views=[p for p in P if p['src']in ids]
    via=[p for p in P if p['dst']in ids and p['src']not in ids]
    assert views or via
    # Adjudication statements include the non-topological discriminator or the named missing test.
    state='partial'if a in limits else 'verified'
    if state=='verified':
        assert (gr and int(gr['remaining'])>=1) or (a=='C03' and ids==['30B'])
        assert any(z['dst']in ids or z['src']in ids for z in old2) if g=='2' and a!='E11' else (a=='E11' or any(z['scene']in ids for z in U3+L3))
    row['mapping']=state;row['note']=C[a]
    for b in bits:
        if row[b] in ['candidate','unknown','conflict']and a not in limits:row[b]='partial'
    for z in meta:
        k=z['scene'];d=z['disc']
        pts=[p for p in views if p['src']==k and p['disc']==d]
        seq=[p for p in via if p['dst']==k and p['disc']==d]
        q=traces3[k]if g=='3'else [x for x in vis2 if x['scene']==k and x['run'].startswith('leon'if d=='1'else 'claire')]
        reg=[x for x in L3 if x['scene']==k] if g=='3'else []
        record=join(x['route']+'/'+x['visit'] if g=='3'else x['run']+'/'+x['visit']for x in q)
        entries=join(p['src']+'+'+p['pc'] for p in seq)
        exits=join(p['pc']+'→'+p['dst']for p in pts)
        note=f"{k} · SCA {z['walls']}, RID {z['cameras']}, RVD {z['zones']}, команды дверей {z['doors']}, создания {z['spawns']}. "
        gameFacts.append(dict(atlas_id=a,game=g,disc=d,scene=k,entry=entries,exit=exits,items=z['item_ids'],spawn_commands=z['spawns'],walls=z['walls'],cameras=z['cameras'],zones=z['zones'],campaign=record,lab3=len(reg),scope=zonekey.get(a,'ресурс'),sha256=z['rdt_sha256']))
        if g=='2':
            path=z['origin'];loc='/resource/sha256, /doors/records, /items/records'
            edition='RE2 Dual Shock USA · Original/Normal · '+('Леон' if d=='1'else 'Клэр')+' · A/B · диск '+d
        else:
            edition='SLUS-00923 · Hard · ресурс для проверки Джилл и Карлоса'
            path,loc=z['origin'].split('#') if k in ext else (z['origin'],'scene='+k)
        evidence(r,'mapping','partial',edition,k,note+'Выходы '+(exits or 'нет объявлений')+'.','Адреса описывают команды ресурса. Условия их включения индивидуальны. Для общей сцены числа относятся к целому файлу.',path,loc,'Связь с локальной проверкой через код комнаты и SHA-256 в resources.tsv.',row['game'])
        if g=='3'and k in ext:
            for b in bits:
                evidence(r,b,'partial',edition,k,note,'Контрольный вход не устанавливает сюжетную доступность. Нулевое число команд появления не исключает перенос преследователя.',path,loc,'Сверены ARD, восьмой блок по нулевой нумерации, секции и PC. Дополнительные записи в supplement.tsv, опыты в lab3.tsv.',row['game'])
        if q:
            for run in sorted({i['run'] if g=='2'else i['route'] for i in q}):
                v0=next(i for i in q if i.get('run',i.get('route'))==run)
                if g=='2':
                    path='tools/re2_spatial/runtime/visits/'+run+'.json';loc='/visits/'+v0['visit']
                    episode=edition+' · '+run
                else:
                    path='campaign/SLUS-00923/routes/'+run+'.json';loc='/visits/'+v0['visit']
                    episode='SLUS-00923 · Hard · '+run+' · коды героя '+v0['heroes']
                evidence(r,'mapping','partial',episode,k,'Загрузка '+k+' в '+run+' / '+v0['visit']+'.','Визит к ресурсу может содержать несколько зон. Общее начало альтернатив не суммируется как ещё одно прохождение.',path,loc,'Наблюдавшийся визит хранится отдельно от статической двери и от опыта с заданным входом.',row['game'])
    for b in bits:
        if r[b]!=row[b] and len(r['games'])==1 or r[b] in ('unknown','candidate')and a not in limits:
            r[b]='partial'
            city(r,b,'partial',pt,'Разобраны ресурсы '+pt+'. Сводка по дискам, этажу и наблюдениям.','Статический состав и отдельные входы. Полнота по героям и состояниям не установлена.','facts.tsv','atlas_id='+a,'Сравнение раздельно по игре и входу.')
    fact=dict(atlas_id=a,name=r['name'],area=r['area'],game=g,before=r['mapping'],mapping=state,physical=pt,zone=zonekey.get(a,''),topology_no_pins=gr.get('without_names',''),topology_pinned=gr.get('options',''),support=C[a],limit=bounds.get(a,'Установлено соответствие сцены или стороны. Проверка всех состояний и безопасного отхода остаётся отдельной задачей.'))
    review.append(fact)
    r['mapping']=state;r['notes']=' · '.join(y['game']+' '+y['physical']for y in res if y['atlas_id']==a)+' · '+C[a]
    city(r,'mapping',state,pt,C[a],fact['limit'],'review.tsv','atlas_id='+a,'Проверены альтернативы в graph.tsv, входы, записи и команды в facts.tsv. Показания первой сверки сохранены. Вывод ограничен идентификацией.')
assert len(review)==136
tab('review.tsv',review);tab('facts.tsv',gameFacts)
# Correct single-room aliases and split first-pass edges at actual portals. Invalid substitutions stay empty.
def aliases(g,a):return set(ass[g,a]['physical'].split(','))
def fits(a,b,p):
    g=p['game'];k=p['src'];o=p['dst'];pc=p['pc']
    if (g,a)not in ass or (g,b)not in ass or k not in aliases(g,a) or o not in aliases(g,b):return False
    if 'C03' in (a,b):return False
    if 'C24' in (a,b):return (a,b,pc) in [('C24','C31','5478'),('C31','C24','8714'),('C31','C24','8690')]
    if 'D08' in (a,b) and '600'in(k,o):return False
    if 'D08'in (a,b)and (k=='606' or o=='606'):return False
    if 'C06'in (a,b)or 'C05'in(a,b):
        if (k,o)in [('305','307'),('307','305')]:return ('C05'in(a,b)and p['disc']=='2')or ('C06'in(a,b)and p['disc']=='1')
    if a=='B09' or b=='B09':return pc in ('7146','5910')
    if a=='B11' or b=='B11':return pc in ('7178','5942')
    if a in ('F23','F24') or b in ('F23','F24'):
        if (a,b)in [('F23','F24'),('F24','F23')]:return pc in (('376','1930','362') if a=='F23'else ('428','394'))
        if 'F22'in(a,b):return pc in (('716','312') if 'F23'in(a,b)else ('748','344'))
    if {a,b}=={'C14','C31'}or {a,b}=={'C15','C32'}:return p['xyz'].split(',')[1]==('0' if a in ('C14','C15')else '-7200')
    if 'C14'in (a,b) and 'C17'in (a,b):return (p['src_floor'] if a=='C14' else p['dst_floor'])=='4'
    if set([a,b])=={'F29','F46'}:return False
    if {a,b}=={'F11','F46'}:return pc in ('570','7562')
    if {a,b}=={'F11','F29'}:return pc in ('530','7498')
    if set([a,b])=={'J24','J30'}:return pc==('1296' if a=='J30'else '1328')
    if set([a,b])=={'J15','J26'}:return pc==('1952'if a=='J26'else '1984')
    if {a,b}=={'H05','H08'}and o==k:return int(p['cut']) in (range(0,4)if b=='H05'else range(4,14))
    if {a,b}=={'J10','J02'} or {a,b}=={'E22','E26'}:return False
    if a=='F38'and b=='F36' or a=='F36'and b=='F38':return False
    if a=='E35'and b=='D08'or a=='D08'and b=='E35':return False
    if a==b:return False
    return True
def desc(p):return p['src']+'+'+p['pc']+'→'+p['dst']+('/d'+p['disc'] if p['disc']!='-'else '')
special={
'A04A07':('partial','mix_exception','Джилл может выйти в общем городе на главах 2–4. В RE2 у 103 зарегистрирован выход в 200. Прямого 103 → 11B в проверенных состояниях нет.'),
'F06F13':('verified','lab_exit','С ключом 128 при 3.9=0 проверен путь R106 → R10F → R106 (+44), при 3.9=1 путь R121 → R10F → R121 (+88). От заданной точки у двери оба героя прошли кнопками до движения на улице. Получение бонусного ключа не установлено.'),
'F10F18':('verified','controller','Джилл вышла из кладовой на обе версии улицы. При 3.9=0 активен PC 38 в R109, при 3.9=1 и 3.28=0 активен 82 в R123. Подтверждены загрузка и движение. Вариант 118 с двумя установленными флагами проверен отдельно с заданным входом.'),
'E18E19':('partial','different_exit','Из 609 есть 1036 в 60B. Вентиляция 60A+1554 срабатывает к 609. В обеих записях Клэр обратный выход в 60A не зарегистрирован. В модели общий замок vent допускает другой результат.'),
'F40F41':('partial','different_exit','В R206 две команды в R211 к ресторану. Дверь R212+496 из подвала даёт высадку в R206. Прямой обратной команды к R212 не найдено даже после появления доступа с той стороны в модели.'),
'E02E35':('partial','different_exit','Из 602 в обоих B зарегистрированы адреса 601 и 603. В 600 есть 5530 к 602, прямой обратной двери к 600 нет. В модели города часть состояний B пропускает обратно.')}
explain={'C21C27':'500 → 501, затем 501 → 40E отдельной дверью. Обход не является обратным ходом 500 → 40E.','C21D02':'В 501 отдельная дверь 4866 ведёт в 40E. Она не возвращает в 500.','D08E02':'В B приход из 600+5530. В 602 регистрируются 601 и 603.','E01E30':'После спуска из 601 выходы 700 ведут в 701 и 703.','E25E30':'После эвакуации из 617 выходы 700 ведут в 701 и 703.','F01F19':'В R101 обнаружены адреса R100, R102 и R11D. Нет адреса к старту R10D.','J14J20':'В R50D есть только команда 1060 к R50F.','J17J18':'У R50E нет статических команд дверей. Это последняя загрузка записи.','J18J20':'R50F+106 ведёт на площадку R50E.','B35B41':'В 219 зарегистрированы 216, 21A и 301. Люк из 111 не образует двусторонней двери.','F23H01':'Спальни R305 и R311 ведут в гостиные. Прыжок из трамвая относится к скрипту.','F23H04':'Во дворе R303 и R30D нет двери к R215. При торможении трамвай остаётся позади.','H04H11':'Событие R30B+1920 ведёт в R30D. Команда из R30D ведёт в R310. Обратный подъём к балкону через зал следует проверять отдельно.'}
assert len(explain)==13
answers=[];corr=[];routes=out('doors3')
rule_table=rows(Q/'tests/rules.tsv')
assert rule_table==v('rules')
for d in dirs:
    i=d['link_id'];w=d['direction'];g=d['game'];a,b=d['src'],d['dst'];edge=B[i]
    if edge['kind']in ('new','event'):continue
    occ=[p for p in P if p['game']in g and fits(a,b,p)]
    if not occ and g not in ['2','3']:continue
    key=join(map(desc,occ));ori=edge[w]
    pc2={(p['src']+':'+p['pc'],p['disc'])for p in occ if p['game']=='2'}
    seen2=sorted({x['scenario'] for x in old2 if (x['door'],'1' if x['scenario'].startswith('leon')else '2')in pc2})
    pc3={p['src']+'.scd.'+p['pc']for p in occ if p['game']=='3'}
    meth=join(sorted({x['audit_method']or 'lab' for x in routes if x['site']in pc3}))
    verdict=''
    if ori=='unknown':
        assert w=='b_to_a' and g in ('2','3')
        sources=aliases(g,a);targets=aliases(g,b)
        direct=[p for p in P if p['src']in sources and p['dst']in targets]
        assert bool(direct)==(i in ['F06F13','F10F18'])
        assert not any(r['other_action1']for r in RR if r['scene']in sources)
        probes=[u for u in rule_table if u['link_id']==i and u['from']==a]
        assert len(probes)==83
        if i in explain:
            state,verdict,detail='verified','blocked',explain[i]
            assert '>'in d['flags']and all(u['rule']=='stop' for u in probes)
            proof='blocked · обратная сторона односторонней связи в 1.24. '+detail
            cond='Только прямой шаг baseCheck в модели города. В исходных ресурсах не найден прямой обратный адрес. Это не запрет всех обходов и скриптов PS1.'
        else:
            state,verdict,detail=special[i];proof=detail
            cond='Hard, Джилл, возврат из R10C в проверенных двух ветках. Карлос и третий вариант PC 118 проверены только с заданными входами.' if i=='F10F18'else 'Только контролируемый опыт Hard с ключом 128 и заданной начальной позицией. Обычный доступ не установлен.' if i=='F06F13'else 'Адрес, запрет или условие ограничены исследованным контекстом. Глобальный вывод о прохождении не делается.'
        live2=[x for x in live if x['scene']in sources and x['logical']==x['scene']]
        live3=[x for x in L3 if x['scene']in sources and x['linked']=='1']
        actual2=sorted({u[2]for t in live2 for u in json.loads(t['doors'])})
        actual3=sorted({p['dst'] for t in live3 for slot in t['live'].split(',')for p in P if slot and p['src']==t['scene']and p['slot']+'@'+p['pc']==slot})
        assert (bool((set(actual2)|set(actual3))&targets)==bool(direct)),(i,actual2,actual3)
        seq=join(sorted({x['run']for x in live2}|{x['hero']for x in live3}))
        st=join(sorted({x['dst']for x in P if x['src']in sources}))
        rec=dict(link_id=i,direction=w,game=g,src=a,dst=b,source=join(sorted(sources)),target=join(sorted(targets)),status=state,verdict=verdict,direct=key,all_declared=st,active_targets=join(actual2+actual3),sampled_frames=sum(int(x['count'])for x in live2),lab_loads=len(live3),context=seq,city_pass=d['base_pass'],city_stop=d['base_stop'],city_story=d['base_story'],city_lock=d['base_lock'],finding=proof,limit=cond)
        answers.append(rec)
        edge[w]=state
        edge['notes']=edge['notes'].split(' | '+a+'→'+b)[0]+' | '+a+'→'+b+' · '+proof
        physical=rec['source']
        city(edge,w,state,physical,proof,cond,'directions19.tsv','link_id='+i,'Статическая развёртка обеих игр, наблюдения активных слотов и отдельный контроль правила в атласе.')
        evidence(edge,w,'verified'if i in explain else 'partial','1.24 · общий город · два порядка героев',physical,('blocked · 'if i in explain else '')+f"Пропуск {d['base_pass']}, запрет {d['base_stop']}, сюжет {d['base_story']}, замок {d['base_lock']}.",'83 начальных состояния хронологии. Для однонаправленных связей дополнительно проверен безусловный запрет back и список исключений.','atlas/Raccoon-City.html','baseCheck L1803–1820, reverseStreet111 L2150–2159, '+i,'Независимо от заключения о PS1.')
        for k in sorted(sources):
            for meta in [z for z in RR if z['scene']==k]:
                p=meta['origin'].split('#')
                path=p[0];loc=p[1] if len(p)>1 else ('scene='+k if g=='3'else '/doors/records')
                evidence(edge,w,'partial','RE2 Original/Normal · A/B · '+('Леон' if meta['disc']=='1'else 'Клэр') if g=='2'else 'SLUS-00923 · Hard · Джилл и Карлос · заданные входы',k,'Адреса дверей '+(meta['exits']or '∅')+'.','Полный разбор статических Door_aot_set и Door_aot_set_4p для данного ресурса. Дополнительные сценарные записи могут менять доступ.',path,loc,'Сопоставлено с таблицей portals.tsv и регистрациями в эмуляторе.','RE'+g)
        if i in ['F10F18','F06F13']:
            city(edge,w,'partial',physical,'Выходы в контактах проверены командой действия без записи замка.','Заданы герой, вход, флаги и позиция в отдельной копии эмулятора.','contacts.tsv','scene='+physical,'Сравнены адрес, XYZ и первый ракурс.')
        if i=='F10F18':
            for k in ('R109','R123'):
                log=j(Q/('return-'+k+'.json'));check=log['tests'][-1]
                end=[x for x in check['trace'] if x.get('linked')]
                assert check['ok']and end[0]['logical']==k and end[0]['xyz']!=end[-1]['xyz']
                city(edge,w,'verified','R10C','Выход в '+k+' и движение с '+J(end[0]['xyz'])+' до '+J(end[-1]['xyz'])+'.','Джилл, Hard. Устройства хранения отключены, использованы запись управления и локальный откат без изменения памяти.','return-'+k+'.json','/tests/1/trace','Готовность назначения подтверждена указателями секций и изменением координат после загрузки.')
    elif any(x in (a,b)for x in ['B09','B11','C03','C05','C06','C14','C15','C24','C31','C32','E18','E19','E35','F23','F24','F29','F46','F38','F06','J02','J15','J24','J26','J30','F33','F34','F42','F44'])or any(r['first_pass']=='0'for r in occ):
        if ori=='candidate' and (seen2 or 'controller'in meth or 'lab'in meth)and occ and a not in limits and b not in limits:
            edge[w]='partial'
        if occ:
            msg=a+'→'+b+' · '+key
            city(edge,w,'partial',key,msg,'Привязка дверного слота к нужной стороне. Для посещения действуют условия доступа.','route-index.tsv','link_id='+i+', direction='+w,'Старая группировка по общему ресурсу уточнена.')
            if i in ['B08B09','B08B11','E18E19','E19E21','E18E21','E02E35','F10F18','F06F13']:
                edge['notes']=' | '.join(msg if x.startswith(a+'→'+b)else x for x in edge['notes'].split(' | '))
    routing.append(dict(link_id=i,direction=w,src=a,dst=b,g=g,original_state=ori,now=edge[w],pc=key,re2_seen=join(seen2),audit_methods=meth,special=verdict))
assert len(answers)==19

def native(a,k,path,loc,fact,scope,why):
    g='RE3' if k.startswith('R')else 'RE2'
    evidence(N[a],'mapping','verified',('SLUS-00923 · Hard · ' if g=='RE3'else 'Dual Shock USA · Original/Normal · ')+scope,k,fact,bounds.get(a,'Только идентификация.'),path,loc,why,g)
native('C03','30B','Bio2/flag/FLAG_SCENARIO.H','SCENARIO_FLG_80, 129–131','Эпизод Ады и Шерри линии B относится к 30B. У 305 другая роль при возврате управления.','Леон B','Запись леон B / 45, ракурс 8 в 30B до перехода на 305. Сверена команда установки флага.')
native('C03','30B','spatial/RE2-DualShock-USA/rooms/1/30B0.json','/conditions/changes id=scd-5562','Команда Set 3.80 в 30B на диске Леона.','Леон B','Проверено по SCENARIO_FLG_80 и обработчикам PLAYER.C:478, SPL.C:646.')
native('C03','30B','Bio2/flag/FLAG_ITEM.H','ITEM_FLG_193, ITEM_FLG_194','Два флага разводят похожие комплекты. PC 3038 в 30B, PC 4666 и 4762 в 307.','Клэр A/B · статические данные','В 30B это предмет 24 × 6, флаг 193. Аналог в 307 помечен 194. Доступность сбора из этого не следует.')
native('C24','400','src/ST_SUB00.C','Check_map_no L2635–2652','Нижняя часть 400 и низ склада 401 на MAP_PAGE_4_1. При floor > 3 для обоих возвращается MAP_PAGE_4_0.','Клэр A/B','Входы 400+5478 и +5446, обратные 401+8690 и +8722. У Клэр A зафиксированы визиты 178–180 и 182–183.')
native('C24','400','Bio2/map/MAP_INFO.H','Map_stage4_0[0:2], Map_stage4_1[0:2]','400 и 401 имеют раздельную отрисовку на двух страницах.','Клэр A/B','На нижней странице дверь 400→401 изолирует сторону шлюза от C31. На верхней проходит C17→C14.')
native('D08','504,506,509,600','Bio2/room/ROOM.H','ROOM_504, ROOM_506, ROOM_509, ROOM_600, ROOM_606','Две конфигурации площадки, спуск и посадочная сторона у 600.','Леон и Клэр A/B','Сверены выходы, совпадение камер и последовательность Леон B / 173–182.')
native('D08','504,506,509,600','src/ST_SUB00.C','Check_map_no L2670–2699','У кабины 505 в зависимости от линии и флага 190 разные страницы. Для 509 задана 5_3.','Леон и Клэр A/B','Физический стык кабины, остановка B в 600 и зал 606 на другом уровне не взаимозаменяемы.')
native('F38','R20F','consequences/SLUS-00923/measurements.json','/marks/R20Fstart, /marks/R20Ffirst, /walks/jump207, /marks/jump207',C['F38'],'Джилл · альтернативный прыжок из окна','В точках до и после выбора один ID комнаты. Переход на уровень 0 отличает F38 от F36.')
city(N['B17'],'conditions','partial','R112','После четырёх выстрелов пистолет 6 пуст. Три активных зомби впереди, тип 52 сзади. Движение до R218 без потери HP, затем кабель и R21B с 116 HP.','Hard, Джилл. Повтор с запуска, только ввод. Положение относительно поворота героя по горизонтали не доказывает видимость и агрессию.','confirmed.json','/formation, /visits, /office','Траектория, инвентарь и тайминг в zero.json и parking.json. Не переносить на западную лестницу B18.')
city(N['C03'],'mapping','verified','30B','Леон B / 45, ракурс 8 между двумя фиксациями ракурса 5 перед 305.','Леон B · эпизод Ады. Отдельная загрузка 305 следует на визите 46.','leon_b-clear-live.tsv','visit=45, cut=8','В A есть ракурсы 3, 6, 4, 5 без этой вставки. Альтернативный выход Шерри в 305 идёт из 307.')
city(B['F06F13'],'b_to_a','verified','R10F','Все четыре положительных опыта с возвратом и последующим движением. Четыре контроля без ключа остались на улице.','Hard, оба героя. Заданы сцена, флаг 3.9, положение перед входом и предмет 128. От первого нажатия до возврата только ввод.','boutique.json','/1, /3, /5, /7 · tests[-1]','Контрольная точка только для выбора разворота внутри. Последняя попытка повторяется с высадки. Код двери и блокировку не записывали.')
city(N['F05'],'doors','partial','R10A','Вызов кнопкой у PC 132 с предметом 114 дал R10F и другую высадку. Обратный путь не пройден.','Hard. Подход к PC 132 и наличие ключа заданы. Выборка траекторий не доказывает тупик.','boutique-alt.json','/1/inside, /3/inside','Не путать с улицей R106/R121 и ключом 128. Дополнительный поиск в boutique-sweep.json.')
for i,w,desc1 in [
('F36F38','a_to_b','Прыжок с этажа 8 на 0 в пределах R20F.'),
('F25F38','a_to_b','Дальнейший переход с нижней площадки в R207, ракурс 18.'),
('F25F38','b_to_a','Обратный опыт с R207+2126 в R20F, ракурс команды 7, ключевой код 255.')]:
    e=B[i]
    e[w]='partial'
    if w=='a_to_b':
        evidence(e,w,'partial','SLUS-00923 · Hard · Джилл · живая развилка с усиленным снаряжением','R20F',desc1,bounds['F38'],'consequences/SLUS-00923/measurements.json','/marks/R20Ffirst, /walks/jump207, /marks/jump207','Для ракурса назначения используется контрольная точка, не обязательно первый загруженный кадр.','RE3')
    else:city(e,w,'partial','R207',desc1,'Hard, Джилл. Проверка обратной стороны.','doors3.tsv','site=R207.scd.2126','Из успешной загрузки не следует полный доступ с обеих сторон в каждом состоянии.')
for k,msg in {
'C24C31':'C24 → C31 через 400+5478. Клэр A / 179. Обратно 401+8714 на первом диске и +8690 на втором. Проход верхнего уровня C17 → C14 отдельный.',
'C03C04':'Из 30B в 305 у Ады один выход. Этот же проход уже связан с C08. Не добавлять второй физический выход. Шерри приходит через 307.',
'C03C08':'Стороны 30B в одной загрузке. Линия раздела внутри ресурса условна.',
'C04C05':'Из 307 в 305 маршрут Шерри, +4250 на втором диске. Привязка C06 отдельно описывает складскую сторону.',
'C04C06':'На первом диске 307+4242 у складской стороны. Наблюдавшийся маршрут Шерри записан как C05 → C04. Не удваивать дверь.',
'D08E02':'В B приход из 600+5530 к 602 относится к E35 → E02. Из 509 прямого прохода нет. Обратный прямой шаг закрыт правилом города.',
'D08E14':'Кабина 505 и выход к 606 учитываются через D06. Отдельной дверью между 509 и 606 не подтверждено.',
'D08E35':'Вариант B с 505+2996 учтён для D06 → E35. Стык площадки у 600 не образует второй загрузки.',
'F36F38':'В R20F после прыжка Джилл осталась на нижнем уровне. Подъём обратно по этому пути не установлен.',
'F25F38':'Из нижней части R20F выход к R207. У обратной двери +2126 код 255.'
}.items():B[k]['notes']=msg
for u in routing:u['now']=B[u['link_id']][u['direction']]

tab('directions19.tsv',answers);tab('route-index.tsv',routing)

for e in L:
    i=e['link_id']
    if 'Нужна граница' not in e['notes']and 'Есть спорная'not in e['notes']:continue
    ys=[q['src']+'→'+q['dst']+' · '+q['pc']for q in routing if q['link_id']==i and q['pc']]
    msg={'C05C06':'307, сторона Шерри и проход за проёмом. Одна загрузка.','E22E26':'Разные стороны 616. Граница на полу не определена.','F29F46':'R201, высоты 9 и 0. Не доказана прямая дверь между ярусами.','F33F34':'R20A, этажи 0 и 4. Не доказана независимая команда двери.','J02J10':'R510, после падения герой оказывается в нижней части. Для обратного пути оснований нет.'}.get(i,'Проверка расположения не доказывает доступность в каждом состоянии.')
    e['notes']=' | '.join(ys+[msg])
for t in res:
    for label in ('compatible_adjacent','observed_adjacent','pairs'):
        t[label+'_pass1']=t.pop(label)
    g=t['game'][-1];a=t['atlas_id']
    t['portal_neighbors']=join(sorted({r['dst']if r['src']==a else r['src']for r in routing if r['g']==g and a in (r['src'],r['dst']) and r['pc']}))
    t['matched_cameras_xz']=join(str(r['disc'])+'/'+r['src']+'='+r['dst']+'/'+r['same_camera_index']+'/'+r['shared_xz'] for r in out('overlap') if g=='3'and ('2',a)in ass and r['game1']=='2'and r['src']in aliases('2',a)and r['dst']in aliases('3',a))

tab('associations.tsv',res)
for name,data in [('mapping.tsv',m),('links.tsv',L),('evidence.tsv',ev)]:tab(name,data)
print(len(ev),len(routing),Counter(r['mapping']for r in m),Counter(x[k] for x in L for k in ('a_to_b','b_to_a')))
