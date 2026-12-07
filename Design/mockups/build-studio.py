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
.st-take .lr-select { width: 74px; border-radius: 0; margin: 0 -1px; }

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

# ------------------------------------------------------------------ shell pieces
def macbar():
    return ('<div class="mk-macbar"><span>&#63743;</span><span class="app">Live Room</span><span>File</span><span>Edit</span><span>View</span>'
            '<span>Track</span><span>Transport</span><span>Window</span><span>Help</span><span class="right lr-num">Sun 6 Dec&nbsp;&nbsp;20:14</span></div>')

def shell(rec=None, narrow=False):
    if rec:
        state = ('<span class="lr-status" style="gap:8px"><i class="lr-dot lr-dot--rec"></i><span class="lr-t1" style="font-weight:600">%s</span>'
                 '<span>Quiet 8856</span><span class="lr-t1 lr-num">%s</span></span><span class="lr-btn">%sStop</span>' % (rec[0], rec[1], ic('stop', 12)))
    else:
        state = '<span class="lr-status"><i class="lr-dot"></i>Not recording</span>'
    engine = 'UMC1820 &middot; 48 kHz &middot; 5.8 ms' if not narrow else '48 kHz &middot; 5.8 ms'
    mw = 132 if not narrow else 96
    return ('<div class="lr-bar lr-bar--shell" style="position:relative;padding-left:0"><span class="lr-lights"><i></i><i></i><i></i></span>'
            '<svg class="mk-logo" viewBox="0 0 18 18"><rect x="1.5" y="1.5" width="15" height="15" rx="3" fill="none" stroke="#e8e8e8" stroke-width="1.6"/><circle cx="9" cy="9" r="3" fill="#e5533d"/></svg>'
            '<div class="lr-tabs"><div class="lr-tab">Stage</div><div class="lr-tab">Mixer</div><div class="lr-tab is-current">Studio</div></div><span class="lr-grow"></span>'
            + state + '<span class="lr-sep"></span><span class="lr-status"><i class="lr-dot lr-dot--ok"></i>' + engine + '</span>'
            '<span class="lr-status" style="gap:3px">' + ic('phone') + '3</span><span class="lr-sep"></span>'
            '<div class="mk-master"><span class="lr-bar__label">Output</span><div class="mk-master__meter" style="width:%dpx"><div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i>'
            '<i class="lr-meter__ch" style="--lvl:.74;--peak:.86"></i><i class="lr-meter__ch" style="--lvl:.70;--peak:.84"></i></div>'
            '<div class="lr-scale lr-scale--h"><span style="--at:0">60</span><span style="--at:.2">48</span><span style="--at:.4">36</span><span style="--at:.6">24</span><span style="--at:.8">12</span><span style="--at:1">0</span></div></div>'
            '<span class="lr-led lr-led--limit">Lim</span><div class="lr-fader lr-fader--h" style="width:%dpx;--pos:.79"><i class="lr-fader__cap"></i></div>'
            '<span class="lr-field lr-field--num" style="width:62px">&#8722;3.0<span class="lr-field__unit">dB</span></span></div>'
            '<span class="lr-sep"></span><span class="lr-btn lr-btn--icon lr-btn--flat">%s</span></div>') % (mw, 76 if not narrow else 56, ic('gear', 16))

def tbtn(icon, on=False, dis=False, cls='', big=False):
    c = 'lr-btn lr-btn--icon' + (' lr-btn--l' if big else '') + (' is-on' if on else '') + (' is-disabled' if dis else '') + (' ' + cls if cls else '')
    return '<span class="%s">%s</span>' % (c, ic(icon))

def toolbar(mode='play', bars='17.3', time='0:33.0', insp=True, brow=False, lz=False, narrow=False, loop=True, songs=2, tool='pointer', punch=False):
    rec = mode in ('rec', 'countin')
    dis = ' is-disabled' if rec else ''
    sep = '<span class="lr-sep"></span>'
    h = ['<div class="lr-bar st-bar">']
    if narrow:
        h.append('<span class="lr-select%s" style="width:128px;margin-left:8px">Quiet 8856</span>' % dis)
    else:
        h.append('<div class="lr-tabs st-songs">')
        h.append('<div class="lr-tab is-current">Quiet 8856<span class="st-x">&times;</span></div>')
        if songs > 1:
            h.append('<div class="lr-tab"%s>Harbour lights</div>' % (' style="color:var(--lr-text-off)"' if rec else ''))
        h.append('<div class="lr-tab lr-tab--btn"%s>%s</div><div class="lr-tab lr-tab--btn"%s>%s</div></div>' % ((' style="color:var(--lr-text-off)"' if rec else ''), ic('plus', 12), (' style="color:var(--lr-text-off)"' if rec else ''), ic('down', 12)))
    h.append('<span style="width:5px"></span>')
    h.append('<span class="lr-bar__group">' + tbtn('start', big=True) + tbtn('stop', big=True)
             + tbtn('play', on=mode in ('play', 'rec'), cls='lr-btn--play', big=True)
             + tbtn('rec', on=(mode == 'rec'), cls='lr-btn--rec' + (' is-pending' if mode == 'countin' else ''), big=True) + '</span>')
    h.append('<span style="width:3px"></span>')
    h.append('<div class="st-lcd%s"><span class="st-lcd__big" style="width:78px">%s</span>' % (' is-rec' if mode == 'rec' else '', bars))
    h.append('<span class="st-lcd__big st-lcd__big--2" style="width:92px">%s</span>' % time)
    h.append('<span class="st-lcd__val%s">120.0<small>bpm</small></span><span class="st-lcd__val%s">4/4</span></div>' % (dis, dis))
    h.append(sep)
    h.append('<span class="lr-bar__group">' + tbtn('loop', on=loop and not rec) + tbtn('punch', on=punch) + tbtn('click', on=rec) + '</span>')
    h.append('<span class="lr-select%s" style="width:64px;padding-left:6px">1 bar</span>' % dis)
    h.append(sep)
    if narrow:
        h.append('<span class="lr-select" style="padding-left:4px;gap:2px">%s</span>' % ic(tool))
    else:
        h.append('<span class="lr-btngroup">' + ''.join(tbtn(t, on=(t == tool and not rec), dis=rec) for t in ('pointer', 'range', 'pencil', 'split', 'eraser')) + '</span>')
    h.append(sep)
    h.append(tbtn('snap', on=True) + '<span class="lr-select" style="width:%dpx;padding-left:6px">%s</span>' % (92 if not narrow else 84, 'Auto &middot; beat' if not narrow else 'Auto &middot; beat'))
    h.append(tbtn('follow', on=True))
    h.append('<span class="lr-grow"></span>')
    if not narrow:
        h.append('<span class="lr-btngroup">' + tbtn('minus') + tbtn('fit') + tbtn('plus') + '</span>')
        h.append(sep)
    h.append('<span class="lr-btngroup">' + tbtn('pleft', on=insp) + tbtn('pbottom', on=lz) + tbtn('pright', on=brow) + '</span>')
    h.append(sep)
    h.append('<span class="lr-btn%s">Export</span>' % dis)
    if narrow:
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
    t = dict(name=name, sub=sub, c=c, h=h, d=d, kind=kind, clips=list(clips), mute=False, solo=False, arm=False, mon=False, sel=False, rec=False,
             imp=False, vol=(.74, '&#8722;6.0'), pan=(.5, 'C'), lvl=(.6, .72), takes=0, auto=False, takes_open=False, subs=[], open=True,
             inp='Input 3', out='Song master', clipl=False, band=None, dis=False, ov=[])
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
    k = t['kind']
    size = 's' if t['h'] < 40 else 'm' if t['h'] < 62 else 'l'
    cls = ['st-th', 'st-th--' + size]
    if k == 'folder': cls.append('st-th--folder')
    if t['sel']: cls.append('is-sel')
    if t['mute'] or t['imp']: cls.append('is-muted')
    if t['rec']: cls.append('is-rec')
    if pin: cls.append('st-th--pin')
    dd = ' is-disabled' if t['dis'] else ''
    # letter buttons, right-aligned so M and S always sit in the same column
    b = []
    if k in ('audio',): b.append(lb('I', 'mon', t['mon'], 'is-disabled' if t['dis'] else ''))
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
        r2.append('<span class="st-mini%s">%s</span>' % (' is-on' if t['auto'] else '', ic('curve', 12)))
        r2.append('<div class="lr-fader lr-fader--h" style="--pos:%.3f"><i class="lr-fader__cap"></i></div>' % t['vol'][0])
        r2.append('<span class="lr-field lr-field--s lr-field--num" style="width:40px">%s</span>' % t['vol'][1])
        r2.append('<div class="lr-pan" style="--pos:%.2f"></div><span class="st-th__pv">%s</span></div>' % t['pan'])
        rows.append(''.join(r2))
    if size == 'l':
        r3 = ['<div class="st-th__r">']
        if k in ('audio', 'midi', 'output'):
            r3.append('<span class="lr-select lr-select--s%s" style="flex:1 1 0">%s</span>' % (dd, t['inp']))
        r3.append('<span class="lr-select lr-select--s" style="flex:1 1 0">%s</span>' % t['out'])
        r3.append('<span class="lr-select lr-select--s" style="flex:0 0 58px">%s</span></div>' % t.get('amode', 'Read'))
        rows.append(''.join(r3))
    out = '<div class="%s" style="height:%dpx;--lr-id:%s;--d:%d">%s%s</div>' % (' '.join(cls), t['h'], ID[t['c']], t['d'], ''.join(rows), meter(t, stopped) if k != 'folder' else '')
    for s in t['subs']:
        out += '<div class="st-th st-th--sub" style="height:%dpx;--lr-id:%s;--d:%d"><div class="st-th__r">%s</div></div>' % (s['h'], ID[t['c']], t['d'] + 1, s['head'])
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
    out = '<div class="%s" style="height:%dpx;--lr-id:%s">%s</div>' % (' '.join(cls), t['h'], ID[t['c']], ''.join(inner))
    for s in t['subs']:
        out += '<div class="st-lane st-lane--sub" style="height:%dpx;--lr-id:%s">%s</div>' % (s['h'], ID[t['c']], s['lane'])
    return out

def ruler(v, width, markers, loop=None, punch=None, ph=None, rec=False, every=4, tevery=8, corner=None):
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

def corner(dis=False, n='15 tracks'):
    d = ' is-disabled' if dis else ''
    return ('<div class="st-corner"><div class="st-corner__a"><span class="lr-btn%s" style="padding:0 6px 0 4px">%sTrack%s</span>'
            '<span class="lr-t3" style="font-size:11px;margin-left:4px">%s</span><span class="lr-grow"></span>'
            '<span class="lr-t3" style="display:flex">%s</span><span class="lr-btngroup"><span class="lr-btn lr-btn--icon">%s</span><span class="lr-btn lr-btn--icon">%s</span></span></div>'
            '<div class="st-corner__b">Markers<span class="lr-grow"></span>%s%s%s</div></div>') % (d, ic('plus', 12), ic('down', 10), n, ic('rows', 12), ic('minus', 12), ic('plus', 12), ic('prev', 10), ic('plus', 10), ic('next', 10))

def arrange(tracks, v, width, ph, loop=None, punch=None, pinned=None, rec=False, hw=268, every=4, tevery=8, strong=4, overlay='', stopped=False,
            scroll=(.0, .78), vscroll=(.0, .9), dis=False, n='15 tracks', bands=''):
    x0 = v.pad
    fine = v.ppb >= 48          # beat lines only when a bar is wide enough to need them
    ps = v.ppb if fine else v.ppb * strong
    pw = v.ppb / 4 if fine else v.ppb
    h = ['<div class="st-arr" style="--hw:%dpx">' % hw]
    h.append('<div class="st-arr__top">' + corner(dis, n) + ruler(v, width, MARKERS, loop, punch, ph, rec, every, tevery) + '<div class="st-vs" style="background:var(--lr-bg-3)"></div></div>')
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

def lowerzone(open_=False, h=260, current='Mixer'):
    tabs = ''.join('<div class="lr-tab%s">%s<span class="st-tabkey">%s</span></div>' % (' is-current' if (open_ and n == current) else '', n, k) for n, k in (('Mixer', 'X'), ('Editor', 'E'), ('Effects', 'D')))
    bar = ('<div class="st-lz__div"><i></i></div><div class="st-lz__bar"><div class="lr-tabs lr-tabs--small" style="align-self:stretch">%s</div><span class="lr-grow"></span>%s'
           '<span class="st-mini st-mini--flat">%s</span></div>') % (tabs, '<span>Song mixer &middot; 12 tracks, 2 buses</span>' if open_ else '', ic('down' if open_ else 'up', 12))
    if not open_:
        return '<div class="st-lz">' + bar + '</div>'
    return ('<div class="st-lz is-open" style="height:%dpx">%s<div class="mk-ph"><b>Lower zone: Song mixer</b><span>Contents are designed in studio-lower.html. '
            'This mockup only reserves the region, its tab bar and its divider.</span></div></div>') % (h, bar)

# ------------------------------------------------------------------ the song
def fades_extra(v, a, b, fin, fout, gain, top=13):
    w = (b - a) * v.ppb - 1
    fi, fo = fin * v.ppb, fout * v.ppb
    return ('<i class="st-fade" style="left:0;width:%.1fpx"><svg viewBox="0 0 10 10" preserveAspectRatio="none"><path d="M0 0H10Q3 1.5 0 10z"/><path d="M0 10Q3 1.5 10 0"/></svg></i>'
            '<i class="st-fade" style="right:0;width:%.1fpx"><svg viewBox="0 0 10 10" preserveAspectRatio="none"><path d="M10 0H0Q7 1.5 10 10z"/><path d="M10 10Q7 1.5 0 0"/></svg></i>'
            '<i class="st-h" style="left:%.1fpx;top:%dpx"></i><i class="st-h" style="left:%.1fpx;top:%dpx"></i>'
            '<i class="st-gain" style="top:%dpx"></i><span class="st-gainh" style="left:50%%;top:%dpx">%s</span>') % (fi, fo, fi - 3, top, w - fo - 4, top, top + 9, top + 9, gain)

def song(v, small=False, solo_takes=False, auto=False, big_sel=True):
    H = 24 if small else 44
    S = 24
    band = [('d', 1, 49), ('d', 1, 49), ('g', 1, 49), ('b', 1, 49), ('v', 5, 47)]
    t = []
    t.append(T('Full band takes', 'folder &middot; 3 takes', 'o', 24, 0, 'folder', band='Take 3', ov=band, simp=False))
    t.append(T('Drums', 'Mason &middot; wet', 'd', H, 1, clips=[(1, 49, 'Take 3', 'w-drums')], lvl=(.82, .9), vol=(.76, '&#8722;5.0'), inp='Mason&rsquo;s kit', takes=3))
    t.append(T('Drum outputs', 'folder &middot; 3 tracks', 'd', 24, 1, 'folder', ov=[('d', 1, 49), ('d', 5, 49), ('d', 1, 49)]))
    t.append(T('Kick', 'Mason &middot; output 3/4', 'd', S, 2, 'output', clips=[(1, 49, '', 'w-kick')], lvl=(.7, .84)))
    t.append(T('Snare', 'Mason &middot; output 5/6', 'd', S, 2, 'output', clips=[(1, 49, '', 'w-snare')], lvl=(.3, .8)))
    t.append(T('Overheads', 'Mason &middot; output 7/8', 'd', S, 2, 'output', clips=[(1, 49, '', 'w-oh')], lvl=(.55, .66), pan=(.5, 'C')))
    t.append(T('Drums', 'Mason &middot; MIDI', 'd', H, 1, 'midi', clips=[(1, 49, 'Take 3', 'n-drums')], mute=True, takes=3))
    t.append(T('Electric', 'Yash &middot; wet', 'g', H, 1, clips=[(1, 49, 'Take 3', 'w-gtr')], lvl=(.7, .8), pan=(.3, 'L40'), vol=(.72, '&#8722;8.0'), takes=3))
    t.append(T('Electric', 'Yash &middot; dry', 'g', S, 1, clips=[(1, 49, '', 'w-gtrdry')], mute=True))
    t.append(T('Bass', 'John &middot; wet', 'b', H, 1, clips=[(1, 49, 'Take 3', 'w-bass')], lvl=(.78, .97), clipl=True, vol=(.78, '&#8722;4.0'), takes=3))
    t.append(T('Bass', 'John &middot; dry', 'b', S, 1, clips=[(1, 49, '', 'w-bass')], mute=True))
    t.append(T('Vocals', 'Yash &middot; wet', 'v', H, 1, clips=[(5, 47, 'Take 3', 'w-vox')], lvl=(.52, .7), vol=(.8, '&#8722;2.5'), takes=3))
    t.append(T('Vocals', 'Yash &middot; dry', 'v', S, 1, clips=[(5, 47, '', 'w-voxdry')], mute=True))
    # overdubs outside the band folder
    sel_clip = {'cls': 'is-sel', 'sub': 'take 2', 'extra': fades_extra(v, 37, 45, .35, .8, '&#8722;2.0 dB') + '<span class="st-clip__badge">%s3</span>' % ic('layers', 10)}
    eh = (24 if small else 66) if big_sel else H
    if eh < 40: sel_clip = {'cls': 'is-sel'}
    t.append(T('Electric solo', 'Yash &middot; dry', 'g', eh, 0, clips=[(37, 45, 'Solo', 'w-solo2', sel_clip)], sel=True, lvl=(.0, .0), pan=(.62, 'R25'), vol=(.80, '&#8722;2.0'), takes=3, out='Song master', inp='Input 3'))
    t.append(T('Vocals double', 'Yash &middot; wet', 'v', H, 0, clips=[(13, 21, 'Chorus double', 'w-dbl'), (29, 37, 'Chorus double', 'w-dbl')], lvl=(.5, .62), pan=(.72, 'R45'), vol=(.66, '&#8722;12.0'), auto=auto, inp='Input 2'))
    t.append(T('Reverb', 'bus', 'o', H, 0, 'bus', lvl=(.44, .58), vol=(.7, '&#8722;9.0')))
    return t

def master(h=24):
    return T('Song master', 'to Main mix', 'm', h, 0, 'master', lvl=(.8, .9), vol=(.833, '0.0'))

# ------------------------------------------------------------------ inspector and browser
def inspector(clip_open=True, disabled=False):
    d = ' is-disabled' if disabled else ''
    s = ['<div class="lr-panel st-side st-side--l st-insp is-focused"><div class="lr-panel__head">Inspector<span class="lr-key">I</span></div>']
    s.append('<div class="st-idplate" style="--lr-id:var(--lr-id-guitar)"><div class="lr-row" style="min-height:18px"><span class="st-th__name">Electric solo</span><span class="lr-grow"></span>'
             '<span class="lr-lbs">%s%s%s%s</span></div><div style="font-size:11px;color:var(--lr-text-3);margin-top:1px">Yash &middot; dry &middot; raw input, played through its own effects</div>' % (lb('I', 'mon'), lb('R', 'rec'), lb('M', 'mute'), lb('S', 'solo')))
    s.append('<div class="lr-row" style="margin-top:5px"><div class="lr-fader lr-fader--h" style="--pos:.8;flex:1"><i class="lr-fader__cap"></i></div><span class="lr-field lr-field--s lr-field--num" style="width:56px">&#8722;2.0<span class="lr-field__unit">dB</span></span></div>'
             '<div class="lr-row"><div class="lr-pan" style="--pos:.62;flex:1"></div><span class="lr-field lr-field--s lr-field--num" style="width:56px">R25</span></div></div>')
    s.append('<div class="lr-section" style="border-top:0"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Input</div>'
             '<div class="lr-row"><label>Source</label><span class="lr-select lr-select--s lr-grow%s">Input 3 &middot; Yash, Electric</span></div>'
             '<div class="lr-row"><label>Monitor</label><span class="lr-btngroup"><span class="lr-btn" style="height:18px">Off</span><span class="lr-btn is-on" style="height:18px">When armed</span><span class="lr-btn" style="height:18px">On</span></span></div></div>' % d)
    s.append('<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Effects<span class="st-count">3</span></div>'
             '<div style="display:flex;flex-direction:column;gap:1px">'
             '<div class="lr-slot">Tone King Imperial MKII<span class="st-slot__r">%s</span></div>'
             '<div class="lr-slot">NBandEQ<span class="st-slot__r">%s</span></div>'
             '<div class="lr-slot is-bypassed">Delay<span class="st-slot__r">%s</span></div>'
             '<div class="lr-slot is-empty">+ &nbsp;Add effect</div></div></div>' % (ic('grip', 12), ic('grip', 12), ic('grip', 12)))
    s.append('<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Sends<span class="st-count">1</span></div>'
             '<div style="display:flex;flex-direction:column;gap:1px">'
             '<div class="lr-slot lr-slot--send" style="--pos:.58">Reverb<span class="lr-t1">&#8722;14.5 <span class="lr-t3">dB</span></span></div>'
             '<div class="lr-slot is-empty">+ &nbsp;Add send</div></div></div>')
    s.append('<div class="lr-section"><div class="lr-row"><label>Output</label><span class="lr-select lr-select--s lr-grow">Song master</span></div>'
             '<div class="lr-row"><label>Automation</label><span class="lr-select lr-select--s" style="width:62px">Read</span><span class="st-mini is-on">Vol</span><span class="st-mini">Pan</span></div>'
             '<div class="lr-row"><label>Colour</label><span class="st-sw"><i style="--c:var(--lr-id-drums)"></i><i class="is-on" style="--c:var(--lr-id-guitar)"></i><i style="--c:var(--lr-id-bass)"></i><i style="--c:var(--lr-id-keys)"></i><i style="--c:var(--lr-id-vocals)"></i><i style="--c:var(--lr-id-other)"></i></span><span class="st-mini is-on" style="margin-left:auto">Auto</span></div></div>')
    s.append('<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Notes</div><div class="st-note">Take 2 has the best bend into the last bar. Try the delay on again once the vocal is comped.</div></div>')
    s.append('<div class="lr-section" style="border-top:1px solid var(--lr-line)"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Clip<span class="st-count">1 selected</span></div>'
             '<div class="lr-row"><label>Name</label><span class="lr-field lr-field--s lr-grow">Solo</span></div>'
             '<div class="lr-row"><label>Start</label><span class="lr-field lr-field--s lr-field--num" style="width:60px">37.1</span><label style="flex-basis:38px;text-align:right">Length</label><span class="lr-field lr-field--s lr-field--num lr-grow">8.0</span></div>'
             '<div class="lr-row"><label>Gain</label><span class="lr-field lr-field--s lr-field--num" style="width:60px">&#8722;2.0<span class="lr-field__unit">dB</span></span><span class="lr-check" style="margin-left:auto;font-size:11px">Mute</span></div>'
             '<div class="lr-row"><label>Fade in</label><span class="lr-field lr-field--s lr-field--num" style="width:60px">350<span class="lr-field__unit">ms</span></span><label style="flex-basis:38px;text-align:right">Out</label><span class="lr-field lr-field--s lr-field--num lr-grow">800<span class="lr-field__unit">ms</span></span></div>'
             '<div class="lr-row"><label>Take</label><span class="lr-select lr-select--s lr-grow">Take 2 of 3</span><span class="st-mini">%s</span></div>'
             '<div class="lr-row" style="margin-top:4px"><span class="lr-btn" style="height:18px">Remove fades</span><span class="lr-btn" style="height:18px">Split at playhead</span></div></div>' % ic('layers', 12))
    s.append('</div>')
    return ''.join(s)

def browser():
    def g(name, n, open_=True):
        return '<div class="st-br__g"><span class="lr-chev%s"></span>%s<span class="st-count">%d</span></div>' % (' lr-chev--open' if open_ else '', name, n)
    def i(name, fmt, sel=False):
        return '<div class="st-br__i%s">%s<small>%s</small></div>' % (' is-selected' if sel else '', name, fmt)
    def f(name, c, dur):
        return '<div class="st-br__i" style="--lr-id:%s"><i></i>%s<small>%s</small></div>' % (ID[c], name, dur)
    s = ['<div class="lr-panel st-side st-side--r"><div class="lr-panel__head">Browser<span class="lr-key">B</span></div>']
    s.append('<div style="display:flex;background:var(--lr-bg-3);border-bottom:1px solid var(--lr-line)"><div class="lr-tabs lr-tabs--small"><div class="lr-tab is-current" style="border-left:0">Effects</div><div class="lr-tab">Song files</div><div class="lr-tab">Finder</div></div></div>')
    s.append('<div class="st-search"><span class="lr-field">%sSearch effects</span></div>' % ic('search', 12))
    s.append(g('Built into macOS', 9))
    for n in ('Delay', 'Dynamics processor', 'Graphic EQ', 'Matrix reverb', 'Multiband compressor'):
        s.append(i(n, 'AU'))
    s.append(i('NBandEQ', 'AU', True))
    for n in ('Parametric EQ', 'Peak limiter', 'Pitch'):
        s.append(i(n, 'AU'))
    s.append(g('FabFilter', 3))
    for n in ('Pro-C 2', 'Pro-Q 3', 'Pro-R'):
        s.append(i(n, 'VST3'))
    s.append(g('Neural DSP', 2))
    s.append(i('Archetype Nolly', 'VST3')); s.append(i('Tone King Imperial MKII', 'VST3'))
    s.append(g('Valhalla DSP', 2, False))
    s.append('<div style="height:8px"></div><div class="lr-panel__head" style="border-top:1px solid var(--lr-line)">Song files<span class="st-count" style="margin-left:auto">Quiet 8856 &middot; 21 files</span></div>')
    for n, c, dur in (('Take 3 &middot; Drums', 'd', '1:36'), ('Take 3 &middot; Electric', 'g', '1:36'), ('Take 3 &middot; Bass', 'b', '1:36'), ('Take 3 &middot; Vocals', 'v', '1:24'), ('Solo take 1', 'g', '0:16'), ('Solo take 2', 'g', '0:16'), ('Solo take 3', 'g', '0:16')):
        s.append(f(n, c, dur))
    s.append('<span class="lr-grow"></span><div class="lr-section" style="display:flex;align-items:center;gap:6px;font-size:11px;color:var(--lr-text-3)"><span class="st-mini is-on">%s</span>Preview on select<span class="lr-grow"></span><span class="st-mini">%s</span></div>' % (ic('speaker', 12), ic('play', 10)))
    s.append('</div>')
    return ''.join(s)

# ------------------------------------------------------------------ screens
def screen(body, tb, help_, rec=None, w=1440, h=900, narrow=False):
    return ('<div class="mk-screen" style="width:%dpx;height:%dpx">%s<div class="mk-window">%s%s<div class="st-body">%s</div>%s</div></div>') % (w, h, macbar(), shell(rec, narrow), tb, body, help_)

def cap(letter, title, text):
    return '<p class="mk-cap"><b>%s. %s.</b> %s</p>' % (letter, title, text)

def screen_a():
    v = View(18, 1, 8)
    tracks = song(v)
    arr = arrange(tracks, v, 922, 17.5, loop=(37, 45, True), punch=(41, 45, False), pinned=master(), scroll=(0, .9), vscroll=(0, .92))
    body = inspector() + '<div class="st-centre">' + arr + lowerzone(False) + '</div>'
    hl = helpline('Clip &middot; Solo', 'Body.', ['|Drag|move', '&#8997;|Drag|copy', '&#8679;|Drag|ignore snap', '|Double-click name|rename', '0||mute', '&#8984;T||split at playhead'], msg='Trimmed &ldquo;Solo&rdquo;')
    return screen(body, toolbar('play'), hl)

def screen_b():
    v = View(14, 1, 8)
    tracks = song(v, small=True)
    drag = '<span class="st-drag" style="left:300px;top:150px">%sNBandEQ</span><svg class="mk-cursor" style="left:292px;top:160px" width="14" height="14"><use href="#i-pointer"/></svg>' % ic('plus', 10)
    # drop target: the Bass wet track row
    tracks[9]['sel'] = False
    arr = arrange(tracks, v, 682, 17.5, loop=(37, 45, True), pinned=master(), scroll=(0, 1), vscroll=(0, 1),
                  overlay='<i style="position:absolute;left:0;right:0;top:%dpx;height:23px;box-shadow:inset 0 0 0 1px var(--lr-sel);z-index:7"></i>' % (24 * 7) + drag)
    body = inspector() + '<div class="st-centre">' + arr + lowerzone(True, 270) + '</div>' + browser()
    hl = helpline('NBandEQ', 'Effect, built into macOS. Dragging onto Electric (Yash &middot; wet).', ['|Drop on a track|add at the end of its effects', '|Drop on the Effects list|add at that place', '&#9099;||cancel'])
    return screen(body, toolbar('play', brow=True, lz=True), hl)

def screen_d():
    v = View(56, 29, 0)
    H = 44
    def take_lane(n, name, segs, sym):
        parts = []
        for a, b, used in segs:
            parts.append(clip(v, a, b, '', sym, 24, 'st-clip--take' + ('' if used else ' is-unused')))
        head = ('<span class="st-th__name">%s</span><span class="st-th__sub">%s</span><span class="st-mini">%s</span><span class="st-mini" title="Use this take throughout">All</span>'
                % ('Take %d' % n, name, ic('speaker', 12)))
        return dict(h=26, head=head, lane=''.join(parts))
    t = []
    t.append(T('Full band takes', 'folder &middot; 12 tracks', 'o', 24, 0, 'folder', band='Take 3', open=False, ov=[('d', 29, 49), ('d', 29, 49), ('g', 29, 49), ('b', 29, 49), ('v', 29, 47)]))
    comp = [(37, 39.5, 'Solo', 'w-solo1', {'sub': 'comp &middot; take 1'}), (39.5, 42, '2', 'w-solo2', {'sub': ''}), (42, 43.25, '3', 'w-solo3', {}), (43.25, 45, '2', 'w-solo2', {})]
    es = T('Electric solo', 'Yash &middot; dry', 'g', 66, 0, clips=comp, sel=True, lvl=(.68, .8), pan=(.62, 'R25'), vol=(.80, '&#8722;2.0'), takes=3, takes_open=True)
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
             + '<span class="st-ascale" style="top:2px">+6</span><span class="st-ascale" style="top:%dpx">0</span><span class="st-ascale" style="bottom:2px">&#8722;&#8734;</span>' % (ay(0) - 4)
             + '<span class="st-gainh" style="left:%.1fpx;top:%.1fpx;transform:translate(8px,-18px)">30.3.1 &nbsp;&#8722;4.0 dB</span>' % (v.x(31.5), ay(-4)))
    ahead = ('<span class="lr-select lr-select--s" style="width:74px">Volume</span><span class="lr-field lr-field--s lr-field--num" style="width:56px">&#8722;4.0<span class="lr-field__unit">dB</span></span>'
             '<span class="lr-select lr-select--s" style="width:60px">Read</span><span class="lr-grow"></span><span class="st-mini st-mini--flat">%s</span>' % ic('plus', 10))
    vd = T('Vocals double', 'Yash &middot; wet', 'v', H, 0, clips=[(29, 37, 'Chorus double', 'w-dbl')], lvl=(.5, .62), pan=(.72, 'R45'), vol=(.71, '&#8722;4.0'), auto=True)
    vd['subs'] = [dict(h=57, head=ahead, lane=alane)]
    t.append(vd)
    t.append(T('Vocals', 'Yash &middot; wet', 'v', H, 0, clips=[(29, 47, 'Take 3', 'w-vox')], lvl=(.52, .7), vol=(.8, '&#8722;2.5'), takes=3))
    t.append(T('Reverb', 'bus', 'o', H, 0, 'bus', lvl=(.44, .58), vol=(.7, '&#8722;9.0')))
    # a swipe in progress on take 3 (bars 43.25 to 44.5)
    ytop = 24 + 66
    sw = ('<i class="st-band st-band--sel" style="left:%.1fpx;width:%.1fpx;top:%dpx;bottom:auto;height:25px"></i>' % (v.x(43.25), 1.25 * 56, ytop)
          + '<svg class="mk-cursor" style="left:%.1fpx;top:%dpx" width="14" height="14"><use href="#i-range"/></svg>' % (v.x(44.5) - 7, ytop + 5))
    xf = ''.join('<i class="st-xf" style="left:%.1fpx;top:%dpx;bottom:auto;height:50px"></i>' % (v.x(b), 24 + 14) for b in (39.5, 42, 43.25))
    arr = arrange(t, v, 1162, 40.6, loop=(37, 45, True), pinned=master(), every=1, tevery=2, scroll=(.55, .4), vscroll=(0, 1), overlay=sw + xf, n='16 tracks')
    body = '<div class="st-centre">' + arr + lowerzone(False) + '</div>'
    hl = helpline('Take 3 &middot; best ending', 'Take lane of Electric solo. Using 43.1.2 to 44.3.', ['*|Drag across|use this stretch', '|Click a piece|use it', '|Double-click|use the whole take', '&#8997;|Click|listen to this take alone', '&#8679;|Drag|ignore snap', '&#8679;A||hide take lanes'])
    return screen(body, toolbar('play', bars='40.3', time='1:19.2', insp=False), hl)

def screen_e():
    v = View(30, 1, 8)
    ph = 23.52
    H = 44
    r = {'cls': 'is-rec'}
    def rt(name, sub, c, sym, kind='audio', h=H, lvl=(.7, .85), **kw):
        return T(name, sub, c, h, 1, kind, clips=[(1 if sym not in ('w-vox', 'w-voxdry') else 1, ph, 'Take 4', sym, r)], arm=True, rec=True, lvl=lvl, dis=True, **kw)
    t = []
    t.append(T('Full band takes', 'folder &middot; recording take 4', 'o', 24, 0, 'folder', band='Take 4', dis=True, ov=[]))
    t.append(rt('Drums', 'Mason &middot; wet', 'd', 'w-drums', lvl=(.86, .93)))
    t.append(rt('Drums', 'Mason &middot; MIDI', 'd', 'n-drums', 'midi'))
    t.append(rt('Electric', 'Yash &middot; wet', 'g', 'w-gtr', lvl=(.62, .8), mon=True))
    t.append(rt('Electric', 'Yash &middot; dry', 'g', 'w-gtrdry', h=24, lvl=(.5, .7)))
    t.append(rt('Bass', 'John &middot; wet', 'b', 'w-bass', lvl=(.8, 1.0), clipl=True))
    t.append(rt('Bass', 'John &middot; dry', 'b', 'w-bass', h=24, lvl=(.7, .82)))
    t.append(rt('Vocals', 'Yash &middot; wet', 'v', 'w-vox', lvl=(.55, .72)))
    t.append(rt('Vocals', 'Yash &middot; dry', 'v', 'w-voxdry', h=24, lvl=(.5, .66)))
    t.append(T('Electric solo', 'Yash &middot; dry', 'g', H, 0, clips=[(37, 45, 'Solo', 'w-solo2', {'sub': 'take 2'})], lvl=(0, 0), dis=True, takes=3, pan=(.62, 'R25')))
    t.append(T('Vocals double', 'Yash &middot; wet', 'v', H, 0, clips=[(13, 21, 'Chorus double', 'w-dbl'), (29, 37, 'Chorus double', 'w-dbl')], lvl=(.5, .62), dis=True, pan=(.72, 'R45')))
    t.append(T('Reverb', 'bus', 'o', H, 0, 'bus', lvl=(.44, .58), vol=(.7, '&#8722;9.0'), dis=True))
    arr = arrange(t, v, 1162, ph, loop=(37, 45, False), pinned=master(), rec=True, every=1, tevery=4, scroll=(0, .62), vscroll=(0, 1), dis=True, n='12 tracks')
    body = '<div class="st-centre">' + arr + lowerzone(False) + '</div>'
    hl = helpline('+ Track', 'Add a track.', [], bad='Not while recording: press Space or Stop first', right='Take 4 is being saved as it records')
    return screen(body, toolbar('rec', bars='23.3', time='0:45.0', insp=False, loop=False), hl, rec=('Take 4', '00:45'))

def screen_f():
    v = View(30, 1, 8)
    first = ('<div class="st-first"><div class="st-first__in"><div class="lr-empty__title">Nothing recorded in this song yet</div>'
             '<div class="lr-empty__text" style="max-width:380px">Record everyone in the room in one press. Each player gets their own tracks; you can listen back straight away.</div>'
             '<div class="lr-empty__actions"><span class="lr-btn lr-btn--l lr-btn--rec" style="padding:0 12px;font-size:12px">%s<span class="lr-t1">Record the band</span>%s</span>'
             '<span class="lr-btn lr-btn--l" style="padding:0 12px;font-size:12px">Import audio...</span><span class="lr-btn lr-btn--l" style="padding:0 12px;font-size:12px">New track...</span></div>'
             '<div class="st-first__who"><span class="lr-t3">In the room:</span><span style="--lr-id:var(--lr-id-drums)"><i></i>Mason &middot; Drums</span><span style="--lr-id:var(--lr-id-guitar)"><i></i>Yash &middot; Electric</span>'
             '<span style="--lr-id:var(--lr-id-vocals)"><i></i>Yash &middot; Vocals</span><span style="--lr-id:var(--lr-id-bass)"><i></i>John &middot; Bass</span></div>'
             '<div class="lr-t3" style="font-size:11px">Click on &middot; 1 bar count-in &middot; 120 bpm &middot; stop with Space</div></div></div>') % (ic('rec', 12), key('R'))
    arr = arrange([], v, 1162, 1, every=1, tevery=4, overlay=first, stopped=True, scroll=(0, 1), vscroll=(0, 1), n='No tracks')
    body = '<div class="st-centre">' + arr + lowerzone(False) + '</div>'
    hl = helpline('Record the band', 'Arms every player in the room, counts in one bar and records one take from the start of the song.', ['R||record', 'Space||stop'], right='Not saved yet: recording gives it a folder')
    return screen(body, toolbar('stop', bars='1.1', time='0:00.0', insp=False, loop=False, songs=1), hl)

def screen_h():
    v = View(16, 1, 8)
    tracks = song(v, big_sel=False)
    tracks[0]['band'] = 'Take 3'
    arr = arrange(tracks, v, 850, 17.5, loop=(37, 45, True), pinned=master(), hw=240, scroll=(0, .95), vscroll=(0, .8))
    body = '<div class="st-centre">' + arr + lowerzone(False) + '</div>'
    hl = helpline('Loop range', 'Bars 37 to 45.', ['|Drag ends|resize', '|Drag middle|move', 'L||on / off', '&#8984;L||loop the selection'])
    return screen(body, toolbar('stop', insp=False, narrow=True), hl, w=1100, h=700, narrow=True)

def board_c():
    v = View(18, 1, 8)
    hs = []
    base = dict(lvl=(.7, .8), pan=(.3, 'L40'), vol=(.72, '&#8722;8.0'), takes=3, inp='Input 3')
    for h, extra in ((24, {}), (44, {}), (66, {'sel': True, 'arm': True, 'mon': True})):
        t = T('Electric', 'Yash &middot; wet', 'g', h, 1, **dict(base, **extra))
        hs.append(header(t))
    left = ('<div style="position:absolute;left:24px;top:26px"><div class="mk-x2" style="width:268px;border:1px solid var(--lr-line)">%s</div></div>') % ''.join(hs)
    tags = []
    def tag(x, y, a, b=''):
        tags.append('<div class="mk-tag" style="left:%dpx;top:%dpx"><b>%s</b>%s</div>' % (x, y, a, '<small>%s</small>' % b if b else ''))
    tag(578, 30, 'Small, 24 px (one row)', 'Stripe, name, player and kind, I R M S, meter with clip light. Double-click the name to rename.')
    tag(578, 96, 'Medium, 44 px (two rows): the default', 'Adds take lanes (with count), automation, volume with its value, pan with its value.')
    tag(578, 196, 'Large, 66 px and taller (three rows)', 'Adds input, output and automation mode. Shown selected, armed and monitoring.')
    tag(578, 252, 'Kind is plain text after the player&rsquo;s name', '&ldquo;wet&rdquo;, &ldquo;dry&rdquo;, &ldquo;MIDI&rdquo;, &ldquo;output 3/4&rdquo;, &ldquo;bus&rdquo;: never a chip. The help line gives its one-sentence meaning.')
    # clip close-up
    vc = View(40, 37, 0)
    cw, ch = 8 * 40 - 1, 66
    cl = clip(vc, 37, 45, 'Solo', 'w-solo2', 66, 'is-sel', fades_extra(vc, 37, 45, .7, 1.2, '&#8722;2.0 dB') + '<span class="st-clip__badge">%s3</span>' % ic('layers', 10), 'take 2')
    cx, cy = 600, 372
    right = ('<div style="position:absolute;left:%dpx;top:%dpx"><div class="mk-x2"><div class="st-lanes" style="width:%dpx;height:%dpx;--ps:40px;--pw:10px;--x0:0px;border:1px solid var(--lr-line)">'
             '<div class="st-lane is-sel" style="height:66px;--lr-id:var(--lr-id-guitar)">%s</div></div></div></div>') % (cx, cy, cw + 60, ch, cl)
    Z = []
    def zone(x, y, w, h, n, lx=None, ly=None):
        lx = x + 2 if lx is None else lx
        ly = y + 2 if ly is None else ly
        Z.append('<i class="mk-zone" style="left:%dpx;top:%dpx;width:%dpx;height:%dpx"></i><span class="mk-tag" style="left:%dpx;top:%dpx;color:var(--lr-text-on-lit);background:var(--lr-text-1);padding:0 4px;border-radius:2px;font-weight:600;z-index:4">%s</span>' % (cx + x, cy + y, w, h, cx + lx, cy + ly, n))
    W2, H2 = cw * 2, ch * 2
    zone(1, 28, 26, 30, '1'); zone(W2 - 26, 28, 26, 30, '2')
    zone(W2 // 2 - 50, 30, 100, 30, '3', W2 // 2 - 68, 36)
    zone(1, 60, 14, H2 - 62, '4'); zone(W2 - 14, 60, 14, H2 - 62, '5')
    zone(30, 1, W2 - 60, 25, '6', W2 - 52, 5)
    zone(60, 64, W2 - 120, H2 - 68, '7')
    zone(4, H2 - 38, 50, 34, '8')
    zone(W2 + 6, 4, 108, 60, '9'); zone(W2 + 6, 68, 108, 60, '10')
    leg = [('1', 'Fade in', 'top-left corner: drag right'), ('2', 'Fade out', 'top-right corner: drag left'), ('3', 'Clip gain', 'top-centre handle: drag up or down'),
           ('4', 'Trim start', 'left edge below the fade'), ('5', 'Trim end', 'right edge below the fade'), ('6', 'Clip header', 'drag moves; double-click renames'),
           ('7', 'Body', 'drag moves; Opt-drag copies'), ('8', 'Takes badge', 'click opens the take lanes'), ('9', 'Empty lane, upper half', 'drag draws a time range'), ('10', 'Empty lane, lower half', 'drag a box to select clips')]
    lx, ly = cx, cy + H2 + 22
    L = []
    for i, (n, a, b) in enumerate(leg):
        col, row = i // 5, i % 5
        L.append('<div class="mk-tag" style="left:%dpx;top:%dpx"><span style="display:inline-block;width:22px;color:var(--lr-text-on-lit);background:var(--lr-text-1);text-align:center;border-radius:2px;font-weight:600;margin-right:6px">%s</span><b>%s</b> &nbsp;<span class="lr-t3">%s</span></div>' % (lx + col * 400, ly + row * 20, n, a, b))
    tag(cx, cy - 24, 'Clip at 2x: the smart pointer&rsquo;s hot zones', '')
    return '<div class="mk-board" style="height:640px">%s%s%s%s%s</div>' % (left, ''.join(tags), right, ''.join(Z), ''.join(L))

def board_g():
    def mi(text, k='', cls=''):
        return '<div class="lr-menu__item%s">%s%s</div>' % (' ' + cls if cls else '', text, '<span class="lr-menu__key">%s</span>' % k if k else '')
    sepm = '<div class="lr-menu__sep"></div>'
    add = ('<div class="lr-menu" style="min-width:250px"><div class="lr-menu__title">Record a player (makes their tracks, armed)</div>'
           + mi('Mason &middot; Drums', '', 'is-checked') + mi('Yash &middot; Electric', '', 'is-checked') + mi('Yash &middot; Vocals', '', 'is-checked') + mi('John &middot; Bass', '', 'is-checked')
           + sepm + mi('Audio track', '&#8679;&#8984;T', 'is-hl') + mi('MIDI track', '&#8997;&#8984;T') + mi('Folder') + mi('Bus') + mi('Song master', 'in this song', 'is-disabled')
           + sepm + mi('A track for each drum output in use (3)') + mi('Import audio or MIDI...', '&#8679;&#8984;I') + '</div>')
    ctx = ('<div class="lr-menu" style="min-width:232px"><div class="lr-menu__title">Electric solo</div>'
           + mi('Rename...', '&#8617;') + mi('Colour', '', 'has-sub') + sepm
           + mi('Arm', '&#8679;R') + mi('Mute', 'M') + mi('Solo', 'S') + mi('Monitor input', '&#8679;I') + sepm
           + mi('Show automation', 'A') + mi('Show take lanes', '&#8679;A', 'is-checked') + mi('Flatten takes') + sepm
           + mi('Move up', '&#8997;&#8593;') + mi('Move down', '&#8997;&#8595;') + mi('Show in inspector', 'I', 'is-hl') + sepm
           + mi('Delete track', '&#8984;&#9003;') + '</div>')
    clipm = ('<div class="lr-menu" style="min-width:232px"><div class="lr-menu__title">Solo &middot; take 2</div>'
             + mi('Split at 40.3', '&#8984;T') + mi('Duplicate', '&#8984;D') + mi('Mute', '0') + mi('Rename...') + sepm
             + mi('Take', '', 'has-sub') + mi('Remove fades') + sepm + mi('Loop the selection', '&#8984;L') + mi('Zoom to the selection', 'Z') + sepm + mi('Delete', '&#9003;') + '</div>')
    v = View(18, 1, 8)
    t1 = T('Electric solo', 'Yash &middot; dry', 'g', 44, 0, sel=True, lvl=(.6, .7), takes=3, takes_open=True, pan=(.62, 'R25'), vol=(.8, '&#8722;2.0'))
    t2 = T('Vocals double', 'Yash &middot; wet', 'v', 44, 0, lvl=(.5, .62), pan=(.72, 'R45'))
    col1 = ('<div style="position:absolute;left:24px;top:44px;width:268px;border:1px solid var(--lr-line)">%s</div><div style="position:absolute;left:30px;top:74px;z-index:5">%s</div>'
            % (corner().replace('lr-btn"', 'lr-btn is-pressed"', 1), add))
    col2 = ('<div style="position:absolute;left:372px;top:44px;width:268px;border:1px solid var(--lr-line)">%s%s</div><div style="position:absolute;left:470px;top:62px;z-index:5">%s</div>'
            % (header(t1), header(t2), ctx))
    col3 = '<div style="position:absolute;left:790px;top:44px;z-index:5">%s</div>' % clipm
    notes = ('<div class="mk-tag" style="left:24px;top:16px"><b>+ Track menu</b> &nbsp;<span class="lr-t3">13 rows; no explaining sentences</span></div>'
             '<div class="mk-tag" style="left:372px;top:16px"><b>Track right-click</b> &nbsp;<span class="lr-t3">every row is also in the Track menu</span></div>'
             '<div class="mk-tag" style="left:790px;top:16px"><b>Clip right-click</b> &nbsp;<span class="lr-t3">every row is also in the Edit menu</span></div>'
             '<div class="mk-tag" style="left:1070px;top:44px;white-space:normal;width:340px;line-height:1.5"><b>Moved out of the menus</b><small style="margin-top:4px">'
             'Effects (add, open, bypass, reorder, remove): inspector Effects list, lower zone Effects, browser drag.<br>'
             'Output and sends with levels: inspector, large header, Song mixer.<br>'
             'Separate drum outputs: + Track menu and inspector Input.<br>'
             'Clip gain steps: gain handle on the clip and the inspector&rsquo;s typed field.<br>'
             'Take choice, name, delete: take lanes and inspector.<br>'
             'Loop, punch and marker commands: ruler handles, marker lane, Transport menu.</small></div>')
    return '<div class="mk-board" style="height:420px">%s%s%s%s</div>' % (notes, col2, col3, col1)

def build():
    out = ['<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>Live Room: Studio main window</title>'
           '<link rel="stylesheet" href="tokens.css"><style>', CSS, '</style></head><body class="lr">', defs()]
    out.append(cap('a', 'A song mid-work', 'Band folder with take 3 chosen, per-player wet and dry tracks, drum outputs in a sub-folder, a MIDI drum track, overdubs, a bus and the Song master pinned at the foot. '
                   'Inspector open on the selected track and clip; loop on the Solo (light bar in the ruler), a punch range set but off (dim red bar under it); lower zone collapsed. Chrome is 36 + 32 + 22 px.'))
    out.append(screen_a())
    out.append(cap('b', 'Browser and lower zone open, tracks at small height', 'Every header is one 24 px row and still shows name, kind, I R M S and a meter. An effect is being dragged from the browser onto a track. '
                   'The lower zone&rsquo;s contents belong to studio-lower.html; only its frame is drawn here.'))
    out.append(screen_b())
    out.append(cap('c', 'Close-ups at 2x', 'The track header at its three heights, and one clip with every hot zone of the smart pointer.'))
    out.append(board_c())
    out.append(cap('d', 'Take lanes with comping, and volume automation', 'Electric solo shows its three takes under the comp; the bright pieces are what is heard and a swipe is in progress on take 3. '
                   'Vocals double shows its volume curve with one point selected. Panels closed, zoomed to one bar per 56 px.'))
    out.append(screen_d())
    out.append(cap('e', 'Recording in progress', 'Band take 4. Armed rows carry the red wash and a growing red clip; the counter, playhead and shell are red. '
                   'Locked while recording (greyed): song tabs, tempo and signature, count-in, tools, + Track, take chooser, arm and input, Export.'))
    out.append(screen_e())
    out.append(cap('f', 'Empty song', 'What a beginner sees first. The ruler, grid and transport are already there; the three next steps are in the middle. R does the same as the first button.'))
    out.append(screen_f())
    out.append(cap('g', 'Menus', 'The + Track menu and the right-click menus, cut down to commands. Properties moved to the inspector.'))
    out.append(board_g())
    out.append(cap('h', 'Narrow window, 1100 px', 'Song tabs become one menu, the tool group becomes one menu button, zoom buttons move into the overflow at the right end, the header column narrows to 240 px. Nothing is removed.'))
    out.append(screen_h())
    out.append('</body></html>')
    with open(os.path.join(HERE, 'studio.html'), 'w') as f:
        f.write(''.join(out))

if __name__ == '__main__':
    build()
    print('wrote studio.html', os.path.getsize(os.path.join(HERE, 'studio.html')))

# Review aid: `python3 build-studio.py zoom` also writes _studio-zoom.html, the same page magnified, for
# checking pixels in a small preview pane. It is not a deliverable and can be deleted.
import sys
if __name__ == '__main__' and len(sys.argv) > 1 and sys.argv[1] == 'zoom':
    s = open(os.path.join(HERE, 'studio.html')).read()
    s = s.replace('</head>', '<style>html,body{width:800px;height:540px;overflow:hidden;padding:0!important}#pan{width:1440px;position:absolute;left:0;top:0}.mk-cap{display:none}.mk-screen,.mk-board{margin:0 0 20px 0!important}</style></head>')
    s = s.replace('<body class="lr">', '<body class="lr"><div id="pan">').replace('</body>', '</div></body>')
    open(os.path.join(HERE, '_studio-zoom.html'), 'w').write(s)
