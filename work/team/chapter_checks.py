"""Run checks separately so a failure in one route cannot hide a different defect."""
from pathlib import Path
import concurrent.futures as cf
import subprocess as sp
import sys, csv, hashlib, json
from encounters import report

def run(game,research,out):
    out.mkdir(parents=True,exist_ok=False)
    tests=game/'tests'
    scripts=['v3/windows.py','v3/around/machines.py','v3/blast/machines.py','v3/around/battle.py',
             'v3/save_music.py','v3/cropped_mask.py','chapter.py','uptown.py']
    meta={k:hashlib.file_digest((game/k).open('rb'),'sha256').hexdigest() for k in ('City.exe','Raccoon City.exe')}
    (out/'executables.json').write_text(json.dumps(meta,indent=2),encoding='utf8')
    si=sp.STARTUPINFO()
    si.dwFlags|=sp.STARTF_USESHOWWINDOW
    si.wShowWindow=0
    def execute(name):
        label=name.removesuffix('.py').replace('/','-')
        cmd=[sys.executable,'-B',tests/name]
        if name.startswith('v3/'):cmd.append(game)
        cmd.append(out/label)
        print('Running',name,flush=True)
        with (out/(label+'.txt')).open('wb') as log:
            try:code=sp.run(cmd,cwd=game,stdout=log,stderr=sp.STDOUT,timeout=1400,startupinfo=si).returncode
            except sp.TimeoutExpired:code=124
        print(name,code,flush=True)
        return name,code
    with cf.ThreadPoolExecutor(max_workers=4) as pool:
        results=list(pool.map(execute,scripts))
    # Re-run the visual regressions even when an archival route fails.
    # This adds new evidence and leaves the original tests and criteria intact.
    v4=Path(__file__).resolve().parent/'runs/jill-b10/v4'
    def extra(label,script,*args):
        with (out/(label+'.txt')).open('wb')as log:
            try:code=sp.run([sys.executable,'-B','-X','utf8',v4/script,*args],cwd=game,stdout=log,stderr=sp.STDOUT,timeout=1400,startupinfo=si).returncode
            except sp.TimeoutExpired:code=124
        print(label,code,flush=True)
        return label,code
    with cf.ThreadPoolExecutor(max_workers=2)as pool:
        movement=pool.submit(extra,'v4-movement','dev/movement.py',game,out/'v4-movement')
        visuals=pool.submit(extra,'v4-effects','gpu/branches/verify_windows.py',game,out/'v4-effects')
        results.extend([movement.result(),visuals.result()])
    results.append(extra('v4-car-hold','gpu/branches/car_hold.py',out/'v4-effects'))
    results.append(extra('v4-car-return','gpu/branches/car_return.py',out/'v4-effects'))

    # Keep historical entries even when their route ends before R108.
    results.append(extra('v5-conditions',v4.parent/'v5/checks/run.py',game,out/'v5-conditions'))

    v5=v4.parent/'v5'
    # Keep the native input runs independent of synthetic positions.
    with cf.ThreadPoolExecutor(max_workers=2)as pool:
        paired=pool.submit(extra,'v5-ps1-pairs',v5/'checks/pairs.py',game,v5/'research',out/'v5-ps1-pairs')
        shooting=pool.submit(extra,'v5-gun',v5/'qa/gun_live.py','run',game,out/'v5-gun',meta['City.exe'])
        results.extend([paired.result(),shooting.result()])
    results.append(extra('v5-journeys',v5/'checks/journeys.py',game,out/'v5-journeys'))
    results.append(extra('v5-use',v5/'qa/live.py',game,out/'v5-use',meta['City.exe'],tests/'rc03/chapter.txt'))
    # These are additional runs. Older inputs and verdicts are still required.
    results.append(extra('v5-release',v5/'checks/exits.py',out))
    with cf.ThreadPoolExecutor(max_workers=2)as pool:
        entry=pool.submit(extra,'v5-foreground',v5/'checks/foreground.py',game,out/'v5-foreground')
        courtyard=pool.submit(extra,'v5-a07',v5/'checks/a07.py',game,out/'v5-a07')
        results.extend([entry.result(),courtyard.result()])
    results.append(extra('v5-detour',v5/'checks/journeys.py',game,out/'v5-detour',tests/'rc03/detour.txt'))
    results.append(extra('v5-effects',v5/'checks/effects.py',game,out/'v5-effects'))
    extra_logs=[q for q in sorted(out.glob('v5-*/**/encounters.tsv')) if q.stat().st_size>200]
    new_actors=report(game/'data',research,extra_logs,out/'v5-encounter-review.tsv')
    results.append(('v5-encounters',new_actors if extra_logs else 1))

    logs=sorted(k for k in out.glob('v3-*/**/encounters.tsv') if k.stat().st_size>200)
    (out/'encounter-logs.txt').write_text(''.join(f'{i+1}\t{p.relative_to(out).as_posix()}\n' for i,p in enumerate(logs)),encoding='utf8')
    code=report(game/'data',research,logs,out/'encounter-review.tsv')
    if not logs:code=1
    results.append(('encounters.py',code))
    # Real inputs from the start. Keep the original route failures in the verdict.
    with cf.ThreadPoolExecutor(max_workers=2) as pool:
        pickups=pool.submit(extra,'v5-supplement',v5/'checks/supplement.py',game,out,out/'v5-supplement')
        returns=pool.submit(extra,'v5-returns',v5/'checks/doors.py',game,out,out/'v5-returns')
        results.extend([pickups.result(),returns.result()])
    # Owner's RC04 checks supplement all earlier verdicts, including red routes.
    v6=v4.parent/'v6/curator'
    with cf.ThreadPoolExecutor(max_workers=2)as pool:
        jobs=[pool.submit(extra,'v6-'+k,v6/(k+'.py'),game,out/('v6-'+k)) for k in
              ('extensions','vertical','choices','map_save','lock_routes','contacts','first_play')]
        results.extend(job.result()for job in jobs)
    # Re-run the unmodified action vs lighter and end-of-scene tests on new inputs too.
    results.append(extra('v6-use',v5/'qa/live.py',game,out/'v6-use',meta['City.exe'],v6/'inputs/chapter.txt'))
    results.append(extra('v6-release',v5/'checks/exits.py',out/'v6-extensions'))
    # Cover all mapped staircases and ramps of this chapter in both directions.
    results.append(extra('v6-incline',v6/'incline.py',game,out/'v6-incline'))
    results.append(extra('v6-grades',v6/'grades.py',v6.parents[4]/'climbs/places.tsv',out,out/'v6-incline',out/'v6-grades'))
    # RC05 keeps all past verdicts. Additional inputs use the real command menu.
    v7=v4.parent/'v7/curator'
    results.append(extra('v7-order',game/'tools/room_order.py','--check'))
    results.append(extra('v7-pairs-raw',v7/'items/pairs_test.py',game,out/'v7-pairs'))
    results.append(extra('v7-pairs-conditions',v7/'items/conditions.py',out/'v7-pairs'))
    results.append(extra('v7-cards',v7/'selection.py',game,out/'v7-cards'))
    with cf.ThreadPoolExecutor(max_workers=4)as pool:
        jobs=[]
        for order in ('AB','BA'):
            for key in ('visits','locked','lit','unlit','battle','wall','crowd'):
                tag='v7-'+key+'-'+order
                jobs.append(pool.submit(extra,tag,v7/'replay.py',game,out/tag,key,order))
        results.extend(job.result()for job in jobs)
    results.append(extra('v7-use',v7/'use_commands.py',game,out/'v7-use',meta['City.exe'],v7/'inputs/chapter.txt'))
    for key in ('chapter','detour','map-chapter'):
        tag='v7-'+key
        results.append(extra(tag,v5/'checks/journeys.py',game,out/tag,v7/'inputs'/(key+'.txt')))
    # Re-run the same tests with the original travel and attack inputs
    # plus the new item command presses. Archive results remain independent.
    controls=v7/'controls'
    with cf.ThreadPoolExecutor(max_workers=5)as pool:
        jobs=[]
        for key in ('vertical','lock_routes','contacts','save_music','pairs','first_play','incline'):
            tag='v7-ps1-pairs' if key=='pairs' else 'v7-'+key
            args=[game,out/tag]
            if key=='pairs':args.insert(1,v5/'research')
            jobs.append(pool.submit(extra,tag,controls/(key+'.py'),*args))
        results.extend(job.result()for job in jobs)
    results.append(extra('v7-grades',controls/'grades.py',v7.parents[4]/'climbs/places.tsv',out,out/'v7-incline',out/'v7-grades'))
    logs6=[p for p in sorted(out.glob('v6-*/**/encounters.tsv')) if p.stat().st_size>200]
    new_actors6=report(game/'data',research,logs6,out/'v6-encounter-review.tsv')
    results.append(('v6-encounters',new_actors6 if logs6 else 1))
    with (out/'results.tsv').open('w',encoding='utf8',newline='') as f:
        csv.writer(f,delimiter='\t',lineterminator='\n').writerows([('test','exit_code'),*results])
    from chapter_regressions import inspect
    team=Path(__file__).resolve().parent
    regressions=inspect(out,team.parent/'demo-history',team/'runs/jill-b10/round-02/proof/regression.tsv')
    return int(regressions or any(n for _,n in results))

if __name__=='__main__':
    if len(sys.argv)>1 and sys.argv[1]=='--events':
        sys.path.insert(0,str(Path(__file__).resolve().parent/'chapter_events'))
        from runner import main
        raise SystemExit(main(sys.argv[2:]))
    if len(sys.argv)!=4:raise SystemExit('chapter_checks.py Game work/team/runs/jill-b10/v3/research NEW_OUTPUT')
    raise SystemExit(run(*(Path(s).resolve() for s in sys.argv[1:])))
