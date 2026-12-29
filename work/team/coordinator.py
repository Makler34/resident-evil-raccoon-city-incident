"""Raccoon City release coordinator. Local files only, no game writes or Git operations."""
from __future__ import annotations

import argparse
import contextlib
import datetime as dt
import functools
import hashlib
import json
import os
from pathlib import Path
import re
import secrets
import stat
import subprocess
import sys
import time
import uuid
import zipfile

DEFAULT = Path(__file__).resolve().parents[3] / 'Raccoon-City-Parallel'
PHASES = {'working': 'в работе', 'testing': 'проверка', 'blocked': 'блокировка',
          'paused': 'пауза', 'interrupted': 'прервано', 'accepted': 'принято'}
LIMIT = 1024 * 1024
ERRORS = (OSError, ValueError, KeyError, TypeError, UnicodeError, zipfile.BadZipFile)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def ident(s):
    require(isinstance(s, str) and re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9_-]{0,71}', s)
            and not re.fullmatch(r'(?i)CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9]', s),
            'Недопустимый идентификатор')
    return s.upper()


def note(s):
    require(isinstance(s, str) and 0 < len(s.strip()) <= 500 and s.isprintable(),
            'Нужна короткая непустая строка без управляющих символов')
    return s.strip()


def stamp(t):
    return dt.datetime.fromtimestamp(t, dt.timezone.utc).isoformat(timespec='seconds')


def encode(obj):
    return json.dumps(obj, ensure_ascii=False, sort_keys=True, indent=2) + '\n'


def unique(items):
    result = dict(items)
    require(len(result) == len(items), 'Повторяющийся ключ JSON')
    return result


def safe(p):
    # All user-selected components are single IDs, never paths.
    for q in (p, *p.parents):
        try:
            s = q.lstat()
        except FileNotFoundError:
            continue
        require(not stat.S_ISLNK(s.st_mode) and not getattr(s, 'st_file_attributes', 0) & 1024,
                f'Ссылка или перенаправление запрещены ({q.name})')
    return p


def read(p):
    require(safe(p).is_file() and p.stat().st_size <= LIMIT, f'Нет корректного файла {p.name}')
    return p.read_text(encoding='utf-8-sig')


def data(p):
    obj = json.loads(read(p), object_pairs_hook=unique)
    require(isinstance(obj, dict), 'Ожидался объект JSON')
    return obj


def atomic(p, text):
    safe(p)
    p.parent.mkdir(parents=True, exist_ok=True)
    require(len(text.encode()) <= LIMIT, 'Превышен размер служебного файла')
    tmp = p.with_name('.' + uuid.uuid4().hex + '.tmp')
    try:
        with tmp.open('x', encoding='utf-8', newline='\n') as f:
            f.write(text)
            f.flush()
            os.fsync(f.fileno())
        for attempt in range(10):
            try:
                os.replace(tmp, p)
                break
            except PermissionError:
                if attempt == 9:
                    raise
                time.sleep(.025)
    finally:
        tmp.unlink(missing_ok=True)


def changed(p, text):
    def signature(body):
        digest = hashlib.sha256(body.encode()).hexdigest()
        return f'<!-- RC coordinator {p.name} {digest} -->'

    if safe(p).exists():
        head, _, body = read(p).partition('\n')
        require(head == signature(body), f'Чужой или изменённый отчёт {p.name}')
        if body == text:
            return
    atomic(p, signature(text) + '\n' + text)


def sha(p):
    h = hashlib.sha256()
    with safe(p).open('rb') as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b''):
            h.update(chunk)
    return h.hexdigest()


@functools.lru_cache(maxsize=256)
def cached_sha(p, stat_key):
    return sha(p)


def fingerprint(p, force):
    s = safe(p).stat()
    require(stat.S_ISREG(s.st_mode) and s.st_size and s.st_nlink == 1, 'Нужен отдельный непустой файл')
    key = s.st_size, s.st_mtime_ns, s.st_ctime_ns, s.st_ino
    return sha(p) if force else cached_sha(p, key)


def review(path, fields, curator, final=False):
    """Check a short receipt supplied by the responsible people. Never sign for them."""
    report = data(path)
    for k, v in fields.items():
        require(report.get(k) == v, f'Заключение не относится к этой версии ({k})')
    require(report.get('qa') == 'PASS' and report.get('decision') == 'ACCEPTED'
            and report.get('open') == [], 'Нет положительной проверки и приёмки без блокеров')
    require(ident(report['curator']) == curator, 'Другой куратор')
    require(len({ident(report['author']), ident(report['tester']), curator}) == 3,
            'Нужны разные автор, тестировщик и куратор')
    note(report['evidence'])
    if final:
        require(re.fullmatch('[a-f0-9]{64}', report['build_sha256']) and
                report.get('joint_tests') == 'PASS', 'Нужна проверка общей сборки')
    return report


def card(plan, row):
    t = row
    lines = [f"# {t['team']} · {t['task']} · {t['title']}",
             f"Выпуск {plan['id']} · куратор {t['owner']} · основа {t['base']}",
             f"{PHASES[t['phase']]} · {stamp(t['time'])}", t['note']]
    if t['phase'] == 'accepted':
        lines += [f"accepted/{t['team']}/{t['version']}/package.zip", t['package_sha256']]
    return '\n\n'.join(lines) + '\n'


class Coordinator:
    def __init__(self, base):
        self.base = safe(Path(base).absolute())
        self.ctl = self.base / 'coordinator'
        self.plans = self.ctl / 'plans'
        self.main = self.base / '_locks' / 'main'

    def plan_file(self, rid):
        return self.plans / (ident(rid) + '.json')

    def load(self, rid):
        p = data(self.plan_file(rid))
        require(p['id'] == ident(rid) and ident(p['lead']) == p['lead'], 'Неверный план выпуска')
        require(isinstance(p['tasks'], list) and len(set(p['tasks'])) == len(p['tasks'])
                and all(ident(k) == k for k in p['tasks']), 'Повреждён состав выпуска')
        require(isinstance(p['teams'], dict) and (not p['tasks'] or set(p['teams']) <= set(p['tasks'])),
                'Команда отсутствует в плане')
        for k, t in p['teams'].items():
            require(ident(k) == t['task'] == k and ident(t['team']) == t['team'] and
                    ident(t['owner']) == t['owner'] and t['phase'] in PHASES and
                    type(t['time']) is int, 'Некорректная запись команды')
        require(type(p['stale']) is int and p['stale'] > 0, 'Недопустимый порог')
        return p

    def all(self):
        for path in sorted(safe(self.plans).glob('*.json')):
            require(path.name == self.plan_file(path.stem).name, 'Некорректное имя плана')
            yield self.load(path.stem)

    def save(self, p):
        atomic(self.plan_file(p['id']), encode(p))

    def status_path(self, t):
        return self.base / 'registry' / ident(t['team']) / 'STATUS.md'

    def packet(self, p, t, force):
        version = ident(t['version'])
        folder = self.base / 'accepted' / ident(t['team']) / version
        z = folder / 'package.zip'
        evidence = folder / 'review.json'
        digest = fingerprint(z, force)
        require(zipfile.is_zipfile(z), 'Неверный формат пакета')
        fields = dict(release=p['id'], team=t['team'], task=t['task'], base=t['base'],
                      version=version, package_sha256=digest)
        review(evidence, fields, t['owner'])
        return dict(package_sha256=digest, review_sha256=fingerprint(evidence, force))

    def acquire(self, name, owner, task, wait=0):
        d = safe(self.base / '_locks' / name)
        d.parent.mkdir(parents=True, exist_ok=True)
        end = time.monotonic() + wait
        while True:
            try:
                d.mkdir()
                break
            except FileExistsError:
                require(time.monotonic() < end, f'Ресурс {name} уже занят. Чужой захват сохранён')
                time.sleep(.05)
        tag = uuid.uuid4().hex
        try:
            atomic(d / 'owner.json', encode(dict(owner=owner, task=task, time=stamp(time.time()), tag=tag)))
        except Exception:
            d.rmdir()
            raise
        return tag

    def check_lock(self, name, tag):
        d = self.base / '_locks' / name
        marker = d / 'owner.json'
        require(data(marker)['tag'] == tag and set(d.iterdir()) == {marker}, 'Чужая блокировка')
        return marker

    def release(self, name, tag):
        marker = self.check_lock(name, tag)
        marker.unlink()
        marker.parent.rmdir()

    @contextlib.contextmanager
    def registry(self, owner):
        tag = self.acquire('registry', owner, 'coordinator', wait=5)
        try:
            yield
        finally:
            self.release('registry', tag)

    def edit(self, a):
        rid, owner = a.release, a.owner
        now = int(time.time())
        p = self.load(rid) if self.plan_file(rid).exists() else None
        if p is None:
            require(a.cmd in ('plan', 'join'), 'Неизвестный выпуск')
            require(not safe(self.base / 'releases' / rid).exists(), 'Этот номер выпуска уже занят')
            p = dict(id=rid, lead=owner, tasks=[], teams={}, stale=60, created=now,
                     claim=None, done=None)
        require(not p['done'] and not p['claim'], 'Состав закрыт. Сначала нужен возврат с объединения')
        if a.cmd in ('plan', 'join'):
            other = set()
            for old in self.all():
                if old['id'] != rid and not old['done']:
                    other.update(old['tasks'] or old['teams'])
            if a.cmd == 'plan':
                require(owner == p['lead'], 'Состав фиксирует ведущий куратор')
                tasks = a.tasks
                require(len(set(tasks)) == len(tasks) and not set(tasks) & other, 'Задача уже занята')
                require(set(p['tasks']) | set(p['teams']) <= set(tasks), 'Нельзя исключать заявленные задачи')
                p['tasks'] = tasks
                if a.stale is not None:
                    require(a.stale > 0, 'Порог в минутах должен быть больше нуля')
                    p['stale'] = a.stale
                self.save(p)
                return rid
            require(a.task not in other and a.task not in p['teams'], 'Задача уже занята')
            require(not p['tasks'] or a.task in p['tasks'], 'Задача не входит в выпуск')
            team = 'T-' + secrets.token_hex(6).upper()
            for area in ('teams', 'registry'):
                path = safe(self.base / area / team)
                path.mkdir(parents=True, exist_ok=False)
            t = dict(team=team, owner=owner, base=a.base, task=a.task, title=note(a.title),
                     phase='working', note='Начало работы', time=now)
            p['teams'][a.task] = t
        else:
            t = p['teams'][a.task]
            require(t['owner'] == owner and t['team'] == a.team, 'Чужая команда или задача')
            require(read(self.status_path(t)) == card(p, t), 'Карточка изменена. Сначала сверьте её с планом')
            if a.cmd == 'accept':
                require(t['phase'] == 'testing', 'Сначала нужна стадия testing')
                t['version'] = a.version
                t.update(self.packet(p, t, True))
                t.update(phase='accepted', note='Проверено и принято командой')
            else:
                require(a.cmd == 'update', 'Неверное действие')
                require(t['phase'] != 'accepted' or a.phase == 'working',
                        'Принятый пакет можно только отозвать в работу')
                if t['phase'] == 'accepted':
                    for key in ('version', 'package_sha256', 'review_sha256'):
                        t.pop(key)
                t.update(phase=a.phase, note=note(a.note))
            t['time'] = now
        # A partial write leaves a mismatch. Neither scan nor claim can silently accept it.
        atomic(self.status_path(t), card(p, t))
        self.save(p)
        return t['team']

    def inspect(self, p, force=False, inside=False):
        now = time.time()
        problems, missing, pending = [], [], []
        limit = 60 * p['stale']
        if p['done']:
            # A changed archive is a separate incident. Never reopen an issued release.
            done = p['done']
            details = [done['build_sha256']]
            try:
                report = self.base / 'releases' / p['id'] / ident(done['attempt']).lower() / 'integration.json'
                require(fingerprint(report, force) == done['evidence_sha256'], 'Заключение изменено')
            except ERRORS:
                details.append('ATTENTION · Проверьте архив итоговой приёмки')
            return 'DONE', details
        if not p['tasks']:
            pending.append('Ведущий куратор ещё не зафиксировал полный список задач')
        for k in p['tasks']:
            if k not in p['teams']:
                missing.append(k)
        if missing:
            msg = 'Нет команд для ' + ', '.join(missing)
            (problems if now - p['created'] > limit else pending).append(msg)
        for k, t in p['teams'].items():
            try:
                require(read(self.status_path(t)) == card(p, t), 'Карточка отсутствует или изменена')
                if t['phase'] == 'accepted':
                    for field, value in self.packet(p, t, force).items():
                        require(t[field] == value, 'Подмена принятого пакета или заключения')
                elif t['phase'] in ('blocked', 'interrupted'):
                    problems.append(k + ' — ' + PHASES[t['phase']] + ', ' + t['note'])
                elif t['phase'] == 'paused':
                    pending.append(k + ' — пауза')
                elif now - t['time'] > limit or t['time'] > now + 60:
                    problems.append(k + ' — проверьте связь, последнее событие ' + stamp(t['time']))
                else:
                    pending.append(k + ' — ' + PHASES[t['phase']])
            except ERRORS as exc:
                problems.append(f'{k} — {exc}')
        if p['claim']:
            try:
                self.check_lock('main', p['claim']['tag'])
            except ERRORS:
                problems.append('Проверьте блокировку мастера')
            if now - p['claim']['time'] > limit:
                problems.append('Проверьте связь с куратором объединения')
        elif not inside and safe(self.main).exists():
            pending.append('Мастер занят')
        if not inside and safe(self.base / '_locks' / 'registry').exists():
            pending.append('Реестр занят')
        if problems:
            return 'ATTENTION', problems + pending
        if pending:
            return 'WAITING', pending
        if p['claim']:
            return 'INTEGRATING', ['Объединение закреплено за ' + p['lead']]
        return 'READY', ['Все заявленные задачи приняты. Можно запросить захват мастера']

    def check_members(self, plans):
        expected = set()
        for p in plans:
            for t in p['teams'].values():
                require(t['team'] not in expected, 'Повтор команды в реестре')
                expected.add(t['team'])
        # Don't silently overlook legacy cards, partial registration or missing plans.
        for path in safe(self.base / 'registry').glob('*/STATUS.md'):
            require(path.parent.name in expected, 'Неучтённая карточка. Проверьте состав выпусков')

    def claim(self, a):
        # Main first, then registry. A restarted process never inherits another claim.
        tag = self.acquire('main', a.owner, a.release)
        keep = False
        try:
            with self.registry(a.owner):
                plans = list(self.all())
                self.check_members(plans)
                require(not any(x['claim'] for x in plans), 'Другой выпуск уже объединяется')
                p = self.load(a.release)
                require(p['lead'] == a.owner, 'Только ведущий куратор может получить мастер')
                state, details = self.inspect(p, force=True, inside=True)
                require(state == 'READY', state + ' — ' + ' | '.join(details))
                folder = safe(self.base / 'releases' / p['id'])
                if not p.get('returned'):
                    folder.mkdir(parents=True, exist_ok=False)
                else:
                    require(folder.is_dir(), 'Нет каталога предыдущей попытки')
                ticket = secrets.token_hex(16)
                claim_id = uuid.uuid4().hex
                c = dict(tag=tag, time=int(time.time()), master=a.master, id=claim_id,
                         proof=hashlib.sha256(ticket.encode()).hexdigest())
                p['claim'] = c
                attempt = safe(folder / claim_id)
                attempt.mkdir()
                info = [f"# {p['id']} · {claim_id}", 'Куратор ' + a.owner,
                        'Исходный мастер ' + a.master, 'Принято командами']
                for task in p['tasks']:
                    t = p['teams'][task]
                    info.append(f"- {task} · {t['team']} · {t['title']} · основа {t['base']} · "
                                f"accepted/{t['team']}/{t['version']}/package.zip · "
                                f"{t['package_sha256']} · {t['review_sha256']}")
                atomic(attempt / 'RELEASE.md', '\n'.join(info) + '\n')
                c['manifest'] = sha(attempt / 'RELEASE.md')
                self.save(p)
                keep = True
                return dict(attempt=claim_id, ticket=ticket, folder=str(attempt))
        finally:
            if not keep:
                self.release('main', tag)

    def settle(self, a):
        with self.registry(a.owner):
            p = self.load(a.release)
            c = p['claim']
            require(c and p['lead'] == a.owner and
                    secrets.compare_digest(c['proof'], hashlib.sha256(a.ticket.encode()).hexdigest()),
                    'Нет действующего права на объединение')
            self.check_lock('main', c['tag'])
            attempt = self.base / 'releases' / p['id'] / ident(c['id']).lower()
            receipt = safe(attempt / 'RESULT.md')
            require(not receipt.exists(), 'Итог уже существует, запись запрещена')
            if a.cmd in ('check', 'finish'):
                self.check_members(list(self.all()))
                require(sha(attempt / 'RELEASE.md') == c['manifest'], 'Изменился состав выпуска')
                # A stale warning never moves ownership. Finishing requires fresh explicit proof.
                fresh = dict(p, claim=dict(c, time=int(time.time())))
                state, details = self.inspect(fresh, force=True, inside=True)
                require(state == 'INTEGRATING', ' | '.join(details))
                if a.cmd == 'check':
                    require(c['master'] == a.master, 'Основа мастера изменилась. Требуется новое объединение')
                    c['time'] = int(time.time())
                    self.save(p)
                    return 'Проверены блокировка, основа и принятые пакеты'
                proof = attempt / 'integration.json'
                report = review(proof, dict(release=p['id'], attempt=c['id'], master=c['master'],
                                            tasks=p['tasks'], delivered=True), p['lead'], final=True)
                p['done'] = dict(time=int(time.time()), build_sha256=report['build_sha256'],
                                 attempt=c['id'], evidence_sha256=sha(proof))
                result = 'Включено в мастер · ' + report['build_sha256']
            else:
                p['returned'] = dict(time=int(time.time()), attempt=c['id'], reason=note(a.reason))
                result = 'Возвращено с объединения · ' + p['returned']['reason']
            p['claim'] = None
            self.check_lock('main', c['tag'])
            with receipt.open('x', encoding='utf-8', newline='\n') as out:
                out.write(result + '\n')
            try:
                self.check_lock('main', c['tag'])
                self.save(p)
            except Exception:
                if read(receipt) == result + '\n':
                    receipt.unlink()
                raise
            self.release('main', c['tag'])
            return result

    def snapshot(self):
        plans = list(self.all())
        self.check_members(plans)
        out = {}
        for p in plans:
            state, details = self.inspect(p)
            out[p['id']] = dict(lead=p['lead'], state=state, details=details,
                                expected=p['tasks'], teams={k: t['team'] for k, t in p['teams'].items()},
                                accepted=[k for k, t in p['teams'].items() if t['phase'] == 'accepted'])
        return out

    def scan(self, publish=False):
        try:
            batches = self.snapshot()
            error = None
        except ERRORS as e:
            batches, error = {}, str(e)
        if publish:
            by_lead = {}
            rows = ['# Координатор Raccoon City', '']
            if error is not None:
                rows.append('ATTENTION · ' + error)
            for rid, report in sorted(batches.items()):
                line = f"- {rid} · {report['lead']} · {report['state']} · " + ' | '.join(report['details'])
                rows.append(line)
                if report['state'] != 'DONE' or len(report['details']) > 1:
                    by_lead.setdefault(report['lead'], []).append(line)
            if not batches and not error:
                rows.append('Ожидание регистрации')
            changed(self.ctl / 'BOARD.md', '\n'.join(rows) + '\n')
            inbox = safe(self.ctl / 'inbox')
            leads = {batch['lead'] for batch in batches.values()}
            if error:
                # Only notify previously generated inboxes if the registry is unreadable.
                for existing in inbox.glob('*.md'):
                    if read(existing).startswith('<!-- RC coordinator '):
                        leads.add(ident(existing.stem))
            for lead in leads:
                lines = ['ATTENTION · ' + error] if error else by_lead.get(lead, ['Активных выпусков нет'])
                changed(inbox / (lead + '.md'), '\n'.join(lines) + '\n')
        return dict(error=error, releases=batches)

    @contextlib.contextmanager
    def single(self, key, wait=0):
        """Short OS lock for publishers, lifetime lock for the observer. Auto-released on crash."""
        path = safe(self.ctl / (key + '.lock'))
        path.parent.mkdir(parents=True, exist_ok=True)
        end = time.monotonic() + wait
        with path.open('a+b') as f:
            if os.name == 'nt':
                import msvcrt
                if f.tell() == 0:
                    f.write(b'0')
                    f.flush()
                f.seek(0)
            else:
                import fcntl
            while True:
                try:
                    if os.name == 'nt':
                        msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
                    else:
                        fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
                    break
                except OSError:
                    if time.monotonic() >= end:
                        raise BlockingIOError('Уже выполняется ' + key)
                    time.sleep(.05)
            yield

    def publish(self):
        with self.single('publish', wait=5):
            return self.scan(True)

    def running(self):
        try:
            with self.single('watch'):
                return False
        except BlockingIOError:
            return True

    def watch(self, interval):
        with self.single('watch'):
            flag = self.ctl / 'stop'
            safe(flag).unlink(missing_ok=True)
            idle = 0
            while not flag.exists():
                result = self.publish()
                if not result['error'] and all(r['state'] == 'DONE' for r in result['releases'].values()):
                    idle += 1
                    if idle >= 3:
                        break
                else:
                    idle = 0
                until = time.monotonic() + interval
                while not flag.exists() and time.monotonic() < until:
                    time.sleep(min(.5, max(0, until - time.monotonic())))
            flag.unlink(missing_ok=True)

    def start(self, interval=15):
        if self.running():
            return 'already-running'
        options = dict(stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if os.name == 'nt':
            options['creationflags'] = subprocess.CREATE_NO_WINDOW | subprocess.CREATE_NEW_PROCESS_GROUP
        else:
            options['start_new_session'] = True
        child = subprocess.Popen([sys.executable, '-B', '-X', 'utf8', str(Path(__file__).resolve()),
                                  '--root', str(self.base), 'watch', '--interval', str(interval)], **options)
        for _ in range(60):
            time.sleep(.05)
            if self.running():
                return 'running'
            if child.poll() is not None:
                break
        raise ValueError('Наблюдатель не запущен. Примените start в этой же области')

    def wait(self, rid, timeout):
        end = time.monotonic() + timeout
        while True:
            result = self.scan()
            if result['error']:
                raise ValueError(result['error'])
            report = result['releases'][rid]
            if report['state'] in ('READY', 'ATTENTION', 'DONE'):
                return report
            if time.monotonic() >= end:
                return dict(report, timeout=True)
            time.sleep(max(0, min(2, end - time.monotonic())))

def cli():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=DEFAULT, help='Общая область команд')
    parser.add_argument('--no-watch', action='store_true', help='Только для изолированных проверок')
    sub = parser.add_subparsers(dest='cmd', required=True)
    for name in ('plan', 'join', 'update', 'accept', 'claim', 'return', 'finish', 'status',
                 'scan', 'watch', 'start', 'stop', 'wait', 'check'):
        q = sub.add_parser(name)
        if name in ('watch', 'start'):
            q.add_argument('--interval', type=int, default=15)
        if name in ('watch', 'start', 'stop', 'status', 'scan'):
            continue
        q.add_argument('release', type=ident)
        if name == 'wait':
            q.add_argument('--timeout', type=int, default=600)
            continue
        q.add_argument('--owner', type=ident, required=True)
        if name == 'plan':
            q.add_argument('--tasks', nargs='+', type=ident, required=True)
            q.add_argument('--stale', type=int, help='Порог тишины в минутах')
        if name in ('join', 'update', 'accept'):
            q.add_argument('task', type=ident)
        if name == 'join':
            q.add_argument('--title', required=True)
            q.add_argument('--base', required=True, type=ident)
        if name in ('update', 'accept'):
            q.add_argument('--team', type=ident, required=True)
        if name == 'update':
            q.add_argument('--phase', choices=sorted(set(PHASES) - {'accepted'}), required=True)
            q.add_argument('--note', required=True)
        if name == 'accept':
            q.add_argument('--version', type=ident, required=True)
        if name in ('claim', 'check'):
            q.add_argument('--master', type=ident, required=True)
        if name in ('finish', 'return', 'check'):
            q.add_argument('--ticket', required=True)
        if name == 'return':
            q.add_argument('--reason', required=True)
    return parser.parse_args()


def run(a):
    co = Coordinator(a.root)
    if a.cmd == 'status':
        return co.scan()
    if a.cmd == 'scan':
        return co.publish()
    if a.cmd == 'wait':
        require(a.timeout >= 0, 'Укажите время ожидания в секундах')
        return co.wait(a.release, a.timeout)
    if a.cmd in ('watch', 'start'):
        require(1 <= a.interval <= 3600, 'Интервал от 1 до 3600 секунд')
        if a.cmd == 'watch':
            co.watch(a.interval)
            return {'observer': 'stopped'}
        return {'observer': co.start(a.interval)}
    if a.cmd == 'stop':
        if co.running():
            atomic(co.ctl / 'stop', 'stop\n')
            for _ in range(100):
                if not co.running():
                    break
                time.sleep(.05)
            require(not co.running(), 'Наблюдатель ещё завершает работу')
        return {'observer': 'stopped'}
    if a.cmd == 'claim':
        result = co.claim(a)
    elif a.cmd in ('return', 'finish', 'check'):
        result = co.settle(a)
    else:
        with co.registry(a.owner):
            result = co.edit(a)
    # Never lose the successful command receipt if a later refresh fails.
    output = dict(result=result)
    try:
        snapshot = co.publish()
        output['release'] = snapshot['releases'].get(a.release)
        if snapshot['error']:
            output['warning'] = snapshot['error']
        if not a.no_watch and a.cmd != 'finish':
            output['observer'] = co.start()
    except ERRORS as exc:
        output['warning'] = str(exc)
    return output


if __name__ == '__main__':
    try:
        answer = run(cli())
        print(encode(answer), end='')
        if answer.get('error') or answer.get('warning'):
            sys.exit(2)
    except ERRORS as exc:
        print(encode({'error': str(exc)}), file=sys.stderr)
        sys.exit(2)
