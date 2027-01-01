// Adminsidan. LövGlöds egen sida (src/portal.cpp där) är förlagan: samma
// avsnitt, samma rader och samma ord. Det som är unikt för produkten ligger i
// dess /product.js, som exporterar (allt utom fields får utelämnas):
//
//   export default {
//     settings,                         HTML överst bland inställningarna
//     advanced,                         tekniska inställningar, under Avancerat
//     test, testTitle,                  egen vy för att prova produkten, och
//                                       vad den heter
//     css,                              egen stilmall
//     fields: ['brightness', …],        id på egna formulärfält; sparas och fylls
//                                       i av sidan under samma namn i /api/state
//     init(ui),                         en gång, när HTML:en är på plats
//     statusRows(state),                egna rader i Status och i Teknisk status,
//     deviceRows(state)                 [rubrik, färdig HTML, framhävd?]
//   }
//
// state.match är {live, next, last, table}, alla får saknas:
//   live  {opp, home, us, them, period, clock, state, pp}
//   next  {opp, home, start}      last {opp, home, us, them, when, won, ot, so}
//   table {pos, teams, points, played, zone}
import product from '/product.js';

const $ = id => document.getElementById(id);
let state = null;
let dirty = false;           // osparade ändringar: fyll inte i över dem

// ── hjälpare, också för product.js ──────────────────────────────────────────
function toast(msg) {
  const t = $('toast'); t.textContent = msg; t.classList.add('on');
  clearTimeout(toast.h); toast.h = setTimeout(() => t.classList.remove('on'), 2200);
}
async function post(url, body) {
  const r = await fetch(url, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body ?? {}) });
  const txt = await r.text();
  if (!r.ok) throw new Error(txt || r.statusText);
  return txt ? JSON.parse(txt) : {};
}
// Gör något mot enheten och säg hur det gick.
async function act(fn) {
  try { const r = await fn(); if (r?.msg) toast(r.msg); } catch (e) { toast(e.message); }
}
const esc = s => String(s ?? '').replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
// rader: [rubrik, färdig HTML, framhävd?]
const rows = (el, list) => { el.innerHTML = list.filter(Boolean).map(([k, v, hi]) => `<tr><td>${esc(k)}</td><td${hi ? ' class="ok"' : ''}>${v}</td></tr>`).join(''); };
const pad = n => String(n).padStart(2, '0');
const DAYS = ['sön', 'mån', 'tis', 'ons', 'tor', 'fre', 'lör'];
const clock = d => `${pad(d.getHours())}:${pad(d.getMinutes())}`;
const when = s => { if (!s) return '—'; const d = new Date(s * 1000); return `${DAYS[d.getDay()]} ${d.getDate()}/${d.getMonth() + 1} ${clock(d)}`; };
const ui = { $, toast, post, act, esc, rows, pad, when, poll };

// ── produktens delar ────────────────────────────────────────────────────────
if (product.css) document.head.appendChild(document.createElement('style')).textContent = product.css;
$('settingsSlot').innerHTML = product.settings ?? '';
$('advancedSlot').innerHTML = product.advanced ?? '';
$('testSlot').innerHTML = product.test ?? '';
$('testLink').textContent = product.testTitle ?? 'Testa';
$('testLink').hidden = !product.test;

// ── vyer ────────────────────────────────────────────────────────────────────
// Testvyn och felsökningen har egna adresser, så att bakåtknappen fungerar.
const view = () => (location.hash === '#testa' && product.test ? 'test' : location.hash === '#felsokning' ? 'debugView' : 'home');
function showView() {
  for (const id of ['home', 'test', 'debugView']) $(id).hidden = id !== view();
  if (view() === 'debugView') loadDebug();
  renderHead();
}
async function loadDebug() {
  const pre = $('debug');
  pre.textContent = 'Hämtar…';
  try { pre.textContent = await (await fetch('/api/debug')).text(); } catch (e) { pre.textContent = e.message; }
}
function renderHead() {
  if (!state) return;
  const s = state, v = view();
  $('eyebrow').textContent = v === 'home' ? [s.name, `v${s.fw}`, s.ip].filter(Boolean).join(' · ') : 'Admin';
  $('heading').textContent = v === 'home' ? s.title : v === 'test' ? product.testTitle ?? 'Testa' : 'Felsökning';
  $('lead').innerHTML = `Läge: <b>${esc(s.state)}</b>`;
}
addEventListener('hashchange', () => { showView(); window.scrollTo(0, 0); });

// ── inställningar ───────────────────────────────────────────────────────────
const FIELDS = ['name', 'goalDelayS', 'otaSource', 'otaBeta', 'statsLevel', 'debugPush', ...product.fields];
// <output data-for=id data-unit=" %" data-zero="släckt"> bredvid ett reglage
// visar värdet. data-number och data-bool på en select säger vad den sparas som.
function showRanges() {
  document.querySelectorAll('output[data-for]').forEach(o => {
    const v = $(o.dataset.for).value;
    o.textContent = +v || !o.dataset.zero ? v + (o.dataset.unit ?? '') : o.dataset.zero;
  });
  $('betaWarn').hidden = $('otaBeta').value !== '1';
}
function fillForm(s) {
  for (const id of FIELDS) {
    const el = $(id);
    if (el.type === 'checkbox') el.checked = !!s[id];
    else el.value = 'bool' in el.dataset ? +!!s[id] : s[id];
  }
  showRanges();
}
function readForm() {
  const out = {};
  for (const id of FIELDS) {
    const el = $(id);
    out[id] = el.type === 'checkbox' ? el.checked
      : 'bool' in el.dataset ? el.value === '1'
      : el.type === 'range' || el.type === 'number' || 'number' in el.dataset ? Math.round(+el.value) : el.value;
  }
  return out;
}
for (const id of FIELDS) $(id).addEventListener('input', () => { dirty = true; showRanges(); });
document.querySelectorAll('.save').forEach(b => b.addEventListener('click', () => act(async () => {
  const r = await post('/api/settings', readForm());
  dirty = false; poll();
  return r;
})));

// ── felsökningsläget ────────────────────────────────────────────────────────
$('pushGo').addEventListener('click', () => act(async () => {
  await post('/api/push', { live: {
    us: +$('pUs').value, them: +$('pThem').value, period: +$('pPeriod').value,
    clock: Math.round(+$('pClock').value * 60), state: $('pState').value, pp: $('pPP').value || null,
  } });
  poll();
  return { msg: 'Matchläget visas' };
}));
$('pushEnd').addEventListener('click', () => act(async () => {
  await post('/api/push', { end: true }); poll();
  return { msg: 'Tillbaka till SHL' };
}));

// ── knappar ─────────────────────────────────────────────────────────────────
document.querySelectorAll('[data-post]').forEach(b => b.addEventListener('click', () => {
  if (b.dataset.confirm && !confirm(b.dataset.confirm)) return;
  act(async () => { const r = await post(b.dataset.post); setTimeout(poll, 1500); return r; });
}));

// ── läget ───────────────────────────────────────────────────────────────────
const LIVE = { intermission: 'paus', overtime: 'övertid', shootout: 'straffar', decided: 'slut' };
const game = (m, mid) => `${m.home ? 'IFB' : esc(m.opp)} ${mid} ${m.home ? esc(m.opp) : 'IFB'}`;
const score = (m, sep) => `${m.home ? m.us : m.them}${sep}${m.home ? m.them : m.us}`;
function updateStatus(s) {
  const o = s.ota;
  if (!s.settings.otaSource) return 'Av — ingen uppdateringskälla';
  const t = o.result ? esc(o.result) + (o.checkedAt ? ` · kollade ${clock(new Date(o.checkedAt * 1000))}` : '')
    : o.onTrial ? `Nyss uppdaterad till ${esc(s.fw)} — provkörs` : 'Inte kollat sedan starten';
  const m = o.nextInMin;
  return t + (o.onTrial ? ' · kollar igen när den är kvitterad' : m > 0 ? ` · nästa om ${m < 60 ? `${m} min` : `${Math.round(m / 60)} h`}` : ' · kollar strax');
}
function render(s) {
  document.title = `${s.title} — Admin`;
  $('title').textContent = s.title;
  $('goalDelayS').max = s.goalDelayMax;
  renderHead();
  const { live: L, last, next } = s.match, set = s.settings;
  rows($('match'), [
    ['Läge', esc(s.state), true],
    s.stats.available && ['Kod', esc(s.stats.code)],
    // Felsökningsläge betyder att enheten inte följer SHL. Det ska synas även
    // för den som aldrig fäller ut Avancerat.
    set.debugPush && ['Felsökningsläge', 'På — tar emot push på /api/push', true],
    L ? ['Pågående match', game(L, '–'), true] : ['Nästa match', next ? `${game(next, '–')} · ${when(next.start)}` : '—'],
    ['Senaste resultat', last ? `${game(last, score(last, '–'))}${last.so ? ' (str)' : last.ot ? ' (öt)' : ''}` : '—'],
    ['Ställning nu', L ? `${score(L, '–')} · ${L.state === 'ongoing' ? `P${L.period} ${Math.floor(L.clock / 60)}:${pad(L.clock % 60)}` : LIVE[L.state] ?? esc(L.state)}${L.pp ? ` · ${L.pp === 'us' ? 'PP' : 'BP'}` : ''}` : '—'],
    ...(product.statusRows?.(s, ui) ?? []),
    // Utan klocka är matchläget tyst avstängt, och det ska synas här.
    !s.timeSynced && ['Klocka', 'INTE synkad — matchläge och mål är avstängda'],
  ]);
  const now = new Date(s.time * 1000);
  rows($('device'), [
    ['Datakälla', s.push ? 'push från mockservern' : 'shl.se (skarp)', s.push],
    ['Klocka', s.timeSynced ? `${now.getFullYear()}-${pad(now.getMonth() + 1)}-${pad(now.getDate())} ${clock(now)}` : 'INTE synkad', s.timeSynced],
    ['Live-ström', s.shl.sse ? 'Ansluten' : 'Av'],
    ...(product.deviceRows?.(s, ui) ?? []),
    ['WiFi-nät', `${esc(s.ssid)} (${esc(s.ip)})`],
    ['Signal', `${s.rssi} dBm`],
    ['Ledigt minne', `${Math.floor(s.heap / 1024)} kB`],
    ['Upptid', `${Math.floor(s.uptime / 60)} min`],
    ['Senaste omstart', esc(s.resetReason)],
    ['Omstarter', `${s.badBoots} onormala i rad (${s.boots} starter totalt)`, s.badBoots > 0],
    ['Firmware', esc(s.fw) + (s.ota.onTrial ? ' — på prov, inte kvitterad' : ''), s.ota.onTrial],
    ['Uppdatering', updateStatus(s)],
    ['Kanal', set.otaBeta ? 'Beta' : 'Stabil'],
    s.stats.available && ['Driftstatistik', ['Av', 'Grund', 'Utökad'][set.statsLevel]],
  ]);
  $('pushBox').hidden = !set.debugPush;
  document.querySelectorAll('.statsBox').forEach(b => { b.hidden = !s.stats.available; });
  $('code').textContent = s.stats.code;
}

async function poll() {
  try {
    const s = await (await fetch('/api/state')).json();
    const first = !state;
    state = s;
    if (first || !dirty) fillForm(s.settings);
    render(s);
  } catch (e) {
    console.error(e);
    $('lead').textContent = 'Får inget svar…';
  }
}

product.init?.(ui);
await poll();
showView();
setInterval(poll, 2000);
