/* The mockup of Design/03-stage.md revision S. Query, for pictures: ?bare=1&size=1440x900&band=six&who=mason&state=own&set=1&ins=1&still=1&open=ask|add&place=v2 */
const Q = new URLSearchParams(location.search), app = document.getElementById('app');
const $ = (tag, cls, text, attrs) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; for (const k in attrs || {}) e.setAttribute(k, attrs[k]); return e; };
const use = (id, s = 14) => id === 'hp' ? `<svg width="${s}" height="${s}" viewBox="0 0 16 16" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.5"><path d="M2.500 10V8a5.500 5.500 0 0 1 11 0v2"/><rect x="1.800" y="9" width="2.600" height="4.800" rx="1" fill="currentColor"/><rect x="11.600" y="9" width="2.600" height="4.800" rx="1" fill="currentColor"/></svg>` : id === 'person' ? `<svg width="${s}" height="${s}" viewBox="0 0 14 14" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.4"><circle cx="7" cy="4.2" r="2.6"/><path d="M1.8 13c.3-3 2.3-4.6 5.2-4.6s4.9 1.600 5.200 4.600"/></svg>` : `<svg width="${s}" height="${s}" aria-hidden="true"><use href="#i-${id}"/></svg>`;
const clamp = (v, a = 0, b = 1) => Math.min(b, Math.max(a, v)), low = t => t.toLowerCase();
const put = (e, x, y, w, h) => { e.style.left = x + 'px'; e.style.top = y + 'px'; if (w != null) e.style.width = w + 'px'; if (h != null) e.style.height = h + 'px'; };

/* the plugins as measured: their shape, and whether they can be resized (Tests/plugin_embed.py) */
const PLUG = {
  toneking: { name: 'Tone King Imperial MKII X', w: 1024, h: 782, max: 2 }, nolly: { name: 'Archetype Nolly X', w: 1024, h: 782, max: 2 }, darkglass: { name: 'Darkglass Ultimate', w: 1024, h: 782, max: 2 },
  mantra: { name: 'Mantra', w: 1280, h: 770, max: 2 }, sd3: { name: 'Superior Drummer 3', w: 1190, h: 805, max: 1, fixed: 1 },
};
/* x, y: the tag; hit: the gear. In the picture with everybody; x6, y6, hit6: in the older picture with two places free */
const ALL = [
  { id: 'yash', name: 'Yash', type: 'guitar', x: 110, y: 812, hit: [0, 430, 350, 380], x6: 190, y6: 775, hit6: [70, 430, 180, 320], lvl: .8, at: 'Front left', ins: [{ name: 'Electric', plug: 'toneking', preset: 'Default', input: 'Input 1' }, { name: 'Acoustic', pic: 'guitar_acoustic', input: 'Input 8', standby: 1 }] },
  { id: 'john', name: 'John', type: 'bass', x: 425, y: 618, hit: [325, 375, 180, 240], x6: 480, y6: 622, hit6: [370, 375, 220, 235], lvl: .83, at: 'Back left', ins: [{ name: 'Bass', plug: 'darkglass', preset: 'Default', input: 'Input 3' }] },
  { id: 'ana', name: 'Ana', type: 'vocals', x: 548, y: 842, hit: [480, 300, 130, 530], x6: 345, y6: 790, hit6: [255, 310, 160, 465], lvl: .85, at: 'Front middle left', ins: [{ name: 'Vocals', plug: 'mantra', preset: 'Default', input: 'Input 5', mic: 1 }] },
  { id: 'mason', name: 'Mason', type: 'drums', x: 750, y: 612, hit: [610, 290, 270, 270], x6: 765, y6: 612, hit6: [600, 345, 330, 245], lvl: .9, at: 'Drum riser', ins: [{ name: 'Drums', plug: 'sd3', preset: 'Dry Yamaha Rock', edited: 1, input: 'Drum module', kit: 1 }] },
  { id: 'ben', name: 'Ben', type: 'vocals', x: 952, y: 842, hit: [890, 300, 130, 530], lvl: .62, at: 'Front middle right', ins: [{ name: 'Vocals', pic: 'vocals', input: 'Input 6', mic: 1 }] },
  { id: 'priya', name: 'Priya', type: 'keys', x: 1072, y: 572, hit: [980, 455, 190, 100], x6: 1045, y6: 605, hit6: [950, 455, 185, 140], lvl: 0, at: 'Back right', ins: [{ name: 'Keys', pic: 'keys', nosound: 1, input: 'No input chosen' }] },
  { id: 'zoe', name: 'Zoe', type: 'guitar', x: 1203, y: 604, hit: [1160, 400, 90, 195], lvl: .7, at: 'Middle right', deaf: 1, ins: [{ name: 'Acoustic', pic: 'guitar_acoustic', input: 'Input 4' }] },
  { id: 'lee', name: 'Lee', type: 'guitar', x: 1300, y: 812, hit: [1160, 430, 340, 370], x6: 1290, y6: 795, hit6: [1175, 430, 290, 350], lvl: .81, at: 'Front right', ins: [{ name: 'Electric', plug: 'nolly', preset: 'Default', input: 'Input 2' }, { name: 'Baritone', plug: 'toneking', preset: 'Default', input: 'Input 2', standby: 1 }] },
];
const SAM = { id: 'sam', name: 'Sam', type: 'guitar', lvl: 0, at: 'Front middle right', x6: 930, y6: 800, ins: [{ name: 'Electric', plug: 'nolly', preset: 'Default', input: 'No input chosen', noinput: 1 }] };
const FREE = [{ id: 'v2', name: 'Front middle right', x: 930, y: 800, floor: '760,690 1075,690 1130,800 735,800' }, { id: 'm1', name: 'Middle right', x: 1150, y: 655, floor: '1010,612 1190,612 1235,668 1030,668' }];
const STATES = [['', 'Playing'], ['loading', 'Loading'], ['failed', 'Failed'], ['missing', 'Missing'], ['own', 'In its own window'], ['noinput', 'No input'], ['take', 'Recording'], ['left', 'Recording, no input']];
const BANDS = [['eight', 'Eight players'], ['six', 'Two places free'], ['nine', 'A ninth player']];
const ST = { size: Q.get('size') || '1440x900', band: Q.get('band') || 'eight', who: Q.get('who'), state: Q.get('state') || '', set: Q.has('set') ? Q.get('set') === '1' : null, still: Q.get('still') === '1', ins: +(Q.get('ins') || 0), over: Q.get('open') || '', tab: Q.get('tab') || 'stage', place: Q.get('place') || 'v2', sam: 0 };
for (const p of [...ALL, SAM]) p.vol = .75;
let BAND = ALL, win, stage, view, room, pic, screen, head, body, inn, helpEl, thin, full, seen = {}, timer = 0, hover = null;
const who = id => BAND.find(p => p.id === id), cur = () => who(ST.who).ins[ST.ins] || who(ST.who).ins[0];
const rec = () => ST.state === 'take' || ST.state === 'left', free = () => ST.band === 'six' ? FREE.filter(f => !(ST.sam && f.id === ST.place)) : [];
const stateOf = (p, i) => p.id === (ST.who || 'yash') && i.plug ? ST.state : '';          // the switcher's state is the player's who is open, Yash's in the whole room

const many = i => ['Keys', 'Drums', 'Vocals'].includes(i.name), is = i => many(i) ? 'are' : 'is';           // "Priya's keys are", "Yash's electric is"

/* ------------------------------------------------------------------ what is wrong: the reason, and what to do (S3b) */
function trouble(p) {
  const out = [], inst = i => `${p.name}'s ${low(i.name)}`;
  for (const i of p.ins) {
    const s = stateOf(p, i); if (i.standby) continue;
    const cut = (why, next, go) => out.push({ i, left: 1, why, text: rec() ? `${inst(i)} ${is(i)} not being recorded: ${low(why)}. Press Stop, then ${low(next)}.` : `${inst(i)} will not be recorded: ${low(why)}.`, act: rec() ? '' : next, go });
    const kept = ['drums', 'keys'].includes(low(i.name)) ? ' What they play is still kept.' : '';
    const mute = (why, next) => rec() ? `${inst(i)} ${is(i)} silent in this take: ${why}.${kept} Press Stop, then ${next}.` : `${inst(i)} will be silent in the take: ${why}.${kept}`;
    if (s === 'noinput' || s === 'left' || i.noinput) cut('No input chosen', 'Choose an input', 'set');
    else if (i.nosound) cut('No plugin chosen', 'Choose a plugin', 'plug');
    else if (s === 'failed') out.push({ i, left: 1, mend: 1, why: 'Could not be loaded', text: mute('the plugin failed to load', 'load it again'), act: rec() ? '' : 'Load it again', go: 'load' });
    else if (s === 'missing') out.push({ i, left: 1, mend: 1, why: 'Not on this Mac', text: mute('the plugin is not on this Mac', 'choose another'), act: rec() ? '' : 'Choose another', go: 'plug' });
  }
  if (p.deaf) out.push({ why: 'No headphones chosen', text: `${p.name} hears nothing: no headphones chosen.`, act: 'Choose headphones', go: 'mix' });
  return out;
}
const problems = () => { const p = ST.who && who(ST.who), mine = p ? trouble(p).map(t => ({ ...t, p })) : []; return [...mine, ...BAND.filter(q => q !== p).flatMap(q => trouble(q).filter(t => t.left).map(t => ({ ...t, p: q })))]; };
function go(t) { ST.tab = 'stage'; shut(); if (t.p.id !== ST.who || !stage.isConnected) { ST.who = null; build(); open(t.p.id); } if (t.go === 'set') { ST.set = true; draw(); } }
function shut() { for (const m of document.querySelectorAll('.rs-menu')) m.remove(); }
/* a menu under (or over) what was clicked: in the app a window of its own, above a plugin */
function menu(from, rows, title) {
  const was = win.querySelector('.rs-menu'); shut(); if (was) return; const m = $('div', 'rs-menu', null, { role: 'menu' }); if (title) m.append($('h6', '', title));
  for (const [text, act, f] of rows) { const b = $('button', '', text, { role: 'menuitem' }); if (act) b.append($('u', '', act)); if (f) b.onclick = () => { shut(); f(); }; else b.disabled = true; m.append(b); }
  win.append(m); const a = from.getBoundingClientRect(), w = win.getBoundingClientRect(), down = a.bottom - w.top + m.offsetHeight + 4 < w.height; m.style.left = clamp(a.left - w.left, 4, w.width - m.offsetWidth - 4) + 'px'; m.style.top = (down ? a.bottom - w.top + 2 : a.top - w.top - m.offsetHeight - 2) + 'px';
}
const list = from => menu(from, problems().map(t => [t.text + ' ', t.act, t.act ? () => go(t) : null]), 'What needs fixing');
const lost = () => BAND.flatMap(q => trouble(q)).filter(t => t.left).length, mend = () => BAND.some(q => trouble(q).some(t => t.mend));
/* the sign beside Record take, and beside the clock during a take */
function sign() { const n = lost(); if (!n) return null; const says = n + (mend() ? ' to fix' : ' left out'), b = $('button', 'rs-sign', null, { 'aria-label': says }); b.innerHTML = dot('warn') + says; b.onclick = e => { e.stopPropagation(); list(b); }; return tells(b, () => [says + '.', mend() ? 'Not everyone\'s sound would be in the take.' + (rec() ? '' : ' You can record anyway.') : rec() ? 'This take does not record everyone.' : 'A take would not record everyone. You can record anyway.', [['Click', 'see who, and why']]]); }
/* the help line: what needs fixing stands at its left and stays; beside it, what is under the pointer */
function tell() {
  helpEl.textContent = ''; const p = ST.tab === 'stage' && ST.who && who(ST.who), all = ST.tab === 'studio' && !rec() ? [] : problems();
  if (all.length) {
    const t = all[0], b = $('div', 'rs-warn', null, { role: 'status' }); b.innerHTML = dot('warn'); b.append($('span', '', t.text));
    if (t.act) { const a = $('button', 'rs-link', t.act); a.onclick = () => go(t); b.append(a); }
    if (all.length > 1) { const a = $('button', 'rs-link', `${all.length - 1} more`); a.onclick = e => { e.stopPropagation(); list(a); }; b.append(a); } helpEl.append(b);
  }
  if (p && cur().standby && cur().plug) { const b = $('div', 'rs-warn is-grey'); b.append($('span', '', `${p.name}'s ${low(cur().name)} is on standby: nobody hears it.`)); const a = $('button', 'rs-link', 'Make live'); a.onclick = live; if (!rec()) b.append(a); helpEl.append(b); }
  const h = hover || (p ? (cur().kit && cur().plug === 'sd3' ? ['', 'Superior Drummer\'s own record button does not record the band.', [['To record the band:', 'Record take, top right']]] : ['', '', [['Click', 'Whole room, top left, to go back to the band']]]) : ['', '', ST.tab === 'stage' ? [['Click', 'a player to open their sound']] : []]), d = $('div', 'rs-say');
  if (h[0]) d.append($('span', 'lr-help__name', h[0] + ' ')); d.append($('span', '', h[1] || '')); for (const [k, t] of h[2] || []) { const a = $('span', 'lr-help__act', ' ' + k + ' '); a.append($('span', '', t)); d.append(a); } helpEl.append(d);
}
const tells = (e, f) => { const on = () => { hover = f(); tell(); }, off = () => { hover = null; tell(); }; e.addEventListener('pointerenter', on); e.addEventListener('pointerleave', off); e.addEventListener('focus', on); e.addEventListener('blur', off); return e; };
const btn = (html, f, cls) => { const b = $('button', 'lr-btn ' + (cls || '')); b.innerHTML = html; if (f) b.onclick = f; return b; };
const dot = k => `<i class="lr-dot lr-dot--${k}"></i>`;
const meter = l => `<div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i><i class="lr-meter__ch" style="--lvl:${l};--peak:${l ? l + .07 : 0}"></i></div>`;
const quiet = (p, i) => i.standby || i.mute || i.noinput || ['failed', 'missing', 'loading', 'noinput', 'left'].includes(stateOf(p, i));
function live() { const i = cur(); for (const q of who(ST.who).ins) if (!q.mic) q.standby = q !== i; hover = null; build(); }

/* ------------------------------------------------------------------ the window */
function build() {
  const [W, H] = ST.size.split('x').map(Number); clearTimeout(timer); app.textContent = ''; hover = null; document.body.classList.toggle('is-bare', Q.get('bare') === '1');
  const six = ST.band === 'six'; BAND = six ? ALL.filter(p => p.hit6) : ALL; if (ST.sam || ST.band === 'nine') BAND = [...BAND, SAM]; SAM.out = ST.band === 'nine'; if (ST.who && !who(ST.who)) ST.who = null;
  const bar = $('div', 'mk-bar'); bar.append($('b', '', 'A player\'s real plugin in the Stage: interactive mockup'));
  const group = (title, list, now, go) => { const s = $('span', '', title + ' '); for (const [v, t] of list) s.append(btn(t, () => { go(v); build(); }, v === now ? 'is-on' : '')); bar.append(s); };
  group('Window', [['1240x660', '1240 x 660'], ['1440x900', '1440 x 900'], ['1920x1080', '1920 x 1080']], ST.size, v => { ST.size = v; });
  group('Tab', [['stage', 'Stage'], ['mixes', 'Mixes'], ['studio', 'Studio']], ST.tab, v => { ST.tab = v; });
  group('Band', BANDS, ST.band, v => { ST.band = v; ST.sam = 0; });
  group('The player\'s plugin', STATES, ST.state, v => { ST.state = v; });
  group('Motion', [[false, 'Slides'], [true, 'Reduce Motion: fades']], ST.still, v => { ST.still = v; });
  app.append(bar, $('div', 'mk-note', 'Click a player, a name tag, a free place or an entry in the strip. The plugins are pictures: their own knobs do not turn here. The room with two places free is an earlier picture from an older camera.'));
  win = $('div', 'mk-win lr'); win.style.width = W + 'px'; win.style.height = H + 'px'; app.append(win);
  win.insertAdjacentHTML('beforeend', `<div class="lr-bar lr-bar--shell"><span class="lr-lights"><i></i><i></i><i></i></span><svg class="mk-logo" viewBox="0 0 18 18" style="fill:none"><rect x="1.5" y="1.5" width="15" height="15" rx="3" stroke="#e8e8e8" stroke-width="1.6"/><circle cx="9" cy="9" r="3" fill="#e5533d"/></svg>
    <div class="lr-tabs">${['Stage', 'Mixes', 'Studio'].map(t => `<button class="lr-tab${ST.tab === low(t) ? ' is-current' : ''}" data-tab="${low(t)}">${t}</button>`).join('')}</div><span class="lr-grow"></span>${rec() ? '<span id="sign2"></span><span class="lr-status" style="color:#ff6a5a"><i class="lr-dot lr-dot--bad"></i>Take 3</span><span class="lr-status">Quiet 8856</span><span class="lr-status" style="color:#ff6a5a">00:42</span><span class="lr-btn">Stop</span>' : ''}
    <span class="lr-status"><i class="lr-dot lr-dot--ok"></i>UMC1820${rec() && W < 1300 ? '' : ' &middot; 48 kHz'} &middot; 5.8 ms</span><span class="lr-status" style="gap:3px">${use('phone')}3</span><span class="lr-sep"></span>
    <span class="lr-bar__label">Output</span><div style="width:132px;padding-right:8px"><div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i><i class="lr-meter__ch" style="--lvl:.74;--peak:.86"></i><i class="lr-meter__ch" style="--lvl:.70;--peak:.84"></i></div></div>
    <div class="lr-fader lr-fader--h" style="width:76px;--pos:.79"><i class="lr-fader__cap"></i></div><span class="lr-field lr-field--num" style="width:62px">&#8722;3.0<span class="lr-field__unit">dB</span></span><span class="lr-sep"></span><span class="lr-btn lr-btn--icon lr-btn--flat" style="margin-right:6px">${use('gear', 16)}</span></div>
    ${bars(W)}`);
  const song = win.querySelector('#sign'), clock = win.querySelector('#sign2'), sg = (song || clock) && sign(); if (sg) (clock || song).append(sg);
  for (const t of win.querySelectorAll('[data-tab]')) t.onclick = () => { ST.tab = t.dataset.tab; build(); };
  if (ST.tab !== 'stage') { stage = $('div', 'rs-other'); stage.append($('p', '', ST.tab === 'mixes' ? 'The Mixes tab is as designed in Design/04. Here only its toolbar, at its real widths, for the sign.' : 'The Studio tab is as designed in Design/05. It has no Record take: its own Record records the armed tracks.')); win.append(stage); helpEl = $('div', 'lr-help'); win.append(helpEl); const rb = win.querySelector('#rec'); if (rb) rb.onclick = record; tell(); return; }
  win.querySelector('#add').onclick = () => add('v2'); win.querySelector('#rec').onclick = record;
  stage = $('div', 'rs-stage' + (ST.still ? ' is-still' : '')); win.append(stage);
  view = $('div', 'rs-view'); room = $('div', 'rs-room'); pic = $('div', 'rs-pic'); pic.innerHTML = `<img src="img/${six ? 'stage-s-free' : 'stage-r-home'}.jpg" alt="The room, with everyone's gear">`; room.append(pic); view.append(room);
  full = $('div', 'rs-strip'); thin = $('div', 'rs-thin', null, { role: 'group', 'aria-label': 'The band' });
  for (const p of BAND) {
    const bad = trouble(p), w = bad.length ? dot('warn') : '', over = on => { if (p.hitEl) p.hitEl.classList.toggle('is-hover', on); if (p.tag) p.tag.classList.toggle('is-hover', on); p.big.classList.toggle('is-hover', on); }, i = p.ins.find(q => !q.standby);
    p.hitEl = p.tag = null; const spot = !p.out;
    if (spot) { if (p.hit) p.hitEl = $('button', 'rs-hit', '', { tabindex: -1, 'aria-label': p.name }); p.tag = $('button', 'rs-tag'); p.tag.innerHTML = `<span>${p.name}</span>${w}`; }
    p.big = $('div', 'rs-ent', null, { role: 'button', tabindex: 0 });
    p.big.innerHTML = `<h5>${p.name}<small>${use('hp', 12)} Mix</small></h5>` + (p.deaf ? `<div class="why">${dot('warn')}No headphones chosen</div>` : '') + (p.out ? '<div class="why is-grey">Not in the room</div>' : '') + p.ins.map(q => { const t = bad.find(b => b.i === q); return `<div class="r${q.standby ? ' is-off' : ''}"><i class="rs-live"></i><span class="n">${q.name}</span><span class="lr-lb lr-lb--mute">M</span>${meter(quiet(p, q) ? 0 : p.lvl)}</div>${t ? `<div class="why">${dot('warn')}${t.why}</div>` : ''}`; }).join('');
    p.small = $('div', 'rs-ent', null, { role: 'button', tabindex: 0 }); p.small.innerHTML = `<span class="n">${p.name}</span>${w}<span class="lr-lb lr-lb--mute">M</span>${meter(quiet(p, i) ? 0 : p.lvl)}`;
    for (const e of [p.tag, p.big, p.small]) if (e) e.style.setProperty('--lr-id', `var(--lr-id-${p.type})`);
    for (const e of [p.hitEl, p.tag, p.big]) if (e) { e.onclick = () => open(p.id); e.addEventListener('pointerenter', () => over(true)); e.addEventListener('pointerleave', () => over(false)); tells(e, () => [p.name + '\'s ' + low(i.name) + (i.plug ? ',' : '.'), i.plug ? 'through ' + PLUG[i.plug].name + '.' : '', [['Click', 'open it'], ...(p.out ? [] : [['Drag', 'move ' + p.name + ' to another place']])]]); }
    p.small.onclick = () => open(p.id); tells(p.small, () => [p.name + '.', bad.length ? bad[0].why + '.' : '', [['Click', 'go to ' + p.name]]]);
    for (const [m, q] of [...[...p.big.querySelectorAll('.lr-lb')].map((m, n) => [m, p.ins[n]]), [p.small.querySelector('.lr-lb'), i]]) { m.classList.toggle('is-on', !!q.mute); m.onclick = e => { e.stopPropagation(); mute(q); }; }
    if (p.hitEl) room.append(p.hitEl); if (p.tag) room.append(p.tag); if (p.out) { full.append($('i', 'rs-div')); thin.append($('i', 'rs-div')); } full.append(p.big); thin.append(p.small);
  }
  for (const f of free()) { f.el = btn(use('plus', 12) + 'Add a player here', () => add(f.id), 'rs-offer' + (rec() ? ' is-disabled' : '')); tells(f.el, () => [f.name + ',', 'a free place.', [['Click', 'add a player here']]]); room.append(f.el); }
  screen = $('div', 'rs-screen', null, { role: 'region' }); head = $('div', 'rs-head', null, { role: 'toolbar' }); inn = $('div', 'rs-in'); body = $('div', 'rs-body'); inn.append(body); screen.append(head, inn);
  stage.append(view, full, screen, thin); helpEl = $('div', 'lr-help'); win.append(helpEl);
  if (full.scrollWidth > full.clientWidth + 2) {                                    // P3: entries hidden past the edge are counted, with a dot when one needs fixing
    const ents = [...full.querySelectorAll('.rs-ent')], end = Q.get('end') === '1'; if (end) full.scrollLeft = full.scrollWidth;
    const box = full.getBoundingClientRect(), gone = ents.map((e, n) => [e.getBoundingClientRect(), BAND[n]]).filter(([r]) => end ? r.left < box.left : r.right > box.right + 1), b = btn((end ? use('prev', 10) : '') + gone.length + (end ? '' : use('next', 10)) + (gone.some(([, p]) => trouble(p).length) ? dot('warn') : ''), () => { full.scrollLeft = end ? 0 : full.scrollWidth; b.remove(); }, 'rs-edge' + (end ? ' is-left' : '')); b.style.bottom = '6px'; b.style.height = full.clientHeight - 12 + 'px'; stage.append(b);
  }
  const rw = W, rh = view.clientHeight, s = Math.max(rw / 1500, rh / 900), ox = (rw - 1500 * s) / 2, oy = (rh - 900 * s) * .72; pic.style.transform = `translate(${ox}px,${oy}px) scale(${s})`;
  for (const p of BAND) if (p.tag) { const x = six ? p.x6 : p.x, y = six ? p.y6 : p.y, hit = six ? p.hit6 : p.hit; if (p.hitEl) { const top = Math.max(1, oy + hit[1] * s); put(p.hitEl, Math.max(1, ox + hit[0] * s), top, hit[2] * s, Math.min(hit[3] * s, rh - top - 2)); } put(p.tag, clamp(ox + x * s, 40, rw - 40), Math.min(oy + y * s, rh - 26)); }
  for (const f of free()) put(f.el, ox + f.x * s, Math.min(oy + f.y * s, rh - 26));
  const now = ST.who; ST.who = null; stage.classList.add('is-now'); if (now) open(now, true); cover(); tell(); if (ST.over === 'list') { ST.over = ''; const sg = win.querySelector('.rs-sign'); if (sg) list(sg); } void win.offsetWidth; const st = stage; setTimeout(() => st.classList.remove('is-now'), 30);
}
const record = () => { ST.state = ST.state === 'left' ? 'noinput' : ST.state === 'take' ? '' : ST.state === 'noinput' ? 'left' : 'take'; build(); };
/* the toolbars at the widths of the code (StagePanel::layoutToolbar, MixerPanel::resized); what gives way for the sign is what gives way already */
function bars(W) {
  const song = cut => `<span id="sign"></span>${cut ? '' : '<span class="lr-bar__label">Song</span>'}<span class="lr-select" style="width:${cut ? 80 : 150}px;overflow:hidden"><b style="font-weight:400;white-space:nowrap;overflow:hidden;text-overflow:ellipsis">Quiet 8856</b></span><button class="lr-btn lr-btn--l lr-btn--rec" id="rec" style="padding:0 10px;width:130px;font-size:13px">${rec() ? 'Stop' : use('rec', 12) + 'Record take'}</button>`;
  if (ST.tab === 'studio') return `<div class="lr-bar"><span class="lr-btn lr-btn--icon">${use('prev')}</span><span class="lr-btn">Play</span><span class="lr-btn">${use('rec', 12)}Record</span><span class="lr-sep"></span><span class="lr-bar__label">Song</span><span class="lr-select" style="width:150px">Quiet 8856</span></div>`;
  if (ST.tab === 'mixes') return `<div class="lr-bar"><span class="lr-bar__label">Mix</span><span class="lr-select" style="width:150px">Yash's mix</span><span class="lr-sep"></span><span class="lr-bar__label">More me</span><div class="lr-fader lr-fader--h" style="width:56px;--pos:.5"><i class="lr-fader__cap"></i></div><span class="lr-field lr-field--num" style="width:62px">0.0 dB</span><span class="lr-btn" style="width:98px;box-sizing:border-box">Copy mix from</span><span class="lr-bar__label">Hears through</span><span class="lr-select" style="width:132px">Outputs 1 + 2</span><span class="lr-btn lr-btn--icon is-on">${use('click')}</span><span class="lr-grow"></span>${song(W < 1300)}</div>`;
  const beats = W >= 1300 || !lost() || rec();
  return `<div class="lr-bar"><button class="lr-btn${rec() ? ' is-disabled' : ''}" id="add">${use('plus')}Add player</button><span class="lr-sep"></span><span class="lr-btn lr-btn--icon">${use('prev')}</span><span class="lr-select" style="width:190px">2 &nbsp;Quiet 8856</span><span class="lr-btn" style="width:186px;box-sizing:border-box">Next: 3 &nbsp;Harbour lights${use('next', 12)}</span><span class="lr-sep"></span>
    <span class="lr-btn lr-btn--icon is-on">${use('click')}</span><span class="lr-field lr-field--num" style="width:74px">120.0<span class="lr-field__unit">bpm</span></span><span class="lr-select" style="width:38px;box-sizing:content-box">4/4</span><span class="lr-btn">Tap</span>${beats ? '<span class="rs-beats"><i></i><i></i><i></i><i></i></span>' : ''}<span class="lr-grow"></span>${song(false)}</div>`;
}
function mute(i) { i.mute = !i.mute; build(); }
function add(place) { if (rec()) return; SAM.ins[0].noinput = 1; SAM.ins[0].input = 'No input chosen'; SAM.later = 0; close(); ST.place = place; ST.over = 'add'; cover(); }

/* ------------------------------------------------------------------ opening, going on, going back */
function open(id, quietly) {
  const first = !ST.who, p = who(id); if (ST.who === id) return; const was = ST.state;
  clearTimeout(timer); hover = null; ST.who = id; ST.last = id;
  if (!quietly) { ST.ins = 0; ST.over = ''; if (was && was !== 'take') { ST.state = was === 'left' ? 'take' : ''; build(); return; } }
  for (const q of BAND) q.small.classList.toggle('is-sel', q.id === id);
  stage.classList.add('is-open'); if (!first || quietly) stage.classList.add('is-there'); screen.setAttribute('aria-label', p.name); head.setAttribute('aria-label', p.name);
  draw(!quietly); if (first && !quietly) timer = setTimeout(() => stage.classList.add('is-there'), ST.still ? 200 : 250);
}
function close() {
  if (!ST.who) return; clearTimeout(timer); ST.who = null; ST.over = ''; hover = null; cover(); stage.classList.remove('is-open', 'is-there'); const t = who(ST.last); if (t && t.tag) t.tag.focus({ preventScroll: true }); hover = null; tell();
}
document.addEventListener('click', shut);
document.addEventListener('keydown', e => { if (e.key === 'Escape') { if (document.querySelector('.rs-menu')) { shut(); return; } if (ST.over) { ST.over = ''; cover(); } else close(); } });

/* ------------------------------------------------------------------ the header */
function fits() {                                        // the plugin in the space: its own shape, never past its largest size
  const g = PLUG[cur().plug], W = body.clientWidth, H = body.clientHeight, k = Math.min(g.max, W / g.w, H / g.h); return { g, k, w: Math.round(g.w * k), h: Math.round(g.h * k), W, H };
}
const panelOpen = () => ST.set == null ? !cur().plug : ST.set;
function drawHead() {
  const p = who(ST.who), i = cur(), W = win.clientWidth, wide = W >= 1400, plug = i.plug && PLUG[i.plug], inst = p.name + '\'s ' + low(i.name), bad = trouble(p); head.textContent = '';
  const sel = (label, t, extra, off) => { const s = $('span', 'lr-select' + (off ? ' is-disabled' : ''), null, { tabindex: 0 }); s.append($('b', '', t)); if (extra) s.append($('i', '', extra)); tells(s, () => [label + '.', label === 'Sound' ? 'The plugin that makes ' + p.name + '\'s sound: ' + t + '.' : t + (extra ? ', ' + extra : '') + '.', [['Click', 'choose another']]]); head.append($('span', 'lr-bar__label', label), s); };
  head.append(tells(btn(use('prev', 12) + 'Whole room', close), () => ['Whole room.', 'Back to the whole band.', [['Click', 'go back']]]));
  const w = $('div', 'rs-who'); w.style.setProperty('--lr-id', `var(--lr-id-${p.type})`); w.append($('span', '', p.name)); head.append(w);
  const tabs = $('div', 'rs-tabs' + (p.ins.length > 1 ? '' : ' is-one'), null, { role: 'tablist' });
  p.ins.forEach((q, n) => {
    const t = $('div', q === i ? 'is-shown' : ''), b = $('button', '', null, { role: 'tab', 'aria-selected': q === i }); b.innerHTML = (q.standby ? dot('none') : bad.some(b => b.i === q) ? dot('warn') : dot('ok')) + q.name + (q.standby && (wide || q === i || p.ins.length < 3) ? '<em>standby</em>' : ''); b.onclick = () => { ST.ins = n; hover = null; draw(); };
    t.append(tells(b, () => [q.name + ',', q.standby ? 'on standby.' : 'live.', q === i ? [] : [['Click', 'show it here' + (q.standby ? ' (it does not go live)' : '')]]]));
    if (q === i || q.mute) { const m = $('button', 'lr-lb lr-lb--mute' + (q.mute ? ' is-on' : ''), 'M', { 'aria-label': `Mute ${p.name}'s ${low(q.name)} for everyone` }); m.onclick = () => mute(q); t.append(tells(m, () => ['Mute for everyone.', `Nobody hears ${p.name}'s ${low(q.name)}, in the room or in any headphones. A take still records it.`, [['Click', q.mute ? 'bring it back' : 'mute']]])); }
    tabs.append(t);
  }); head.append(tabs, $('span', 'lr-sep'));
  const st = stateOf(p, i), ok = plug && !['loading', 'failed', 'missing'].includes(st);
  sel('Sound', plug ? plug.name : 'No plugin', '', rec()); if (plug) sel('Preset', i.preset, i.edited ? 'edited' : '', rec() || !ok);
  if (ok) { const own = st === 'own', k = own ? 1 : fits().k, small = plug.fixed && k < .995; head.append(tells(btn(use('window') + (own ? 'Own window' : small ? 'Open full size' : wide ? 'Own window' : ''), () => { ST.state = own ? '' : 'own'; build(); }, own ? 'is-on' : ''), () => [small ? 'Open full size.' : 'Own window.', small ? `${plug.name} is drawn at ${Math.round(k * 100)} % here.` : '', [['Click', own ? 'show it here again' : 'open it in a window of its own'], ['Cmd Return', '']]])); }
  head.append($('span', 'lr-grow'), tells(btn(use('hp') + p.name + '\'s mix' + (p.deaf ? dot('warn') : ''), null, 'lr-btn--flat'), () => [p.name + '\'s mix.', p.deaf ? `${p.name} hears nothing: no headphones chosen.` : 'What ' + p.name + ' hears in their headphones.', [['Click', p.deaf ? 'choose headphones, on the Mixes tab' : 'open it on the Mixes tab']]]), $('span', 'lr-sep'), $('span', 'lr-bar__label', 'In the Main mix'));
  const f = $('div', 'lr-fader lr-fader--h rs-vol', null, { role: 'slider', tabindex: 0, 'aria-label': inst + ' in the Main mix' }), v = $('span', 'lr-field lr-field--num'); v.style.width = '62px'; f.append($('i', 'lr-fader__cap'));
  const show = () => { f.style.setProperty('--pos', p.vol); const d = (p.vol - .75) * 48; v.textContent = (d > 0.05 ? '+' : '') + d.toFixed(1).replace('-', '−') + ' dB'; }; show();
  f.onpointerdown = e => { f.setPointerCapture(e.pointerId); f.onpointermove = k => { const r = f.getBoundingClientRect(); p.vol = clamp((k.clientX - r.left) / r.width); show(); }; f.onpointerup = () => { f.onpointermove = null; }; };
  tells(f, () => ['In the Main mix.', `How loud ${inst} is in the Main mix. Headphones have their own mixes.`, [['Drag', 'set it']]]);
  const fix = bad.some(b => b.go === 'set') ? dot('warn') : '', on = panelOpen();
  head.append(f, v, $('span', 'lr-sep'), tells(btn(fix + (wide ? 'Player settings' : use('person')), () => { ST.set = !on; hover = null; draw(); }, on ? 'is-on' : ''), () => ['Player settings.', 'Name, place, instruments and input.', [['Click', on ? 'close' : 'open']]]));
}

/* ------------------------------------------------------------------ the body */
function draw(moving) {
  const p = who(ST.who), i = cur(), st = stateOf(p, i), name = i.plug && PLUG[i.plug].name, inst = p.name + '\'s ' + low(i.name);
  body.textContent = ''; while (inn.children.length > 1) inn.lastChild.remove(); if (panelOpen()) inn.append(settings(p, i));
  const msg = (h, t, small, ...acts) => { const m = $('div', 'rs-msg'); m.append($('h3', '', h), $('p', '', t)); if (acts.length) { const a = $('div', 'rs-acts'); a.append(...acts); m.append(a); } if (small) m.append($('small', '', small)); body.append(m); return m; };
  if (!i.plug) plain(p, i);
  else if (st === 'loading') msg(name + ' is loading.', inst + ` ${is(i)} silent until it is ready. The rest of the band can play.`).prepend($('i', 'rs-spin'));
  else if (st === 'failed') msg(`${inst} ${is(i)} silent.`, name + ' could not be loaded.', 'If it fails again, choose another. Your settings are kept until you do.', btn('Load it again', () => { ST.state = 'loading'; build(); }, 'is-on'), btn('Choose another...'));
  else if (st === 'missing') msg(`${inst} ${is(i)} silent.`, name + ' is not installed on this Mac. Install it and open Live Room again, and it comes back with its settings.', '', btn('Choose another...', null, 'is-on'));
  else if (st === 'own') msg(name + ' is open in its own window.', 'It is still playing. Close that window to have it here again.', '', btn('Bring it to the front', null, 'is-on'), btn('Show it here', () => { ST.state = ''; build(); }));
  else {
    const { w, h, W, H } = fits(), b = $('div', 'rs-plug'); put(b, Math.round((W - w) / 2), Math.round((H - h) / 2), w, h); body.append(b);
    const img = $('img', '', null, { alt: name, src: '../../build-art/rig-plugins/' + i.plug + '.png' }); img.onerror = () => { img.remove(); b.classList.add('is-box'); b.textContent = name; }; b.append(img);
    if (moving && !seen[i.plug]) { b.style.visibility = 'hidden'; const m = $('div', 'rs-msg'); m.append($('p', '', name)); body.append(m); setTimeout(() => { b.style.visibility = ''; m.remove(); }, 520); } seen[i.plug] = 1;     // the first time there is no picture yet
  }
  drawHead(); tell();
}
function plain(p, i) {
  const n = $('div', 'np'), a = $('div', 'np-pic'), s = $('div', 'np-side'), list = $('div', 'np-list'), acts = $('div', 'rs-acts'); a.innerHTML = `<img alt="" src="../../Assets/${i.pic}.png">`;
  const row = (ok, l, v, where) => { const r = $('button', 'np-row' + (ok === 'warn' ? ' is-warn' : ok === 'none' ? ' is-grey' : '')); r.innerHTML = dot(ok) + `<span>${l}</span>${v}${use('next', 12)}`; list.append(tells(r, () => [l + '.', '', [['Click', where]]])); }, input = () => row(i.nosound ? 'none' : 'ok', 'Input', `<b>${i.nosound ? 'Only needed if the keyboard has its own sounds' : 'Set to ' + i.input}</b>`, 'Input, in Player settings'), phones = () => row(p.deaf ? 'warn' : 'ok', 'Headphones', p.deaf ? '<b>No headphones chosen</b>' : '<b>Hears through Outputs 5 + 6</b>', 'Hears through, on the Mixes tab');
  if (i.standby) { s.append($('h3', '', `${p.name}'s ${low(i.name)} is on standby.`), $('p', '', `Nobody hears it, and a take does not record it. Make it live to play it instead of the ${low(p.ins.find(q => !q.standby).name)}.`)); input(); phones(); acts.append(btn('Make live', live, 'is-on' + (rec() ? ' is-disabled' : '')), btn('Choose a plugin...', null, rec() ? 'is-disabled' : '')); }
  else {
    s.append($('h3', '', i.nosound ? p.name + '\'s keys make no sound yet.' : `${p.name} plays without a plugin.`.replace('plays', i.mic ? 'sings' : 'plays')), $('p', '', i.nosound ? 'Choose a keyboard plugin to play through.' : 'The sound goes to the headphones and the recording as it comes in. A plugin can add to it.'));
    input(); row(i.nosound ? 'none' : 'ok', 'Sound coming in', i.nosound ? '<b>No sound until you choose a plugin</b>' : (i.mute ? '<b>Muted for everyone</b>' : meter(p.lvl)), 'their input'); phones();
    row(i.nosound ? 'warn' : 'ok', 'Record take', i.nosound ? `<b>${rec() ? 'Is not being recorded' : 'Will not be recorded'}</b>` : `<b>${rec() ? 'Being recorded' : 'Will be recorded'}</b>`, 'what decides it');
    acts.append(btn('Choose a plugin...', null, (i.nosound ? 'is-on' : '') + (rec() ? ' is-disabled' : '')), btn(use('hp') + `Open ${p.name}'s mix`));
  }
  s.append(list, acts); n.append(a, s); body.append(n);
}
function settings(p, i) {
  const none = i.noinput || ['noinput', 'left'].includes(stateOf(p, i)), s = $('div', 'rs-set'), row = (l, v, kind = 'lr-select', bad) => { const r = $('div', 'lr-row' + (bad ? ' is-warn' : '')); r.append($('label', '', l), $('span', kind, v)); return r; }, sec = (t, ...n) => { const d = $('div', 'lr-section'); d.append($('div', 'lr-section__title', t), ...n); s.append(d); }, wide = (...b) => { const r = $('div', 'lr-row'); r.append(...b); return r; };
  sec('Player', row('Name', p.name, 'lr-field'), row('Stands at', p.out ? 'Not in the room' : p.at)); if (p.out) s.lastChild.append($('p', 'rs-note', `Every place is taken. ${p.name} still plays, hears and records as normal.`));
  sec('Instruments', ...p.ins.map(q => row(q.name, q.mic ? 'Live' : q.standby ? 'Standby' : 'Live', q.mic ? 'rs-read' : 'lr-select')), wide(btn(use('plus') + 'Add instrument or microphone', null, 'lr-btn--flat')));
  sec(i.name, row('Name', i.name, 'lr-field'), row(i.kit ? 'MIDI from' : 'Input', none ? 'No input chosen' : i.input, 'lr-select', none)); if (i.kit) sec('Kit setup', wide(btn('Drum pads...'), btn('Hi-hat pedal...')));
  if (i.plug === 'toneking') sec('In the room', row('Amp shown', 'Cream combo'));
  const end = $('div', 'lr-section'); end.append(wide(btn('Save player'), $('span', 'lr-grow'), btn('Remove...', () => { ST.over = 'ask'; cover(); }, 'lr-btn--danger' + (rec() ? ' is-disabled' : '')))); s.append(end); return s;
}
/* something of ours over a plugin: what is under it is the plugin's picture (S5) */
function cover() {
  for (const o of win.querySelectorAll('.rs-cover, .rs-floor')) o.remove(); for (const f of free()) if (f.el) f.el.innerHTML = use('plus', 12) + 'Add a player here'; if (!ST.over) return;
  const c = $('div', 'rs-cover'), s = $('div', 'rs-sheet'), a = $('div', 'rs-acts'), done = () => { ST.over = ''; cover(); }, p = ST.who && who(ST.who);
  if (ST.over === 'ask' && p) { s.append($('b', '', `Remove ${p.name}?`), $('p', '', `${p.name} and their instruments leave the band. Songs already recorded keep their takes.`)); a.append(btn('Cancel', done), btn('Remove', done, 'lr-btn--danger')); }
  else if (ST.over === 'add') {
    const f = free().find(x => x.id === ST.place) || free()[0]; c.classList.add('is-add'); s.classList.add('rs-add');
    if (f) f.el.innerHTML = 'Sam';
    if (f) pic.insertAdjacentHTML('beforeend', `<svg class="rs-floor" width="1500" height="900">${free().map(x => `<polygon points="${x.floor}" fill="rgba(90,170,200,.22)" stroke="${x === f ? '#4fb3d9' : 'rgba(180,200,210,.5)'}" stroke-width="${x === f ? 3 : 1}" stroke-linejoin="round"/>`).join('')}</svg>`);
    const tiles = [['drums_blue', 'Drums'], ['guitar_strat', 'Electric'], ['guitar_acoustic', 'Acoustic'], ['bass_pjbass', 'Bass'], ['keys', 'Keys'], ['vocals', 'Vocals']].map(([g, t]) => `<div class="tile${t === 'Electric' ? ' is-on' : ''}"><img alt="" src="../../Assets/${g}.png">${t}</div>`).join(''), fld = (l, v, k = 'lr-select') => `<label>${l}</label><span class="${k}">${v}</span>`;
    s.innerHTML = `<b>Add player</b><div class="cols"><div><label>New player</label><div class="tiles">${tiles}</div></div><div class="flds">${fld('Name', 'Sam', 'lr-field')}${fld('Input', SAM.ins[0].noinput ? SAM.later ? 'Choose later' : 'Choose an input' : SAM.ins[0].input)}${fld('Sound', 'Archetype Nolly X')}${fld('Headphones', 'Outputs 11 + 12')}<p>${f ? `Stands at: <b>${f.name}</b>${ST.place === f.id && Q.get('open') !== 'add' ? '' : ''}` : '<b>Not in the room:</b> every place is taken. Sam still plays, hears and records as normal.'}</p></div></div>`;
    const inp = s.querySelectorAll('.lr-select')[0]; inp.id = 'inp'; inp.onclick = e => { e.stopPropagation(); menu(inp, [...['Input 6', 'Input 7', 'Input 8'].map(n => [n, '', () => { SAM.ins[0].input = n; SAM.ins[0].noinput = 0; cover(); }]), ['Choose later', '', () => { SAM.later = 1; SAM.ins[0].noinput = 1; cover(); }]]); };
    a.append(btn('Cancel', done), btn('Add Sam', () => { ST.over = ''; if (f) { ST.sam = 1; ST.place = f.id; SAM.at = f.name; SAM.x6 = f.x; SAM.y6 = f.y; } else ST.band = 'nine'; ST.state = ''; build(); open('sam'); }, 'is-on'));
  } else return;
  s.append(a); c.append(s); (ST.over === 'add' ? stage : win).append(c);
}
window.LR = { ST, open, close, fits, add, setState: v => { ST.state = v; build(); }, setSize: v => { ST.size = v; build(); }, setBand: v => { ST.band = v; ST.sam = 0; build(); } };
build();
