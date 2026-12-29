from common import *
target=Q/'Raccoon-City-1.25.html'
# Compare the model for the same 83 starting states on the evidence API only.
header=txt(V/'rules.cjs').split('function measure()')[0]
body="""function measure(){
 const out=[];
 const targets=new Set(TARGETS);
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
console.log(JSON.stringify(out));""".replace('TARGETS',J([d['link_id'] for d in out('directions19')]))
def run(ver):
    program=header+body
    if ver==125:
        program=program.replace('f99c9c34d0bcc6e388b891eb1b4dac54dd71904a8227141ff8a0ad74e6f365b5',sha(target.read_bytes())).replace("path.join(root,'atlas/Raccoon-City.html')","path.join(__dirname,'Raccoon-City-1.25.html')")
    name=Q/('guard'+str(ver)+'.cjs')
    name.write_text(program,encoding='utf8')
    return json.loads(subprocess.check_output(['node',str(name),'.']))
a=run(124)
b=run(125)
assert a==b and len(a)==19*83
data=[dict(zip('branch step actor chapter link_id src dst hypothetically_done normal after'.split(),q)) for q in a]
tab('conditional-model.tsv',data)
for k,q in bucket(data,lambda i:i['link_id']).items():
    assert len(q)==83
    counts=Counter(i['after'] for i in q)
    if counts['pass'] or k in ['F40F41','E18E19']:print(k,counts,Counter(i['actor']for i in q if i['after']=='pass'))
