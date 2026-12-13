#!/usr/bin/env python3
"""Builds Design/mockups/studio.html (the Studio main window mockups).

The output is static HTML/CSS with inline SVG and no script. This generator exists only so that the
eight screens share one shell, one set of drawn waveforms and one track list. Run:  python3 build-studio.py
"""
import math, random, os

HERE = os.path.dirname(os.path.abspath(__file__))
U = 30            # waveform units per bar in the shared drawings
END = 49          # the song ends at the start of bar 49

# ------------------------------------------------------------------ drawn audio
SECTIONS = [(1, 5, .34), (5, 13, .55), (13, 21, .9), (21, 29, .6), (29, 37, .96), (37, 45, .8), (45, 49, .5)]

def level(bar):
    for a, b, l in SECTIONS:
        if a <= bar < b:
            if a == 45:
                return l * (1 - (bar - 45) / 4.4)
            return l
    return 0.0

def amp(kind, bar, r):
    """Amplitude 0..1 of one source at a position in bars (1-based, fractional)."""
    beat = (bar - 1) * 4
    fb = beat % 1
    ib = int(beat) % 4
    lv = level(bar)
    n = r.random()
    if kind == 'drums':
        hit = math.exp(-fb * 5.5) * (1.0 if ib in (0, 2) else .88)
        hat = .3 * math.exp(-((beat * 2) % 1) * 4)
        return min(1, lv * (hit * (.8 + .2 * n) + hat * n) + .02)
    if kind == 'kick':
        on = ib in (0, 2) or (ib == 3 and fb > .5 and int(bar) % 2 == 0)
        f = fb if not (ib == 3 and fb > .5) else fb - .5
        return (min(1, (.55 + .45 * lv) * math.exp(-f * 9) * (.85 + .15 * n)) if on else .012 * n) if lv else 0
    if kind == 'snare':
        on = ib in (1, 3)
        return (min(1, (.5 + .5 * lv) * math.exp(-fb * 7) * (.8 + .2 * n)) if on and bar >= 5 else .02 * n) if lv else 0
    if kind == 'oh':
        crash = 0
        for a, b, l in SECTIONS:
            if a <= bar < a + 1.5 and a > 1:
                crash = .7 * math.exp(-(bar - a) * 2.2)
        return min(1, lv * (.28 + .3 * math.exp(-((beat * 2) % 1) * 3)) * (.5 + .5 * n) + crash * (.6 + .4 * n))
    if kind == 'bass':
        f = (beat * (1 if lv > .8 else .5)) % 1
        return min(1, lv * (.62 + .3 * math.exp(-f * 2.5)) * (.82 + .18 * n))
    if kind in ('gtr', 'gtrdry'):
        f = (bar % 1)
        chug = .55 + .45 * math.exp(-((beat * 2) % 1) * 2.2) if lv < .7 else .85 + .15 * math.exp(-f * 2)
        k = .75 if kind == 'gtrdry' else 1
        return min(1, k * lv * chug * (.6 + .4 * n))
    if kind in ('vox', 'voxdry', 'dbl'):
        if bar < 5 or 37 <= bar < 45:
            return .012 * n if kind != 'dbl' else 0
        if kind == 'dbl' and not (13 <= bar < 21 or 29 <= bar < 37):
            return 0
        ph = (bar - 1) % 2
        if ph > 1.55:
            return .015 * n
        syl = .45 + .55 * abs(math.sin(beat * 2.9 + int(bar) * 1.7))
        k = .8 if kind != 'vox' else 1
        return min(1, k * (lv * .85 + .1) * syl * (.45 + .55 * n) * min(1, ph * 6 + .2))
    if kind.startswith('solo'):
        if not 37 <= bar < 45:
            return 0
        s = int(kind[4:])
        note = (beat * (2 if (int(bar) + s) % 3 else 1)) % 1
        bend = .5 + .5 * abs(math.sin(bar * (1.3 + s * .37) + s))
        gap = .05 if (int(beat + s) % 7 == 6) else 1
        return min(1, (.5 + .45 * bend) * (.55 + .45 * math.exp(-note * 1.6)) * (.7 + .3 * n) * gap)
    return 0

def wave_path(kind, a=1, b=END, seed=1):
    r = random.Random(hash((kind, seed)) & 0xffff)
    top, bot = [], []
    x0, x1 = int((a - 1) * U), int((b - 1) * U)
    for x in range(x0, x1 + 1):
        v = amp(kind, 1 + x / U, r)
        top.append('%d %d' % (x, round(50 - v * 47)))
        bot.append('%d %d' % (x, round(50 + v * (.8 + .2 * r.random()) * 47)))
    return 'M' + 'L'.join(top) + 'L' + 'L'.join(reversed(bot)) + 'Z'

def notes_path():
    r = random.Random(7)
    d = []
    for bar in range(1, END):
        lv = level(bar)
        x = (bar - 1) * U
        for b in range(4):
            bx = x + b * U / 4
            if b in (0, 2): d.append('M%.1f 78h2.6v7h-2.6z' % bx)
            if b in (1, 3) and bar >= 5: d.append('M%.1f 58h2.6v7h-2.6z' % bx)
            row = 22 if lv > .8 else 36
            d.append('M%.1f %dh2v6h-2z' % (bx, row))
            d.append('M%.1f %dh2v6h-2z' % (bx + U / 8, row))
        if bar in (5, 13, 21, 29, 37, 45): d.append('M%.1f 8h3.4v7h-3.4z' % x)
        if bar % 4 == 0:
            for k in range(4): d.append('M%.1f %dh2v6h-2z' % (x + U * .5 + k * U / 8, 46 + (k % 2) * 6))
    return ''.join(d)

WAVES = [('drums', 1, END, 1), ('kick', 1, END, 1), ('snare', 1, END, 1), ('oh', 1, END, 1), ('bass', 1, END, 1),
         ('gtr', 1, END, 1), ('gtrdry', 1, END, 2), ('vox', 1, END, 1), ('voxdry', 1, END, 2), ('dbl', 1, END, 3),
         ('solo1', 37, 45, 1), ('solo2', 37, 45, 2), ('solo3', 37, 45, 3)]

ICONS = '''
<symbol id="i-gear" viewBox="0 0 16 16"><circle cx="8" cy="8" r="5.6" fill="none" stroke="currentColor" stroke-width="2.6" stroke-dasharray="2.3 2.1"/><circle cx="8" cy="8" r="3.6" fill="none" stroke="currentColor" stroke-width="2.2"/></symbol>
<symbol id="i-phone" viewBox="0 0 16 16"><path d="M5 1h6a1 1 0 0 1 1 1v12a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V2a1 1 0 0 1 1-1zm.5 2v9h5V3zM7 13v1h2v-1z" fill-rule="evenodd"/></symbol>
<symbol id="i-play" viewBox="0 0 16 16"><path d="M4 2.5v11l9-5.5z"/></symbol>
<symbol id="i-stop" viewBox="0 0 16 16"><rect x="3.5" y="3.5" width="9" height="9"/></symbol>
<symbol id="i-rec" viewBox="0 0 16 16"><circle cx="8" cy="8" r="5"/></symbol>
<symbol id="i-start" viewBox="0 0 16 16"><path d="M3 3h2v10H3zM13 3v10L6 8z"/></symbol>
<symbol id="i-loop" viewBox="0 0 16 16"><path d="M5 4h6a3 3 0 0 1 3 3v2a3 3 0 0 1-3 3H7v2L4 11.2 7 8.5v2h4a1.5 1.5 0 0 0 1.5-1.5V7A1.5 1.5 0 0 0 11 5.5H5A1.5 1.5 0 0 0 3.5 7v1H2V7a3 3 0 0 1 3-3z"/></symbol>
<symbol id="i-click" viewBox="0 0 16 16"><path d="M6 2h4l3 12H3zm.9 1.5L5 12h6L9.1 3.5zM7.4 10l3.9-6 1 .7L8.6 10z" fill-rule="evenodd"/></symbol>
<symbol id="i-snap" viewBox="0 0 16 16"><path d="M3 2h3v6a2 2 0 0 0 4 0V2h3v6A5 5 0 0 1 3 8zm0 0h3v2H3zm7 0h3v2h-3z" fill-rule="evenodd"/></symbol>
<symbol id="i-prev" viewBox="0 0 16 16"><path d="M10 3 5 8l5 5V3z"/></symbol>
<symbol id="i-next" viewBox="0 0 16 16"><path d="m6 3 5 5-5 5V3z"/></symbol>
<symbol id="i-plus" viewBox="0 0 16 16"><path d="M7.2 3h1.6v4.2H13v1.6H8.8V13H7.2V8.8H3V7.2h4.2z"/></symbol>
<symbol id="i-minus" viewBox="0 0 16 16"><path d="M3 7.2h10v1.6H3z"/></symbol>
<symbol id="i-pointer" viewBox="0 0 16 16"><path d="M4 1.5v12l3-3 2 4.5 1.8-.8-2-4.4H13z"/></symbol>
<symbol id="i-split" viewBox="0 0 16 16"><path d="M7.3 1h1.4v14H7.3zM2 5l4 3-4 3zm12 0v6l-4-3z"/></symbol>
<symbol id="i-range" viewBox="0 0 16 16"><path d="M2 2h4v1.5H4.8v9H6V14H2v-1.5h1.2v-9H2zm8 0h4v1.5h-1.2v9H14V14h-4v-1.5h1.2v-9H10zM6.5 5.5h3v5h-3z"/></symbol>
<symbol id="i-pencil" viewBox="0 0 16 16"><path d="M11.2 1.8 14.2 4.8 5.6 13.4 2 14l.6-3.6zM10.1 4.3 11.7 5.9 12.4 5.2 10.8 3.6z" fill-rule="evenodd"/></symbol>
<symbol id="i-eraser" viewBox="0 0 16 16"><path d="M9.5 2.2 14 6.7 7.6 13H14v1.5H5.2L2 11.3zM4.2 11.3 6 13.1l1.6-1.6L5.8 9.7z" fill-rule="evenodd"/></symbol>
<symbol id="i-punch" viewBox="0 0 16 16"><path d="M2 3h1.6v10H2zm10.4 0H14v10h-1.6z"/><circle cx="8" cy="8" r="2.8"/></symbol>
<symbol id="i-follow" viewBox="0 0 16 16"><path d="M10.5 2H12v12h-1.5zM2 7.2h4.6V4.6L10 8l-3.4 3.4V8.8H2z"/></symbol>
<symbol id="i-fit" viewBox="0 0 16 16"><path d="M2 3h1.5v10H2zm10.5 0H14v10h-1.5zM5 7.2h6v1.6H5zM6.6 5.2v5.6L4 8zm2.8 0L12 8l-2.6 2.8z"/></symbol>
<symbol id="i-rows" viewBox="0 0 16 16"><path d="M2 2.5h12v2.4H2zm0 4.3h12v2.4H2zm0 4.3h12v2.4H2z"/></symbol>
<symbol id="i-pleft" viewBox="0 0 16 16"><path d="M2 3h12v10H2zm1.4 1.4v7.2h3V4.4z" fill-rule="evenodd"/><path d="M3.4 4.4h3v7.2h-3z" opacity=".55"/></symbol>
<symbol id="i-pright" viewBox="0 0 16 16"><path d="M2 3h12v10H2zm7.6 1.4v7.2h3V4.4z" fill-rule="evenodd"/><path d="M9.6 4.4h3v7.2h-3z" opacity=".55"/></symbol>
<symbol id="i-pbottom" viewBox="0 0 16 16"><path d="M2 3h12v10H2zm1.4 5.6v3h9.2v-3z" fill-rule="evenodd"/><path d="M3.4 8.6h9.2v3H3.4z" opacity=".55"/></symbol>
<symbol id="i-layers" viewBox="0 0 16 16"><path d="M2 3h12v2.6H2zm0 3.9h12v2.2H2zm0 3.5h12v2.6H2z" opacity=".5"/><path d="M2 3h7v2.6H2zm7 3.9h5v2.2H9zm-7 3.5h4v2.6H2z"/></symbol>
<symbol id="i-curve" viewBox="0 0 16 16"><path d="M1.5 12 5 5.5l4 4L14 3.4" fill="none" stroke="currentColor" stroke-width="1.5"/><rect x="3.6" y="4.1" width="2.8" height="2.8"/><rect x="7.6" y="8.1" width="2.8" height="2.8"/></symbol>
<symbol id="i-search" viewBox="0 0 16 16"><path d="M7 2a5 5 0 0 1 4 8l3.2 3.2-1.1 1.1L9.9 11A5 5 0 1 1 7 2zm0 1.5a3.5 3.5 0 1 0 0 7 3.5 3.5 0 0 0 0-7z" fill-rule="evenodd"/></symbol>
<symbol id="i-speaker" viewBox="0 0 16 16"><path d="M2 6h3l4-3.4v10.8L5 10H2zm9.2-.9a4 4 0 0 1 0 5.8l-.9-1a2.7 2.7 0 0 0 0-3.8z"/></symbol>
<symbol id="i-folder" viewBox="0 0 16 16"><path d="M2 3.5h4.4L8 5.2h6V13H2z"/></symbol>
<symbol id="i-grip" viewBox="0 0 16 16"><path d="M5 4h2v2H5zm4 0h2v2H9zM5 7h2v2H5zm4 0h2v2H9zm-4 3h2v2H5zm4 0h2v2H9z"/></symbol>
<symbol id="i-down" viewBox="0 0 16 16"><path d="M3.5 6h9L8 11z"/></symbol>
<symbol id="i-up" viewBox="0 0 16 16"><path d="M3.5 10.5h9L8 5.5z"/></symbol>
<symbol id="i-more" viewBox="0 0 16 16"><path d="M3 4l4 4-4 4V4zm6 0l4 4-4 4V4z"/></symbol>
<symbol id="i-flag" viewBox="0 0 16 16"><path d="M3 2h1.4v12H3zm2.4.6H13l-2.2 2.8L13 8.2H5.4z"/></symbol>
'''

def defs():
    s = ['<svg width="0" height="0" style="position:absolute" aria-hidden="true"><defs>', ICONS]
    for kind, a, b, seed in WAVES:
        s.append('<path id="w-%s" d="%s"/>' % (kind, wave_path(kind, a, b, seed)))
    s.append('<path id="n-drums" d="%s"/>' % notes_path())
    s.append('</defs></svg>')
    return ''.join(s)

def ic(name, size=14):
    return '<svg width="%d" height="%d"><use href="#i-%s"/></svg>' % (size, size, name)

# ------------------------------------------------------------------ styles
CSS = r'''
/* Mockup scaffolding (mk-): not part of the design. */
html, body { margin: 0; background: #060606; }
body { padding: 24px 0 80px; }
.mk-cap { width: 1440px; margin: 44px auto 10px; font-size: 13px; color: var(--lr-text-2); line-height: 1.45; }
.mk-cap b { color: var(--lr-text-1); font-weight: 600; }
.mk-cap:first-of-type { margin-top: 0; }
.mk-screen { width: 1440px; height: 900px; margin: 0 auto; position: relative; display: flex; flex-direction: column; overflow: hidden; outline: 1px solid #333; }
.mk-macbar { height: 24px; flex: none; display: flex; align-items: center; padding: 0 14px; background: #1d1d1d; color: #e8e8e8; font-size: 13px; border-bottom: 1px solid #000; }
.mk-macbar > span { padding: 0 9px; height: 22px; display: flex; align-items: center; }
.mk-macbar > span.app { font-weight: 600; }
.mk-macbar .right { margin-left: auto; color: #cfcfcf; }
.mk-window { flex: 1; display: flex; flex-direction: column; min-height: 0; }
.mk-logo { width: 18px; height: 18px; margin: 0 10px 0 70px; flex: none; }
.mk-master { display: flex; align-items: center; gap: 6px; }
.mk-master__meter { width: 132px; padding-right: 8px; }
.mk-master__meter .lr-scale { margin-top: 3px; }
.mk-board { width: 1440px; margin: 0 auto; position: relative; background: var(--lr-bg-1); outline: 1px solid #333; overflow: hidden; }
.mk-x2 { zoom: 2; }
.mk-tag { position: absolute; font-size: 11px; color: var(--lr-text-1); white-space: nowrap; line-height: 1.3; }
.mk-tag small { display: block; font-size: 11px; color: var(--lr-text-3); }
.mk-tag b { font-weight: 600; }
.mk-lead { position: absolute; background: var(--lr-text-3); }
.mk-zone { position: absolute; border: 1px dashed var(--lr-text-1); background: color-mix(in srgb, var(--lr-text-1) 10%, transparent); }
.mk-ph { flex: 1; display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 4px; color: var(--lr-text-off); font-size: 11px;
  background: repeating-linear-gradient(135deg, var(--lr-bg-1) 0 10px, var(--lr-bg-2) 10px 20px); }
.mk-ph b { font-size: 12px; font-weight: 600; color: var(--lr-text-3); }
.mk-cursor { position: absolute; z-index: 9; color: var(--lr-text-1); filter: drop-shadow(0 0 1px #000) drop-shadow(0 0 1px #000); }

/* ============ Studio (st-): proposed additions to the component set ============ */
.st-body { flex: 1; display: flex; min-height: 0; }
.st-centre { flex: 1; display: flex; flex-direction: column; min-width: 0; background: var(--lr-bg-1); }
.st-side { flex: none; width: 240px; }
.st-side--l { border-right: 1px solid var(--lr-line); }
.st-side--r { border-left: 1px solid var(--lr-line); }

/* toolbar */
.st-bar { padding-left: 0; gap: 3px; }
.st-bar .lr-sep { margin: 0 5px; }
.st-songs { align-self: stretch; }
.st-songs .lr-tab { font-size: var(--lr-fs-m); padding: 0 10px; gap: 6px; }
.st-songs .lr-tab:first-child { border-left: 0; }
.st-songs .lr-tab--btn { padding: 0 6px; color: var(--lr-text-2); }
.st-x { font-size: 13px; line-height: 1; color: var(--lr-text-3); }
.st-lcd { display: flex; align-items: stretch; height: var(--lr-h-l); background: var(--lr-bg-0); border: 1px solid var(--lr-line-soft); border-radius: var(--lr-r); flex: none; }
.st-lcd > span { display: flex; align-items: baseline; padding: 0 8px; line-height: 24px; border-left: 1px solid var(--lr-line-soft); white-space: nowrap; }
.st-lcd > span:first-child { border-left: 0; }
.st-lcd__big { font-size: var(--lr-fs-counter); font-weight: var(--lr-fw-med); color: var(--lr-text-1); justify-content: flex-end; }
.st-lcd__big--2 { color: var(--lr-text-2); }
.st-lcd__val { font-size: var(--lr-fs-l); font-weight: var(--lr-fw-med); color: var(--lr-text-1); }
.st-lcd__val small { font-size: var(--lr-fs-s); font-weight: 400; color: var(--lr-text-3); margin-left: 3px; }
.st-lcd.is-rec .st-lcd__big { color: var(--lr-rec); }
.st-lcd .is-disabled { color: var(--lr-text-off); }

/* arrange */
.st-arr { flex: 1; display: flex; flex-direction: column; min-height: 0; --hw: 268px; }
.st-arr__top { display: flex; height: 50px; flex: none; border-bottom: 1px solid var(--lr-line); }
.st-arr__mid { display: flex; flex: 1; min-height: 0; overflow: hidden; }
.st-arr__pin { display: flex; flex: none; border-top: 1px solid var(--lr-line); }
.st-arr__bot { display: flex; height: 12px; flex: none; border-top: 1px solid var(--lr-line); background: var(--lr-bg-2); }
.st-corner { width: var(--hw); flex: none; background: var(--lr-bg-3); border-right: 1px solid var(--lr-line); display: flex; flex-direction: column; }
.st-corner__a { height: 34px; display: flex; align-items: center; gap: 4px; padding: 0 6px; }
.st-corner__b { height: 16px; display: flex; align-items: center; gap: 4px; padding: 0 6px; font-size: var(--lr-fs-s); color: var(--lr-text-3); background: var(--lr-bg-2); border-top: 1px solid var(--lr-line-soft); }
.st-corner__b svg { color: var(--lr-text-2); }
.st-heads { width: var(--hw); flex: none; background: var(--lr-bg-1); border-right: 1px solid var(--lr-line); overflow: hidden; }
.st-vs { width: 10px; flex: none; background: var(--lr-bg-2); border-left: 1px solid var(--lr-line); position: relative; }
.st-vs i, .st-hs i { position: absolute; background: var(--lr-bg-5); border-radius: 2px; }
.st-vs i { left: 2px; right: 2px; }
.st-hs { flex: 1; position: relative; }
.st-hs i { top: 2px; bottom: 2px; }

/* ruler: bars (20) / time (14) / markers (16) */
.st-ruler { flex: 1; position: relative; overflow: hidden; background: var(--lr-bg-2); }
.st-ruler__bars { position: absolute; left: 0; right: 0; top: 0; height: 20px; background: var(--lr-bg-3);
  background-image: repeating-linear-gradient(90deg, var(--lr-tick) 0 1px, transparent 1px var(--pw)); background-size: 100% 4px; background-repeat: repeat-x; background-position: var(--x0) 16px; }
.st-ruler__time { position: absolute; left: 0; right: 0; top: 20px; height: 14px; border-top: 1px solid var(--lr-line-soft); }
.st-ruler__mk { position: absolute; left: 0; right: 0; top: 34px; height: 16px; border-top: 1px solid var(--lr-line-soft); }
.st-bn { position: absolute; top: 0; height: 20px; border-left: 1px solid var(--lr-tick); padding: 5px 0 0 3px; font-size: var(--lr-fs-scale); line-height: 1; color: var(--lr-text-2); }
.st-tn { position: absolute; top: 0; height: 13px; border-left: 1px solid var(--lr-line-soft); padding: 2px 0 0 3px; font-size: var(--lr-fs-scale); line-height: 1; color: var(--lr-text-3); }
.st-marker { position: absolute; top: 1px; height: 14px; display: flex; align-items: center; padding: 0 5px 0 4px; font-size: var(--lr-fs-s); line-height: 1; color: var(--lr-text-1); background: var(--lr-bg-4); border-left: 2px solid var(--lr-lit); border-radius: 0 var(--lr-r) var(--lr-r) 0; white-space: nowrap; }
.st-loop { position: absolute; top: 0; height: 6px; background: var(--lr-tick); }
.st-loop.is-on { background: var(--lr-lit); }
.st-loop::before, .st-loop::after { content: ""; position: absolute; top: 0; width: 2px; height: 11px; background: inherit; }
.st-loop::before { left: 0; } .st-loop::after { right: 0; }
.st-punch { position: absolute; bottom: 0; height: 4px; background: var(--lr-rec-dim); }
.st-punch.is-on { background: var(--lr-rec); }
.st-punch::before, .st-punch::after { content: ""; position: absolute; bottom: 0; width: 2px; height: 9px; background: inherit; }
.st-punch::before { left: 0; } .st-punch::after { right: 0; }
.st-ph { position: absolute; top: 0; bottom: 0; width: 1px; background: var(--lr-text-1); z-index: 6; }
.st-ph--cap::before { content: ""; position: absolute; left: -5px; top: 9px; border-top: 8px solid var(--lr-text-1); border-left: 5.5px solid transparent; border-right: 5.5px solid transparent; }
.st-ph.is-rec { background: var(--lr-rec); }
.st-ph.is-rec::before { border-top-color: var(--lr-rec); }

/* lanes */
.st-lanes { flex: 1; position: relative; overflow: hidden; background-color: var(--lr-bg-0);
  background-image: repeating-linear-gradient(90deg, var(--lr-bg-3) 0 1px, transparent 1px var(--ps)), repeating-linear-gradient(90deg, var(--lr-bg-1) 0 1px, transparent 1px var(--pw));
  background-position: var(--x0) 0; }
.st-lane { position: relative; border-bottom: 1px solid var(--lr-bg-3); }
.st-lane--folder { background: color-mix(in srgb, var(--lr-bg-2) 70%, transparent); }
.st-lane--sub { border-bottom-color: var(--lr-bg-2); background: color-mix(in srgb, var(--lr-bg-1) 55%, transparent); }
.st-lane.is-sel { background: color-mix(in srgb, var(--lr-lit) 4%, transparent); }
.st-lane.is-rec { background: var(--lr-rec-wash); }
.st-lane--bus { background: repeating-linear-gradient(135deg, transparent 0 6px, color-mix(in srgb, var(--lr-bg-2) 60%, transparent) 6px 7px); }
.st-band { position: absolute; top: 0; bottom: 0; z-index: 5; pointer-events: none; }
.st-band--loop { background: color-mix(in srgb, var(--lr-lit) 5%, transparent); border-left: 1px solid color-mix(in srgb, var(--lr-lit) 22%, transparent); border-right: 1px solid color-mix(in srgb, var(--lr-lit) 22%, transparent); }
.st-band--sel { background: var(--lr-sel-fill); border-left: 1px solid var(--lr-sel); border-right: 1px solid var(--lr-sel); }
.st-band--punch { background: color-mix(in srgb, var(--lr-rec) 6%, transparent); border-left: 1px solid var(--lr-rec-dim); border-right: 1px solid var(--lr-rec-dim); }
.st-ov { position: absolute; height: 3px; background: var(--lr-id); opacity: .8; }

/* clips */
.st-clip { --body: color-mix(in srgb, var(--lr-id) 24%, var(--lr-bg-0)); position: absolute; top: 1px; bottom: 1px; display: flex; flex-direction: column; background: var(--body); border-radius: var(--lr-r); overflow: hidden; box-shadow: inset 0 0 0 1px color-mix(in srgb, var(--lr-id) 45%, var(--lr-bg-0)); }
.st-clip__head { height: 13px; flex: none; display: flex; align-items: center; gap: 4px; padding: 0 4px; font-size: var(--lr-fs-s); line-height: 13px; font-weight: var(--lr-fw-med); color: var(--lr-text-on-lit); background: var(--lr-id); white-space: nowrap; overflow: hidden; }
.st-clip__head small { font-size: var(--lr-fs-s); font-weight: 400; opacity: .7; }
.st-clip__wave { flex: 1 1 0; min-height: 0; width: 100%; height: 100%; color: var(--lr-id); }
.st-clip--notes .st-clip__wave { color: color-mix(in srgb, var(--lr-id) 70%, var(--lr-text-1)); }
.st-clip.is-sel { --body: color-mix(in srgb, var(--lr-id) 38%, var(--lr-bg-0)); box-shadow: inset 0 0 0 1px var(--lr-sel); }
.st-clip.is-sel .st-clip__head { background: color-mix(in srgb, var(--lr-id) 80%, var(--lr-text-1)); }
.st-clip.is-muted { --body: var(--lr-bg-1); box-shadow: inset 0 0 0 1px var(--lr-bg-4); }
.st-clip.is-muted .st-clip__head { background: var(--lr-bg-4); color: var(--lr-text-3); }
.st-clip.is-muted .st-clip__wave { color: var(--lr-text-off); }
.st-clip.is-rec { --body: var(--lr-rec-dim); box-shadow: inset 0 0 0 1px var(--lr-rec); border-radius: var(--lr-r) 0 0 var(--lr-r); }
.st-clip.is-rec .st-clip__head { background: var(--lr-rec); color: #fff; }
.st-clip.is-rec .st-clip__wave { color: color-mix(in srgb, var(--lr-rec) 60%, var(--lr-text-1)); }
.st-clip.is-unused { --body: var(--lr-bg-1); box-shadow: inset 0 0 0 1px var(--lr-bg-3); }
.st-clip.is-unused .st-clip__wave { color: color-mix(in srgb, var(--lr-id) 38%, var(--lr-bg-1)); }
.st-clip--take { border-radius: 0; }
.st-clip__badge { position: absolute; left: 3px; bottom: 3px; height: 14px; display: flex; align-items: center; gap: 3px; padding: 0 4px; font-size: var(--lr-fs-s); color: var(--lr-text-1); background: color-mix(in srgb, var(--lr-bg-0) 80%, transparent); border-radius: var(--lr-r); }
.st-fade { position: absolute; top: 13px; bottom: 0; }
.st-fade svg { width: 100%; height: 100%; }
.st-fade path:first-child { fill: color-mix(in srgb, var(--lr-bg-0) 62%, transparent); }
.st-fade path:last-child { fill: none; stroke: var(--lr-text-1); stroke-width: 1; vector-effect: non-scaling-stroke; }
.st-h { position: absolute; width: 7px; height: 7px; background: var(--lr-text-1); border: 1px solid var(--lr-bg-0); border-radius: 1px; z-index: 3; }
.st-gain { position: absolute; left: 0; right: 0; height: 1px; background: color-mix(in srgb, var(--lr-text-1) 55%, transparent); z-index: 2; }
.st-gainh { position: absolute; z-index: 3; height: 13px; display: flex; align-items: center; padding: 0 4px; font-size: var(--lr-fs-s); color: var(--lr-text-on-lit); background: var(--lr-text-1); border: 1px solid var(--lr-bg-0); border-radius: var(--lr-r); transform: translate(-50%, -50%); white-space: nowrap; }
.st-xf { position: absolute; top: 14px; bottom: 1px; width: 7px; margin-left: -3px; z-index: 3; background: linear-gradient(to top right, transparent 46%, var(--lr-text-1) 47% 53%, transparent 54%), linear-gradient(to bottom right, transparent 46%, var(--lr-text-1) 47% 53%, transparent 54%); opacity: .8; }
.st-auto { position: absolute; inset: 0; width: 100%; height: 100%; overflow: visible; }
.st-auto polyline { fill: none; stroke: var(--lr-id); stroke-width: 1.5; }
.st-auto rect { fill: var(--lr-bg-0); stroke: var(--lr-id); stroke-width: 1.5; }
.st-auto rect.is-sel { fill: var(--lr-text-1); stroke: var(--lr-sel); }
.st-auto line { stroke: var(--lr-bg-4); stroke-width: 1; stroke-dasharray: 2 3; }
.st-ascale { position: absolute; left: 3px; font-size: var(--lr-fs-scale); line-height: 1; color: var(--lr-text-3); z-index: 2; }

/* track headers: one compact strip that reflows with height */
.st-th { position: relative; display: flex; flex-direction: column; background: var(--lr-bg-2); border-bottom: 1px solid var(--lr-line); border-left: 3px solid var(--lr-id); padding: 0 16px 0 calc(5px + var(--d, 0) * 12px); overflow: hidden; }
.st-th__r { display: flex; align-items: center; gap: 4px; flex: 1 1 0; min-height: 0; min-width: 0; }
.st-th__name { font-size: var(--lr-fs-m); font-weight: var(--lr-fw-bold); color: var(--lr-text-1); white-space: nowrap; flex: none; max-width: 100%; overflow: hidden; text-overflow: ellipsis; }
.st-th__sub { font-size: var(--lr-fs-s); color: var(--lr-text-3); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; flex: 1 1 0; min-width: 0; margin-left: 2px; }
.st-th .lr-lbs { flex: none; }
.st-th .lr-fader--h { flex: 1 1 40px; min-width: 30px; }
.st-th .lr-pan { flex: 0 0 26px; }
.st-th__pv { flex: 0 0 22px; font-size: var(--lr-fs-s); color: var(--lr-text-3); }
.st-th .lr-meter { position: absolute; right: 4px; top: 8px; bottom: 3px; height: auto; }
.st-th .lr-meter__clip { top: -5px; height: 3px; }
.st-th .lr-select, .st-insp .lr-select, .st-bar .lr-select { white-space: nowrap; overflow: hidden; }
.st-th--folder { background: var(--lr-bg-3); }
.st-th--sub { background: var(--lr-bg-1); border-bottom-color: var(--lr-bg-3); }
.st-th--sub .st-th__name { font-weight: var(--lr-fw-med); font-size: var(--lr-fs-s); }
.st-th.is-sel { background: var(--lr-bg-4); box-shadow: inset 0 0 0 1px var(--lr-sel); }
.st-th.is-muted .st-th__name, .st-th.is-muted .lr-meter { opacity: .45; }
.st-th.is-rec { background: linear-gradient(var(--lr-rec-wash), var(--lr-rec-wash)), var(--lr-bg-2); }
.st-th--pin { background: var(--lr-bg-3); border-bottom: 0; }
.st-mini { display: inline-flex; align-items: center; justify-content: center; gap: 2px; height: var(--lr-h-s); min-width: var(--lr-h-s); padding: 0 3px; flex: none; font: var(--lr-fw-med) var(--lr-fs-s)/1 var(--lr-font); color: var(--lr-text-2); background: var(--lr-bg-4); border: 1px solid var(--lr-line-ctl); border-radius: var(--lr-r); white-space: nowrap; }
.st-mini.is-on { background: var(--lr-lit); color: var(--lr-text-on-lit); }
.st-mini.is-disabled { background: var(--lr-bg-3); color: var(--lr-text-off); }
.st-mini--flat { background: none; border-color: transparent; }
.st-take { display: inline-flex; align-items: center; flex: none; }
.st-take .lr-select { width: 66px; border-radius: 0; margin: 0 -1px; }

/* inspector and browser */
.st-insp .lr-section { padding: 4px 8px 6px; }
.st-insp .lr-row > label { flex-basis: 58px; }
.st-insp .lr-row { min-height: 20px; }
.st-insp .lr-slot { height: 19px; }
.st-idplate { border-top: 3px solid var(--lr-id); background: var(--lr-bg-3); padding: 5px 8px 6px; border-bottom: 1px solid var(--lr-line-soft); }
.st-idplate .st-th__name { font-size: var(--lr-fs-l); }
.st-count { margin-left: auto; font-weight: 400; color: var(--lr-text-3); }
.st-slot__r { margin-left: auto; display: inline-flex; align-items: center; gap: 4px; color: var(--lr-text-3); flex: none; }
.st-sw { display: flex; gap: 2px; }
.st-sw i { width: 16px; height: 16px; border-radius: var(--lr-r); background: var(--c); border: 1px solid var(--lr-line-ctl); }
.st-sw i.is-on { box-shadow: 0 0 0 1px var(--lr-bg-2), 0 0 0 2px var(--lr-text-1); }
.st-note { background: var(--lr-bg-0); border: 1px solid var(--lr-line-soft); border-radius: var(--lr-r); padding: 4px 6px; font-size: var(--lr-fs-s); line-height: 1.4; color: var(--lr-text-2); min-height: 34px; }
.st-search { display: flex; align-items: center; gap: 5px; margin: 6px 8px; }
.st-search .lr-field { flex: 1; color: var(--lr-text-3); gap: 5px; }
.st-br__g { display: flex; align-items: center; gap: 5px; height: 20px; padding: 0 8px; font-size: var(--lr-fs-s); font-weight: var(--lr-fw-bold); color: var(--lr-text-2); background: var(--lr-bg-3); border-top: 1px solid var(--lr-line-soft); border-bottom: 1px solid var(--lr-line-soft); }
.st-br__i { display: flex; align-items: center; gap: 6px; height: 20px; padding: 0 8px 0 19px; font-size: var(--lr-fs-m); color: var(--lr-text-1); white-space: nowrap; }
.st-br__i small { margin-left: auto; font-size: var(--lr-fs-s); color: var(--lr-text-3); }
.st-br__i.is-selected { background: var(--lr-sel-row); }
.st-br__i i { width: 3px; height: 12px; background: var(--lr-id); flex: none; margin-left: -8px; }
.st-drag { position: absolute; z-index: 8; display: flex; align-items: center; gap: 5px; height: 20px; padding: 0 8px; font-size: var(--lr-fs-m); color: var(--lr-text-1); background: var(--lr-bg-5); border: 1px solid var(--lr-sel); border-radius: var(--lr-r); box-shadow: 0 6px 16px rgba(0,0,0,.5); opacity: .92; }

/* lower zone */
.st-lz { flex: none; display: flex; flex-direction: column; border-top: 1px solid var(--lr-line); background: var(--lr-bg-2); }
.st-lz__bar { height: var(--lr-h); flex: none; display: flex; align-items: center; background: var(--lr-bg-3); padding-right: 6px; gap: 6px; font-size: var(--lr-fs-s); color: var(--lr-text-3); }
.st-lz.is-open .st-lz__bar { border-bottom: 1px solid var(--lr-line); }
.st-lz__bar .lr-tab { gap: 6px; }
.st-lz__bar .lr-tab:first-child { border-left: 0; }
.st-lz__div { height: 5px; flex: none; background: var(--lr-bg-3); border-bottom: 1px solid var(--lr-line); display: flex; justify-content: center; align-items: center; }
.st-lz__div i { width: 28px; height: 1px; background: var(--lr-tick); }
.st-tabkey { font-size: var(--lr-fs-scale); color: var(--lr-text-3); }

/* empty song */
.st-first { position: absolute; inset: 0; display: flex; align-items: center; justify-content: center; }
.st-first__in { display: flex; flex-direction: column; align-items: center; gap: 10px; text-align: center; padding: 22px 28px; }
.st-first__who { display: flex; gap: 14px; margin-top: 8px; font-size: var(--lr-fs-s); color: var(--lr-text-2); }
.st-first__who span { display: inline-flex; align-items: center; gap: 5px; }
.st-first__who i { width: 3px; height: 12px; background: var(--lr-id); }
.st-countin { position: absolute; z-index: 7; display: flex; align-items: baseline; gap: 10px; padding: 8px 16px; background: var(--lr-bg-3); border: 1px solid var(--lr-rec); border-radius: var(--lr-r-l); box-shadow: 0 6px 16px rgba(0,0,0,.5); color: var(--lr-text-1); font-size: var(--lr-fs-m); }
'''

# ------------------------------------------------------------------ revision 2 (2026-12-13): stage 4 as it will be built
# The lower zone's Song mixer and Effects panel are drawn with the strip and panel code of studio-lower.gen.py,
# so the two mockups cannot disagree.
import importlib.util, sys
_spec = importlib.util.spec_from_file_location('studiolower', os.path.join(HERE, 'studio-lower.gen.py'))
low = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(low)     # (it also writes studio-lower.html, as running it does)

CSS2 = r'''
.mk-tag, .mk-tag small { font-size: 12px; }
.st-songs .lr-tab { white-space: nowrap; }
.st-rec { white-space: nowrap; gap: 6px; padding: 0 8px 0 6px; }
.st-rec span { font: var(--lr-fw-med) var(--lr-fs-s)/1 var(--lr-font); color: var(--lr-text-1); }
.st-rec.is-on span { color: #fff; }
.st-sign { display: inline-flex; align-items: center; gap: 5px; height: 22px; padding: 0 6px; font-size: var(--lr-fs-s); color: var(--lr-warn); border: 1px solid color-mix(in srgb, var(--lr-warn) 45%, transparent); border-radius: var(--lr-r); white-space: nowrap; flex: none; }
.st-sign i { width: 6px; height: 6px; border-radius: 50%; background: var(--lr-warn); }
.st-th__read { font-size: var(--lr-fs-s); color: var(--lr-text-3); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; flex: 1 1 0; min-width: 0; }
.st-kept { display: inline-flex; align-items: center; height: var(--lr-h-s); padding: 0 5px; font: var(--lr-fw-med) var(--lr-fs-s)/1 var(--lr-font); color: var(--lr-text-2); background: none; border: 1px solid var(--lr-bg-5); border-radius: var(--lr-r); flex: none; white-space: nowrap; }
.st-kept.is-on { background: var(--lr-lit); color: var(--lr-text-on-lit); border-color: var(--lr-lit); }
.st-lanenote { position: absolute; left: 12px; top: 50%; transform: translateY(-50%); font-size: var(--lr-fs-s); color: var(--lr-text-3); white-space: nowrap; }
.st-insp { overflow: hidden; display: flex; flex-direction: column; }
.st-insp .lr-section { padding: 5px 8px 7px; }
.st-rd { display: flex; align-items: baseline; gap: 6px; min-height: 19px; font-size: var(--lr-fs-s); color: var(--lr-text-1); }
.st-rd > label { flex: 0 0 64px; color: var(--lr-text-3); }
.st-rd small { font-size: var(--lr-fs-s); color: var(--lr-text-3); }
.st-sent { font-size: var(--lr-fs-s); line-height: 1.4; color: var(--lr-text-2); margin: 2px 0 4px; }
.st-links { display: flex; flex-wrap: wrap; gap: 4px; margin-top: 4px; }
.st-links .lr-btn { height: 20px; padding: 0 6px; font-size: var(--lr-fs-s); }
.st-way { display: flex; align-items: center; gap: 6px; height: 20px; font-size: var(--lr-fs-s); color: var(--lr-text-1); }
.st-way i { width: 7px; height: 7px; border-radius: 50%; border: 1px solid var(--lr-text-2); flex: none; }
.st-way i.is-on { background: var(--lr-mon); border-color: var(--lr-mon); }
.st-way small { color: var(--lr-text-3); font-size: var(--lr-fs-s); }
.st-way .lr-btn { margin-left: auto; height: 18px; padding: 0 6px; font-size: var(--lr-fs-s); }
.st-lzbody { flex: 1; min-height: 0; overflow: hidden; display: flex; flex-direction: column; }
.st-lzbody .sl-strips { flex: 1; }
.st-lzbody .lr-plate { height: 54px; min-height: 54px; box-sizing: border-box; }
.st-lzbody .sl-folderstrip .sl-src { visibility: hidden; }
.st-lzbody .lr-plate__name { white-space: normal; display: -webkit-box; -webkit-line-clamp: 2; -webkit-box-orient: vertical; line-height: 1.15; }
.st-lzbody .sl-fxp { border-top: 0; flex: 1; height: auto !important; }
.st-lzbody .sl-fxp__grip { display: none; }
'''

# ------------------------------------------------------------------ shell pieces
def macbar():
    return ('<div class="mk-macbar"><span>&#63743;</span><span class="app">Live Room</span><span>File</span><span>Edit</span><span>View</span>'
            '<span>Track</span><span>Transport</span><span>Window</span><span>Help</span><span class="right lr-num">Sun 13 Dec&nbsp;&nbsp;20:14</span></div>')

def shell(rec=None, narrow=False, leftout=None):
    if rec:
        state = ('<span class="lr-status" style="gap:8px"><i class="lr-dot lr-dot--rec"></i><span class="lr-t1" style="font-weight:600">%s</span>'
                 '<span>Quiet 8856</span><span class="lr-t1 lr-num">%s</span></span>%s<span class="lr-btn">%sStop</span>' % (rec[0], rec[1], ('<span class="st-sign" style="margin-right:6px"><i></i>%s</span>' % leftout) if leftout else '', ic('stop', 12)))
    else:
        state = '<span class="lr-status"><i class="lr-dot"></i>Not recording</span>'
    engine = 'UMC1820 &middot; 48 kHz &middot; 5.8 ms' if not narrow else '48 kHz &middot; 5.8 ms'
    mw = 132 if not narrow else 96
    return ('<div class="lr-bar lr-bar--shell" style="position:relative;padding-left:0"><span class="lr-lights"><i></i><i></i><i></i></span>'
            '<svg class="mk-logo" viewBox="0 0 18 18"><rect x="1.5" y="1.5" width="15" height="15" rx="3" fill="none" stroke="#e8e8e8" stroke-width="1.6"/><circle cx="9" cy="9" r="3" fill="#e5533d"/></svg>'
            '<div class="lr-tabs"><div class="lr-tab">Stage</div><div class="lr-tab">Mixes</div><div class="lr-tab is-current">Studio</div></div><span class="lr-grow"></span>'
            + state + '<span class="lr-sep"></span><span class="lr-status"><i class="lr-dot lr-dot--ok"></i>' + engine + '</span>'
            '<span class="lr-sep"></span>'
            '<div class="mk-master"><span class="lr-bar__label">Output</span><div class="mk-master__meter" style="width:%dpx"><div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i>'
            '<i class="lr-meter__ch" style="--lvl:.74;--peak:.86"></i><i class="lr-meter__ch" style="--lvl:.70;--peak:.84"></i></div>'
            '<div class="lr-scale lr-scale--h"><span style="--at:0">60</span><span style="--at:.2">48</span><span style="--at:.4">36</span><span style="--at:.6">24</span><span style="--at:.8">12</span><span style="--at:1">0</span></div></div>'
            '<span class="lr-led lr-led--limit">Lim</span><div class="lr-fader lr-fader--h" style="width:%dpx;--pos:.79"><i class="lr-fader__cap"></i></div>'
            '<span class="lr-field lr-field--num" style="width:62px">&#8722;3.0<span class="lr-field__unit">dB</span></span></div>'
            '<span class="lr-sep"></span><span class="lr-btn lr-btn--icon lr-btn--flat">%s</span></div>') % (mw, 76 if not narrow else 56, ic('gear', 16))

def tbtn(icon, on=False, dis=False, cls='', big=False):
    c = 'lr-btn lr-btn--icon' + (' lr-btn--l' if big else '') + (' is-on' if on else '') + (' is-disabled' if dis else '') + (' ' + cls if cls else '')
    return '<span class="%s">%s</span>' % (c, ic(icon))

def toolbar(mode='play', bars='17.3', time='0:33.0', insp=False, brow=False, lz=False, narrow=False, loop=True, songs=2, tool='pointer', punch=False,
            target='Band', leftout=None):
    rec = mode in ('rec', 'countin')
    dis = ' is-disabled' if rec else ''
    sep = '<span class="lr-sep"></span>'
    h = ['<div class="lr-bar st-bar">']
    if narrow:
        h.append('<span class="lr-select%s" style="width:118px;margin-left:8px">Quiet 8856</span>' % dis)
    else:
        h.append('<div class="lr-tabs st-songs">')
        h.append('<div class="lr-tab is-current">Quiet 8856<span class="st-x">&times;</span></div>')
        if songs > 1:
            h.append('<div class="lr-tab"%s>Harbour lights</div>' % (' style="color:var(--lr-text-off)"' if rec else ''))
        h.append('<div class="lr-tab lr-tab--btn"%s>%s</div><div class="lr-tab lr-tab--btn"%s>%s</div></div>' % ((' style="color:var(--lr-text-off)"' if rec else ''), ic('plus', 12), (' style="color:var(--lr-text-off)"' if rec else ''), ic('down', 12)))
    h.append('<span style="width:5px"></span>')
    h.append('<span class="lr-bar__group">' + tbtn('start', big=True) + tbtn('stop', big=True)
             + tbtn('play', on=mode in ('play', 'rec'), cls='lr-btn--play', big=True)
             + '<span class="lr-btn lr-btn--l lr-btn--rec st-rec%s%s">%s<span>%s</span></span>' % (' is-on' if mode == 'rec' else '', ' is-pending' if mode == 'countin' else '', ic('rec'), target if narrow else 'Record take &middot; ' + target) + '</span>')
    if leftout and not rec:
        h.append('<span class="st-sign"><i></i>%s</span>' % leftout)
    h.append('<span style="width:3px"></span>')
    h.append('<div class="st-lcd%s"><span class="st-lcd__big" style="width:%dpx">%s</span>' % (' is-rec' if mode == 'rec' else '', 70 if narrow else 78, bars))
    if not narrow:
        h.append('<span class="st-lcd__big st-lcd__big--2" style="width:92px">%s</span>' % time)
    h.append('<span class="st-lcd__val%s">120.0<small>bpm</small></span><span class="st-lcd__val%s">4/4</span></div>' % (dis, dis))
    h.append(sep)
    h.append('<span class="lr-bar__group">' + tbtn('loop', on=loop and not rec) + tbtn('punch', on=punch) + tbtn('click', on=True) + '</span>')
    h.append('<span class="lr-select%s" style="width:%dpx;padding-left:6px">1 bar</span>' % (dis, 60 if narrow else 64))
    h.append(sep)
    h.append('<span class="lr-btngroup">' + ''.join(tbtn(t, on=(t == tool and not rec), dis=rec) for t in ('pointer', 'split')) + '</span>')
    h.append(sep)
    h.append(tbtn('snap', on=True) + '<span class="lr-select" style="width:92px;padding-left:6px">Auto &middot; beat</span>')
    h.append(tbtn('follow', on=True))
    h.append('<span class="lr-grow"></span>')
    if not narrow and not leftout:
        h.append('<span class="lr-btngroup">' + tbtn('minus') + tbtn('fit') + tbtn('plus') + '</span>')
        h.append(sep)
    h.append('<span class="lr-btngroup">' + tbtn('pleft', on=insp) + tbtn('pbottom', on=lz) + tbtn('pright', on=brow) + '</span>')
    h.append(sep)
    h.append('<span class="lr-btn%s">Export</span>' % dis)
    if narrow or leftout:
        h.append(tbtn('more', cls='lr-btn--flat'))
    h.append('</div>')
    return ''.join(h)

def key(k):
    return '<span class="lr-key">%s</span>' % k

def helpline(name, text, acts, right='All changes saved', msg=None, bad=None):
    h = ['<div class="lr-help"><span class="lr-help__name">%s</span><span>%s</span>' % (name, text)]
    for a in acts:
        held = a.startswith('*')
        if held: a = a[1:]
        k, g, d = a.split('|')
        h.append('<span class="lr-help__act%s">%s%s<span>%s</span></span>' % (' is-held' if held else '', key(k) if k else '', g, d))
    h.append('<span class="lr-help__right">')
    if bad: h.append('<span><i class="lr-dot lr-dot--bad" style="display:inline-block;margin-right:5px"></i>%s</span>' % bad)
    if msg: h.append('<span>%s</span>' % msg)
    h.append('<span>%s</span><span class="lr-key">?</span></span></div>' % right)
    return ''.join(h)

# ------------------------------------------------------------------ tracks
ID = {'d': 'var(--lr-id-drums)', 'g': 'var(--lr-id-guitar)', 'b': 'var(--lr-id-bass)', 'k': 'var(--lr-id-keys)', 'v': 'var(--lr-id-vocals)', 'o': 'var(--lr-id-other)', 'm': 'var(--lr-text-2)'}

def T(name, sub, c, h=44, d=0, kind='audio', clips=(), **kw):
    t = dict(name=name, sub=sub, c=c, h=h, d=d, kind=kind, clips=list(clips), mute=False, solo=False, arm=False, sel=False, rec=False,
             imp=False, vol=(.74, '&#8722;6.0'), lvl=(.6, .72), takes=0, auto=False, takes_open=False, subs=[], open=True,
             src='', clipl=False, band=None, dis=False, ov=[], kept=None, plays='', note='')
    t.update(kw)
    return t

def lb(letter, kind, on=False, cls=''):
    return '<span class="lr-lb lr-lb--%s%s%s">%s</span>' % (kind, ' is-on' if on else '', ' ' + cls if cls else '', letter)

def meter(t, off=False):
    l, p = t['lvl']
    if off or t['mute'] or t['imp']:
        return '<div class="lr-meter lr-meter--thin is-off"><i class="lr-meter__clip"></i><i class="lr-meter__ch"></i><i class="lr-meter__ch"></i></div>'
    return ('<div class="lr-meter lr-meter--thin"><i class="lr-meter__clip%s"></i><i class="lr-meter__ch" style="--lvl:%.2f;--peak:%.2f"></i>'
            '<i class="lr-meter__ch" style="--lvl:%.2f;--peak:%.2f"></i></div>') % (' is-on' if t['clipl'] else '', l, p, l * .94, p * .97)

def header(t, stopped=False, pin=False):
    """Stage 4's header: R M S (no I), the volume fader at medium height (the one control a track keeps on both its
    header and its Song mixer strip: open question 1), no pan (the Song mixer's), readings only at large height."""
    k = t['kind']
    size = 's' if t['h'] < 40 else 'm' if t['h'] < 62 else 'l'
    cls = ['st-th', 'st-th--' + size]
    if k == 'folder': cls.append('st-th--folder')
    if t['sel']: cls.append('is-sel')
    if t['mute'] or t['imp']: cls.append('is-muted')
    if t['rec']: cls.append('is-rec')
    if pin: cls.append('st-th--pin')
    dd = ' is-disabled' if t['dis'] else ''
    b = []
    if k in ('audio', 'midi', 'output'): b.append(lb('R', 'rec', t['arm'], 'is-disabled' if (t['dis'] and not t['arm']) else ''))
    b.append(lb('M', 'mute', t['mute'], 'is-implied' if t['imp'] else ''))
    if k != 'master': b.append(lb('S', 'solo', t['solo'], 'is-implied' if t.get('simp') else ''))
    else: b.append('<span style="width:18px"></span>')
    r1 = ['<div class="st-th__r">']
    if k == 'folder':
        r1.append('<span class="lr-chev%s" style="margin:0 2px 0 0"></span>' % (' lr-chev--open' if t['open'] else ''))
    r1.append('<span class="st-th__name">%s</span><span class="st-th__sub">%s</span>' % (t['name'], t['sub']))
    if t['band']:
        r1.append('<span class="st-take"><span class="st-mini%s">%s</span><span class="lr-select lr-select--s%s">%s</span><span class="st-mini%s">%s</span></span>' % (dd, ic('prev', 10), dd, t['band'], dd, ic('next', 10)))
    r1.append('<span class="lr-lbs">%s</span></div>' % ''.join(b))
    rows = [''.join(r1)]
    if size in ('m', 'l') and k != 'folder':
        r2 = ['<div class="st-th__r">']
        if k in ('audio', 'midi', 'output'):
            r2.append('<span class="st-mini%s%s">%s%s</span>' % (' is-on' if t['takes_open'] else '', dd if not t['takes'] else '', ic('layers', 12), t['takes'] if t['takes'] else ''))
        if t['kept']:
            r2.append('<span class="st-kept%s"%s>%s %s</span>' % (' is-on' if t.get('kept_open') else '', ' style="opacity:.4"' if t['note'] else '', '&#9662;' if t.get('kept_open') else '&#9656;', t['kept']))
        if k == 'midi':
            r2.append('<span class="st-th__read">%s</span>' % t['plays'])
        else:
            r2.append('<span class="st-mini%s">%s</span>' % (' is-on' if t['auto'] else '', ic('curve', 12)))
            r2.append('<div class="lr-fader lr-fader--h" style="--pos:%.3f"><i class="lr-fader__cap"></i></div>' % t['vol'][0])
            r2.append('<span class="lr-field lr-field--s lr-field--num" style="width:42px">%s</span>' % t['vol'][1])
        r2.append('</div>')
        rows.append(''.join(r2))
    if size == 'l' and t['src']:
        rows.append('<div class="st-th__r"><span class="st-th__read">%s</span></div>' % t['src'])
    out = '<div class="%s" style="height:%dpx;--lr-id:%s;--d:%d">%s%s</div>' % (' '.join(cls), t['h'], ID[t['c']], t['d'], ''.join(rows), meter(t, stopped) if k != 'folder' else '')
    for s in t['subs']:
        if 'head' in s:
            out += '<div class="st-th st-th--sub" style="height:%dpx;--lr-id:%s;--d:%d"><div class="st-th__r">%s</div></div>' % (s['h'], ID[t['c']], t['d'] + 1, s['head'])
        else:
            out += header(s, stopped)
    return out

class View:
    def __init__(self, ppb=18, start=1, pad=8):
        self.ppb, self.start, self.pad = ppb, start, pad
    def x(self, bar):
        return round((bar - self.start) * self.ppb + self.pad, 1)

def wave_svg(sym, a, b):
    return '<svg class="st-clip__wave" viewBox="%d 0 %d 100" preserveAspectRatio="none"><use href="#%s"/></svg>' % ((a - 1) * U, (b - a) * U, sym)

def clip(v, a, b, name, sym, h, cls='', extra='', sub=''):
    notes = sym.startswith('n-')
    head = '<div class="st-clip__head">%s%s</div>' % (name, ' <small>%s</small>' % sub if sub else '') if (h >= 40 and name) else ''
    return '<div class="st-clip%s%s" style="left:%.1fpx;width:%.1fpx">%s%s%s</div>' % (' st-clip--notes' if notes else '', ' ' + cls if cls else '', v.x(a), (b - a) * v.ppb - 1, head, wave_svg(sym, a, b), extra)

def lane(t, v):
    k = t['kind']
    cls = ['st-lane']
    if k == 'folder': cls.append('st-lane--folder')
    if k in ('bus', 'master'): cls.append('st-lane--bus')
    if t['sel']: cls.append('is-sel')
    if t['rec']: cls.append('is-rec')
    inner = []
    for c in t['clips']:
        a, b, name, sym = c[:4]
        o = c[4] if len(c) > 4 else {}
        cc = o.get('cls', '')
        if t['mute'] and 'is-rec' not in cc: cc += ' is-muted'
        inner.append(clip(v, a, b, name, sym, t['h'], cc.strip(), o.get('extra', ''), o.get('sub', '')))
    for i, (c, a, b) in enumerate(t['ov']):
        inner.append('<i class="st-ov" style="--lr-id:%s;left:%.1fpx;width:%.1fpx;top:%dpx"></i>' % (ID[c], v.x(a), (b - a) * v.ppb, 4 + i * 4))
    if t['note']:
        inner.append('<span class="st-lanenote">%s</span>' % t['note'])
    out = '<div class="%s" style="height:%dpx;--lr-id:%s">%s</div>' % (' '.join(cls), t['h'], ID[t['c']], ''.join(inner))
    for s in t['subs']:
        if 'lane' in s:
            out += '<div class="st-lane st-lane--sub" style="height:%dpx;--lr-id:%s">%s</div>' % (s['h'], ID[t['c']], s['lane'])
        else:
            out += lane(s, v)
    return out

def ruler(v, width, markers, loop=None, punch=None, ph=None, rec=False, every=4, tevery=8):
    nb = int(width / v.ppb) + 2
    h = ['<div class="st-ruler" style="--pw:%gpx;--x0:%gpx"><div class="st-ruler__bars">' % (v.ppb / (4 if v.ppb >= 48 else 1), v.pad)]
    for bar in range(v.start, v.start + nb):
        if (bar - 1) % every == 0:
            h.append('<span class="st-bn" style="left:%.1fpx">%d</span>' % (v.x(bar), bar))
    if loop:
        h.append('<i class="st-loop%s" style="left:%.1fpx;width:%.1fpx"></i>' % (' is-on' if loop[2] else '', v.x(loop[0]), (loop[1] - loop[0]) * v.ppb))
    h.append('</div><div class="st-ruler__time">')
    for bar in range(v.start, v.start + nb):
        if (bar - 1) % tevery == 0:
            s = (bar - 1) * 2
            h.append('<span class="st-tn" style="left:%.1fpx">%d:%02d</span>' % (v.x(bar), s // 60, s % 60))
    if punch:
        h.append('<i class="st-punch%s" style="left:%.1fpx;width:%.1fpx"></i>' % (' is-on' if punch[2] else '', v.x(punch[0]), (punch[1] - punch[0]) * v.ppb))
    h.append('</div><div class="st-ruler__mk">')
    for bar, name in markers:
        if bar >= v.start:
            h.append('<span class="st-marker" style="left:%.1fpx">%s</span>' % (v.x(bar), name))
    h.append('</div>')
    if ph is not None:
        h.append('<i class="st-ph st-ph--cap%s" style="left:%.1fpx"></i>' % (' is-rec' if rec else '', v.x(ph)))
    h.append('</div>')
    return ''.join(h)

MARKERS = [(1, 'Intro'), (5, 'Verse 1'), (13, 'Chorus'), (21, 'Verse 2'), (29, 'Chorus'), (37, 'Solo'), (45, 'Outro')]

def corner(dis=False, n='14 tracks'):
    d = ' is-disabled' if dis else ''
    return ('<div class="st-corner"><div class="st-corner__a"><span class="lr-btn%s" style="padding:0 6px 0 4px">%sTrack%s</span>'
            '<span class="lr-t3" style="font-size:12px;margin-left:4px">%s</span><span class="lr-grow"></span>'
            '<span class="lr-t3" style="display:flex">%s</span><span class="lr-btngroup"><span class="lr-btn lr-btn--icon">%s</span><span class="lr-btn lr-btn--icon">%s</span></span></div>'
            '<div class="st-corner__b">Markers<span class="lr-grow"></span>%s%s%s</div></div>') % (d, ic('plus', 12), ic('down', 10), n, ic('rows', 12), ic('minus', 12), ic('plus', 12), ic('prev', 10), ic('plus', 10), ic('next', 10))

def arrange(tracks, v, width, ph, loop=None, punch=None, pinned=None, rec=False, hw=268, every=4, tevery=8, strong=4, overlay='', stopped=False,
            scroll=(.0, .78), vscroll=(.0, .9), dis=False, n='14 tracks', bands='', markers=None):
    x0 = v.pad
    fine = v.ppb >= 48
    ps = v.ppb if fine else v.ppb * strong
    pw = v.ppb / 4 if fine else v.ppb
    h = ['<div class="st-arr" style="--hw:%dpx">' % hw]
    h.append('<div class="st-arr__top">' + corner(dis, n) + ruler(v, width, MARKERS if markers is None else markers, loop, punch, ph, rec, every, tevery) + '<div class="st-vs" style="background:var(--lr-bg-3)"></div></div>')
    h.append('<div class="st-arr__mid"><div class="st-heads">' + ''.join(header(t, stopped) for t in tracks) + '</div>')
    h.append('<div class="st-lanes" style="--ps:%gpx;--pw:%gpx;--x0:%gpx">' % (ps, pw, x0))
    h.append(''.join(lane(t, v) for t in tracks))
    if loop:
        h.append('<i class="st-band st-band--loop" style="left:%.1fpx;width:%.1fpx"></i>' % (v.x(loop[0]), (loop[1] - loop[0]) * v.ppb))
    if punch and punch[2]:
        h.append('<i class="st-band st-band--punch" style="left:%.1fpx;width:%.1fpx"></i>' % (v.x(punch[0]), (punch[1] - punch[0]) * v.ppb))
    h.append(bands)
    if ph is not None:
        h.append('<i class="st-ph%s" style="left:%.1fpx"></i>' % (' is-rec' if rec else '', v.x(ph)))
    h.append(overlay)
    h.append('</div><div class="st-vs"><i style="top:%d%%;height:%d%%"></i></div></div>' % (vscroll[0] * 100, vscroll[1] * 100))
    if pinned:
        h.append('<div class="st-arr__pin"><div class="st-heads" style="background:var(--lr-bg-3)">' + header(pinned, stopped, pin=True) + '</div>')
        h.append('<div class="st-lanes" style="--ps:%gpx;--pw:%gpx;--x0:%gpx">%s' % (ps, pw, x0, lane(pinned, v)))
        if ph is not None:
            h.append('<i class="st-ph%s" style="left:%.1fpx"></i>' % (' is-rec' if rec else '', v.x(ph)))
        h.append('</div><div class="st-vs"></div></div>')
    h.append('<div class="st-arr__bot"><div style="width:%dpx;flex:none;border-right:1px solid var(--lr-line)"></div><div class="st-hs"><i style="left:%d%%;width:%d%%"></i></div><div style="width:10px"></div></div>' % (hw, scroll[0] * 100, scroll[1] * 100))
    h.append('</div>')
    return ''.join(h)

def lowerzone(open_=None, h=300, ctx='', body='', right=''):
    tabs = ''.join('<div class="lr-tab%s">%s<span class="st-tabkey">%s</span></div>' % (' is-current' if open_ == n else '', n, k) for n, k in (('Song mixer', 'X'), ('Editor', 'E'), ('Effects', 'D')))
    bar = ('<div class="st-lz__div"><i></i></div><div class="st-lz__bar"><div class="lr-tabs lr-tabs--small" style="align-self:stretch">%s</div><span style="margin-left:6px">%s</span><span class="lr-grow"></span>%s'
           '<span class="st-mini st-mini--flat">%s</span></div>') % (tabs, ctx, right, ic('down' if open_ else 'up', 12))
    if not open_:
        return '<div class="st-lz">' + bar + '</div>'
    return '<div class="st-lz is-open" style="height:%dpx">%s<div class="st-lzbody">%s</div></div>' % (h, bar, body)

def mixer_body(h, narrow=False):
    """The same tracks as the timeline above it (the dry copies are folded there, so they are folded here)."""
    S, D, G, B, V, O, NEUT = low.S, low.D, low.G, low.B, low.V, low.O, low.NEUT
    t = [S('Full band takes', '5 tracks', O, 'Folder', folder='open', lvl=-9),
         S('Drums', 'Mason', D, 'Wet', fx=[('NBandEQ', 1)], sends=[('Reverb', -18)], gain=-5.0, lvl=-10, child=True),
         S('Electric', 'Yash', G, 'Wet', fx=[('NBandEQ', 1)], sends=[('Reverb', -15)], gain=-8.0, lvl=-15, child=True, auto=True),
         S('Bass', 'John', B, 'Wet', fx=[('NBandEQ', 1), ('DynamicsProcessor', 1)], gain=-4.0, lvl=-8, child=True, clip=True),
         S('Vocals &middot; Yash', '', V, 'Wet', cls='is-selected', fx=[('NBandEQ', 1), ('DynamicsProcessor', 1), ('ChromaVerb', 0)], sends=[('Reverb', -9)], gain=-2.5, lvl=-11, child=True),
         S('Vocals &middot; Mason', '', V, 'Wet', fx=[], gain=-6.0, lvl=-60, child=True, silent=True),
         S('Electric solo', 'Yash', G, 'Wet', fx=[('Tone King Imperial', 1), ('Delay', 0)], pan=.62, gain=-2.0, lvl=-60, silent=True),
         S('Vocals double', 'Yash', V, 'Wet', fx=[('NBandEQ', 1)], sends=[('Reverb', -12)], pan=.72, gain=-12.0, lvl=-19, auto=True)]
    b = [S('Reverb', 'Bus', O, 'Bus', fx=[('MatrixReverb', 1)], w='out', gain=-9.0, lvl=-22),
         S('Song master', 'To Main mix', NEUT, 'Song master', st={'S': 'is-disabled'}, fx=[('PeakLimiter', 1)], w='out', gain=0.0, lvl=-7)]
    if narrow:
        mode = dict(fx='none', sends='none', out=False, short=True)
    else:
        mode = dict(fx='open', fxrows=2, sends='closed', out=False, short=True)
    return low.strips(t, b, mode, h)

MIXRIGHT = ('<span class="lr-bar__label">Show</span><span class="lr-btngroup"><span class="lr-btn is-on" style="height:18px">Effects</span><span class="lr-btn" style="height:18px">Sends</span>'
            '<span class="lr-btn" style="height:18px">Output</span></span><span class="lr-sep"></span>')

# ------------------------------------------------------------------ the song
def fades_extra(v, a, b, fin, fout, gain, top=13):
    w = (b - a) * v.ppb - 1
    fi, fo = fin * v.ppb, fout * v.ppb
    return ('<i class="st-fade" style="left:0;width:%.1fpx"><svg viewBox="0 0 10 10" preserveAspectRatio="none"><path d="M0 0H10Q3 1.5 0 10z"/><path d="M0 10Q3 1.5 10 0"/></svg></i>'
            '<i class="st-fade" style="right:0;width:%.1fpx"><svg viewBox="0 0 10 10" preserveAspectRatio="none"><path d="M10 0H0Q7 1.5 10 10z"/><path d="M10 10Q7 1.5 0 0"/></svg></i>'
            '<i class="st-h" style="left:%.1fpx;top:%dpx"></i><i class="st-h" style="left:%.1fpx;top:%dpx"></i>'
            '<i class="st-gain" style="top:%dpx"></i><span class="st-gainh" style="left:50%%;top:%dpx">%s</span>') % (fi, fo, fi - 3, top, w - fo - 4, top, top + 9, top + 9, gain)

def song(v, small=False, sel='solo', dry_open=True, outputs=True):
    """One row per instrument in the band folder (the wet track); its dry or MIDI copy is folded under it and
    shown by the small Dry / MIDI button (open question 3). Mason's vocals were left out of take 3."""
    H = 24 if small else 44
    S = 24
    band = [('d', 1, 49), ('g', 1, 49), ('b', 1, 49), ('v', 5, 47)]
    t = []
    t.append(T('Full band takes', 'folder &middot; 3 takes', 'o', 24, 0, 'folder', band='Take 3', ov=band))
    t.append(T('Drums', 'Mason &middot; wet', 'd', H, 1, clips=[(1, 49, 'Take 3', 'w-drums')], lvl=(.82, .9), vol=(.76, '&#8722;5.0'), takes=3, kept='MIDI',
               src='Mason&rsquo;s electronic kit &middot; Superior Drummer 3'))
    if outputs:
        t.append(T('Drum outputs', 'folder &middot; 3 tracks', 'd', 24, 1, 'folder', ov=[('d', 1, 49), ('d', 5, 49), ('d', 1, 49)]))
        t.append(T('Kick', 'Mason &middot; output 3/4', 'd', S, 2, 'output', clips=[(1, 49, '', 'w-kick')], lvl=(.7, .84)))
        t.append(T('Snare', 'Mason &middot; output 5/6', 'd', S, 2, 'output', clips=[(1, 49, '', 'w-snare')], lvl=(.3, .8)))
    gsel = sel == 'electric'
    el = T('Electric', 'Yash &middot; wet &middot; doubled', 'g', 66 if (gsel and not small) else H, 1, clips=[(1, 49, 'Take 3', 'w-gtr', {'cls': 'is-sel'} if gsel else {})], lvl=(.7, .8), vol=(.72, '&#8722;8.0'), takes=3,
           kept='Dry', kept_open=dry_open, sel=gsel, src='Input 3 &middot; Neural Amp Modeler')
    if dry_open:
        el['subs'] = [T('Electric', 'Yash &middot; dry', 'g', S, 2, clips=[(1, 49, '', 'w-gtrdry')], mute=True)]
    t.append(el)
    t.append(T('Bass', 'John &middot; wet', 'b', H, 1, clips=[(1, 49, 'Take 3', 'w-bass')], lvl=(.78, .97), clipl=True, vol=(.78, '&#8722;4.0'), takes=3, kept='Dry'))
    t.append(T('Vocals', 'Yash &middot; wet', 'v', H, 1, clips=[(5, 47, 'Take 3', 'w-vox')], lvl=(.52, .7), vol=(.8, '&#8722;2.5'), takes=3, kept='Dry'))
    t.append(T('Vocals', 'Mason &middot; wet', 'v', S if small else H, 1, clips=[], lvl=(0, 0), vol=(.74, '&#8722;6.0'), takes=2, kept='Dry', note='Not in Take 3: no input was chosen'))
    sel_clip = {'cls': 'is-sel', 'sub': 'take 2', 'extra': fades_extra(v, 37, 45, .35, .8, '&#8722;2.0 dB') + '<span class="st-clip__badge">%s3</span>' % ic('layers', 10)}
    ssel = sel == 'solo'
    eh = H if not ssel else (24 if small else 66)
    if eh < 40: sel_clip = {'cls': 'is-sel'}
    t.append(T('Electric solo', 'Yash &middot; wet', 'g', eh, 0, clips=[(37, 45, 'Solo', 'w-solo2', sel_clip if ssel else {'sub': 'take 2'})], sel=ssel, lvl=(.0, .0), vol=(.80, '&#8722;2.0'), takes=3, kept='Dry',
               src='Input 3 &middot; recorded in the Studio'))
    t.append(T('Vocals double', 'Yash &middot; wet', 'v', H, 0, clips=[(13, 21, 'Chorus double', 'w-dbl'), (29, 37, 'Chorus double', 'w-dbl')], lvl=(.5, .62), vol=(.66, '&#8722;12.0')))
    t.append(T('Reverb', 'bus', 'o', H, 0, 'bus', lvl=(.44, .58), vol=(.7, '&#8722;9.0')))
    return t

def master(h=24):
    return T('Song master', 'to Main mix', 'm', h, 0, 'master', lvl=(.8, .9), vol=(.833, '0.0'))

# ------------------------------------------------------------------ inspector and browser
def inspector():
    """Stage 4's inspector holds no second fader or pan: it explains the selected track (what it is, which take,
    the ways it was kept, where its sound comes from, what the song does with it) as readings with links to each
    value's one home, and is itself the home of the track's colour."""
    s = ['<div class="lr-panel st-side st-side--l st-insp"><div class="lr-panel__head">Inspector<span class="lr-key">I</span></div>']
    s.append('<div class="st-idplate" style="--lr-id:var(--lr-id-guitar)"><div class="lr-row" style="min-height:18px"><span class="st-th__name">Electric</span><span class="lr-grow"></span>'
             '<span class="lr-lbs">%s%s%s</span></div><div class="st-sent" style="margin:3px 0 0">Yash&rsquo;s electric as heard, after the amp. Doubled: what Yash played on the left, a copy just behind on the right.</div></div>' % (lb('R', 'rec'), lb('M', 'mute'), lb('S', 'solo')))
    s.append('<div class="lr-section" style="border-top:0"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Take 3<span class="st-count">of 3 &middot; today 20:02</span></div>'
             '<div class="st-way"><i class="is-on"></i>Wet <small>as heard &middot; playing</small></div>'
             '<div class="st-way"><i></i>Dry <small>plain, before the amp &middot; muted</small></div>'
             '<div class="st-links"><span class="lr-btn">Hear dry</span><span class="lr-btn">%s Take lanes</span></div></div>' % ic('layers', 10))
    s.append('<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Where it comes from</div>'
             '<div class="st-rd"><label>Player</label>Yash &middot; Electric</div>'
             '<div class="st-rd"><label>Input</label>Input 3</div>'
             '<div class="st-rd"><label>Sound</label>Neural Amp Modeler</div>'
             '<div class="st-links"><span class="lr-btn">Open on the Stage</span></div></div>')
    s.append('<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>In the song</div>'
             '<div class="st-rd"><label>Level</label>&#8722;8.0 dB <small>pan doubled</small></div>'
             '<div class="st-rd"><label>Effects</label>NBandEQ</div>'
             '<div class="st-rd"><label>Plays into</label>Song master</div>'
             '<div class="st-rd"><label>Sends</label>Reverb &#8722;14.5 dB</div>'
             '<div class="st-sent">Also follows Yash&rsquo;s Main mix level: &#8722;3.0 dB <span class="lr-btn" style="height:18px;padding:0 5px;font-size:12px">Mixes &#8250;</span></div>'
             '<div class="st-links"><span class="lr-btn">Song mixer %s</span><span class="lr-btn">Effects %s</span></div></div>' % (key('X'), key('D')))
    s.append('<div class="lr-section"><div class="lr-row"><label style="flex-basis:52px">Colour</label><span class="st-sw"><i style="--c:var(--lr-id-drums)"></i><i class="is-on" style="--c:var(--lr-id-guitar)"></i><i style="--c:var(--lr-id-bass)"></i><i style="--c:var(--lr-id-keys)"></i><i style="--c:var(--lr-id-vocals)"></i><i style="--c:var(--lr-id-other)"></i></span><span class="st-mini is-on" style="margin-left:auto">Auto</span></div></div>')
    s.append('<div class="lr-section" style="border-top:1px solid var(--lr-line)"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Clip<span class="st-count">Take 3</span></div>'
             '<div class="st-rd"><label>Start</label>1.1 <small>length 48 bars</small></div>'
             '<div class="st-rd"><label>Gain</label>0.0 dB</div><div class="st-rd"><label>Fades</label>10 ms in, 10 ms out</div>'
             '<div class="st-links"><span class="lr-btn">Split at playhead</span><span class="lr-btn">Remove fades</span></div></div>')
    s.append('</div>')
    return ''.join(s)

def browser(tab='Effects'):
    def g(name, n, open_=True):
        return '<div class="st-br__g"><span class="lr-chev%s"></span>%s<span class="st-count">%d</span></div>' % (' lr-chev--open' if open_ else '', name, n)
    def i(name, fmt, sel=False):
        return '<div class="st-br__i%s">%s<small>%s</small></div>' % (' is-selected' if sel else '', name, fmt)
    def f(name, c, dur):
        return '<div class="st-br__i" style="--lr-id:%s"><i></i>%s<small>%s</small></div>' % (ID[c], name, dur)
    s = ['<div class="lr-panel st-side st-side--r"><div class="lr-panel__head">Browser<span class="lr-key">B</span></div>']
    s.append('<div style="display:flex;background:var(--lr-bg-3);border-bottom:1px solid var(--lr-line)"><div class="lr-tabs lr-tabs--small"><div class="lr-tab%s" style="border-left:0">Effects</div><div class="lr-tab%s">Song files</div></div></div>' % (' is-current' if tab == 'Effects' else '', ' is-current' if tab != 'Effects' else ''))
    if tab == 'Effects':
        s.append('<div class="st-search"><span class="lr-field">%sSearch effects</span></div>' % ic('search', 12))
        s.append(g('Built into macOS', 9))
        for n in ('AUDelay', 'AUDynamicsProcessor', 'AUGraphicEQ', 'AUMatrixReverb'):
            s.append(i(n, 'AU'))
        s.append(i('AUNBandEQ', 'AU', True))
        for n in ('AUParametricEQ', 'AUPeakLimiter'):
            s.append(i(n, 'AU'))
        s.append(g('Neural DSP', 2))
        s.append(i('Archetype Nolly X', 'VST3')); s.append(i('Tone King Imperial MKII', 'VST3'))
        s.append(g('Valhalla DSP', 2, False))
    else:
        for take, rows in (('Take 3 &middot; today 20:02', (('Drums &middot; Mason', 'd', 'wet, MIDI'), ('Electric &middot; Yash', 'g', 'wet, dry'), ('Bass &middot; John', 'b', 'wet, dry'), ('Vocals &middot; Yash', 'v', 'wet, dry'))),
                           ('Take 2 &middot; today 19:51', (('Drums &middot; Mason', 'd', 'wet, MIDI'), ('Vocals &middot; Mason', 'v', 'wet, dry'))),
                           ('Recorded in the Studio', (('Solo take 1', 'g', '0:16'), ('Solo take 2', 'g', '0:16'), ('Solo take 3', 'g', '0:16')))):
            s.append('<div class="st-br__g"><span class="lr-chev lr-chev--open"></span>%s</div>' % take)
            for n, c, d in rows:
                s.append(f(n, c, d))
    s.append('</div>')
    return ''.join(s)

# ------------------------------------------------------------------ screens
def screen(body, tb, help_, rec=None, w=1440, h=900, narrow=False, leftout=None, sid=''):
    return ('<div class="mk-screen" id="%s" style="width:%dpx;height:%dpx">%s<div class="mk-window">%s%s<div class="st-body">%s</div>%s</div></div>') % (sid, w, h, macbar(), shell(rec, narrow, leftout), tb, body, help_)

def cap(letter, title, text):
    return '<p class="mk-cap"><b>%s. %s.</b> %s</p>' % (letter, title, text)

KEEP_HELP = ['|Click|show or hide', '|Hear dry (inspector)|swap which one plays']

def screen_song(w=1440, h=900):
    narrow = w < 1300
    v = View(16 if narrow else 18, 1, 8)
    tracks = song(v, sel='electric', outputs=not narrow)
    lanes_w = w - 240 - 268 - 10
    arr = arrange(tracks, v, lanes_w, 17.5, loop=(37, 45, True), punch=(41, 45, False), pinned=master(), scroll=(0, .9), vscroll=(0, .7 if narrow else .92), n='13 tracks')
    body = inspector() + '<div class="st-centre">' + arr + lowerzone() + '</div>'
    hl = helpline('Doubled', 'Recorded with the Doubler: what Yash played on the left, a copy just behind on the right.', ['|Click the name|select', '|Double-click the name|rename'], msg=None)
    return screen(body, toolbar('play', insp=True, narrow=narrow, leftout='1 left out'), hl, w=w, h=h, narrow=narrow, sid='song-%d' % w)

def screen_mixer(w=1440, h=900):
    narrow = w < 1300
    v = View(16 if narrow else 18, 1, 8)
    tracks = song(v, sel='none', dry_open=False, outputs=False)
    for t in tracks:
        if t['name'] == 'Vocals' and t['sub'].startswith('Yash'):
            t['sel'] = True
    lz_h = 280 if narrow else 330
    lanes_w = w - 268 - 10
    arr = arrange(tracks, v, lanes_w, 17.5, loop=(37, 45, True), pinned=master(), scroll=(0, .9), vscroll=(0, .5), n='13 tracks')
    body = '<div class="st-centre">' + arr + lowerzone('Song mixer', lz_h, '<span class="lr-t3">7 tracks, 1 bus</span>', mixer_body(lz_h - 40, narrow), '' if narrow else MIXRIGHT) + '</div>'
    hl = helpline('Vocals &middot; Yash level', 'How loud Yash&rsquo;s vocals play in the song. Yash&rsquo;s level on the Mixes tab changes it too.', ['|Drag|change', '&#8679;|Drag|fine', '|Double-click|0 dB', '|Click the number|type'])
    return screen(body, toolbar('play', lz=True, narrow=narrow, leftout='1 left out'), hl, w=w, h=h, narrow=narrow, sid='mixer-%d' % w)

def screen_effects(w=1440, h=900):
    narrow = w < 1300
    v = View(16 if narrow else 18, 1, 8)
    tracks = song(v, sel='none', dry_open=False, outputs=False)
    for t in tracks:
        if t['name'] == 'Vocals' and t['sub'].startswith('Yash'):
            t['sel'] = True
    if narrow:   # scrolled so the chosen track shows above the panel
        i = next(n for n, t in enumerate(tracks) if t['sel'])
        tracks = tracks[i - 1:]
    lz_h = 300 if narrow else 420
    vw = (520, 210) if narrow else (680, 330)
    arr = arrange(tracks, v, w - 268 - 250, 17.5, loop=(37, 45, True), pinned=master(), scroll=(0, .9), vscroll=(.4, .5), n='13 tracks')
    fx = low.fxpanel(lz_h - 28, 'Vocals', 'Yash &middot; wet', None, (('AUNBandEQ', 1), ('AUDynamicsProcessor', 1), ('ChromaVerb', 0)), 0, view=vw)
    body = '<div class="st-centre">' + arr + lowerzone('Effects', lz_h, '', fx) + '</div>' + ('' if narrow else browser())
    hl = helpline('AUNBandEQ', 'Effect 1 of 3 on Vocals, open here.', ['|Click a folded effect|open it instead', '|Click the light|on / off', '|Name menu|move, turn off, remove', 'D||close'])
    return screen(body, toolbar('play', lz=True, brow=not narrow, narrow=narrow, leftout='1 left out'), hl, w=w, h=h, narrow=narrow, sid='effects-%d' % w)

def screen_rec(w=1440, h=900):
    narrow = w < 1300
    v = View(30, 1, 8)
    ph = 23.52
    H = 44
    r = {'cls': 'is-rec'}
    def rt(name, sub, c, sym, kept, h=H, lvl=(.7, .85), **kw):
        return T(name, sub, c, h, 1, 'audio', clips=[(1, ph, 'Take 4', sym, r)], arm=True, rec=True, lvl=lvl, dis=True, kept=kept, **kw)
    t = []
    t.append(T('Full band takes', 'folder &middot; recording Take 4', 'o', 24, 0, 'folder', band='Take 4', dis=True, ov=[]))
    t.append(rt('Drums', 'Mason &middot; wet', 'd', 'w-drums', 'MIDI', lvl=(.86, .93), vol=(.76, '&#8722;5.0')))
    t.append(rt('Electric', 'Yash &middot; wet &middot; doubled', 'g', 'w-gtr', 'Dry', lvl=(.62, .8), vol=(.72, '&#8722;8.0')))
    t.append(rt('Bass', 'John &middot; wet', 'b', 'w-bass', 'Dry', lvl=(.8, 1.0), clipl=True, vol=(.78, '&#8722;4.0')))
    t.append(rt('Vocals', 'Yash &middot; wet', 'v', 'w-vox', 'Dry', lvl=(.55, .72), vol=(.8, '&#8722;2.5')))
    t.append(T('Vocals', 'Mason &middot; wet', 'v', H, 1, clips=[], lvl=(0, 0), dis=True, kept='Dry', note='Not being recorded: no input chosen. After Stop, choose one on the Stage.'))
    t.append(T('Electric solo', 'Yash &middot; wet', 'g', H, 0, clips=[(37, 45, 'Solo', 'w-solo2', {'sub': 'take 2'})], lvl=(0, 0), dis=True, takes=3, kept='Dry', vol=(.80, '&#8722;2.0')))
    t.append(T('Vocals double', 'Yash &middot; wet', 'v', H, 0, clips=[(13, 21, 'Chorus double', 'w-dbl')], lvl=(.5, .62), dis=True, vol=(.66, '&#8722;12.0')))
    t.append(T('Reverb', 'bus', 'o', H, 0, 'bus', lvl=(.44, .58), vol=(.7, '&#8722;9.0'), dis=True))
    arr = arrange(t, v, w - 268 - 10, ph, loop=(37, 45, False), pinned=master(), rec=True, every=1, tevery=4, scroll=(0, .62), vscroll=(0, 1), dis=True, n='13 tracks')
    body = '<div class="st-centre">' + arr + lowerzone() + '</div>'
    hl = helpline('1 left out', 'Mason&rsquo;s vocals are not being recorded: no input chosen. Press Stop, then choose an input on the Stage.', ['|Click|see who, and why'], right='Take 4 is saved as it records')
    return screen(body, toolbar('rec', bars='23.3', time='0:45.0', loop=False, narrow=narrow, target='Band'), hl, rec=('Take 4 &middot; Band', '00:45'), w=w, h=h, narrow=narrow, leftout='1 left out', sid='recording-%d' % w)

def screen_empty(w=1440, h=900):
    narrow = w < 1300
    v = View(30, 1, 8)
    first = ('<div class="st-first"><div class="st-first__in"><div class="lr-empty__title">Nothing recorded in this song yet</div>'
             '<div class="lr-empty__text" style="max-width:420px">Record take records the whole band in one press. Each instrument is kept twice: as you heard it, and plain (as notes for drums and keys), so its sound can still be changed later.</div>'
             '<div class="lr-empty__actions"><span class="lr-btn lr-btn--l lr-btn--rec" style="padding:0 12px;font-size:12px">%s<span class="lr-t1">Record take &middot; Band</span>%s</span></div>'
             '<div class="st-first__who"><span class="lr-t3">Will record:</span><span style="--lr-id:var(--lr-id-drums)"><i></i>Mason &middot; Drums</span><span style="--lr-id:var(--lr-id-guitar)"><i></i>Yash &middot; Electric</span>'
             '<span style="--lr-id:var(--lr-id-vocals)"><i></i>Yash &middot; Vocals</span><span style="--lr-id:var(--lr-id-bass)"><i></i>John &middot; Bass</span></div>'
             '<div class="st-first__who" style="margin-top:0"><span class="st-sign"><i></i>1 left out</span><span class="lr-t2">Mason&rsquo;s vocals: no input chosen</span><span class="lr-btn" style="height:20px">Choose on the Stage</span></div>'
             '<div class="lr-t3" style="font-size:12px">Click on &middot; 1 bar count-in &middot; 120 bpm &middot; Space stops</div></div></div>') % (ic('rec', 12), key('R'))
    arr = arrange([], v, w - 268 - 10, 1, every=1, tevery=4, overlay=first, stopped=True, scroll=(0, 1), vscroll=(0, 1), n='No tracks', markers=[])
    body = '<div class="st-centre">' + arr + lowerzone() + '</div>'
    hl = helpline('Record take &middot; Band', 'Records everyone in the band after one bar of click. Press R on a track to record only that track.', ['R||record', 'Space||stop'], right='Not saved yet: your first take saves the song.')
    return screen(body, toolbar('stop', bars='1.1', time='0:00.0', loop=False, songs=1, narrow=narrow, leftout='1 left out'), hl, w=w, h=h, narrow=narrow, sid='empty-%d' % w)

def screen_takes(w=1440, h=900):
    v = View(56, 29, 0)
    H = 44
    def take_lane(n, name, segs, sym):
        parts = []
        for a, b, used in segs:
            parts.append(clip(v, a, b, '', sym, 24, 'st-clip--take' + ('' if used else ' is-unused')))
        head = ('<span class="st-th__name">%s</span><span class="st-th__sub">%s</span><span class="st-mini" title="Use this take throughout">Use all</span>'
                % ('Take %d' % n, name))
        return dict(h=26, head=head, lane=''.join(parts))
    t = []
    t.append(T('Full band takes', 'folder &middot; 3 takes', 'o', 24, 0, 'folder', band='Take 3', open=False, ov=[('d', 29, 49), ('g', 29, 49), ('b', 29, 49), ('v', 29, 47)]))
    comp = [(37, 39.5, 'Solo', 'w-solo1', {'sub': 'from takes 1, 2, 3'}), (39.5, 42, '2', 'w-solo2', {'sub': ''}), (42, 43.25, '3', 'w-solo3', {}), (43.25, 45, '2', 'w-solo2', {})]
    es = T('Electric solo', 'Yash &middot; wet', 'g', 44, 0, kept='Dry', clips=comp, sel=True, arm=True, lvl=(.68, .8), vol=(.80, '&#8722;2.0'), takes=3, takes_open=True)
    es['subs'] = [take_lane(3, 'best ending', [(37, 42, False), (42, 43.25, True), (43.25, 45, False)], 'w-solo3'),
                  take_lane(2, '', [(37, 39.5, False), (39.5, 42, True), (42, 43.25, False), (43.25, 45, True)], 'w-solo2'),
                  take_lane(1, 'first idea', [(37, 39.5, True), (39.5, 45, False)], 'w-solo1')]
    t.append(es)
    pts = [(29, -9), (31, -9), (31.5, -4), (36.5, -4), (37, -60), (44.75, -60), (45, -9), (49, -9)]
    def ay(db):
        pos = 1 - (max(db, -60) + 60) / 66.0
        return 4 + pos * 48
    poly = ' '.join('%.1f,%.1f' % (v.x(b), ay(dbv)) for b, dbv in pts)
    rects = ''.join('<rect class="%s" x="%.1f" y="%.1f" width="6" height="6"/>' % ('is-sel' if i == 2 else '', v.x(b) - 3, ay(dbv) - 3) for i, (b, dbv) in enumerate(pts) if 0 < i < len(pts) - 1)
    alane = ('<div class="st-clip is-unused" style="left:0;width:%dpx;top:0;bottom:0;box-shadow:none;background:none;opacity:.55">%s</div>' % (8 * 56, wave_svg('w-dbl', 29, 37))
             + '<svg class="st-auto"><line x1="0" x2="2000" y1="%.1f" y2="%.1f"/><polyline points="%s"/>%s</svg>' % (ay(0), ay(0), poly, rects)
             + '<span class="st-ascale" style="top:2px">+6</span><span class="st-ascale" style="bottom:2px">&#8722;&#8734;</span>'
             + '<span class="st-gainh" style="left:%.1fpx;top:%.1fpx;transform:translate(8px,-18px)">30.3.1 &nbsp;&#8722;4.0 dB</span>' % (v.x(31.5), ay(-4)))
    ahead = ('<span class="lr-select lr-select--s" style="width:74px">Volume</span><span class="lr-field lr-field--s lr-field--num" style="width:56px">&#8722;4.0<span class="lr-field__unit">dB</span></span>'
             '<span class="lr-grow"></span><span class="st-mini st-mini--flat">%s</span>' % ic('plus', 10))
    vd = T('Vocals double', 'Yash &middot; wet', 'v', H, 0, clips=[(29, 37, 'Chorus double', 'w-dbl')], lvl=(.5, .62), vol=(.71, '&#8722;4.0'), auto=True)
    vd['subs'] = [dict(h=57, head=ahead, lane=alane)]
    t.append(vd)
    t.append(T('Vocals', 'Yash &middot; wet', 'v', H, 0, clips=[(29, 47, 'Take 3', 'w-vox')], lvl=(.52, .7), vol=(.8, '&#8722;2.5'), takes=3))
    t.append(T('Reverb', 'bus', 'o', H, 0, 'bus', lvl=(.44, .58), vol=(.7, '&#8722;9.0')))
    ytop = 24 + 44
    sw = ('<i class="st-band st-band--sel" style="left:%.1fpx;width:%.1fpx;top:%dpx;bottom:auto;height:25px"></i>' % (v.x(43.25), 1.25 * 56, ytop)
          + '<svg class="mk-cursor" style="left:%.1fpx;top:%dpx" width="14" height="14"><use href="#i-pointer"/></svg>' % (v.x(44.5) - 7, ytop + 5))
    xf = ''.join('<i class="st-xf" style="left:%.1fpx;top:%dpx;bottom:auto;height:28px"></i>' % (v.x(b), 24 + 14) for b in (39.5, 42, 43.25))
    arr = arrange(t, v, w - 268 - 10, 40.6, loop=(37, 45, True), pinned=master(), every=1, tevery=2, scroll=(.55, .4), vscroll=(0, 1), overlay=sw + xf, n='13 tracks')
    body = '<div class="st-centre">' + arr + lowerzone() + '</div>'
    hl = helpline('Take 3 &middot; best ending', 'Take lane of Electric solo. Using 43.1.2 to 44.3.', ['*|Drag across|use this stretch', '|Click a piece|use it', '|Double-click|use the whole take', '&#8997;|Click|hear this take alone', '&#8679;A||hide take lanes'])
    return screen(body, toolbar('play', bars='40.3', time='1:19.2', target='1 track', leftout='1 left out'), hl, w=w, h=h, sid='takes-%d' % w)

def board_c():
    hs = []
    base = dict(lvl=(.7, .8), vol=(.72, '&#8722;8.0'), takes=3, kept='Dry', src='Input 3 &middot; Neural Amp Modeler')
    for h, extra in ((24, {}), (44, {}), (66, {'sel': True, 'arm': True, 'kept_open': True})):
        t = T('Electric', 'Yash &middot; wet', 'g', h, 1, **dict(base, **extra))
        hs.append(header(t))
    hs.append(header(T('Drums', 'Mason &middot; MIDI', 'd', 44, 1, 'midi', takes=3, mute=True, plays='plays through Superior Drummer 3')))
    left = ('<div style="position:absolute;left:24px;top:26px"><div class="mk-x2" style="width:268px;border:1px solid var(--lr-line)">%s</div></div>') % ''.join(hs)
    tags = []
    def tag(x, y, a, b=''):
        tags.append('<div class="mk-tag" style="left:%dpx;top:%dpx;max-width:800px;white-space:normal"><b>%s</b>%s</div>' % (x, y, a, '<small>%s</small>' % b if b else ''))
    tag(578, 30, 'Small, 24 px (one row)', 'Stripe, name, player and kind, R M S, meter with clip light. No I: players already hear themselves through their own mix.')
    tag(578, 96, 'Medium, 44 px (two rows): the default', 'Adds the take lanes button with its count, Dry (or MIDI) to show the copy kept beside it, automation, and the volume with its value. Pan is the Song mixer&rsquo;s.')
    tag(578, 196, 'Large, 66 px and taller (three rows)', 'Adds one grey reading: where the sound came from. It changes on the Stage, not here. Shown selected and armed, its dry copy shown.')
    tag(578, 330, 'A MIDI track has no fader', 'It plays through its player&rsquo;s plugin at their level in the Main mix (Mixes tab); the reading says which plugin.')
    return '<div class="mk-board" style="height:420px">%s%s</div>' % (left, ''.join(tags))

def board_g():
    def mi(text, k='', cls=''):
        return '<div class="lr-menu__item%s">%s%s</div>' % (' ' + cls if cls else '', text, '<span class="lr-menu__key">%s</span>' % k if k else '')
    sepm = '<div class="lr-menu__sep"></div>'
    add = ('<div class="lr-menu" style="min-width:260px"><div class="lr-menu__title">Record a player (makes their tracks, armed)</div>'
           + mi('Mason &middot; Drums', '', 'is-checked') + mi('Yash &middot; Electric', '', 'is-checked') + mi('Yash &middot; Vocals') + mi('John &middot; Bass')
           + sepm + mi('Audio track', '&#8679;&#8984;T', 'is-hl') + mi('MIDI track', '&#8997;&#8984;T') + mi('Folder') + mi('Bus') + mi('Song master', 'in this song', 'is-disabled')
           + sepm + mi('A track for each drum output in use (3)') + '</div>')
    ctx = ('<div class="lr-menu" style="min-width:236px"><div class="lr-menu__title">Electric &middot; Yash &middot; wet</div>'
           + mi('Rename...') + mi('Colour', '', 'has-sub') + sepm
           + mi('Arm', '&#8679;R') + mi('Mute', 'M') + mi('Solo', 'S') + sepm
           + mi('Show the dry copy', '', 'is-checked') + mi('Hear the dry instead') + sepm
           + mi('Show automation', 'A') + mi('Show take lanes', '&#8679;A') + mi('Flatten takes') + sepm
           + mi('Effects', 'D') + mi('In the Song mixer', 'X') + mi('Open on the Stage') + sepm
           + mi('Delete track', '&#8984;&#9003;') + '</div>')
    clipm = ('<div class="lr-menu" style="min-width:232px"><div class="lr-menu__title">Solo &middot; take 2</div>'
             + mi('Split at 40.3', '&#8984;T') + mi('Duplicate', '&#8984;D') + mi('Mute', '0') + mi('Rename...') + sepm
             + mi('Take', '', 'has-sub') + mi('Remove fades') + sepm + mi('Loop the selection', '&#8984;L') + mi('Zoom to the selection', 'Z') + sepm + mi('Delete', '&#9003;') + '</div>')
    col1 = '<div style="position:absolute;left:24px;top:44px;z-index:5">%s</div>' % add
    col2 = '<div style="position:absolute;left:340px;top:44px;z-index:5">%s</div>' % ctx
    col3 = '<div style="position:absolute;left:640px;top:44px;z-index:5">%s</div>' % clipm
    notes = ('<div class="mk-tag" style="left:24px;top:16px"><b>+ Track menu</b></div>'
             '<div class="mk-tag" style="left:340px;top:16px"><b>Track right-click</b></div>'
             '<div class="mk-tag" style="left:640px;top:16px"><b>Clip right-click</b></div>'
             '<div class="mk-tag" style="left:930px;top:44px;white-space:normal;width:480px;line-height:1.5"><b>Not in any menu, because each has one home</b><small style="margin-top:4px">'
             'Output, sends and pan: the Song mixer strip.<br>Effects: the Effects tab (D), from its Add effect.<br>'
             'Input, plugin, live level, pan and mute in mixes: the Stage and the Mixes tab (readings and links only in the Studio).<br>'
             'Clip gain and fades: the handles on the clip (click the number to type).<br>'
             'Left out of stage 4: Import audio or MIDI, Monitor input, Range, Pencil and Eraser tools, solo-safe, Read / Off.</small></div>')
    return '<div class="mk-board" style="height:520px">%s%s%s%s</div>' % (notes, col1, col2, col3)

FRAMES = [
    ('song-1440', 1440, 900, screen_song, 'a', 'A song mid-work, 1440 x 900',
     'The band folder holds one row per instrument; Electric has its dry copy shown (the Dry button), the others keep theirs folded. Electric was recorded doubled. Mason&rsquo;s vocals were left out of Take 3, so the row says so. The inspector explains the selected track in readings and links, and is the home of its colour only.'),
    ('song-1240', 1240, 660, screen_song, 'b', 'The same at the smallest window, 1240 x 660',
     'Song tabs become one menu, the time counter and the zoom buttons give way (the overflow at the right has them), the drum outputs folder is scrolled out of view.'),
    ('mixer-1440', 1440, 900, screen_mixer, 'c', 'Song mixer open (X), 1440 x 900',
     'The lower zone&rsquo;s first tab. Strips have M and S, fader, pan, effects, sends and output; no R and no I. There is no strip for a MIDI track.'),
    ('mixer-1240', 1240, 660, screen_mixer, 'd', 'Song mixer at the smallest window, 1240 x 660', 'Narrow strips, so every track fits; the Song master stays full width.'),
    ('effects-1440', 1440, 900, screen_effects, 'e', 'Effects open (D), with the browser, 1440 x 900',
     'The built effects panel moved into the lower zone. The plugin&rsquo;s own view is drawn as a plain outline. The browser&rsquo;s Effects tab lists every installed effect plugin.'),
    ('effects-1240', 1240, 660, screen_effects, 'f', 'Effects at the smallest window, 1240 x 660', 'The browser closed; the plugin gets the full width.'),
    ('recording-1440', 1440, 900, screen_rec, 'g', 'Recording a band take, 1440 x 900',
     'Record take was pressed with nothing armed, so it records the band. The shell carries the clock, Stop and the orange sign; Mason&rsquo;s vocals row says why it is not recorded.'),
    ('recording-1240', 1240, 660, screen_rec, 'h', 'Recording at the smallest window, 1240 x 660', ''),
    ('empty-1440', 1440, 900, screen_empty, 'i', 'Empty song, 1440 x 900',
     'What a beginner sees first: one button, who will be recorded, who will be left out and why, with the way to fix it.'),
    ('empty-1240', 1240, 660, screen_empty, 'j', 'Empty song at the smallest window, 1240 x 660', ''),
    ('takes-1440', 1440, 900, screen_takes, 'k', 'Take lanes with comping, and volume automation, 1440 x 900',
     'Built today, restyled. The record button reads &ldquo;1 track&rdquo; because Electric solo is armed for an overdub.'),
]

def build():
    out = ['<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>Live Room: Studio main window</title>'
           '<link rel="stylesheet" href="tokens.css"><style>', CSS, low.CSS, CSS2, '</style></head><body class="lr">', defs(), low.ICONS]
    out.append('<p class="mk-cap" style="margin-top:0"><b>Studio, stage 4 (revision 2, 2026-12-13).</b> Spec: Design/05-studio.md. Every frame is drawn at the window size it names. '
               'Controls are drawn only if the engine backs them today or the spec marks the engine work they need; what is left out is not drawn.</p>')
    for sid, w, h, fn, letter, title, text in FRAMES:
        out.append(cap(letter, title, text))
        out.append(fn(w, h))
    out.append(cap('l', 'Track headers at 2x', 'Three heights, and a MIDI track.'))
    out.append(board_c())
    out.append(cap('m', 'Menus', 'Commands only; every row of the track menu is also in the Track menu, every row of the clip menu in the Edit menu.'))
    out.append(board_g())
    out.append('</body></html>')
    with open(os.path.join(HERE, 'studio.html'), 'w') as f:
        f.write(''.join(out))

def frames(folder):
    """One page per frame, the frame alone at its size, for rendering pictures."""
    os.makedirs(folder, exist_ok=True)
    import shutil
    shutil.copy(os.path.join(HERE, 'tokens.css'), folder)
    for sid, w, h, fn, letter, title, text in FRAMES:
        page = ('<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><link rel="stylesheet" href="tokens.css"><style>' + CSS + low.CSS + CSS2 +
                'body{padding:0!important;margin:0}.mk-screen{margin:0!important;outline:0!important}</style></head><body class="lr">' + defs() + low.ICONS + fn(w, h) + '</body></html>')
        open(os.path.join(folder, sid + '.html'), 'w').write(page)

if __name__ == '__main__':
    build()
    print('wrote studio.html', os.path.getsize(os.path.join(HERE, 'studio.html')))
    if len(sys.argv) > 2 and sys.argv[1] == 'frames':
        frames(sys.argv[2])
        print('wrote frames to', sys.argv[2])
