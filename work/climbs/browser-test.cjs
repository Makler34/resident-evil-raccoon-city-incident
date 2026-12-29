const fs=require('node:fs'),path=require('node:path'),{spawn}=require('node:child_process'),{pathToFileURL}=require('node:url');
const delay=n=>new Promise(r=>setTimeout(r,n));
const dir=fs.mkdtempSync(path.join(require("os").tmpdir(),'stairs-qa-'));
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
 await send('Page.navigate',{url:url+'#F13'});
for(let i=0;i<80;i++){if(await ev('document.readyState==="complete" && !!document.querySelector("#results article")'))break;await delay(100)}
ensure(await ev("document.querySelectorAll('#ids a').length===228 && $('location').textContent.includes('R106') && subset.some(x=>x.variant==='R106'&&x.sca==='44')"),'F13 R106 and 228');
ensure(await ev("jump('R108'),subset.some(r=>r.sca==='17')&&subset.some(r=>r.sca==='20')&&subset.every(r=>r.variant==='R108')"),'R108');
ensure(await ev("jump('B10'),$('choose').value='yes',filter(),subset.length>0&&subset.every(r=>r.game==='RE2'&&r.physical==='200')"),'B10 200');
ensure(await ev("!!document.querySelector('article a[href$=\"inputs/chapter.txt\"]') && subset.some(x=>x.practice.includes('15936–15955'))"),'B10 input and camera');
ensure(await ev("jump('R108'),!!document.querySelector('article a[href$=\"incline/slope.txt\"]') && subset.some(x=>x.practice.includes('12926–12945'))"),'R108 slopes');
ensure(await ev("jump('B10'),$('choose').value='compare',filter(),subset.length>0&&subset.every(r=>r.game==='RE3'&&r.physical==='111')"),'B10 R111 comparison');
ensure(await ev("jump('RE2 200'),$('kind').value='stairs',filter(),subset.length>0&&subset.every(r=>r.physical==='200'&&r.kind==='stairs')"),'stairs only');
ensure(await ev("jump(''),$('next').click(),page===1&&$('results').children.length===25"),'pagination');
ensure(await ev("$('prev').click(),page===0"),'back');
for(let width of [1440,390]){await dims(width,864,width<800);
ensure(await ev("jump('F13'),document.querySelector('article details').open=true,document.documentElement.scrollWidth<=innerWidth+1"),'width '+width);
if(process.env.RC_PREVIEW==='1'&&width===1440){
 const shot=await send('Page.captureScreenshot',{format:'png'});
 fs.writeFileSync('steps-preview.png',Buffer.from(shot.data,'base64'));
}}
ensure(!er.length,'no runtime errors');
 }catch(e){console.error(e.stack,stderr.slice(-500));process.exitCode=1}
 finally{
  closed=true;send('Browser.close',{},true).catch(()=>{});setTimeout(()=>{if(chrome.exitCode===null)chrome.kill()},1800).unref()
 }
})();
