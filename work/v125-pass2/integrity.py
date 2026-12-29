from common import *
live='--snapshot'not in sys.argv and '--make' not in sys.argv
def readall():
    for path in sorted(Q.rglob('*')):
        if path.is_file()and path!=Q/'sha256.tsv'and '__pycache__'not in path.parts:
            b=path.read_bytes()
            yield dict(file=path.relative_to(Q).as_posix(),size=str(len(b)),sha256=sha(b))
if '--make' in sys.argv:
    assert not (Q/'sha256.tsv').exists()
    tab('sha256.tsv',readall())
actual=list(readall())
assert actual==out('sha256')
print('files',len(actual),'bytes',sum(int(r['size'])for r in actual),'manifest',sha((Q/'sha256.tsv').read_bytes()))
if live:
    assert Q.resolve()==(W/'v125-pass2').resolve()
    for n in base[:3]:
        assert (W/n).read_bytes()==(Q/n).read_bytes(),n
    for p in (Q/'donors').glob('*'):
        if p.is_file():assert p.read_bytes()==(W/'donors'/p.name).read_bytes(),p.name
    assert (Q/'Raccoon-City-1.25.html').read_bytes()==Path('atlas/Raccoon-City-1.25.html').read_bytes()
    assert txt(Q/'log-entry.md').strip() in txt(W/'PROGRESS.md')
    for f in [Q/'REPORT.md',Q/'REPRODUCE.md',W/'donors/REPORT.md']:
        for link in re.findall(r'\]\(([^)]+)\)',txt(f)):
            if link.startswith(('http','#','mailto:')):continue
            assert (f.parent/link.split('#')[0]).exists(),(f,link)
    print('live files, report links and progress OK')
