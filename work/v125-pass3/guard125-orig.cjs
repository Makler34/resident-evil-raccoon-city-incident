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
 let out=[],total=0;
 const four=new Set(["A04A07","E18E19","E02E35","F40F41"]);
 const state=t=>t.stop?'stop':t.story?'story':t.pending?'lock':'pass';
 for(const q of timeline){
   S=defaults();S.mode="orig";S.b=+q.branch;S.ix=sets[S.b].indexOf(q.actor);line().chap[S.ix]=+q.chapter_index;
   for(const from of Object.keys(R)) for(const e of adjacency[from]){
     const base=baseCheck(e,from),key=base.lock?.key||'';
     if(!(four.has(e.id)&&e.b===from)){
       out.push([q.branch,q.step,e.id,from,base.to,state(base),base.stop,base.story,key]);
       continue
     }
     const facts={doors:new Map()};
     if(key)facts.doors.set(key,true);
     const post=baseCheck(e,from,facts);
     out.push([q.branch,q.step,q.actor,q.chapter_index,e.id,from,base.to,key,state(base),state(post),base.stop||'']);
     total++;
   }
 }
 if(total!==332||out.length!==44322)throw Error('incomplete');
 return out;
}
const out=vm.runInContext('('+measure.toString()+')()',sandbox,{displayErrors:false});
console.log(JSON.stringify(out));