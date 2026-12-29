"""Groups 18–19. Run on a clean Windows game copy, using an isolated data tree.
Both routes keep the original sequence of rooms (without a stop in the storeroom).
The previous tests remain untouched. Only inputs, measurements and digests persist.
"""
import array
import csv
import hashlib
import itertools
import json
import math
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import wave
if __package__:
    from . import runtime as rt
else:
    import runtime as rt

ROOT = Path(__file__).resolve().parents[3]
NIGHT = ROOT / 'work/team/runs/cerberus/night/curator/night5'
REFERENCE = ROOT / 'work/team/runs/jill-b10/v2/dev/blast-original.json'
ROOMS = '10D 101 100 101 102 103 104 103 104 106 105 107 105 108 109 10A 110 200'.split()
LINES = [0,7,8,9,1,2,3,4,5,6,11,12,13,20,21,22,16,17,18,19]
STATE = 'room x y z yaw cut hp flags ribbons inventory theme slot locks seed town_map'.split()


class Missed(Exception):
    """The observation window was never reached."""


def sha(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def read(path):
    return path.read_text(encoding='utf-8-sig')


def table(path):
    with path.open(encoding='utf-8-sig', newline='') as f:
        return list(csv.DictReader(f, delimiter='\t'))


def expand(path):
    return [s[1] for l in read(path).splitlines() if (s := l.split()) and s[0][0] != '#'
            for _ in range(int(s[0]))]


def encode(keys):
    return ''.join(f'{sum(1 for _ in v)} {k}\n' for k,v in itertools.groupby(keys))


def locate(seq, label, predicate, start=0, limit=None):
    end = len(seq) if limit is None else min(len(seq), start+limit)
    for i in range(start, end):
        if predicate(seq[i]):
            return i
    raise Missed(f'{label} [{start}, {end})')


def event(rows, name, start=0, limit=None):
    return locate(rows, name, lambda f: f['event'] == name, start, limit)


def cosine(source, wavelet):
    energy = sum(x*x for x in source)*sum(x*x for x in wavelet)
    return sum(a*b for a,b in zip(source, wavelet))/math.sqrt(energy) if energy else 0.


def check_audio(app, folder, trace, blast, check, details):
    # The current game mixes ambience and effects underneath XA. Retain the old
    # equality test separately and check the actual onset against adjacent buffers.
    peaks = []
    with wave.open(str(folder/'mix.wav')) as wav:
        check('stereo 44100', (wav.getframerate(),wav.getnchannels(),wav.getsampwidth()) == (44100,2,2))
        for row in trace:
            cue = int(row['voice'])
            if cue < 0:
                continue
            t = (int(row['tick'])-1)*1470
            with wave.open(str(app/'data/voice'/f'{cue:02d}.wav')) as voice:
                a = array.array('h', voice.readframes(44100))
            wav.setpos(t-1470)
            b = array.array('h', wav.readframes(len(a)//2 + 2940))
            c = [cosine(a, b[j:j+len(a)]) for j in (0,2940,5880)]
            peaks.append({'line':cue, 'tick':int(row['tick']), 'old_exact':a==b[2940:2940+len(a)],
                          'offsets':[round(x,6) for x in c], 'peak':max(map(abs,b[2940:38940]),default=0)})
        if blast is not None:
            wav.setpos((blast-1)*1470)
            check('blast audio', any(wav.readframes(44100)))
    check('non-silent XA',len(peaks)==len(LINES) and all(t['peak'] for t in peaks))
    check('XA vs control offsets',all(t['offsets'][1] > max(0.8,t['offsets'][0],t['offsets'][2]) for t in peaks))
    details['dialogue'] = peaks


def path_sections(name, opening, unified=False):
    # Use two verified walks as a source of player controls. Cut ONLY at the
    # optional storeroom approach and resume at the Book Street door, as in v1.
    base = NIGHT/'extra'
    inputs = expand(base/'inputs'/(name+'.txt'))
    tape = table(base/name/'AB/events.tsv')
    approach = int(tape[event(tape,'door-142')]['tick'])-1
    book = int(tape[event(tape,'door-174')]['tick'])-1
    while approach and inputs[approach-1] in ('A','-'):
        approach -= 1
    begin = locate(inputs, 'start walking', lambda k:k!='-')
    if not begin < approach < book or inputs[book] != 'E':
        raise Missed('invalid input anchor')
    bridge = ['W+SHIFT+D']*4 + ['W+SHIFT']*18 + ['W+SHIFT+A']*4
    route = inputs[begin:approach]
    if unified:
        # The revised grab in the courtyard changes the controls for the bar.
        # Replace just that walk with the verified one from writer/hall-ab.
        # Both routes still take their own barrel or detour inputs from R108.
        start, end = (int(tape[event(tape,e)]['tick']) for e in ('enter-105','enter-108'))
        if not begin < start < end < approach:
            raise Missed('invalid courtyard anchors')
        route = inputs[begin:start] + expand(rt.HERE/'bar-approach.txt') + inputs[end:approach]
    return ['-']*opening + route + bridge, inputs[book:]


def check_story(app, folder, rows, blast, check, details):
    opening = rows[0]
    check('initial state',(opening['room'],opening['hp'],opening['scene'])==('10D','200','1'))
    it = [(k,len(list(v))) for k,v in itertools.groupby(f['room'] for f in rows)]
    details['rooms'] = it
    if [q for q,_ in it] != ROOMS:
        raise Missed('route stopped at '+it[-1][0])
    check('dialogue order',[int(f['voice']) for f in rows if f['voice']!='-1']==LINES)
    check('story scenes',set(range(1,11)) <= {int(f['scene']) for f in rows})
    check('single film',read(folder/'movies.tsv').count('INS01.mp4')==1)
    events = ['grab','break-free','climb','on-container','descend','take-115','take-129','save-1',
              'take-97','unlock-134','take-4','take-65','take-66','barricade','rope-lit',
              'rope-control','enter-109','dog-rush','door-174','enter-10A','scene-16-59328','enter-200','save-2']
    ticks = {}
    i = 0
    for e in events:
        i = ticks[e] = event(rows,e,i)
    details['events'] = ticks
    check('same-room damage and release',
          [r['event'] for r in rows if r['room']=='10D' and r['event'] in ('grab','damage-30','break-free','climb')]
          == ['grab','damage-30','damage-30','break-free','climb'])
    free = locate(rows,'opening exit',lambda r:r['scene']=='0',limit=1000)
    check('initial enemy', '3:80,' in rows[free]['enemies'])
    check('prepared lighter',sum(r['event']=='combine' for r in rows)>=2 and '67:1' in rows[-1]['inventory'].split(','))
    k = ticks['scene-16-59328']
    prev, now = rows[k-1], rows[k]
    check('escape',sum(r['event']=='scene-16-59328' for r in rows)==1 and
          (prev['room'],prev['page'],prev['cursor'])==('110','12','1') and
          '3.48' not in prev['flags'].split(',') and '3.48' in now['flags'].split(',')
          and int(now['keys'])&8192 and now['scene']=='10')
    check('control before door', 'door-174,' in rows[ticks['door-174']-1]['target'])
    check('one save per machine',[r['event'] for r in rows if r['event'].startswith('save-')]==['save-1','save-2'])
    for n,room in [(1,'100'),(2,'200')]:
        k = ticks['save-'+str(n)]
        check(f'one ribbon {n}', rows[k]['room']==room and int(rows[k-1]['ribbons'])==4-n and
              int(rows[k]['ribbons'])==3-n and rows[k]['slot']==str(n))
    k = ticks['enter-200']
    at, end = rows[k], rows[-1]
    check('hall entrance',[int(at[m]) for m in 'x y z yaw cut'.split()]==[-13695,-1800,-26187,3192,0])
    check('walk back to entrance',(end['x'],end['z'])!=(at['x'],at['z']) and int(end['hp'])>0 and
          end['page']=='0' and abs(int(end['x'])+13695)<700 and abs(int(end['z'])+26187)<700
          and end['y']=='-1800')
    h = [int(f['y']) for f in rows[k:]]
    check('two flights and floor',len(h)>500 and min(h)==-1800 and max(h)==0 and
          max(abs(a-b) for a,b in zip(h,h[1:]))<=180)
    shot = None
    if blast:
        shot = event(rows,'barrel-2',ticks['barricade'])
        check('single barrel',sum(f['event']=='barrel-2' for f in rows)==1 and shot<ticks['rope-lit'])
        a,b = (int(next(i[2:] for i in r['inventory'].split(',') if i.startswith('3:')))
               for r in rows[shot-1:shot+1])
        details['rounds']=[a,b]
        check('one round and remembered barrel',a-b==1 and '45.2' not in rows[shot-1]['flags'].split(',')
              and all('45.2' in f['flags'].split(',') for f in rows[shot:]))
        # RE3 Hard SLUS-00923. 53904 was a later state, not the detonation.
        ref = json.loads(read(REFERENCE))
        frames = []
        for tick in range(53892,53905,2):
            r = rows[shot+(tick-53894)//2]
            hp = {int(k):int(v) for k,v in (s.split(':') for s in r['enemies'].split(',') if s)}
            expected = {e['slot']:max(0,e['hp']) for e in ref[str(tick)]['actors']}
            frames.append([tick,int(r['tick']),hp,expected])
            check('PS1 blast '+str(tick),hp==expected)
        details['blast'] = frames
    else:
        d = min((int(r['x'])+5722)**2+(int(r['z'])+22539)**2 for r in rows if r['room']=='108')
        details['min_distance_squared']=d
        check('detour',d>=1080**2 and not any('45.2' in r['flags'].split(',') or r['event']=='barrel-2' for r in rows))
    check_audio(app,folder,rows,shot,check,details)
    return ticks

def run(game,out,files=None):
    game, out = Path(game).resolve(), Path(out).resolve()
    out.mkdir(parents=True,exist_ok=True)
    if any(out.iterdir()) or out.is_relative_to(game):
        raise ValueError('Use a new report directory outside the game')
    if files is None:
        files = json.loads(read(rt.manifest_for(game)))['files']
    runtime = {name for name in files if name.startswith(('data/', 'codecs/'))} | set(rt.programs(game))
    rt.require(runtime <= files.keys(), 'неполная опись исполняемых файлов')
    fixtures = game if (game/'tests/chapter.py').is_file() else ROOT.parent/'Cerberus 7'
    report = {'exe':sha(game/rt.cli(game)),'reference':sha(REFERENCE),'runs':{},'stages':{},
              'old':{'chapter':sha(fixtures/'tests/chapter.py'),'uptown':sha(fixtures/'tests/uptown.py')}}
    current = None
    blocked, failed = [], []

    unified = rt.cli(game)==rt.MENU

    def check(label, passed):
        passed = bool(passed)
        current['checks'][label] = passed
        if not passed:
            failed.append(stage+': '+label)

    def perform(label,fn):
        nonlocal stage,current
        stage = label
        current = report['stages'][stage] = {'checks':{}}
        try:
            return fn()
        except (Missed, OSError, subprocess.SubprocessError, wave.Error, IndexError, StopIteration, KeyError, ValueError) as e:
            current['blocked'] = str(e)
            blocked.append(stage+': '+str(e))
            return None

    with tempfile.TemporaryDirectory(prefix='c-',dir=out) as td:
        temp = Path(td)
        app = temp/'app'
        stage = ''
        for key,digest in files.items():
            if key not in runtime and not key.startswith('tests/'):
                continue
            src_root = game if key in runtime else fixtures
            src = src_root/key
            if not src.resolve().is_relative_to(src_root) or sha(src)!=digest:
                raise ValueError(key)
            if key in runtime:
                dest = app/key
                dest.parent.mkdir(parents=True,exist_ok=True)
                shutil.copyfile(src,dest)
                if sha(dest)!=digest:
                    raise ValueError('Copy '+key)

        def launch(name,args,keys=None,expected=0,menu=False):
            folder = temp/name
            folder.mkdir()
            exe = app/(rt.MENU if menu else rt.cli(app))
            data = report['runs'][name] = {'args':args}
            opts = args.split()
            if keys is not None:
                tape = out/(name+'.txt')
                tape.write_text(keys if isinstance(keys,str) else encode(keys),encoding='ascii')
                data['input']=sha(tape)
                opts.extend(['--input',str(tape)])
            if not menu:
                opts.extend(['--out',str(folder)])
            proc = subprocess.run([exe,*opts],cwd=folder,timeout=240,creationflags=subprocess.CREATE_NO_WINDOW,
                                  capture_output=True)
            data['exit']=proc.returncode
            if proc.returncode!=expected:
                raise Missed(f'{name} exit {proc.returncode}, expected {expected}')
            if menu:
                data['menu']=read(folder/'launcher.log').splitlines()
                return '\n'.join(data['menu'])
            if expected or keys is None:
                return None
            trace = table(folder/'trace.tsv')
            data.update(trace=sha(folder/'trace.tsv'), ticks=len(trace)-1,
                        images={p.name:sha(p) for p in folder.glob('*.bmp')})
            return trace

        def park(name):
            # The disposable app can only contain saves from this invocation.
            src = app/'saves'
            if src.is_dir():
                dest=temp/('old-'+name)
                if not src.resolve().is_relative_to(temp) or not dest.resolve().is_relative_to(temp):
                    raise ValueError('scratch path')
                src.rename(dest)

        def intro():
            check('empty menu','menu 2 items 1' in launch('menu-empty','--check',menu=True))
            launch('engine','--test')
            launch('window','--smoke')
            check('smoke',(temp/'window/window.bmp').stat().st_size>10000)

        perform('boot',intro)

        def play_gate():
            probe=launch('opening','--new AB --intro',['-']*800)
            start=locate(probe,'release',lambda f:f['room']=='10D' and f['scene']=='0' and f['mode']=='0')
            current['release']=start
            return start

        opening = perform('release',play_gate)

        def path_gate():
            if opening is None:
                raise Missed('intro')
            head,_=path_sections('chapter',opening,unified)
            rows=launch('book-probe','--new AB --intro',head+['-']*165)
            # Locate the actual change of target, hit, then recovery at the door.
            k=locate(rows,'Book Street door',lambda r:'door-174,' in r['target'],len(head)-10,60)
            hit=event(rows,'damage-22',k,100)
            # The rest of the recorded walk uses Jill's injured running speed.
            # With fewer grabs at the bar she can still be healthy after one hit.
            # Wait for the next real hit at the door, never edit HP or position.
            if unified and int(rows[hit]['hp'])>100:
                current['first_hit']=hit
                hit=event(rows,'damage-22',hit+1,60)
                if not 0 < int(rows[hit]['hp']) <= 100:
                    raise Missed('injured approach to Book Street door')
            ready=locate(rows,'door after hit',lambda r:r['room']=='109' and
                         'door-174,' in r['target'] and r['pose'].startswith('0:3:2:'),hit+1,60)
            current['timing']=[k,hit,ready]
            check('door confirmed after recovery', 'door-174,' in rows[ready+14]['target'])
            return ready+14-len(head)

        delay = perform('book',path_gate)
        park('probe')
        stair_input = None

        def story(name,order):
            nonlocal stair_input
            if opening is None or delay is None:
                raise Missed('no approach')
            head,tail=path_sections(name,opening,unified)
            keys=head+['-']*delay+tail
            slot=app/'saves'/order
            check('separate start',not (slot/'01.sav').exists() and not (slot/'02.sav').exists())
            r=launch(stage,'--new '+order+' --intro',keys)
            if len(r)!=len(keys)+1:
                raise Missed('input truncated')
            ticks=check_story(app,temp/stage,r,name=='chapter',check,current)
            if stair_input is None:
                ret=event(r,'enter-101',ticks['save-1'])
                turn=locate(r,'middle of upper flight',lambda q:q['room']=='101' and
                            int(q['y'])>=-5400 and q['clip']=='17',ret,300)
                stair_input=keys[:turn]+['-']*2+['F']+['-']*25+['W']*85
            for n in (1,2):
                at=ticks['save-'+str(n)]
                saved=slot/f'{n:02d}.sav'
                stamp=sha(saved)
                inp=keys[at:] if n==2 else ['-']*3
                replay=launch(stage+'-load'+str(n),'--load '+order+' '+str(n),inp)
                count=len(replay) if n==2 else 1
                check('restore '+str(n),len(replay)==len(inp)+1 and sha(saved)==stamp and
                      all(x[k]==y[k] for x,y in zip(r[at:at+count],replay) for k in STATE))
                current['load'+str(n)]=[stamp,count]
            return True

        for name in ('chapter','detour'):
            for order in ('AB','BA'):
                perform(name+'-'+order,lambda:story(name,order))

            def slots():
                # A blocked route may end before a save. Only test the menu
                # after both histories have actually produced both fixtures.
                if any('blocked' in report['stages'][name+'-'+order] for order in ('AB','BA')):
                    raise Missed('both stories must reach the save points before checking the menu')
                check('four slots','menu 2 items 5' in launch(name+'-all','--check',menu=True))
                for order in ('AB','BA'):
                    (app/'saves'/order/'02.sav').rename(temp/(name+'-'+order+'-02.sav'))
                check('two slots','menu 2 items 3' in launch(name+'-two','--check',menu=True))
                ab=app/'saves/AB/01.sav'
                raw=bytearray(ab.read_bytes())
                raw[-1]^=1
                ab.write_bytes(raw)
                status=launch(name+'-corrupt','--check',menu=True)
                check('bad slot isolated','0 1 0 ' in status and '1 1 1 ' in status)
                launch(name+'-bad','--load AB 1',['-']*3,expected=1)
                ok=launch(name+'-good','--load BA 1',['-']*3)
                check('valid slot survived',ok[0]['event']=='load' and ok[0]['room']=='100')
            perform(name+'-slots',slots)
            park(name)

        def stair():
            if stair_input is None:
                raise Missed('No upper stair')
            r=launch('turn','--new AB --intro',stair_input)
            start=locate(r,'turn on stair',lambda f:f['keys']=='0' and f['room']=='101',
                         len(stair_input)-113)
            a,b=r[-86],r[-1]
            current['turn']=[[q[k] for k in ('tick','x','y','z','yaw')] for q in (r[start],a,b)]
            check('climbed back',a['room']==b['room']=='101' and (a['x'],a['z'])!=(b['x'],b['z'])
                  and int(b['y'])<int(a['y']) and a['yaw']!=r[start]['yaw'])

        perform('upper-return',stair)
        park('stairs')

        def archive():
            # Ask both manuals to open via the current EXAMINE command. Detect
            # when the document is shown, then continue from that exact page.
            seq=[]
            def key(x):
                seq.extend(['-',x])
            shots={}
            expected=[]
            for number in (131,132):
                shots[len(seq)+1]=f'world{number}'
                for x in ('TAB','S','ENTER','ENTER'):
                    key(x)
                seq.extend(['-']*12)
                for _ in range(10):
                    key('ENTER')
                scan=launch(f'read-{number}','--new BA',seq)
                t=event(scan,f'file-{number}')
                seq[t:]=[]
                shots[t]=f'cover{number}'
                key('D')
                shots[len(seq)]=f'page{number}'
                expected.extend([f'file-{number}','page-1'])
                if number==132:
                    key('UP')
                    expected.append('file-131')
                key('ESC')
            shots[len(seq)+1]='world_again'
            for x in ('TAB','J','D','ENTER','RIGHT','ESC','ESC','ESC'):
                key(x)
                if x=='J':
                    index=len(seq)
                    shots[index]='list'
                elif x=='ENTER':
                    reopened=len(seq)
                    shots[reopened]='reopen'
                elif x=='RIGHT':
                    second=len(seq)
                    shots[second]='page-again'
            script=''.join(f'1 {k} {shots.get(i,"")}\n' for i,k in enumerate(seq,1))
            rows=launch('archive','--new BA',script)
            current['entries']=[[f['tick'],f['event'],f['page'],f['cursor']] for f in rows
                                if f['event'] or f['keys']!='0']
            check('both manuals and pages',[f['event'] for f in rows if f['event'].startswith(('file-','page-'))]
                  ==expected+['page-1'])
            check('archive index with second manual reopened',rows[index]['cursor']=='131' and
                  rows[reopened]['cursor']=='132' and rows[second]['event']=='page-1' and rows[-1]['page']=='0')
            for num in (131,132):
                check('pages '+str(num),sha(temp/f'archive/cover{num}.bmp')!=sha(temp/f'archive/page{num}.bmp'))
            # view.h draws the document at (80,30), 800x600. Frame digests
            # include the left outer border, which can retain scene pixels.
            def pixels(name):
                raw=(temp/f'archive/{name}.bmp').read_bytes()
                if struct.unpack_from('<iiHH',raw,18)!=(960,-720,1,32):
                    raise Missed('expected top-down BGRA')
                base=struct.unpack_from('<I',raw,10)[0]
                return raw[base:base+960*720*4]
            def paper(name):
                raw=pixels(name)
                return hashlib.sha256(b''.join(raw[(960*y+80)*4:(960*y+880)*4]
                                              for y in range(30,630))).hexdigest()
            docs={n:paper(n) for n in ('cover131','page131','cover132','page132','reopen','page-again')}
            current['document_digests']=docs
            check('reopened pages',docs['reopen']==docs['cover132'] and docs['page-again']==docs['page132']
                  and docs['page132']!=docs['cover132'] and docs['page131']!=docs['cover131'])

            def compare_all(a,b):
                a,b=pixels(a),pixels(b)
                diff=[k for k in range(960*720) if a[4*k:4*k+4]!=b[4*k:4*k+4]]
                result={'pixels':len(diff),'on_page':sum(80<=k%960<880 and 30<=k//960<630 for k in diff)}
                if diff:
                    xs,ys=[k%960 for k in diff],[k//960 for k in diff]
                    result['box_inclusive']=[min(xs),min(ys),max(xs),max(ys)]
                    result['samples']=[[k%960,k//960,a[4*k:4*k+3].hex(),b[4*k:4*k+3].hex()] for k in diff[:12]]
                return result
            current['full_frame']={'cover':compare_all('cover132','reopen'),
                                   'page2':compare_all('page132','page-again'),
                                   'page_rect_xywh':[80,30,800,600]}
            # view.h asks for an opaque 0x080808 backdrop behind each document.
            # Compare the first row/column with the scene and with the archive grid.
            def edge(before,shown,indices):
                src,dst=pixels(before),pixels(shown)
                pairs=[(src[4*k:4*k+3],dst[4*k:4*k+3]) for k in indices]
                return {'count':len(pairs),'solid':sum(b==b'\x08\x08\x08' for a,b in pairs),
                        'half_world':sum(all(abs(2*y-x-8)<=2 for x,y in zip(a,b)) for a,b in pairs)}
            borders={}
            for before,shown in (('world131','cover131'),('world132','cover132'),
                                 ('world_again','list'),('world_again','reopen')):
                borders[shown]={'top':edge(before,shown,range(1,960)),
                                'left':edge(before,shown,range(960,960*720,960))}
            current['outer_edge']=borders
            check('при чтении документов просвечивает край сцены', not any(
                  v['half_world'] >= v['count']*0.95 and v['solid'] < v['count']*0.05
                  and borders['list'][axis]['solid']==v['count']
                  for name,data in borders.items() if name!='list' for axis,v in data.items()))

        perform('archive',archive)

        def hd():
            fixture=fixtures/'tests/webp-check'
            def sample(name):
                launch(name,'--new AB',read(fixtures/'tests/view.txt'))
                folder=temp/name
                return [sha(folder/k) for k in ('trace.tsv','mix.wav','alley.bmp')], read(folder/'views.log')
            normal,_=sample('base')
            for key in files:
                if key.startswith('tests/webp-check/'):
                    src=fixtures/key
                    dest=app/src.relative_to(fixture)
                    dest.parent.mkdir(parents=True,exist_ok=True)
                    shutil.copyfile(src,dest)
            swapped,log=sample('hd')
            check('RE3 test replacement and mask','F01/R10D/00\tRE3\tHD=1\tRE3/SHDP/2.0/hires/bgd/' in log and
                  swapped[:2]==normal[:2] and swapped[2]!=normal[2])
            mask=app/'Packs/RE3/SHDP/2.0/hires/mask0/F01-R10D-00.webp'
            mask.rename(temp/'absent.webp')
            fallback,log=sample('fallback')
            check('RE3 fallback','F01/R10D/00\tRE3\tHD=1\tbase\tmissing layer' in log and fallback==normal)
            current['samples']=[normal,swapped,fallback]

        perform('hd',hd)
    report.update(blocked=blocked,failed=failed)
    (out/'measurements.json').write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf-8')
    results={}
    for group in (18,19):
        # The pre-barrel route uses the intact detour and does not require the shot.
        affected=lambda s:group==19 or not s.startswith('chapter-')
        diffs=[x for x in failed if affected(x)]
        missing=[x for x in blocked if affected(x)]
        result='DIFF' if diffs else 'BLOCKED' if missing else 'PASS'
        note='Обе истории, прямой путь до холла, сохранения, архив, реплики и тест HD.'
        if group==19:
            note+=' Подрыв и обход, сверка здоровья при взрыве с PS1.'
        if diffs or missing:
            note=' / '.join((diffs+missing)[:4])
        results[group]=(result,note,'measurements.json')
    return results
