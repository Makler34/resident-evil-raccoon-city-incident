const fs=require('node:fs'),path=require('node:path'),{spawn}=require('node:child_process'),{pathToFileURL}=require('node:url');
const delay=n=>new Promise(r=>setTimeout(r,n));
const dir=fs.mkdtempSync(path.join(require("os").tmpdir(),'donors-qa-'));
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
 await send('Page.navigate',{url:url+'#B34'});

ensure(await ev("document.querySelectorAll('.row').length===228 && current==='B34' && document.title.includes('Доноры')"),'all 228 and start B34');
let counts=await ev(`(()=>{const a=[];for(const opt of ['shared','risk','missing','many']){$('scope').value=opt;drawList();a.push($('list').querySelectorAll('.row').length)}reset();for(let x of ['RE2','RE3']){$('game').value=x;drawList();a.push($('list').querySelectorAll('.row').length)}reset();$('area').value='B';drawList();a.push($('list').querySelectorAll('.row').length);reset();drawList();return a})()`);
ensure(counts.join(',')==='11,0,0,27,124,104,46','filters '+counts);
ensure(await ev("reset();$('q').value='R118';$('q').dispatchEvent(new Event('input'));current==='B34'&&$('list').querySelectorAll('.row').length===1"),'search both games');
ensure(await ev("document.querySelector('[data-jump=B18]').click();current==='B18'&&$('q').value===''&&$('card').innerText.includes('R114')"),'neighbor link');
await delay(140);
ensure(await ev("$('q').value='xxxxxx';drawList();$('card').querySelector('.empty')!==null"),'empty');
await ev("reset();go('A07')");
ensure(await ev("document.querySelectorAll('.measures').length===2"),'courtyard variants');
const checkAll=`(()=>{let errors=[],cards=0,comparisons=0; for(let r of rooms){
 current=r.atlas_id;drawCard();cards++;comparisons+=document.querySelectorAll('.measures').length;
 const el=$('card');
 if(!el.innerText.includes('HD-профиль '+r.donor+' включён по умолчанию'))errors.push('HD '+current);
 if(!el.innerText.includes(r.atlas_id)||!el.innerText.includes(r.physical)||el.innerText.includes('undefined')||el.scrollWidth>el.clientWidth+1||document.documentElement.scrollWidth>innerWidth+1)errors.push(current);
}go('B34');return {cards,comparisons,errors}})()`;
for (const [width,height] of [[1440,900],[390,844]]){
 await dims(width,height,width<800);
 let stats=await ev(checkAll);
 ensure(stats.cards===228&&stats.comparisons===12&&!stats.errors.length,'all cards '+width+' '+JSON.stringify(stats));
 if(process.env.DONOR_PREVIEW==='1'&&width===1440){
  await ev('window.scrollTo(0,0)');
  const shot=await send('Page.captureScreenshot',{format:'png'});
  fs.writeFileSync('preview.png',Buffer.from(shot.data,'base64'));
 }
}
ensure(!er.length,'no runtime errors');
 }catch(e){console.error(e.stack,stderr.slice(-500));process.exitCode=1}
 finally{
  closed=true;send('Browser.close',{},true).catch(()=>{});setTimeout(()=>{if(chrome.exitCode===null)chrome.kill()},1800).unref()
 }
})();
