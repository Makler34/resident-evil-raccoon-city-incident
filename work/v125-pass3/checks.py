from common import *
target=Q/'Raccoon-City-1.25.html'
tests=Q/'tests'
tests.mkdir(exist_ok=True)
digest=sha(target.read_bytes())
def run(name,cmd):
    print(name,flush=True)
    with (tests/(name+'.log')).open('wb')as f:
        x=subprocess.run(cmd,stdout=f,stderr=subprocess.STDOUT)
    if x.returncode:
        print(txt(tests/(name+'.log'))[-990:]);raise SystemExit(x.returncode)
def node(name,program,argv):
    file=Q/(name+'.cjs')
    file.write_text(program,encoding='utf8')
    run(name,['node',str(file),*argv])
def guard(program):return program.replace('f99c9c34d0bcc6e388b891eb1b4dac54dd71904a8227141ff8a0ad74e6f365b5',digest).replace("join(root, 'atlas', 'Raccoon-City.html')","join(__dirname, 'Raccoon-City-1.25.html')").replace("path.join(root,'atlas/Raccoon-City.html')","path.join(__dirname,'Raccoon-City-1.25.html')")
if sys.argv[1]=='core':
    node('rules-release',guard(txt(V/'rules.cjs')),['.',str(tests/'rules-release.tsv')])
    assert (tests/'rules-release.tsv').read_bytes()==(V/'rules.tsv').read_bytes()
    node('replay-release',guard(txt(Path('tools/replay.cjs'))),['--full'])
    def grid(p):
        t=txt(tests/p)
        return json.loads(t[t.index('{'):])
    assert grid('full.log')==grid('replay-release.log')
    print(digest,'PASS')
elif sys.argv[1]=='browser':
    a=txt(V/'browser-test.cjs')
    body=a.split('const put=async id=>')[0]+txt(Q/'browser.js')+'\n ensure(!er.length'+a.split(' ensure(!er.length',1)[1]
    node('browser125',body,[str(target)])
    print(txt(tests/'browser125.log')[-900:])
