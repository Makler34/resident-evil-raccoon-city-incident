"""Event-relative replay against the shipped executable. No game state is written by the driver."""
from pathlib import Path
import csv, hashlib, itertools, json, os, shutil, subprocess as sp, sys, tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
RUNS = ROOT / 'work/team/runs'
JILL = RUNS / 'jill-b10'
EVENTS = RUNS / 'cerberus/events'
SEED = RUNS / 'cerberus/night/curator/night5'
ROUTES = SEED / 'extra/inputs'
V5 = JILL / 'v5'
V6 = JILL / 'v6/curator'
V7 = JILL / 'v7/curator'
CONTROLS = V7 / 'controls'
WORK = ROOT / '.local/jill-b10-builds/cerberus/event-runs'
HIDDEN = getattr(sp, 'CREATE_NO_WINDOW', 0)

def read(f):
    return f.read_text(encoding='utf-8-sig')

def sha(f):
    with f.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()

def dump(f, data):
    f.write_text(json.dumps(data, ensure_ascii=False, indent=2)+'\n', encoding='utf8')

def rows(path):
    with path.open(encoding='utf-8-sig', newline='') as f:
        return list(csv.DictReader(f, delimiter='\t'))

def table(path, fields, data):
    with path.open('w', encoding='utf8', newline='') as f:
        w = csv.writer(f, delimiter='\t', lineterminator='\n')
        w.writerow(fields.split())
        w.writerows(data)

def tape(f):
    seq = []
    for line in read(f).splitlines():
        if line.strip() and not line.lstrip().startswith('#'):
            n, key, *_ = line.split()
            seq.extend([key] * int(n))
    return seq

def record(f, seq, marks=None):
    marks = marks or {}
    start = 0
    with f.open('x', encoding='ascii') as fp:
        for i, key in enumerate(seq, 1):
            if i in marks or i == len(seq) or seq[i] != key:
                print(i - start, key, *([marks[i]] if i in marks else []), file=fp)
                start = i
    return f

def py(script, args, log, timeout=900):
    with log.open('wb') as stream:
        return sp.run([sys.executable,'-B','-X','utf8',script,*map(str,args)],
                      cwd=ROOT, timeout=timeout, creationflags=HIDDEN,
                      stdout=stream, stderr=sp.STDOUT).returncode

def invoke(script, args, log, timeout=900):
    code = py(script, args, log, timeout)
    if code:
        raise Blocked(f'{script.name} ({code}) {read(log)[-400:]}')

class Blocked(RuntimeError):
    """Missing prerequisite, distinct from a reached action with an unexpected result."""

class Difference(AssertionError):
    """Observation requiring review against a control run."""

def ensure(ok, explanation):
    if not ok:
        raise Difference(explanation)

def require(ok, explanation):
    if not ok:
        raise Blocked(explanation)

def locate(t, label, test, start=0, limit=24000):
    """Return first matching state in a bounded window. Do not silently skip a timeout."""
    end = min(len(t), start + limit + 1)
    for i in range(start, end):
        if test(t[i]):
            return i
    at = {k:t[end-1].get(k) for k in ('tick','room','event','page','hp')} if end else {}
    raise Blocked(f'{label} [{start},{end}): {at}')

def event(t, value, room=None, start=0, limit=24000):
    return locate(t, value, lambda r:r['event']==value and (room is None or r['room']==room),start,limit)

def target(t, room, name, start=0, limit=24000):
    return locate(t, name, lambda r:r['room']==room and r['scene']=='0' and r['page']=='0'
                  and int(r['hp'])>0 and name in r['target'].split(','),start,limit)

def transition(t, label, test, start=1, limit=24000):
    for i in range(max(start,1), min(len(t), start + limit + 1)):
        if test(t[i-1], t[i]):
            return i
    raise Blocked(f'{label} [{start}, {start+limit}]')

def released(t):
    return transition(t, 'выход из вступления', lambda a,b:
                      a['scene']!='0' and b['scene']=='0' and b['room']=='10D' and b['page']=='0', limit=850)

def prefix(t, other, at):
    require(len(t)>at and len(other)>at, 'короткая запись')
    for i in range(at+1):
        if t[i]!=other[i]:
            raise Blocked(f'разошлись условия до команды, шаг {i}')

def align(seq, release):
    """Keep the original one-step neutral input after release, change only opening wait."""
    first = next((i for i,k in enumerate(seq) if k!='-'), None)
    require(first is not None and 400 < first < 850, 'нет исходного вступления')
    return ['-'] * (release+1) + seq[first:]

MENU = 'Raccoon City.exe'
LEGACY = 'City.exe'

def cli(game):
    return LEGACY if (game/LEGACY).is_file() else MENU

def programs(game):
    return (LEGACY, MENU) if cli(game)==LEGACY else (MENU,)

def manifest_for(game):
    return SEED/'package.json' if cli(game)==LEGACY else EVENTS.parent/'unified/package.json'

def fresh(game, dst):
    dst.mkdir()
    for folder in ('data','codecs'):
        shutil.copytree(game/folder, dst/folder)
    for name in programs(game):
        shutil.copyfile(game/name, dst/name)
        require(sha(game/name)==sha(dst/name), name)
    return dst

def play(app, folder, story, file, slot=None):
    args = ['--load', story, str(slot)] if slot else ['--new', story, '--intro']
    sp.run([app/cli(app),*args,'--input',file,'--out',folder],cwd=app,creationflags=HIDDEN,
           check=True,timeout=240)
    t = rows(folder/'trace.tsv')
    require(t and all(int(row['tick'])==i for i,row in enumerate(t)), 'нарушен порядок шагов')
    return t

def trial(game, story, path, slot=None, source=None):
    with tempfile.TemporaryDirectory() as name:
        tmp=Path(name)
        app=fresh(game,tmp/'run')
        if slot:
            loc=app/'saves'/story
            loc.mkdir(parents=True)
            shutil.copyfile(source,loc/f'{slot:02}.sav')
        return play(app,tmp/'raw',story,path,slot)

def opening(game, out, story):
    path = record(out/('intro-'+story+'.txt'), ['-'] * 855)
    t = trial(game,story,path)
    i = released(t)
    dump(out/('opening-'+story+'.json'), {'release':i,'first_input':i+1, 'state':t[i]})
    return i

def after_state(game, story, pilot, seq, index, actions, out):
    """Replay only the observed prefix, then take the branch. Reject a changed starting state."""
    require(0<=index<=len(seq) and index<len(pilot), 'нет точки ветвления')
    branch = seq[:index]+list(actions)
    result = trial(game, story, record(out,branch))
    prefix(pilot,result,index)
    return result

def collect(out, key, tests, result):
    """Each independent action retains its own exception and proof."""
    import traceback
    try:
        msg, file = tests()
        require((out/file).is_file() and (out/file).stat().st_size>0, 'нет доказательства')
        result[key] = ('PASS', msg, file)
    except Exception as exc:
        f=out/f'issue-{key}.txt'
        f.write_text(traceback.format_exc(),encoding='utf8')
        result[key]=('DIFF' if isinstance(exc,Difference) else 'BLOCKED',str(exc)[:390],f.name)
