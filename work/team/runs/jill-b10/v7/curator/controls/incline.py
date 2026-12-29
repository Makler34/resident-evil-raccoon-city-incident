"""Independent floor checks, in a new directory. No interactive profile is read.
python -B incline.py GAME_COPY OUT
"""
import sys,tempfile,hashlib,csv,concurrent.futures as cf
from pathlib import Path
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parents[2]/'v5/checks'))
from journeys import run,install,sha,need
from first_play import save
def check(game,out,story):
    tape=here/'incline/slope.txt'
    with tempfile.TemporaryDirectory(dir=out)as tmp:
        tmp=Path(tmp);app=tmp/'game'
        install(game,app)
        rows=run(app,tmp/'raw','--new',story,'--intro','--input',tape)
        seq=rows[12997:]
        need(seq and all(r['room']=='108'for r in seq),story,'did not reach R108')
        key='tick room cut x y z yaw hp keys mode pose page event'.split()
        save(out/(story+'.tsv'),key,[[r[k]for k in key]for r in seq])
        edge=[]
        for i,row in enumerate(seq):
            if row['y'] not in ('0','-400') or edge and edge[-1]['y']==row['y']:continue
            edge.append(row)
        need([r['y']for r in edge]==['0','-400','0','-400','0'],story,edge)
        need(int(edge[1]['x'])>-13690 and int(edge[2]['x'])<-14490 and int(edge[3]['x'])<-11075 and int(edge[4]['x'])>-10275,'crossings')
        need(int(seq[-1]['x'])>int(edge[-1]['x']) and seq[-1]['page']=='0','exit')
        return [story,','.join(r['tick']for r in edge),','.join(r['y']for r in edge),sha(tape),sha(tmp/'raw/trace.tsv'),sha(app/'City.exe')]
def main(game,out):
    out.mkdir(exist_ok=False,parents=True)
    with cf.ThreadPoolExecutor(max_workers=2)as pool:
        jobs=[pool.submit(check,game,out,s)for s in ('AB','BA')]
        rows=[f.result()for f in jobs]
    save(out/'slopes.tsv','story ticks heights input_sha256 trace_sha256 exe_sha256'.split(),rows)
    print('R108 both ramps, both directions',len(rows))
if __name__=='__main__':main(*(Path(x).resolve() for x in sys.argv[1:]))
