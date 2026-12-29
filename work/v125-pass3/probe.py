from common import *
import tempfile,time
sys.path.insert(0,str(R3.resolve()))
from tools.re3_campaign.trace import BOOT,STEP,flags,inventory,parse
from tools.re3_review.replay import Run
from tools.re3_runtime import ram
from tools.re3_runtime.host import Host
T=Path(os.environ.get('RE3_RUNTIME',str(Path(tempfile.gettempdir())/'re3-ps1-6800b79')))
start=time.perf_counter()
def host(cls):
    p=Path(tempfile.mkdtemp(prefix='rc125-headless-'))
    return cls(T/'swanstation_libretro.dll',T/'system',Path('E:/RE3/disc/RE3.cue'),p)
def snap(h):
    x=ram.player(h)
    x['inventory']=inventory(h)
    x['f3_9']=ram.flag(h,3,9)
    x['f3_28']=ram.flag(h,3,28)
    x['door0']=ram.action(h,0,32000)
    return x
def log(*msg):print(round(time.perf_counter()-start,1),*msg,flush=True)
def write(path,data): (Q/path).write_text(json.dumps(data,ensure_ascii=False,indent=1)+'\n',encoding='utf-8')

