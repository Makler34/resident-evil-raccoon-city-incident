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
   S=defaults();S.mode='orig';S.b=+q.branch;S.ix=sets[S.b].indexOf(q.actor);line().chap[S.ix]=+q.chapter_index;
   auditCache=null;
   for(const [a,b] of [['E19','E18'],['E02','E35'],['A07','A04'],['F41','F40']]){
     if(!isHere(a)||!isHere(b))continue;
     const r=route(a,b);
     if(r&&(r.length===1||r.some(t=>t.stop||t.e.ps1Review?.verdict==='stock_no_return'&&t.e.ps1Review.src===t.from)))throw Error('direct reversal '+a);
     out.push({branch:q.branch,step:q.step,actor:q.actor,chapter:q.chapter_index,src:a,dst:b,path:r?[a,...r.map(t=>t.to)].join('>'):'',conditions:r?r.map(t=>t.story||(t.pending?t.lock.key:'')).filter(Boolean).join(' / '):'',steps:r?r.length:0,ok:+!!(r&&r.every(t=>t.ok))});
   }
 }
 return out;
}
const out=vm.runInContext('('+measure.toString()+')()',sandbox,{displayErrors:false});
console.log(JSON.stringify(out));