from common import *
m,L,ev,OP=before()
P=out('portals')
ov=out('overlap')
names=idx(m,'atlas_id')
# Collapse only for matching topology. A room name is never used to generate a physical edge.
# Repeated variants are joined by camera vectors, lock/door equivalence or repeated addresses.
families={
'2':'504,506,509,600,606 608,611',
'3':'R102,R11D R103,R11E R104,R11F R105,R120 R106,R121 R108,R122 R109,R123 R10A,R124 R110,R125 R20C,R215 R20E,R217 R210,R219 R300,R310 R301,R302,R30F,R317 R303,R30D R304,R30E,R316 R305,R311 R306,R312 R307,R313 R308,R314 R309,R315 R400,R417 R411,R415'}
zones={'2':'B09,B11 C05,C06 C14,C31 C17,C24 C15,C32 D08,E14,E35 E22,E26','3':'F23,F24 F29,F46 F33,F34 F36,F38 H05,H08 J10,J02 J15,J26 J24,J30'}
# E18/E19 are not pinned. F42 anchors the substation. Anchor facts are explicit and replaceable.
anchors={'2':{'A06':'101','A07':'103','C14':'401','C15':'403','E09':'610','E16':'608','E30':'700'},
         '3':{'B10':'R111','B18':'R114','F01':'R10D','F12':'R105','F17':'R218','F36':'R20F','F42':'R214','H07':'R304','I04':'R408','I07':'R406','J10':'R510','J17':'R50E','J31':'R509'}}
def groups(text):
    return {k:g for g in text.split()for k in g.split(',')}
def compute(g,pins):
    phys=groups(families[g])
    atlas=groups(zones[g])
    a=lambda k:atlas.get(k,k)
    b=lambda k:phys.get(k,k)
    native=defaultdict(set); model=defaultdict(set)
    for r in P:
        if r['game']!=g:continue
        x,y=b(r['src']),b(r['dst'])
        if x!=y:native[x].add(y);native[y].add(x)
    for r in L:
        if g not in r['g'] or r['kind'] not in ('base','xref'):continue
        x,y=a(r['a']),a(r['b'])
        if x!=y:model[x].add(y);model[y].add(x)
    # Necessary conditions only. One-to-one matching of neighbours by augmenting paths.
    def supports(v,k):
        assigned={}
        def dfs(n,seen):
            for z in sorted((choices[n]&native[k])-seen):
                seen.add(z)
                if z not in assigned or dfs(assigned[z],seen):
                    assigned[z]=n
                    return True
            return False
        return all(dfs(n,set())for n in sorted(model[v],key=lambda t:(len(choices[t]),t)))
    choices={k:{x for x in native if len(native[x])>=len(model[k])}for k in model}
    for k,i in pins.items():
        assert b(i)in choices[a(k)],(g,k,i)
        choices[a(k)]={b(i)}
    iterations=0
    while True:
        singles={next(iter(y))for y in choices.values()if len(y)==1}
        assert len(singles)==sum(len(y)==1 for y in choices.values()),[i for i in Counter(next(iter(y)) for y in choices.values() if len(y)==1).items()if i[1]>1]
        changed=False
        for k in sorted(model):
            s=choices[k]
            nxt={z for z in (s-singles if len(s)>1 else s) if supports(k,z)}
            if not nxt:raise AssertionError((g,k,s,model[k],[(x,choices[x])for x in model[k]if len(choices[x])<4]))
            changed|=nxt!=s
            choices[k]=nxt
        if not changed:break
        iterations+=1
    return {k:(a(k),choices[a(k)],model[a(k)],iterations) for x in model for k in x.split(',')}
if __name__=='__main__':
    data=[]
    for g in '23':
        blank=compute(g,{})
        pinned=compute(g,anchors[g])
        for a,(unit,opts,neighbors,it)in pinned.items():
            ref=set(ass[g,a]['physical'].split(','))
            if a=='C24':ref={'400'}
            if a=='J02':ref={'R510'}
            if a=='F38':ref={'R20F'}
            assert any(ref<=set(c.split(','))for c in opts),(a,ref,opts)
            data.append(dict(game=g,atlas_id=a,open_before=int(a in OP),unit=unit,neighbors='|'.join(sorted(neighbors)),without_pins=len(blank[a][1]),without_names='|'.join(sorted(blank[a][1])),pin=anchors[g].get(a,''),remaining=len(opts),options='|'.join(sorted(opts)),iterations=it))
        print(g,len(blank),Counter(len(x[1]) for x in blank.values()),Counter(len(x[1])for x in pinned.values()))
    tab('graph.tsv',data)
