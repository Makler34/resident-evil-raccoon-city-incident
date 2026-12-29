// Read the unmodified application in a fresh VM, as in tools/replay.cjs.
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const root=path.resolve(process.argv[2]||path.join(__dirname,'../..'));
const html=fs.readFileSync(path.join(__dirname,'Raccoon-City-1.25.html'),'utf8');
if(require('node:crypto').createHash('sha256').update(html).digest('hex')!=='72a936033cf72f18688fb480fd505590e90ecae8d72202c8a6866542334727f2') throw Error('version');
const stub={addEventListener(){},querySelectorAll:()=>[],querySelector:()=>stub,classList:{add(){},remove(){},toggle(){}},style:{},dataset:{}};
const read=name=>fs.readFileSync(path.join(root,'source',name),'utf8').replace(/^\uFEFF/,'').trim().split(/\r?\n/);
const [fields,...rows]=read('timeline.tsv').map(row=>row.split('\t'));
const timeline=rows.map(row=>Object.fromEntries(fields.map((f,i)=>[f,row[i]])));
const sandbox=vm.createContext({window:stub,document:{...stub,getElementById:()=>stub,createElement:()=>stub,body:stub},localStorage:{getItem:()=>null,setItem(){}},console,structuredClone,atob,performance,URL,URLSearchParams,timeline});
vm.runInContext(html.split('<script>')[1].split('\nwireHealth17();')[0],sandbox,{displayErrors:false});
function measure(){
 let out=[];
 for (const q of timeline){
  S=defaults();S.b=+q.branch;S.ix=sets[S.b].indexOf(q.actor);line().chap[S.ix]=+q.chapter_index;
  if(who()!==q.actor||chapter()!==+q.chapter_index)throw Error('timeline');
  let n=0;
  for (const from of Object.keys(R)) for(const e of adjacency[from]){
   const tr=baseCheck(e,from);
   const v=tr.stop?'stop':tr.story?'story':tr.pending?'lock':'pass';
   out.push([q.branch,q.step,q.actor,q.segment,q.chapter_index,e.id,from,tr.to,v,tr.stop||'',tr.story||'',tr.lock?.key||'',tr.lock?.title||'',+tr.ok]);
   n++;
  }
  if(n!==534)throw Error(n);
 }
 return out;
}
const out=vm.runInContext('('+measure.toString()+')()',sandbox,{displayErrors:false});
if(out.length!==44322)throw Error('count');
const body=[['branch','step','actor','segment','chapter','link_id','from','to','rule','stop','story','lock','title','ok'],...out].map(r=>r.map(x=>String(x).replace(/[\t\r\n]+/g,' ')).join('\t')).join('\n')+'\n';
fs.writeFileSync(process.argv[3],body,'utf8');
console.log(out.length,'baseCheck probes in mix mode, independent default states')
