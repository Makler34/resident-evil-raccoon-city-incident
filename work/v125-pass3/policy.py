from common import *
target=Q/'Raccoon-City-1.25.html'
header=txt(V/'rules.cjs').split('function measure(){')[0]
body="""function measure(){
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
console.log(JSON.stringify(out));"""
def run(suffix):
    program=header+body
    if suffix!='124':
        program=program.replace('f99c9c34d0bcc6e388b891eb1b4dac54dd71904a8227141ff8a0ad74e6f365b5',sha(target.read_bytes())).replace("path.join(root,'atlas/Raccoon-City.html')","path.join(__dirname,'Raccoon-City-1.25.html')")

    name=Q/('policy-'+suffix+'.cjs')
    name.write_text(program,encoding='utf8')
    data=json.loads(subprocess.check_output(['node',str(name),'.']))
    tab('policy-'+suffix+'.tsv',data)
    print(suffix,len(data),Counter(x['failure']for x in data).most_common(4),flush=True)
    return data
a=run('124')
b=run('125')
print('differences',[(v['actor'],v['chapter'],v['atPress'],v['failure'][:100])for u,v in zip(a,b)if u['failure']!=v['failure']][:12])
assert len(a)==len(b)==166
for u,v in zip(a,b,strict=True):
    assert not v['failure']
    lost=set(u['reachable'].split(','))-set(v['reachable'].split(','))
    assert lost<= {'E35'} and not set(v['reachable'].split(','))-set(u['reachable'].split(',')),(u,v)
    assert not {'E19E18','E02E35','F41F40','A07A04'} & set(v['pass'].split(','))
    if u['actor']in ('CB','LB') and u['chapter']=='6':
        assert 'E35E02'in v['cuts']
print('Only E35 displaced',sum(u['reachable']!=v['reachable'] for u,v in zip(a,b)))
