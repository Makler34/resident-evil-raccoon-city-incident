from common import *
live='--snapshot'not in sys.argv and '--make' not in sys.argv
def readall():
    for path in sorted(Q.rglob('*')):
        if path.is_file()and path!=Q/'sha256.tsv'and '__pycache__'not in path.parts:
            b=path.read_bytes()
            yield dict(file=path.relative_to(Q).as_posix(),size=str(len(b)),sha256=sha(b))
files=list(readall())
if '--make'in sys.argv:
    assert not (Q/'sha256.tsv').exists()
    tab('sha256.tsv',files)
assert files==out('sha256')
print('files',len(files),'bytes',sum(int(r['size'])for r in files))
def same(a,b):assert a.read_bytes()==b.read_bytes(),(a,b)
target=Q/'Raccoon-City-1.25.html'
digest=sha(target.read_bytes())
assert digest=='72a936033cf72f18688fb480fd505590e90ecae8d72202c8a6866542334727f2'
assert sha(Path('atlas/Raccoon-City.html').read_bytes())=='f99c9c34d0bcc6e388b891eb1b4dac54dd71904a8227141ff8a0ad74e6f365b5'
data=json.loads(txt(target).split('const DATA=',1)[1].splitlines()[0][:-1])
assert len(data['rooms'])==228 and len(data['edges'])==267
ds={v['id']:v['ps1Review']for v in data['edges']if v.get('ps1Review')}
assert len(ds)==19 and all(t['status']=='verified'for t in ds.values())
assert set(k for k,t in ds.items()if t['verdict']=='stock_no_return')==set(ids)
assert len(out('new-evidence'))==18 and len(out('evidence'))==7616
assert out('evidence')==src('evidence')+out('new-evidence')
same(Q/'mapping.tsv',P/'mapping.tsv')
for t,u in zip(src('links'),out('links'),strict=True):
    if t['link_id']in ids:
        assert {k for k in u if u[k]!=t[k]}=={'b_to_a','evidence_ids','notes'}
        assert t['b_to_a']=='partial'and u['b_to_a']=='verified'
    else:assert t==u
assert len(out('modes'))==664 and len(out('policy-125'))==166 and not any(r['failure']for r in out('policy-125'))
assert len(out('route-check'))==177 and Counter(r['actor']for r in out('route-check')if r['path']=='E19>E21>E18'and r['ok']=='1')==Counter(LA=4,LB=4,CA=4,CB=4)
assert len(out('loops'))==4 and len(out('messages'))==4 and all(r['pointer']==r['expected']for r in out('messages'))
assert len(out('addresses'))==9 and all(r['direct']=='0'for r in out('addresses'))
assert len(out('decomp'))==21
for r in out('new-evidence'):
    assert (Q/Path(r['path']).name).is_file()
assert sum(int(r['outgoing'])for r in out('areas'))==534
assert sum(int(r['directions_verified'])for r in out('areas'))==19
assert sum(int(r['directions_partial'])for r in out('areas'))==423
tests=Q/'tests'
for name in ['rules-release','replay-release','guard125-orig','guard125-mix','policy-125','route-check']:
    assert digest in txt(Q/(name+'.cjs')),name
same(tests/'rules-release.tsv',V/'rules.tsv')
def grid(n):
    s=txt(tests/n)
    assert '\x00' not in s
    return json.loads(s[s.index('{'):])
g=grid('replay-release.log')
assert g==grid('full.log') and g['count']==12288 and not g['differences']
assert sum(v['finish'] for v in g['cases'].values())==7496
for v in ['n: 228, v: 271, errors: []','PASS 4 scenarios via E21','PASS no runtime errors']:assert v in txt(tests/'browser125.log'),v
print('completed data and rules',digest)
if live:
    for dest,s in [(W/'links.tsv','links.tsv'),(W/'evidence.tsv','evidence.tsv'),(W/'mapping.tsv','mapping.tsv'),(W/'donors/bridges.tsv','bridges.tsv'),(W/'donors/audit.json','donors-audit.json'),(Path('atlas')/target.name,target.name)]:same(dest,Q/s)
    for name in ['REPORT.md','REPRODUCE.md']:
        for link in re.findall(r'\]\(([^)]+)\)',txt(Q/name)):
            assert (Q/link).is_file(),link
    assert txt(Q/'JOURNAL.md').strip()in txt(W/'PROGRESS.md')
    print('live files, report links and progress OK')
