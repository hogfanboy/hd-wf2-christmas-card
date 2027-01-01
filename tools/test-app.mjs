// The built app (docs/app/index.html, run build-web.mjs first) in a real browser against a made-up card: old and new card
// software, WiFi drops at every step of Send, slow and unreadable pictures. Needs Chrome (or CHROME_PATH). Under a minute.
// Usage: node tools/test-app.mjs [page.html]
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { chromium } from 'playwright-core';
import gifenc from 'gifenc';

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const html = fs.readFileSync(process.argv[2] || path.join(root, 'docs/app/index.html'), 'utf8');
const { GIFEncoder, quantize, applyPalette } = gifenc;
function makeGif(k, w = 128, h = 64, n = 3) {
  const g = GIFEncoder();
  for (let f = 0; f < n; f++) {
    const p = new Uint8ClampedArray(w * h * 4);
    for (let i = 0; i < w * h; i++) p.set([(i % w) * 255 / w, (i / w * 3 + f * 20) & 255, k * 60, 255], i * 4);
    const pal = quantize(p, 64); g.writeFrame(applyPalette(p, pal), w, h, { palette: pal, delay: 80 });
  }
  g.finish(); return Buffer.from(g.bytes());
}
const gif = [0, 1, 2].map(k => makeGif(k)), bigGif = makeGif(1, 900, 600, 12);
const NEW = { fw: '1.3.0', wxgraph: true, budwalk: true, rainwalk: true, nudge: true, radarmap: true, wxturns: true, h264: true, hwMin: 12, theme: 2, time: 1, id: 'aa', name: 'x', total: 4587520, used: 9, files: 3, items: 3, brightness: 50 };
const WAVE = { ...NEW, board: 'waveshare', raw: true, x2: true, sound: true, pjv4: true, rawUp: true, putAppend: true, putResume: true, sd: 'ok', vtotal: 11534336, total: 2 ** 31 - 1 };
const OLD = { fw: '1.0.0', name: 'old', total: 4587520, used: 9, files: 3, brightness: 50 };
const phone = { viewport: { width: 412, height: 839 }, isMobile: true, hasTouch: true };
const wait = (ms) => new Promise(r => setTimeout(r, ms));
let failed = 0;
async function mk(b,info,o={}){const c=await b.newContext({...phone});const p=await c.newPage();const S={up:true,hits:[],files:{'a.gif':gif[0],'b.gif':gif[1],'c.gif':gif[2]},dates:'03-14\t1985\tb\tKevin\n06-20\t1980\ta\tMom\n',show:'pic\t0\ta.gif\t@dates=1201-1231\npic\t0\tb.gif\t@days=12345\npic\t0\tc.gif\t@hours=7-22\n',fault:()=>null,...o};
 S.err=[];p.on('pageerror',e=>S.err.push(e.message));p.on('dialog',d=>{S.dialogs=(S.dialogs||[]).concat(d.message());d.accept()});
 await p.route('**/*',async r=>{const u=new URL(r.request().url()),m=r.request().method(),k=u.pathname;
  if(k==='/')return r.fulfill({contentType:'text/html',body:html});
  if(!k.startsWith('/api/'))return r.abort();
  S.hits.push(m+' '+k); if(!S.up)return r.abort('connectionreset');
  const f=await S.fault(m,k,u);if(f==='drop')return r.abort('connectionreset');if(f)return r.fulfill({status:f,body:'boom'});
  if(k==='/api/info')return r.fulfill({json:info});
  if(k==='/api/show'&&m==='GET')return r.fulfill({contentType:'text/plain',body:S.show});
  if(k==='/api/show'){S.show=r.request().postData();return r.fulfill({json:{ok:true}})}
  if(k==='/api/dates'&&info===OLD)return r.fulfill({status:404,body:'not found'});
  if(k==='/api/dates'&&m==='GET')return r.fulfill({contentType:'text/plain',body:S.dates});
  if(k==='/api/dates'){S.dates=r.request().postData();return r.fulfill({json:{ok:true}})}
  if(k==='/api/file'){const b=S.files[u.searchParams.get('name')],max=+u.searchParams.get('max')||0;return b?r.fulfill(max&&b.length>max?{body:b.subarray(0,max),headers:{'X-Full-Size':String(b.length)}}:{body:b}):r.fulfill({status:404,body:'x'})}
  if(k==='/api/cal')return r.fulfill({json:{levels:[],gain:[[1,1,1],[1,1,1],[1,1,1],[1,1,1],[1,1,1]],level:-1,saved:true}});
  if(k==='/api/put'){const h=r.request().headers(),name=h['x-name'],b=r.request().postDataBuffer()||Buffer.alloc(0),add=h['x-append']==='1',cut=S.cuts?.shift();   // cut: only this many bytes arrive (-1: all, but the answer is lost)
    S.puts=(S.puts||[]).concat({n:b.length,add,resume:h['x-resume']==='1'});const got=cut>=0?b.subarray(0,cut):b;
    S.files[name]=add?Buffer.concat([S.files[name]||Buffer.alloc(0),got]):got;
    if(cut!==undefined){if(!info.putResume)delete S.files[name];return r.abort('connectionreset')}}
  return r.fulfill({json:{ok:true,kept:[]}})});
 await p.goto('http://card.test/');return [p,S]}
const ok=(n,c,x='')=>{if(!c)failed++;console.log(c?'ok  ':'FAIL',n,c?'':JSON.stringify(x))};
const loaded=p=>p.waitForFunction(()=>!['start','loading'].includes(showState),null,{timeout:25000});
const send=async p=>{await p.click('#send');await p.waitForFunction(()=>/ok|err/.test($('sendStatus').className),null,{timeout:40000});return p.textContent('#sendStatus')};
const T={
 async 'new + old card, plain send'(b){for(const i of [NEW,OLD]){const [p,S]=await mk(b,i);await loaded(p);await p.evaluate(()=>setShuffle(true));const r=await send(p);ok('send '+i.fw,/Done/.test(r)&&S.show.split('\n').filter(l=>/^pic/.test(l)).length===3&&/dates=1201-1231/.test(S.show)&&!S.err.length,[r,S.show,S.err])}},
 async 'theme colors'(b){const see=async i=>{const [p,S]=await mk(b,i);await loaded(p);return [p,()=>p.evaluate(()=>[...document.querySelectorAll('#themeRow .sw')].map(e=>e.title+(e.classList.contains('on')?'*':'')).join())]};
  let [p,l]=await see({...NEW,theme:2,themes:9});const a=await l();await p.evaluate(()=>document.querySelector('#themeRow [data-i="8"]').click());const c=await l();[p,l]=await see({...NEW,theme:3});const d=await l();
  ok('dropped color stays until another is picked',a==='Soft gold*,Ice blue,Mint,Lavender,Soft rose,Honey'&&c==='Ice blue,Mint,Lavender,Soft rose,Honey*',[a,c]);ok('older software: no new colors',d==='Ice blue*,Mint,Lavender',d);[p,l]=await see({...NEW,theme:15,themes:16});const e=await l();ok('new software: all 12 colors',e==='Ice blue,Mint,Sea glass*,Lavender,Soft rose,Coral,Honey,Cream and gold,Bright white,Sunshine,Tangerine,Lime',e)},
 async 'comes alive'(b){const [p,S]=await mk(b,NEW,{up:false});await p.waitForFunction(()=>!$('connHelp').hidden);S.up=true;await loaded(p);ok('reconnects by itself',await p.evaluate(()=>items.length===3&&$('connHelp').hidden))},
 async 'upload drops'(b){let n=0;const [p,S]=await mk(b,NEW,{fault:(m,k)=>k==='/api/upload'&&n++<2?'drop':null});await loaded(p);await p.evaluate(()=>setShuffle(true));const r=await send(p);ok('send survives 2 drops',/Done/.test(r),r)},
 async 'other drops'(b){const s={};const [p,S]=await mk(b,NEW,{fault:(m,k)=>m==='POST'&&/clear|show|play/.test(k)&&!s[k]&&(s[k]=1)?'drop':null});await loaded(p);await p.evaluate(()=>setShuffle(true));const r=await send(p);ok('clear/show/play dropped once',/Done/.test(r)&&Object.keys(s).length===3,[r,s])},
 async 'gone'(b){const [p,S]=await mk(b,NEW);await loaded(p);await p.evaluate(()=>setShuffle(true));S.up=false;const r=await send(p);ok('gone for good: says so, items stay',/went wrong/.test(r)&&await p.evaluate(()=>items.length===3&&!sending),r)},
 async 'picture 500'(b){const [p,S]=await mk(b,NEW,{fault:(m,k,u)=>k==='/api/file'&&u.search.includes('b.gif')?500:null});await loaded(p);const r=await p.evaluate(()=>[showState,items.length,$('showStatus').textContent]);ok('unreadable picture warns',r[0]==='failed'&&r[1]===2&&/1 picture/.test(r[2]),r)},
 async 'picture 404'(b){const [p,S]=await mk(b,NEW);S.show;delete S.files['b.gif'];await p.reload();await loaded(p);const r=await p.evaluate(()=>[showState,items.length]);ok('missing picture skipped',r[0]==='ok'&&r[1]===2,r)},
 async 'delete while loading'(b){const [p,S]=await mk(b,NEW,{fault:async(m,k,u)=>{if(k==='/api/file'&&!u.search.includes('a.gif'))await new Promise(r=>setTimeout(r,1500))}});await p.waitForFunction(()=>items.length===1&&items[0].blob);await p.evaluate(()=>{const it=items[0];setTimeout(()=>remove(it),1600)});await loaded(p);const r=await p.evaluate(()=>items.map(i=>[i.name,i.when.days,i.when.h1]));ok('schedules stay with their picture',r.length===2&&r[0][1]==='12345'&&r[1][2]==='7',r)},
 async 'double reload'(b){const [p,S]=await mk(b,NEW,{fault:async(m,k)=>{if(k==='/api/file')await new Promise(r=>setTimeout(r,400))}});await p.waitForFunction(()=>items.length>=1);await p.click('#loadShow');await p.waitForTimeout(300);await loaded(p);await p.waitForTimeout(1500);const r=await p.evaluate(()=>[items.length,document.querySelectorAll('#items>.item').length,loadingShow]);ok('reload during load: no doubles',r[0]===3&&r[1]===3&&!r[2],r)},
 async 'dates'(b){let bad=true;const [p,S]=await mk(b,NEW,{fault:(m,k)=>k==='/api/dates'&&bad?'drop':null});await loaded(p);await p.click('#addDates');await p.waitForFunction(()=>items.some(i=>i.unread),null,{timeout:15000});await p.evaluate(()=>{const e=items.find(i=>i.kind==='dates').el;e.querySelector('.dname').value='Zoe';e.querySelector('.dadd').click()});bad=false;const r=await send(p);ok('unread birthday list is merged, not replaced',/Done/.test(r)&&/Kevin/.test(S.dates)&&/Mom/.test(S.dates)&&/Zoe/.test(S.dates),[r,S.dates])},
 async 'old dates'(b){const [p,S]=await mk(b,OLD);await loaded(p);await p.click('#addDates');await p.waitForTimeout(800);await p.evaluate(()=>{const e=items.find(i=>i.kind==='dates').el;e.querySelector('.dname').value='Zoe';e.querySelector('.dadd').click()});const r=await send(p);ok('old card without dates still sends',/Done/.test(r),r)},
 async 'bad item'(b){const [p,S]=await mk(b,NEW);await loaded(p);const r=await p.evaluate(async()=>{const t=addDrawn('clock');t.effect='none';Object.defineProperty(t,'bg',{get(){throw new Error('x')}});items.unshift(items.pop());const f=addDrawn('fx');await wait(700);return f.drawnAt>performance.now()-300});ok('one broken item does not stop the rest',r)},
 async 'check-in'(b){const [p,S]=await mk(b,{...NEW,checkin:true});await loaded(p);const r=await p.evaluate(async()=>{const a=[$('ckBox').hidden,$('ck').checked];$('ck').click();await wait(500);return [...a,$('ckStatus').textContent]});const [q]=await mk(b,NEW);await loaded(q);ok('check-in switch saves, hidden on older software',!r[0]&&r[1]&&/Saved/.test(r[2])&&S.hits.includes('POST /api/settings')&&await q.evaluate(()=>$('ckBox').hidden),r)},
 async 'effect resumes'(b){const [p,S]=await mk(b,NEW);await loaded(p);const r=await p.evaluate(async()=>{const f=addDrawn('fx');await wait(900);const fr=f.fx.frame,o=f.fx;f.thumb.offView=true;const keep=onView;keep.disconnect();big.offView=true;await wait(2500);const mid=f.fx.frame;f.thumb.offView=false;await wait(400);return [fr,mid,f.fx.frame,f.fx===o]});ok('effect goes on where it stopped',r[1]-r[0]<=2&&r[2]-r[1]<25&&r[2]>r[1]&&r[3],r)},
 async 'big GIF'(b){const [p,S]=await mk(b,NEW);await loaded(p);const r=await p.evaluate(async b64=>{const f=new File([Uint8Array.from(atob(b64),c=>c.charCodeAt(0))],'big.gif',{type:'image/gif'});const it=await addFile(f);const freed=it.src===null,a=picHash(new Uint8Array(await it.blob.arrayBuffer()));const tap=async s=>{it.el.querySelector(s).click();await wait(50);while(it.busy)await wait(50);return picHash(new Uint8Array(await it.blob.arrayBuffer()))};const fill=await tap('[data-fit=fill]'),fit=await tap('[data-fit=fit]');it.from={name:'gone.gif',type:'image/gif',arrayBuffer(){throw new Error('gone')}};const gone=await tap('[data-fit=fill]');return {freed,frames:it.frames.length,back:fit===a,differs:fill!==a,kept:gone===a&&it.fit==='fit'}},bigGif.toString('base64'));ok('big GIF: memory freed, Fill/Fit still work',r.freed&&r.frames===12&&r.back&&r.differs&&r.kept,r)},
 async 'pick a buddy'(b){let n=0,own=0;const info={...NEW,buddies:1,buddy:''};const [p,S]=await mk(b,info,{fault:(m,k)=>{if(k==='/api/buddy-art'&&!n++)return 'drop'}});p.on('request',r=>{if(r.url().includes('/api/buddy-art')&&(r.postData()||'').includes('name="own"'))own++});await p.route('**/buddies/*.bud',r=>r.fulfill({body:fs.readFileSync(path.join(root,'docs/buddies',path.basename(new URL(r.request().url()).pathname))),headers:{'Access-Control-Allow-Origin':'*'}}));await loaded(p);const tap=async id=>{await p.click(`#budList [data-id="${id}"]`);await p.waitForFunction(()=>/ok|err/.test($('budStatus').className)&&!budBusy,null,{timeout:15000});return p.evaluate(async()=>{await wait(100);return [$('budStatus').textContent,card.buddy,!!bpArt,$('budList').querySelector('[aria-pressed=true]').dataset.id]})};const a=await tap('razorback'),c=await tap('');ok('picks a buddy (one drop) and goes back',/Razorback is on/.test(a[0])&&a[1]==='razorback'&&a[2]&&a[3]==='razorback'&&/Golden/.test(c[0])&&!c[2]&&c[3]===''&&n===3&&own===1&&!S.err.length,[a,c,n,own,S.err])},
 async 'buddy drawn anew'(b){const bud=fs.readFileSync(path.join(root,'docs/buddies/razorback.bud')),now=bud.readUInt32LE(20),base={...NEW,buddies:1,nobuddy:false},got=[];
  for(const x of [{buddy:'razorback',buddyCrc:now^1},{buddy:'razorback',buddyCrc:now},{buddy:'razorback'},{buddy:'razorback',buddyCrc:now^1,nobuddy:true},{buddy:'',buddyCrc:0},{buddy:'theirs',buddyCrc:5}]){
   const [p,S]=await mk(b,{...base,...x});await p.route('**/buddies/*.bud',r=>r.fulfill({body:bud,headers:{'Access-Control-Allow-Origin':'*'}}));await loaded(p);await p.evaluate(()=>loadInfo());await wait(400);
   got.push(S.hits.filter(h=>h==='POST /api/buddy-art').length+(S.err.length||await p.evaluate(()=>budBusy)?10:0))}
  ok('a buddy drawn anew is sent by itself, once; not without need',got.join()==='1,0,0,0,0,0',got)},
 async 'no buddy'(b){const info={...NEW,buddies:1,buddy:'',looks:true,nobuddy:false};const [p,S]=await mk(b,info);let q=[];p.on('request',r=>{if(/nobud|buddy-art/.test(r.url()))q.push(r.url().split('/api/')[1])});await p.route('**/buddies/*.bud',r=>r.abort());await loaded(p);
  const tap=async id=>{await p.click(`#budList [data-id="${id}"]`);await p.waitForFunction(()=>/ok|err/.test($('budStatus').className)&&!budBusy,null,{timeout:15000});return p.evaluate(()=>[card.nobuddy,card.buddy,$('budList').querySelector('[aria-pressed=true]').dataset.id,$('budTry').hidden,/ok/.test($('budStatus').className)])};
  const a=await tap('-'),c=await tap('');ok('no buddy: off, and the same one back on',a.join()==='true,,-,true,true'&&c.join()==='false,,,false,true'&&q.join()==='settings?nobud=1,settings?nobud=0'&&!S.err.length,[a,c,q,S.err])},
 async 'effect without the buddy'(b){const line='fx\t0\ttheme\t000000\t12\tfish\t\t@';const [p,S]=await mk(b,{...NEW,looks:true,scenes:2,nobuddy:false},{show:line+'\n'+line+'nobuddy\n'});await loaded(p);
  const r=await p.evaluate(async()=>{const seen=[],snap=(s,alone,f)=>{const d=new Uint8ClampedArray(W*H*4);s.alone=alone;scScene(s,d,f);return d};   // the buddy's effects, found by comparing the pictures with and without
   for(const e of Object.keys(SC_SCENE)){const s=fxNew(e);let n=0;for(let f=0;f<1200&&!n;f+=40){const a=snap(s,false,f),c=snap(s,true,f),again=snap(s,false,f);if(a.every((v,i)=>v===again[i]))for(let i=0;i<a.length;i++)if(a[i]!==c[i])n++}if(n)seen.push(e)}
   const it=items[0],row=i=>['.visit','.visitnote'].map(q=>i.el.querySelector(q).style.display==='');const o=[items.map(i=>!!i.alone),row(it)];
   const s=it.el.querySelector('[data-k=effect]'),pick=v=>{s.value=v;s.oninput()};pick('hearts');o.push(row(it));pick('stars');o.push(row(it));card.nobuddy=true;it.visitRow();o.push(row(it));card.nobuddy=false;it.visitRow();
   const n=addDrawn('fx');n.effect='rain';n.visitRow();const c=n.el.querySelector('[data-k=alone]');o.push(c.value);c.value='1';c.oninput();renderItem(n,50);o.push(n.fx.alone);return [o,seen.sort().join(),[...SC_VISITS].sort().join()]});
  const t=await send(p),l=S.show.trim().split('\n');ok('effect without the buddy: kept, offered where one comes by, sent',/Done/.test(t)&&JSON.stringify(r[0])===JSON.stringify([[false,true],[true,false],[false,false],[true,false],[false,true],'',true])&&r[1]===r[2]&&!/nobuddy/.test(l[0])&&/stars/.test(l[0])&&/fish.*@nobuddy/.test(l[1])&&/rain.*@nobuddy/.test(l[2])&&!S.err.length,[t,r,l,S.err]);
  const [o]=await mk(b,{...NEW,scenes:true},{show:line+'\n'});await loaded(o);ok('software without that choice: not offered',await o.evaluate(()=>items[0].el.querySelector('.visit').style.display==='none'))},
 async 'clock looks'(b){const line='clock\t0\ttheme\t000000\t12\tauto\t12\t@';const [p,S]=await mk(b,{...NEW,looks:true,nobuddy:false},{show:line+'\n'+line+'look=sky\n'});await loaded(p);
  const r=await p.evaluate(async()=>{const a=addDrawn('clock'),lit=()=>{const d=tctx.getImageData(0,0,W,H).data;let n=0;for(let i=0;i<d.length;i+=4)n+=d[i]+d[i+1]+d[i+2]>60;return n},o=[];for(const nb of [false,true])for(const look of ['mix','buddy','sky','clean']){card.nobuddy=nb;a.look=look;a.hl=null;for(let k=0;k<200;k++)renderItem(a,k*40);o.push(lit()>900)}card.nobuddy=false;a.look='mix';return [items.map(i=>i.look),o,a.el.querySelector('[data-k=font]').closest('label').style.display]});
  const t=await send(p),l=S.show.trim().split('\n');ok('clock looks: loaded ones stay, a new one takes turns',/Done/.test(t)&&r[0].join()===',sky,mix'&&r[1].every(Boolean)&&r[2]==='none'&&!/look/.test(l[0])&&/look=sky/.test(l[1])&&/look=mix/.test(l[2])&&!S.err.length,[t,r,l,S.err]);
  const [o]=await mk(b,NEW);await loaded(o);ok('older software: plain clocks only',await o.evaluate(()=>{const c=addDrawn('clock');return !c.look&&!c.el.querySelector('[data-k=look]')}))},
 async 'other panels'(b){const wall={kind:1,cols:4,rows:4,first:0,snake:3,turn:0,blocks:true,max:49152,fine:true},line='clock\t0\ttheme\t000000\t12\tauto\t12\t@\n';
  const go=async edit=>{const info={...WAVE,up:500,looks:false,wall:{...wall}},[p,S]=await mk(b,info,{show:line});await loaded(p);const look=()=>p.evaluate(()=>!!items[0]?.el.querySelector('[data-k=look]'));const before=await look();
   if(edit)await p.evaluate(()=>addDrawn('clock'));await p.evaluate(()=>{window.same=1;$('wallBox').open=true;$('wallLay').value='1,2,2';$('wallRun').value='0,0';$('wallSave').click()});await wait(3500);const early=await p.evaluate(()=>window.same);
   Object.assign(info,{up:3,looks:true,wall:{...wall,cols:2,rows:2,snake:0,fine:false}});await wait(4000);if(!edit)await loaded(p);return [before,early,await p.evaluate(()=>window.same||0),await look(),await p.evaluate(()=>$('wallStatus').textContent),S.err.length]};
  const [a,c]=await Promise.all([go(false),go(true)]);ok('other panels: the page opens again and offers the clock looks; unsent changes stay',!a[0]&&a[1]===1&&a[2]===0&&a[3]&&!a[5]&&c[2]===1&&/Send your changes/.test(c[4])&&!c[5],[a,c])},
 async 'buddy pictures come late'(b){let off=true;const [p,S]=await mk(b,{...NEW,buddies:1,buddy:'razorback',total:1000000});await p.route('**/buddies/*.bud',r=>off?r.abort():r.fulfill({body:fs.readFileSync(path.join(root,'docs/buddies',path.basename(new URL(r.request().url()).pathname))),headers:{'Access-Control-Allow-Origin':'*'}}));await loaded(p);await wait(300);const lit=()=>p.evaluate(()=>[...document.querySelectorAll('#budList canvas')].map(c=>c.getContext('2d').getImageData(0,0,c.width,c.height).data.some((v,i)=>i%4<3&&v>30)));const a=await lit();off=false;await p.evaluate(()=>loadInfo());await wait(1000);const c=await lit(),space=await p.evaluate(()=>{const s=()=>{updateSpace();return $('space').textContent.split(' of ')[1]};const mine=s();card.buddy='';return [mine,s()]});ok('buddy pictures drawn once the website answers; its file counts as used space',a[0]&&a.length>2&&!a.slice(1).some(x=>x)&&c.every(x=>x)&&space[0]!==space[1],[a,c,space])},
 async 'card without buddies'(b){const [p,S]=await mk(b,NEW);await loaded(p);ok('no buddy choice on older software',await p.evaluate(()=>$('budBox').hidden))},
 async 'video goes on after a drop'(b){const [p,S]=await mk(b,WAVE);await loaded(p);S.cuts=[300000,-1];S.puts=[];
  const r=await p.evaluate(async()=>{const d=new Uint8Array(900000).map((_,i)=>i*7+(i>>8));const it={stream:{parts:[],done:false,failed:null,wait:()=>wait(50)}};let top=0;
    await sendFile(new Blob([d]),'aa.pjv',(a,t)=>{top=Math.max(top,a/t)});
    it.stream.parts.push(d.slice(0,400000));setTimeout(()=>{it.stream.parts.push(d.slice(400000));it.stream.done=true},300);
    const n=await uploadStream(it,'bb.pjv',()=>{});return [n,top<=1]});
  const want=Buffer.from(new Uint8Array(900000).map((_,i)=>i*7+(i>>8)));
  ok('cut-off video: only the rest is sent',r[1]&&S.files['aa.pjv'].equals(want)&&S.puts[1].add&&S.puts[1].n===600000&&S.puts.length===4,[r,S.puts]);
  ok('film sent in pieces: whole',r[0]===900000&&S.files['bb.pjv'].equals(want),r);
  S.cuts=[100000];S.puts=[];const q=await p.evaluate(async()=>{const d=new Uint8Array(900000).map((_,i)=>i*7+(i>>8)),it={stream:{parts:[d.slice(0,400000),d.slice(400000)],done:true}};return uploadStream(it,'cc.pjv',()=>{})});
  ok('film cut off in a piece: whole',q===900000&&S.files['cc.pjv'].equals(want)&&S.puts.length===2,S.puts)},
 async 'older card, drop'(b){const [p,S]=await mk(b,{...WAVE,putResume:undefined});await loaded(p);S.cuts=[300000];S.puts=[];await p.evaluate(()=>sendFile(new Blob([new Uint8Array(900000)]),'aa.pjv',()=>{}));
  ok('older software: sent again from the start',S.puts.length===2&&!S.puts[1].add&&!S.puts[1].resume&&S.files['aa.pjv'].length===900000,S.puts)},
 async 'video parts'(b){const [p,S]=await mk(b,NEW);await loaded(p);const r=await p.evaluate(async()=>{
   let on=0,most=0;const reads=[];window.decode=async(f,it)=>{const run=it.readRun;on++;most=Math.max(most,on);reads.push([it.vStart||0,it.vLen||10]);it.vDur=60;it.fit=it.fit==='auto'?'fill':it.fit;   // a made-up reader: 0.4 s, can be stopped
     try{await new Promise((ok,bad)=>{it.stop=()=>bad(stopped());setTimeout(ok,400)});}finally{on--}
     const c=document.createElement('canvas');c.width=128;c.height=64;c.getContext('2d').fillRect(0,0,9,9);return [{canvas:c,delay:42},{canvas:c,delay:42}]};
   const n0=items.length,f=new File([new Uint8Array(9)],'x.mp4',{type:'video/mp4'}),it=await addFile(f);
   const ln=it.vr.querySelector('[data-v="vLen"]'),st=it.vr.querySelector('[data-v="vStart"]'),max=ln.max;
   st.value=5;st.onchange();ln.value=60;const last=ln.onchange();const during=[it.busy,$('send').disabled];await last;await wait(50);
   const one=[most,reads.at(-1),it.busy,working,$('send').disabled,it.failed];
   const q=addFile(f);await wait(50);const it2=items.at(-1);remove(it2);const t0=performance.now();await q;const quick=performance.now()-t0;
   const q3=addFile(f);await wait(50);const it3=items.at(-1);it3.el.querySelector('[data-fit="fit"]').onclick();await q3;while(it3.busy)await wait(50);
   return {max,shown:ln.value,during,one,quick,left:items.length-n0,working,fit:it3.fit,vr:!!it3.vr,blob:!!it3.blob}});
  ok('Start then Length: one read at a time, the last one counts',r.max==='20'&&r.shown==='20'&&r.during[1]&&r.one[0]===1&&r.one[1][0]===5&&r.one[1][1]===20&&!r.one[2]&&!r.one[3]&&!r.one[4]&&!r.one[5],r);
  ok('removing a video stops its read',r.quick<250&&r.left===2&&!r.working,r);ok('Fit while the first read is going',r.fit==='fit'&&r.vr&&r.blob,r)},
 async 'pick by eye'(b){const [p,S]=await mk(b,NEW);await loaded(p);const r=await p.evaluate(async()=>{   // the made-up video is a recorded canvas: top red, bottom blue
   const c=document.createElement('canvas');c.width=90;c.height=160;const g=c.getContext('2d'),draw=()=>{g.fillStyle='#f00';g.fillRect(0,0,90,80);g.fillStyle='#00f';g.fillRect(0,80,90,80)};
   draw();   // before the recording, or a slow machine's first picture is a black one
   const rec=new MediaRecorder(c.captureStream(20)),parts=[];rec.ondataavailable=e=>parts.push(e.data);const end=new Promise(r=>rec.onstop=r);rec.start();for(let i=0;i<20;i++){draw();await wait(50)}rec.stop();await end;
   const at=[];window.decode=async(f,it)=>{at.push([it.vStart||0,keepAt(it)]);it.vDur=9;it.fit=it.fit==='auto'?'fit':it.fit;const k=document.createElement('canvas');k.width=128;k.height=64;k.getContext('2d').fillRect(0,0,9,9);return [{canvas:k,delay:42},{canvas:k,delay:42}]};
   const it=await addFile(new File(parts,'x.webm',{type:'video/webm'}));openItem(it);const box=it.vr.querySelector('.pick'),keep=box.querySelector('[data-p="keep"]'),go=box.querySelector('[data-p="start"]'),cv=box.querySelector('canvas');
   for(let i=0;i<60&&!box.classList.contains('on');i++)await wait(50);
   const px=(x,y)=>[...cv.getContext('2d').getImageData(x,y,1,1).data],hid=keep.closest('label').hidden;it.el.querySelector('[data-fit="fill"]').onclick();await wait(100);const shown=!keep.closest('label').hidden;
   keep.value=0;keep.oninput();const top=[px(45,20),px(45,120)];keep.value=100;keep.oninput();const bot=[px(45,20),px(45,140)];keep.onchange();await wait(100);
   go.value=3;go.oninput();go.onchange();await wait(100);const last=at.at(-1),num=it.vr.querySelector('[data-v="vStart"]').value;remove(it);return {on:cv.width,hid,shown,top,bot,last,num,closed:pickVid===null}});
  ok('pick by eye: frame follows the slider, the read gets both',r.on===90&&r.hid&&r.shown&&r.top[0][0]>200&&r.top[1][2]<130&&r.bot[0][0]<130&&r.bot[1][2]>200&&r.last[0]===3&&r.last[1]===1&&r.num==='3'&&r.closed,r);ok('pick by eye: no page errors',!S.err.length,S.err)},
 async 'nothing to send'(b){for(const i of [NEW,OLD]){const [p,S]=await mk(b,i);await loaded(p);await p.waitForTimeout(1200);const a=await p.evaluate(()=>unsent());await p.evaluate(()=>addDrawn('clock'));const c=await p.evaluate(()=>unsent());const r=await send(p);ok('knows what is not sent yet '+i.fw,!a&&c&&/Done/.test(r)&&!await p.evaluate(()=>unsent())&&!S.dialogs,[a,c,r,S.dialogs])}},
 async 'send dimmed'(b){const at=p=>p.evaluate(async()=>{await wait(900);return [$('send').disabled,/Nothing new/.test($('sendHint').textContent)].join()});
  const [p]=await mk(b,NEW);await loaded(p);const a=[await at(p)];for(const v of [true,false,true]){await p.evaluate(v=>setShuffle(v),v);a.push(await at(p))}const r=await send(p);a.push(await at(p));
  await p.evaluate(()=>{items.slice().forEach(takeOut)});a.push(await at(p));
  ok('Send is dimmed when nothing is new, and says so',/Done/.test(r)&&a.join(' ')==='true,true false,false true,true false,false true,true true,false',a);
  const [q]=await mk(b,NEW,{fault:(m,k)=>m==='GET'&&k==='/api/show'?500:null});await q.waitForFunction(()=>showState==='failed',null,{timeout:30000});await q.evaluate(()=>addDrawn('clock'));const f=await at(q);
  const [w]=await mk(b,NEW,{fault:(m,k)=>m==='GET'&&k==='/api/file'?500:null});await w.waitForFunction(()=>showState==='failed',null,{timeout:30000});await w.evaluate(()=>{addDrawn('clock');sentSig=showSig()});const g=await at(w);
  ok('Send stays usable when the screen could not be read',f==='false,false'&&g==='false,false',[f,g])},
 async 'every kind'(b){const [p]=await mk(b,NEW,{show:'order\tshuffle\nclock\t10\tFF0000\t000000\t3\tnone\t24\t@days=06\nweather\t0\ttheme\t000000\t12\tauto\tF\tauto\tauto\t\t@radar hourly alerts rzoom=5 dog\ncountdown\t0\trainbow\t000000\t12\tauto\t12-25\tXmas\t@lead=14\nstocks\t0\ttheme\t000000\t11\tnone\t^DJI\t@\nfx\t0\ttheme\t000000\t12\tfireworks\t\t@\ndates\t0\ttheme\t000000\t12\tsparkle\t@lead=7\ntext\t5\ttheme\t000000\t11\tnone\tHi\t@hours=7-22\n'});await loaded(p);await p.waitForTimeout(1500);ok('a show just loaded has nothing to send',await p.evaluate(()=>items.length===7&&!unsent()))},
 async 'stocks'(b){const line='stocks\t0\ttheme\t000000\t11\tnone\t^GSPC,AAPL\t@';const [p,S]=await mk(b,{...NEW,looks:true,stocks:2},{show:line+'\n'+line+'view=board\n'});await loaded(p);
   const r=await p.evaluate(async()=>{const same=!unsent(),v=items.map(i=>i.view),at=Math.round(Date.now()/1000)-60,q=['^GSPC\tS&P 500\t6910\t38\t0.55\t1,2\t'+at+'\to\t80\t5;AO_o','AAPL\tAPPLE\t271.86\t-9.12\t-3.25\t2,1\t'+(at-4*86400)+'\tc\t100\to_O5;'].map(l=>l.split('\t'));
     const lit=it=>{it.quotes=q;const o=[];for(const t of [0,2000,5100,9000,9600,13000]){const d=renderItem(it,t).data;let n=0;for(let i=0;i<d.length;i+=4)n+=d[i]+d[i+1]+d[i+2]>60;o.push(n)}return o};
     const L=items.map(lit);items[1].quotes=[q[1].slice(0,6)];renderItem(items[1],0);const words=stkAsOf(stkRead(q[1]),90);const s=items[0].el.querySelector('[data-k=view]');s.value='each';s.oninput();return {same,v,L,words}});
   const t=await send(p);ok('stocks: the look is kept, picked and sent',r.same&&r.v.join()===',board'&&r.L.flat().every(n=>n>300)&&/^[A-Z]{3} CLOSE$/.test(r.words)&&/Done/.test(t)&&/@view=each\n.*view=board/s.test(S.show)&&!S.err.length,[r,S.show,S.err])},
 async 'film sent while it is read'(b){const [p,S]=await mk(b,WAVE);await loaded(p);await p.evaluate(async()=>{const it=items[0],w=[];it.stream={key:'film',parts:[new Uint8Array(5000)],done:false,failed:null,wait:()=>new Promise(r=>w.push(r))};it.busy=1;working++;updateSpace();
   setTimeout(()=>{it.stream.parts.push(new Uint8Array(3000));it.stream.done=true;w.forEach(f=>f());it.cardFile=null;it.blob=new Blob([new Uint8Array(8000)]);it.busy=0;working--},1200)});
  const r=await send(p),name=Object.keys(S.files).find(k=>/\.pjv$/.test(k));ok('a film sent while it is read counts as sent',/Done/.test(r)&&S.files[name]?.length===8000&&!await p.evaluate(()=>unsent()),[r,Object.keys(S.files),await p.evaluate(()=>[unsent(),sentSig,showSig()])])},
 async 'undo'(b){const [p,S]=await mk(b,NEW);await loaded(p);const names=()=>p.evaluate(()=>items.map(i=>i.name).join()+[...document.querySelectorAll('#items>.item .name')].map(e=>e.textContent).join());const a=await names();await p.click('#items .item:nth-child(2) .del');const n=await p.evaluate(()=>items.length);await p.click('.undo button');const c=await names(),same=await p.evaluate(()=>!unsent());await p.click('#items .item:nth-child(2) .del');const r=await send(p);ok('undo puts it back; Send asks before one goes away',n===2&&a===c&&same&&/Done/.test(r)&&S.dialogs.length===1&&/b\.gif off the screen/.test(S.dialogs[0]),[a,n,c,same,S.dialogs])},
 async 'send bar'(b){const [p,S]=await mk(b,NEW);await loaded(p);await p.waitForTimeout(700);const at=()=>p.evaluate(()=>[$('sendBar').hidden,$('barText').textContent]);const a=await at();await p.evaluate(()=>{setShuffle(true);scrollTo(0,0)});await p.waitForTimeout(600);const c=await at();await p.click('#barSend');await p.waitForFunction(()=>/On your screen/.test($('barText').textContent),null,{timeout:20000});await p.waitForTimeout(5600);const d=await at();ok('send bar: shows, sends, goes',a[0]&&!c[0]&&/Not on/.test(c[1])&&d[0]&&/shuffle/.test(S.show),[a,c,d])},
 async 'half picked'(b){const [p,S]=await mk(b,NEW);await loaded(p);await p.evaluate(()=>{$('nf').value=22});await p.click('#saveTime');const a=await p.textContent('#timeStatus'),none=!S.hits.some(h=>/settings/.test(h));await p.evaluate(()=>{$('nt').value=6});await p.click('#saveTime');await p.waitForFunction(()=>/ok/.test($('timeStatus').className));const c=await p.textContent('#timeStatus');const w=await p.evaluate(()=>{const e=items[1].el,h=e.querySelector('.whenHalf'),s=e.querySelector('[data-w=h1]'),o=[h.hidden];s.value='7';s.oninput();o.push(h.hidden);const t=e.querySelector('[data-w=h2]');t.value='9';t.oninput();o.push(h.hidden);return o});ok('night mode and When say what is missing',/both hours/.test(a)&&none&&/goes dark from 10/.test(c)&&w.join()==='true,false,true',[a,none,c,w])},
 async 'update offer'(b){const see=async (i,site,press)=>{const c=await b.newContext({...phone}),p=await c.newPage();let sent='';await p.route('**/*',r=>{const k=new URL(r.request().url()).pathname,f=k.split('/firmware/')[1],H={'Access-Control-Allow-Origin':'*'};
   if(f)return site[f]?r.fulfill(typeof site[f]==='string'?{body:site[f],headers:H}:{json:site[f],headers:H}):r.fulfill({status:404,contentType:'text/html',body:'<h1>404</h1>',headers:H});
   if(k==='/api/update'){sent=(/filename="([^"]*)"/.exec(r.request().postDataBuffer().toString('latin1'))||[])[1];return r.fulfill({json:{ok:true}})}
   if(k==='/')return r.fulfill({contentType:'text/html',body:html});if(k==='/api/info')return r.fulfill({json:i});return r.fulfill({contentType:'text/plain',body:''})});
   await p.goto('http://card.test/');await p.waitForFunction(()=>card&&card.fw);await p.waitForTimeout(800);const o=await p.evaluate(()=>[!$('updBox').hidden,!$('auBox').hidden]);
   if(press){await p.click('#updBtn');await p.waitForFunction(()=>/ok|err/.test($('updStatus').className));o.push(sent)}return o.join()};
  const wf={'info.json':{version:'9.0.0',app:{file:'wf2.bin',size:9}},'wf2.bin':'123456789'},both={...wf,'info-waveshare.json':{version:'9.0.0',app:{file:'pj-waveshare.bin',size:5}},'pj-waveshare.bin':'12345'};
  const W={...WAVE,autoUpdate:false},r=[await see({...NEW,board:'wf2',autoUpdate:true},both,1),await see(OLD,both,1),await see({...W,fw:'1.6.1'},both,1),await see({...W,fw:'1.6.2',autoUpdate:true},both),await see(W,wf)];
  ok('website update: each board gets its own file, none = no offer',r.join(' ')==='true,true,wf2.bin true,false,wf2.bin true,false,pj-waveshare.bin true,true false,false',r)},
 async 'video without internet'(b){const [p,S]=await mk(b,NEW),asked=[];p.on('request',r=>{if(/pjh264/.test(r.url()))asked.push(r.url())});await loaded(p);   // the encoder is in the page; an old browser (no unzip) asks for the file
  const make=()=>p.evaluate(async()=>{const c=document.createElement('canvas');c.width=128;c.height=64;const x=c.getContext('2d'),f=[];for(let i=0;i<8;i++){x.fillStyle='#204080';x.fillRect(0,0,128,64);x.fillStyle='#fc0';x.fillRect(i*9,20,20,20);f.push({img:x.getImageData(0,0,128,64),delay:42})}
   const r=await encodeH264(f,null,{h264x2:false});return r?r.blob.size:0});
  const n=await make();ok('makes a video with no internet',n>100&&!asked.length,[n,asked]);
  await p.evaluate(()=>{pjh264Bytes=null;delete window.DecompressionStream});const m=await make();ok('old browser: no video and no crash, asks for the file',m===0&&asked.length===2,[m,asked])},
 async 'worker code'(b){const [p]=await mk(b,NEW);const r=await p.evaluate(()=>{const s=pjv4Source();return !!s&&new Function(s+';return typeof Pjv4Writer+typeof hq2x+typeof toI420')()});ok('video worker finds its code',r==='functionfunctionfunction',r)},
};
const b = await chromium.launch(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : { channel: 'chrome' });
const list = Object.entries(T);
for (let i = 0; i < list.length; i += 4) await Promise.all(list.slice(i, i + 4).map(([n, f]) => f(b).catch(e => { failed++; console.log('FAIL', n, e.message.split('\n')[0]); })));
await b.close();
console.log(failed ? `\n${failed} app test(s) failed` : '\nAll app tests passed');
process.exit(failed ? 1 : 0);
