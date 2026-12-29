"""Restore the verified Windows game to a workspace or to a separate playable folder.
Python 3.11+. Offline. Never starts the game, follows links, or replaces an existing file.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import stat
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
INDEX = 'd51bab00e20605067dec3cfff1bc14be4fdd6c5adf8d4f98a9082c8b6e87bd14'
BUILD = 'b75f37a86124872aff7e31e71e2e74b110d3d4e98b4a642c4b1263512e6d38c3'


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def path_in(root, name):
    key = PurePosixPath(name)
    require(key.parts and not key.is_absolute() and '..' not in key.parts and
            key.as_posix() == name and '\\' not in name and ':' not in name, name)
    dest = root.joinpath(*key.parts)
    for p in (dest, *dest.parents):
        if p == root:
            break
        if os.path.lexists(p):
            attr = getattr(p.lstat(), 'st_file_attributes', 0)
            require(not (attr & stat.FILE_ATTRIBUTE_REPARSE_POINT) and not p.is_symlink(),
                    'Unexpected link: ' + str(p))
    require(dest.resolve().is_relative_to(root), name)
    return dest


def matches(path, size, digest):
    return path.is_file() and path.stat().st_size == size and sha(path) == digest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--files', type=Path, default=HERE, help='Folder with payload.json and payload/')
    parser.add_argument('--to', type=Path, default=HERE, help='Project root, or empty game directory with --play-only')
    parser.add_argument('--play-only', action='store_true', help='Extract just the 412 distributable runtime files')
    parser.add_argument('--verify', action='store_true', help='Verify an existing installation without writing')
    args = parser.parse_args()
    base = args.files.resolve(strict=True)
    target = args.to.resolve()
    index_path = path_in(base, 'payload.json')
    require(sha(index_path) == INDEX, 'Wrong or damaged backup index')
    index = json.loads(index_path.read_bytes())
    require(index['format'] == 1 and index['build'] == BUILD, 'Unexpected build')
    runtime = {'Game/' + n for n in index['runtime']}
    wanted = {k: (path_in(target, k[5:] if args.play_only else k), *v)
              for k, v in index['files'].items() if not args.play_only or k in runtime}
    require(len(wanted) == (412 if args.play_only else 596), 'Incomplete index')
    game = target if args.play_only else target / 'Game'
    require(not os.path.lexists(game / 'City.exe'), 'Old City.exe present. Choose a clean location.')
    missing = {}
    for key, (path, size, digest) in wanted.items():
        if os.path.lexists(path):
            require(matches(path, size, digest), 'Different existing file. Use a clean folder: ' + str(path))
        else:
            missing[key] = path
    if missing and args.verify:
        raise ValueError('Missing: ' + next(iter(missing)))
    if missing:
        target.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=target, prefix='.rc-restore-') as name:
            temp = Path(name)
            archive = temp / 'game.zip'
            with archive.open('xb') as out:
                for part, size, digest in index['parts']:
                    p = path_in(base, 'payload/' + part)
                    require(matches(p, size, digest), 'Missing or damaged part: ' + part)
                    with p.open('rb') as data:
                        shutil.copyfileobj(data, out)
            require(matches(archive, index['size'], index['archive']), 'Archive hash mismatch')
            with zipfile.ZipFile(archive) as z:
                require(sorted(z.namelist()) == sorted(index['files']), 'Unexpected archive contents')
                for i, key in enumerate(missing):
                    _, size, digest = wanted[key]
                    staged = temp / str(i)
                    require(z.getinfo(key).file_size == size, key)
                    with staged.open('xb') as dst, z.open(key) as src:
                        shutil.copyfileobj(src, dst)
                    require(matches(staged, size, digest), 'Bad file: ' + key)
            # Do not let an incomplete download or conflict overwrite another project.
            for i, (key, path) in enumerate(missing.items()):
                path.parent.mkdir(parents=True, exist_ok=True)
                require(path_in(target, path.relative_to(target).as_posix()) == path, key)
                with (temp / str(i)).open('rb') as src, path.open('xb') as dst:
                    shutil.copyfileobj(src, dst)
    for path, size, digest in wanted.values():
        require(matches(path, size, digest), 'Verification failed: ' + str(path))
    print('Verified', len(wanted), 'files. Restored', len(missing))
    print('Game:', game / 'Raccoon City.exe')
    print('SHA-256:', BUILD)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, zipfile.BadZipFile) as error:
        raise SystemExit('Restore stopped: ' + str(error))
