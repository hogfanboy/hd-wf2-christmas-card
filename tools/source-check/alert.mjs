// Turns the report of check.mjs into alerts: one GitHub issue per source, in the repository this runs in. GitHub emails its
// owner about it, the issue closes by itself once the source works again, and Claude is woken if this copy has set that up.
//   broken: an issue right away (check.mjs tried three times). down: only after a day without a single good answer.
// Environment: GITHUB_REPOSITORY, GH_TOKEN (issues: write), CLAUDE_FIRE_URL + CLAUDE_FIRE_TOKEN (both optional).
// Usage: node tools/source-check/alert.mjs report.json state.json
import fs from 'node:fs';
import { execFileSync } from 'node:child_process';

const [reportFile, stateFile] = process.argv.slice(2), repo = process.env.GITHUB_REPOSITORY, owner = repo.split('/')[0];
const DAY = 24 * 3600 * 1000, LABEL = 'source-check';
const read = (f, or) => { try { return JSON.parse(fs.readFileSync(f, 'utf8')); } catch { return or; } };
const api = (method, path, body) => JSON.parse(execFileSync('gh', ['api', '-X', method, `repos/${repo}/${path}`, ...(body ? ['--input', '-'] : [])], { input: body && JSON.stringify(body), encoding: 'utf8' }) || 'null');

// No report: the check itself fell over. That must not go unnoticed either.
const report = read(reportFile, { at: new Date().toISOString(), sources: [{ id: 'check', name: 'The daily check itself', state: 'broken', what: 'it stopped with an error (see its log on the Actions page)' }] });
if (report.sources[0].id !== 'check') report.sources.push({ id: 'check', name: 'The daily check itself', state: 'ok' });
const since = read(stateFile, {}), now = Date.parse(report.at);   // source -> when it stopped working

const mark = (id) => `<!-- source-check:${id} -->`;
const open = api('GET', `issues?state=open&labels=${LABEL}&per_page=100`);
const text = (s) => String(s).replaceAll('`', "'").replaceAll('@', '(at)');
const news = [];
for (const s of report.sources) {
  const was = open.find((i) => i.user.type === 'Bot' && i.body?.includes(mark(s.id)));   // (anyone can open issues here: only our own count)
  if (s.state === 'ok' || s.state === 'off') {
    delete since[s.id];
    if (was) {
      api('POST', `issues/${was.number}/comments`, { body: 'It works again.' });
      api('PATCH', `issues/${was.number}`, { state: 'closed', state_reason: 'completed' });
      console.log(`${s.id}: works again, closed #${was.number}`);
    }
    continue;
  }
  since[s.id] ??= now;
  if (was || (s.state === 'down' && now - since[s.id] < DAY)) { console.log(`${s.id}: ${s.state}, ${was ? `#${was.number} is open` : 'waiting for a day'}`); continue; }
  const title = `${report.test ? 'TEST: ' : ''}${s.name}: ${s.state === 'broken' ? 'the cards can\'t use it' : 'no answer for a day'}`;
  const body = [mark(s.id), `@${owner} The daily check found a problem${report.test ? ' (made up, only to try this alert: the next check closes it)' : ''}.`, '',
    `- **Source:** ${s.name}`, `- **What's wrong:** ${text(s.what)}`,
    ...(s.url ? [`- **Asked:** \`${text(s.url)}\` (HTTP ${s.status})`] : []),
    ...(s.answer ? ['', 'Start of the answer:', '```', text(s.answer), '```'] : []), '',
    'This closes by itself once the source works again. How the check works: `tools/source-check/README.md`.'].join('\n');
  const i = api('POST', 'issues', { title, body, labels: [LABEL] });
  news.push(i.html_url);
  console.log(`${s.id}: opened #${i.number}`);
}
fs.writeFileSync(stateFile, JSON.stringify(since));

const { CLAUDE_FIRE_URL: fire, CLAUDE_FIRE_TOKEN: token } = process.env;
if (news.length && fire && token) {              // one run for all of them; no second try, it would start a second one
  const r = await fetch(fire, { method: 'POST', headers: { Authorization: `Bearer ${token}`, 'anthropic-version': '2023-06-01', 'anthropic-beta': 'experimental-cc-routine-2026-04-01', 'Content-Type': 'application/json' },
    body: JSON.stringify({ text: `${report.test ? 'TEST. ' : ''}New source-check issues: ${news.join(' ')}` }) }).catch((e) => ({ ok: false, status: e.message }));
  console.log(r.ok ? 'Claude is on it' : `::warning::Claude couldn't be started (${r.status}). The issue is there.`);
}
