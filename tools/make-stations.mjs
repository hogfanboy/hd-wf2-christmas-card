// The US airports whose hourly weather reports the now screen uses: writes firmware/pocket_jumbotron/wx_stations.h and
// web/app/3-stations.js. Run it by day (US): it keeps the airports with a full station (AO2: sees rain and snow) and a
// person or tower adding to the report (no AUTO), because the machine alone sees no clouds above 12,000 ft.
//   node tools/make-stations.mjs [saved currents.json]
import { readFileSync, writeFileSync } from 'node:fs';
const src = process.argv[2] ? JSON.parse(readFileSync(process.argv[2])) : await (await fetch('https://mesonet.agron.iastate.edu/api/1/currents.json?networkclass=ASOS&country=US')).json();
const st = src.data.filter(s => s.raw?.includes(' AO2') && !s.raw.includes(' AUTO ') && /^[A-Z0-9]{3,4}$/.test(s.station) && /^[A-Z]{2}_ASOS$/.test(s.network))
  .map(s => [s.station, s.network.slice(0, 2), Math.round(s.lat * 100), Math.round(s.lon * 100)]).sort((a, b) => a[0] < b[0] ? -1 : 1);
if (st.length < 300) throw new Error('only ' + st.length + ' airports: run it by day');
writeFileSync('firmware/pocket_jumbotron/wx_stations.h', `// Made by tools/make-stations.mjs: ${st.length} US airports, id, state, position in 1/100 degrees.
#pragma once
struct WxStation { char id[4], st[2]; int16_t lat, lon; };   // id is not closed with a 0 when it has 4 letters
static const WxStation WX_STATIONS[] = {
${st.map(([i, s, a, o]) => `{{${[...i].map(c => `'${c}'`)}},{'${s[0]}','${s[1]}'},${a},${o}}`).reduce((l, x, k) => (l + (k ? k % 6 ? ',' : ',\n' : '') + x), '')}};\n`);
writeFileSync('web/app/3-stations.js', `// Made by tools/make-stations.mjs: US airports, "id state lat lon" in 1/100 degrees.
const WX_STATIONS = '${st.map(s => s.join(' ')).join(',')}';\n`);
console.log(st.length, 'airports');
