// The friends' code (tools/friend-code.mjs). A link like .../?f=CODE is remembered on this phone or computer, so whoever got
// the link never types anything. docs/friends.txt holds the code's fingerprint, or "off" = open to everyone.
// window.pjFriend = { code, ok: Promise<boolean>, enter(code): Promise<boolean> }
(() => {
  'use strict';
  const KEY = 'pj-friend', clean = (s) => String(s || '').toUpperCase().replace(/[^A-Z0-9]/g, '');
  const keep = (c) => { try { localStorage.setItem(KEY, c); } catch {} };
  let kept = ''; try { kept = localStorage.getItem(KEY) || ''; } catch {}
  // A file that can't be read lets people in: a friend must never get stuck here because of a hiccup.
  const print = fetch('friends.txt', { cache: 'no-store' }).then(r => r.ok ? r.text() : 'off').then(t => t.trim(), () => 'off');
  const right = async (c) => {
    const want = await print;
    if (!/^[0-9a-f]{64}$/.test(want)) return true;
    if (!c) return false;
    const d = await crypto.subtle.digest('SHA-256', new TextEncoder().encode('pj:' + clean(c)));
    return [...new Uint8Array(d)].map(b => b.toString(16).padStart(2, '0')).join('') === want;
  };
  const me = window.pjFriend = { code: '', ok: null, async enter(c) { const ok = await right(c); if (ok && c) { me.code = c.trim().toUpperCase(); keep(me.code); } return ok; } };
  const given = new URLSearchParams(location.search).get('f') || '';
  me.ok = (async () => (given && await me.enter(given)) || await me.enter(kept))();
})();
