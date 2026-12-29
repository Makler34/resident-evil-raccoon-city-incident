from common import *
html=txt(Path('atlas/Raccoon-City.html'))
assert sha(Path('atlas/Raccoon-City.html').read_bytes())=='f99c9c34d0bcc6e388b891eb1b4dac54dd71904a8227141ff8a0ad74e6f365b5'
data=j(A/'atlas-data.json')
source=html.split('const DATA=',1)[1].splitlines()[0][:-1]
assert json.loads(source)==data
assoc=out('associations'); m=idx(out('mapping'),'atlas_id');info=idx(out('review'),'atlas_id')
routed=out('route-index');out19=out('directions19');extra=defaultdict(list)
ports=out('portals');a3=idx(out('doors3'),'site')
a2=v('observed-re2');live2=defaultdict(set)
for p in a2:live2[p['door'],'1'if p['scenario'].startswith('leon')else '2'].add(p['scenario'])
modes={'leon_a':'Леон A','leon_b':'Леон B','claire_a':'Клэр A','claire_b':'Клэр B'}
aliases=defaultdict(list)
for q in assoc:
    for s in q['physical'].split(','):aliases[s].append(q['atlas_id'])
notes={
'B34B26':'Статическая команда 6334 к 113 меняет тип на 4 или 5. Переход игроком не установлен.',
'C27D02':'На обеих линиях Клэр прибытие из 40E сразу в 501, минуя загрузку 500 у Леона.',
'D02C27':'В 501 есть команда 4866 к 40E. Регистрация есть, использование героем не доказано.',
'C22C20':'У Леона есть событийные загрузки из 410 в 404. У Клэр такого набора команд нет.',
'D06E17':'Из 505 в 607 по сценарию A. Место события отличается от прохода через 606.',
'E17E01':'У Леона B наблюдается переход из 607 в 601. На диске Клэр другая команда.',
'F05F06':'С заданным ключом 114 у R10A+132 загружается R10F. Высадка у другой стороны. Подход с улицы и обратный путь не подтверждены.',
'F39F41':'Джилл вышла из ресторана непосредственно в торговый квартал. Подвал — отдельная ветка.',
'F41F39':'В main/45 есть загрузка ресторана с улицы. Обе команды отдельно проверены вызовом скрипта.',
'F44F42':'Ворота соединены с подстанцией. Джилл идёт из R213 в R214 за предметом 52.',
'F42F44':'Обратный проход из подстанции к воротам записан в main/85.',
'H04H02':'После боя выход двора R30D ведёт в часовню R310. Этот вариант не переносится на R303.'}
additional=[];physical=defaultdict(list)
for p in ports:
    src,dst=p['src'],p['dst'];g=p['game'];pc=p['pc'];disc=p['disc']
    if g=='2':
        witness=join(modes[x]for x in sorted(live2[src+':'+pc,disc]))
        evidence='запись · '+witness if witness else 'команда RDT'
    else:
        z=a3[src+'.scd.'+pc]
        evidence=({'controller':'управление','script_call':'скриптовый вызов','slot_call':'вызов слота','conditional':'контроль условий','reverse':'обратный опыт','alignment':'с выравниванием','controlled_walk':'заданный подход','placed':'с постановкой'}).get(z['audit_method'],'контакт в опыте'if int(z['loaded'])else 'команда SCD')
        if z['forced']=='1':evidence+=' · принудительно'
        if src=='R10C' and pc in ['38','82']:evidence='Джилл · возврат с контроллера'
        if src=='R10F' and pc in ('44','88') or (dst=='R10F' and src in ('R106','R121')):evidence='полный возврат · опыт с ключом 128'
        if src=='R10A' and pc=='132':evidence='заданный подход с ключом 114'
        if src=='R20F' and pc=='486':evidence='переход после прыжка · Джилл'
        if src=='R10C' and pc=='38':evidence+=' · после загрузки ракурс 4'
    physical[src].append([disc,pc,dst,p['src_floor'],p['xyz'],p['cut'],p['key'],evidence])
    for a in aliases[src]:
        for b in aliases[dst]:
            if a+b not in notes:continue
            x=dict(game=g,disc=disc,src=a,dst=b,scene=src,pc=pc,target=dst,source=evidence,note=notes[a+b])
            additional.append(x)
            if (b,notes[a+b])not in extra[a]:extra[a].append((b,notes[a+b]))
assert set(r['src']+r['dst']for r in additional)==set(notes)
tab('additional.tsv',additional)
corrections={
'C03':'Участок Ады перед мостками относится к 30B. У Шерри другой путь через 307. Пунктир не означает ещё две двери.',
'C04':'Ада приходит из 30B, Шерри из 307. Назначение обеих дверей 305, ракурсы входа разные.',
'C17':'Верх 400 и низ 400 показаны на разных страницах карты PS1. На верхнем пути вход в 401 через +5446.',
'C24':'Шлюз расположен со стороны нижней части 400. Команда +5478 ведёт на склад C31. Открытие заслонки отдельно не установлено.',
'C31':'Склад — нижний уровень 401. Входы из 400 и по люку C14 дают разные ракурсы.',
'D08':'Различаются 504, 506 и 509. В 600 учтён стык кабины. В 606 находится зал E14. Прямой вход к 602 учитывается со стороны E35.',
'F36':'При прыжке из окна загрузки соседней комнаты нет. Нижняя часть того же ресурса соответствует F38.',
'F38':'Нижний уровень R20F после прыжка, затем выход в R207. Условная запись с усиленным снаряжением.',
'F13':'У дверей +414 и +1466 код ключа 128. От заданного входа подтверждены вход и возврат для обоих героев.',
'B12':'Камень 51 в 206 имеет отдельный флаг 8.31. В Клэр A по ведомости инвентаря он получен после камня в 10C. В обоих B и у Леона A порядок обратный.',
'B34':'У камня 51 в 10C отдельный флаг 8.32. Спуск в B18 отличается по X и Z в двух играх. Статическая команда 6334 к 113 проверена отдельно.',
'B09':'Вход +7146 под ключ 90, обратный проход +5910. За дверью +7178 находится наблюдательная.',
'B11':'Вход +7178 без ключа, обратный проход +5942. Ракурс 0, высадка Z −25600.',
'E18':'В атласе это 60A. Внутреннее имя Private room B. Карта лаборатории находится здесь.',
'E19':'В атласе это 609. Из вентиляции выходят к 60B. Прямой возврат в 60A не найден.',
'E35':'Остановка B с выходом к 602 находится в 600. Ресурс 509 ведёт обратно в кабину.',
'F06':'За обоих героев в опыте с ключом 128 выполнен путь с улицы и обратно. Наличие ключа в обычной игре из опыта не следует.',
'F18':'Подтверждён возврат на обе версии улицы. У R109 команда задаёт ракурс 5, после загрузки получен 4.',
'J02':'Водосток расположен внизу R510. При загрузке R504 высадка меняется по сценарию.',
'F46':'В tunnel нижняя часть R201 соединена с R200 в обе стороны. Привычный путь к офису проходит наверху.',
'I02':'У выхода +28 код ракурса 1. В четырёх контрольных загрузках R402 первым зафиксирован 2.',
'I07':'Команда +324 задаёт ракурс 4. В двух контрольных загрузках R405 первым зафиксирован 5.',
'B17':'В RE3 Джилл вышла с нулевым боезапасом через R111 на улицу. До R218 осталось 138 HP. После стоянки у Джилл 116 HP и кабель в офисе гаража. Случай западной лестницы B18 отличается.',
'B18':'Высадка при подъёме в B34 совпадает в обеих играх. Обратная высадка отличается. В R114 четыре команды зомби при 3.25=0. Вызов +542 требует 3.25=1, а +642 зависит от var.39. Опыт B17 не подтверждает отход с лестницы.'}
for r in out19:
    if r['verdict'] in ['different_exit','mix_exception']:corrections[r['src']]=r['finding']
for k in notes:
    if k[:3]not in corrections:corrections[k[:3]]=notes[k]
donors=idx(rows(Q/'donors/registry.tsv'),'atlas_id')
seams=bucket(out('seams'),lambda r:r['src'])
for a,r in data['rooms'].items():
    games=[x for x in assoc if x['atlas_id']==a]
    ids=[k for x in games for k in x['physical'].split(',')]
    donor=donors[a]
    r['ps1']=dict(ids=ids,donor=donor['donor'],chosen=donor['physical'],confidence=donor['choice_confidence'],seams=[{k:t[k]for k in ('dst','to_donor','classification','delta_xyz')} for t in seams[a]],area=m[a]['area'],checked=m[a]['mapping']=='verified',note=m[a]['notes'],zone=info.get(a,{}).get('zone',''),limit=info.get(a,{}).get('limit','')if a in info and info[a]['mapping']!='verified'else '',correction=corrections.get(a,''),additional=extra[a],review=a in info)
for e in data['edges']:
    e['ps1']=[dict(src=r['src'],dst=r['dst'],g=r['g'],ports=r['pc'],method=r['audit_methods'],seen=r['re2_seen'])for r in routed if r['link_id']==e['id']]
    q=next((x for x in out19 if x['link_id']==e['id']),None)
    if q:
        e['ps1Review']={x:q[x]for x in ('src','dst','status','verdict','finding','limit')}
        e['note']=(e.get('note','')+' 〔1.25 · '+q['src']+' → '+q['dst']+'〕 '+q['finding']).strip()
    if e['id']in ('B08B09','B08B11'):
        e['note']=corrections[e['id'][-3:]]+' '+e.get('note','')
summary=defaultdict(list)
for x in out('resources'):
    summary[x['scene']].append([x['disc'],x['walls'],x['cameras'],x['zones'],x['spawns'],x['item_ids']])
data['ps1']=dict(source=pins,actual=physical,aliases=aliases,dims=summary)
s=html.replace('const DATA='+source+';', 'const DATA='+json.dumps(data,ensure_ascii=False,separators=(',',':')).replace('</','<\\/')+';')
def replace(x,y):
    global s
    assert s.count(x)==1,(x,s.count(x))
    s=s.replace(x,y)
replace('Атлас 1.24 · RE2 и RE3</title>','Атлас 1.25 · Сверка PS1 · RE2 и RE3</title>')
replace('Атлас 1.24　 /　RE2 + RE3','Атлас 1.25　 /　RE2 + RE3')
replace('1998 — 1999</div></div></div>','АТЛАС 1.25</div></div></div>')
replace('<div class="pairs19">${choice}</div>', '<div class="pairs19">${choice}</div><button class="btn full goto125" data-ps125="E18">Открыть сверку PS1　·　228 мест и 19 направлений</button>')
replace('<div class="zoom"><button data-do="zin"', '<button class="goto125 quick125" data-ps125="current" title="Открыть физические сцены PS1">PS1 · 1.25</button><div class="zoom"><button data-do="zin"')
replace(' <h2>${r.name}</h2><p class="sm">${r.refs[0][1]} · ${names[F[level].area]}</p>', ' <h2>${r.name}</h2><p class="sm">${r.refs[0][1]} · ${names[F[level].area]}</p>${box125(selected)}')
replace(' <h2>${ar[0]}</h2><p class="intro">${ar[3]}</p>', ' <h2>${ar[0]}</h2><p class="intro">${ar[3]}</p>${box125(selected)}')
replace("for(const a of index){\n  const r=R[a.id],found=", "for(const a of index){\n  if(DATA.ps1.dims[term.toUpperCase()]&&!R[a.id].ps1.ids.includes(term.toUpperCase()))continue;\n  const r=R[a.id],found=")
replace("normalize([r.id,...r.refs.flatMap", "normalize([r.id,...r.ps1.ids,...r.refs.flatMap")
replace(" <div class=\"sm ${ok?'green':stop||story?'red':'gold'}\">${title}</div>"," <div class=\"sm ${ok?'green':stop||story?'red':'gold'}\">${e.ps1Review?'Модель · ':''}${title}</div>${e.ps1Review&&e.ps1Review.src===s.from?'<div class=\"sm gap psline125\">'+e.ps1Review.finding+'</div>':''}")
replace('</style></head>',txt(Q/'ps1.css')+'\n</style></head>')
replace('<div id="toast"','<dialog id="ps125" aria-label="Сверка с оригиналами PS1"></dialog><div id="toast"')
replace('\nwireHealth17();','\n'+txt(Q/'ps1.js')+'\nwireHealth17();')
s=s.replace("rc-atlas-98-v4'","rc-atlas-98-v4-ps125'").replace('raccoon.pack.117.','raccoon.pack.125.').replace('raccoon.writers.122.','raccoon.writers.125.')
(Q/'Raccoon-City-1.25.html').write_bytes(s.encode('utf8'))
print(len(ports),len(summary),len(additional),len(notes),len(corrections),len(s))
