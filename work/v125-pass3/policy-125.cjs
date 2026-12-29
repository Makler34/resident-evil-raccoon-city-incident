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
 for(const q of timeline){
   for(const atPress of [false,true]){
    S=defaults();S.mode='orig';S.b=+q.branch;S.ix=sets[S.b].indexOf(q.actor);line().chap[S.ix]=+q.chapter_index;
    line().atPress=atPress;
    auditCache=null;
    const a=statusNow(),p=a.policy;
    const rel=['E35E02','E02E35','E18E19','E19E18','E19E21','E21E18','F40F41','F41F40','A04A07','A07A04'];
    out.push({branch:q.branch,step:q.step,actor:q.actor,chapter:q.chapter_index,atPress:+atPress,failure:p.failure||'',rooms:p.rooms.size,reachable:[...p.rooms].sort().join(','),pass:rel.filter(d=>p.pass.has(d)).join(','),cuts:rel.filter(d=>p.cuts.has(d)).join(',')});
   }
 }
 return out;
}
const out=vm.runInContext('('+measure.toString()+')()',sandbox,{displayErrors:false});
console.log(JSON.stringify(out));