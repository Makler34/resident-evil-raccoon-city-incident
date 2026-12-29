"""Additional independent check of SLUS-00923 St_mix_select, status.c:1836..1859.
Run after pairs_test.py. The generic table report is preserved as written.
Input order: a, count, b, count, reverse, enhanced, double, xp, skill, equipped, same cell.
Output: ok; a, count, infinite; b, count, infinite; equipped; unchanged on failure;
four ammo experience counters. No mine is active in this inventory test.
"""
import csv,hashlib,json,sys
from pathlib import Path
import pairs_test as source

def verify(raw):
 record=json.loads((raw/'counts.json').read_text('utf8'))
 if record['script']!=source.sha(Path(source.__file__)):raise ValueError('Different table observer')
 with (raw/'results.tsv').open(encoding='utf8',newline='')as f:
  failures=list(csv.DictReader(f,delimiter='\t'))
 cases=list(source.inputs())
 if len(cases)!=record['tests'] or len(failures)!=record['mismatch']:raise ValueError('Incomplete table run')
 # Check EVERY 12+28 case, both empty and full, including the ones that agree with the table.
 actual={int(r['case']):tuple(map(int,r['actual'].split()))for r in failures}
 mismatch=[];checks=[]
 for i,(label,k,args,expected)in enumerate(cases):
  a,n,b,m,rev,advanced,twice,xp,skill,equip,move=args
  observed=actual.get(i,expected)
  if k==0 and a==12 and b==28:
   if n:expected=(0,12,n,0,28,m,0,equip,1,0,0,0,0)
   checks.append({'case':i,'magazine':n,'rounds':m,'reverse':rev,'must_accept':not n,'accepted':bool(observed[0]),'exact':observed==expected})
  if observed!=expected:mismatch.append(i)
 result={'table_difference_count':len(failures),'loaded_mine_thrower':checks,'total':len(cases),
         'differences_with_preconditions':len(mismatch),'unexpected':mismatch,
         'observer':source.sha(Path(__file__)),'raw':source.sha(raw/'results.tsv'),'summary':source.sha(raw/'counts.json')}
 if len(checks)!=12:raise ValueError('Incomplete Mine Thrower coverage')
 (raw/'preconditions.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
 print('St_mix_select',len(checks),'pairs with full rules',len(cases),'unexpected',len(mismatch))
 return int(bool(mismatch))
if __name__=='__main__':sys.exit(verify(Path(sys.argv[1])))
