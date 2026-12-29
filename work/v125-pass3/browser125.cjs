const fs=require('node:fs'),path=require('node:path'),{spawn}=require('node:child_process'),{pathToFileURL}=require('node:url');
const delay=n=>new Promise(r=>setTimeout(r,n));
const dir=fs.mkdtempSync(path.join(require("os").tmpdir(),'city125-qa-'));
const chrome=spawn("C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe",[
 '--headless=new','--remote-debugging-pipe','--disable-background-networking','--disable-component-update','--disable-sync','--disable-default-apps','--no-default-browser-check','--no-first-run','--disable-extensions','--mute-audio','--window-size=1440,900','--user-data-dir='+dir,'about:blank'
],{stdio:['ignore','ignore','pipe','pipe','pipe'],windowsHide:true});
chrome.on('error',e=>console.error(e));let stderr='';
chrome.stderr.on('data',d=>{stderr+=d.toString()});
const timer=setTimeout(()=>{console.error('timeout',stderr.slice(-500));chrome.kill();process.exit(1)},115000);
let i=1,b='',requests={},sessionId,er=[];
let closed=false;
chrome.on('exit',c=>{if(!closed)console.log('exited',c,stderr.slice(-900));clearTimeout(timer)});
chrome.stdio[4].on('data',d=>{
 b+=d.toString('utf8');let offset;
 while((offset=b.indexOf('\0'))>=0){
  let r=JSON.parse(b.slice(0,offset));b=b.slice(offset+1);let k=requests[r.id];
  if(k){delete requests[r.id];if(r.error)k.reject(Error(JSON.stringify(r.error)));else k.resolve(r.result)}
  if(r.method==='Runtime.exceptionThrown'){let e=r.params.exceptionDetails;er.push(e);console.log('EXCEPTION',e.text,e.exception?.description)}
  if(r.method==='Runtime.consoleAPICalled'&&r.params.type==='error')console.log(r.params.args);
 }
});
function send(method,params={},main=false){return new Promise((resolve,reject)=>{
 let id=i++;requests[id]={resolve,reject};
 chrome.stdio[3].write(JSON.stringify({id,method,params,sessionId:main?undefined:sessionId})+'\0')
})}
async function ev(expression){let x=await send('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true,userGesture:true});if(x.exceptionDetails)throw Error(x.exceptionDetails.exception?.description||x.exceptionDetails.text);return x.result.value}
const url=pathToFileURL(path.resolve(process.argv[2]||path.join(__dirname,'index.html'))).href;
const dims=async(width,height,mobile=false)=>{await send('Emulation.setDeviceMetricsOverride',{width,height,mobile,deviceScaleFactor:1});await delay(160)};
const ensure=(expect,desc)=>{if(!expect)throw Error(desc);console.log('PASS',desc)};
(async()=>{
 try{
 let targetId=(await send('Target.createTarget',{url:'about:blank'})).targetId;
 sessionId=(await send('Target.attachToTarget',{targetId,flatten:true})).sessionId;
 await send('Page.enable');await send('Runtime.enable');await dims(1440,900);
 await send('Page.navigate',{url});
 await delay(550);console.log('loaded',await ev('document.title'));

ensure(await ev("document.title.includes('1.25') && DATA.edges.length===267 && Object.keys(DATA.rooms).length===228"),"PS1 embedded and original keys");
await ev("document.querySelector('#intro19 [data-ps125]').click()");
ensure(await ev("document.querySelector('#ps125').open && document.querySelectorAll('#plist125 button').length===228 && document.querySelector('#psheet125').innerText.includes('60A')"),'open from intro');
const pick=(id,v)=>ev("(()=>{const e=document.getElementById('"+id+"');e.value='"+v+"';e.dispatchEvent(new Event('input',{bubbles:true}));return document.querySelectorAll('#plist125 button').length})()");
ensure(await pick('pview125','open')===4,'four direct returns excluded');
ensure(await ev("DATA.edges.filter(e=>e.ps1Review?.status==='verified').length===19 && DATA.edges.filter(e=>e.ps1Review?.verdict==='stock_no_return').length===4"),'19 scoped, 4 without reverse door');
for (const [id,label,via] of [['A07','13994','F05'],['E19','4470','E21'],['E02','2996','D06'],['F41','№ 23','F39']]){
 await ev("document.querySelector('#plist125 [data-room125="+id+"]').click()");
 ensure(await ev("document.querySelector('#psheet125 .return125').innerText.includes('"+label+"')&&!!document.querySelector('.return125 [data-room125="+via+"]')"),id+' cited')
}
await ev("document.querySelector('#psheet125 .return125 [data-room125=F39]').click()");
ensure(await ev("document.querySelector('#psheet125 h2').innerText===DATA.rooms.F39.name"),'alternate route');
await ev("document.querySelector('#ps125 [data-close125]').click();document.querySelector('#intro19 [data-ps125=returns]').click()");
ensure(await ev("document.querySelector('#pview125').value==='open'&&document.querySelectorAll('#plist125 button').length===4"),'intro shortcut');
ensure(await pick('pview125','new')===136,'review');
ensure(await pick('pview125','19')===16,'19 directions, 16 sources');
ensure(await pick('pview125','seams')===new Set(Object.values(await ev("Object.keys(DATA.rooms).filter(k=>DATA.rooms[k].ps1.seams.length)"))).size,'source filter');
ensure(await ev("Object.values(DATA.rooms).flatMap(r=>r.ps1.seams).length===24 && DATA.rooms.B34.ps1.seams.some(t=>t.dst==='B18'&&t.delta_xyz==='[[-140,0,72]]')"),'all 24 directions across games');
await pick('pview125','all');
ensure(await ev("document.querySelector('.ptop').innerText.includes('228 из 228')&&DATA.rooms.C24.ps1.ids.join()==='400'&&DATA.rooms.C03.ps1.ids.join()==='30B'&&DATA.rooms.F38.ps1.ids.join()==='R20F'&& !DATA.rooms.D08.ps1.ids.includes('606')"),"verified physical anchors");
ensure(await pick('pfind125','20E')===2,'shared resource 20E');
ensure(await pick('pfind125','R10C')===1,'R10C search');
ensure(await ev("document.querySelector('#psheet125').innerText.includes('R109')&&document.querySelector('#psheet125').innerText.includes('R123')"),'return paths');
await ev("document.querySelector('#psheet125 [data-room125=F10]').click()");
ensure(await ev("document.querySelector('#psheet125 h2').innerText===DATA.rooms.F10.name"),'neighbour navigation');
ensure(await pick('pregion125','I')===10,'hospital district');
await pick('pregion125','');
const stats=await ev("(()=>{let n=0,v=0,errors=[];for(const id of Object.keys(DATA.rooms)){const b=document.querySelector('#plist125 [data-room125='+id+']');if(!b)throw Error(id);b.click();let root=document.querySelector('#psheet125');if(!root.innerText.includes(DATA.rooms[id].name))errors.push(id);for(const k of DATA.rooms[id].ps1.ids){root.querySelector('[data-pick125=\\\"'+k+'\\\"]').click(); if(!root.innerText.includes('Весь ресурс '+k)||root.scrollWidth>root.clientWidth+3)errors.push([id,k]);v++} n++}return {n,v,errors:errors.slice(0,8)}})()");
console.log(stats);ensure(stats.n===228&&!stats.errors.length,'all location and resource selectors');
await dims(390,844,true);
await pick('pview125','open');
for(const k of ['A07','E19','E02','F41']){
 await ev("document.querySelector('#plist125 [data-room125="+k+"]').click()");
 ensure(await ev("['ps125','psheet125','plist125'].every(id=>{const el=document.getElementById(id);return el.scrollWidth<=el.clientWidth+3})"),'width '+k);
}
await pick('pview125','all');
await pick('pfind125','R502');
ensure(await ev("['ps125','psheet125','plist125'].every(id=>{const el=document.getElementById(id);return el.scrollWidth<=el.clientWidth+3})"),'mobile width');
await dims(1440,900);
await ev("document.querySelector('#ps125 [data-close125]').click();if(document.getElementById('intro19').open)document.getElementById('intro19').close(); move('B09')");
ensure(await ev("document.querySelector('#pane [data-ps125=B09]') && document.querySelector('#pane').innerText.includes('7146')"),'correction in place card');
await ev("document.getElementById('query').value='R10C';search()");
ensure(await ev("document.getElementById('results').innerText.includes(DATA.rooms.F18.name)"),'main search');
await ev("document.querySelector('#pane [data-ps125]').click()");
ensure(await ev("document.querySelector('#ps125').open&&document.querySelector('#psheet125').innerText.includes('5910')"),'drawer return');

ensure(await ev("(()=>{const save=S;try{for(const [branch,actor]of [[0,'LA'],[1,'LB'],[1,'CA'],[0,'CB']]){S=defaults();S.mode='orig';S.b=branch;S.ix=sets[S.b].indexOf(actor);line().chap[S.ix]=6;auditCache=null;const r=route('E19','E18');if(!r||r.map(t=>t.to).join()!=='E21,E18'||!r.every(t=>t.ok)||statusNow().policy.failure||route('E02','E35'))return false;}return true}finally{S=save;auditCache=null}})()"),'4 scenarios via E21, B lift one way');

 ensure(!er.length,'no runtime errors');
 }catch(e){console.error(e.stack,stderr.slice(-500));process.exitCode=1}
 finally{
  closed=true;send('Browser.close',{},true).catch(()=>{});setTimeout(()=>{if(chrome.exitCode===null)chrome.kill()},1800).unref()
 }
})();
