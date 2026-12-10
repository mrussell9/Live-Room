'use strict';
const $ = (tag, cls, txt, at) => { const e = document.createElement(tag); if (cls) e.className = cls; if (txt != null) e.textContent = txt; if (at) for (const k in at) e.setAttribute(k, at[k]); return e; };
const S = (inner, w, h, vb) => `<svg width="${w}" height="${h}" viewBox="${vb || `0 0 ${w} ${h}`}" style="fill:none">${inner}</svg>`;
const use = (id, n = 14) => `<svg width="${n}" height="${n}"><use href="#i-${id}"/></svg>`;
const clamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));
const put = (e, x, y, w, h) => { e.style.left = x + 'px'; e.style.top = y + 'px'; if (w != null) e.style.width = w + 'px'; if (h != null) e.style.height = h + 'px'; return e; };
const EXPAND = S('<path d="M8.5 2.5h3v3M11.5 2.5l-4 4M5.5 11.5h-3v-3M2.5 11.5l4-4" stroke="currentColor" stroke-width="1.4"/>', 14, 14);

/* ---------------------------------------------------------------- the band (as in the Stage mockups) */
const BAND = [
  { id: 'yash', name: 'Yash', type: 'guitar', inst: 'Electric', plugin: 'Tone King Imperial MKII X', preset: 'Edge of breakup', board: 'toneking', x: 110, y: 812, hit: [0, 430, 350, 380], lvl: .8, input: 'Input 1', at: 'Front left' },
  { id: 'john', name: 'John', type: 'bass', inst: 'Bass', plugin: 'Darkglass Ultimate', preset: 'Tight and gritty', board: 'darkglass', x: 425, y: 618, hit: [325, 375, 180, 240], lvl: .83, input: 'Input 3', at: 'Back left' },
  { id: 'ana', name: 'Ana', type: 'vocals', inst: 'Vocals', plugin: 'Mantra', preset: 'Lead vocal', voice: 1, x: 548, y: 842, hit: [480, 300, 130, 530], lvl: .85, input: 'Input 5', at: 'Front, left of the middle' },
  { id: 'mason', name: 'Mason', type: 'drums', inst: 'Drums', plugin: 'Superior Drummer 3', preset: 'Tight studio kit', kit: 1, x: 750, y: 612, hit: [610, 290, 270, 270], lvl: .9, input: 'MIDI: drum module', at: 'Drum riser' },
  { id: 'ben', name: 'Ben', type: 'vocals', inst: 'Vocals', plain: 'vocals', x: 952, y: 842, hit: [890, 300, 130, 530], lvl: .72, input: 'Input 6', at: 'Front, right of the middle' },
  { id: 'priya', name: 'Priya', type: 'keys', inst: 'Keys', plain: 'keys', warn: 1, x: 1072, y: 572, hit: [980, 455, 190, 100], lvl: .64, input: 'Inputs 7 and 8', at: 'Back right' },
  { id: 'zoe', name: 'Zoe', type: 'guitar', inst: 'Acoustic', plain: 'acoustic', x: 1203, y: 604, hit: [1160, 400, 90, 195], lvl: .7, input: 'Input 4', at: 'Right wall' },
  { id: 'lee', name: 'Lee', type: 'guitar', inst: 'Electric', plugin: 'Archetype Nolly X', preset: 'Crunch rhythm', board: 'nolly', x: 1300, y: 812, hit: [1160, 430, 340, 370], lvl: .81, input: 'Input 2', at: 'Front right' },
];
const who = id => BAND.find(p => p.id === id);
const PLAIN = {
  vocals: { pic: '../../Assets/vocals.png', h: 'sings straight into the room', t: 'The microphone goes from the audio interface to everyone\'s headphones and the recording as it is. A plugin can add tuning, warmth and echo.' },
  acoustic: { pic: '../../Assets/guitar_acoustic.png', h: 'plays straight into the room', t: 'The guitar goes from the audio interface to everyone\'s headphones and the recording as it is. A plugin can add an amp, pedals or echo.' },
  keys: { pic: '../../Assets/keys.png', h: 'plays straight into the room', t: 'The keyboard\'s own sound goes from the audio interface to everyone\'s headphones and the recording as it is.' },
};

/* ---------------------------------------------------------------- values, and one undo for all of them */
const V = {}, DEF = {}, undoStack = [], redoStack = [];
let live = [];                                         // what has to be drawn again when a value changes
const key = (p, param) => p.id + '|' + param;
const get = (p, param, d = 0) => { const k = key(p, param); if (!(k in V)) V[k] = DEF[k] = d; return V[k]; };
const redraw = () => live.forEach(f => f());
const put_ = (p, param, v) => { V[key(p, param)] = v; redraw(); };
function change(p, param, v, label) { const from = V[key(p, param)]; if (from === v) return; undoStack.push({ p, param, from, to: v, label }); redoStack.length = 0; put_(p, param, v); }
function did(p, param, from, label) { const to = V[key(p, param)]; if (from !== to) { undoStack.push({ p, param, from, to, label }); redoStack.length = 0; redraw(); } }
function undo(back = true) {
  const a = back ? undoStack : redoStack, b = back ? redoStack : undoStack, u = a.pop();
  if (!u) return;
  b.push(u); put_(u.p, u.param, back ? u.from : u.to);
  help((back ? 'Undid: ' : 'Did again: ') + u.label + '.', u.p.id === ST.who ? '' : 'It was ' + u.p.name + '\'s.', [['Cmd Z', 'undo'], ['Shift Cmd Z', 'redo']]);
}
const num = t => { const m = /([+-]?[\d.]+)\s*(.*)/.exec(t), k = m[2] === 'kHz'; return { n: +m[1] * (k ? 1000 : 1), u: k ? 'Hz' : m[2], d: (m[1].split('.')[1] || '').length, plus: m[1][0] === '+' }; };
function words(range, v) {                             // a value in the plugin's own units, through its low, middle and high readings
  const a = num(range[0]), m = num(range[1]), z = num(range[2]), f = clamp((m.n - a.n) / (z.n - a.n), .01, .99), n = a.n + (z.n - a.n) * Math.pow(v, Math.log(f) / Math.log(.5));
  if (a.u === 'Hz') return n >= 1000 ? (n / 1000).toFixed(2) + ' kHz' : n.toFixed(n < 10 ? 2 : 0) + ' Hz';
  return (a.plus && n > 0 ? '+' : '') + n.toFixed(a.u === 'ms' ? (n < 100 ? 1 : 0) : Math.min(a.d, 2)) + ' ' + a.u;
}
function unwords(range, t) {
  let n = parseFloat(t.replace(/[^\d.+-]/g, '')); if (isNaN(n)) return null; if (/k/i.test(t)) n *= 1000;
  let lo = 0, hi = 1; const up = num(range[2]).n > num(range[0]).n;
  for (let i = 0; i < 40; i++) { const m = (lo + hi) / 2, w = num(words(range, m)).n; if ((w < n) === up) lo = m; else hi = m; }
  return (lo + hi) / 2;
}
const NOTES = [64, 32, 16, 8, 4, 2, 1].flatMap(d => ['1/' + d + 'T', '1/' + d, '1/' + d + 'D']);

/* ---------------------------------------------------------------- state of the mockup */
const Q = new URLSearchParams(location.hash.slice(1) || location.search.slice(1));
const ST = { size: Q.get('size') || '1440x900', ver: Q.get('ver') || 'a', still: Q.get('still') === '1' || matchMedia('(prefers-reduced-motion: reduce)').matches, who: null, last: null, pedal: null, set: Q.get('set') === '1', piece: 'snare' };
const app = document.getElementById('app');
let win, view, room, pic, screen, body, helpEl, tip, head, stripEl;

function help(name, say, acts) {
  helpEl.textContent = '';
  helpEl.append($('span', 'lr-help__name', name), $('span', '', say || ''));
  for (const [k, t] of acts || []) { const a = $('span', 'lr-help__act', k + ' '); a.append($('span', '', t)); helpEl.append(a); }
  const r = $('span', 'lr-help__right'); r.append($('span', '', 'All changes saved'), $('span', 'lr-key', '?')); helpEl.append(r);
}
const tells = (e, f) => { e.addEventListener('pointerenter', () => help(...f())); e.addEventListener('focus', () => help(...f())); };
const homeHelp = () => help('The room.', '', [['Click', 'a player to open their sound']]);

/* ---------------------------------------------------------------- the window round it */
function build() {
  const [W, H] = ST.size.split('x').map(Number);
  app.textContent = '';
  document.body.classList.toggle('is-bare', Q.get('bare') === '1');
  const bar = $('div', 'mk-bar'); bar.append($('b', '', 'A player\'s own screen: interactive mockup'));
  const group = (title, list, now, go) => { const s = $('span', '', title + ' '); for (const [v, t] of list) { const b = $('button', 'lr-btn' + (v === now ? ' is-on' : ''), t); b.onclick = () => { go(v); build(); }; s.append(b); } bar.append(s); };
  group('Window', [['1240x660', '1240 x 660'], ['1440x900', '1440 x 900'], ['1920x1080', '1920 x 1080']], ST.size, v => { ST.size = v; });
  group('Version', [['a', 'A: over the whole Stage'], ['b', 'B: beside the room']], ST.ver, v => { ST.ver = v; });
  group('Motion', [[false, 'Slides'], [true, 'Reduce Motion: fades']], ST.still, v => { ST.still = v; });
  app.append(bar, $('div', 'mk-note', 'Click a player, a name tag or an entry in the strip. Drag a knob up or down (Shift: fine), double-click it for the plugin\'s default; double-click a pedal\'s face or use its corner button to enlarge it. Escape goes back one step. Cmd Z undoes.'));
  win = $('div', 'mk-win lr'); win.style.width = W + 'px'; win.style.height = H + 'px'; app.append(win);
  win.insertAdjacentHTML('beforeend', `<div class="lr-bar lr-bar--shell"><span class="lr-lights"><i></i><i></i><i></i></span><svg class="mk-logo" viewBox="0 0 18 18" style="fill:none"><rect x="1.5" y="1.5" width="15" height="15" rx="3" stroke="#e8e8e8" stroke-width="1.6"/><circle cx="9" cy="9" r="3" fill="#e5533d"/></svg>
    <div class="lr-tabs"><div class="lr-tab is-current">Stage</div><div class="lr-tab">Mixes</div><div class="lr-tab">Studio</div></div><span class="lr-grow"></span>
    <span class="lr-status"><i class="lr-dot lr-dot--ok"></i>UMC1820 &middot; 48 kHz &middot; 5.8 ms</span><span class="lr-status" style="gap:3px">${use('phone')}3</span><span class="lr-sep"></span>
    <span class="lr-bar__label">Output</span><div style="width:132px;padding-right:8px"><div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i><i class="lr-meter__ch" style="--lvl:.74;--peak:.86"></i><i class="lr-meter__ch" style="--lvl:.70;--peak:.84"></i></div></div>
    <div class="lr-fader lr-fader--h" style="width:76px;--pos:.79"><i class="lr-fader__cap"></i></div><span class="lr-field lr-field--num" style="width:62px">&#8722;3.0<span class="lr-field__unit">dB</span></span><span class="lr-sep"></span><span class="lr-btn lr-btn--icon lr-btn--flat" style="margin-right:6px">${use('gear', 16)}</span></div>
    <div class="lr-bar"><span class="lr-btn">${use('plus')}Add player</span><span class="lr-sep"></span><span class="lr-btn lr-btn--icon">${use('prev')}</span><span class="lr-select" style="width:170px">2 &nbsp;Quiet 8856</span><span class="lr-btn">Next: 3 &nbsp;Harbour lights${use('next', 12)}</span><span class="lr-sep"></span>
    <span class="lr-btn lr-btn--icon is-on">${use('click')}</span><span class="lr-field lr-field--num" style="width:74px">120.0<span class="lr-field__unit">bpm</span></span><span class="lr-select" style="width:58px">4/4</span><span class="lr-btn">Tap</span><span class="lr-grow"></span>
    <span class="lr-bar__label">Song</span><span class="lr-select" style="width:150px">Quiet 8856</span><span class="lr-btn lr-btn--l lr-btn--rec" style="padding:0 14px;min-width:132px;font-size:13px">${use('rec', 12)}Record take</span></div>`);
  view = $('div', 'rs-view' + (ST.still ? ' is-still' : '')); win.append(view);
  room = $('div', 'rs-room'); view.append(room);
  pic = $('div', 'rs-pic'); pic.innerHTML = '<img src="img/stage-r-home.jpg" alt="The room, with everyone\'s gear">'; room.append(pic, $('div', 'rs-dim'));
  for (const p of BAND) {
    const h = $('button', 'rs-hit', '', { tabindex: -1, 'aria-label': p.name }), t = $('button', 'rs-tag'); p.tag = t; p.hit = h;
    t.style.setProperty('--lr-id', `var(--lr-id-${p.type})`); t.append($('span', '', p.name)); if (p.warn) t.append($('i', 'lr-dot lr-dot--warn'));
    for (const e of [h, t]) { e.onclick = () => open(p.id); tells(e, () => [p.name + '.', p.inst + (p.plugin ? ', through ' + p.plugin + '.' : ', straight into the room.'), [['Click', 'open ' + p.name + '\'s sound']]]); e.addEventListener('pointerenter', () => t.classList.add('is-hover')); e.addEventListener('pointerleave', () => { t.classList.remove('is-hover'); if (!ST.who) homeHelp(); }); }
    room.append(h, t);
  }
  const back = $('button', 'rs-back', '', { 'aria-label': 'Whole room' }); back.innerHTML = `<span>${use('prev', 12)}Whole room</span>`; back.onclick = close; tells(back, () => ['Whole room.', '', [['Click or Escape', 'back to the whole band']]]); view.append(back); view.back = back;
  screen = $('div', 'rs-screen', null, { role: 'region' }); view.append(screen);
  head = $('div', 'rs-head'); const inn = $('div', 'rs-in'); body = $('div', 'rs-body'); inn.append(body); screen.append(head, inn); screen.inn = inn;
  stripEl = $('div', 'rs-strip' + (W < 1400 ? ' is-tight' : '')); win.append(stripEl);
  for (const p of BAND) {
    const e = $('button', 'rs-ent'); p.ent = e; e.style.setProperty('--lr-id', `var(--lr-id-${p.type})`);
    e.innerHTML = `<h5>${p.name}${p.warn ? '<i class="lr-dot lr-dot--warn" style="margin-left:6px"></i>' : ''}<small>Mix</small></h5><div class="r"><i class="rs-live"></i><span class="n">${p.inst}</span><span class="lr-lb lr-lb--mute">M</span><div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i><i class="lr-meter__ch" style="--lvl:${p.lvl};--peak:${p.lvl + .07}"></i><i class="lr-meter__ch" style="--lvl:${p.lvl - .03};--peak:${p.lvl + .05}"></i></div></div>`;
    const m = e.querySelector('.lr-lb'); p.m = m; m.onclick = ev => { ev.stopPropagation(); change(p, 'mute', get(p, 'mute') ? 0 : 1, 'Mute ' + p.name); };
    e.onclick = () => open(p.id); tells(e, () => [p.name + '.', ST.who && ST.who !== p.id ? 'Their sound opens in place of this one.' : '', [['Click', 'open ' + p.name + '\'s sound']]]); stripEl.append(e);
  }
  helpEl = $('div', 'lr-help'); win.append(helpEl); homeHelp();
  tip = $('div', 'tip'); tip.hidden = true; win.append(tip);
  const now = ST.who; ST.who = null;
  win.classList.add('is-now'); place(); if (now) open(now, true); void win.offsetWidth; setTimeout(() => win.classList.remove('is-now'), 30);
}

function sizes() {
  const W = win.clientWidth, H = view.clientHeight, strip = ST.ver === 'a' ? Math.round(clamp(W * .097, 112, 190)) : Math.round(W * .36);
  return { W, H, strip };
}
function place() {                                      // the still picture: whole, or moved so that the open player stands in the strip that is left
  const { W, H, strip } = sizes(), s = Math.max(W / 1500, H / 900), oy = (H - 900 * s) * .72, p = ST.who && who(ST.who);
  let ox = (W - 1500 * s) / 2;
  if (p) ox = clamp(strip / 2 - BANDHIT[p.id] * s, strip - 1500 * s, 0);
  pic.style.transform = `translate(${ox}px,${oy}px) scale(${s})`;
  const hx = (W - 1500 * s) / 2;
  for (const q of BAND) { const [x, y, w, h] = BOX[q.id]; put(q.hit, hx + x * s, oy + y * s, w * s, h * s); put(q.tag, clamp(hx + q.x * s, 40, W - 40), Math.min(oy + q.y * s, H - 26)); }
  screen.style.width = (W - strip) + 'px'; view.back.style.width = strip + 'px';
}
const BOX = {}, BANDHIT = {}; for (const p of BAND) { BOX[p.id] = p.hit; BANDHIT[p.id] = p.hit[0] + p.hit[2] / 2; }

function open(id, quiet) {
  const p = who(id), was = ST.who;
  if (was === id && !quiet) { if (ST.pedal) { ST.pedal = null; draw(); } return; }
  ST.who = id; ST.last = id; if (was !== id && !quiet) ST.pedal = null;
  for (const q of BAND) q.ent.classList.toggle('is-sel', q.id === id);
  view.classList.add('is-open'); screen.setAttribute('aria-label', p.name + '\'s sound'); place(); draw(!!was && !quiet);
  help(p.name + '\'s sound.', p.board ? 'Drag a knob up or down to turn it.' : '', [['Escape', 'whole room'], ['Double-click a pedal', 'enlarge it']].slice(0, p.board ? 2 : 1));
}
function close() {
  if (!ST.who) return;
  ST.who = null; ST.pedal = null; view.classList.remove('is-open'); for (const q of BAND) q.ent.classList.remove('is-sel'); tip.hidden = true; place(); homeHelp();
  const t = who(ST.last); if (t) t.tag.focus({ preventScroll: true });
}
document.addEventListener('keydown', e => {
  if (e.target.tagName === 'INPUT' && e.key !== 'Escape') return;
  if (e.key === 'Escape') { if (ST.pedal) { ST.pedal = null; draw(); } else close(); }
  else if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === 'z') { e.preventDefault(); undo(!e.shiftKey); }
  else if (ST.pedal && (e.key === 'ArrowLeft' || e.key === 'ArrowRight') && !e.target.classList.contains('pd-k')) step(e.key === 'ArrowLeft' ? -1 : 1);
});

/* ---------------------------------------------------------------- the screen */
const btn = (t, f, cls) => { const b = $('button', 'lr-btn ' + (cls || '')); b.innerHTML = t; if (f) b.onclick = f; return b; };
function drawHead(p) {
  head.textContent = '';
  const w = $('div', 'rs-who'); w.style.setProperty('--lr-id', `var(--lr-id-${p.type})`); w.append($('span', '', p.name), $('em', '', p.inst)); head.append(w);
  const wide = screen.clientWidth > 1000, sel = (label, t, width) => { const s = $('span', 'lr-select', null, { tabindex: 0 }); s.style.width = width + 'px'; s.append($('b', '', t)); tells(s, () => [label + '.', t + '.', [['Click', 'choose another']]]); return s; };
  head.append(sel('Plugin', p.plugin || 'No plugin', wide ? 190 : 150));
  if (p.preset) head.append(sel(p.kit ? 'Kit' : 'Preset', p.preset, wide ? 160 : 116));
  if (p.plugin) { const b = btn(use('window') + (wide ? 'Open plugin window' : '')); tells(b, () => ['Plugin window.', 'The whole of ' + p.plugin + ', with everything that is not here.', [['Cmd Return', 'open it']]]); head.append(b); }
  head.append($('span', 'lr-grow'));
  if (screen.clientWidth > 700) {
    const lab = $('span', 'lr-bar__label', 'In the Main mix'), m = $('button', 'lr-lb lr-lb--mute', 'M'), f = $('div', 'lr-fader lr-fader--h rs-vol', null, { tabindex: 0, role: 'slider', 'aria-label': p.name + ' in the Main mix' }), cap = $('i', 'lr-fader__cap'), v = $('span', 'lr-field lr-field--num'); f.append(cap); v.style.width = '62px';
    get(p, 'vol', .79); m.onclick = () => change(p, 'mute', get(p, 'mute') ? 0 : 1, 'Mute ' + p.name);
    f.onpointerdown = e => { const from = V[key(p, 'vol')]; f.setPointerCapture(e.pointerId); f.onpointermove = k => { const r = f.getBoundingClientRect(); put_(p, 'vol', clamp((k.clientX - r.left) / r.width)); }; f.onpointerup = () => { f.onpointermove = f.onpointerup = null; did(p, 'vol', from, p.name + ' in the Main mix'); }; };
    const db = x => x >= .667 ? (x - .8333) * 72 : x <= .01 ? -Infinity : -12 - (.667 - x) * 72;
    live.push(() => { f.style.setProperty('--pos', V[key(p, 'vol')]); const d = db(V[key(p, 'vol')]); v.textContent = (d === -Infinity ? '−∞' : d.toFixed(1).replace('-', '−')) + ' dB'; m.classList.toggle('is-on', !!get(p, 'mute')); });
    tells(m, () => ['Mute.', 'Silences ' + p.name + ' for everyone.', []]); tells(f, () => ['In the Main mix.', 'How loud ' + p.name + ' is on the recording. Headphones have their own mixes.', [['Drag', 'set it']]]);
    if (screen.clientWidth > 900) head.append(lab); head.append(m, f, v, $('span', 'lr-sep'));
  }
  const u = btn('Undo', () => undo()); live.push(() => u.classList.toggle('is-disabled', !undoStack.length)); tells(u, () => ['Undo.', undoStack.length ? 'Puts back: ' + undoStack[undoStack.length - 1].label + '.' : 'Nothing to undo.', [['Cmd Z', 'undo']]]);
  const g = btn(wide ? 'Player settings' : use('gear'), () => { ST.set = !ST.set; draw(); }, ST.set ? 'is-on' : ''); tells(g, () => ['Player settings.', 'Name, place in the room, input and what is drawn.', [['Click', ST.set ? 'close' : 'open']]]);
  head.append(u, g);
}
function drawSettings(p) {
  const s = $('div', 'rs-set'), row = (l, v, kind = 'lr-select') => { const r = $('div', 'lr-row'); r.append($('label', '', l), $('span', kind, v)); return r; };
  const sec = (t, ...n) => { const d = $('div', 'lr-section'); d.append($('div', 'lr-section__title', t), ...n); s.append(d); };
  sec('Player', row('Name', p.name, 'lr-field'), row('Stands at', p.at)); sec(p.inst, row('State', 'Live'), row(p.kit ? 'MIDI from' : 'Input', p.input));
  if (p.board === 'toneking') sec('In the room', row('Amp shown', 'Matches the plugin'));
  const end = $('div', 'lr-section'), r = $('div', 'lr-row'); r.append(btn('Save player'), $('span', 'lr-grow'), btn('Remove...', null, 'lr-btn--danger')); end.append(r); s.append(end);
  return s;
}
function draw(changing) {
  const p = who(ST.who); if (!p) return;
  live = [() => BAND.forEach(q => q.m.classList.toggle('is-on', !!get(q, 'mute')))]; tip.hidden = true;
  drawHead(p); body.textContent = ''; const old = screen.inn.querySelector('.rs-set'); if (old) old.remove(); if (ST.set) screen.inn.append(drawSettings(p));
  body.classList.remove('is-changing'); if (changing) { void body.offsetWidth; body.classList.add('is-changing'); }
  if (p.board) ST.pedal ? drawBig(p) : drawRun(p); else if (p.kit) drawKit(p); else if (p.voice) drawVoice(p); else drawPlain(p);
  redraw();
}

/* ---------------------------------------------------------------- one knob, anywhere */
function tipAt(e, name, value) { const r = e.getBoundingClientRect(), o = win.getBoundingClientRect(); tip.innerHTML = ''; tip.append($('b', '', name), value ? $('i', '', value) : ''); tip.hidden = false; tip.style.left = clamp(r.left - o.left + r.width / 2, 70, win.clientWidth - 70) + 'px'; tip.style.top = (r.top - o.top - 5) + 'px'; }
function knob(p, o) {                                   // o: param(), name, say, text(v), size px, look, art, d; returns the element
  const e = $('div', 'pd-k', null, { tabindex: 0, role: 'slider', 'aria-label': o.name }), i = $('i'); e.append(i); e.style.width = e.style.height = o.size + 'px';
  if (o.art) { const w = o.art.mm * o.scale; i.style.width = i.style.height = w + 'px'; i.style.backgroundImage = `url(${o.art.src})`; i.style.backgroundSize = `${o.art.cols * w}px ${o.art.rows * w}px`; }
  else i.innerHTML = STAND[o.look](o.size);
  const idle = () => o.idle && o.idle(), val = () => o.text(get(p, o.param(), o.d)), show = () => tipAt(e, o.name, idle() ? 'not in use' : val());
  const step = o.steps ? () => 1 / (o.steps() - 1 || 1) : null, snap = v => o.steps && o.steps() ? Math.round(v * (o.steps() - 1)) / (o.steps() - 1) : v;
  live.push(() => { const v = get(p, o.param(), o.d); if (o.art) { const n = Math.round(v * (o.art.n - 1)), w = o.art.mm * o.scale; i.style.backgroundPosition = `${-(n % o.art.cols) * w}px ${-Math.floor(n / o.art.cols) * w}px`; } else i.style.transform = `translate(-50%,-50%) rotate(${-150 + 300 * v}deg)`; e.classList.toggle('is-idle', !!idle()); e.setAttribute('aria-valuetext', val()); });
  const tell = () => help(o.name + ', ' + (idle() ? 'not in use.' : val() + '.'), idle() ? (o.idleSay || '') : o.say, idle() ? [] : [['Drag up or down', 'turn'], ['Shift', 'fine'], ['Double-click', 'the plugin\'s default']]);
  let held = false;
  e.onpointerenter = () => { if (!document.querySelector('.is-held')) { show(); tell(); o.hot && o.hot(true); } }; e.onfocus = () => { if (e.matches(':focus-visible')) { show(); tell(); } }; e.onblur = () => { tip.hidden = true; };
  e.onpointerleave = () => { if (!held) { tip.hidden = true; o.hot && o.hot(false); } };
  e.onpointerdown = ev => {
    if (ev.button || idle()) return; ev.preventDefault(); e.focus({ preventScroll: true });
    const k = o.param(), from = get(p, k, o.d); let y = ev.clientY, v = from; held = true; e.setPointerCapture(ev.pointerId); e.classList.add('is-held');
    e.onpointermove = m => { v = clamp(v + (y - m.clientY) / (m.shiftKey ? 900 : 200)); y = m.clientY; put_(p, k, snap(v)); show(); tell(); };
    e.onpointerup = e.onpointercancel = () => { held = false; e.classList.remove('is-held'); e.onpointermove = e.onpointerup = null; did(p, k, from, o.name); if (!e.matches(':hover')) tip.hidden = true; };
  };
  e.ondblclick = ev => { ev.stopPropagation(); if (!idle()) { change(p, o.param(), DEF[key(p, o.param())], o.name + ' to its default'); show(); tell(); } };
  e.onkeydown = ev => { const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[ev.key]; if (!d || idle()) return; ev.preventDefault(); ev.stopPropagation(); change(p, o.param(), clamp(get(p, o.param(), o.d) + d * (step && o.steps() ? step() : ev.shiftKey ? .01 : .04)), o.name); show(); tell(); };
  e.addEventListener('wheel', ev => { if (!e.matches(':focus')) return; ev.preventDefault(); if (!idle()) { put_(p, o.param(), clamp(get(p, o.param(), o.d) - ev.deltaY / 900)); show(); } }, { passive: false });
  return e;
}
const STAND = {                                         // plain stand-ins until the artist's picture of the knob is there
  toneking: d => S('<circle cx="50" cy="50" r="31" fill="#d8d0b8"/><circle cx="50" cy="50" r="24" fill="#efe8d2"/><path d="M43 92 L41 40 L47 4 H53 L59 40 L57 92 Q50 97 43 92Z" fill="#f5efdc" stroke="#8d866f" stroke-width="1.5"/><path d="M50 6V38" stroke="#222" stroke-width="3"/>', d, d, '0 0 100 100'),
  nolly: d => S('<circle cx="50" cy="50" r="48" fill="#26272a"/><circle cx="50" cy="50" r="48" stroke="#111" stroke-width="3" stroke-dasharray="5 5"/><circle cx="50" cy="50" r="32" fill="#4a4b4f"/><circle cx="50" cy="14" r="5.5" fill="#fff"/>', d, d, '0 0 100 100'),
  darkglass: d => S('<circle cx="50" cy="50" r="48" fill="#1a1a1a"/><circle cx="50" cy="50" r="40" fill="#262626"/><rect x="35" y="6" width="30" height="88" rx="9" fill="#111" stroke="#333"/><path d="M50 8V44" stroke="#fff" stroke-width="5"/>', d, d, '0 0 100 100'),
};

/* ---------------------------------------------------------------- one pedal at s pixels a millimetre */
const RING = { toneking: 12.2, nolly: 10.5, darkglass: 10.1 }, MINPX = 12, CROWD = window.CROWD = {};
const measure = (() => { const c = document.createElement('canvas').getContext('2d'); return (t, px) => { c.font = `500 ${px}px "Pedal print"`; return c.measureText(t).width; }; })();
function wordsFit(b, d, s) {                             // would the words at 12 px, in their printed places, touch a knob, another word or the edge?
  const list = d.words.filter(w => !w[0].startsWith('(')).map(w => { const px = Math.max(MINPX, w[4] * s / .711); const g = { t: w[0], of: w[1], x: w[2] * s, y: w[3] * s, w: measure(w[0], px), h: px * .711, px }, t = w[1].startsWith('toggle') && d.controls.filter(c => c.kind === 'toggle')[+w[1].slice(7)];
    if (t && Math.abs(t.y - w[3]) < 2.5 && Math.abs(t.x - w[2]) > 4) { const side = Math.sign(w[2] - t.x); g.x = (w[2] - side * w[5] / 2) * s + side * g.w / 2; }      // a word beside a switch grows away from it
    const room = (d.mm[0] / 2 - (b.family === 'toneking' ? 3.6 : 2.4)) * s - g.w / 2, over = Math.abs(g.x) - room;                                   // one that would reach the edge moves in, by 2.5 mm at most
    if (over > 0 && over <= 2.5 * s) g.x = Math.sign(g.x) * room; return g; }), why = [];
  if (list.every(w => w.px > MINPX)) return { list, why, big: true };
  for (const w of list) {
    if (w.of === 'pedal') continue; if (Math.abs(w.x) + w.w / 2 > d.mm[0] * s / 2 - 1.5 * s) why.push(w.t + ': the edge');
    for (const c of d.controls) {
      const r = c.kind === 'knob' ? RING[b.family] : c.kind === 'toggle' ? 4.6 : c.kind === 'footswitch' ? 9 : c.kind === 'lamp' ? 2 : 0; if (!r) continue;
      const dx = Math.max(0, Math.abs(w.x - c.x * s) - w.w / 2), dy = Math.max(0, Math.abs(w.y - c.y * s) - w.h / 2); if (Math.hypot(dx, dy) < r * s - .5) why.push(w.t + ': ' + (c.name || 'a lamp'));
    }
    for (const q of list) if (q !== w && Math.abs(q.x - w.x) < (q.w + w.w) / 2 + 3 && Math.abs(q.y - w.y) < (q.h + w.h) / 2 + 1) why.push(w.t + ': the word ' + q.t);
  }
  return { list, why };
}
function pedal(p, b, d, s, big, hot) {
  const W = d.mm[0] * s, H = d.mm[1] * s, e = $('div', 'pd'), X = x => W / 2 + x * s, f = b.family, P = k => d.controls.find(c => c.id === k); e.style.width = W + 'px'; e.style.height = H + 'px';
  const fit = d.id === 'wah' ? { list: [], why: [] } : wordsFit(b, d, s), printed = big || fit.big || fit.why.length > 0; CROWD[f + ' ' + d.id] = fit.why;
  const row = b.rows[d.post ? 1 : 0], rowOn = () => d.id === 'preamp' || d.id === 'wah' || get(p, row, 1) > .5, sw = d.controls.find(c => c.kind === 'footswitch' && c.id !== 'tap' && c.id !== 'distortion'), own = sw ? sw.param : 'Wah Section Active', on = () => get(p, own, sw ? sw.v : 0) > .5;
  if (d.art) {
    const k = s / d.art.per, a = $('div', 'pd-art'); put(a, -d.art.box[0] * k, -d.art.box[1] * k, d.art.px[0] * k, d.art.px[1] * k);
    const plain = d.art.plain && !printed; a.innerHTML = `<img alt="" src="${d.art.shadow}"><img alt="" src="${plain ? d.art.plain : d.art.words}">`; e.append(a); e.plain = plain;
  } else {
    const a = $('div', 'pd-base'); a.style.borderRadius = 5 * s + 'px'; a.style.background = f === 'toneking' && d.id !== 'wah' ? 'linear-gradient(100deg,#cfcecb,#c2c1be 45%,#d2d1ce)' : d.id === 'preamp' ? '#3d3b3e' : d.top; a.style.border = `${3 * s}px solid ${d.id === 'wah' ? '#777' : f === 'toneking' ? d.rim : 'rgba(0,0,0,.18)'}`;
    if (d.id === 'wah') a.style.background = 'repeating-linear-gradient(0deg,#171717 0 6px,#242424 6px 9px)'; e.append(a);
  }
  if (!d.art || e.plain) for (const w of fit.list) {
    if (d.art && w.of === 'pedal') continue;           // (the pedal's own name stays printed in the picture)
    const t = $('span', 'pd-word', w.t); t.style.color = d.ink; t.style.fontSize = (printed ? w.h && d.words.find(q => q[0] === w.t)[4] * s / .711 : w.px) + 'px'; put(t, W / 2 + w.x, w.y); e.append(t);
  }
  const note = P('sync'), synced = () => note && get(p, note.param, note.v) > .01;
  for (const c of d.controls) {
    if (c.kind === 'knob') {
      const also = c.also && synced, k = knob(p, { param: () => c.also && synced() ? c.also : c.param, d: c.v, name: c.name, say: c.say, look: f, art: b.knob, scale: s, size: c.reach * 2 * s, text: v => c.also && synced() ? NOTES[Math.round(v * 20)] : words(c.range, v), steps: c.also ? () => synced() ? 21 : 0 : null,
        idle: c.id === 'time_r' ? () => get(p, P('mode').param, 0) < .5 : null, idleSay: 'The right echo has its own time when Stereo mode is Dual.', hot: h => hot && hot(c, h) }); put(k, X(c.x), c.y * s); k.ctl = c; e.append(k);
    } else if (c.kind === 'toggle') {
      const t = $('button', 'pd-t', null, { 'aria-label': c.name }), now = () => { const v = get(p, c.param, c.v); return c.steps.reduce((a, q, i) => Math.abs(q[0] - v) < Math.abs(c.steps[a][0] - v) ? i : a, 0); }; put(t, X(c.x), c.y * s, Math.max(20, 12.5 * s), Math.max(20, 14 * s));
      live.push(() => { const n = now(), g = c.deg[n]; if (b.toggle) { const m = b.toggle.mm * s; t.innerHTML = `<img alt="" width="${m}" height="${m}" src="${b.toggle.src[(g ? c.axis : 'x') + (g < 0 ? g : '+' + g)]}">`; } else { const z = 14 * s, x = c.axis === 'y' ? g * 1.3 : 0, y = c.axis === 'x' ? g * 1.3 : 0; t.innerHTML = `<svg width="${z}" height="${z}" viewBox="-50 -50 100 100" style="position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);fill:none"><circle r="27" fill="#8f8f8f" stroke="#444" stroke-width="3"/><circle r="15" fill="#333"/><path d="M0 0L${x} ${y}" stroke="#eee" stroke-width="17" stroke-linecap="round"/></svg>`; } });
      const tell = () => { const w = say_(p, c, now()); tipAt(t, c.name, w); help(c.name + ', ' + w + '.', c.say, [['Click', 'next position']]); };
      t.onclick = () => { change(p, c.param, c.steps[(now() + 1) % c.steps.length][0], c.name); tell(); }; t.onpointerenter = () => { tell(); hot && hot(c, true); }; t.onpointerleave = () => { tip.hidden = true; hot && hot(c, false); }; t.ondblclick = v => v.stopPropagation(); e.append(t);
    } else if (c.kind === 'footswitch') {
      const t = $('button', 'pd-f', null, { 'aria-label': c.name }); put(t, X(c.x), c.y * s, 19 * s, 19 * s); if (!d.art) { t.style.background = c.id === 'tap' ? '#222' : 'radial-gradient(circle at 40% 35%,#fff,#b9b9b9 45%,#6f6f6f 70%,#999)'; t.style.border = '1px solid #333'; }
      const tell = () => { const v = c.param && get(p, c.param, c.v) > .5, r = c.id === 'distortion' ? get(p, 'Preamp Section Active', 1) > .5 : rowOn(); tipAt(t, c.name, !c.param ? 'in the plugin\'s window' : v ? r ? 'on' : 'on, not heard' : 'off'); c.param ? help(c.name + ', ' + (v ? r ? 'on.' : 'on, not heard.' : 'off.'), v && !r ? 'The whole row is off.' : '', [['Click', v ? 'switch it off' : 'switch it on']]) : help('Tap tempo.', 'Works only in the plugin\'s window for now.', [['Cmd Return', 'plugin window']]); };
      t.onclick = () => { if (c.param) change(p, c.param, get(p, c.param, c.v) > .5 ? 0 : 1, c.name + (get(p, c.param) > .5 ? ' off' : ' on')); tell(); }; t.onpointerenter = tell; t.onpointerleave = () => { tip.hidden = true; }; t.ondblclick = v => v.stopPropagation(); e.append(t);
    } else if (c.kind === 'lamp') {
      const l = $('i', 'pd-l'); const z = (b.lamp ? b.lamp.mm : 4.4) * s; put(l, X(c.x), c.y * s, z, z); if (b.lamp) l.innerHTML = `<img alt="" width="${z}" height="${z}" src="${b.lamp.src}">`; else l.style.borderRadius = '50%';
      live.push(() => { const lit = c.param && get(p, c.param, d.on ? 1 : 0) > .5 && (d.id === 'preamp' ? get(p, 'Preamp Section Active', 1) > .5 : rowOn()); if (b.lamp) l.style.visibility = lit ? 'visible' : 'hidden'; else { l.style.background = lit ? '#dcecff' : '#1a1a1a'; l.style.boxShadow = lit ? '0 0 10px 3px rgba(150,190,255,.8)' : 'inset 0 0 0 1px #555'; } }); e.append(l);
    } else if (c.kind === 'treadle') {
      const k = $('div', '', null, { tabindex: 0, role: 'slider', 'aria-label': 'Wah' }); k.style.cssText = 'position:absolute;inset:0;cursor:ns-resize;touch-action:none'; const m = $('div'); m.style.cssText = 'position:absolute;right:-9px;width:3px;background:#62c8e8;bottom:0'; const tr = $('div'); tr.style.cssText = 'position:absolute;right:-9px;width:3px;top:0;bottom:0;background:#3a3a3a'; k.append(tr, m);
      const txt = () => words(c.range, get(p, c.param, c.v)), tell = () => { tipAt(k, 'Wah', txt()); help('Wah, ' + txt() + '.', c.say, [['Drag up', 'towards the toe'], ['Drag down', 'towards the heel']]); }; live.push(() => { m.style.height = get(p, c.param, c.v) * 100 + '%'; });
      k.onpointerenter = tell; k.onpointerleave = () => { tip.hidden = true; }; k.onpointerdown = q => { const from = get(p, c.param, c.v); let y = q.clientY, v = from; k.setPointerCapture(q.pointerId); k.onpointermove = n => { v = clamp(v + (y - n.clientY) / H); y = n.clientY; put_(p, c.param, v); tell(); }; k.onpointerup = () => { k.onpointermove = k.onpointerup = null; did(p, c.param, from, 'Wah'); }; }; e.append(k);
    }
  }
  if (d.screen) { const [x, y, w, h] = d.screen, g = $('div', 'pd-glass'); put(g, X(x), y * s, w * s, h * s); g.style.fontSize = clamp(h * s * .46, 11.5, 22) + 'px'; if (!d.art) g.style.background = '#2c332e';
    const t = d.controls.find(c => c.id === 'time' || c.id === 'time_l'), tempo = b.family !== 'nolly' || d.id === 'delay2';
    live.push(() => { const v = synced(); g.textContent = ''; g.append($('span', '', v ? NOTES[Math.round(get(p, t.also, t.v) * 20)] : words(t.range, get(p, t.param, t.v)))); if (v && tempo) g.append($('span', '', '120.0 BPM')); }); e.append(g); }
  live.push(() => e.classList.toggle('is-off', !(on() && rowOn())));
  if (!big) { const g = $('button', 'pd-big', null, { 'aria-label': 'Enlarge ' + d.title }); g.innerHTML = EXPAND; const go = () => { ST.pedal = d.id; draw(); }; g.onclick = go; tells(g, () => ['Enlarge ' + d.title + '.', 'All its knobs, with what each one does.', [['Click', 'enlarge']]]); e.append(g); e.ondblclick = go;
    e.addEventListener('pointerenter', () => help(d.title + '.', d.does + (on() ? rowOn() ? ' It is on.' : ' It is on, not heard: its row is off.' : ' It is off.'), [['Double-click', 'enlarge'], ['Drag a knob', 'turn it']])); }
  return e;
}
const say_ = (p, c, n) => { const w = c.steps[n][1]; return c.id !== 'sync' ? w : p.board !== 'toneking' && /^(daw|app)$/i.test(w) ? 'Band tempo' : w; };

/* ---------------------------------------------------------------- all the pedals, in the order the sound goes */
const HEAD = { top: [56, 60], side: [38, 44] };          // what stands above each row: its name, its cable, the plugs
const plugs = b => b.family === 'nolly' ? 'side' : 'top';  // where the pedals' jacks are (art/pedal_shapes.py): Nolly's in the sides, the others at the back
function plan(b, W, H, amp) {
  const wah = b.pedals.find(d => d.id === 'wah'), pre = b.pedals.filter(d => !d.post && d !== wah), post = b.pedals.filter(d => d.post), gap = b.family === 'nolly' ? 17 : 11, pad = 20, [h1, h2] = HEAD[plugs(b)];
  const mm = l => l.reduce((a, d) => a + d.mm[0], 0) + gap * (l.length - 1), hi = l => Math.max(...l.map(d => d.mm[1])), wide = Math.max(mm(pre), mm(post)), wahmm = wah ? 101 * .6 + gap + 4 : 0;
  const s = Math.min(4.3, (H - h1 - h2 - 12) / (hi(pre) + hi(post)), (W - 2 * pad - amp.min - 34) / (wide + wahmm));
  if (s >= 2.02) return { two: true, s, wah, pre, post, gap: gap * s, pad, wahW: wahmm * s, ampW: Math.min(amp.max, W - 2 * pad - 34 - (wide + wahmm) * s), h1: hi(pre) * s, h2: hi(post) * s };
  const top = plugs(b) === 'top' ? 64 : 42, t = clamp((H - top - 36) / Math.max(hi(pre), hi(post)), 2.02, 2.6); return { two: false, s: t, top, wah, pre, post, gap: gap * t, pad };
}
function cable(list) {                                  // runs: lists of points; soft bends
  const d = list.map(q => q.filter((c, i) => !i || Math.hypot(c[0] - q[i - 1][0], c[1] - q[i - 1][1]) > 1)).map(r => { let o = `M${r[0][0]} ${r[0][1]}`; for (let i = 1; i < r.length; i++) { const a = r[i - 1], c = r[i], q = r[i + 1]; if (!q) { o += ` L${c[0]} ${c[1]}`; continue; } const l = (u, v) => Math.hypot(u[0] - v[0], u[1] - v[1]), g = Math.min(14, l(a, c) / 2, l(c, q) / 2), m = (u, v) => [u[0] + (v[0] - u[0]) * g / l(u, v), u[1] + (v[1] - u[1]) * g / l(u, v)], x = m(c, a), y = m(c, q); o += ` L${x[0]} ${x[1]} Q${c[0]} ${c[1]} ${y[0]} ${y[1]}`; } return o; }).join(' ');
  const s = document.createElementNS('http://www.w3.org/2000/svg', 'svg'); s.setAttribute('class', 'rs-cable'); s.setAttribute('width', 1); s.setAttribute('height', 1);
  s.innerHTML = `<g fill="none" stroke-linecap="round" stroke-linejoin="round"><path d="${d}" stroke="rgba(0,0,0,.5)" stroke-width="7" transform="translate(0,4)"/><path d="${d}" stroke="#060606" stroke-width="7"/><path d="${d}" stroke="#3b3b3b" stroke-width="2" transform="translate(0,-1.2)"/></g>`; return s;
}
const arrow = (x, y, dir = 1) => { const a = $('div'); a.style.cssText = `position:absolute;left:${x - 5}px;top:${y - 5}px;pointer-events:none`; a.innerHTML = S(`<path d="${dir > 0 ? 'M3 1l5 4-5 4z' : 'M7 1L2 5l5 4z'}" fill="#b4b4b4"/>`, 10, 10); return a; };
function rowCap(p, b, t, n, x, y) {
  const c = $('div', 'rs-cap'), par = b.rows[n], s = $('button', 'sw'), w = $('span', 'is-warn'); put(c, x, y); c.append($('b', '', t), s, w);
  live.push(() => { const on = get(p, par, 1) > .5, some = b.pedals.some(d => !!d.post === !!n && d.controls.some(q => q.kind === 'footswitch' && q.id === 'active' | q.id === 'engage' && get(p, q.param, q.v) > .5)); s.textContent = on ? 'On' : 'Off'; s.classList.toggle('is-on', on); w.textContent = !on && some ? 'Not heard while this row is off' : ''; });
  s.onclick = () => change(p, par, get(p, par, 1) > .5 ? 0 : 1, t); tells(s, () => [t + '.', 'Switches the whole row. The pedals keep their own on and off.', [['Click', 'switch']]]); return c;
}
function drawRun(p) {
  const b = DATA.boards[p.board], W = body.clientWidth, H = body.clientHeight, A = AMP[p.board], L = plan(b, W, H, A), sc = $('div', 'rs-scroll'), run = $('div', 'rs-run'), atTop = plugs(b) === 'top'; sc.append(run); body.append(sc);
  const lines = [], { s, pad, gap } = L, lay = (d, x, y, k = s) => { const e = pedal(p, b, d, k); put(e, x, y); run.append(e); return { d, x, y, k, r: x + d.mm[0] * k }; };
  const jack = (o, out) => { const w = o.d.mm[0]; if (!atTop) return [out ? o.r : o.x, o.y + (w > 100 ? .66 * o.d.mm[1] : 82) * o.k]; const off = o.d.id === 'wah' ? 30 : w / 2 - 16; return [o.x + (w / 2 + (out ? off : -off)) * o.k, o.y - 5 * o.k]; };
  const high = y => y - 5.5 * s - 9;                    // the cable's height over a row
  const go = (from, to, y) => { if (atTop) { lines.push([from, [from[0], y], [to[0], y], to]); run.append(arrow((from[0] + to[0]) / 2, y)); } else { const m = (from[0] + to[0]) / 2; lines.push([[from[0] - 5, from[1]], [m, from[1]], [m, to[1]], [to[0] + 5, to[1]]]); run.append(arrow(m, (from[1] + to[1]) / 2)); } };
  const chain = (list, x, y) => { let last = null; for (const d of list) { const o = lay(d, x, y); if (last) go(jack(last, 1), jack(o), high(y)); else chain.first = o; last = o; x = o.r + gap; } return last; };
  const enter = (o, y) => { const j = jack(o); lines.push(atTop ? [[-20, y], [j[0], y], j] : [[-20, j[1]], [j[0] + 5, j[1]]]); };
  if (L.two) {
    const [h1, h2] = HEAD[plugs(b)], free = Math.max(0, H - h1 - h2 - 12 - L.h1 - L.h2), y1 = h1 + free / 3, y2 = y1 + L.h1 + h2 + free / 3, x0 = pad + L.wahW, ax = W - pad - L.ampW, cx = ax + L.ampW / 2, mid = y1 + (A.mid || 130);
    let wah = null; if (L.wah) { wah = lay(L.wah, pad + 2, y1, s * .6); enter(wah, high(y1)); run.append(wahCard(p, pad - 4, y1 + 246 * wah.k + 10, 101 * wah.k + 14)); }
    const last = chain(L.pre, x0, y1); if (wah) go(jack(wah, 1), jack(chain.first), high(y1)); else enter(chain.first, high(y1));
    const o = jack(last, 1); lines.push(atTop ? [o, [o[0], high(y1)], [cx, high(y1)], [cx, mid]] : [[o[0] - 5, o[1]], [cx, o[1]]]); const ay = atTop ? high(y1) : o[1]; if (ax - last.r > 24) run.append(arrow((last.r + ax) / 2, ay));
    chain(L.post, x0, y2); const j = jack(chain.first), gy = atTop ? high(y2) - 21 : y2 - 22; lines.push(atTop ? [[cx + 24, Math.max(mid, gy - 70)], [cx + 24, gy], [j[0], gy], j] : [[cx, mid], [cx, gy], [x0 - 14, gy], [x0 - 14, j[1]], [j[0] + 5, j[1]]]); run.append(arrow(ax - 30, gy, -1));
    const c1 = rowCap(p, b, A.first, 0, x0, 6), c2 = rowCap(p, b, A.then, 1, (atTop ? j[0] : x0) + 16, gy - 12); c2.classList.add('is-on-cable'); run.append(c1, c2);
    A.draw(p, run, ax, Math.max(10, y1 - 30), L.ampW, H - Math.max(10, y1 - 30) - 4, true);
  } else {
    sc.classList.add('is-long'); const y = L.top, stops = [], hy = high(y); let x = pad, last = null;
    if (L.wah) { const sw = (H - y - 18) / 246; stops.push(['Wah', 0]); last = lay(L.wah, x, y, sw); enter(last, hy); run.append(wahCard(p, last.r + 14, y + 60 * s, 106)); x = last.r + 134; }
    stops.push([A.first, x - 60]); run.append(rowCap(p, b, A.first, 0, x, 0)); const end = chain(L.pre, x, y); last ? go(jack(last, 1), jack(chain.first), hy) : enter(chain.first, hy);
    x = end.r + gap; stops.push([A.name, x - 60]); const aw = A.long, pw = A.pic || aw, cx = x + pw / 2, o = jack(end, 1); lines.push(atTop ? [o, [o[0], hy], [cx - 14, hy], [cx - 14, y + 120]] : [[o[0] - 5, o[1]], [cx, o[1]]]); run.append(arrow(x - gap / 2, atTop ? hy : o[1]));
    const tall = H - y - 4; A.draw(p, run, x, y - 8, aw, tall, false); x += aw + gap; stops.push([A.then, x - 60]); run.append(rowCap(p, b, A.then, 1, x, 0));
    const fin = chain(L.post, x, y), j = jack(chain.first); lines.push(atTop ? [[cx + 14, y + 120], [cx + 14, hy], [j[0], hy], j] : [[cx, o[1]], [x - gap / 2, o[1]], [x - gap / 2, j[1]], [j[0] + 5, j[1]]]); run.append(arrow(x - gap / 2 + (atTop ? 0 : 1), atTop ? hy : (o[1] + j[1]) / 2));
    run.style.width = (fin.r + pad) + 'px';
    for (const e of run.querySelectorAll('.rs-cap')) if (!e.style.top || e.style.top === '0px') e.style.top = (H - 30) + 'px';
    const g = $('div', 'rs-jump lr-btngroup'); for (const [t, at] of stops) g.append(btn(t, () => sc.scrollTo({ left: at, behavior: ST.still ? 'auto' : 'smooth' }))); body.append(g);
    const l = $('button', 'rs-edge rs-edge--l', null, { 'aria-label': 'Back along the cable' }), r = $('button', 'rs-edge rs-edge--r', null, { 'aria-label': 'On along the cable' }); l.innerHTML = use('prev'); r.innerHTML = use('next'); for (const [q, d] of [[l, -1], [r, 1]]) q.onclick = () => sc.scrollBy({ left: d * W * .7, behavior: ST.still ? 'auto' : 'smooth' }); body.append(l, r);
    const seen = () => { l.hidden = sc.scrollLeft < 8; r.hidden = sc.scrollLeft > sc.scrollWidth - W - 8; let n = 0; stops.forEach(([, at], i) => { if (sc.scrollLeft >= at - 40) n = i; }); if (r.hidden) n = stops.length - 1; [...g.children].forEach((q, i) => q.classList.toggle('is-on', i === n)); };
    sc.onscroll = seen; sc.addEventListener('wheel', v => { if (Math.abs(v.deltaY) > Math.abs(v.deltaX) && !document.activeElement.matches('.pd-k:hover')) { sc.scrollLeft += v.deltaY; v.preventDefault(); } }, { passive: false });
    const to = Q.get('scroll'); if (to) sc.scrollLeft = +to; else if (L.wah) sc.scrollLeft = stops[1][1]; seen();
  }
  run.prepend(cable(lines));
}
function wahCard(p, x, y, w) {
  const c = $('div'); put(c, x, y, w); c.style.cssText += ';position:absolute;display:flex;flex-direction:column;align-items:center;gap:5px';
  for (const [t, par, v] of [['Wah', 'Wah Section Active', 0], ['Auto-wah', 'Auto-Wah Active', 0]]) { const s = $('button', 'sw', t); s.style.width = '92px'; live.push(() => s.classList.toggle('is-on', get(p, par, v) > .5)); s.onclick = () => change(p, par, get(p, par) > .5 ? 0 : 1, t); tells(s, () => [t + '.', t === 'Wah' ? 'The pedal on the floor of your sound: on or off.' : 'Sweeps by itself as you play.', [['Click', 'switch']]]); c.append(s); }
  return c;
}

/* ---------------------------------------------------------------- the amp, or the cab */
function ampPic(run, x, y, w, h, key, stack) {
  const a = DATA.amps[key], e = $('div', 'am-pic'); put(e, x, y, w, h); run.append(e);
  if (a) { const [pw, ph] = a.px, bw = a.mm[0] * a.per, k = Math.min(w / (bw * 1.04), h / (a.floor * 1.02)), W = pw * k, H = ph * k; for (const s of [a.shadow, a.src]) { const i = $('img', '', null, { alt: '', src: s }); put(i, (w - W) / 2, h - a.floor * k, W, H); e.append(i); } }
  else { const n = stack.length; let hh = stack.map(q => q[1] - (q[3] || 0)), tot = hh.reduce((q, r) => q + r, 0), W = Math.min(w, h / tot), at = h - tot * W; stack.forEach(([src, r, inset = 0, lap = 0]) => { const i = $('img', '', null, { alt: '', src: '../../Assets/' + src }); put(i, (w - W) / 2 + inset * W, at, W * (1 - 2 * inset), W * r); at += W * (r - lap); e.append(i); }); }
  return e;
}
const ampKnob = (p, par, label, say, v, look, b, size = 40) => { const c = $('div', 'am-k'), reach = { toneking: 11.1, nolly: 8.6, darkglass: 8.4 }[look], k = knob(p, { param: () => par, d: v, name: label, say, look, art: b.knob, scale: size / reach / 2, size, text: q => Math.round(q * 100) + ' %' }); c.append(k, $('span', '', label)); return c; };
const AMP = {
  toneking: { name: 'Amp', first: 'Before the amp', then: 'After the amp', min: 290, max: 400, long: 560, pic: 278, draw(p, run, x, y, w, h, tall) {
    const b = DATA.boards.toneking, P = $('div', 'am-panel'), ph = 252, row = (t, on, ...k) => { const r = $('div', 'am-row'), g = $('h4', '', t); r.append(g, ...k); if (on) live.push(() => { const a = on(); g.classList.toggle('is-quiet', !a); k.forEach(q => q.classList.toggle('is-quiet', !a)); }); return r; };
    const ch = () => get(p, 'Amp Channel Select', 0) > .5, top = $('div', 'am-row'), seg = $('span', 'lr-btngroup'); top.style.cssText = 'align-items:center;justify-content:space-between;height:24px'; top.append($('b', 'lr-t1', 'Amp'));
    ['Rhythm', 'Lead'].forEach((t, i) => { const q = btn(t, () => change(p, 'Amp Channel Select', i, 'Amp channel')); live.push(() => q.classList.toggle('is-on', ch() === !!i)); tells(q, () => [t + ' channel.', 'The amp has two channels; one sounds at a time.', [['Click', 'play through it']]]); seg.append(q); }); top.append(seg);
    const K = (a, l, s, v) => ampKnob(p, a, l, s, v, 'toneking', b);
    P.append(top, row('Rhythm', () => !ch(), K('Rhythm Channel Volume', 'Volume', 'How hard the amp works: louder, then grittier.', .42), K('Rhythm Channel Treble', 'Treble', 'How much high end.', .55), K('Rhythm Channel Bass', 'Bass', 'How much low end.', .4)),
      row('Lead', ch, K('Lead Channel Volume', 'Volume', 'How hard the amp works: louder, then grittier.', .6), K('Lead Channel Tone', 'Tone', 'Darker to the left, brighter to the right.', .5), K('Lead Channel Mid Bite', 'Mid bite', 'Pushes the middle forward.', .35)),
      row('Effects', null, K('Amp Reverb', 'Reverb', 'How much of the amp\'s own reverb.', .3), K('Amp Tremolo Speed', 'Speed', 'How fast the volume sways.', .45), K('Amp Tremolo Depth', 'Depth', 'How far the volume sways.', .0)));
    if (tall) { put(P, x, y + h - ph - 12, w, ph); ampPic(run, x, y, w, h - ph - 26, 'toneking_cream', [['toneking_cream.png', 1.25]]); } else { const pw = 270; put(P, x + w - pw, y + 8, pw, ph); ampPic(run, x, y + 8, w - pw - 12, Math.min(h - 40, 300), 'toneking_cream', [['toneking_cream.png', 1.25]]); } P.style.boxSizing = 'border-box'; run.append(P); } },
  nolly: { name: 'Amp', first: 'Before the amp', then: 'After the amp', min: 290, max: 430, long: 560, pic: 268, draw(p, run, x, y, w, h, tall) {
    const b = DATA.boards.nolly, P = $('div', 'am-panel'), ph = 208, top = $('div', 'am-row'), names = ['Clean', 'Crunch', 'Rhythm', 'Lead'], seg = $('span', 'lr-btngroup'), now = () => Math.round(get(p, 'Amp Type', 1 / 3) * 3); top.style.cssText = 'align-items:center;justify-content:space-between;height:24px'; top.append($('b', 'lr-t1', 'Amp'));
    names.forEach((t, i) => { const q = btn(t, () => { change(p, 'Amp Type', i / 3, 'Amp: ' + t); draw(); }, now() === i ? 'is-on' : ''); tells(q, () => ['Amp: ' + t + '.', 'One of the plugin\'s four amps, with its own cab.', [['Click', 'play through it']]]); seg.append(q); }); top.append(seg); P.append(top);
    for (const r of [[['Gain', .55], ['Bass', .45], ['Middle', .6]], [['Treble', .5], ['Presence', .4], ['Volume', .62]]]) { const e = $('div', 'am-row'); for (const [t, v] of r) e.append(ampKnob(p, names[now()] + ' Amp ' + t, t, '', v, 'nolly', b, 38)); P.append(e); }
    const k = 'nolly_' + names[now()].toLowerCase() + '_' + names[now()].toLowerCase(), n = names[now()].toLowerCase(), st = [['nolly_head_' + n + '.png', .4, 0, .27], ['nolly_cab_' + n + '.png', .95]]; P.style.boxSizing = 'border-box';
    if (tall) { put(P, x, y + h - ph - 12, w, ph); ampPic(run, x, y, w, h - ph - 26, k, st); } else { const pw = 280; put(P, x + w - pw, y + 8, pw, ph); ampPic(run, x, y + 8, w - pw - 12, Math.min(h - 40, 310), k, st); } run.append(P); } },
  darkglass: { name: 'Cab', first: 'Before the cab', then: 'After the cab', min: 190, max: 330, long: 220, mid: 300, draw(p, run, x, y, w, h, tall) {
    const c = $('div', 'rs-cap'), s = $('button', 'sw'); c.append($('b', '', 'Cab'), s); live.push(() => { const on = get(p, 'Cab Section Active', 1) > .5; s.textContent = on ? 'On' : 'Off'; s.classList.toggle('is-on', on); }); s.onclick = () => change(p, 'Cab Section Active', get(p, 'Cab Section Active', 1) > .5 ? 0 : 1, 'Cab'); tells(s, () => ['Cab.', 'The speaker box, and the microphones in front of it. Its microphones are in the plugin\'s window.', [['Click', 'switch']]]);
    const ht = tall ? h - 70 : h - 50; ampPic(run, x, y + (tall ? 8 : 4), w, ht, 'darkglass_8x10', [['darkglass_cab_8x10.png', 1.82]]); put(c, x + w / 2 - 44, y + ht + (tall ? 18 : 10)); run.append(c); } },
};

/* ---------------------------------------------------------------- one pedal, large */
const order = b => b.pedals.filter(d => d.id !== 'wah');
function step(n) { const b = DATA.boards[who(ST.who).board], l = order(b), i = l.findIndex(d => d.id === ST.pedal); ST.pedal = l[clamp(i + n, 0, l.length - 1)].id; draw(true); }
function drawBig(p) {
  const b = DATA.boards[p.board], d = b.pedals.find(q => q.id === ST.pedal), w = $('div', 'bg-wrap'), st = $('div', 'bg-stage'), sd = $('div', 'bg-side'), l = order(b), i = l.indexOf(d); w.append(st, sd); body.append(w);
  const W = st.clientWidth, H = st.clientHeight, s = Math.min(6.5, (H - 74) / d.mm[1], (W - 190) / d.mm[0]), rows = {}, e = pedal(p, b, d, d.id === 'wah' ? Math.min(s, (H - 74) / 246) : s, true, (c, h) => rows[c.id] && rows[c.id].classList.toggle('is-hot', h)); put(e, (W - d.mm[0] * s) / 2, 44 + (H - 62 - d.mm[1] * s) / 2); st.append(e);
  const back = btn(use('prev', 12) + 'All of ' + p.name + '\'s pedals', () => { ST.pedal = null; draw(); }); put(back, 12, 10); back.style.position = 'absolute'; tells(back, () => ['All of ' + p.name + '\'s pedals.', '', [['Click or Escape', 'back to them']]]); st.append(back);
  [[-1, l[i - 1]], [1, l[i + 1]]].forEach(([n, q]) => { if (!q) return; const g = btn((n < 0 ? use('prev') : use('next')) + `<span>${q.title}</span>`, () => step(n), 'bg-nav lr-btn--flat'); g.style[n < 0 ? 'left' : 'right'] = '8px'; tells(g, () => [q.title + '.', '', [['Click, or ' + (n < 0 ? 'Left' : 'Right'), 'go to it']]]); st.append(g); });
  const hd = $('div', 'lr-section'); hd.style.padding = '10px 12px'; const t = $('div', 'lr-row'), sw = d.controls.find(c => c.kind === 'footswitch' && c.param && c.id !== 'distortion'); t.append($('h3', '', d.title), $('span', 'lr-grow'));
  if (sw) { const o = $('button', 'sw'); live.push(() => { const v = get(p, sw.param, sw.v) > .5, r = d.id === 'preamp' || get(p, b.rows[d.post ? 1 : 0], 1) > .5; o.textContent = v ? r ? 'On' : 'On, not heard' : 'Off'; o.classList.toggle('is-on', v && r); }); o.onclick = () => change(p, sw.param, get(p, sw.param) > .5 ? 0 : 1, d.title); t.append(o); } hd.append(t, $('div', '', d.does)); sd.append(hd);
  const ls = $('div', 'bg-list'); sd.append(ls); const sync = d.controls.find(c => c.id === 'sync'), synced = () => sync && get(p, sync.param, sync.v) > .01;
  for (const c of d.controls) {
    if (c.kind !== 'knob' && c.kind !== 'toggle' && c.kind !== 'treadle') continue; const r = $('div', 'bg-row'); rows[c.id] = r; r.append($('span', '', c.name));
    if (c.kind === 'toggle') { const g = $('span', 'lr-btngroup'); c.steps.slice().sort((a, z) => a[0] - z[0]).forEach(q => { const u = btn(say_(p, c, c.steps.indexOf(q)), () => change(p, c.param, q[0], c.name)); u.style.padding = '0 6px'; live.push(() => u.classList.toggle('is-on', Math.abs(get(p, c.param, c.v) - q[0]) < .2)); g.append(u); }); r.append(g); }
    else { const f = $('input', 'lr-field lr-field--num', null, { 'aria-label': c.name }); const par = () => c.also && synced() ? c.also : c.param; live.push(() => { if (document.activeElement !== f) f.value = c.also && synced() ? NOTES[Math.round(get(p, c.also, c.v) * 20)] : words(c.range, get(p, c.param, c.v)); }); f.onfocus = () => f.select(); f.onkeydown = q => { if (q.key === 'Enter') f.blur(); }; f.onchange = () => { const v = c.also && synced() ? (n => n < 0 ? null : n / 20)(NOTES.indexOf(f.value.trim().toUpperCase())) : unwords(c.range, f.value); document.activeElement === f && f.blur(); if (v != null) change(p, par(), v, c.name); redraw(); }; r.append(f); }
    r.append($('small', '', c.say)); ls.append(r);
  }
}

/* ---------------------------------------------------------------- the other players */
function meterBox(p, t, n) { const x = $('div', 'np-box'); x.innerHTML = `<h4>${t}</h4><div class="np-meter"><div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i><i class="lr-meter__ch" style="--lvl:${p.lvl};--peak:${p.lvl + .07}"></i></div><div class="lr-scale lr-scale--h">${[[0, 60], [.2, 48], [.4, 36], [.6, 24], [.8, 12], [1, 0]].map(q => `<span style="--at:${q[0]}">${q[1]}</span>`).join('')}</div></div><p style="margin-top:8px">${n}</p>`; return x; }
function drawPlain(p) {
  const i = PLAIN[p.plain], n = $('div', 'np'), a = $('div', 'np-pic'), s = $('div', 'np-side'), acts = $('div', 'np-acts'); a.innerHTML = `<img alt="" src="${i.pic}">`;
  const h = $('div'); h.append($('h2', '', p.warn ? 'The plugin could not be loaded' : p.name + ' ' + i.h)); const t = $('p', '', p.warn ? p.name + '\'s plugin did not start, so the keyboard goes into the room as it is. The band can still play and record.' : i.t); t.style.marginTop = '6px'; h.append(t);
  acts.append(btn(p.warn ? 'Choose it again' : 'Choose a plugin...', null, 'lr-btn--l lr-btn--default'), btn('Open ' + p.name + '\'s mix', null, 'lr-btn--l')); if (p.warn) h.firstChild.style.color = 'var(--lr-warn)';
  const inp = $('div', 'np-box'), r = $('div', 'lr-row'); r.append($('label', '', 'Plugged into'), $('span', 'lr-select', p.input)); r.lastChild.style.flex = '1'; const r2 = $('div', 'lr-row'); r2.append($('label', '', 'State'), $('span', 'lr-btngroup')); r2.lastChild.append(btn('Live', null, 'is-on'), btn('Standby')); inp.append(r, r2);
  s.append(h, acts, meterBox(p, 'Signal', 'Moving and mostly green is right. If the red light at the end comes on, turn the input\'s knob on the audio interface down a little.'), inp); n.append(a, s); body.append(n);
}
function drawVoice(p) {
  const W = body.clientWidth, H = body.clientHeight, b = DATA.boards.darkglass, parts = [
    ['Correction', 'Active Correction', [['Tune', 'Tune Active', 'Tune Attack', 'Attack', 'Pulls notes into tune', 1, .4], ['Gate', 'Gate Active', 'Gate Opening', 'Opening', 'Quiet between lines', 1, .3], ['Sculpt', 'Sculpt Active', null, '', 'Tidies the tone', 0], ['De-esser', 'De-esser Active', 'De-esser Amount', 'Amount', 'Softens sharp s sounds', 1, .45], ['EQ', 'EQ Active', null, '', 'Darker or brighter', 0], ['Compressor', 'Compressor Active', 'Compressor Compression', 'Squeeze', 'Evens out loud and quiet', 1, .5], ['Saturation', 'Saturation Active', 'Saturation Mix', 'Mix', 'Adds warmth', 0, .25]]],
    ['Harmonies and effects', 'Active Post FX', [['Harmonies', 'Active Harmonies', 'Harmonies Level', 'Level', 'Sings along with you', 0, .5], ['Delay', 'Delay Active', 'Delay Amount Main', 'Amount', 'Echoes the voice', 1, .22], ['Reverb', 'Reverb Active', 'Reverb Amount Main', 'Amount', 'Puts the voice in a room', 1, .35], ['Modulation', 'Modulation Active', 'Modulation Amount Main Vocals', 'Amount', 'Makes the voice sway', 0, .3], ['Doubler', 'Doubler Active', 'Doubler Level', 'Level', 'Sounds like two takes', 0, .4]]]];
  const pw = H > 520 ? Math.min(230, W * .18) : 120, a = $('div', 'np-pic'); a.style.cssText = `position:absolute;left:16px;top:20px;width:${pw}px;height:${H - 40}px`; a.innerHTML = '<img alt="" src="../../Assets/vocals.png">'; body.append(a);
  const x = pw + 40, w = W - x - 18, rh = Math.min(205, (H - 24 - 2 * 32) / 2), top = (H - 2 * rh - 64 - 10) / 2, lines = [];
  parts.forEach(([t, par, list], n) => {
    const y = top + n * (rh + 42), c = $('div', 'rs-cap'); put(c, x, y); c.append($('b', '', t)); body.append(c);
    if (!n) { const s = $('button', 'sw'); live.push(() => { const on = get(p, par, 1) > .5; s.textContent = on ? 'On' : 'Off'; s.classList.toggle('is-on', on); }); s.onclick = () => change(p, par, get(p, par, 1) > .5 ? 0 : 1, t); c.append(s); }
    const g = $('div', 'vc'); put(g, x, y + 30, w, rh); g.style.gridTemplateColumns = 'repeat(7, 1fr)'; lines.push([[n ? x - 18 : x - 30, y + 30 + rh / 2], [x + (w + 8) / 7 * list.length - 12, y + 30 + rh / 2]]);
    for (const [name, on, k, kl, say, v0, kv] of list) { const q = $('div', 'vc-card'), s = $('button', 'sw'); q.append($('b', '', name)); if (k) q.append(ampKnob(p, k, kl, say + '.', kv, 'darkglass', b, clamp(rh * .32, 34, 64))); else { const o = btn('Plugin window'); o.style.maxWidth = '100%'; o.style.padding = '0 5px'; q.append(o); } if (rh > 170) q.append($('small', '', say)); live.push(() => { const u = get(p, on, v0) > .5; s.textContent = u ? 'On' : 'Off'; s.classList.toggle('is-on', u); q.classList.toggle('is-off', !u); }); s.onclick = () => change(p, on, get(p, on, v0) > .5 ? 0 : 1, name); q.append(s); g.append(q); }
    body.append(g);
  });
  const c = cable(lines); c.style.cssText = 'position:absolute;left:0;top:0;overflow:visible'; body.prepend(c);
}
const KIT = [['kick', 'Kick', 405, 345, 78], ['snare', 'Snare', 225, 345, 76], ['hat', 'Hi-hat', 92, 260, 66, 1], ['tom1', 'Rack tom 1', 320, 185, 66], ['tom2', 'Rack tom 2', 480, 180, 70], ['floor', 'Floor tom', 660, 330, 88], ['crash', 'Crash', 200, 92, 84, 1], ['ride', 'Ride', 640, 120, 92, 1]];
function drawKit(p) {
  const w = $('div', 'kt'), st = $('div', 'kt-stage'), sd = $('div', 'kt-side'); w.append(st, sd); body.append(w); const W = st.clientWidth, H = st.clientHeight, K = DATA.kit, pieces = K ? K.pieces : KIT.map(k => ({ id: k[0], name: k[1] })), sel = id => { ST.piece = id; mark(); side(); };
  const over = document.createElementNS('http://www.w3.org/2000/svg', 'svg'); over.style.cssText = 'position:absolute;inset:0;width:100%;height:100%;fill:none'; over.setAttribute('preserveAspectRatio', 'xMidYMid ' + (K ? 'slice' : 'meet'));
  if (K) { const i = $('img', '', null, { alt: '', src: K.src }); i.style.cssText = 'position:absolute;inset:0;width:100%;height:100%;object-fit:cover'; st.append(i); over.setAttribute('viewBox', `0 0 ${K.picturePx[0]} ${K.picturePx[1]}`); } else over.setAttribute('viewBox', '-20 0 800 460');
  const G = {}; (K ? pieces : KIT).forEach(q => {
    const g = document.createElementNS('http://www.w3.org/2000/svg', 'g'), id = K ? q.id : q[0], name = K ? q.name : q[1]; g.setAttribute('class', 'kt-piece');
    if (K) { const pts = q.outline ? q.outline.map(z => z.join(',')).join(' ') : null, f = K.picturePx[0] / W; g.innerHTML = (pts ? `<polygon points="${pts}" fill="transparent"/><polygon class="sel" points="${pts}" stroke="#62c8e8" stroke-width="${2 * f}"/>` : `<ellipse cx="${q.centrePx[0]}" cy="${q.centrePx[1]}" rx="${q.sizePx[0] / 2}" ry="${q.sizePx[1] / 2}" fill="transparent"/><ellipse class="sel" cx="${q.centrePx[0]}" cy="${q.centrePx[1]}" rx="${q.sizePx[0] / 2}" ry="${q.sizePx[1] / 2}" stroke="#62c8e8" stroke-width="${2 * f}"/>`); }
    else { const [, , x, y, r, cy] = q; g.innerHTML = cy ? `<ellipse cx="${x}" cy="${y}" rx="${r}" ry="${r * .62}" fill="#b8892f" stroke="#7d5a1b" stroke-width="2"/><ellipse cx="${x}" cy="${y}" rx="${r * .6}" ry="${r * .37}" stroke="#d1a64a" stroke-opacity=".5"/><ellipse cx="${x}" cy="${y}" rx="${r * .2}" ry="${r * .13}" fill="#d1a64a"/><ellipse class="sel" cx="${x}" cy="${y}" rx="${r + 5}" ry="${r * .62 + 5}" stroke="#62c8e8" stroke-width="2"/>` : `<ellipse cx="${x}" cy="${y + r * .42}" rx="${r}" ry="${r * .68}" fill="#1b5560"/><ellipse cx="${x}" cy="${y}" rx="${r}" ry="${r * .68}" fill="#dcd8cd" stroke="#a9a9a9" stroke-width="5"/><ellipse class="sel" cx="${x}" cy="${y}" rx="${r + 6}" ry="${r * .68 + 6}" stroke="#62c8e8" stroke-width="2"/>`; }
    g.onclick = () => sel(id); g.onpointerenter = () => help(name + '.', 'Lights when it is hit.', [['Click', 'its drum, level and notes']]); G[id] = g; over.append(g);
  }); st.append(over);
  const mark = () => { for (const k in G) G[k].classList.toggle('is-sel', k === ST.piece); };
  const side = () => {
    sd.textContent = ''; const q = pieces.find(z => z.id === ST.piece) || pieces[0], par = 'kit ' + q.id; sd.append($('h3', 'lr-t1', q.name)); sd.firstChild.style.cssText = 'margin:0;font-size:15px';
    const row = (l, e) => { const r = $('div', 'lr-row'); r.append($('label', '', l), e); r.firstChild.style.flexBasis = '62px'; e.style.flex = '1'; return r; }, f = $('div', 'lr-fader lr-fader--h', null, { role: 'slider', tabindex: 0, 'aria-label': q.name + ' level' }), v = $('span', 'lr-t1 lr-num'); f.append($('i', 'lr-fader__cap')); get(p, par, .8333); v.style.cssText = 'width:58px;text-align:right'; v.style.flex = 'none';
    f.onpointerdown = e => { const from = V[key(p, par)]; f.setPointerCapture(e.pointerId); f.onpointermove = k => { const r = f.getBoundingClientRect(); put_(p, par, clamp((k.clientX - r.left) / r.width)); }; f.onpointerup = () => { f.onpointermove = null; did(p, par, from, q.name + ' level'); }; };
    const upd = () => { if (!f.isConnected) return; f.style.setProperty('--pos', V[key(p, par)]); v.textContent = ((V[key(p, par)] - .8333) * 72).toFixed(1).replace('-', '−') + ' dB'; }; live.push(upd); const lr = row('Level', f); lr.append(v);
    const note = $('button', 'lr-btn', 'Its pads and notes...'); tells(note, () => ['Its pads and notes.', 'Which pad on the kit plays the ' + q.name.toLowerCase() + '.', [['Click', 'open Drum pads']]]);
    const line = $('div'); line.style.cssText = 'height:1px;background:var(--lr-line-soft);margin:4px 0;flex:none'; const ls = $('div', 'kt-list'); for (const z of pieces) { const t = $('button', z.id === q.id ? 'is-sel' : '', z.name); t.onclick = () => sel(z.id); ls.append(t); }
    sd.append(row('Drum', $('span', 'lr-select', { snare: 'Maple 14 x 6.5', kick: 'Maple 22 x 16', hat: '14 in. medium' }[q.id] || 'The kit\'s own')), lr, note, line, $('b', 'lr-t1', 'The whole kit'), ls, $('span', 'lr-grow')); const bt = $('div', 'np-acts'); bt.append(btn('Drum pads...'), btn('Hi-hat pedal...')); sd.append(bt); upd();
  };
  mark(); side();
}

/* ---------------------------------------------------------------- start */
document.fonts.load('500 12px "Pedal print"').then(() => {
  const w = Q.get('who'); if (w) { ST.who = w; ST.pedal = Q.get('pedal'); } build(); if (Q.get('who')) ST.pedal = Q.get('pedal');
});
window.LR = { ST, V, open, close, build, get, who, undoStack, setSize(v) { ST.size = v; build(); } };
