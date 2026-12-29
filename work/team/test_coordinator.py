"""Independent temporary release examples. Never touch the live registry or Game."""
import json
import subprocess
import sys
import tempfile
import time
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch

import coordinator as rc


class ReleaseTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix='rc-coord-')
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name).resolve()
        self.c = rc.Coordinator(self.base)
        self.cmd = [sys.executable, '-B', '-X', 'utf8', rc.__file__, '--root', str(self.base)]

    def call(self, *args):
        with patch.object(sys, 'argv', [rc.__file__, '--root', str(self.base), '--no-watch', *args]):
            return rc.run(rc.cli())

    def plan(self, *tasks):
        self.call('plan', 'R1', '--owner', 'lead', '--tasks', *tasks)

    def join(self, task):
        return self.call('join', 'R1', task, '--owner', task, '--title', 'Работа ' + task,
                         '--base', 'V1')['result']

    def update(self, task, team, phase):
        return self.call('update', 'R1', task, '--team', team, '--owner', task,
                         '--phase', phase, '--note', 'Краткая передача')

    def make(self, task, team):
        self.update(task, team, 'testing')
        folder = self.base / 'accepted' / team / 'V2'
        folder.mkdir(parents=True)
        with zipfile.ZipFile(folder / 'package.zip', 'x') as z:
            z.writestr('change.txt', task)
        review = dict(release='R1', team=team, task=task, base='V1', version='V2',
                      package_sha256=rc.sha(folder / 'package.zip'),
                      author='DEV', tester='QA', curator=task, qa='PASS',
                      decision='ACCEPTED', open=[], evidence='Итоги независимой проверки')
        rc.atomic(folder / 'review.json', rc.encode(review))
        return folder

    def accept(self, task, team):
        self.call('accept', 'R1', task, '--team', team, '--owner', task, '--version', 'v2')

    def state(self):
        return self.c.scan()['releases']['R1']['state']

    def ready(self):
        self.plan('A')
        team = self.join('A')
        path = self.make('A', team)
        self.accept('A', team)
        self.assertEqual(self.state(), 'READY')
        return path

    def claim(self):
        return self.call('claim', 'R1', '--owner', 'lead', '--master', 'v1')['result']

    def test_explicit_roster_and_second_team(self):
        a = self.join('A')
        self.make('A', a)
        self.accept('A', a)
        self.assertEqual(self.state(), 'WAITING')
        # With no initial plan the first owner becomes the release lead.
        with self.assertRaises(ValueError):
            self.plan('A', 'B')
        self.call('plan', 'R1', '--owner', 'A', '--tasks', 'A', 'B')
        with self.assertRaises(ValueError):
            self.call('plan', 'R1', '--owner', 'A', '--tasks', 'A')
        with self.assertRaises(ValueError):
            self.call('claim', 'R1', '--owner', 'A', '--master', 'V1')
        b = self.join('B')
        self.assertNotEqual(a, b)
        self.make('B', b)
        self.accept('B', b)
        self.assertEqual(self.c.wait('R1', 0)['state'], 'READY')
        inbox = self.base / 'coordinator/inbox/A.md'
        self.assertIn('READY', rc.read(inbox))
        mtime = inbox.stat().st_mtime_ns
        self.c.publish()
        self.assertEqual(mtime, inbox.stat().st_mtime_ns)
        self.assertFalse(self.c.main.exists())

    def test_roles_and_tamper(self):
        self.plan('A')
        a = self.join('A')
        p = self.make('A', a)
        original = rc.data(p / 'review.json')
        for change in (dict(tester='dev'), dict(qa='FAIL'), dict(decision='PENDING'),
                       dict(open=['bug']), dict(team='OTHER'), dict(evidence='')):
            rc.atomic(p / 'review.json', rc.encode(dict(original, **change)))
            with self.assertRaises(ValueError):
                self.accept('A', a)
        rc.atomic(p / 'review.json', rc.encode(original))
        self.accept('A', a)
        with (p / 'package.zip').open('ab') as f:
            f.write(b'changed')
        self.assertEqual(self.state(), 'ATTENTION')
        with self.assertRaises(ValueError):
            self.claim()
        self.assertFalse(self.c.main.exists())

    def test_no_unowned_edit(self):
        self.plan('A')
        a = self.join('A')
        with self.assertRaises(ValueError):
            self.join('A')
        with self.assertRaises(ValueError):
            self.update('A', 'T-INVALID', 'testing')
        with self.assertRaises(ValueError):
            self.call('plan', 'R2', '--owner', 'lead', '--tasks', 'A')
        p = self.base / 'registry' / a / 'STATUS.md'
        p.write_text('foreign')
        with self.assertRaises(ValueError):
            self.update('A', a, 'testing')
        self.assertEqual(p.read_text(), 'foreign')
        self.assertEqual(self.state(), 'ATTENTION')

    def test_timeout_interruption_and_pause(self):
        self.plan('A')
        a = self.join('A')
        with patch.object(rc.time, 'time', return_value=time.time() + 3700):
            self.assertEqual(self.state(), 'ATTENTION')
        self.update('A', a, 'paused')
        self.assertEqual(self.state(), 'WAITING')
        self.update('A', a, 'interrupted')
        self.assertEqual(self.state(), 'ATTENTION')
        with self.assertRaises(ValueError):
            self.claim()
        self.update('A', a, 'working')
        self.assertEqual(self.state(), 'WAITING')

    def test_parallel_claims(self):
        self.ready()
        cmd = self.cmd + ['--no-watch', 'claim', 'R1', '--owner', 'LEAD', '--master', 'V1']
        children = [subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE) for _ in range(4)]
        results = [p.communicate(timeout=20) for p in children]
        self.assertEqual(sorted(p.returncode for p in children), [0, 2, 2, 2])
        result = next(json.loads(out)['result'] for out, _ in results if out)
        self.assertEqual(self.state(), 'INTEGRATING')
        with self.assertRaises(ValueError):
            self.call('return', 'R1', '--owner', 'LEAD', '--ticket', 'invalid', '--reason', 'error')
        self.assertTrue(self.c.main.exists())
        self.call('return', 'R1', '--owner', 'LEAD', '--ticket', result['ticket'], '--reason', 'review')
        self.assertFalse(self.c.main.exists())

    def test_integration_and_terminal_state(self):
        self.ready()
        c = self.claim()
        check = ('check', 'R1', '--owner', 'LEAD', '--ticket', c['ticket'], '--master')
        with self.assertRaises(ValueError):
            self.call(*check, 'V2')
        self.assertEqual(self.call(*check, 'V1')['release']['state'], 'INTEGRATING')
        finish = ('finish', 'R1', '--owner', 'LEAD', '--ticket', c['ticket'])
        with self.assertRaises(ValueError):
            self.call(*finish)
        proof = dict(release='R1', attempt=c['attempt'], master='V1', tasks=['A'], delivered=True,
                     qa='PASS', decision='ACCEPTED', open=[], author='DEV', tester='QA',
                     curator='LEAD', evidence='Совместный прогон', joint_tests='PASS', build_sha256='a'*64)
        rc.atomic(Path(c['folder']) / 'integration.json', rc.encode(proof))
        extra = self.c.main / 'other.txt'
        extra.write_text('keep')
        with self.assertRaises(ValueError):
            self.call(*finish)
        self.assertIsNotNone(self.c.load('R1')['claim'])
        self.assertFalse((Path(c['folder']) / 'RESULT.md').exists())
        self.assertEqual(extra.read_text(), 'keep')
        extra.unlink()
        self.call(*finish)
        self.assertEqual(self.state(), 'DONE')
        (Path(c['folder']) / 'integration.json').write_text('{}')
        self.assertEqual(self.c.publish()['releases']['R1']['state'], 'DONE')
        self.assertIn('ATTENTION', rc.read(self.c.ctl / 'inbox/LEAD.md'))
        with self.assertRaises(ValueError):
            self.claim()
        self.assertFalse(self.c.main.exists())

    def test_bad_ids_and_corrupt_state(self):
        for name in ('..', '../other', 'NUL', 'C:\\Game', 'A/B', '.'):
            with self.assertRaises(ValueError):
                rc.ident(name)
        self.ready()
        self.c.plan_file('R1').write_text('{}')
        self.assertTrue(self.c.publish()['error'])
        self.assertIn('ATTENTION', rc.read(self.c.ctl / 'BOARD.md'))
        with self.assertRaises((KeyError, ValueError)):
            self.claim()
        self.assertFalse(self.c.main.exists())


if __name__ == '__main__':
    unittest.main(verbosity=2)
