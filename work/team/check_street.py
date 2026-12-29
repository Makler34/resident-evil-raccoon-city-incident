"""Separate R103 story regression. A visual review of the ending remains necessary."""
from pathlib import Path
import argparse
import json
import sys
import tempfile

sys.path.insert(0,str(Path(__file__).resolve().parent/'chapter_events'))
import runner
import runtime as rt

APPROACH = rt.EVENTS/'qa/run1/visual/proof/door.txt'
ORIGINAL = rt.JILL/'v3/research/car-actors.tsv'


def reference():
    # SLUS-00923 Jill Hard. Cut off the second visit before the car door opens.
    rows = [r for r in rt.rows(ORIGINAL) if r['slot']=='0' and r['id']=='28'
            and 52538 <= int(r['tick']) <= 52958]
    rt.require(rows and len(rows)==211 and all(int(r['tick'])==52538+2*i for i,r in enumerate(rows)),
               'нет непрерывной записи 1C')
    rt.require((rows[0]['x'],rows[0]['z'])==('3200','19194') and rows[75]['move']=='1'
               and rows[75]['key']=='16974076', 'неверный фрагмент PS1')
    return rows


def observed(row):
    # The cast table can retain the final pose even when state 9 has hidden the actor.
    state = next((x.split(':') for x in row['actor_state'].split(',') if x.startswith('0:')),None)
    pose = next((x for x in row['cast'].split(',') if x.startswith('0:')), '-')
    rt.require(row['room']=='103', 'смена комнаты до конца наблюдения')
    if not state:
        return 'absent','','',pose
    return state[1],state[2],state[3],pose


def compare(seq,ref):
    rt.require(len(seq)>=101 and seq[0]['event']=='alley-ambush','недостаточно наблюдений')
    data=[observed(r) for r in seq]
    def delta(j):
        return max(abs(int(ref[j][k])-int(ref[0][k])) for k in ('x','z'))
    onset=next(i for i in range(len(ref)) if delta(i)>0)
    run=next(i for i,r in enumerate(ref) if r['key']=='16974076' and r['move']=='1')
    emitted=[(i,x,z) for i,(state,x,z,_) in enumerate(data) if state not in ('9','absent')]
    rt.ensure(emitted and emitted[0][0]==0,'нет женщины при начале сцены')
    _,x0,z0=emitted[0]
    moved=next((i for i,x,z in emitted if (x,z)!=(x0,z0)),None)
    hidden=next((i for i,r in enumerate(data) if r[0] in ('9','absent')),None)
    turn=next((i for i,(_,_,_,p) in enumerate(data) if p.startswith('0:4:16974076:1:')),None)
    return dict(reference_first_step=onset, reference_run=run, first_step=moved, run=turn,
                first_hidden=hidden, positions=len({(x,z) for _,x,z in emitted}),
                camera_at_hide=[seq[i]['cut'] for i in (hidden-1,hidden)] if hidden else None,
                matches_motion=moved is not None and turn is not None and
                  (hidden is None or max(moved,turn)<hidden))


def one(game,out,story,ref,approach):
    release=rt.opening(game,out,story)
    path=rt.align(rt.tape(approach),release)
    pilot=rt.trial(game,story,rt.record(out/f'{story}-control.txt',path))
    door=rt.event(pilot,'door-532','105')
    entered=rt.event(pilot,'enter-103','103',door,300)
    at=rt.event(pilot,'alley-ambush','103',entered,600)
    # Only the steering after the cue differs from the control.
    branch=['W+SHIFT+D']*15+['W+SHIFT']*90+['-']*10
    seq=rt.record(out/f'{story}-near.txt',path[:at]+branch)
    with tempfile.TemporaryDirectory() as name:
        tmp=Path(name)
        t=rt.play(rt.fresh(game,tmp/'run'),tmp/'log',story,seq)
        rt.prefix(pilot,t,at)
        rt.require(any(r['id']=='R103.2740' and r['slot']=='0' and r['type']=='28'
                       and int(r['tick'])==entered for r in rt.rows(tmp/'log/encounters.tsv')),
                   'не установлен участник сцены')
    rt.require(len(t)==at+len(branch)+1 and any(r['cut']=='7' for r in t[at:]),'не дошли до машины')
    window=t[at:]
    rt.table(out/f'{story}.tsv','tick cut jill_x jill_z state x z pose',
             ((r['tick'],r['cut'],r['x'],r['z'],*observed(r)) for r in window))
    result=dict(story=story,event=at,sequence=rt.sha(seq),**compare(window,ref))
    rt.dump(out/f'{story}.json',result)
    rt.ensure(result['matches_motion'],'не воспроизведены перемещение и переход к бегу')
    return 'Движение обнаружено. Требуется просмотр выхода из кадра и продолжения в переулке.',f'{story}.json'


def main():
    parser=argparse.ArgumentParser(description='Женщина на Торговой улице. Отдельная проверка движения')
    parser.add_argument('game',type=Path)
    parser.add_argument('out',type=Path)
    parser.add_argument('--manifest',type=Path)
    a=parser.parse_args()
    game,out=a.game.resolve(strict=True),a.out.resolve()
    rt.require(not out.exists() and not out.is_relative_to(game) and not game.is_relative_to(out),'нужна новая папка')
    a.manifest=a.manifest or rt.manifest_for(game)
    files=json.loads(rt.read(a.manifest))['files']
    runner.check(game,files)
    ref=reference()
    approach=APPROACH if rt.cli(game)==rt.LEGACY else rt.HERE/'street-approach.txt'
    out.mkdir(parents=True)
    results={}
    rt.dump(out/'inputs.json',{p.name:rt.sha(p) for p in (a.manifest,game/rt.cli(game),approach,ORIGINAL,Path(__file__))})
    with tempfile.TemporaryDirectory(dir=out) as name:
        previous=tempfile.tempdir
        try:
            tempfile.tempdir=name
            for s in ('AB','BA'):
                rt.collect(out,s,lambda:one(game,out,s,ref,approach),results)
        finally:
            tempfile.tempdir=previous
    runner.check(game,files)
    rt.dump(out/'result.json',results)
    print(results)
    return 2 if any(v[0]=='BLOCKED' for v in results.values()) else int(any(v[0]=='DIFF' for v in results.values()))


if __name__=='__main__':
    sys.exit(main())
