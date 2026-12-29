"""Visual groups 20, 28..31. Re-find the events on the supplied executable,
then repeat the same inputs with tagged native frames. No save injection."""
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import tempfile
from functools import lru_cache

if __package__:
    from . import runtime as rt
else:
    import runtime as rt

V4 = rt.JILL / 'v4'
BR = V4 / 'gpu/branches'
V5 = rt.JILL / 'v5/checks'
EXTRA = rt.EVENTS / 'animator'
INPUT = rt.ROUTES / 'chapter.txt'
GROUPS = {
    20: 'Вступление, переход к управлению, два вставания, граница, ящики и три записи до холла.',
    28: 'Вспышка, огонь, дым, брызги, оба ящика, первый и повторный подходы к машине.',
    29: 'Крыша совпадает с исходным кадром 15 тактов, затем меняется ракурс.',
    30: 'При возврате совпадают все пиксели 14 кадров, затем движение возобновляется.',
    31: 'Эффекты, ящики и оба подхода с проверкой крыши и возврата по событиям.',
}
MAIN = (20, 28, 31)
FX = (28, 31)
CAR = (28, 29, 30, 31)
WATER = (618, 80, 54, 300)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def rect(channel, region):
    x, y, w, h = region
    return b''.join(channel[960*i+x:960*i+x+w] for i in range(y, y+h))


def cast(row, key='cast'):
    return {int(i): v for i, v in (s.split(':', 1) for s in row[key].split(',') if s)}


def frame(path):
    data = path.read_bytes()
    rt.require(data[:2] == b'BM' and len(data) == 54+960*720*4
               and struct.unpack_from('<I', data, 10)[0] == 54
               and struct.unpack_from('<iiHH', data, 18) == (960, -720, 1, 32),
               f'Нужен исходный кадр BGRA 960×720 {path.name}')
    return data[54:]


def execute(app, folder, path, size, slot=None):
    flags = ['--load', 'AB', str(slot)] if slot else ['--new', 'AB', '--intro']
    folder.mkdir()
    env = os.environ.copy()
    for name in ('APPDATA', 'LOCALAPPDATA', 'USERPROFILE', 'TMP', 'TEMP'):
        env[name] = str(folder)
    subprocess.run([app/rt.cli(app), *flags, '--input', path, '--out', folder], cwd=folder,
                   creationflags=rt.HIDDEN, timeout=240, env=env, check=True)
    t = rt.rows(folder/'trace.tsv')
    rt.require(len(t) == size+1 and all(int(row['tick']) == i for i, row in enumerate(t)),
               f'Неполная запись {path.name}')
    return t


class Checks:
    def __init__(self, game, out):
        self.game, self.out = game, out
        self.result = {n: [] for n in GROUPS}
        self.frames, self.events, self.files = [], [], {}

    def add(self, groups, label, ok, actual):
        for n in groups:
            self.result[n].append([label, 'PASS' if ok else 'DIFF', actual])

    def step(self, groups, label, fn):
        try:
            return fn()
        except Exception as exc:
            status = 'DIFF' if isinstance(exc, rt.Difference) else 'BLOCKED'
            for n in groups:
                self.result[n].append([label, status, str(exc)[:360]])
            return None

    def summary(self):
        rt.table(self.out/'events.tsv', 'case tick room camera sceneTick page hp pose event', self.events)
        rt.table(self.out/'frames.tsv', 'case tick room camera sceneTick page pose event bgra_sha256', self.frames)
        rt.dump(self.out/'inputs.json', self.files)
        result = {}
        for n, tests in self.result.items():
            failed = [x for x in tests if x[1] != 'PASS']
            status = 'DIFF' if any(x[1] == 'DIFF' for x in failed) else 'BLOCKED' if failed else 'PASS'
            summary = ', '.join(x[0] for x in failed) if failed else GROUPS[n]
            file = f'{n}.json'
            rt.dump(self.out/file, dict(group=n, status=status, summary=summary, checks=tests,
                    evidence=['inputs.json', 'events.tsv', 'frames.tsv']))
            result[n] = status, summary, file
        return result

    def play(self, root, name, seq, slot, marks, check, app=None):
        """Locate on a pilot trace. Repeat input and require identical unedited traces."""
        with tempfile.TemporaryDirectory(dir=root) as scratch:
            tmp = Path(scratch)
            pilot = app or rt.fresh(self.game, tmp/'pilot')
            t = execute(pilot, tmp/'log', rt.record(tmp/'probe.txt', seq), len(seq), slot)
            for r in t:
                if r['event']:
                    self.events.append([name, *[r[k] for k in ('tick','room','cut','sceneTick','page','hp','pose','event')]])
            anchors, points = marks(t)
            rt.require(points and min(points) > 0 and max(points) < len(t), f'Нет всех кадров {name}')
            tape = rt.record(self.out/(name+'.txt'), seq, {i:f't{i}' for i in points})
            self.files[name] = dict(sha256=rt.sha(tape), start=f'--load AB {slot}' if slot else '--new AB --intro',
                                    anchors=anchors, ticks=len(seq), frames=len(points))
            # The chapter copy creates the real AB slots used by the short cases.
            second = app or rt.fresh(self.game, root/'saved' if name == 'chapter' else tmp/'copy')
            log = tmp/'capture'
            alt = execute(second, log, tape, len(seq), slot)
            rt.prefix(t, alt, len(seq))

            @lru_cache(maxsize=3)
            def image(i):
                return frame(log/f't{i}.bmp')

            hashes = {}
            for i in sorted(points):
                hashes[i] = sha(image(i))
                self.frames.append([name, i, *[alt[i][k] for k in ('room','cut','sceneTick','page','pose','event')], hashes[i]])
            check(alt, anchors, image, hashes)
            image.cache_clear()
            return alt

    def motion(self, label, image, ticks, region, minimum):
        # Original verify_windows.dynamic. Only green, strictly above 12.
        planes = [rect(image(i)[1::4], region) for i in ticks]
        changed = sum(max(p)-min(p) > 12 for p in zip(*planes))
        self.add(FX, label, changed >= minimum, dict(ticks=list(ticks), crop=region,
                                                   changed=changed, minimum=minimum))

    def main_marks(self, t):
        release = rt.released(t)
        sc = lambda n: rt.locate(t, f'Вступление {n}', lambda r:int(r['sceneTick']) == n, 0, release)
        a = dict(release=release, smoke=sc(4204), flash=sc(4464), rise=sc(4570), hold=sc(4728),
                 climb=rt.event(t,'climb','10D',release), street=rt.event(t,'enter-106','106'),
                 barrel=rt.event(t,'barrel-2','108'), ignition=rt.event(t,'rope-lit','108'),
                 cut=rt.event(t,'rope-cut-3','108'), control=rt.event(t,'rope-control','108'),
                 flame=rt.event(t,'enter-109','109'), water=rt.event(t,'enter-10A','10A'))
        for slot in (6, 7):
            a[f'walk{slot}'] = rt.transition(t, f'Подъём {slot}', lambda u,v:
                    cast(u).get(slot,'').startswith('2:30:10:') and
                    not cast(v).get(slot,'').startswith('2:30:10:'), release, 130)
        points = set(range(a['smoke'], a['smoke']+30))
        points.update(range(a['flash']-4, release+4))
        points.update(range(a['street']+168, a['street']+201))
        points.update(range(a['water']+221, a['water']+257, 5))
        for i in [*a.values(), a['flame']+113, a['street']+361, *(int(r['tick']) for r in t if r['event'].startswith('save-'))]:
            points.update((i-1, i, i+1))
        return a, points

    def chapter(self, t, a, im, h):
        r, f = a['release'], a['flash']
        saves = [(i, u['room'], u['event']) for i,u in enumerate(t) if u['event'].startswith('save-')]
        self.add(MAIN, 'Три записи и холл', [(s,e) for _,s,e in saves] ==
                 [('100','save-1'),('10C','save-2'),('200','save-3')] and t[-1]['room']=='200',
                 [saves, t[-1]['room'], len(t)-1])
        hold = [h[i] for i in range(a['hold'], r)]
        self.add(MAIN, 'Неподвижный финал и смена кадра', len(hold)>=13 and len(set(hold))==1 and h[r]!=hold[-1],
                 [a['hold'], r, len(set(hold))])
        entry = [int(t[r][k]) for k in ('cut','x','y','z','yaw')]
        self.add((20,), 'Вход Джилл', entry == [0,13209,0,-14515,2048], entry)
        states = {0:'1:30:1:47',1:'1:30:1:34',3:'2:30:0:18',4:'1:30:2:28',5:'1:30:1:12',6:'2:30:10:35',7:'2:30:10:24'}
        actual = {k:cast(t[r]).get(k) for k in states}
        self.add((20,), 'Позы при передаче управления', actual==states, actual)
        for slot, step, key in [(6,46,9),(7,57,0)]:
            i = a[f'walk{slot}']
            pair = [cast(t[x]).get(slot) for x in (i-1,i)]
            self.add((20,), f'Последний ключ и шаг {slot}', i-r==step and pair==['2:30:10:79',f'1:30:0:{key}'], [i-r,pair])
            actor = cast(t[a['climb']], 'actor_state').get(slot, '')
            self.add((20,), f'Задняя граница {slot}', actor.split(':')[1:2]==['21812'], actor)
        self.add(FX,'Первый шаг', t[r+1]['x']=='13209' and t[r+1]['z']=='-14515' and t[r+2]['x']!=t[r+1]['x'],
                 [[t[i]['x'],t[i]['z']] for i in (r+1,r+2)])
        flash = [sum(v>=235 for v in im(f+i)[1::4]) for i in (-2,-1,0,4,9,15)]
        self.add(FX,'Вспышка и затухание', flash[0]<45000 and flash[1]<180000 and
                 flash[2]>500000 and flash[2]>flash[3]>flash[4]>flash[5], flash)
        rise = len({h[i] for i in range(a['rise'],a['rise']+37)})
        self.add(FX,'Смена поз',rise>=35,rise)
        self.motion('R10D дым',im,range(a['smoke'],a['smoke']+30),(462,152,100,60),140)
        near = range(a['street']+168,a['street']+201)
        self.motion('R106 ближний дым',im,near,(646,92,115,146),650)
        self.motion('R106 дальний дым',im,near,(780,122,75,95),200)
        spray = range(a['water']+221,a['water']+257,5)
        self.motion('R10A брызги',im,spray,WATER,1000)
        drops = [sum(v>140 for v in rect(im(i)[1::4],WATER)) for i in spray]
        self.add(FX,'R10A высота капель',max(drops)>150,drops)
        fire = sum(v<=24 for v in rect(im(a['flame']+113)[2::4],(610,201,60,52)))
        self.add(FX,'R109 просвет в огне',fire<1000,fire)
        sheet = im(a['street']+361)
        red,green = (rect(sheet[k::4],(171,119,30,54)) for k in (2,1))
        awning = sum(v-w<24 for v,w in zip(red,green))
        self.add(FX,'R106 навес',awning<=40,awning)
        moments = [a[s] for s in ('barrel','ignition','cut','control')]
        self.add(FX,'R108 бочка, поджог, обрыв и возврат управления',
                 all(i<j for i,j in zip(moments,moments[1:])),moments)

    def box(self, root, name, data, slot, room):
        def marks(t):
            op = rt.transition(t, 'Открытие ящика', lambda u,v: u['page']=='0' and v['page']=='3' and v['room']==room)
            if name == 'box5':
                return {'open':op}, set(range(op-1,op+36))
            close = rt.transition(t,'Закрытие ящика',lambda u,v:u['page']=='3' and v['page']=='0',op+1)
            return dict(open=op, close=close), set(range(op-1,close+(36 if slot==1 else 30)))

        def check(t,a,im,h):
            op = a['open']
            opening = range(op,op+35)
            poses = [t[i]['pose'] for i in opening]
            if name == 'box5':
                self.add((20,), 'R100 покой Джилл с ключа 5 по 39', poses==[f'0:3:2:{k}' for k in range(5,40)],poses)
                return
            close = a['close']
            self.add((20,), f'R{room} открытие и закрытие', t[op]['page']=='3' and t[close]['page']=='0',
                     [op,close])
            region = (700,390,170,165) if slot==1 else (100,310,118,100)
            lid = lambda i: sha(rect(im(i)[1::4],region))
            count = len({lid(i) for i in opening})
            self.add(FX,f'R{room} движение крышки',count>15,count)
            if slot==2:
                pair = [lid(op-1),lid(close+29)]
                self.add(FX,'R10C закрытая крышка',pair[0]==pair[1],pair)
            else:
                edge = range(op-1,op+7)
                bright = lambda i,box: sum(v>180 for v in rect(im(i)[1::4],box))
                rim = [bright(i,(685,402,43,18)) for i in edge]
                corner = [bright(i,(676,391,75,30)) for i in (*edge,*range(close+25,close+36))]
                self.add((20,),'R100 светлая полоса за кромкой отсутствует',not any(rim),rim)
                self.add(FX,'R100 угол крышки',max(corner)<=4,corner)
                self.add(FX,'R100 смена поз Джилл',len(set(poses))>25,len(set(poses)))
        return self.play(root,name,rt.tape(data),slot,marks,check,root/'saved')

    def rattle(self, root, t, seq):
        save = rt.event(t,'save-1','100')
        visit = rt.event(t,'enter-103','103',save)
        # Reuse the turn and approach from v4 after the door transition.
        control = rt.tape(BR/'r103-car.txt')
        joins = [i for i in range(183,len(control)) if control[i-183:i]==['-']*183 and control[i:i+11]==['D']*11]
        rt.require(len(joins)==1,'Вход в переулок не найден в старом вводе')
        path = seq[save:visit+16]+control[joins[0]:]+['-']*120
        def marks(rows):
            i = rt.event(rows,'car-rattle','103')
            return {'car-rattle':i}, {i-1,i,i+1,i+30,*range(i+39,i+151,4)}
        def check(rows,a,im,h):
            i = a['car-rattle']
            r = rows[i+30]
            flags = r['flags'].split(',')
            self.add(FX,'R103 первый подход',r['room']=='103' and '3.174' in flags and '3.7' not in flags,
                     [i,r['room'],flags])
            self.motion('R103 первый дым',im,range(i+39,i+151,4),(210,64,130,142),1200)
        return self.play(root,'rattle',path,1,marks,check,root/'saved')

    def door(self, root, t, seq):
        first = rt.event(t,'enter-105','105')
        second = rt.event(t,'enter-105','105',first+1)
        fork = second+321
        rt.require(t[fork]['room']=='105' and t[fork]['cut']=='7', 'Не достигнут поворот к машине')
        path = seq[:fork]+rt.tape(EXTRA/'return.txt')
        def marks(rows):
            rt.prefix(t,rows,fork)
            i = rt.event(rows,'enter-103','103',fork)
            back = rt.event(rows,'enter-105','105',i)
            again = rt.event(rows,'enter-103','103',back)
            c = rt.event(rows,'car-door','103',again)
            return {'fork':fork,'first':i,'back':back,'return':again,'car-door':c}, set(range(c-26,c+68))
        def check(rows,a,im,h):
            c = a['car-door']
            r = rows[c+60]
            self.add(FX,'R103 дверь открылась', '3.7' in r['flags'].split(',') and int(r['hp'])>0,
                     [c,r['flags'],r['hp']])
            cuts = [rows[c+k]['cut'] for k in (-1,0,46,47)]
            self.add(FX,'R103 логические камеры',cuts==['8','14','14','8'],cuts)
            light = [sum(v>140 for v in rect(im(c+k)[1::4],WATER)) for k in (14,15,61,62)]
            self.add(FX,'R103 видимая смена ракурса',light[0]<100 and light[1]>600 and light[2]>600 and light[3]<100,light)
            self.motion('R103 дым слева',im,range(c+17,c+46,2),(0,54,65,161),700)
            roof = lambda i: tuple(rect(im(i)[k::4],(400,124,120,74)) for k in (2,1,0))
            before = list(zip(*roof(c-1)))
            counts = [sum(p!=q for p,q in zip(before,zip(*roof(i)))) for i in range(c,c+16)]
            self.add((29,31),'R103 изменившиеся пиксели крыши',not any(counts[:-1]) and counts[-1]>0,
                     {'reference':c-1,'crop':[400,124,120,74],'pixels':counts})
            rgb = [sha(b''.join(im(i)[k::4] for k in (2,1,0))) for i in range(c+48,c+63)]
            self.add((30,31),'R103 удержание всего изображения и выход',
                     len(set(rgb[:-1]))==1 and rgb[-2]!=rgb[-1],dict(first=c+48,release=c+62,rgb_sha256=rgb))
            self.add((31,),'R103 исходные BGRA при возврате',
                     len({h[i] for i in range(c+48,c+62)})==1 and h[c+61]!=h[c+62],[c+48,c+62])
        return self.play(root,'door',path,None,marks,check)

    def verify(self,root):
        raw = self.game/'tests/v3/blast/three-machines.txt'
        for f in [self.game/rt.cli(self.game),raw,self.game/'tests/rc03/chapter.txt',INPUT,EXTRA/'return.txt',
                  V5/'car.txt',V4/'dev/box5.txt',*(BR/(s+'.txt') for s in ('box40','box10c','r103-car','p25'))]:
            self.files[f.parent.name+'/'+f.name] = rt.sha(f) if f.is_file() else None
        self.add((28,), 'Исходный ввод v4', self.files['blast/three-machines.txt']==
                 '19117c31b7d4d14837a6a2b8bcdaf82e699ded2f6891ed3f624e71fc8fceded9', self.files['blast/three-machines.txt'])
        self.add((31,), 'Исходный ввод v5', self.files['checks/car.txt']==
                 '44804cf6390722909bb432a0a813b0f704ddcc97965a04147d5a11bb31418fe1', self.files['checks/car.txt'])
        for asset in ('smoke.pack','smoke.tsv','spray.pack','barrel_fx.pack','barrel_fx.tsv','cues.tsv','action.pack'):
            f = self.game/'data'/asset
            self.files[asset] = rt.sha(f) if f.is_file() else None
            if asset not in ('cues.tsv','action.pack'):
                self.add((28,),asset,self.files[asset] is not None,self.files[asset])
        rt.require(rt.sha(INPUT)=='ff4ceda9ab57dab67e7ed8e8eb6a9d455dce1a452e539273cd0d75e5563a2451',
                   'Изменился исходный маршрут главы')
        intro = execute(self.game,root/'opening',rt.record(self.out/'intro.txt',['-']*855),855)
        seq = rt.align(rt.tape(INPUT),rt.released(intro))
        t = self.play(root,'chapter',seq,None,self.main_marks,self.chapter)
        for name,f,slot,room in (('warehouse',BR/'box40.txt',1,'100'),('office',BR/'box10c.txt',2,'10C'),
                                 ('box5',V4/'dev/box5.txt',1,'100')):
            self.step((20,) if name=='box5' else MAIN, name, lambda:self.box(root,name,f,slot,room))
        self.step(FX,'Первый подход к машине',lambda:self.rattle(root,t,seq))
        self.step(CAR,'Возврат к машине',lambda:self.door(root,t,seq))


def run(game, out):
    checks = Checks(Path(game), Path(out))
    with tempfile.TemporaryDirectory(dir=out) as folder:
        checks.step(GROUPS,'Маршрут до холла',lambda:checks.verify(Path(folder)))
    return checks.summary()
