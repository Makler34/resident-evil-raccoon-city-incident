"""Weapon reference samples, inventory rules and the RE3 barricade."""
from runtime import *

def gun(game, out, raw):
    begin=opening(game,out,'AB')+1
    data=[]
    for n in ('first','repeat'):
        d=raw/('gun-'+n)
        rc=py(V5/'qa/gun_live.py',['run',game,d,sha(game/cli(game)),begin],out/(n+'.log'))
        require(rc in (0,1) and (d/'audit/stats.json').exists(),read(out/(n+'.log'))[-290:])
        info=json.loads(read(d/'audit/stats.json'))
        require(info['records']==657 and info['exe']==sha(game/cli(game)),'неполная запись стрельбы')
        data.append((info,sha(d/'audit/compare.tsv')))
        if n=='first':
            for name in ('compare.tsv','stats.json'):
                shutil.copyfile(d/'audit'/name,out/name)
    dump(out/'shots.json',{'first':data[0][1],'repeat':data[1][1],'stats':data[0][0]})
    require(data[0]==data[1],'нестабильное расхождение, см. shots.json')
    stats=data[0][0]
    ensure(not stats['shotDifferences'] and {k:int(v)for k,v in stats['ammo'].items()}==
           {'observe':15,'one':14,'six':9,'long':0},'урон или расход патронов, см. shots.json')
    if stats['differenceCounts']:
        return 'DIFF','В двух сериях совпали выстрелы и здоровье. Различаются '+', '.join(stats['differenceCounts']),'shots.json'
    return 'PASS','657 замеров на каждой из двух серий совпали','shots.json'

def paired(game, out):
    invoke(CONTROLS/'pairs.py',[game,V5/'research',out/'contexts'],out/'contexts.log')
    pairs=rows(out/'contexts/paired-results.tsv')
    expect={(story,key+'-'+kind) for story in ('AB','BA') for key in ('anchor','edge','natural','edge66','unlit') for kind in ('action','menu')}
    require(len(pairs)==20 and {(v['story'],v['case'])for v in pairs}==expect,'контексты зажигалки')
    ensure(all(r['status']=='MATCH' and r['item_kept']=='1' and r['start']=='True' for r in pairs),'сверка условий PlayStation')
    return 'Десять контрольных ситуаций в обеих историях, включая заправленную и пустую зажигалки','contexts/paired-results.tsv'

def items(game,out):
    d=out/'inventory'
    code=py(V5/'checks/run.py',[game,d],out/'inventory.log')
    require(code in (0,1) and (d/'summary.json').is_file(),read(out/'inventory.log')[-350:])
    old=json.loads(read(d/'summary.json'))['checks']
    ensure(all(a==b>0 for k,(a,b)in old.items() if k not in ('pickup','qa3-14')),'отличия вне карты и зажигалки')
    tests=rows(d/'interaction.tsv')
    maps=[r for r in tests if r['allowed']=='1' and r['id']=='164']
    require(len(tests)==180 and len(maps)==8 and {(v['room'],v['order'],v['phase'])for v in maps}==
            {(room,s,p)for room in ('106','121') for s in '01'for p in '01'},'неполный набор комнат')
    def item_ok(r):
        if r['allowed']=='0':
            return r['applied']==r['prompt']=='0'
        if not all(r[k]=='1' for k in ('pose','prompt','applied','persisted')):
            return False
        if r['id']=='164' or r['personal']=='1':
            return r['qty_delta']=='0' and r['applied_again']=='1'
        return (r['stored']=='1' and r['full_bag']==r['applied_again']=='0' and
                int(r['qty_delta'])==max(1,int(r['amount'])))
    ensure(all(item_ok(r)for r in tests),'получение предметов')
    controls=[r for r in rows(d/'qa3-14.tsv') if r['outcome']not in ('TRIGGER','MATCH')]
    ensure({(r['order'],r['case'],r['item'],r['path'],r['item_left']) for r in controls}==
           {(s,'overlap',k,'menu','1')for s in '01' for k in ('66','67')},'дополнительные отличия зажигалки')
    require((out/'contexts/paired-results.tsv').is_file(),'нужны обе истории по применению зажигалки')
    return '180 условий предметов. Восьми случаям карты разрешено повторное чтение. Отдельно сопоставлены 20 вариантов использования','inventory/interaction.tsv'

def recipes(game,out):
    d=out/'recipes'
    rc=py(V7/'items/pairs_test.py',[game,d],out/'table.log')
    require(rc in (0,1) and (d/'results.tsv').exists(),read(out/'table.log')[-300:])
    invoke(V7/'items/conditions.py',[d],out/'rules.log')
    q=json.loads(read(d/'preconditions.json'))
    require(q['total']==67901 and len(q['loaded_mine_thrower'])==12,'неполный набор')
    ensure(q['differences_with_preconditions']==0 and all(v['exact'] for v in q['loaded_mine_thrower']),'правила оружия')
    return '67 901 сочетание, включая дозарядку при пустом и непустом магазине','recipes/preconditions.json'

def lighter(game,out,raw,route):
    tag='use-'+route
    path=record(out/(tag+'.txt'),align(tape(ROUTES/(route+'.txt')),json.loads(read(out/'opening-AB.json'))['release']))
    d=raw/tag
    invoke(V7/'use_commands.py',[game,d,sha(game/cli(game)),path],out/(tag+'.log'))
    q=json.loads(read(d/'results.json'))
    dump(out/(tag+'.json'),q)
    require(q['build']==sha(game/cli(game))and q['routeSHA256']==sha(path) and len(q['checks'])==15,'контрольные пары')
    ensure(all(q['checks'].values()),'действие и зажигалка')
    return 'Осмотр, попытка снаружи, применение через меню и проход, 15 условий',tag+'.json'

def run(game,out):
    result={}
    with tempfile.TemporaryDirectory() as td:
        raw=Path(td)
        try:
            result[1]=gun(game,out,raw)
        except Exception as err:
            import traceback
            (out/'gun-error.txt').write_text(traceback.format_exc(),encoding='utf8')
            result[1]=('DIFF' if isinstance(err,Difference) else 'BLOCKED',str(err)[:300],'gun-error.txt')
        collect(out,3,lambda:paired(game,out),result)
        collect(out,2,lambda:items(game,out),result)
        collect(out,4,lambda:recipes(game,out),result)
        for k,r in [(10,'chapter'),(11,'detour')]:
            collect(out,k,lambda:lighter(game,out,raw,r),result)
    return result
