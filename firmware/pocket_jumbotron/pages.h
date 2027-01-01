// Two small pages the card serves itself (web.ino). In a header: Arduino's own reading of the .ino files trips over the quotes in them.
#pragma once
// The card's front page is a tiny starter: it loads the app (the full page) from the website, so the app
// updates without new firmware, and keeps a copy on the phone for when the website can't be reached. The app
// then runs on the card's own address, so its /api calls go straight to the card (an https page can't call
// http devices; an http page may load https code). No app at all: the built-in copy at /local, or on boards without
// room for one a line that says what to do. The first load gets longer, as there is nothing to fall back on.
static const char SHELL_HTML[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1"><title>Pocket Jumbotron</title><link rel=icon href=/favicon.ico></head>
<body style="background:#0b0d12;color:#9aa;font:16px system-ui,sans-serif;padding:20px"><p>Loading...</p><script>
(async()=>{
 let S=[')HTML" PJ_SITE R"HTML('],copy=false,h=null,ls=null,old=null;const app=t=>t.includes('/api/show');
 try{ls=localStorage;old=ls.getItem('pjApp')}catch(e){}
 try{const j=await(await fetch('/api/site')).json();S=j.sites;copy=j.copy}catch(e){}
 for(const s of S){try{const c=new AbortController();setTimeout(()=>c.abort(),old||copy?5000:20000);
  const r=await fetch(s+'app/index.html',{cache:'no-cache',signal:c.signal});
  if(r.ok){const t=await r.text();if(app(t)){h=t;window.PJ_SITE=s;try{ls&&ls.setItem('pjApp',h)}catch(e){}break}}}catch(e){}}
 if(!h)h=old;
 if(!h){if(copy){location.replace('/local');return}
  document.body.innerHTML='<h2 style="color:#ffbe3c">No internet</h2><p>Your phone found the screen, but it needs internet to load the app the first time. Check that this WiFi has internet, then try again. The screen keeps playing.</p><p><button style="font-size:18px;padding:12px 20px" onclick="location.reload()">Try again</button></p><p><a style="color:#5ac8ff" href="/repair">Still not working?</a></p>';
  return;}
 document.open();document.write(h);document.close();
})();
</script></body></html>)HTML";

// The page /repair: works without any website. Another website address (say, when the usual one is gone) and an update file.
static const char REPAIR_PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Repair</title>
<style>body{font:17px system-ui;background:#0b0d12;color:#dde;max-width:460px;margin:0 auto;padding:20px}p{color:#9aa}input,button{box-sizing:border-box;width:100%;margin:6px 0;padding:13px;font:17px system-ui;border-radius:10px;border:1px solid #334;background:#151924;color:#eee}button{background:#ffbe3c;color:#221;font-weight:600}</style>
<h2>Repair</h2><p>Your screen gets its app and its updates from a website. Only change something here if you were asked to.</p>
<h3>Website address</h3><input id="u" placeholder="https://..." autocapitalize="off" autocorrect="off"><button id="b">Save</button><p>Used when the usual one doesn't answer: <span id="d"></span></p>
<h3>Update file</h3><input id="f" type="file" accept=".bin"><p id="s"></p><p><a style="color:#5ac8ff" href="/">Back to the app</a></p>
<script>const $=i=>document.getElementById(i),say=t=>$('s').textContent=t;fetch('/api/site').then(r=>r.json()).then(j=>{$('u').value=j.own;$('d').textContent=j.usual});
$('b').onclick=async()=>{let u=$('u').value.trim();if(u&&!/^https:/.test(u))u='https://'+u.replace(/^http:\/\//,'');if(u&&!u.endsWith('/'))u+='/';$('u').value=u;try{const r=await fetch('/api/site?own='+encodeURIComponent(u),{method:'POST'});say(r.ok?'Saved.':await r.text())}catch(e){say('No answer from the screen. Try again.')}};
$('f').onchange=async()=>{const d=new FormData(),f=$('f').files[0];if(!f)return;d.append('firmware',f,f.name);say('Installing. Keep this page open.');try{const r=await fetch('/api/update',{method:'POST',body:d});say(r.ok?'Installed. The screen is restarting.':'Not installed: '+await r.text())}catch(e){say('The connection broke off. Try again.')}}</script></html>)HTML";
