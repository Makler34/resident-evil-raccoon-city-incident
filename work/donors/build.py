"""Офлайн-сборка реестра. Читает проверенные выгрузки и таблицы, не читает образы."""
import argparse, csv, hashlib, io, json, re
from collections import Counter, defaultdict
from pathlib import Path

here = Path(__file__).resolve().parent
ap = argparse.ArgumentParser()
ap.add_argument("--root", type=Path, default=here.parents[1])
ap.add_argument("--check", action="store_true", help="Compare without writing")
cfg = ap.parse_args()
root = cfg.root.resolve()
src,work = root/"source",root/"work"
v,e = work/"v125",work/"engine-review"
pins = json.loads((v/"tests/sources.json").read_text("utf-8-sig"))
repo = {k:root/".local"/(k+"-"+h[:10]) for k,h in pins["pinned"].items()}

def check(ok, label):
    if not ok:
        raise ValueError(str(label))

def read(p):
    return p.read_text("utf-8-sig")

def js(p):
    return json.loads(read(p))

def rows(p):
    with p.open(encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f, delimiter="\t"))

def index(p, key="atlas_id"):
    seq=rows(p)
    obj={t[key]:t for t in seq}
    check(len(seq)==len(obj),("duplicate",p))
    return obj

def tab(data):
    out=io.StringIO()
    w=csv.DictWriter(out, list(data[0]), delimiter="\t", lineterminator="\n")
    w.writeheader()
    w.writerows(data)
    return out.getvalue()

def digest(p):
    with p.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()

def out(name, s):
    p=here/name
    s=s.strip("\n")+"\n"
    if cfg.check:
        check(read(p)==s,("stale",name))
    else:
        p.write_text(s,encoding="utf-8",newline="\n")

files=rows(root/pins["verified_against"])
check(Counter(a["repo"] for a in files)==Counter(pins["files"]),"export inventory")
for r in files:
    path=repo[r["repo"]]/r["path"]
    check(digest(path)==r["sha256"],path)
engine=rows(e/"sha256.tsv")
for r in engine:
    check(digest(e/r["file"])==r["sha256"],r["file"])
print(f"Verified files: {len(files)} export, {len(engine)} engine review")
R=index(src/"rooms.tsv")
M=index(work/"mapping.tsv")
review=work/"v125-pass2"
inventory={(t["game"],t["disc"],t["scene"]):t for t in rows(review/"resources.tsv")}
check(len(inventory)==380,'pass 2 resources')
C=index(v/"common.tsv")
choices=js(here/"choices.json")
A={}
others=defaultdict(list)
for row in rows(review/"associations.tsv"):
    key=(row["atlas_id"],row["game"])
    check(key not in A,key)
    A[key]=row
    for p in row["physical"].split(","):
        others[row["game"],p].append(key[0])
check(len(R)==228 and R.keys()==M.keys(),"atlas keys")
check({k for k in R if R[k]["games"]=="23"}==set(C)==set(choices) and len(C)==11,"shared")
check(set(A)=={(k,"RE"+g) for k,r in R.items() for g in r["games"]},"associations")
E=index(src/"edges.tsv","link_id")
L=index(work/"links.tsv","link_id")
check(len(E)==267 and E.keys()==L.keys(),"links")
obs2=rows(v/"observed-re2.tsv")
obs3=rows(v/"observed-re3.tsv")
raw={(r["game"],r["disc"],r["scene"]):r for r in rows(e/"rooms.tsv") if r["set"] in ("story","ARD")}
vshared=rows(e/"shared.tsv")
check(len(vshared)==24,"12 pairs x 2 discs")
outcomes=[]
byid=defaultdict(list)
def views(j):
    return [(tuple(c["position"]),tuple(c["target"]),c["projection"]["ViewR"] if isinstance(c["projection"],dict) else c["projection"])
            for c in j["cameras"]["records"] if c["section"]=="rid"]

def zones(j):
    # В двух форматах отличаются коды этажей. Сравниваем только дугу и упорядоченные вершины.
    return [(t["source"],t["target"],tuple(tuple(p) for p in t["vertices"]))
             for t in j["cameras"]["records"] if t["section"]=="rvd"]

def limits(j,game):
    result=[]
    for t in j['geometry']['records']:
        if t['section']=='sca':
            x,z,a,b=t['bounds']
            result.append((x,z,x+a,z+b) if game==2 else (x,z,a,b))
    return result

def j2(s,d):
    return js(repo["re2"]/f"spatial/RE2-DualShock-USA/rooms/{d}/{s}{d-1}.json")

def counts2(j):
    return [sum(c["name"]=="Obj_model_set" for c in j["conditions"]["changes"]),
        len(j["items"]["records"]),len(j["spawns"]["records"])]

def compare(k,s,t):
    pair=[r for r in vshared if (r['atlas'],r['re2'],r['re3'])==(k,s,t)]
    check(sorted(r['disc'] for r in pair)==['1','2'],(k,s,t))
    p=pair[0]
    for col in ["shared_xz","sca2","sca3","same_index_lens","cuts2","cuts3","shared_view_lens"]:
        check(p[col]==pair[1][col],(k,col))
    a,b=j2(s,1),j2(s,2)
    check(views(a)==views(b) and zones(a)==zones(b) and limits(a,2)==limits(b,2),s)
    for game,disc,scene,suffix in [('RE2','1',s,'2'),('RE2','2',s,'2'),('RE3','1',t,'3')]:
        u=raw[game,disc,scene]
        check(u['walls']==p['sca'+suffix] and u['cams']==p['cuts'+suffix],scene)
    model3=spawns3=zone3=match='—'
    witnesses3='engine-review/rooms.tsv'
    if t not in ('R116','R117'):
        for part in ('spatial','story'):
            rel=Path(part)/'SLUS-00923'/'rooms'/(t+'.json')
            check(js(repo['re3']/rel)==js(root/'.local/re3-6c2d39bc5e'/rel),rel)
        q=js(repo["re3"]/'spatial/SLUS-00923/rooms'/(t+'.json'))
        st=js(repo["re3"]/'story/SLUS-00923/rooms'/(t+'.json'))
        model3=len(st['models'])
        spawns3=len(q['spawns']['records'])
        zone3=len(zones(q))
        match=sum((Counter(zones(a))&Counter(zones(q))).values())
        check(len(set(limits(a,2))&set(limits(q,3)))==int(p["shared_xz"]),('SCA',k))
        check(sum(x==y for x,y in zip(views(a),views(q)))==int(p['same_index_lens']),('RID',k))
        witnesses3="spatial + story/"+t
    values=[counts2(a),counts2(b)]
    ca=choices[k]
    res=dict(atlas_id=k,re2=s,re3=t,donor=ca["donor"],confidence=ca["confidence"],
        sca2=p["sca2"],sca3=p["sca3"],common_xz=p["shared_xz"],
        cameras2=p["cuts2"],cameras3=p["cuts3"],same_index_view=p["same_index_lens"],
        common_unique_views=p["shared_view_lens"],zones2=len(zones(a)),zones3=zone3,common_zones=match,
        models_leon=values[0][0],models_claire=values[1][0],models3=model3,
        items_leon=values[0][1],items_claire=values[1][1],
        spawns_leon=values[0][2],spawns_claire=values[1][2],spawns3=spawns3,
        neighbors2=A[k,"RE2"]["portal_neighbors"],neighbors3=A[k,"RE3"]["portal_neighbors"],
        reference3=witnesses3,route2=ca['route2'],route3=ca['route3'])
    outcomes.append(res)
    byid[k].append(res)

def trace(label,logs,route,step):
    for series in label.split(' · '):
        group,numbers=series.split('/')
        for n in numbers.split(','):
            hits=[t for t in logs if t[route]==group and t[step]==n]
            check(bool(hits),series)
            yield from hits

for k,t in C.items():
    c=choices[k]
    check(t['re2']==A[k,'RE2']['physical'] and t['re3']==A[k,'RE3']['physical'],k)
    for z in t["re3"].split(","):
        compare(k,t["re2"],z)
    h2=list(trace(c['route2'],obs2,"run","step"))
    h3=list(trace(c['route3'],obs3,"route","local_visit"))
    check(any(w['src']==t['re2'] for w in h2) and set(t['re3'].split(','))<={w['scene'] for w in h3},k)
for d in [1,2]:
    for s,bit in [('206',31),('10C',32)]:
        check(any(a["item"]==51 and a["pickup"]["bit"]==bit for a in j2(s,d)["items"]["records"]),s)
check(byid['B34'][0]['common_zones']==25,'B34')
out("shared.tsv",tab(outcomes))

chosen={k:choices[k]["donor"] if k in C else "RE"+r["games"] for k,r in R.items()}
def candidate(k):
    return A[k,chosen[k]]
neighbors=defaultdict(list)
bridges=[]
for i,x in E.items():
    a,b=x['a'],x['b']
    check((a,b)==(L[i]['a'],L[i]['b']),i)
    neighbors[a].append(b)
    neighbors[b].append(a)
    if chosen[a]!=chosen[b]:
        bridges.append(dict(link_id=i,a=a,a_game=chosen[a],a_scenes=candidate(a)['physical'],
            b=b,b_game=chosen[b],b_scenes=candidate(b)['physical'],origin=x['kind'],gate=x["flags"],
            atlas_a_to_b=L[i]['a_to_b'],atlas_b_to_a=L[i]['b_to_a'],
            design=x['note'] or x['reason'],seam_test="pending"))
out("bridges.tsv",tab(bridges))
hd_config = js(here.parent / 'hd-packs' / 'profiles.json')
hd = hd_config['roomDefaults']['hd']
check(hd['enabled'] is True and hd['profileSource'] == 'donor' and hd['keepEnabledOnFallback'] is True,
      'All rooms: HD on by default, profile from donor')
D=[]
for k,r in R.items():
    game=chosen[k]
    check(game in ['RE2','RE3'] and game[-1] in r['games'],k)
    a=candidate(k)
    refs=a['physical'].split(',')
    check(all(re.fullmatch(r'[0-9A-F]{3}' if game=='RE2' else r'R[0-9A-F]{3}',s) for s in refs),refs)
    dual=k in choices
    related=sorted({n for s in refs for n in others[game,s] if n!=k})
    discs=('1','2') if game=='RE2' else ('-',)
    misses=[s for s in refs if not all((game[-1],d,s) in inventory for d in discs)]
    nearby=sorted(neighbors[k])
    peer=','.join(n for n in nearby if chosen[n]!=game)
    why=choices[k]['reason'] if dual else (f"Единственный источник в атласе — {game}. "+a['note'])
    result=dict(atlas_id=k,name=r['name'],area=r['area'],district=r['district'],floors=r['floors'],
        scope='shared' if dual else 'single',donor=game,physical=a['physical'],
        re2_candidates=A.get((k,"RE2"),{}).get('physical',''),re3_candidates=A.get((k,"RE3"),{}).get('physical',''),
        choice_confidence=choices[k]['confidence'] if dual else 'по атласу',mapping=a['mapping'],
        atlas_mapping=M[k]['mapping'],geometry=a['geometry'],cameras=a['cameras'],doors=a['doors'],
        related_ids=','.join(related),no_rdt=','.join(misses),neighbors=','.join(nearby),
        other_donor_neighbors=peer,hd_profile=game,reason=why,city_124=r['design_124'],
        locator=f"work/v125-pass2/associations.tsv#{k}/{game}", hd_enabled_by_default=json.dumps(hd['enabled']))
    D.append(result)
check(sum(r['scope']=='single' for r in D)==217 and len(outcomes)==12,'totals')
check(all(M[k]['games']==R[k]['games'] for k in R),'source codes')
check(all((r['donor']==r['hd_profile'])for r in D),'HD')
check([(r['donor'], r['physical']) for r in D if r['atlas_id'] == 'B34'] == [('RE2', '10C')],
      'B34: owner decision RE2 10C')
b34 = hd_config['roomDecisions']['B34']
check((b34['donor'], b34['physical']) == ('RE2', '10C'), 'B34: owner decision')
check(sum(len(r["other_donor_neighbors"].split(',')) if r["other_donor_neighbors"] else 0 for r in D)==2*len(bridges),'both ends')
out("registry.tsv",tab(D))
cnt=Counter(chosen.values())
status=Counter(r["mapping"] for r in D)
checks={
 'locations':len(D),'source_options':len(A),'shared':len(C),'source_pairs':len(outcomes),
 'donors':dict(cnt),'shared_donors':dict(Counter(chosen[k]for k in C)),
 'atlas_mapping':dict(Counter(i['mapping']for i in M.values())),
 'selected_mapping':dict(status),'connections':len(E),
 'bridges':dict(Counter(t["origin"]for t in bridges)),
 'shared_resource_ids':sum(len(a)>1 for a in others.values()),
 'selected_multi_scene_locations':sum(',' in r['physical'] for r in D),
 'selected_missing_resources':{r['atlas_id']:r['no_rdt'] for r in D if r['no_rdt']},
 'export_revisions':pins['pinned'],'additional_re3':'6c2d39bc5ec8fb4a9168f0bbe3b31e3e3dbd1f20',
 'verified_files_by_manifest':{'exports':len(files),'engine_review':len(engine)},
 'source_hashes':{str(p.relative_to(root)).replace('\\','/'):digest(p) for p in
    [src/'rooms.tsv',src/'edges.tsv',work/'mapping.tsv',work/'links.tsv',v/'common.tsv',review/'associations.tsv',review/'resources.tsv',
     v/'observed-re2.tsv',v/'observed-re3.tsv',e/'shared.tsv',e/'rooms.tsv',e/'portals.tsv',e/'sha256.tsv',v/'tests/sources.json',root/pins['verified_against']]}
}
out('audit.json',json.dumps(checks,indent=2,ensure_ascii=False))
print(len(D),'locations', dict(cnt),'selected mappings', dict(status), 'cross',len(bridges))
print('missing',checks['selected_missing_resources'],'multiple',checks['selected_multi_scene_locations'])
def show(s):
    return s.replace("|","\\|").replace("\n"," ")

def at(k,g):
    return A[k,g]["physical"].replace(",",", ")

def card_name(k):
    return R[k]["name"]+{"B18":" · 1F","B34":" · 2F, зал со статуями"}.get(k,"")

def locators(k):
    src2='https://example.invalid/owner/research-re2/blob/'+pins['pinned']['re2']+'/spatial/RE2-DualShock-USA/rooms/'
    src3='https://example.invalid/owner/research-re3/blob/'+pins['pinned']['re3']+'/'
    s=C[k]["re2"]
    ls=[f"[{s} · диск {i}]({src2}{i}/{s}{i-1}.json)" for i in [1,2]]
    for t in C[k]["re3"].split(','):
        if t in ['R116','R117']:
            route='police' if t=='R116' else 'main'
            ls.append(f"[{t} · маршрут]({src3}campaign/SLUS-00923/routes/{route}.json)")
        else:
            ls.extend(f"[{t} · {q}]({src3}{q}/SLUS-00923/rooms/{t}.json)" for q in ['spatial','story'])
    return " · ".join(ls)

n2=checks['shared_donors']['RE2']
n3=checks['shared_donors']['RE3']
st=checks['atlas_mapping']
doc=f"""# Выбор целых сцен для общего города

27 декабря 2026 г. · [Правила владельца](RULES.md) · [Реестр](registry.tsv) · [Метрики](shared.tsv) · [Стыки](bridges.tsv) · [Контроль](audit.json) · [Поиск в офлайн-версии](index.html)

Для {len(D)} мест назначено по одной игре. **RE2 — {cnt['RE2']}, RE3 — {cnt['RE3']}.** Для 217 мест это единственный источник атласа. Среди 11 общих мест выбрано {n2} сцен из RE2 и {n3} из RE3. У A07 два варианта одной игры. Каждый из них сравнивается с 103 отдельно. Смена донора потребуется на {len(bridges)} связях из {len(E)}. Эти переходы между физическими сценами в общей игре ещё предстоит проверить.

## 11 общих мест

| ID | Локация | Выбор | Уверенность | Главный довод |
|---|---|---|---|---|
"""
for k,c in choices.items():
    doc+=f"| [{k}](#{k.lower()}) | {card_name(k)} | {chosen[k]} · {at(k,chosen[k])} | {c['confidence']} | {show(c['reason'])} |\n"
doc+=f"""
Высокая уверенность означает явное преимущество по важному взаимодействию или маршруту. Средняя означает, что есть существенная потеря, которую надо проверить. Низкая означает, что не подтверждён сам стык с соседними местами. Для B34 действует личное решение владельца в пользу RE2 10C, независимо от оценки. Для остальных десяти общих мест выбор донора рекомендательный. См. [обязательные условия HD](../hd-packs/REQUIREMENTS.md). Проходимость и совместимость HD ещё не измерены.

## Как читать сравнение

- Границы — число уникальных совпадающих прямоугольников XZ из таблиц коллизий. Перед дробью в карточке показаны размеры обеих таблиц. Высоты, свойства поверхности, динамика и порядок обработки могут отличаться.
- Камеры считаем по совпавшим индексам, положению, цели и проекции. Отдельно в shared.tsv есть число одинаковых уникальных видов без привязки к индексу. Для зон считаем пересечение с повторами по исходной и целевой камере и четырём упорядоченным вершинам. Разные кодировки этажей не сравниваем как числа. Условия включения зон оцениваются отдельно.
- Модели — записи Obj_model_set в RE2 и массив models слоя story в RE3. Это число определений, включая условные. Статические фрагменты задника, реальные одновременно видимые объекты и команды противников сюда не входят. Для RE2 указаны диски Леона и Клэр по порядку. Знак «—» означает нехватку сравнимых данных.
- Ссылки на ленты RE2 имеют вид «имя записи/шаг». Использованы Леон A и Клэр A по названиям лент. Для Джилл в RE3 после косой черты дан локальный номер визита (local_visit). В police/2 это развёрнутый визит 22. Статические данные проверены для обоих дисков RE2. Они описывают возможные записи, доступность в A и B требует проверки условий.
- Оригинальные наблюдения и правила атласа разделены. Формулировки в разделах «Выбор» и «Проверить» относятся только к проекту. Перечисленные записи прохождений сверены по журналам без запуска игр в этой работе.
"""
for k,c in choices.items():
    doc+=f"""
<a id="{k.lower()}"></a>
### {k} · {card_name(k)} → {chosen[k]} {at(k,chosen[k])}

| Ресурсы RE2 / RE3 | Границы 2 / 3 · общие | Камеры 2 / 3 · по индексу | Зоны 2 / 3 · общие | Модели Леон / Клэр / RE3 |
|---|---|---|---|---|
"""
    for t in byid[k]:
        doc+=f"""| {t['re2']} / {t['re3']} | {t['sca2']} / {t['sca3']} · {t['common_xz']} | {t['cameras2']} / {t['cameras3']} · {t['same_index_view']} | {t['zones2']} / {t['zones3']} · {t['common_zones']} | {t['models_leon']} / {t['models_claire']} / {t['models3']} |
"""
    doc+=f"""
**RE2.** {c['re2']} Соседи по сопоставленным командам дверей — {A[k,'RE2']['portal_neighbors'].replace(',',', ')}. Записи — {c['route2']}.

**RE3.** {c['re3']} Соседи по сопоставленным командам дверей — {A[k,'RE3']['portal_neighbors'].replace(',',', ')}. Записи — {c['route3']}.

**Выбор.** {c['reason']} {c['city']}

**Проверить.** {c['test']}

Источники по комнатам — {locators(k)}.
"""
doc+=f"""
## Все 228 мест

В [registry.tsv](registry.tsv) строка соответствует ID атласа. Для всех 228 мест `hd_enabled_by_default` равен `true`, а `hd_profile` совпадает с `donor`. Эти поля задают настройку проекта. Наличие проверенной графики устанавливается отдельно для каждого ракурса. Хранить идентификаторы как текст. В physical перечислены возможные ресурсы только выбранной игры. Для {checks['selected_multi_scene_locations']} строк требуется различать несколько ресурсов. Порядок перечисления не задаёт приоритет. Связанные места с общим ресурсом перечислены в related_ids. Нельзя автоматически объединять локации либо создавать вторую копию одной комнаты. В no_rdt учтены замеры обоих дисков RE2 и дополнительные ресурсы RE3 из work/v125-pass2/resources.tsv. Мест без записи в новом перечне — {len(checks['selected_missing_resources'])}. Код профиля HD ещё не подтверждает наличие всех нужных файлов.

После второй сверки число установленных привязок составляет {st['verified']} из {len(D)} по атласу и {status['verified']} по выбранным донорам. Выбор игры, риск стыка и полнота проверки геометрии, камер, сценарных условий и проходимости имеют отдельные оценки. [Основания и ограничения](../v125-pass2/REPORT.md).

| Район | Всего | RE2 | RE3 | Гипотезы и конфликты |
|---|---:|---:|---:|---|
"""
for area in dict.fromkeys(t['area'] for t in D):
    same=[t for t in D if t['area']==area]
    x=sum(t["donor"]=="RE2" for t in same)
    pending=", ".join(t['atlas_id']for t in same if t["mapping"] in ('candidate','conflict'))
    doc+=f"| {area} · {same[0]['district']} | {len(same)} | {x} | {len(same)-x} | {pending or '—'} |\n"
doc+="""
E18 соответствует 60A, E19 соответствует 609. Внутренние буквы A/B противоположны буквам справочника. Сопоставление опирается на вентиляцию, выход в 60B и предмет 97. В B09 и B11 разные стороны 20E. В C03 выделена сторона 30B, в C24 нижняя часть 400. Команда из 10C в 113 есть, отдельной связи B34–B26 в городском графе нет. Доступность не устанавливается одним наличием команды.

## Границы доноров

В [bridges.tsv](bridges.tsv) попадают все связи с разными играми на концах. Поля направлений отражают состояние исследования атласа. Статус проверки стыка пока pending. Для авторских переходов нужна проверка физического прохода в обоих состояниях замка. Само соседство двух строк ничего не разрешает.

| Связь | Начало | Конец | Происхождение |
|---|---|---|---|
"""
for t in bridges:
    doc+=f"| {t['link_id']} | {t['a']} · {t['a_game']} {t['a_scenes']} | {t['b']} · {t['b_game']} {t['b_scenes']} | {'проектная' if t['origin']=='new' else 'базовая'} |\n"
doc+="""
Первый контроль — B18→B34. Записи 207:3926 и R114.scd.152 дают одинаковую точку (7390, 0, 944), угол 960 и камеру 0. Действия различаются, 1 и 13. Обратный переход 10C:6302 и R118.scd.236 расходится на −140 по X и +72 по Z. На направлении B18→B02 разница +110 и +410, в обратном направлении −311 и +327. Для B18→B19 разница +436 и −114, в обратном направлении −125 и +124. Это измеренные разности RE3 минус RE2 в игровых координатах. Не применять их ко всем переходам сцены.

## Источники и пределы проверки

- Атлас 1.24 и сверка 1.25 общего проекта, таблицы source/rooms.tsv, source/edges.tsv, work/mapping.tsv, work/links.tsv и work/v125-pass2/associations.tsv. Факты по инвентарю Джилл берутся из inventory_delta_sample_add_remove таблицы observed-re3.tsv. Ленты RE2 — observed-re2.tsv. В игровых сценариях меняются условия появления. Названия кодов RE2 сверяются по [ITEM.H](https://example.invalid/owner/research-re2/blob/5cbaac5a2d0038ab3b09050f3f9b1be71eb30207/Bio2/item/ITEM.H).
- Издания PS1 USA, RE2 Dual Shock SLUS-00748 и SLUS-00756 в Original/Normal, RE3 SLUS-00923 в Hard. Для RE2 используются geometry/records, cameras/records, items/records, conditions/changes, doors/records. Для RE3 используются spatial, story/models и campaign. У R116 и R117 сведения о границах и камерах взяты из позднего измерения, а не перенесены с соседнего ресурса. Параметры фиксируют [shared.tsv](shared.tsv) и исходные work/engine-review/rooms.tsv, shared.tsv, portals.tsv.
- Два диска RE2 сверены отдельно. Для десяти ресурсов RE3 с пространственными записями проверено равенство JSON spatial и story в двух локальных ревизиях. У B02 и B12 отдельного JSON в этих выборках нет. Во второй сверке R117 и R116 проверены через ARD и записи external из story. Измерения высот, масок и видимости всех объектов по всем состояниям не проводились.
- В [audit.json](audit.json) закреплены ревизии и контрольные суммы. Числа отражают проверку данных и структуры реестра. Демо 1.3.1 остаётся ориентиром для поведения. Никаких изменений в приложении и утверждений о полной проходимости отсюда не следует.
"""
out("REPORT.md",doc)
model={"rows":D,"choices":choices,"measures":byid}
view=read(here/'view.template.html')
check(view.count('@@DATA@@')==1,"template")
payload=json.dumps(model,ensure_ascii=False,separators=(',',':')).replace('<',r'\u003c')
out('index.html',view.replace('@@DATA@@',payload))
print('OK: registry, shared, bridges, audit, report, HTML')
