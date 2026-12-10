// Voice commands (Waveshare board only): listen mode and which commands are on. The card's voice.ino does the listening.
// Part of the card app: tools/build-web.mjs joins web/app/*.js in name order into one <script> in web/index.html.
let voiceState = null;
function voiceShow(v) {
  voiceState = v;
  const st = $('voiceStatus'); st.className = 'status';
  $('voiceMode').value = v.mode;
  $('voiceCmds').innerHTML = v.cmds.map(c =>
    `<label class="flex"><input type="checkbox" class="voiceCk" data-id="${c.id}" style="width:auto"${v.mask & (1 << (c.id - 1)) ? ' checked' : ''}> <span><b>${esc(c.name)}</b> <span class="muted">say "${esc(c.say)}"</span></span> <button class="secondary voiceTest" data-id="${c.id}" style="margin-left:auto">Try</button></label>`).join('');
  $('voiceCmds').querySelectorAll('.voiceCk').forEach(cb => cb.onchange = () => voiceSend('mask=' + [...$('voiceCmds').querySelectorAll('.voiceCk')].reduce((m, c) => m | (c.checked ? 1 << (c.dataset.id - 1) : 0), 0)));
  $('voiceCmds').querySelectorAll('.voiceTest').forEach(b => b.onclick = (e) => { e.preventDefault(); voiceSend('test=' + b.dataset.id); });
  st.textContent = (v.muted ? 'Sound is muted. ' : '') + (!v.mic ? 'No microphone found on this screen.' :
    v.mode && !v.running ? 'The voice recognizer did not start (see the card report).' :
    v.count ? `Last heard: ${v.heard} (${Math.round(v.heardAgoMs / 1000)} s ago).` : (v.mode ? 'Listening.' : 'Off.'));
}
async function voiceSend(q) {
  const st = $('voiceStatus'); st.className = 'status';
  try { voiceShow(await api('/api/voice?' + q, { method: 'POST' })); }
  catch (err) { st.className = 'status err'; st.textContent = 'Couldn\'t reach the screen: ' + err.message; }
}
async function voiceLoad() {
  $('voiceBox').hidden = card.board !== 'waveshare';
  if ($('voiceBox').hidden) return;
  try {
    const v = await api('/api/voice');
    if (!v.available) { $('voiceBox').hidden = true; return; }   // software built without the recognizer
    voiceShow(v);
  } catch { $('voiceBox').hidden = true; }
}
$('voiceMode').onchange = () => voiceSend('mode=' + $('voiceMode').value);
