from common import *
target=Q/'Raccoon-City-1.25.html'
header=txt(V/'rules.cjs').split('function measure(){')[0]
body="""function measure(){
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
console.log(JSON.stringify(out));"""
program=(header+body).replace('f99c9c34d0bcc6e388b891eb1b4dac54dd71904a8227141ff8a0ad74e6f365b5',sha(target.read_bytes())).replace("path.join(root,'atlas/Raccoon-City.html')","path.join(__dirname,'Raccoon-City-1.25.html')")
name=Q/'route-check.cjs'
name.write_text(program,encoding='utf8')
rows0=json.loads(subprocess.check_output(['node',str(name),'.']))
tab('route-check.tsv',rows0)
for k,ss in bucket(rows0,lambda r:r['src']).items():
    print(k,len(ss),Counter((r['path'],r['ok'])for r in ss).most_common(5))
