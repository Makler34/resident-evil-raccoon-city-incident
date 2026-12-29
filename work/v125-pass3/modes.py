from common import *
target=Q/'Raccoon-City-1.25.html'
header=txt(V/'rules.cjs').split('function measure(){')[0]
body="""function measure(){
 let out=[],total=0;
 const four=new Set(TARGETS);
 const state=t=>t.stop?'stop':t.story?'story':t.pending?'lock':'pass';
 for(const q of timeline){
   S=defaults();S.mode=MODE;S.b=+q.branch;S.ix=sets[S.b].indexOf(q.actor);line().chap[S.ix]=+q.chapter_index;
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
console.log(JSON.stringify(out));""".replace('TARGETS',J(ids))
def check(mode,ver):
    program=header+body.replace('MODE',J(mode))
    if ver==125:
        program=program.replace('f99c9c34d0bcc6e388b891eb1b4dac54dd71904a8227141ff8a0ad74e6f365b5',sha(target.read_bytes())).replace("path.join(root,'atlas/Raccoon-City.html')","path.join(__dirname,'Raccoon-City-1.25.html')")
    name=Q/('guard'+str(ver)+'-'+mode+'.cjs')
    name.write_text(program,encoding='utf8')
    return json.loads(subprocess.check_output(['node',str(name),'.']))
data=[]
for mode in ['orig','mix']:
    old=check(mode,124);new=check(mode,125)
    for a,b in zip(old,new,strict=True):
        if len(a)==9 or mode=='mix':assert a==b,(a,b)
        if len(a)==9:continue
        assert a[:8]==b[:8] and a[4] in focus
        assert mode!='orig' or b[8]==b[9]=='stop'
        data.append(dict(mode=mode,**dict(zip('branch step actor chapter link_id src dst known_key normal after reason'.split(),b)),base124=a[8],after124=a[9]))
for k,vs in bucket(data,lambda i:i['link_id']).items():
    orig=[v for v in vs if v['mode']=='orig']
    mix=[v for v in vs if v['mode']=='mix']
    assert len(orig)==len(mix)==83
    assert sum(t['normal']=='pass'for t in mix)==int(focus[k]['city_pass'])
    assert sum(t['after']=='pass'for t in mix)==int(focus[k]['city_after_known'])
    print(k,'orig 124',Counter(t['base124']for t in orig),Counter(t['after124']for t in orig),'125',Counter(t['after']for t in orig))
tab('modes.tsv',data)
