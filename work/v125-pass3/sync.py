from directions import *
import importlib.util
stats=j(Q/'summary.json')
links=src('links');ev=src('evidence');orig=src('model19')
m=idx(links,'link_id');n=idx(orig,'link_id')
details=[]
def proof(k,g,scene,file,locator,fact,conds,why,status='verified'):
    item=m[k]
    num=1+sum(e['target_id']==k for e in details)
    eid=f'P3-{k}-{num:02}'
    assert (Q/file).is_file()
    details.append(dict(evidence_id=eid,target_type='link',target_id=k,game='RE'+g if g in pins else 'CITY',scope={'2':'DualShock USA · Original / Normal','3':'SLUS-00923 · Hard','city':'Атлас 1.25 · контроль правил'}[g],physical_id=scene,aspect='b_to_a',finding=fact,status=status,conditions=conds,commit=pins.get(g,''),path='work/v125-pass3/'+file,locator=locator,reasoning=why))
    item['evidence_ids']+=','+eid
for k in ids:
    r=focus[k];t=reviews[k];a=m[k];f=entry(k)
    assert a['b']==r['src'] and a['a']==r['dst'] and a['b_to_a']=='partial'
    a['b_to_a']='verified'
    a['notes']=a['notes'].split(' | ')[0]+' | '+r['src']+'→'+r['dst']+' · PS1, прямой возврат отсутствует. '+t['text']+' '+t['city']
    q=n[k]
    q.update(status=f['status'],verdict=f['verdict'],finding=t['text'],limit=t['scope'])
    if k=='E18E19':q['context']='leon_a-vent,leon_b-lab-detour,claire_a-evacuation,claire_b-clear'
    if k=='A04A07':q['context']='leon_a-vent,claire_a-evacuation'
    if k=='F40F41':q['context']='Jill main,flood,diner + pass2 lab Jill/Carlos'
    q['sampled_frames']=stats['frames'].get(r['source'],stats['ticks'].get(r['source']))
    proof(k,r['game'],r['source'],'addresses.tsv',f"scene={r['source']}, link_id={k}",f"Нет прямой команды {r['source']} → {r['target']}. Адреса из ресурса — {r['all_declared']}.",t['scope'],'Сверены байты RDT, таблицы action=1, изменения и загрузка сцены. Подтверждение относится к прямому ходу через дверь.')
    proof(k,'city',r['src'],'modes.tsv',f'link_id={k}, orig/mix',t['city'],'По 83 состояния с чистой историей и отдельной подстановкой уже учтённого замка.','Правила общего города сохранены. В режиме «Оригинал» прямой обратный шаг исключён. Доступ героя к точке не моделировался этим тестом.')
proof(ids[0],'2','103','messages.tsv','scene=103, pc=13994','Обращение у ворот даёт сообщение 0.','Леон A и Клэр A после 11B+2314.','Проверены указатель текущего текста, флаг показа и сохранение сцены на обоих дисках.')
proof(ids[0],'3','R110,R125','re3.tsv','main, R110 и R125','Джилл прошла из R110 в R111 и из R125 в R124.','Джилл, main, события до и после участка.','Назначения ворот относятся к F05, не к бульвару A04.')
proof(ids[0],'3','R110,R125','courtyard.tsv','from2=11B+2314','У высадки из 11B нет соответствующего входа в сценариях R110 и R125.','Сопоставление команд входа и диапазонов известных коллизий.','Не установлена точка входа для межигрового стыка. Сравнение диапазонов не заменяет тест коллизий.','partial')
proof(ids[1],'2','609,60B,60A','loops.tsv','route=60A+1554>609+1036>60B+4470>60A','Обход E19 → E21 → E18 пройден во всех четырёх сценариях.','После фактического входа в 609. В B использована контрольная карта.','Использованы кнопки. Замок 148 изменился в игре, загрузка 60A подтверждена перемещением.')
proof(ids[1],'2','60A','leon-b-vent.json','paths[0..2]','В трёх пробах на основной ленте Леона B вход оставался неактивным.','Леон B, leon_b-clear, визит 195.','Наблюдение не распространяется на успешную запись lab-detour.','partial')
proof(ids[2],'2','602','lift.tsv','visits 180–188, 182–190','Сначала открыт выход в 603. После посещения 605 использована дверь в 601.','Леон B, Клэр B.','Сверены реальные визиты, типы действий, условия 602+2158/2142 и установка 4.145 в 605+7204.')
proof(ids[2],'2','505','control.tsv','505+2946,2996,3034 на обоих дисках','При входе из 606 ветка 505+2996 в 600 исключена.','Проверка переменной 27 на неравенство 0x0606.','Достижимость простой цепочкой адресов 602 → 601 → 606 → 505 → 600 завышена.')
proof(ids[2],'2','606','barrier.tsv','disc=2, visits 190,192,217','Регистрация 606+3594 не привела к проходу в 505 в 120 вариантах подхода.','Клэр B, три исходных позиции.','Точки измерений ограничены X ≤ −2306. Все варианты перемещения не исчерпаны.','partial')
proof(ids[3],'3','R206,R211','messages.tsv','scene=R206|R211','После затопления у люков открываются сообщения 23 и 11.','Джилл, Hard, main и flood, флаги 3.18, 3.49, 3.50 включены.','Сверены действующий слот, указатель Mess_top и номер сообщения в таблице конкретной комнаты.')
proof(ids[3],'3','R211,R212','re3.tsv','run=main, begin 114701,116121,121958,125245','До затопления пройдено R206 → R211 → R212. После события выход R212 → R206.','Джилл, Hard.','Команда с нулевой площадью у R211+948 требует события. При повторном входе в ресторан слот 5 показывает сообщение.')
assert len(details)==18
tab('links.tsv',links);tab('evidence.tsv',ev+details);tab('new-evidence.tsv',details)
tab('model19.tsv',orig)
tab('directions4.tsv',[dict(**n[k],model=reviews[k]['city'],route=reviews[k]['method'])for k in ids])
assert (P/'mapping.tsv').read_bytes()==(W/'mapping.tsv').read_bytes()
(Q/'mapping.tsv').write_bytes((P/'mapping.tsv').read_bytes())
counts=Counter(r[x]for r in links for x in ('a_to_b','b_to_a'))
assert counts==Counter(verified=19,partial=423,candidate=64,design=26,na=2)
print(counts)
spec=importlib.util.spec_from_file_location('handoff',Path('tools/handoff.py'))
h=importlib.util.module_from_spec(spec);spec.loader.exec_module(h)
h.read_table=lambda s:rows(Q/Path(s).name)
h.check_tables(j(A/'atlas-data.json'))
SN.mkdir(exist_ok=True)
for f in ['bridges.tsv','audit.json']:
    if not (SN/f).exists():(SN/f).write_bytes((W/'donors'/f).read_bytes())
b=rows(SN/'bridges.tsv');br=idx(b,'link_id')['A04A07']
assert br['seam_test']=='pending'and br['atlas_b_to_a']=='partial'
br['atlas_b_to_a']='verified'
tab('bridges.tsv',b)
audit=j(SN/'audit.json')
assert audit['source_hashes']['work/links.tsv']==sha((P/'links.tsv').read_bytes())
audit['source_hashes']['work/links.tsv']=sha((Q/'links.tsv').read_bytes())
(Q/'donors-audit.json').write_text(json.dumps(audit,indent=2,ensure_ascii=False)+'\n',encoding='utf8')
registry=idx(src('mapping'),'atlas_id')
coverage=[]
for area in src('areas'):
    dirs=[(x['link_id'],x[t])for x in links for u,t in [('a','a_to_b'),('b','b_to_a')]if registry[x[u]]['area']==area['area']]
    assert len(dirs)==int(area['outgoing'])
    counts=Counter(r[1]for r in dirs)
    area['partly_open']=''
    coverage.append(dict(**area,**{'directions_'+s:counts[s]for s in ['verified','partial','candidate','design','na']}))
tab('areas.tsv',coverage)
