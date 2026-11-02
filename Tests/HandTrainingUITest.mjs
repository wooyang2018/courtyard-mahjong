// Drive an isolated headless Edge via CDP; never attach to the user's browser.
import {spawn} from 'node:child_process';
import {mkdir,readFile,writeFile,copyFile} from 'node:fs/promises';
import path from 'node:path';
import {pathToFileURL} from 'node:url';
import assert from 'node:assert/strict';
const root=process.cwd(), profile=path.join(root,'Tests/bin/hand-training-edge-'+Date.now());
await mkdir(profile,{recursive:true});
const edge=spawn('C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',['--headless=new','--no-first-run','--no-default-browser-check','--disable-gpu','--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'],{windowsHide:true,stdio:'ignore'});
let ws;
try{
 let port;
 for(let i=0;i<100;i++){try{port=Number((await readFile(path.join(profile,'DevToolsActivePort'),'utf8')).split('\n')[0]);break}catch{await new Promise(r=>setTimeout(r,100))}}
 assert(port,'headless browser did not start');
 const tabs=await (await fetch(`http://localhost:${port}/json/list`)).json();
 ws=new WebSocket(tabs.find(t=>t.type==='page').webSocketDebuggerUrl);
 await new Promise((resolve,reject)=>{ws.onopen=resolve;ws.onerror=reject});
 let id=0;const pending=new Map();
 ws.onmessage=e=>{const m=JSON.parse(e.data);if(m.id){const p=pending.get(m.id);pending.delete(m.id);m.error?p.reject(m.error):p.resolve(m.result)}};
 const call=(method,params={})=>new Promise((resolve,reject)=>{const n=++id;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}))});
 const run=async expression=>{const r=await call('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true});assert(!r.exceptionDetails,JSON.stringify(r.exceptionDetails));return r.result.value};
 await call('Page.enable');await call('Emulation.setDeviceMetricsOverride',{width:1280,height:1150,deviceScaleFactor:1,mobile:false});
 // Only copy the HTML: no SourceArt directory exists beside this isolated file.
 const standalone=path.join(profile,'training.html');
 await copyFile(path.join(root,'docs/胡牌识别练习.html'),standalone);
 await call('Page.navigate',{url:pathToFileURL(standalone).href});
 for(let i=0;i<100;i++){try{if(await run('typeof bank!=="undefined"&&bank.length===72'))break}catch{}await new Promise(r=>setTimeout(r,100))}
 assert.equal(await run('bank.length'),72);
 assert.equal(await run("faces.length===21&&faces.every(src=>src.startsWith('data:image/png;base64,'))"),true);
 assert.equal(await run("Promise.all(faces.map(src=>new Promise(resolve=>{const img=new Image();img.onload=()=>resolve(img.naturalWidth>0);img.onerror=()=>resolve(false);img.src=src}))).then(results=>results.every(Boolean))"),true);
 await run("$('mode').value='all';reset();");
 for(let i=0;i<72;i++){
  assert.equal(await run(`queue[index].id`),i+1);
  assert.equal(await run("getComputedStyle($('judge')).display==='none'"),i>=48);
  assert.equal(await run("getComputedStyle($('incoming')).display==='none'"),i<24||i>=48);
  await run("if(queue[index].section===2){for(const t of queue[index].waits)$('choices').children[t].click();$('submit').click()}else{(queue[index].win?$('yes'):$('no')).click()}");
  assert.equal(await run("$('answer').querySelector('h3').textContent.startsWith('答对了')"),true);
  if(i<71)await run("$('next').click()");
 }
 assert.equal(await run('correct'),72);
 await run("reset();reveal(!queue[0].win);$('retry').click()");
 assert.equal(await run('queue.length'),1);
 await run("reveal(queue[0].win)");assert.equal(await run('wrong.size'),0);
 await run("$('mode').value='all';reset(true)");assert.equal(await run('new Set(queue.map(q=>q.id)).size'),72);
 await run("$('mode').value='1';reset();$('yes').click()");
 for(let i=0;i<80;i++){if(await run("[...document.images].every(img=>img.complete&&img.naturalWidth>0)"))break;await new Promise(r=>setTimeout(r,100))}
 assert.equal(await run("[...document.images].every(img=>img.complete&&img.naturalWidth>0)"),true);
 const out=path.join(root,'Tests/Evidence/Hand-Training-20261102');await mkdir(out,{recursive:true});
 const screen=await call('Page.captureScreenshot',{format:'png',captureBeyondViewport:true});await writeFile(path.join(out,'Training.png'),Buffer.from(screen.data,'base64'));
 // Small screen: all controls remain within the horizontal viewport.
 await call('Emulation.setDeviceMetricsOverride',{width:390,height:844,deviceScaleFactor:1,mobile:true});
 assert.equal(await run('document.documentElement.scrollWidth<=window.innerWidth'),true);
 await writeFile(path.join(out,'ui-result.json'),JSON.stringify({passed:true,answered:72,wrongRetry:true,shuffleUnique:true,originalTileImages:true,mobileNoHorizontalOverflow:true,standaloneHtml:true,embeddedFacesLoaded:21},null,2));
 console.log('PASS 72 real browser answers, wrong retry, shuffle, tile images and mobile layout');
 await call('Browser.close');
}finally{ws?.close();if(edge.exitCode===null)edge.kill()}
