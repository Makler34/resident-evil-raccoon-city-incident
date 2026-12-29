"""Run one frozen edition. Do not write to the installation or reuse its saves."""
from runtime import *
import importlib, traceback, time, argparse
from concurrent.futures import ThreadPoolExecutor

GROUPS={
    'routes':(5,6,7,8,9,12,13,14,15,16,21,26,27,32,33),
    'equipment':(1,2,3,4,10,11),
    'branches':(17,22,23,24,25),
    'chapter':(18,19),
    'visual':(20,28,29,30,31),
}

def plan():
    groups=rows(HERE/'groups.tsv')
    old={r['test'] for r in rows(SEED/'review68.tsv') if r['analysis'] not in ('PASS','LATER')}
    require(sorted(n for g in GROUPS.values() for n in g)==list(range(1,34)), 'ID')
    require([int(r['id']) for r in groups]==list(range(1,34)) and {r['archive']for r in groups}==old,'покрытие 33')
    return groups

def implementation():
    return {f.name:sha(f) for f in sorted(HERE.iterdir())if f.suffix in ('.py','.tsv','.txt')}

def check(game,files):
    require(set(programs(game))==set(files).intersection((MENU,LEGACY)), 'программы не совпадают с описью')
    for k,h in files.items():
        src=(game/k).resolve(strict=True)
        require(src.is_relative_to(game) and 'saves' not in src.parts and src.is_file() and sha(src)==h,k)

def copy(game,dst,files):
    dst.mkdir()
    for k in files:
        dest=dst/k
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(game/k,dest)
    check(dst,files)

def routes(game,out):
    import paths,travel
    result={}
    with tempfile.TemporaryDirectory() as name:
        raw=Path(name)/'replays'
        try:
            paths.baseline(game,out,raw)
        except Exception:
            (out/'setup.txt').write_text(traceback.format_exc(),encoding='utf8')
        for key,label in [(5,'detour'),(6,'chapter')]:
            collect(out,key,lambda:paths.route(raw,out,label),result)
        for key,label in [(8,'chapter'),(9,'detour')]:
            collect(out,key,lambda:journey(raw,out,label),result)
        for key,label in [(21,'chapter'),(27,'detour')]:
            collect(out,key,lambda:paths.release_check(raw,out,label),result)
        collect(out,32,lambda:paths.supplement(game,raw,out),result)
        collect(out,26,lambda:paths.map_test(game,raw,out),result)
        collect(out,7,lambda:paths.music(game,out,raw),result)
        collect(out,14,lambda:travel.grips(game,out,raw),result)
        def run_one(f):
            released={s:json.loads(read(out/('opening-'+s+'.json')))['release']for s in ('AB','BA')}
            return f(game,out,released)
        for n,f in [(15,travel.yard),(13,travel.locks),(16,travel.slopes),(12,travel.vertical)]:
            collect(out,n,lambda:run_one(f),result)
        collect(out,33,lambda:travel.grades(out,raw),result)
    return result

def journey(raw,out,label):
    import paths
    evidence=[]
    for s in ('AB','BA'):
        t=paths.single(raw,label,s)
        a=event(t,'enter-108','108')
        lit=event(t,'rope-lit','108',a,2000)
        free=event(t,'rope-control','108',lit,160)
        passed=event(t,'enter-109','109',free,800)
        end=event(t,'enter-200','200',passed,5200)
        ensure(t[lit]['cut']=='6' and free-lit==101 and t[-1]['room']=='200'
               and int(t[-1]['hp'])>0 and t[-1]['page']=='0','основная ветка')
        evidence.append((s,a,lit,free,passed,end,t[-1]['hp']))
    file=label+'-journey.tsv'
    table(out/file,'story arrived lit control passage hall hp',evidence)
    return 'Непрерывный путь, баррикада и проход до холла, обе истории',file

def worker(key,game,out):
    mod=importlib.import_module(key) if key!='routes' else None
    local=out/'scratch'
    local.mkdir()
    os.environ['TMP']=os.environ['TEMP']=tempfile.tempdir=str(local)
    report=out/'proof'
    report.mkdir()
    with tempfile.TemporaryDirectory(dir=local) as td:
        root=Path(td)/'game'
        files=json.loads(read(out.parent/'run.json'))['files']
        copy(game,root,files)
        if key=='chapter':
            result=mod.run(root,report,files)
        else:
            result=routes(root,report) if not mod else mod.run(root,report)
        check(root,files)
    require(set(result)==set(GROUPS[key]),'группы '+key)
    for n,(status,note,file)in result.items():
        item=(report/file).resolve(strict=True)
        require(item.is_relative_to(report)and item.is_file()and item.stat().st_size>0 and
                status in ('PASS','DIFF','BLOCKED') and bool(note),str(n))
    dump(out/'decisions.json',result)

def execute(key,game,out):
    d=out/key
    d.mkdir()
    start=time.monotonic()
    try:
        code=py(Path(__file__).resolve(),['--worker',key,game,d],d/'log.txt',timeout=3000)
        require(not code,'ошибка запуска '+key)
        result={int(k):(status,note,key+'/proof/'+file) for k,(status,note,file)
                in json.loads(read(d/'decisions.json')).items()}
    except Exception as exc:
        (d/'block.txt').write_text(traceback.format_exc(),encoding='utf8')
        result={n:('BLOCKED',str(exc),key+'/block.txt') for n in GROUPS[key]}
    print(key,{k:r[0]for k,r in result.items()},round(time.monotonic()-start,1),flush=True)
    return result

def combine(groups,reports):
    require(set(reports)==set(range(1,34)),'пропущены группы')
    for key,parents in [(2,[3,26]),(24,[8,9,32]),(33,[12,16,8])]:
        pending=[str(j) for j in parents if reports[j][0]!='PASS']
        tag,note,path=reports[key]
        if pending and tag=='PASS':
            reports[key]='BLOCKED','Нужен результат '+','.join(pending)+' · '+note,path
    return [[g['id'],g['archive'],g['name'],*reports[int(g['id'])]] for g in groups]

def main(argv=None):
    if not __debug__:
        raise RuntimeError('Запустить без -O')
    parser=argparse.ArgumentParser(description='Событийная проверка главы')
    parser.add_argument('game',type=Path)
    parser.add_argument('out',type=Path)
    parser.add_argument('--manifest',type=Path)
    parser.add_argument('--jobs',type=int,choices=(1,2,3),default=2)
    a=parser.parse_args(argv)
    groups=plan()
    game=a.game.resolve(strict=True)
    out=a.out.resolve()
    require(not out.is_relative_to(game) and not game.is_relative_to(out) and not out.exists(),'нужна новая отдельная папка')
    a.manifest = a.manifest or manifest_for(game)
    files=json.loads(read(a.manifest))['files']
    require(all('saves' not in [v.lower()for v in Path(n).parts] and
        not Path(n).is_absolute() and '..' not in Path(n).parts and not Path(n).drive for n in files),'опись')
    check(game,files)
    require(all((HERE/(k+'.py')).exists() for k in GROUPS if k!='routes'),'неполный комплект сценариев')
    out.mkdir(parents=True)
    require(shutil.disk_usage(out).free>14*(1024**3),'свободное место')
    code=implementation()
    dump(out/'run.json',dict(game=str(game),files=files,manifest=sha(a.manifest),modules=code,groups=GROUPS))
    results={}
    with ThreadPoolExecutor(max_workers=a.jobs)as pool:
        for report in pool.map(lambda key:execute(key,game,out),GROUPS):
            require(not set(results).intersection(report),'дубликат')
            results.update(report)
    check(game,files)
    require(code==implementation(),'изменились проверки')
    summary=combine(groups,results)
    table(out/'results.tsv','id archive title status finding evidence sha256',
          (row+[sha(out/row[-1])] for row in summary))
    print({status:sum(r[3]==status for r in summary)for status in ('PASS','DIFF','BLOCKED')})
    return 2 if any(r[3]=='BLOCKED' for r in summary) else int(any(r[3]=='DIFF' for r in summary))

if __name__=='__main__':
    if len(sys.argv)>1 and sys.argv[1]=='--worker':
        worker(sys.argv[2],Path(sys.argv[3]),Path(sys.argv[4]))
    else:
        sys.exit(main())
