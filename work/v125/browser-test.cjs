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
const put=async id=>{await ev("room('"+id+"')");await delay(60)};
ensure(await ev("document.querySelectorAll('.loc').length===228 && current==='B18'"),'228 rooms, B18');
await ev("document.querySelector('[data-view=\"3/114\"]').click()");await delay(120);
await ev("document.querySelector('#detail button[data-room=\"B34\"]').click()");ensure(await ev("current==='B34'&&view==='3/118'"),'direct link and game context');
await ev("document.querySelector('#cut').value='2';document.querySelector('#cut').dispatchEvent(new Event('change'))");await ev("document.getElementById('plus').click()");
await ev("$('area').value='B';$('area').dispatchEvent(new Event('input'))");ensure(await ev("document.querySelectorAll('.loc').length===46"),'B filter');
await ev("$('area').value='';$('search').value='R114';list()");ensure(await ev("document.querySelectorAll('.loc').length===1"),'search R114');
await ev("$('search').value='';list();room('B02','3/117')");ensure(await ev("!$('empty').hidden && !$('empty').textContent.includes('undefined')"),'external room fallback');await dims(1280,720);await ev("room('B38','2/1/214')");
let stats=await ev(`(()=>{let count=0,frames=0,missing=0,paths=0,bad=[];
for(let id of Object.keys(R)){
 room(id);count++;
 for(let mode of Array.from(document.querySelectorAll('[data-view]'),s=>s.dataset.view)){
  try{room(id,mode);
  if(!m){missing++;continue}
  frames++;
  if(!Number.isFinite(screen.k)||!screen.k||$('detail').textContent.includes('undefined'))bad.push([id,mode]);
  if(m.p.length){$('cut').value=m.p[0][0];draw()}
  if(m.w?.length){$('track').value=m.w.length-1;draw();paths++}
  }catch(e){bad.push([id,mode,String(e)])}
 }
}
return {count,frames,missing,paths,bad:bad.slice(0,10)}})()`);console.log(stats);ensure(!stats.bad.length&&stats.count===228,'all room selectors');
await dims(390,844,true);await ev("room('B18','2/1/207')");await delay(150);ensure(await ev("document.documentElement.scrollWidth===innerWidth"),'mobile width');

 ensure(!er.length,'no runtime errors');
 }catch(e){console.error(e.stack,stderr.slice(-500));process.exitCode=1}
 finally{
  closed=true;send('Browser.close',{},true).catch(()=>{});setTimeout(()=>{if(chrome.exitCode===null)chrome.kill()},1800).unref()
 }
})();
