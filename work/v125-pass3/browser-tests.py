from common import *
old=txt(P/'browser.js')
extra="""ensure(await ev("DATA.edges.filter(e=>e.ps1Review?.status==='verified').length===19 && DATA.edges.filter(e=>e.ps1Review?.verdict==='stock_no_return').length===4"),'19 scoped, 4 without reverse door');
for (const [id,label,via] of [['A07','13994','F05'],['E19','4470','E21'],['E02','2996','D06'],['F41','№ 23','F39']]){
 await ev("document.querySelector('#plist125 [data-room125="+id+"]').click()");
 ensure(await ev("document.querySelector('#psheet125 .return125').innerText.includes('"+label+"')&&!!document.querySelector('.return125 [data-room125="+via+"]')"),id+' cited')
}
await ev("document.querySelector('#psheet125 .return125 [data-room125=F39]').click()");
ensure(await ev("document.querySelector('#psheet125 h2').innerText===DATA.rooms.F39.name"),'alternate route');
await ev("document.querySelector('#ps125 [data-close125]').click();document.querySelector('#intro19 [data-ps125=returns]').click()");
ensure(await ev("document.querySelector('#pview125').value==='open'&&document.querySelectorAll('#plist125 button').length===4"),'intro shortcut');
"""
old=old.replace("four partial directions","four direct returns excluded").replace("ensure(await pick('pview125','new')",extra+"ensure(await pick('pview125','new')")
mobile="""await pick('pview125','open');
for(const k of ['A07','E19','E02','F41']){
 await ev("document.querySelector('#plist125 [data-room125="+k+"]').click()");
 ensure(await ev("['ps125','psheet125','plist125'].every(id=>{const el=document.getElementById(id);return el.scrollWidth<=el.clientWidth+3})"),'width '+k);
}
await pick('pview125','all');
"""
old+=r"""
ensure(await ev("(()=>{const save=S;try{for(const [branch,actor]of [[0,'LA'],[1,'LB'],[1,'CA'],[0,'CB']]){S=defaults();S.mode='orig';S.b=branch;S.ix=sets[S.b].indexOf(actor);line().chap[S.ix]=6;auditCache=null;const r=route('E19','E18');if(!r||r.map(t=>t.to).join()!=='E21,E18'||!r.every(t=>t.ok)||statusNow().policy.failure||route('E02','E35'))return false;}return true}finally{S=save;auditCache=null}})()"),'4 scenarios via E21, B lift one way');
"""
old=old.replace("await pick('pfind125','R502');",mobile+"await pick('pfind125','R502');")
(Q/'browser.js').write_text(old,encoding='utf8')
