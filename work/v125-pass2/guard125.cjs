// Read the unmodified application in a fresh VM, as in tools/replay.cjs.
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const root=path.resolve(process.argv[2]||path.join(__dirname,'../..'));
const html=fs.readFileSync(path.join(__dirname,'Raccoon-City-1.25.html'),'utf8');
if(require('node:crypto').createHash('sha256').update(html).digest('hex')!=='f064a2f242471b661c4d1f2c931068eb631662a58bccf5928270d4f99a521db3') throw Error('version');
const stub={addEventListener(){},querySelectorAll:()=>[],querySelector:()=>stub,classList:{add(){},remove(){},toggle(){}},style:{},dataset:{}};
const read=name=>fs.readFileSync(path.join(root,'source',name),'utf8').replace(/^\uFEFF/,'').trim().split(/\r?\n/);
const [fields,...rows]=read('timeline.tsv').map(row=>row.split('\t'));
const timeline=rows.map(row=>Object.fromEntries(fields.map((f,i)=>[f,row[i]])));
const sandbox=vm.createContext({window:stub,document:{...stub,getElementById:()=>stub,createElement:()=>stub,body:stub},localStorage:{getItem:()=>null,setItem(){}},console,structuredClone,atob,performance,URL,URLSearchParams,timeline});
vm.runInContext(html.split('<script>')[1].split('\nwireHealth17();')[0],sandbox,{displayErrors:false});
function measure(){
 const out=[];
 const targets=new Set(["A04A07","C21C27","C21D02","D08E02","E01E30","E18E19","E25E30","F01F19","F06F13","F10F18","F40F41","J14J20","J17J18","J18J20","E02E35","B35B41","F23H01","F23H04","H04H11"]);
 const state=t=>t.stop?'stop':t.story?'story':t.pending?'lock':'pass';
 for(const q of timeline){
   S=defaults();S.b=+q.branch;S.ix=sets[S.b].indexOf(q.actor);line().chap[S.ix]=+q.chapter_index;
   for(const to of Object.keys(R)) for(const e of adjacency[to]){
     if(!targets.has(e.id)||e.a!==to)continue;
     const from=e.b,base=baseCheck(e,from),key=base.lock?.key||'';
     const facts={doors:new Map()};
     if(key)facts.doors.set(key,true);
     const post=baseCheck(e,from,facts);
     out.push([q.branch,q.step,q.actor,q.chapter_index,e.id,from,to,key,state(base),state(post)]);
   }
 }
 return out;
}
const out=vm.runInContext('('+measure.toString()+')()',sandbox,{displayErrors:false});
console.log(JSON.stringify(out));