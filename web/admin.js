// Adminsidan, lika för LövGlöd och Hejaklack. Det som är unikt för produkten
// ligger i dess /product.js, som exporterar (allt utom fields får utelämnas):
//
//   export default {
//     hero, settings, sections,         HTML till sidan: i rubriken, bland
//                                       inställningarna och som egna avsnitt
//     advanced,                         tekniska inställningar, under Avancerat
//     test, testTitle,                  egen vy för att prova produkten, och
//                                       texten på knappen dit
//     css,                              egen stilmall
//     fields: ['brightness', …],        id på egna formulärfält; sparas och fylls
//                                       i av sidan under samma namn i /api/state
//     init(ui),                         en gång, när HTML:en är på plats
//     beforePoll(), render(state, ui),  före och efter varje hämtning av läget
//     headline(state), eyebrow, lead(state), chips(state), deviceRows(state)
//   }
//
// Det som bara den som byggt enheten behöver ligger hopfällt under Avancerat,
// som på LövGlöds sida: lägg det i advanced och deviceRows, inte i de andra.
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
// rader: [rubrik, färdig HTML]
const rows = (el, list) => { el.innerHTML = list.filter(Boolean).map(([k, v]) => `<tr><td>${esc(k)}</td><td>${v}</td></tr>`).join(''); };
const pad = n => String(n).padStart(2, '0');
const DAYS = ['sön', 'mån', 'tis', 'ons', 'tor', 'fre', 'lör'];
const when = s => { if (!s) return '—'; const d = new Date(s * 1000); return `${DAYS[d.getDay()]} ${d.getDate()}/${d.getMonth() + 1} ${pad(d.getHours())}:${pad(d.getMinutes())}`; };
const ago = s => { if (s < 90) return `${s} s`; if (s < 5400) return `${Math.round(s / 60)} min`; if (s < 172800) return `${Math.round(s / 3600)} h`; return `${Math.round(s / 86400)} d`; };
const ui = { $, toast, post, act, esc, rows, pad, when, ago, poll };

// ── produktens delar ────────────────────────────────────────────────────────
if (product.css) document.head.appendChild(document.createElement('style')).textContent = product.css;
$('heroSlot').innerHTML = product.hero ?? '';
$('settingsSlot').innerHTML = product.settings ?? '';
$('productSlot').innerHTML = product.sections ?? '';
$('advancedSlot').innerHTML = product.advanced ?? '';
$('testSlot').innerHTML = product.test ?? '';
$('testLink').textContent = product.testTitle ?? 'Testa';
$('testLink').hidden = !product.test;

// Testvyn har en egen adress (#testa), så att telefonens bakåtknapp fungerar.
function showView(scroll) {
  const test = location.hash === '#testa' && !!product.test;
  $('home').hidden = test;
  $('test').hidden = !test;
  if (scroll) window.scrollTo(0, 0);
}
addEventListener('hashchange', () => showView(true));
showView(false);

// ── inställningar ───────────────────────────────────────────────────────────
const FIELDS = ['name', 'goalDelayS', 'otaSource', 'otaBeta', 'statsLevel', ...product.fields];
// <output data-for=id data-unit=" %" data-zero="släckt"> bredvid ett reglage
// visar värdet.
function showRanges() {
  $('goalDelaySV').textContent = +$('goalDelayS').value ? `${$('goalDelayS').value} s` : 'av';
  document.querySelectorAll('output[data-for]').forEach(o => {
    const v = $(o.dataset.for).value;
    o.textContent = +v || !o.dataset.zero ? v + (o.dataset.unit ?? '') : o.dataset.zero;
  });
  $('betaWarn').hidden = !$('otaBeta').checked;
}
function fillForm(s) {
  for (const id of FIELDS) {
    const el = $(id);
    if (el.type === 'checkbox') el.checked = !!s[id]; else el.value = s[id];
  }
  $('debugPush').checked = s.debugPush;
  $('pushBox').hidden = !s.debugPush;
  showRanges();
}
function readForm() {
  const out = {};
  for (const id of FIELDS) {
    const el = $(id);
    out[id] = el.type === 'checkbox' ? el.checked
      : el.type === 'range' || el.type === 'number' || 'number' in el.dataset ? +el.value : el.value;
  }
  return out;
}
for (const id of FIELDS) $(id).addEventListener('input', () => { dirty = true; showRanges(); });
async function save() {
  await act(async () => { const r = await post('/api/settings', readForm()); dirty = false; poll(); return r; });
}
document.querySelectorAll('.save').forEach(b => b.addEventListener('click', save));

// ── testläge ────────────────────────────────────────────────────────────────
$('debugPush').addEventListener('change', () => act(async () => {
  const on = $('debugPush').checked;
  await post('/api/settings', { debugPush: on });
  $('pushBox').hidden = !on;
}));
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
$('showDebug').addEventListener('click', async () => {
  const pre = $('debug');
  if (!pre.hidden) { pre.hidden = true; return; }
  pre.textContent = 'Hämtar…'; pre.hidden = false;
  try { pre.textContent = await (await fetch('/api/debug')).text(); } catch (e) { pre.textContent = e.message; }
});

// ── läget ───────────────────────────────────────────────────────────────────
const LIVE = { intermission: 'paus', overtime: 'övertid', shootout: 'straffar', decided: 'slut' };
const game = (m, sep, mid) => `${m.home ? 'IFB' : esc(m.opp)} ${mid ?? sep} ${m.home ? esc(m.opp) : 'IFB'}`;
const score = (m, sep) => `${m.home ? m.us : m.them}${sep}${m.home ? m.them : m.us}`;
function render(s) {
  document.title = s.title;
  $('title').textContent = s.title;
  $('goalDelayS').max = s.goalDelayMax;
  const eyebrow = product.eyebrow ?? 'Just nu';
  $('eyebrow').textContent = s.name ? `${s.name} · ${eyebrow.toLowerCase()}` : eyebrow;
  $('headline').textContent = product.headline?.(s) ?? s.state;
  $('lead').textContent = product.lead?.(s) ?? (product.headline ? s.state : '');
  const { live: L, last, next, table: t } = s.match;
  const chips = [];
  if (L) chips.push('<span class="chip live">LIVE</span>');
  const plain = [s.push && 'Testläge', ...(product.chips?.(s) ?? []), !s.timeSynced && 'Klockan inte satt'];
  $('chips').innerHTML = chips.concat(plain.filter(Boolean).map(c => `<span class="chip">${esc(c)}</span>`)).join('');

  rows($('match'), [
    L && ['Live', `<b>${game(L, '', score(L, ' – '))}</b> · ${L.state === 'ongoing' ? `P${L.period} ${Math.floor(L.clock / 60)}:${pad(L.clock % 60)}` : LIVE[L.state] ?? esc(L.state)}${L.pp ? ` · ${L.pp === 'us' ? 'PP' : 'BP'}` : ''}`],
    ['Nästa match', next ? `${game(next, '–')} · ${when(next.start)}` : '—'],
    ['Senast', last ? `${game(last, '', score(last, '–'))} · ${last.won ? 'vinst' : 'förlust'}${last.so ? ' (str)' : last.ot ? ' (öt)' : ''}` : '—'],
    ['Tabellen', t ? `${t.pos}:a av ${t.teams} · ${t.points} p på ${t.played} matcher${t.zone ? ` · ${esc(t.zone)}` : ''}` : '—'],
    // Utan klocka är matchläget tyst avstängt, och det ska synas här.
    !s.timeSynced && ['Klocka', 'Inte satt: matchläge och mål är avstängda'],
  ]);
  const o = s.ota;
  rows($('device'), [
    ['Version', `v${esc(s.fw)}${o.onTrial ? ' · på prov, inte kvitterad' : ''}`],
    ['Uppdatering', !s.settings.otaSource ? 'av' : [
      o.result ? esc(o.result) + (o.checkedAt ? ` · ${when(o.checkedAt)}` : '') : 'Inte kollat sedan starten',
      o.onTrial ? 'kollar igen när den är kvitterad' : `nästa om ${Math.max(0, o.nextInMin)} min`].join(' · ')],
    ['Live-ström', s.shl.sse ? `ansluten · ${s.shl.frames} ramar` : L ? 'inte ansluten' : 'av (ingen match)'],
    s.shl.error && ['Senaste fel', esc(s.shl.error)],
    ['Adress', `${esc(s.ip)} · ${esc(s.host)}`],
    ['Signal', `${s.rssi} dBm`],
    ['Igång sedan', ago(s.uptime)],
    ['Senaste omstart', esc(s.resetReason)],
    ['Starter', `${s.boots}${s.badBoots ? ` · ${s.badBoots} onormala i rad` : ''}`],
    ['Ledigt minne', `${Math.round(s.heap / 1024)} kB`],
    s.stats.available && ['Senaste rapport', esc(s.stats.result)],
    ...(product.deviceRows?.(s) ?? []),
  ]);
  document.querySelectorAll('.statsBox').forEach(b => { b.hidden = !s.stats.available; });
  $('code').textContent = s.stats.code;
  product.render?.(s, ui);
}

async function poll() {
  try {
    product.beforePoll?.();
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
setInterval(poll, 2000);
