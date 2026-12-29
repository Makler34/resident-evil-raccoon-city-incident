from common import *
import importlib.util
def equal(a,b):
    if a!=b:raise AssertionError((str(a)[:210],str(b)[:210]))
def run():
    sources()
    old,links,earlier,op=before()
    M=out('mapping');L=out('links');E=out('evidence');H=out('review');A2=out('associations');AA=out('additional')
    # Use the stock checker on staged tables, without copying files into the live workspace.
    spec=importlib.util.spec_from_file_location('handoff',Path('tools/handoff.py'))
    h=importlib.util.module_from_spec(spec);spec.loader.exec_module(h)
    h.read_table=lambda s:rows(Q/Path(s).name)
    h.check_tables(j(A/'atlas-data.json'))
    equal(E[:len(earlier)],earlier)
    assert not (set(q['evidence_id']for q in E)-{s for q in M+L for s in q['evidence_ids'].split(',')})
    equal(set(q['atlas_id']for q in H),set(op))
    assert len(H)==136 and len(A2)==239 and len(M)==228 and len(L)==267
    assert all(r['mapping']=='verified' for r in A2+M)
    equal({(r['link_id'],k)for r in links for k in ('a_to_b','b_to_a')if r[k]=='unknown'},{(r['link_id'],r['direction'])for r in out('directions19')})
    equal(Counter(r[k]for r in L for k in ['a_to_b','b_to_a']),Counter(verified=15,partial=427,candidate=64,design=26,na=2))
    locs=Counter();visitmap={};ex=j(R3/"story/SLUS-00923/evidence.json")["external"]
    for r in E[len(earlier):]:
        t=r['game'];p=r['path'];l=r['locator']
        assert p and l and r['physical_id'] and r['conditions']
        if t=='CITY':
            f=Q/Path(p).name if p.startswith('work/v125-pass2/') else Path(p)
        else:
            assert r['commit']==pins[t[-1]]
            f=(R2 if t=='RE2'else R3)/p
            if l.startswith('/visits/'):
                if f not in visitmap:visitmap[f]=[u.get('r',u.get('scene'))for u in j(f)['visits']]
                assert visitmap[f][int(l.split('/')[-1])]==r['physical_id'],(r['evidence_id'],p,l)
            if l.startswith('/external/'):assert r['physical_id'] in ex
        assert f.is_file(),f
        locs[t]+=1
    print('new evidence paths and visit IDs',dict(locs))
    rr=out('resources');pp=out('portals');x=out('supplement')
    equal(Counter(r['game']for r in rr),Counter({'2':250,'3':130}))
    equal(Counter(r['game']for r in pp),Counter({'2':641,'3':356}))
    assert sum(int(r['doors'])for r in rr)==997 and not any(int(r['notes'])for r in rr)
    for k in ['src','dst']: assert {r[k]for r in pp}<={r['scene']for r in rr}
    assert len(set((p['game'],p['disc'],p['src'],p['pc']) for p in pp))==997
    ext=j(R3/'story/SLUS-00923/evidence.json')['external']
    assert len(ext)==14 and {r['scene']for r in x}==set(ext)
    assert len({q['src']+q['dst']for q in AA})==12 and len(AA)==21
    for z in rr:
        assert len(z['rdt_sha256'])==64
        if z['game']=='2':
            equal(j(R2/z['origin'])['resource']['sha256'],z['rdt_sha256'])
        elif z['scene']not in ext:
            equal(idx(rows(D/'rooms.tsv'),'scene')[z['scene']]['rdt_sha256'],z['rdt_sha256'])
    F=out("facts")
    for row in H:
        s=row['physical'].split(',')
        facts=[f for f in F if f['atlas_id']==row['atlas_id']]
        equal({q['scene']for q in facts},set(s))
        assert len(facts)==len(s)*(2 if row['game']=='2'else 1)
    runs=['leon_a-evacuation','claire_a-evacuation','leon_b-clear','claire_b-clear']
    for k,n in zip(runs,[242,258,235,243]):
        raw=j(R2/f'tools/re2_spatial/runtime/visits/{k}.json')['visits']
        assert len(out(k))==len(raw)==n
        for i,vv in enumerate(out(k)):
            q=raw[i]
            equal([vv['scene'],int(vv['frame']),json.loads(vv['xyz']),int(vv['cut']),int(vv['hp'])],[q['r'],q['frame'],q['pos'][:3],q['cut'],q['hp']])
    equal(sum(sum(int(r['count'])for r in out(k+'-live'))for k in runs),66720)
    # Precise map sides and source markers for the final ambiguous rooms.
    def code(p,lines,needles):
        s=(R2/p).read_bytes().decode('cp932','ignore').splitlines()
        for n,v in zip(lines,needles):assert v in s[n-1],(n,v)
    code('src/ST_SUB00.C',[2636,2638,2640,2652,2670,2674,2686,2693],['ROOM_400','MAP_PAGE_4_0','ROOM_401','MAP_PAGE_4_1','ROOM_505','COMMON_FLG_190','COMMON_FLG_99','ROOM_509'])
    code('Bio2/map/MAP_INFO.H',[121,136,145,146,156,157],['FLG_30B','FLG_30B','FLG_400','FLG_401_P7','FLG_400','FLG_401_P8'])
    code('Bio2/flag/FLAG_ITEM.H',[212,213],['193','194'])
    code('Bio2/flag/FLAG_SCENARIO.H',[99,150,151],['FLG_80','FLG_129','FLG_130'])
    for f,n in [('PLAYER.C',478),('SPL.C',646)]:code('src/'+f,[n],['SCENARIO_FLG_80'])
    value=next(r for r in j(S/'rooms/1/30B0.json')['conditions']['changes']if r['id']=='scd-5562')
    assert value['args']==dict(Bit=80,Flag=3,Operator=1)
    for k,fl in [('30B',193),('307',194)]:
        ins=[u['args']for u in j(S/f'rooms/2/{k}1.json')['items']['records']if u['args']['iItem']==24]
        assert ins and all(i['Item_flg']==fl and i['nItem']==6 for i in ins)
    equal([r['cut'] for r in out(runs[2]+'-live')if r['visit']=='45'],list('2364585'))
    for i,pc,cut,y in [(179,'5478','8',0),(183,'5446','0',-7200)]:
        q=out(runs[1])[i]
        equal((q['scene'],q['entry'],q['cut'],json.loads(q['xyz'])[1]),('401','400:'+pc,cut,y))
    equal([t['entry']for t in out(runs[2])[173:183]],['503:2026','506:3410','507:8466','506:3378','503:2058','504:7198','505:2906','509:6526','505:2996','600:5530'])
    d=j(R3/'consequences/SLUS-00923/measurements.json')
    equal([(t['room'],t['pos'][1],t['cut'],t['easy'])for t in (d['marks'][k] for k in ('R20Fstart','R20Ffirst','jump207'))],[('R20F',-14400,10,0),('R20F',0,6,0),('R207',-3600,18,0)])
    assert d['walks']['jump207']['source']=='R20Ffirst' and 40 in d['marks']['R20Ffirst']['flags']['3']
    print('mapping discriminators PASS')
    for k in ['visits3','windows3']:equal(sum(int(r['samples'])for r in out(k)),72541)
    lab=out('lab3');ct=out('contacts')
    assert len(lab)==106 and all(q['linked']==q['loaded']=='1'for q in lab)
    assert len(ct)==70 and all(r['transfer']==r['same_xyz']=='1'for r in ct)
    equal({(x['scene'],x['pc'])for x in ct},{(r['src'],r['pc'])for r in pp if r['first_pass']=='0'and r['src']!=r['dst']})
    equal(sum(int(x['same_cut'])for x in ct),60)
    for k in ('R109','R123'):
        t=j(Q/f'return-{k}.json')['tests'][-1]
        a=[v for v in t['trace'] if v.get('linked')]
        assert t['ok'] and a[0]['logical']==k and a[0]['xyz']!=a[-1]['xyz']
    for u in ['boutique','boutique-alt']:
        a=j(Q/(u+'.json'))
        equal(len(a),8 if u=='boutique'else 4)
        for t in a:
            assert t['hero'] in ('jill','carlos')
            if not t['insert']:
                assert t['ticks8']==-1 and t['first']['logical']==t['scene']
                continue
            assert t['inside']['logical']=='R10F' and t['inside']['linked'] and t['ticks8']>0
            assert [int(t['key']),1] in t['before']['bag']
            if u=='boutique':
                s=t['tests'][-1]
                assert s['moved']['logical']==s['landing']['logical']==t['scene']==t['back']
                assert s['moved']['linked'] and s['moved']['xyz']!=s['ready']['xyz']
                equal(s['landing']['xyz'],[-3272,-1800,-6874])
                equal(t['inside']['doors'][0],'0@44' if t['scene']=='R106'else '0@88')
            else:assert t['inside']['xyz']==[-20862,0,-17696] and not t.get('back')
    a=j(Q/'confirmed.json');q=j(Q/'zero.json')
    equal(a['source_sha'],sha((R3/'campaign/SLUS-00923/routes/main.txt').read_bytes()))
    equal(a['visits'],'R112 R111 R125 R124 R21A R218 R200 R201 R21B'.split())
    equal(a['health'],[138,138,138,116])
    equal([next(b[1] for b in s['bag']if b[0]==6) for s in q['setup']],[4,3,2,1,0])
    equal(a['formation'],q['formation'])
    for o in a['formation']:
        ang=o['yaw']*2*math.pi/4096
        dots=[(t,math.cos(ang)*(p[0]-o['xyz'][0])-math.sin(ang)*(p[2]-o['xyz'][2])) for _,t,hp,p,_ in o['actors'] if hp>0]
        assert sum(t==20 and d>0 for t,d in dots)==3 and any(t==52 and d<0 for t,d in dots)
        assert [6,0] in o['bag'] and o['logical']=='R112'
    assert [51,1] in a['office']['bag']and [6,0]in a['office']['bag'] and not a['office']['actors']
    assert min(t['hp'] for t in j(Q/'continuation.json')['continuation']if t['logical']=='R200')<0
    print('runtime comparisons PASS')
    test=Q/'tests'
    assert all(v[-1]==0 for v in j(test/'run.json')) and set(v[0]for v in j(test/'run.json'))==set("handoff-before re2 tests2 import spatial story runtime audit tests3 short rules full".split())
    equal((test/'rules.tsv').read_bytes(),(test/'rules125.tsv').read_bytes())
    equal(len(rows(test/'rules125.tsv')),44322)
    assert len(out('conditional-model'))==1577
    for s,cnt in [('full',12288),('short',48),('replay125',12288)]:
        raw=txt(test/(s+'.log'));t=json.loads(raw[raw.index('{'):])
        assert t['count']==cnt and not t['differences']
        if s=='full':prev=t
        if s=='replay125':equal(t,prev)
    assert 'PASS no runtime errors'in txt(test/'browser125.log')
    f=Q/'Raccoon-City-1.25.html'
    equal(sha(Path('atlas/Raccoon-City.html').read_bytes()),'f99c9c34d0bcc6e388b891eb1b4dac54dd71904a8227141ff8a0ad74e6f365b5')
    assert sha(f.read_bytes()) in txt(Q/'replay125.cjs')and sha(f.read_bytes())in txt(Q/'rules125.cjs')
    dd=json.loads(txt(f).split('const DATA=',1)[1].splitlines()[0][:-1])
    equal(set(dd['rooms']),set(t['atlas_id']for t in M))
    equal(set(e['id']for e in dd['edges']),set(t['link_id']for t in L))
    equal(sum('ps1Review'in e for e in dd['edges']),19)
    for r in M:
        ps=dd['rooms'][r['atlas_id']]['ps1']
        assert ps['checked'] and ps['note']==r['notes']
        equal(ps['ids'],[k for t in A2 if t['atlas_id']==r['atlas_id']for k in t['physical'].split(',')])
    equal(sum(map(len,dd['ps1']['actual'].values())),997)
    print('tests, city model, atlas PASS',sha(f.read_bytes()))
if __name__=='__main__':run()
