"""Сюжетные развилки главы. Игровые состояния получаем только кнопками.

17 — tests/v3/around/battle.py, 22 — v5/checks/a07.py, 23 — v5/checks/doors.py.
24 — часть v6/curator/extensions.py с возвратами, 25 — v6/curator/choices.py.
Путь до развилки каждый раз начинается в новой игре. Отсчёт от открытого
предложения, доступной цели или входа в комнату, без абсолютных номеров кадров.
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import itertools
import os
import shutil
import subprocess
import tempfile

if __package__:
    from . import runtime as rt
else:
    import runtime as rt


CHAPTER = rt.ROUTES / 'chapter.txt'
BATTLE = rt.SEED / 'extra/battle-AB/input.txt'
PRIZE = rt.V6 / 'inputs/prize.txt'
GROUPS = {
    17: 'AB и BA, победа с картой и без неё, одна награда и возврат во двор.',
    22: 'Обе истории, два исхода боя, таймаут, второй удар смертелен, два выхода в холл.',
    23: 'В обеих историях восемь пар дверей, замок 157 и закрытый бутик.',
    24: 'Возвраты v6 в обеих историях, включая забор, огонь и закрытый бутик.',
    25: 'Обе истории, два исхода боя, таймаут, три удара и два выхода в холл.',
}
# Исходная комната, обратная комната, номер выхода, номер входа.
DOORS = {
    'alley': ('102', '101', 64, 4506), 'shop': ('103', '102', 44, 96),
    'backyard': ('106', '104', 302, 152), 'yard': ('105', '106', 604, 382),
    'bar': ('107', '106', 316, 342), 'fence': ('108', '105', 230, 572),
    'fire': ('109', '108', 110, 262), 'book': ('10A', '109', 68, 174),
    'boutique': ('106', '106', 414, None),
}


def tokens(row, key):
    return row[key].split(',')


def active(row):
    return row['page'] == '0' and row['scene'] == '0' and int(row['hp']) > 0


def once(t, name):
    hits = [i for i, row in enumerate(t) if row['event'] == name]
    rt.ensure(len(hits) == 1, f'{name}, ожидалось одно событие, получено {hits}')
    return hits[0]


def prompt(t):
    return rt.transition(t, 'выбор во дворе', lambda a, b:
                         b['room'] == '110' and b['page'] == '12' and a['page'] != '12')


def hall(t, at):
    rt.ensure(t[-1]['room'] == '200' and active(t[-1]), 'нет управления в холле')
    rt.ensure(any(t[-1][k] != t[at][k] for k in ('x', 'z')), 'Джилл не отошла от входа')
    rt.ensure(any(int(x['keys']) & 128 for x in t[at+1:]), 'нет команды движения в холле')


def decision(t, at, escape):
    rt.require(t[at-1]['page'] == '12' and t[at-1]['cursor'] == str(int(escape))
               and int(t[at]['keys']) == 8192, 'нет подтверждения нужного выбора')
    if escape:
        rt.require(int(t[at-2]['keys']) == 256, 'нет команды выбора бегства')


def verify_battle(t, card):
    start = prompt(t)
    c = t[start:]
    names = ['fight', 'nemesis-down', 'defeated-52', 'take-89']
    if card:
        names += ['inspect-226', 'take-55', 'check-55', 'check-56']
    names += ['door-1912', 'enter-10A', 'door-100', 'enter-110', 'door-1944', 'enter-200']
    marks = {name: once(c, name) for name in names}
    rt.ensure(list(marks.values()) == sorted(marks.values()), 'нарушен порядок боя, награды и возврата')
    rt.ensure([k for k, _ in itertools.groupby(r['room'] for r in c)] == ['110', '10A', '110', '200'],
              'маршрут после боя изменился')
    decision(c, marks['fight'], False)
    rt.ensure(sum(x['event'] == 'fight' for x in t) == 1 and
              not any(x['event'] in ('timeout', 'game-over') for x in c), 'повтор или отмена боя')
    down, dead, prize, back = (marks[k] for k in ('nemesis-down', 'defeated-52', 'take-89', 'enter-110'))
    rt.ensure('1:0' not in tokens(c[down], 'enemies') and '1:0' in tokens(c[dead], 'enemies')
              and '1:0' in tokens(c[back], 'enemies'), 'первая фаза, победа или возврат Немезиса')
    rt.ensure(int(c[prize]['keys']) == 1 and all('89:1' not in tokens(x, 'inventory') for x in c[:prize]),
              'преждевременная награда или выдача без действия')
    rt.ensure(all('5.68' in tokens(x, 'flags') and tokens(x, 'inventory').count('89:1') == 1
                  for x in c[prize:]), 'награда пропала или удвоилась')
    if card:
        take, opened = marks['take-55'], marks['check-56']
        rt.ensure('55:1' in tokens(c[take], 'inventory') and
                  all('56:1' in tokens(x, 'inventory') and '55:1' not in tokens(x, 'inventory')
                      for x in c[opened:]), 'футляр не превратился в карту или карта пропала')
    else:
        rt.ensure(all(x['event'] not in ('take-55', 'check-56') and
                      not {'55:1','56:1'}.intersection(tokens(x, 'inventory')) for x in c),
                  'в ветви без карты появились футляр или карта')
    hall(c, marks['enter-200'])
    return dict(prompt=start, hp=int(c[0]['hp']), events={k: v+start for k, v in marks.items()},
                end_hp=int(c[-1]['hp']), inventory=c[-1]['inventory'])


def choice_keys(offset, wounded):
    if offset == 0:
        return ['-'] * (600 if wounded else 720)
    if offset == 209:
        return ['-'] * 208 + ['ENTER'] + ['-'] * (151 if wounded else 270)
    return ['-'] * (offset-3) + ['S', '-', 'ENTER'] + ['-'] * 380 + ['W'] * 18


def verify_choice(t, start, offset, wounded, slots):
    c = t[start:]
    hp = int(c[0]['hp'])
    rt.require(slots == ['01.sav','02.sav'], f'неожиданные слоты {slots}')
    rt.require(c[0]['room'] == '110' and c[0]['page'] == '12' and c[0]['cursor'] == '0',
               'не достигнуто начальное состояние выбора')
    rt.require((35 < hp <= 70) if wounded else (70 < hp <= 105), f'другой запас здоровья {hp}')
    rt.ensure(not any(x['event'].startswith(('save-', 'take-89', 'take-55')) for x in c),
              'новая запись или незаслуженная награда')
    result = dict(prompt=start, input_offset=offset, hp=hp, end_hp=int(c[-1]['hp']))
    if offset in (254, 328):
        decision(c, offset, True)
        rt.ensure(once(c, 'scene-16-59328') == offset and
                  all(x['event'] not in ('fight','timeout','game-over') and int(x['hp']) == hp for x in c),
                  'бегство не сработало или изменилось здоровье')
        at = once(c, 'enter-200')
        hall(c, at)
        rt.ensure(c[-1]['x'] != c[at]['x'], 'после бегства нет движения в холле')
        return dict(result, hall=at)
    if offset:
        decision(c, offset, False)
    else:
        rt.require(all(int(x['keys']) == 0 for x in c[1:]), 'при таймауте найден ввод')
        rt.ensure([c[i]['cut'] for i in (262, 344, 428)] == ['5','7','1'], 'камеры ожидания')
    name, at, first = ('fight', 209, 263) if offset else ('timeout', 428, 460)
    rt.ensure(once(c, name) == at and not any(x['event'] in
              (('timeout' if offset else 'fight'), 'enter-200') for x in c), 'иной исход выбора')
    # v5 сохраняет точную смерть +547/+350. v6 проверяет все удары от здоровья на входе.
    expected = [first, 350 if offset else 547] if wounded else list(range(first, first+87*((hp+34)//35), 87))
    hits = [i for i, x in enumerate(c) if x['event'] in ('damage-35','game-over')]
    rt.ensure(hits == expected and once(c, 'game-over') == expected[-1], f'удары {hits}, ожидались {expected}')
    rt.ensure(all(int(c[i]['hp']) == max(0, hp-35*k) for k,i in enumerate(expected, 1))
              and c[-1]['hp'] == '0' and c[-1]['page'] == '11', 'урон или завершение игры')
    return dict(result, outcome=name, at=at, hits=hits)


def door_keys(name, extended):
    turns = {'alley': ('D',11,'D',16), 'shop': ('D',18,'A',21), 'backyard': ('D',18,'A',22),
             'yard': ('A',24,'A',24), 'fence': ('D',19,'D',23), 'fire': ('A',27,'D',15)}
    if name == 'boutique':
        return ['E'] + ['-']*3
    if name == 'bar':
        return ['E'] + ['-']*3 + ['E'] + ['-']*186 + ['D']*16 + ['E'] + ['-']*186
    if name == 'book':
        return ['A']*27 + ['E'] + ['-']*186 + ['F'] + ['-']*15 + ['E'] + ['-']*186
    if extended and name in ('fence', 'fire'):
        first = (['D']*14 + ['W+D+SHIFT']*11) if name == 'fence' else (['S']*5 + ['-'] + ['A']*14)
        return first + ['E'] + ['-']*185 + ['A']*14 + ['E'] + ['-']*185
    left, a, right, b = turns[name]
    return [left]*a + ['E'] + ['-']*186 + [right]*b + ['E'] + ['-']*186


def door_start(t, name):
    room, _, pc, _ = DOORS[name]
    if name in ('bar', 'boutique'):
        # Встать лицом к уже доступной цели до нажатия E.
        return rt.target(t, room, 'door-'+str(pc)) + (3 if name == 'bar' else 5)
    at = rt.event(t, 'enter-'+room, room)
    move = rt.locate(t, 'первое движение в '+room, lambda x: int(x['keys']) != 0, at+1, 60)
    return move if name == 'backyard' else move-1


def verify_door(t, at, name):
    home, other, pc, back = DOORS[name]
    c = t[at:]
    rt.require(c[0]['room'] == home and active(c[0]), 'не достигнута исходная комната')
    entries = [i for i,x in enumerate(c) if i and int(x['keys']) & 1]
    expected = [pc] if back is None else ([pc,pc,back] if name == 'bar' else [pc,back])
    rt.require(len(entries) == len(expected), 'не все нажатия E зарегистрированы')
    for i, door in zip(entries, expected):
        before = c[i-1]
        rt.require(active(before) and f'door-{door}' in tokens(before, 'target'),
                   f'{name} перед E на {at+i} цель {door} недоступна, {before["target"]}')
    transitions = [v for v, _ in itertools.groupby(x['room'] for x in c)]
    rt.ensure(active(c[-1]) and c[-1]['room'] == home, 'нет управления в исходной комнате')
    if back is None:
        rt.ensure(transitions == [home] and all(not x['event'].startswith(('door-', 'unlock-'))
                  and x['locks'] == c[0]['locks'] for x in c) and c[1]['sfx'] == '13',
                  'бутик открылся или нет реакции запертой двери')
    else:
        rt.ensure(transitions == [home, other, home], f'порядок комнат {transitions}')
        order = [f'door-{pc}', 'enter-'+other, f'door-{back}', 'enter-'+home]
        if name == 'bar':
            order.insert(0,'unlock-157')
            rt.ensure('157' not in tokens(c[0], 'locks') and
                      all('157' in tokens(x, 'locks') for x in c[entries[0]:]), 'не сохранился замок 157')
        events = [x['event'] for x in c if x['event'].startswith(('door-', 'enter-', 'unlock-'))]
        rt.ensure(events == order, f'порядок переходов {events}')
        rt.ensure([c[i]['event'] for i in entries] == [e for e in order if not e.startswith('enter-')],
                  'дверь сработала отдельно от нажатия E')
    if name == 'fire':
        rt.ensure(all('9.3' in tokens(x, 'flags') for x in c), 'утрачен флаг верёвки')
    return dict(start=at, rooms=transitions, hp=int(c[-1]['hp']),
                presses=[[at+i, c[i-1]['target'], c[i]['event'], c[i]['sfx']] for i in entries],
                arrivals=[[at+i,x['event']] for i,x in enumerate(c) if x['event'].startswith('enter-')])

def _link_or_copy(src, dst):
    try:
        os.link(src, dst)
    except OSError:
        shutil.copyfile(src, dst)


class Replays:
    """Изоляция слотов для каждого опыта и единый журнал отдельных исходов."""
    def __init__(self, game, out, story):
        self.game, self.out, self.story = game, out, story
        self.entries = {k: [] for k in GROUPS}

    def play(self, name, seq, intro=True):
        file = rt.record(self.out / f'{self.story}-{name}.txt', seq)
        with tempfile.TemporaryDirectory(dir=self.out) as folder:
            root = Path(folder)
            app, log = root/'Game', root/'trace'
            app.mkdir()
            for item in ('data', 'codecs'):
                shutil.copytree(self.game/item, app/item, copy_function=_link_or_copy)
            program = rt.cli(self.game)
            shutil.copyfile(self.game/program, app/program)
            rt.require(rt.sha(app/program) == rt.sha(self.game/program), 'другая версия')
            # Аудиомикшер работает, сохранять большой PCM для сценарного теста не требуется.
            (log/'mix.wav').mkdir(parents=True)
            args = [app/program, '--new', self.story] + (['--intro'] if intro else [])
            env = dict(os.environ, TEMP=folder, TMP=folder, TMPDIR=folder)
            subprocess.run([*args, '--input', file, '--out', log], cwd=app, env=env, check=True,
                           creationflags=rt.HIDDEN, timeout=180)
            t = rt.rows(log/'trace.tsv')
            rt.require(len(t) == len(seq)+1 and all(int(x['tick']) == i for i,x in enumerate(t)),
                       f'неполный журнал {file.name}, строк {len(t)}')
            saves = sorted(x.name for x in (app/'saves'/self.story).glob('*.sav'))
            proof = dict(input=file.name, intro=intro, sha256=rt.sha(file), trace=rt.sha(log/'trace.tsv'),
                         ticks=len(seq), slots=saves)
            return t, proof

    def observe(self, groups, name, get_result):
        proof = dict(story=self.story, test=name)
        try:
            result = get_result(proof)
            proof['status'] = 'PASS'
        except Exception as exc:
            proof['status'] = 'DIFF' if isinstance(exc, rt.Difference) else 'BLOCKED'
            proof['why'] = f'{type(exc).__name__} {exc}'
            result = None
        for k in groups:
            self.entries[k].append(proof)
        return result

    def door(self, proof, group, name):
        at = door_start(self.base, name)
        actions = door_keys(name, group == 24)
        t, data = self.play(f'{group}-{name}', self.chapter[:at] + actions)
        proof.update(data, anchor=at)
        rt.prefix(self.base, t, at)
        proof.update(verify_door(t, at, name))

    def fight(self, proof, wounded):
        # Сдвиг перед дверью 142 оставляет обычное снаряжение и даёт ещё один укус.
        # Порог смерти v5 проверяется отдельно от современной ветви с тремя ударами.
        seq = self.battle
        anchor = prompt(self.base)
        if wounded:
            use = rt.event(self.base, 'door-142', '109')
            rt.require('door-142' in tokens(self.base[use-1], 'target') and seq[use-1] == 'E',
                       'нет входа в комнату с машинкой')
            anchor = use-1
            seq = seq[:anchor] + ['-']*75 + seq[anchor:]
        rt.require(seq[:anchor] == self.chapter[:anchor], 'нет общего пути до развилки')
        t, data = self.play('both-low' if wounded else 'both', seq)
        proof.update(data)
        rt.prefix(self.base, t, anchor)
        if wounded:
            hit = rt.event(t, 'damage-22', '109', anchor, 75)
            rt.require(int(t[hit]['hp']) == int(t[anchor]['hp'])-22 and
                       t[anchor+76]['event'] == 'door-142', 'дополнительный укус или дверь недоступны')
            proof.update(extra_bite=hit)
        proof.update(verify_battle(t, True))
        return t, seq

    def prize(self, proof, group, both):
        t, seq = both
        prize = rt.event(t, 'take-89', '110')
        keys = seq[:prize] + self.solo
        intro = group != 17
        if not intro:
            first = next(i for i,key in enumerate(keys) if key != '-')
            keys = ['-'] + keys[first:]
        r, data = self.play(f'{group}-prize', keys, intro)
        proof.update(data)
        if intro:
            rt.prefix(t, r, prize)
        else:
            rt.require(r[0]['event'] == 'enter-10D', 'не воспроизведён старт без вступления')
        proof.update(verify_battle(r, False))

    def choose(self, proof, group, both, offset):
        t, seq = both
        start = prompt(t)
        keys = seq[:start] + choice_keys(offset, group == 22)
        r, data = self.play(f'{group}-choice-{offset}', keys)
        proof.update(data, anchor=start)
        rt.prefix(t, r, start)
        proof.update(verify_choice(r, start, offset, group == 22, data['slots']))

    def prepare(self, proof):
        pilot, opening = self.play('opening', ['-']*855)
        at = rt.released(pilot)
        self.chapter, self.battle = (rt.align(rt.tape(p), at) for p in (CHAPTER, BATTLE))
        self.base, data = self.play('chapter', self.chapter)
        proof.update(data, opening=opening, released=at)
        rt.prefix(pilot, self.base, at+1)
        rt.require(prompt(self.base) > rt.event(self.base, 'door-100', '10A'), 'вход во двор')
        hall(self.base, rt.event(self.base, 'enter-200', '200'))
        return True

    def run(self):
        if not self.observe(GROUPS, 'chapter', self.prepare):
            return self.entries
        # В старой ленте prize после подбора идут поворот к выходу и две двери двора.
        # Используется только этот хвост, стартует непосредственно от take-89.
        old = rt.tape(PRIZE)
        tails = [i for i in range(1,len(old)) if old[i-1]=='E' and old[i:i+46]==['-']*20+['D']*26]
        rt.require(len(tails) == 1, 'не найден однозначный выход без футляра')
        self.solo = old[tails[0]:]
        for group in (25, 22):
            groups = (17, 25) if group == 25 else (22,)
            both = self.observe(groups, 'both', lambda proof: self.fight(proof, group == 22))
            if both is None:
                continue
            for key in groups:
                self.observe((key,), 'prize', lambda proof: self.prize(proof, key, both))
            if self.story == 'AB':
                for offset in (0, 209, 254, 328):
                    self.observe((group,), f'choice-{offset}',
                                 lambda proof: self.choose(proof, group, both, offset))
        for group in (23,24):
            for name in DOORS:
                self.observe((group,), name, lambda proof: self.door(proof, group, name))
        return self.entries


def run(game, out):
    """Пять независимых заключений. Ожидается пустой out и чистая копия game."""
    game, out = Path(game), Path(out)
    result = {}
    try:
        sources = {p.name if p != BATTLE else 'battle-AB/input.txt': rt.sha(p)
                   for p in (game/rt.cli(game), CHAPTER, BATTLE, PRIZE)}
        with ThreadPoolExecutor(max_workers=2) as pool:
            batches = list(pool.map(lambda s: Replays(game, out, s).run(), ('AB','BA')))
        rt.require(rt.sha(game/rt.cli(game)) == sources[rt.cli(game)], 'программа изменилась во время теста')
    except Exception as exc:
        rt.dump(out/'branches-error.json', {'error': f'{type(exc).__name__} {exc}'})
        return {k: ('BLOCKED', str(exc)[:240], 'branches-error.json') for k in GROUPS}
    for key, text in GROUPS.items():
        proofs = [item for batch in batches for item in batch[key]]
        failed = [p for p in proofs if p['status'] != 'PASS']
        status = 'DIFF' if any(p['status']=='DIFF' for p in failed) else ('BLOCKED' if failed else 'PASS')
        if failed:
            first = next(p for p in failed if p['status'] == status)
            text = f'{first["story"]} {first["test"]} — {first["why"]}'[:320]
        report = f'{key}.json'
        rt.dump(out/report, dict(group=key, status=status, sources=sources, checks=proofs))
        result[key] = (status, text, report)
    return result

