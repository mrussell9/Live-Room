/* The mockup of Design/03-stage.md revision S. Query, for pictures: ?bare=1&size=1440x900&who=mason&state=own&set=1&ins=1&still=1&open=ask|add */
const Q = new URLSearchParams(location.search), app = document.getElementById('app');
const $ = (tag, cls, text, attrs) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; for (const k in attrs || {}) e.setAttribute(k, attrs[k]); return e; };
const use = (id, s = 14) => `<svg width="${s}" height="${s}" aria-hidden="true"><use href="#i-${id}"/></svg>`;
const clamp = (v, a = 0, b = 1) => Math.min(b, Math.max(a, v));
const put = (e, x, y, w, h) => { e.style.left = x + 'px'; e.style.top = y + 'px'; if (w != null) e.style.width = w + 'px'; if (h != null) e.style.height = h + 'px'; };

/* the plugins as measured: their shape, and whether they can be resized (Tests/plugin_embed.py) */
const PLUG = {
  toneking: { name: 'Tone King Imperial MKII X', w: 1024, h: 782, max: 2 }, nolly: { name: 'Archetype Nolly X', w: 1024, h: 782, max: 2 }, darkglass: { name: 'Darkglass Ultimate', w: 1024, h: 782, max: 2 },
  mantra: { name: 'Mantra', w: 1280, h: 770, max: 2 }, sd3: { name: 'Superior Drummer 3', w: 1190, h: 805, max: 1, fixed: 1 },
};
const BAND = [
  { id: 'yash', name: 'Yash', type: 'guitar', x: 110, y: 812, hit: [0, 430, 350, 380], lvl: .8, at: 'Front left', ins: [{ name: 'Electric', plug: 'toneking', preset: 'Default', input: 'Input 1' }, { name: 'Acoustic', pic: 'guitar_acoustic', say: 'plays', input: 'Input 8', standby: 1 }] },
  { id: 'john', name: 'John', type: 'bass', x: 425, y: 618, hit: [325, 375, 180, 240], lvl: .83, at: 'Back left', ins: [{ name: 'Bass', plug: 'darkglass', preset: 'Default', input: 'Input 3' }] },
  { id: 'ana', name: 'Ana', type: 'vocals', x: 548, y: 842, hit: [480, 300, 130, 530], lvl: .85, at: 'Front middle left', ins: [{ name: 'Vocals', plug: 'mantra', preset: 'Default', input: 'Input 5' }] },
  { id: 'mason', name: 'Mason', type: 'drums', x: 750, y: 612, hit: [610, 290, 270, 270], lvl: .9, at: 'Drum riser', ins: [{ name: 'Drums', plug: 'sd3', preset: 'Dry Yamaha Rock', edited: 1, input: 'Drum module', kit: 1 }] },
  { id: 'ben', name: 'Ben', type: 'vocals', x: 952, y: 842, hit: [890, 300, 130, 530], lvl: .62, at: 'Front middle right', ins: [{ name: 'Vocals', pic: 'vocals', say: 'sings', input: 'Input 6' }] },
  { id: 'priya', name: 'Priya', type: 'keys', x: 1072, y: 572, hit: [980, 455, 190, 100], lvl: 0, at: 'Back right', warn: 1, ins: [{ name: 'Keys', pic: 'keys', mute: 1, input: 'USB keyboard' }] },
  { id: 'zoe', name: 'Zoe', type: 'guitar', x: 1203, y: 604, hit: [1160, 400, 90, 195], lvl: .7, at: 'Middle right', warn: 1, ins: [{ name: 'Acoustic', pic: 'guitar_acoustic', say: 'plays', input: 'Input 4', deaf: 1 }] },
  { id: 'lee', name: 'Lee', type: 'guitar', x: 1300, y: 812, hit: [1160, 430, 340, 370], lvl: .81, at: 'Front right', ins: [{ name: 'Electric', plug: 'nolly', preset: 'Default', input: 'Input 2' }] },
];
const STATES = [['', 'Playing'], ['loading', 'Loading'], ['failed', 'Failed'], ['missing', 'Missing'], ['own', 'In its own window'], ['take', 'Recording'], ['left', 'Not being recorded']];
const ST = { size: Q.get('size') || '1440x900', who: Q.get('who'), state: Q.get('state') || '', set: Q.get('set') === '1', still: Q.get('still') === '1', ins: +(Q.get('ins') || 0), over: Q.get('open') || '' };
const who = id => BAND.find(p => p.id === id), cur = () => who(ST.who).ins[ST.ins] || who(ST.who).ins[0];
for (const p of BAND) { p.vol = .75; p.mute = 0; }
let win, stage, view, room, pic, screen, head, body, inn, line, helpEl, thin, full, seen = {}, timer = 0;

function help(name, say, acts) {
  helpEl.textContent = ''; helpEl.append($('span', 'lr-help__name', name), $('span', '', say || ''));
  for (const [k, t] of acts || []) { const a = $('span', 'lr-help__act', k + ' '); a.append($('span', '', t)); helpEl.append(a); }
  const r = $('span', 'lr-help__right'); r.append($('span', '', 'All changes saved'), $('span', 'lr-key', '?')); helpEl.append(r);
}
const tells = (e, f) => { e.addEventListener('pointerenter', () => help(...f())); e.addEventListener('focus', () => help(...f())); return e; };
const homeHelp = () => help('The room.', '', [['Click', 'a player to open their sound']]);
const btn = (html, f, cls) => { const b = $('button', 'lr-btn ' + (cls || '')); b.innerHTML = html; if (f) b.onclick = f; return b; };
const dot = k => `<i class="lr-dot lr-dot--${k}"></i>`;
const meter = l => `<div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i><i class="lr-meter__ch" style="--lvl:${l};--peak:${l ? l + .07 : 0}"></i></div>`;

/* ------------------------------------------------------------------ the window */
function build() {
  const [W, H] = ST.size.split('x').map(Number); clearTimeout(timer); app.textContent = ''; document.body.classList.toggle('is-bare', Q.get('bare') === '1');
  const bar = $('div', 'mk-bar'); bar.append($('b', '', 'A player\'s real plugin in the Stage: interactive mockup'));
  const group = (title, list, now, go) => { const s = $('span', '', title + ' '); for (const [v, t] of list) { const b = btn(t, () => { go(v); build(); }, v === now ? 'is-on' : ''); s.append(b); } bar.append(s); };
  group('Window', [['1240x660', '1240 x 660'], ['1440x900', '1440 x 900'], ['1920x1080', '1920 x 1080']], ST.size, v => { ST.size = v; });
  group('Plugin', STATES, ST.state, v => { ST.state = v; if (!ST.who) ST.who = 'yash'; });
  group('Motion', [[false, 'Slides'], [true, 'Reduce Motion: fades']], ST.still, v => { ST.still = v; });
  app.append(bar, $('div', 'mk-note', 'Click a player, a name tag or an entry in the strip. The plugins are pictures: their own knobs do not turn here. Whole room or Escape goes back. Remove in Player settings and Add player show how something opens over a plugin.'));
  win = $('div', 'mk-win lr'); win.style.width = W + 'px'; win.style.height = H + 'px'; app.append(win);
  const rec = ST.state === 'take' || ST.state === 'left';
  win.insertAdjacentHTML('beforeend', `<div class="lr-bar lr-bar--shell"><span class="lr-lights"><i></i><i></i><i></i></span><svg class="mk-logo" viewBox="0 0 18 18" style="fill:none"><rect x="1.5" y="1.5" width="15" height="15" rx="3" stroke="#e8e8e8" stroke-width="1.6"/><circle cx="9" cy="9" r="3" fill="#e5533d"/></svg>
    <div class="lr-tabs"><div class="lr-tab is-current">Stage</div><div class="lr-tab">Mixes</div><div class="lr-tab">Studio</div></div><span class="lr-grow"></span>${rec ? '<span class="lr-status" style="color:#ff6a5a"><i class="lr-dot lr-dot--bad"></i>Recording 0:42</span>' : ''}
    <span class="lr-status"><i class="lr-dot lr-dot--ok"></i>UMC1820 &middot; 48 kHz &middot; 5.8 ms</span><span class="lr-status" style="gap:3px">${use('phone')}3</span><span class="lr-sep"></span>
    <span class="lr-bar__label">Output</span><div style="width:132px;padding-right:8px"><div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i><i class="lr-meter__ch" style="--lvl:.74;--peak:.86"></i><i class="lr-meter__ch" style="--lvl:.70;--peak:.84"></i></div></div>
    <div class="lr-fader lr-fader--h" style="width:76px;--pos:.79"><i class="lr-fader__cap"></i></div><span class="lr-field lr-field--num" style="width:62px">&#8722;3.0<span class="lr-field__unit">dB</span></span><span class="lr-sep"></span><span class="lr-btn lr-btn--icon lr-btn--flat" style="margin-right:6px">${use('gear', 16)}</span></div>
    <div class="lr-bar"><button class="lr-btn" id="add">${use('plus')}Add player</button><span class="lr-sep"></span><span class="lr-btn lr-btn--icon">${use('prev')}</span><span class="lr-select" style="width:170px">2 &nbsp;Quiet 8856</span><span class="lr-btn">Next: 3 &nbsp;Harbour lights${use('next', 12)}</span><span class="lr-sep"></span>
    <span class="lr-btn lr-btn--icon is-on">${use('click')}</span><span class="lr-field lr-field--num" style="width:74px">120.0<span class="lr-field__unit">bpm</span></span><span class="lr-select" style="width:58px">4/4</span><span class="lr-btn">Tap</span><span class="lr-grow"></span>
    <span class="lr-bar__label">Song</span><span class="lr-select" style="width:150px">Quiet 8856</span><span class="lr-btn lr-btn--l lr-btn--rec" style="padding:0 14px;min-width:132px;font-size:13px">${rec ? 'Stop' : use('rec', 12) + 'Record take'}</span></div>`);
  win.querySelector('#add').onclick = () => { close(); ST.over = 'add'; cover(); };
  stage = $('div', 'rs-stage' + (ST.still ? ' is-still' : '')); win.append(stage);
  view = $('div', 'rs-view'); room = $('div', 'rs-room'); pic = $('div', 'rs-pic'); pic.innerHTML = '<img src="img/stage-r-home.jpg" alt="The room, with everyone\'s gear">'; room.append(pic); view.append(room);
  full = $('div', 'rs-strip'); thin = $('div', 'rs-thin', null, { role: 'group', 'aria-label': 'The band' });
  for (const p of BAND) {
    const over = on => { p.hitEl.classList.toggle('is-hover', on); p.tag.classList.toggle('is-hover', on); p.big.classList.toggle('is-hover', on); if (!on && !ST.who) homeHelp(); }, i = p.ins[0];
    p.hitEl = $('button', 'rs-hit', '', { tabindex: -1, 'aria-label': p.name }); p.tag = $('button', 'rs-tag'); p.tag.append($('span', '', p.name)); if (p.warn) p.tag.append($('i', 'lr-dot lr-dot--warn'));
    p.big = $('button', 'rs-ent'); p.big.innerHTML = `<h5>${p.name}${p.warn ? '<i class="lr-dot lr-dot--warn" style="margin-left:6px"></i>' : ''}<small>Mix</small></h5>` + p.ins.map(q => `<div class="r"><i class="rs-live" style="${q.standby ? 'background:none;box-shadow:inset 0 0 0 1px #777' : ''}"></i><span class="n">${q.name}</span><span class="lr-lb lr-lb--mute">M</span>${meter(q.standby ? 0 : p.lvl)}</div>`).join('');
    p.small = $('button', 'rs-ent'); p.small.innerHTML = `<span class="n">${p.name}</span>${p.warn ? dot('warn') : ''}<span class="lr-lb lr-lb--mute">M</span>${meter(p.lvl)}`;
    for (const e of [p.tag, p.big, p.small]) e.style.setProperty('--lr-id', `var(--lr-id-${p.type})`);
    for (const e of [p.hitEl, p.tag, p.big]) { e.onclick = () => open(p.id); e.addEventListener('pointerenter', () => over(true)); e.addEventListener('pointerleave', () => over(false)); tells(e, () => [p.name + '\'s ' + i.name.toLowerCase() + (i.plug ? ',' : '.'), i.plug ? 'through ' + PLUG[i.plug].name + '.' : '', [['Click', 'open it'], ['Drag', 'move ' + p.name + ' to another place']]]); }
    p.small.onclick = () => open(p.id); tells(p.small, () => [p.name + '.', p.warn ? 'Something needs fixing.' : '', [['Click', 'go to ' + p.name]]]);
    p.ms = [p.big.querySelector('.lr-lb'), p.small.querySelector('.lr-lb')]; for (const m of p.ms) m.onclick = e => { e.stopPropagation(); mute(p); };
    room.append(p.hitEl, p.tag); full.append(p.big); thin.append(p.small);
  }
  screen = $('div', 'rs-screen', null, { role: 'region' }); head = $('div', 'rs-head', null, { role: 'toolbar' }); line = $('div', 'rs-line'); inn = $('div', 'rs-in'); body = $('div', 'rs-body'); inn.append(body); screen.append(head, line, inn);
  stage.append(view, full, screen, thin); helpEl = $('div', 'lr-help'); win.append(helpEl); homeHelp();
  const rw = W, rh = view.clientHeight, s = Math.max(rw / 1500, rh / 900), ox = (rw - 1500 * s) / 2, oy = (rh - 900 * s) * .72; pic.style.transform = `translate(${ox}px,${oy}px) scale(${s})`;
  for (const p of BAND) { const [x, y, w, h] = p.hit, top = Math.max(1, oy + y * s); put(p.hitEl, Math.max(1, ox + x * s), top, w * s, Math.min(h * s, rh - top - 2)); put(p.tag, clamp(ox + p.x * s, 40, rw - 40), Math.min(oy + p.y * s, rh - 26)); }
  const now = ST.who; ST.who = null; stage.classList.add('is-now'); if (now) open(now, true); cover(); void win.offsetWidth; setTimeout(() => stage.classList.remove('is-now'), 30);
}
function mute(p) { p.mute = !p.mute; for (const m of p.ms) m.classList.toggle('is-on', p.mute); if (ST.who) drawHead(); }

/* ------------------------------------------------------------------ opening, going on, going back */
function open(id, quiet) {
  const first = !ST.who, p = who(id); if (ST.who === id) return;
  clearTimeout(timer); ST.who = id; ST.last = id; if (!quiet) ST.ins = 0; ST.over = quiet ? ST.over : '';
  for (const q of BAND) q.small.classList.toggle('is-sel', q.id === id), q.big.classList.toggle('is-sel', q.id === id);
  for (const q of BAND) { const d = q.small.querySelector('.lr-dot--bad'); if (d) d.remove(); }
  if (cur().plug && (ST.state === 'failed' || ST.state === 'missing')) p.small.querySelector('.n').insertAdjacentHTML('afterend', dot('bad')), p.small.querySelector('.lr-meter__ch').style.cssText = '--lvl:0;--peak:0';
  stage.classList.add('is-open'); if (!first || quiet) stage.classList.add('is-there'); screen.setAttribute('aria-label', p.name); head.setAttribute('aria-label', p.name);
  draw(!quiet); help(p.name + '.', cur().plug ? PLUG[cur().plug].name + '.' : '', [['Whole room, top left', 'back to the band']]);
  if (first && !quiet) timer = setTimeout(() => stage.classList.add('is-there'), ST.still ? 200 : 250);
}
function close() {
  if (!ST.who) return; clearTimeout(timer); ST.who = null; ST.over = ''; cover(); stage.classList.remove('is-open', 'is-there'); for (const q of BAND) { q.small.classList.remove('is-sel'); q.big.classList.remove('is-sel'); } homeHelp(); who(ST.last).tag.focus({ preventScroll: true });
}
document.addEventListener('keydown', e => { if (e.key === 'Escape') { if (ST.over) { ST.over = ''; cover(); } else close(); } });

/* ------------------------------------------------------------------ the header */
function fits() {                                        // the plugin in the space: its own shape, never past its largest size
  const g = PLUG[cur().plug], W = body.clientWidth, H = body.clientHeight, k = Math.min(g.max, W / g.w, H / g.h); return { g, k, w: Math.round(g.w * k), h: Math.round(g.h * k), W, H };
}
function drawHead() {
  const p = who(ST.who), i = cur(), W = win.clientWidth, wide = W >= 1400, rec = ST.state === 'take' || ST.state === 'left', plug = i.plug && PLUG[i.plug]; head.textContent = '';
  const sel = (label, t, width, extra, off) => { const s = $('span', 'lr-select' + (off ? ' is-disabled' : ''), null, { tabindex: 0 }); s.style.width = width + 'px'; s.append($('b', '', t)); if (extra) s.append($('i', '', extra)); return tells(s, () => [label + '.', label === 'Plugin' ? 'What makes ' + p.name + '\'s sound.' : t + (extra ? ', ' + extra : '') + '.', [['Click', 'choose another']]]); };
  head.append(tells(btn(use('prev', 12) + 'Whole room', close), () => ['Whole room.', 'Back to the whole band.', [['Click', 'go back']]]));
  const w = $('div', 'rs-who'); w.style.setProperty('--lr-id', `var(--lr-id-${p.type})`); w.append($('span', '', p.name)); if (p.ins.length === 1) w.append($('em', '', i.name)); head.append(w);
  if (p.ins.length > 1) { const t = $('span', 'lr-btngroup rs-tabs'); p.ins.forEach((q, n) => t.append(tells(btn((q.standby ? dot('none') : q.plug && (ST.state === 'failed' || ST.state === 'missing') ? dot('bad') : dot('ok')) + q.name, () => { ST.ins = n; draw(); }, q === i ? 'is-on' : ''), () => [q.name + ',', q.standby ? 'on standby.' : 'live.', [['Click', 'show it here' + (q.standby ? ' (it does not go live)' : '')]]]))); head.append(t); }
  if (i.standby) head.append($('span', 'lr-bar__label', 'Standby'), tells(btn('Make live', () => { for (const q of p.ins) q.standby = q !== i; build(); }, rec ? 'is-disabled' : ''), () => ['Make live.', 'The ' + i.name.toLowerCase() + ' sounds instead of the ' + p.ins.find(q => !q.standby).name.toLowerCase() + '.', [['Click', 'make it live']]]));
  head.append(sel('Plugin', plug ? plug.name : 'No plugin', wide ? 190 : 140, '', rec));
  const ok = plug && !['loading', 'failed', 'missing'].includes(ST.state);
  if (plug) head.append(sel(i.kit ? 'Kit' : 'Preset', i.preset, wide ? 176 : 130, i.edited ? 'edited' : '', rec || !ok));
  if (ok) { const k = ST.state === 'own' ? 1 : fits().k, pc = plug.fixed && k < .995 ? ' &middot; ' + Math.round(k * 100) + ' %' : ''; head.append(tells(btn(use('window') + (wide || pc ? 'Own window' + pc : ''), () => { ST.state = ST.state === 'own' ? '' : 'own'; build(); }, ST.state === 'own' ? 'is-on' : ''), () => ['Own window.', pc ? plug.name + ' cannot be made smaller, so it is drawn at ' + Math.round(k * 100) + ' % here.' : '', [['Click', 'open it full size'], ['Cmd Return', '']]])); }
  head.append($('span', 'lr-grow'), tells(btn(use('hp') + 'Mix', null, 'lr-btn--flat'), () => [p.name + '\'s mix.', 'What ' + p.name + ' hears.', [['Click', 'open it on the Mixes tab']]]), $('span', 'lr-sep'));
  if (wide) head.append($('span', 'lr-bar__label', 'In the Main mix'));
  const m = $('button', 'lr-lb lr-lb--mute' + (p.mute ? ' is-on' : ''), 'M'), f = $('div', 'lr-fader lr-fader--h rs-vol', null, { role: 'slider', tabindex: 0, 'aria-label': p.name + ' in the Main mix' }), v = $('span', 'lr-field lr-field--num'); v.style.width = '62px'; f.append($('i', 'lr-fader__cap')); m.onclick = () => mute(p);
  const show = () => { f.style.setProperty('--pos', p.vol); const d = (p.vol - .75) * 48; v.textContent = (d > 0.05 ? '+' : '') + d.toFixed(1).replace('-', '−') + ' dB'; }; show();
  f.onpointerdown = e => { f.setPointerCapture(e.pointerId); f.onpointermove = k => { const r = f.getBoundingClientRect(); p.vol = clamp((k.clientX - r.left) / r.width); show(); }; f.onpointerup = () => { f.onpointermove = null; }; };
  tells(m, () => ['Mute.', 'Nobody hears ' + p.name + '\'s ' + i.name.toLowerCase() + '.', [['Click', 'mute']]]); tells(f, () => ['In the Main mix.', 'How loud ' + p.name + '\'s ' + i.name.toLowerCase() + ' is in the Main mix. Headphones have their own mixes.', [['Drag', 'set it']]]);
  const fix = p.id === 'priya' && !i.plug ? '' : i.deaf || ST.state === 'left' ? dot('warn') : '';
  head.append(m, f, v, $('span', 'lr-sep'), tells(btn(fix + (wide ? 'Player settings' : use('gear')), () => { ST.set = !ST.set; draw(); }, ST.set ? 'is-on' : ''), () => ['Player settings.', 'Name, place, instruments and input.', [['Click', ST.set ? 'close' : 'open']]]));
}

/* ------------------------------------------------------------------ the body */
function draw(moving) {
  const p = who(ST.who), i = cur(), st = i.plug ? ST.state : ST.state === 'take' ? 'take' : '', name = i.plug && PLUG[i.plug].name, inst = p.name + '\'s ' + i.name.toLowerCase();
  body.textContent = ''; while (inn.children.length > 1) inn.lastChild.remove(); if (ST.set || !i.plug) inn.append(settings(p, i));
  line.hidden = st !== 'left'; line.style.display = st === 'left' ? '' : 'none'; line.innerHTML = dot('warn') + `<span>${inst} is not being recorded: no input chosen.</span>`;
  const msg = (h, t, small, ...acts) => { const m = $('div', 'rs-msg'); m.append($('h3', '', h), $('p', '', t)); if (small) m.append($('small', '', small)); if (acts.length) { const a = $('div', 'rs-acts'); a.append(...acts); m.append(a); } body.append(m); };
  if (!i.plug) plain(p, i);
  else if (st === 'loading') msg(name + ' is loading.', 'It sounds as soon as it is ready.');
  else if (st === 'failed') msg(inst + ' is silent.', name + ' could not be loaded.', 'The plugin did not start.', btn('Choose it again', null, 'is-on'), btn('Choose another...'));
  else if (st === 'missing') msg(inst + ' is silent.', name + ' is not installed on this Mac. Install it and open Live Room again, and it comes back with its settings.', '', btn('Choose another...'));
  else if (st === 'own') msg(name + ' is open in its own window.', 'Close that window to have it here again.', '', btn('Bring it to the front', null, 'is-on'), btn('Show it here', () => { ST.state = ''; build(); }));
  else {
    const { w, h, W, H } = fits(), b = $('div', 'rs-plug'); put(b, Math.round((W - w) / 2), Math.round((H - h) / 2), w, h); body.append(b);
    const img = $('img', '', null, { alt: name, src: '../../build-art/rig-plugins/' + i.plug + '.png' }); img.onerror = () => { img.remove(); b.classList.add('is-box'); b.textContent = name; }; b.append(img);
    if (moving && !seen[i.plug]) { b.style.visibility = 'hidden'; const m = $('div', 'rs-msg'); m.append($('p', '', name)); body.append(m); setTimeout(() => { b.style.visibility = ''; m.remove(); }, 520); } seen[i.plug] = 1;     // the first time there is no picture yet
  }
  drawHead();
}
function plain(p, i) {
  const n = $('div', 'np'), a = $('div', 'np-pic'), s = $('div', 'np-side'), list = $('div', 'np-list'), acts = $('div', 'rs-acts'), rec = ST.state === 'take'; a.innerHTML = `<img alt="" src="../../Assets/${i.pic}.png">`;
  s.append($('h3', '', i.mute ? p.name + '\'s keys make no sound yet.' : `${p.name} ${i.say} straight into the room.`), $('p', '', i.mute ? 'They send notes, and a plugin turns notes into sound.' : 'The sound goes from the audio interface to the headphones and the recording as it is. A plugin can add to it.'));
  const row = (ok, l, v, where) => { const r = $('button', 'np-row' + (ok === 'warn' ? ' is-warn' : '')); r.innerHTML = dot(ok) + `<span>${l}</span>${v}`; list.append(tells(r, () => [l + '.', '', [['Click', where]]])); };
  row('ok', 'Input', `<b>Plugged into ${i.input}</b>`, 'Input, in Player settings');
  row(i.mute || i.standby ? 'none' : 'ok', 'Signal', i.standby ? '<b style="color:var(--lr-text-2)">On standby: silent</b>' : i.mute ? '<b style="color:var(--lr-text-2)">Nothing is coming in yet. Play something.</b>' : meter(p.lvl), 'their input');
  row(i.deaf ? 'warn' : 'ok', 'Headphones', i.deaf ? '<b>No headphones chosen</b>' : '<b>Hears through Outputs 5 + 6</b>', 'Hears through, on the Mixes tab');
  row(i.mute ? 'warn' : i.standby ? 'none' : 'ok', 'Take', i.mute ? '<b>Only its notes: there is no sound to record</b>' : i.standby ? '<b style="color:var(--lr-text-2)">Not recorded while on standby</b>' : `<b>${rec ? 'Being recorded' : 'Will be recorded'}</b>`, 'what decides it');
  acts.append(btn('Choose a plugin...', null, (i.mute ? 'is-on' : '') + (rec ? ' is-disabled' : '')), btn(`Open ${p.name}'s mix`)); s.append(list, acts); n.append(a, s); body.append(n);
}
function settings(p, i) {
  const s = $('div', 'rs-set'), row = (l, v, kind = 'lr-select') => { const r = $('div', 'lr-row'); r.append($('label', '', l), $('span', kind, v)); return r; }, sec = (t, ...n) => { const d = $('div', 'lr-section'); d.append($('div', 'lr-section__title', t), ...n); s.append(d); }, wide = (...b) => { const r = $('div', 'lr-row'); r.append(...b); return r; };
  sec('Player', row('Name', p.name, 'lr-field'), row('Stands at', p.at));
  sec('Instruments', ...p.ins.map(q => row(q.name, q.standby ? 'Standby' : 'Live')), wide(btn(use('plus') + 'Add instrument or microphone', null, 'lr-btn--flat')));
  sec(i.name, row('Name', i.name, 'lr-field'), row(i.kit || i.mute ? 'MIDI from' : 'Input', i.input)); if (i.kit) sec('Kit setup', wide(btn('Drum pads...'), btn('Hi-hat pedal...')));
  if (i.plug === 'toneking') sec('In the room', row('Amp shown', 'Cream combo'));
  const end = $('div', 'lr-section'); end.append(wide(btn('Save player'), $('span', 'lr-grow'), btn('Remove...', () => { ST.over = 'ask'; cover(); }, 'lr-btn--danger'))); s.append(end); return s;
}
/* something of ours over a plugin: what is under it is the plugin's picture (S5) */
function cover() {
  const was = stage.querySelector('.rs-cover'); if (was) was.remove(); if (!ST.over) return;
  const c = $('div', 'rs-cover'), s = $('div', 'rs-sheet'), a = $('div', 'rs-acts'), done = () => { ST.over = ''; cover(); }, p = ST.who && who(ST.who);
  if (ST.over === 'ask' && p) { s.append($('b', '', `Remove ${p.name}?`), $('p', '', `${p.name} and their instruments leave the band. Songs already recorded keep their takes.`)); a.append(btn('Cancel', done), btn('Remove', done, 'lr-btn--danger')); }
  else if (ST.over === 'add') { s.append($('b', '', 'Add player'), $('p', '', 'The whole room is back, so that the new player\'s place can be seen. (The sheet itself is as built.)')); a.append(btn('Cancel', done)); }
  else return;
  s.append(a); c.append(s); stage.append(c);
}
window.LR = { ST, open, close, fits, setState: v => { ST.state = v; build(); }, setSize: v => { ST.size = v; build(); } };
build();
