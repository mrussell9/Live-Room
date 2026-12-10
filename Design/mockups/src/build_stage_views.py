#!/usr/bin/env python3
"""Writes ../stage-views.html (static HTML, no script in the output). Run: python3 build_stage_views.py
Design source for the Stage's revision R (Design/03-stage.md, 2026-12-10): the live room. The whole room, a player's
place with the entire rig, the pedal close-up, its states, the move, and the safe area. (Revision Q's version is in git
history.) It borrows the page head (tokens, the revision P stylesheet, the icon sprite) and the shell, toolbar and
Player settings markup from ../stage.html (revision P's mockup, built by build_stage.py).

Pictures, all reduced (img/stage-r-*.jpg):
  home    build-art/look/eight/home/home_a.png, the approved whole room with the band of eight (Cycles)
  yash    the left part of the same picture: a STAND-IN for Yash's place. The prototype's own view cuts the board off
  pedal   build-art/live-test/owner/knob_50_engine.png (the prototype), brightened here with a CSS filter
  move1, move2   build-art/live-test/owner/move_2 and move_6
The Nolly and Darkglass pedals are drawn here in SVG from art/pedals.py's sizes; no close-up of them has been rendered.
Positions are worked out from each pedal's knob places; on the pictures they are placed by hand."""
import os, re

HERE = os.path.dirname(os.path.abspath(__file__))
P = open(os.path.join(HERE, '..', 'stage.html'), encoding='utf-8').read()

css_p = P[P.index('<style>') + len('<style>'):P.index('</style>')]
sprites = P[P.index('<body class="lr">') + len('<body class="lr">'):P.index('<div class="mk-cap"')]
fa = P.index('(a) A four-piece')
chrome = P[P.index('<div class="mk-macbar">', fa):P.index('<div class="mk-body">', fa)]
insp = P[P.index('<div class="lr-panel st-insp"', fa):P.index('<div class="lr-help">', fa)]
insp = insp[:insp.rindex('</div></div>')] + '</div>'   # (drop the close of mk-body)
insp = insp.replace('>Cream</span>', '>Cream combo</span>')

CSS = css_p + '''
  /* ---------- Revision Q: views (prefix q-). Built from tokens only. ---------- */
  .q-room { position: relative; flex: 1 1 auto; min-height: 0; overflow: hidden; background: var(--lr-bg-0); }
  .q-margin { position: absolute; inset: -40px; background-position: center; background-size: cover; filter: blur(16px) brightness(.55); }
  .q-pic { position: absolute; background-size: 100% 100%; }
  .q-room svg.q-ol { position: absolute; left: 0; top: 0; overflow: visible; pointer-events: none; }
  .q-head { position: absolute; left: 8px; top: 8px; z-index: 8; display: flex; align-items: center; gap: 6px; }
  .q-head .lr-btn { height: 22px; gap: 4px; }
  .q-head__who { display: flex; align-items: center; gap: 6px; height: 26px; padding: 0 9px 0 7px; background: rgba(34,34,34,.9); border: 1px solid var(--lr-line);
                 border-left: 3px solid var(--lr-id); border-radius: var(--lr-r); box-sizing: border-box; white-space: nowrap; }
  .q-head__name { font-size: var(--lr-fs-l); font-weight: 600; color: var(--lr-text-1); max-width: 160px; overflow: hidden; text-overflow: ellipsis; }
  .q-head__place { font-size: var(--lr-fs-s); color: var(--lr-text-2); }
  .q-head .lr-dot { width: 6px; height: 6px; }
  .q-ptr { position: absolute; z-index: 10; width: 14px; height: 20px; }
  .q-story { width: 1440px; margin: 10px auto 0; display: flex; gap: 12px; }
  .q-shot { flex: 1; display: flex; flex-direction: column; gap: 6px; font-size: var(--lr-fs-s); color: var(--lr-text-2); line-height: 1.4; }
  .q-shot b { color: var(--lr-text-1); font-weight: 600; }
  .q-frame { position: relative; height: 204px; overflow: hidden; background: var(--lr-bg-0); outline: 1px solid #333; }
  .q-frame > i { position: absolute; inset: 0; background-size: 100% 100%; transform-origin: var(--ox) var(--oy); }
  .q-details { width: 1440px; margin: 10px auto 0; display: flex; gap: 16px; align-items: flex-start; }
  .q-col { display: flex; flex-direction: column; gap: 10px; font-size: var(--lr-fs-s); color: var(--lr-text-2); line-height: 1.4; }
  .q-col h4 { margin: 0; font-size: var(--lr-fs-s); font-weight: 600; color: var(--lr-text-1); }
  .q-hint { margin-left: 2px; display: flex; align-items: center; height: 26px; padding: 0 10px; background: rgba(42,42,42,.92); border: 1px solid var(--lr-line-soft); border-radius: var(--lr-r); font-size: var(--lr-fs-s); color: var(--lr-text-1); white-space: nowrap; }
  .pr-offer.q-quiet { background: rgba(34,34,34,.7); border-color: transparent; color: var(--lr-text-2); }
  /* ---------- Revision R: the close-up (prefix r-) ---------- */
  .r-dark { filter: brightness(2.1) contrast(.94); }
  .r-lab { position: absolute; z-index: 6; transform: translate(-50%, -50%); display: flex; align-items: center; justify-content: center; gap: 5px; height: 18px; padding: 0 6px; box-sizing: border-box;
           background: rgba(18,18,18,.86); border-radius: var(--lr-r); font-size: var(--lr-fs-s); font-weight: 600; color: var(--lr-text-1); white-space: nowrap; line-height: 14px; }
  .r-lab span { font-weight: 400; color: var(--lr-text-2); font-variant-numeric: tabular-nums; }
  .r-lab.two { flex-direction: column; gap: 0; height: 32px; padding: 2px 6px; }
  .r-lab.is-hover { background: var(--lr-bg-4); }
  .r-lab.is-turn { background: var(--lr-bg-3); outline: 1px solid var(--lr-sel); }
  .r-lab.is-turn span { color: var(--lr-text-1); font-weight: 600; }
  .r-lab.is-dim, .r-lab.is-dim span { color: var(--lr-text-3); }
  .r-lab.right { transform: translate(0, -50%); } .r-lab.left { transform: translate(-100%, -50%); }
  .r-plate { position: absolute; z-index: 6; transform: translate(-50%, -50%); height: 24px; padding: 0 10px; display: flex; align-items: center; gap: 7px; background: rgba(18,18,18,.86); border-radius: var(--lr-r);
             font-size: 15px; font-weight: 600; color: var(--lr-text-1); white-space: nowrap; }
  .r-plate.near { height: 18px; padding: 0 6px; font-size: var(--lr-fs-s); font-weight: 400; color: var(--lr-text-2); }
  .r-read { position: absolute; z-index: 6; transform: translate(-50%, -50%); font-size: 13px; color: #16201a; font-weight: 600; white-space: nowrap; display: flex; gap: 14px; }
  .r-lamp { position: absolute; z-index: 5; width: 14px; height: 14px; margin: -7px 0 0 -7px; border-radius: 50%; background: radial-gradient(circle, #fff 0 25%, var(--c) 45%, transparent 72%); box-shadow: 0 0 16px 5px var(--c); }
  .r-win { position: absolute; right: 8px; top: 8px; z-index: 8; height: 26px; }
  .r-msg { position: absolute; left: 50%; bottom: 5px; transform: translateX(-50%); z-index: 8; display: flex; align-items: center; gap: 8px; height: 26px; padding: 0 10px; box-sizing: border-box; background: rgba(42,42,42,.95);
           border: 1px solid var(--lr-line-soft); border-radius: var(--lr-r); font-size: var(--lr-fs-s); color: var(--lr-text-1); white-space: nowrap; }
  .r-msg .lr-btn { height: 18px; }
  .r-sep { color: var(--lr-text-2); font-size: 15px; }
  .r-pedname { display: flex; align-items: center; height: 26px; padding: 0 9px; box-sizing: border-box; background: rgba(34,34,34,.9); border: 1px solid var(--lr-line); border-radius: var(--lr-r); font-size: var(--lr-fs-l); font-weight: 600; color: var(--lr-text-1); white-space: nowrap; }
  .r-pedals { position: absolute; z-index: 7; transform: translateX(-50%); display: flex; align-items: center; gap: 6px; height: 22px; padding: 0 8px; box-sizing: border-box; background: rgba(42,42,42,.95); border: 1px solid var(--lr-line-soft); border-radius: var(--lr-r); font-size: var(--lr-fs-s); font-weight: 600; color: var(--lr-text-1); white-space: nowrap; }
  .r-pedals span { font-weight: 400; color: var(--lr-text-2); }
  .r-tip { position: absolute; z-index: 9; transform: translate(-50%, -100%); height: 20px; padding: 0 7px; display: flex; align-items: center; gap: 5px; background: var(--lr-bg-4); border: 1px solid var(--lr-line); border-radius: var(--lr-r); font-size: var(--lr-fs-s); font-weight: 600; color: var(--lr-text-1); white-space: nowrap; }
  .r-tip span { font-weight: 400; color: var(--lr-text-2); }
  .pr-more b { white-space: nowrap; }
  .r-380 .st-insp { width: 380px !important; }
  .r-row { width: 1440px; margin: 10px auto 0; display: flex; gap: 16px; align-items: flex-start; }
  .r-cell { display: flex; flex-direction: column; gap: 6px; font-size: var(--lr-fs-s); color: var(--lr-text-2); line-height: 1.4; }
  .r-cell b { color: var(--lr-text-1); font-weight: 600; }
  .r-cell .q-room { flex: none; outline: 1px solid #333; }
  .r-time { position: relative; width: 1440px; margin: 10px auto 0; height: 190px; background: var(--lr-bg-2); font-size: var(--lr-fs-s); color: var(--lr-text-2); }
  .r-time i { position: absolute; height: 18px; border-radius: 2px; background: var(--lr-bg-5); color: var(--lr-text-1); font-style: normal; padding: 0 6px; box-sizing: border-box; line-height: 18px; white-space: nowrap; overflow: hidden; }
  .r-time u { position: absolute; top: 18px; bottom: 0; width: 1px; background: #555; }
  .r-time em { position: absolute; font-style: normal; white-space: nowrap; }
  .q-swatch { position: relative; overflow: hidden; height: 44px; background: #2a1a10; outline: 1px solid #333; }
'''

HOME, YASH, PEDAL = 'img/stage-r-home.jpg', 'img/stage-r-yash.jpg', 'img/stage-r-pedal.jpg'
MIX = ('<span class="st-mixlink"><svg width="12" height="12" viewBox="0 0 16 16"><path d="M8 2.5a5.5 5.5 0 0 0-5.5 5.5v4.5h1.8V8a3.7 3.7 0 0 1 7.4 '
       '0v4.5h1.8V8A5.5 5.5 0 0 0 8 2.5z" fill="currentColor"/><rect x="2" y="9" width="3" height="5" rx="1" fill="currentColor"/><rect x="11" y="9" '
       'width="3" height="5" rx="1" fill="currentColor"/></svg>Mix</span>')
PTR = ('<svg class="q-ptr" style="left:{x}px;top:{y}px" viewBox="0 0 14 20"><path d="M1 1v15l4-4 3 7 2.5-1-3-7h5.5z" fill="#fff" stroke="#000" '
       'stroke-width="1"/></svg>')


def inst(name, live='on', lvl=.8, sel=False, standby=False, warn=None, mute=False):
    cls = 'st-inst' + (' is-selected' if sel else '') + (' is-standby' if standby else '')
    meter = ('<div class="lr-meter lr-meter--h is-off"><i class="lr-meter__clip"></i><i class="lr-meter__ch"></i><i class="lr-meter__ch"></i></div>' if standby else
             f'<div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i><i class="lr-meter__ch" style="--lvl:{lvl};--peak:{min(1, lvl + .08):.2f}"></i>'
             f'<i class="lr-meter__ch" style="--lvl:{lvl - .025:.3f};--peak:{min(1, lvl + .06):.2f}"></i></div>')
    light = {'on': 'st-live is-on', 'fixed': 'st-live is-fixed', 'off': 'st-live'}[live]
    m = 'lr-lb lr-lb--mute' + (' is-disabled' if standby else '') + (' is-on' if mute else '')
    line = f'<div class="st-warnline"><i class="lr-dot lr-dot--warn"></i>{warn}</div>' if warn else ''
    return (f'<div class="{cls}"><div class="lr-strip lr-strip--row"><i class="{light}"></i><div class="lr-plate"><span class="lr-plate__name">{name}</span></div>'
            f'<span class="lr-lbs"><span class="{m}">M</span></span>{meter}</div>{line}</div>')


def marker(name, idc, insts, w, sel=False, hover=False, headwarn=None):
    cls = 'st-marker st-m2' + (' is-selected' if sel else '')
    style = f'--lr-id:var(--lr-id-{idc});width:{w}px' + (';background:var(--lr-bg-3)' if hover and not sel else '')
    hw = f'<div class="st-warnline st-warnline--head"><i class="lr-dot lr-dot--warn"></i>{headwarn}</div>' if headwarn else ''
    return (f'<div class="{cls}" style="{style}"><div class="st-marker__head"><span class="st-marker__name">{name}</span><span class="lr-grow"></span>{MIX}</div>'
            f'{hw}{"".join(insts)}</div>')


def band(w, sel=None, hover=None):
    """The art's band of six, in strip order: across the whole room, left to right."""
    return ''.join([
        marker('Yash', 'guitar', [inst('Vocals', 'fixed', .93), inst('Electric', 'on', .83, sel == 'Yash'), inst('Acoustic', 'off', standby=True)], w, sel == 'Yash', hover == 'Yash'),
        marker('John', 'bass', [inst('Bass', 'on', .8)], w, sel == 'John', hover == 'John', headwarn='No headphones chosen'),
        marker('Ana', 'vocals', [inst('Vocals', 'fixed', .85)], w, sel == 'Ana', hover == 'Ana'),
        marker('Mason', 'drums', [inst('Drums', 'on', .9), inst('Vocal mic', 'fixed', .33, mute=True)], w, sel == 'Mason', hover == 'Mason'),
        marker('Priya', 'keys', [inst('Keys', 'on', .7, warn='No sound chosen')], w, sel == 'Priya', hover == 'Priya'),
        marker('Lee', 'guitar', [inst('Electric', 'on', .78)], w, sel == 'Lee', hover == 'Lee'),
    ])


def tag(name, idc, x, y, cls='', dot=None):
    d = f'<i class="lr-dot lr-dot--{dot}"></i>' if dot else ''
    return f'<div class="pr-tag {cls}" style="--lr-id:var(--lr-id-{idc});left:{x:.0f}px;top:{y:.0f}px"><span>{name}</span>{d}</div>'


def room(img, w, h, tags, outlines='', extra=''):
    """A view fitted by P1's rule: the render shown whole, as large as fits; the blurred copy stands in for the render's margin."""
    s = h / 840
    pw, ox = 1400 * s, (w - 1400 * s) / 2
    if pw > w:   # (narrower than the render: fit by width instead)
        s = w / 1400; pw, ox = w, 0
    oy = (h - 840 * s) / 2
    T = lambda x, y: (ox + x * s, oy + y * s)
    out = [f'<div class="q-room"><i class="q-margin" style="background-image:url({img})"></i>',
           f'<i class="q-pic" style="left:{ox:.0f}px;top:{oy:.0f}px;width:{pw:.0f}px;height:{840 * s:.0f}px;background-image:url({img})"></i>']
    if outlines:
        out.append(f'<svg class="q-ol" width="{w}" height="{h}"><g transform="translate({ox:.1f} {oy:.1f}) scale({s:.4f})">{outlines}</g></svg>')
    for t in tags:
        x, y = T(t[2], t[3])
        out.append(tag(t[0], t[1], x, y, *t[4:]))
    out.append(extra(T) if callable(extra) else extra)
    out.append('</div>')
    return ''.join(out)


def poly(points, colour, width_px, s=0.7833):
    pts = ' '.join(f'{x},{y}' for x, y in points)
    return f'<polygon points="{pts}" fill="none" stroke="{colour}" stroke-width="{width_px / s:.2f}" stroke-linejoin="round"/>'


def screen(cap, w, h, body, help_html, insp_html=None):
    return (f'<div class="mk-cap" style="width:{w}px">{cap}</div><div class="mk-screen" style="width:{w}px;height:{h}px">{chrome}'
            f'<div class="mk-body"><div class="pr-col">{body}</div>{insp_html or ""}</div>'
            f'<div class="lr-help">{help_html}</div></div></div>')


def helpline(name, text, acts):
    a = ''.join(f'<span class="lr-help__act">{k}<span>{v}</span></span>' for k, v in acts)
    return (f'<span class="lr-help__name">{name}</span><span>{text}</span>{a}'
            '<span class="lr-help__right"><span>All changes saved</span><span class="lr-key">?</span></span>')





# ================= Revision R =================
STRIP_H = 127
SAFE = dict(top=44, bottom=36, side=16)          # R3: the one safe area, the same insets at every size
fb = P.index('(b) Eight players')                 # the 1240-wide shell and toolbar, from revision P's frame (b)
chrome1240 = P[P.index('<div class="mk-macbar">', fb):P.index('<div class="mk-body">', fb)]
chrome1440 = chrome


def win(cap, w, h, body, help_html, insp_html=None, wide=False):
    """A whole window of w x h points (plus the 24 pt Mac menu bar the mockup draws above it)."""
    global chrome
    chrome = chrome1240 if w == 1240 else chrome1440
    out = screen(cap, w, h + 24, body, help_html, insp_html)
    return f'<div class="r-380">{out}</div>' if wide else out


def room_h(h):
    return h - 36 - 32 - 22 - STRIP_H - 1         # shell, toolbar, help line, strip and its line


def band8(w, sel=None, hover=None):
    return ''.join([
        marker('Yash', 'guitar', [inst('Vocals', 'fixed', .9), inst('Electric', 'on', .83, sel == 'Yash'), inst('Acoustic', 'off', standby=True)], w, sel == 'Yash', hover == 'Yash'),
        marker('John', 'bass', [inst('Bass', 'on', .8, sel == 'John')], w, sel == 'John', hover == 'John', headwarn=None if sel == 'John' else 'No headphones chosen'),
        marker('Ana', 'vocals', [inst('Vocals', 'fixed', .85)], w, sel == 'Ana'),
        marker('Mason', 'drums', [inst('Drums', 'on', .9), inst('Vocal mic', 'fixed', .33, mute=True)], w, sel == 'Mason'),
        marker('Ben', 'vocals', [inst('Vocals', 'fixed', .6)], w, sel == 'Ben'),
        marker('Priya', 'keys', [inst('Keys', 'on', .7, warn='No sound chosen')], w, sel == 'Priya'),
        marker('Zoe', 'guitar', [inst('Acoustic', 'on', .64)], w, sel == 'Zoe'),
        marker('Lee', 'guitar', [inst('Electric', 'on', .78)], w, sel == 'Lee'),
    ])


def strip(w, sel=None, hover=None):
    ew = max(168, min(240, (w - 16 - 8 * 7) // 8))
    hid = max(0, 8 - int((w - 8) // (ew + 8)))
    dot = '<i class="lr-dot lr-dot--warn"></i>' if hid > 2 else ''   # Priya's warning, when her entry is out of sight
    more = f'<div class="pr-more pr-more--r"><b>{hid} &rsaquo;{dot}</b></div>' if hid else ''
    return f'<div class="pr-strip" style="position:relative;height:{STRIP_H}px;overflow:hidden">{band8(ew, sel, hover)}{more}</div>'


def view(img, iw, ih, w, h, s, ox, oy, inner, cls=''):
    """A picture filling the room area: scale s, offset ox, oy. inner(T) gives what is drawn over it."""
    T = lambda x, y: (ox + x * s, oy + y * s)
    return (f'<div class="q-room" data-room="1" style="width:{w}px;height:{h}px"><i class="q-pic {cls}" style="left:{ox:.1f}px;top:{oy:.1f}px;width:{iw * s:.1f}px;height:{ih * s:.1f}px;'
            f'background-image:url({img})"></i>{inner(T)}</div>')


def ol(pts, T, colour='#b4b4b4', wd=1):
    p = ' '.join('%.1f,%.1f' % T(*q) for q in pts)
    return f'<svg class="q-ol" style="position:absolute;left:0;top:0;overflow:visible" width="1" height="1"><polygon points="{p}" fill="none" stroke="{colour}" stroke-width="{wd}"/></svg>'


HAND = ('<svg style="position:absolute;left:{x:.0f}px;top:{y:.0f}px;width:15px;height:21px;z-index:12" viewBox="0 0 14 20"><path d="M5 1.5a1.5 1.5 0 0 1 3 0V9l1-.2a1.4 1.4 0 0 1 1.6 1l.3-.1a1.4 1.4 0 0 1 1.7 1.1 '
        '1.4 1.4 0 0 1 1.4 1.4V15c0 2.5-2 4.5-4.5 4.5H7.5A4.5 4.5 0 0 1 3.2 16L1 12a1.3 1.3 0 0 1 2.2-1.3L5 13z" fill="#fff" stroke="#000"/></svg>')
CHEV = '<svg width="12" height="12"><use href="#i-prev"/></svg>'


def heading(name, place, idc='guitar', pedal=None, dot=None):
    d = f'<i class="lr-dot lr-dot--{dot}"></i>' if dot else ''
    tail = f'<span class="r-sep">&rsaquo;</span><span class="r-pedname">{pedal}</span>' if pedal else ''
    return (f'<div class="q-head" data-keep="1"><span class="lr-btn" style="height:26px">{CHEV if not pedal else ""}Whole room</span><span class="r-sep">&rsaquo;</span>'
            f'<span class="q-head__who" style="--lr-id:var(--lr-id-{idc})"><span class="q-head__name">{name}</span><span class="q-head__place">&middot; {place}</span>{d}</span>{tail}</div>')


WINBTN = '<span class="lr-btn r-win" data-keep="1">Open plugin window</span>'


def lab(x, y, name, val='', cls=''):
    v = f'<span>{val}</span>' if val else ''
    return f'<div class="r-lab {cls}" data-lab="1" style="left:{x:.1f}px;top:{y:.1f}px">{name}{v}</div>'


def plate(x, y, name, near=False):
    return f'<div class="r-plate{" near" if near else ""}" data-lab="1" style="left:{x:.1f}px;top:{y:.1f}px">{name}</div>'


def lamp(x, y, c='#9cc4ff'):
    return f'<i class="r-lamp" style="left:{x:.1f}px;top:{y:.1f}px;--c:{c}"></i>'


# ---------- the Tone King overdrive, on the prototype's own picture ----------
def toneking(w, h, vals=('50 %', '41 %', '22 %', '67 %'), turn=None, on=True, dim=False, missing=None, names=True, extra='', head=True, near=True, shade=True, hover=None):
    face_top, face_bot = SAFE['top'] + 26, h - SAFE['bottom'] + 2
    s = (face_bot - face_top) / (970 - 110)
    ox, oy = w / 2 - 870 * s, face_top - 110 * s

    def inner(T):
        o = []
        N = ('Drive', 'Level', 'Treble', 'Bass')
        K = ((748, None), (992, None), (752, 415), (988, 415))
        for i, (kx, ky) in enumerate(K):
            x = T(kx, 0)[0]
            y = face_top - 13 if i < 2 else T(0, ky)[1] + 108 * s + 12
            c = 'is-turn' if turn == i else 'is-hover' if hover == i else 'is-dim' if dim or missing == i else ''
            o.append(lab(x, y, N[i], '&hellip;' if dim else '' if missing == i else vals[i], c))
        o.append(plate(*T(870, 635), 'Overdrive 1'))
        o.append(lab(T(870, 0)[0], T(0, 910)[1], 'Loading&hellip;' if dim else ('On' if on else 'Off') if on != 'section' else 'On, not heard', '', 'is-dim' if dim else ''))
        if on is True and not dim:
            o.append(lamp(*T(1005, 785)))
        if near:
            o.append(plate(*T(215, 635), 'Compressor', True) + plate(*T(1545, 635), 'Overdrive 2', True))
        if head:
            o.append(heading('Yash', 'Front left', pedal='Overdrive 1') + WINBTN)
        o.append(extra(T) if callable(extra) else extra)
        return ''.join(o)
    return view(PEDAL, 1760, 1060, w, h, s, ox, oy, inner, 'r-dark')


# ---------- pedals drawn from art/pedals.py's sizes (mm, +y away from the player) ----------
def shade_hex(c, f):
    r = [int(c[i:i + 2], 16) for i in (1, 3, 5)]
    return '#%02x%02x%02x' % tuple(max(0, min(255, round(v * f))) for v in r)


def draw(ped, cx, cy, s, style):
    w, d, top = ped['w'], ped['d'], ped['top']
    X, Y = (lambda x: cx + x * s), (lambda y: cy - y * s)
    o = [f'<rect x="{X(-w / 2) - 2:.1f}" y="{Y(-d / 2) - 6:.1f}" width="{w * s + 4:.1f}" height="{11 * s:.1f}" rx="4" fill="{shade_hex(ped.get("base", top), .35)}"/>',
         f'<rect x="{X(-w / 2):.1f}" y="{Y(d / 2):.1f}" width="{w * s:.1f}" height="{d * s:.1f}" rx="{2.5 * s:.1f}" fill="{top}"/>',
         f'<rect x="{X(-w / 2):.1f}" y="{Y(d / 2):.1f}" width="{w * s:.1f}" height="{d * s:.1f}" rx="{2.5 * s:.1f}" fill="url(#r-sheen)"/>']
    for jx in (-w / 2 + 14, w / 2 - 14):
        o.insert(0, f'<rect x="{X(jx - 5):.1f}" y="{Y(d / 2 + 8):.1f}" width="{10 * s:.1f}" height="{10 * s:.1f}" fill="#8a8178"/>')
    for k in ped['knobs']:
        x, y, v = k[0], k[1], k[2]
        a = -150 + 300 * v
        r = 9.5 if style == 'nolly' else 7.8
        o.append(f'<circle cx="{X(x) + 2:.1f}" cy="{Y(y) + 3:.1f}" r="{r * s:.1f}" fill="#000" opacity=".35"/><circle cx="{X(x):.1f}" cy="{Y(y):.1f}" r="{r * s:.1f}" fill="#191919"/>'
                 f'<circle cx="{X(x):.1f}" cy="{Y(y):.1f}" r="{r * .7 * s:.1f}" fill="{"#262626" if not k[3:] else "#333"}" stroke="#3a3a3a"/>'
                 f'<line x1="{X(x):.1f}" y1="{Y(y) - r * .25 * s:.1f}" x2="{X(x):.1f}" y2="{Y(y) - r * .9 * s:.1f}" stroke="#eee" stroke-width="{1.3 * s:.1f}" transform="rotate({a:.0f} {X(x):.1f} {Y(y):.1f})"/>')
    for x, y, ax, v in ped.get('toggles', []):
        dx, dy = (v * 3.4, 0) if ax == 'x' else (0, v * 3.4)
        o.append(f'<circle cx="{X(x):.1f}" cy="{Y(y):.1f}" r="{3.4 * s:.1f}" fill="#a9a39a" stroke="#5c5750"/><line x1="{X(x):.1f}" y1="{Y(y):.1f}" x2="{X(x + dx):.1f}" y2="{Y(y + dy):.1f}" '
                 f'stroke="#eee6da" stroke-width="{1.9 * s:.1f}" stroke-linecap="round"/>')
    if ped.get('read'):
        o.append(f'<rect x="{X(-25):.1f}" y="{Y(45.5):.1f}" width="{50 * s:.1f}" height="{11 * s:.1f}" rx="2" fill="#93a79c" stroke="#222"/>')
    for x, y in ped['feet']:
        o.append(f'<circle cx="{X(x):.1f}" cy="{Y(y):.1f}" r="{8.5 * s:.1f}" fill="#77726b"/><circle cx="{X(x):.1f}" cy="{Y(y):.1f}" r="{6 * s:.1f}" fill="url(#r-chrome)"/>')
    for x, y in ped.get('lamps', []):
        o.append(f'<circle cx="{X(x):.1f}" cy="{Y(y):.1f}" r="{2.4 * s:.1f}" fill="#0c0c0c" stroke="#7a746c"/>')
    return ''.join(o)


DEFS = ('<defs><linearGradient id="r-sheen" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".16"/><stop offset=".5" stop-color="#fff" stop-opacity="0"/>'
        '<stop offset="1" stop-color="#000" stop-opacity=".28"/></linearGradient><radialGradient id="r-chrome" cx=".4" cy=".3"><stop offset="0" stop-color="#fff"/><stop offset=".6" stop-color="#b5aea4"/>'
        '<stop offset="1" stop-color="#615b53"/></radialGradient></defs>')

STD2x2 = lambda vals, r=1: [(-14.5, 39, vals[0]), (14.5, 39, vals[1]), (-14.5, 13, vals[2]), (14.5, 13, vals[3])]
N_OD2 = dict(name='Overdrive 2', w=66, d=122, top='#c06a45', knobs=STD2x2((.5, .6, .4, .5)), feet=[(0, -37)], lamps=[(0, -11)])
N_D2 = dict(name='Delay 2', w=150, d=120, top='#74898d', read=True, knobs=[(-54, 38, .3), (54, 38, .35), (-49.5, 8, .5), (-16.5, 8, .62), (16.5, 8, .2), (49.5, 8, .5)],
            toggles=[(-12, 52, 'x', 0), (12, 52, 'x', -1)], feet=[(-45, -36), (45, -36)], lamps=[(-30, -36), (30, -36)])
N_RV = dict(name='Reverb', w=66, d=122, top='#9c6570', knobs=STD2x2((.3, .5, .2, .5)), feet=[(0, -37)], lamps=[(0, -11)])
D_FZ = dict(name='Fuzz', w=66, d=122, top='#9a7071', base='#2D1716', knobs=STD2x2((.6, .5, .5, .9)), feet=[(0, -37)], lamps=[(-18, -37)])
D_PR = dict(name='Preamp &middot; B7K', w=150, d=120, top='#3f3e40', base='#777475',
            knobs=[(-49.5, 38, .55), (-16.5, 38, .7), (16.5, 38, .5), (49.5, 38, .35), (-49.5, -2, .5), (-16.5, -2, .5), (16.5, -2, .6), (49.5, -2, .45)],
            toggles=[(-33, 25.5, 'y', 1), (-33, 14, 'y', 1), (33, 25.5, 'y', 0), (33, 14, 'y', -1)], feet=[(-54, -42), (54, -42)], lamps=[(-40, -42), (40, -42)])
D_CH = dict(name='Chorus', w=66, d=122, top='#9aa8b2', base='#37434C', knobs=[(-14.5, 39, .3), (14.5, 39, .5), (0, 13, .4)], toggles=[(0, 36, 'y', 1)], feet=[(0, -37)], lamps=[(-18, -37)])


def fits(row, s):
    """One line per label when every neighbour in the row clears the next by 4 pt; else the value goes under the name."""
    wd = lambda l: 6.5 * (len(l[1]) + len(l[2])) + 19
    row = sorted(row)
    return all((b[0] - a[0]) * s >= (wd(a) + wd(b)) / 2 + 4 for a, b in zip(row, row[1:]))


def closeup(w, h, left, ped, right, style, who, above, under, beside, feet, extra='', crown=None, gapl=19, gapr=19, read=None, lampc='#b58cff', hi=None):
    # the scale depends on whether the row above the pedal takes one line or two, which depends on the scale
    for two in (False, True):
        top = SAFE['top'] + (46 if two else 32) + (20 if crown else 0)
        s = min(5.5, (h - SAFE['bottom'] - 8 - top) / ped['d'])
        if two or fits(above, s):
            break
    cx, cy = w / 2, top + ped['d'] * s / 2
    X, Y = (lambda x: cx + x * s), (lambda y: cy - y * s)
    lx, rx = cx - (ped['w'] / 2 + gapl + left['w'] / 2) * s, cx + (ped['w'] / 2 + gapr + right['w'] / 2) * s
    o = [f'<svg style="position:absolute;inset:0" width="{w}" height="{h}">{DEFS}<rect width="{w}" height="{h}" fill="#0d0c0b"/><g opacity=".62">{draw(left, lx, cy, s, style)}{draw(right, rx, cy, s, style)}</g>{draw(ped, cx, cy, s, style)}</svg>']
    for row, y0, sign in ((above, ped['d'] / 2, -1), (under, None, 1)):
        one = fits(row, s)
        for x, n, v, ky, *c in row:
            c = ' '.join(c) + (' is-turn' if hi == n else '')
            half = 9 if one else 16
            y = Y(y0) - half - (10 if not one else 8) if sign < 0 else Y(ky) + (9.5 if style == 'nolly' else 7.8) * s + half + 4
            o.append(lab(X(x), y, n, v, c + ('' if one or not v else ' two')))
    if crown:                                      # a switch between the two upper knobs: its label one line higher than theirs
        o.append(lab(X(crown[0]), Y(ped['d'] / 2) - (37 if fits(above, s) else 54), crown[1], crown[2]))
    for x, y, n, v in beside:                      # a toggle between the rows: its name to the left, its word to the right
        o.append(lab(X(x - 5.5), Y(y), n, '', 'left') + lab(X(x + 5.5), Y(y), f'<span>{v}</span>', '', 'right'))
    for x, y, t, lit in feet:
        o.append(lab(X(x), Y(y) + 8.5 * s + 12 if h > 500 else Y(y) + 8.5 * s + 10, t))
        if lit:
            o.append(lamp(X(x + (14 if x < 0 else -14)), Y(y), lampc))
    ny = -20 if style == 'nolly' else -14           # clear of the lamp: Nolly's is in the middle, above the footswitch
    o.append(plate(cx, Y(-38 if ped['w'] > 100 else ny), ped['name']))
    o.append(plate(max(56, lx), Y(ny), left['name'], True) + plate(min(w - 50, rx), Y(ny), right['name'], True))
    if read:
        o.append(f'<div class="r-read" style="left:{cx:.1f}px;top:{Y(40):.1f}px">{read}</div>')
    o.append(heading(*who, pedal=ped['name']) + WINBTN + extra)
    return f'<div class="q-room" data-room="1" style="width:{w}px;height:{h}px">{"".join(o)}</div>'


def nolly_delay(w, h, **k):
    return closeup(w, h, N_OD2, N_D2, N_RV, 'nolly', ('Lee', 'Front right'),
                   [(-54, 'Mix', '30 %', 0), (-12, 'Sync', 'Daw', 0), (12, 'Ping pong', 'Off', 0), (54, 'Feedback', '35 %', 0)],
                   [(-49.5, 'Low cut', '280 Hz', 8), (-16.5, 'Note', '1/8D', 8), (16.5, 'Mod', '20 %', 8), (49.5, 'High cut', '2.75 kHz', 8)],
                   [], [(-45, -36, 'On', True)], read='<span>1/8D</span>', gapl=40, **k)


N_CP = dict(name='Compressor', w=66, d=122, top='#b9b8b4', knobs=[(-14.5, 39, .4), (14.5, 39, .5)], toggles=[(0, 20, 'x', -1)], feet=[(0, -37)], lamps=[(0, -11)])
N_O1 = dict(name='Overdrive 1', w=66, d=122, top='#578f82', knobs=[(-14.5, 39, .6), (14.5, 39, .5), (0, 13, .45)], toggles=[(0, 36, 'y', -1)], feet=[(0, -37)], lamps=[(0, -11)])
N_D1 = dict(name='Delay 1', w=66, d=122, top='#856793', knobs=STD2x2((.3, .4, .5, .5)), toggles=[(0, 26, 'y', -1)], feet=[(0, -37)], lamps=[(0, -11)])


def nolly_od1(w, h, **k):
    return closeup(w, h, N_CP, N_O1, N_D1, 'nolly', ('Lee', 'Front right'), [(-14.5, 'Drive', '60 %', 0), (14.5, 'Level', '50 %', 0)], [(0, 'Tone', '45 %', 13)], [],
                   [(0, -37, 'Off', False)], crown=(0, 'Bright', 'Off'), **k)


def darkglass(w, h, **k):
    return closeup(w, h, D_FZ, D_PR, D_CH, 'darkglass', ('John', 'Back left', 'bass'),
                   [(-49.5, 'Master', '55 %', 0), (-16.5, 'Blend', '70 %', 0), (16.5, 'Level', '50 %', 0), (49.5, 'Drive', '35 %', 0)],
                   [(-49.5, 'Bass', '50 %', -2), (-16.5, 'Low mids', '50 %', -2), (16.5, 'High mids', '60 %', -2), (49.5, 'Treble', '45 %', -2)],
                   [(-33, 25.5, 'Attack', 'Neutral'), (-33, 14, 'Low mids at', '500 Hz'), (33, 25.5, 'Grunt', 'Cut'), (33, 14, 'High mids at', '750 Hz')],
                   [(-54, -42, 'Distortion on', True), (54, -42, 'Preamp on', True)], gapr=40, lampc='#6fa8ff', **k)


def cap(html, w=1440):
    return f'<div class="mk-cap" style="width:{w}px">{html}</div>'


# ---------- (a) the whole room ----------
H1 = room_h(900)
s_a = 1440 / 1500
tags_a = [('Yash', 'guitar', 150, 812), ('John', 'bass', 425, 618, '', 'warn'), ('Ana', 'vocals', 548, 838), ('Mason', 'drums', 750, 612), ('Ben', 'vocals', 952, 838),
          ('Priya', 'keys', 1072, 572, '', 'warn'), ('Zoe', 'guitar', 1198, 604), ('Lee', 'guitar', 1290, 800)]


def over_a(T):
    o = [tag(t[0], t[1], *T(t[2], t[3]), *t[4:]) for t in tags_a]
    return ''.join(o)


a = win('<b>(a) The whole room, 1440 x 900, the band of eight, nobody selected.</b> Unchanged from revision Q except that the picture fills its area (no blurred sides), there are eight places, and the engine draws it. '
        'Picture: the approved Cycles render, cropped as the live camera would frame it at this shape. The pedals are too small to turn here: a click on a board goes to its player, like a click on any of their gear.',
        1440, 900, view(HOME, 1500, 900, 1440, H1, s_a, 0, -158, over_a) + strip(1440),
        helpline('The room.', '', [('Click', 'a player to see their place')]))

# ---------- (b) Yash's place ----------
W1 = 1440 - 300
s_b = W1 / 1478
OD1 = [(478, 634), (520, 620), (545, 642), (541, 650), (502, 664)]


def over_b(T):
    px, py = T(512, 618)
    tx, ty = T(418, 792)
    return (heading('Yash', 'Front left') + ol(OD1, T, '#e8e8e8', 1.5)
            + f'<div class="r-tip" data-lab="1" style="left:{px:.0f}px;top:{py - 5:.0f}px">Overdrive 1<span>on</span></div>' + HAND.format(x=px + 1, y=py + 18)
            + lamp(*T(499, 633)).replace('class="r-lamp"', 'class="r-lamp" data-s="1"').replace('--c', 'transform:scale(.45);--c')
            + f'<div class="r-pedals" data-lab="1" style="left:{tx + 78:.0f}px;top:{ty:.0f}px">Pedals<span>Tone King Imperial MKII</span><svg width="10" height="10" style="transform:scaleX(-1)"><use href="#i-prev"/></svg></div>'
            + tag('John', 'bass', *T(860, 440), '', 'warn') + tag('Ana', 'vocals', *T(1095, 845))
            + '<div class="q-hint" style="position:absolute;left:8px;top:40px;margin:0;z-index:8">This is Yash&rsquo;s place. Click a pedal to turn its knobs. Escape, or Whole room at the top left, goes back.</div>')


b = win('<b>(b) Yash&rsquo;s place, 1440 x 900: the entire rig in the picture, the pointer on a pedal.</b> The view holds his guitar, amp, microphone and the whole pedalboard inside the safe area (h). '
        'Picture: a <b>stand-in</b>, cut from the approved whole-room render because the prototype&rsquo;s view cuts the board off; the real camera stands at eye height and looks further down, his own microphone will be in it, and his amp will not touch the left edge. '
        'Three things say the pedals can be opened: the <b>Pedals</b> tag under the board, always there; the pedal under the pointer lights alone, with its name, whether it is on, and a pointing hand; and the first-view hint, once per launch. Overdrive 1&rsquo;s lamp is lit because the plugin says it is on.',
        1440, 900, view(YASH, 1478, 884, W1, H1, s_b, 0, 0, over_b) + strip(W1, 'Yash'),
        helpline('Overdrive 1,', 'one of Yash&rsquo;s pedals in Tone King Imperial MKII. It is on.', [('Click', 'go down to it and turn its knobs'), ('Double-click', 'plugin window')]), insp)

# ---------- (c) the close-up, Tone King ----------
c = win('<b>(c) The close-up: Yash&rsquo;s Overdrive 1 (Tone King, four knobs), 1440 x 900, Drive being turned.</b> One click on the pedal in (b). The picture is the prototype&rsquo;s, brightened here. <b>Names and values stand clear of the knobs:</b> the top row&rsquo;s above the pedal&rsquo;s edge, the bottom row&rsquo;s on the bare metal under it. '
        'The pedal&rsquo;s name is where a real pedal prints it, and its neighbours carry theirs smaller: a click on one steps along. Under the footswitch, its state in a word. Drive&rsquo;s label has the selection edge while it is dragged and the help line gives the value. The heading is a path; every part of it can be clicked.',
        1440, 900, toneking(W1, H1, turn=0, extra=lambda T: PTR.format(x=T(770, 250)[0], y=T(770, 250)[1])) + strip(W1, 'Yash'),
        helpline('Drive, 50 %.', 'How much grit the pedal adds.', [('Drag up or down', 'turn'), ('Shift', 'fine'), ('Double-click', 'the plugin&rsquo;s default')]), insp)

# ---------- (d) the busiest Nolly pedal, (e) Darkglass at the smallest window ----------
insp_john = insp.replace('Yash', 'John').replace('Front left', 'Back left').replace('--lr-id-guitar', '--lr-id-bass').replace('Electric', 'Bass').replace('Tone King Imperial MKII', 'Darkglass Ultimate').replace('Cream combo', 'Matches the plugin').replace('Crunch 2', 'Default').replace('In 2', 'In 3')
insp_john = re.sub(r'<div class="st-list"><span style="[^"]*"></span><span class="st-list__name">(Vocals|Acoustic)</span><span class="lr-t3">\w+</span></div>', '', insp_john)
d = (cap('<b>(d) The busiest Nolly pedal, Delay 2: six knobs, two switches, a read-out and a footswitch that does nothing (the room area of a 1440 x 900 window).</b> Drawn by hand from the art&rsquo;s sizes. Sync reads Daw, so the second knob of the lower row reads <b>Note</b> and its value is a note; on Free it would read Time and milliseconds. '
         'The read-out shows the note in use. The right-hand footswitch is tap tempo: no parameter, so no label, no hand and no click; pointing at it, the help line says where it works. Under it, at the smallest window (room area 860 x 442), the same pedal, Tone King&rsquo;s overdrive, and Nolly&rsquo;s Overdrive 1, whose switch between the two upper knobs has its label one line higher than theirs: where a row is too tight for one line, its values go under the names.', 1440)
     + f'<div class="r-row" style="width:1140px">{nolly_delay(W1, H1)}</div>'
     + f'<div class="r-row" style="width:860px">{nolly_delay(860, room_h(660))}</div>'
     + f'<div class="r-row" style="width:860px">{toneking(860, room_h(660))}</div>'
     + f'<div class="r-row" style="width:860px">{nolly_od1(860, room_h(660))}</div>')
e = win('<b>(e) The Darkglass preamp, eight knobs, four switches and two footswitches, at the smallest window: 1240 x 660 with Player settings at 380.</b> The hardest case: the room area is 860 x 442. Drawn by hand. The four switches between the rows have their name to the left and the plugin&rsquo;s own word to the right. '
        'The footswitch the plugin calls BYPASS reads <b>Preamp on</b>, because &ldquo;Bypass on&rdquo; would say the opposite of what it does.',
        1240, 660, darkglass(860, room_h(660)) + strip(860, 'John'),
        helpline('Low mids at, 500 Hz.', 'Which part of the low middle the Low mids knob changes.', [('Click', 'next position')]), insp_john, wide=True)

# ---------- (f) states ----------
CW = 348
def cell(html, text):
    return f'<div class="r-cell" style="width:{CW}px">{html}<div>{text}</div></div>'
HS = 600
f1 = toneking(CW, HS, on=False, head=False, near=False)
f2 = toneking(CW, HS, on='section', head=False, near=False, extra='<div class="r-msg" data-keep="1" style="white-space:normal;height:auto;padding:4px 8px;width:330px;line-height:1.3">The pedals before the amp are switched off in the plugin.<span class="lr-btn" style="flex:none">Switch them on</span></div>')
f3 = toneking(CW, HS, dim=True, head=False, near=False)
f4 = toneking(CW, HS, missing=2, head=False, near=False)


def boardcell(tagtext, sub, notice=None, dot=None):
    dd = f'<i class="lr-dot lr-dot--{dot}" style="width:6px;height:6px"></i>' if dot else ''
    n = f'<div class="pr-notice" style="top:8px;color:var(--lr-text-1)">{notice}</div>' if notice else ''
    s = 470 / 800
    return view(YASH, 1478, 884, 470, 290, s, 0, -205, lambda T: n + f'<div class="r-pedals" style="left:{T(470, 0)[0]:.0f}px;top:{T(0, 800)[1]:.0f}px">{dd}{tagtext}<span>{sub}</span></div>')


def wahcell():
    w, h = 470, 290
    s = 2.05
    o = [f'<svg style="position:absolute;inset:0" width="{w}" height="{h}">{DEFS}<rect width="{w}" height="{h}" fill="#0d0c0b"/>'
         f'<rect x="{w / 2 - 50 * s * .9:.0f}" y="46" width="{100 * s * .9:.0f}" height="210" rx="10" fill="#b9b4ac"/><rect x="{w / 2 - 42 * s * .9:.0f}" y="54" width="{84 * s * .9:.0f}" height="194" rx="6" fill="#2b2b2b"/>'
         + ''.join(f'<rect x="{w / 2 - 34 * s * .9:.0f}" y="{66 + i * 14}" width="{68 * s * .9:.0f}" height="6" fill="#3c3c3c"/>' for i in range(12)) + '</svg>']
    o.append(lab(w / 2, 30, 'Position', '50 %') + lab(w / 2 + 130, 60, 'Toe', '', 'is-dim') + lab(w / 2 + 130, 240, 'Heel', '', 'is-dim') + plate(w / 2, 150, 'Wah <span class="lr-btn" style="height:18px;font-size:12px">Off</span>'))
    return f'<div class="q-room" style="width:{w}px;height:{h}px">{"".join(o)}</div>'


f = (cap('<b>(f) States of the close-up, and the cases where there is none.</b>')
     + '<div class="r-row">'
     + cell(f1, '<b>The pedal is off.</b> Lamp dark, &ldquo;Off&rdquo; under the footswitch. The knobs still turn: one sets a pedal before stepping on it.')
     + cell(f2, '<b>The pedal is on, but the plugin&rsquo;s whole row before the amp is off.</b> Nothing is heard, so the lamp is dark and the word says why. One button switches the row on (the plugin&rsquo;s own section switch).')
     + cell(f3, '<b>The same plugin is loading again</b> (a scene was recalled). The close-up stays; the values and the lamp wait; nothing turns. The names stay, so nothing jumps when it is ready.')
     + cell(f4, '<b>One control cannot be reached</b> (Treble, say after a plugin update). Its name is grey and has no value; it does not turn; the help line points to the plugin window.')
     + '</div><div class="r-row">'
     + f'<div class="r-cell" style="width:470px">{boardcell("Pedals", "Archetype Nolly X is loading&hellip;", "Yash&rsquo;s sound is now Archetype Nolly X, so the room is back at Yash&rsquo;s place.")}<div><b>The plugin was changed while the close-up was open.</b> That pedal is gone, so the camera goes up to the player&rsquo;s place, where the amp and board change. One sentence says why, for 6 seconds. (The board in this picture is still Tone King&rsquo;s.)</div></div>'
     + f'<div class="r-cell" style="width:470px">{boardcell("Pedals", "Tone King Imperial MKII could not be loaded", dot="bad")}<div><b>The plugin could not be loaded.</b> No close-up. The tag says so, and a click on it or on any pedal opens Player settings at Plugin. Every lamp is dark.</div></div>'
     + f'<div class="r-cell" style="width:470px">{wahcell()}<div><b>The wah</b> has no knob, no footswitch and no lamp: drag the treadle up (toe) or down (heel). Its on and off sits beside the pedal in the plugin, so here it is a button on its name.</div></div>'
     + '</div>')

# ---------- (g) the move ----------
def shot(img, title, text, inner=''):
    return (f'<div class="r-cell" style="width:276px"><div class="q-room" style="width:276px;height:160px"><i class="q-pic" style="inset:0;background-image:url({img});background-size:cover;background-position:center"></i>{inner}</div>'
            f'<div><b>{title}</b> {text}</div></div>')


ms = lambda t: 150 + t * .9
def bar(row, t0, t1, text, col='var(--lr-bg-5)', fg='var(--lr-text-1)'):
    return f'<i style="left:{ms(t0):.0f}px;width:{(t1 - t0) * .9:.0f}px;top:{30 + row * 25}px;background:{col};color:{fg}">{text}</i>'
rows = ['Camera', 'Picture', 'Heading', 'Tags and labels', 'Knobs and switches', 'Audio']
g = (cap('<b>(g) Two moves, the whole room to Yash&rsquo;s place and down to a pedal; under them, the timing of one move with sound playing.</b> The labels come when the camera stops, not when the picture sharpens. The camera is the same before and after the sharpening, so nothing under a label moves. Frames 2 and 4 are the prototype&rsquo;s.')
     + '<div class="r-row" style="gap:15px">'
     + shot(HOME, 'Whole room.', 'Click on Yash: the heading names him at once and the tags fade out.')
     + shot('img/stage-r-move1.jpg', 'On the way, 0.45 to 0.9 s.', 'A real camera through the room. No tags, no outline.')
     + shot(YASH, 'Yash&rsquo;s place.', 'Tags and the Pedals tag appear as the camera stops.')
     + shot('img/stage-r-move2.jpg', 'Down to the pedal.', 'The camera turns round to his side of the board, so left to right becomes signal order.')
     + shot(PEDAL, 'The pedal.', 'Labels appear as the camera stops; the picture sharpens just after.').replace('class="q-pic" style="inset:0;background-image:url(' + PEDAL, 'class="q-pic r-dark" style="inset:0;background-image:url(' + PEDAL)
     + '</div><div class="r-time">'
     + ''.join(f'<em style="left:10px;top:{30 + i * 25}px;line-height:18px">{r}</em>' for i, r in enumerate(rows))
     + ''.join(f'<u style="left:{ms(t)}px"></u><em style="left:{ms(t) + 4}px;top:4px">{l}</em>' for t, l in ((0, '0, the click'), (700, '700 ms, the camera stops'), (1200, 'sharp within 500 ms')))
     + bar(0, 0, 700, 'moving, eased in and out') + bar(0, 700, 1280, 'still', 'var(--lr-bg-3)')
     + bar(1, 0, 700, 'plainer: lighter work while the band plays') + bar(1, 700, 1200, 'the first still, sharpening', 'var(--lr-bg-4)') + bar(1, 1200, 1280, 'sharp', 'var(--lr-bg-3)')
     + bar(2, 0, 1280, 'the new name from the click on') + bar(3, 0, 110, 'out, 100 ms') + bar(3, 700, 820, 'in, 120 ms', 'var(--lr-sel)', '#141414') + bar(3, 820, 1280, 'labels of the pedal')
     + bar(4, 700, 1280, 'answer from the moment the camera stops', 'var(--lr-sel)', '#141414') + bar(5, 0, 1280, 'never waits for any of this', 'var(--lr-bg-3)') + '</div>')

# ---------- (h) the safe area ----------
SIZES = [('1240 x 660', 380, 860, 442), ('1240 x 760', 300, 940, 542), ('1440 x 900', 300, 1140, 682), ('1920 x 1080', 300, 1620, 862)]
def safebox(n, st, w, h, k=.2):
    t, bt, sd = SAFE['top'] * k, SAFE['bottom'] * k, SAFE['side'] * k
    return (f'<div class="r-cell"><div style="position:relative;width:{w * k:.0f}px;height:{h * k:.0f}px;background:#3a2a1c"><div style="position:absolute;left:{sd:.1f}px;right:{sd:.1f}px;top:{t:.1f}px;bottom:{bt:.1f}px;'
            f'border:1px dashed var(--lr-sel);background:rgba(98,200,232,.10)"></div></div><div><b>{n}</b><br>settings {st}<br>room {w} x {h}<br>safe {w - 32} x {h - 80}</div></div>')


plan = ('<svg width="430" height="300" viewBox="-2.9 -8.75 5.8 4.6" style="background:#1a1a1a"><rect x="-2.88" y="-8.5" width="5.76" height=".06" fill="#666"/><rect x="-1.22" y="-7" width="2.44" height="2" fill="#4a3325" stroke="#6b4d38" stroke-width=".02"/>'
        '<path d="M0 -8.1 L-2.35 -5.0 L2.35 -5.0 Z" fill="#62c8e8" opacity=".14"/>'
        + ''.join(f'<circle cx="{x}" cy="-{y}" r="{r}" fill="none" stroke="#b4b4b4" stroke-width=".025"/>' for x, y, r in ((0, 5.95, .28), (.33, 6.45, .18), (-.22, 5.7, .15), (.2, 5.7, .15), (-.6, 6.35, .2), (.75, 6.35, .18), (.6, 5.65, .24), (-.75, 5.6, .26)))
        + '<circle cx=".15" cy="-6.95" r=".18" fill="#777"/><circle cx="0" cy="-8.1" r=".08" fill="#62c8e8"/>'
        '<g font-size=".17" fill="#b4b4b4"><text x=".14" y="-8.13" fill="#62c8e8">camera, 1.7 m up</text><text x=".4" y="-6.9">stool</text><text x="-1.15" y="-4.75">front of the riser, then the band</text><text x="-2.8" y="-8.25">back wall</text></g></svg>')
h_ = (cap('<b>(h) The safe area, and the drummer&rsquo;s place.</b> Left: the room area at each window size, to scale, and the part of it a player&rsquo;s entire rig (or a whole pedal) must fit in: 44 pt clear at the top (heading, plugin window button), 36 at the bottom (the Pedals tag, a message), 16 at each side. '
          'Right: the drummer&rsquo;s place seen from above. The camera stands behind the stool, on the line through the kit, and looks over the stool and the whole kit into the room. It replaces the view over the shoulder.')
      + '<div class="r-row" style="align-items:flex-end">' + ''.join(safebox(*z) for z in SIZES) + f'<div class="r-cell" style="margin-left:auto">{plan}</div></div>')

head_html = (f'<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>Live Room: Stage mockups (revision R: the live room and the pedal close-up)</title>\n'
             f'<link rel="stylesheet" href="tokens.css">\n<style>{CSS}</style>\n</head>\n<body class="lr">{sprites}')
title = (cap('Live Room &middot; Stage tab &middot; revision R of 2026-12-10: the live room and the pedal close-up (spec: Design/03-stage.md)').replace('<div class="mk-cap" style="', '<div class="mk-cap" style="font-size:15px;color:var(--lr-text-1);font-weight:600;')
         + cap('Nothing here is the app. Every name, value, switch and lamp shown is one the plugin reports and Live Room may set (docs/plugin-pedals.md section 8). Judge the layout, words and states; the pedals in (d), (e) and the wah in (f) are plain drawings.'))
html = head_html + title + a + b + c + d + e + f + g + h_ + '\n</body>\n</html>\n'
open(os.path.join(HERE, '..', 'stage-views.html'), 'w', encoding='utf-8').write(html)
print('wrote stage-views.html', len(html))
