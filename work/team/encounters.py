"""Register new scene actors for research. This inventory never certifies a matching animation."""
from pathlib import Path
import argparse, csv
from collections import defaultdict

def records(path):
    with path.open(encoding='utf-8-sig',newline='') as stream:
        yield from csv.DictReader(stream,delimiter='\t')

def declarations(path,names):
    rows={}
    for line in path.read_text(encoding='utf-8-sig').splitlines():
        room,pc,*fields=map(int,line.split())
        key=f'R{room:03X}.{pc}'
        if key in rows:raise ValueError(f'duplicate declaration {key}')
        rows[key]=dict(zip(names.split(),fields,strict=True))
    return rows

def report(data,research,logs,dest):
    ref={}
    for row in records(research/'instances.tsv'):
        if row['id'] in ref:raise ValueError('duplicate research record '+row['id'])
        ref[row['id']]=row
    appearances=defaultdict(list)
    for name in ('appearances.tsv','appearances-extra.tsv'):
        path=research/name
        if name=='appearances-extra.tsv' and not path.exists():continue
        for row in records(path):
            appearances[row['id']].append(row)
    spawn=declarations(data/'spawns.tsv','slot type floor x y z yaw bit')
    variant=declarations(data/'variants.tsv','type variant state add_dir')
    if not ref or not spawn:raise ValueError('empty actor catalog')
    observed=defaultdict(set)
    problems=defaultdict(set)
    for index,path in enumerate(logs):
        identities=set()
        for row in records(path):
            identity=tuple(int(row[k]) for k in ('slot','type','variant'))
            key=row['id']
            if (row['visit'],key,identity) in identities:continue
            identities.add((row['visit'],key,identity))
            observed[key].add(f"{index+1}/{row['order']}/{row['visit']}/{row['tick']}/"+'/'.join(map(str,identity)))
            expected=ref.get(key,{})
            if any(expected.get(k)!=str(v) for k,v in zip(('slot','type','variant'),identity)):
                problems[key].add('UNREVIEWED_LIVE_INSTANCE')
        if not identities:raise ValueError('empty encounter log '+str(path))
    keys=spawn.keys()|ref.keys()|variant.keys()|observed.keys()|appearances.keys()
    known_types={int(row['type']) for row in ref.values()}
    for key in keys:
        for name,table in [('spawn',spawn),('variant',variant)]:
            if key not in table:problems[key].add('MISSING_'+name.upper());continue
            row=table[key]
            if row['type'] not in known_types:problems[key].add('NEW_TYPE')
            if key not in ref:problems[key].add('NEW_INSTANCE');continue
            for k,value in row.items():
                if int(ref[key][k],0)!=value:problems[key].add('CHANGED_'+k.upper())
        for a in appearances[key]:
            r=ref.get(key,{})
            # The signed partner slot in the scene table is the last
            # entry in the 16-element PS1 actor pool.
            slot='15' if r.get('slot')=='-1' and r.get('group')=='brad' else r.get('slot')
            if a['slot']!=slot or a['type']!=r.get('type'):
                problems[key].add('UNREVIEWED_REFERENCE')
        if observed[key] and not appearances[key]:problems[key].add('NEEDS_REFERENCE')
    def order(k):
        return (not bool(problems.get(k)),min((int(a['first_valid']) for a in appearances[k]),default=10**9),k)
    with dest.open('x',encoding='utf-8',newline='') as fp:
        out=csv.writer(fp,delimiter='\t',lineterminator='\n')
        out.writerow('id owner inventory issues scope group slot type variant condition ps_visit_valid_draw_move_death win_log_order_visit_tick_slot_type_variant'.split())
        for key in sorted(keys,key=order):
            r=ref.get(key,{})
            live=spawn.get(key,{})|variant.get(key,{})
            timings=['/'.join(x[k] for k in ('visit','first_valid','draw_candidate','move_candidate','death_observed')) for x in appearances[key]]
            out.writerow([key,'rc_researcher','REVIEW' if problems.get(key) else 'INDEXED',
                          ','.join(sorted(problems.get(key,()))) or '-',r.get('status','?'),r.get('group','?'),
                          *[live.get(k,'?') for k in ('slot','type','variant')],r.get('condition','?'),
                          ';'.join(timings) or '-',';'.join(sorted(observed[key])) or '-'])
    print(f'{len(keys)} declarations, {sum(bool(v) for v in observed.values())} seen in Windows, {sum(bool(v) for v in problems.values())} require research')
    return 1 if any(problems.values()) else 0

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('data',type=Path)
    p.add_argument('research',type=Path)
    p.add_argument('dest',type=Path)
    p.add_argument('logs',nargs='*',type=Path)
    a=p.parse_args()
    raise SystemExit(report(a.data,a.research,a.logs,a.dest))
