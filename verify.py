"""Verify the recovery snapshot offline. --routes and --rebuild only run inside a fresh copy."""
import argparse
import csv
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import tomllib

from restore import BUILD, path_in, require, sha

ROOT = Path(__file__).resolve().parent
REPORT = ROOT / 'work/team/runs/cerberus/unified'
GAME = ROOT / 'Game'
PROGRAM = 'Raccoon City.exe'
ROLES = {'rc_writer', 'rc_tester', 'rc_animator', 'rc_researcher', 'rc_developer', 'rc_motion_researcher'}


def load(p):
    return json.loads(p.read_bytes())


def check_files(base, entries):
    for name, digest in entries.items():
        p = path_in(base, name)
        require(p.is_file() and sha(p) == digest, 'Missing or changed file: ' + name)


def run(args, cwd=ROOT, env=None, report=False):
    result = subprocess.run(args, cwd=cwd, env=env, timeout=180, stdin=subprocess.DEVNULL,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    if result.returncode or report:
        print(result.stdout.decode('utf-8', 'replace')[-900:].strip())
    require(result.returncode == 0, 'Failed: ' + str(args[:4]))


def check_source(index):
    require(index['build'] == BUILD and index['format'] == 1, 'Wrong recovery index')
    check_files(ROOT, index['public'])
    profiles = {p.stem: p for p in (ROOT / '.codex/agents').glob('*.toml')}
    require(profiles.keys() == ROLES, 'Unexpected team profile list')
    for role, p in profiles.items():
        data = tomllib.loads(p.read_text(encoding='utf-8-sig'))
        require(data['name'] == role and data['developer_instructions'].strip(), role)
    print('Public files:', len(index['public']), 'verified. Team profiles:', len(profiles))
    run([sys.executable, '-B', '-X', 'utf8', 'tools/handoff.py', 'check'])
    print('Project handoff checks passed.')


def check_full(index):
    package = load(REPORT / 'package.json')['files']
    runtime = load(REPORT / 'release.json')['files']
    require(len(package) == 583 and len(runtime) == 412 and runtime[PROGRAM] == BUILD,
            'Wrong build or runtime')
    require(runtime.items() <= package.items(), 'Inconsistent runtime and source')
    require({p.name for p in GAME.iterdir() if p.suffix.lower() == '.exe'} == {PROGRAM},
            'Use a clean project with only Raccoon City.exe')
    check_files(GAME, package)
    check_files(ROOT, index['private_extras'])
    print('Verified 583 project files, including all 412 runtime files, and',
          len(index['private_extras']), 'private supporting files.')
    run([sys.executable, '-B', '-X', 'utf8', 'work/team/check.py', REPORT / 'plan.json',
         REPORT / 'qa/qa.json', GAME / PROGRAM], report=True)
    return package, runtime


def replay(package, runtime, rebuild):
    require(os.name == 'nt', 'The replay needs Windows x64')
    with tempfile.TemporaryDirectory(prefix='rc-check-') as name:
        tmp = Path(name)
        game = tmp / 'Game'
        inputs = package if rebuild else runtime
        for key in inputs:
            if key == PROGRAM and rebuild:
                continue
            dst = path_in(game, key)
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path_in(GAME, key), dst)
        exe = game / PROGRAM
        if rebuild:
            env = dict(os.environ, TEMP=str(tmp), TMP=str(tmp))
            run(['cmd.exe', '/d', '/c', 'build.cmd'], game, env)
            require(exe.is_file(), 'No executable from build.cmd')
            print('Compiled in an isolated folder. New EXE SHA-256:', sha(exe))
        else:
            require(sha(exe) == BUILD, 'Unexpected EXE')
        run([exe, '--test', '--out', tmp / 'tests'], game)
        with (REPORT / 'curator/final/routes.tsv').open(encoding='utf-8-sig') as f:
            reference = list(csv.DictReader(f, delimiter='\t'))
        for order, route in [('AB', 'hall-ab.txt'), ('BA', 'hall-ba9.txt')]:
            expected = [r for r in reference if r['story'] == order]
            require([r['slot'] for r in expected] == ['1', '2', '3'] and
                    expected[-1]['room'] == '200', 'Bad route reference')
            out = tmp / order
            run([exe, '--new', order, '--intro', '--input', REPORT / 'writer' / route,
                 '--out', out], game)
            require(sha(out / 'trace.tsv') == expected[0]['trace'], 'Trace mismatch: ' + order)
            for record in expected:
                slot = record['slot']
                save = game / 'saves' / order / (slot.zfill(2) + '.sav')
                require(sha(save) == record['sha256'], 'Save mismatch: ' + order + slot)
                run([exe, '--load', order, slot, '--input', GAME / 'tests/direct.txt',
                     '--out', tmp / ('load-' + order + slot)], game)
                require(sha(save) == record['sha256'], 'Save modified on load: ' + order + slot)
            print(order, 'matched the reference through the hall, steps:', expected[0]['ticks'],
                  'and 3 test saves verified and loaded.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--full', action='store_true', help='Also verify restored files and QA records')
    flags = parser.add_mutually_exclusive_group()
    flags.add_argument('--routes', action='store_true', help='Full check + two routes with the delivered Windows game')
    flags.add_argument('--rebuild', action='store_true', help='Full check + compile from source and run both routes')
    args = parser.parse_args()
    index = load(ROOT / 'RECOVERY.json')
    check_source(index)
    if args.full or args.routes or args.rebuild:
        package, runtime = check_full(index)
        if args.routes or args.rebuild:
            replay(package, runtime, args.rebuild)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        raise SystemExit('Verification stopped: ' + str(error))
