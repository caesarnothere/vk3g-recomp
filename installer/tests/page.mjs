// Drives the open window by script: start the program with WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS=--remote-debugging-port=<port>, then
//   node installer/tests/page.mjs <port> <step> [<step> ...]
//   js:<code>  its value is printed      click:<css or text of a button>      picked:<token>|<path>|...  as if a dialog had answered
//   drop:<path>|...  files dropped on the page
//   size:<w>x<h>@<scale>  the page as on a screen with that scale (page pixels; 1920x1080 at 200 % leaves about 860x470)     fits:  what does not fit across, or a button out of reach
//   wait:<screen>[:seconds]  until the page shows that screen      shot:<file.png>      sleep:<ms>
import fs from 'node:fs';
const [port, ...steps] = process.argv.slice(2), nap = ms => new Promise(r => setTimeout(r, ms));
let t; for (let i = 0; i < 40 && !t; i++) { try { t = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find(x => x.type == 'page') } catch {} if (!t) await nap(250) }
if (!t) { console.log('no page on port ' + port); process.exit(2) }
const ws = new WebSocket(t.webSocketDebuggerUrl); await new Promise((r, j) => { ws.onopen = r; ws.onerror = j });
let over = 0; ws.onclose = e => { if (!over) { console.log('the page went away: ' + e.code + ' ' + e.reason); process.exit(3) } };
let id = 0; const wait = new Map(); ws.onmessage = e => { const m = JSON.parse(e.data); wait.get(m.id)?.(m); wait.delete(m.id) };
const call = (method, params = {}) => new Promise(r => { wait.set(++id, r); ws.send(JSON.stringify({ id, method, params })) });
const js = async c => { const r = (await call('Runtime.evaluate', { expression: c, awaitPromise: true, returnByValue: true })).result; return r.exceptionDetails ? 'ERROR ' + (r.exceptionDetails.exception?.description ?? r.exceptionDetails.text) : r.result.value };
let bad = 0;
for (const s of steps) {
  const k = s.slice(0, s.indexOf(':')), v = s.slice(k.length + 1);
  if (k == 'js') console.log(JSON.stringify(await js(v)));
  else if (k == 'sleep') await nap(+v);
  else if (k == 'picked') { const [token, ...paths] = v.split('|'); await js(`got(${JSON.stringify({ event: 'picked', token, paths })})`); await nap(150) }
  else if (k == 'drop') {      // real files, as the browser gives them to a page
    const data = { items: [], files: v.split('|'), dragOperationsMask: 1 };
    for (const type of ['dragEnter', 'dragOver', 'drop']) await call('Input.dispatchDragEvent', { type, x: 300, y: 300, data });
    await nap(300);
  }
  else if (k == 'click') { const r = await js(`(()=>{const v=${JSON.stringify(v)};let e=[...document.querySelectorAll('button,a')].find(b=>b.textContent.trim()==v&&!b.disabled);if(!e)try{e=document.querySelector(v)}catch{}if(!e)return'NOT THERE: '+v;e.click();return'ok'})()`); if (r != 'ok') { console.log(r); bad = 1 } await nap(150) }
  else if (k == "size") { const [w, h, z] = v.split(/[x@]/).map(Number); await call("Emulation.setDeviceMetricsOverride", { width: w, height: h, deviceScaleFactor: z || 1, mobile: false }); await nap(300) }
  else if (k == "fits") { const r = await js(`(()=>{const o=[],W=innerWidth,H=innerHeight,m=document.querySelector("main");for(const e of document.querySelectorAll("body *")){const r=e.getBoundingClientRect();if(!r.width||e.closest("svg"))continue;if(r.right>W+1||r.left<-1)o.push("across: "+e.tagName+" "+e.textContent.slice(0,40));if(e.tagName=="BUTTON"&&!m.contains(e)&&(r.bottom>H+1||r.top<0))o.push("out of reach: "+e.textContent.slice(0,40))}if(m.scrollWidth>m.clientWidth+1)o.push("main scrolls sideways");return S.screen+" "+W+"x"+H+": "+(o.join("; ")||"fits")+(m.scrollHeight>m.clientHeight+1?", scrolls down":"")})()`); console.log(r); if (!/: fits/.test(r)) bad = 1 }
  else if (k == 'wait') { const [n, sec] = v.split(':'), end = Date.now() + (+sec || 30) * 1000; let at; while ((at = await js('S&&S.screen')) != n && Date.now() < end) await nap(200); if (at != n) { console.log(`waited for ${n}, it shows ${at}`); bad = 1 } }
  else if (k == 'shot') fs.writeFileSync(v, Buffer.from((await call('Page.captureScreenshot', { format: 'png' })).result.data, 'base64'));
}
over = 1; ws.close(); process.exit(bad);
