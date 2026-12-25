// "What should it show?": the normal show, or the display picks what matters right now (the card's ymatter.ino). One card
// setting (settings mt=): 1 = the display picks, and what it may show: 2 weather, 4 birthdays and holidays, 8 the own show.
// Saved as soon as it is tapped, apart from Send; the show itself never changes. Hidden on cards and panels without it.
const MT_PARTS = [[2, 'Weather', 'Rain, umbrella, big changes, warnings'], [4, 'Birthdays and holidays', 'From the day before'], [8, 'My own show', 'Your pictures, when nothing urgent is going on']];
let mtBusy = false, mtWant = null;                // being saved now; tapped meanwhile
const mtNow = () => mtWant ?? card.matters;
function mtDraw() {
  const v = mtNow(), on = !!(v & 1);
  $('mtNormal').setAttribute('aria-checked', !on); $('mtPick').setAttribute('aria-checked', on);
  $('mtParts').hidden = !on; $('mtShow').hidden = !on;
  $('mtParts').querySelectorAll('input').forEach(i => { i.checked = !!(v & i.value); });
  $('mtShow').textContent = v & 8 ? 'Your screen picks for you now. Your pictures, messages and countdowns from this list take turns with the clock. It brings its own clock and weather.'
    : 'Your screen picks for you now, and "My own show" is off, so this list waits.';
}
function mtLoad() {                               // the card's answer is in (5-card.js showTime)
  const there = card.matters >= 0; $('mtBox').hidden = !there;
  if (!there) { $('mtShow').hidden = true; return; }
  if (!$('mtParts').children.length) for (const [bit, name, note] of MT_PARTS) {
    const l = document.createElement('label'); l.className = 'mtRow';
    l.innerHTML = '<span><b></b><span class="muted"></span></span><input type="checkbox" role="switch" class="tog">';
    l.querySelector('b').textContent = name; l.querySelector('.muted').textContent = note;
    const i = l.querySelector('input'); i.value = bit; i.onchange = () => mtSave(mtNow() ^ bit);
    $('mtParts').append(l);
  }
  mtDraw();
}
async function mtSave(v) {
  const st = $('mtStatus'); mtWant = v; mtDraw();
  if (mtBusy) return;                             // the loop below takes it along
  mtBusy = true; st.className = 'status'; st.textContent = 'Saving…';
  try {
    while (mtWant !== null && mtWant !== card.matters) { const w = mtWant; await api('/api/settings?mt=' + w, { method: 'POST', tries: 3 }); card.matters = w; }
    st.className = 'status ok'; st.textContent = card.matters & 1 ? 'Saved. Your screen picks from now on.' : 'Saved. Your screen plays your show.';
  } catch (err) { st.className = 'status err'; st.textContent = 'Couldn\'t save: ' + err.message; }
  mtWant = null; mtBusy = false; mtDraw();
}
$('mtNormal').onclick = () => { if (mtNow() & 1) mtSave(mtNow() & ~1); };
$('mtPick').onclick = () => { if (!(mtNow() & 1)) mtSave(mtNow() | 1); };
