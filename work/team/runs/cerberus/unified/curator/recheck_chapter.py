"""Invoke just the two long integration scenarios using an isolated copy."""
from pathlib import Path
import sys
k=Path(__file__).resolve().parent
sys.path.insert(0,str(k.parents[3]/'chapter_events'))
import runtime as rt
import runner
game=rt.ROOT/'Game'
manifest=k.parent/'package.json'
files=rt.json.loads(rt.read(manifest))['files']
runner.check(game,files)
out=k/sys.argv[1]
assert out.parent==k and not out.exists()
out.mkdir()
rt.dump(out/'run.json',dict(files=files,manifest=rt.sha(manifest),modules=runner.implementation()))
result=runner.execute('chapter',game,out)
print(result)
runner.check(game,files)
assert runner.implementation()==rt.json.loads(rt.read(out/'run.json'))['modules']
sys.exit(int(any(row[0]!='PASS' for row in result.values())))
