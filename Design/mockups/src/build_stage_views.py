#!/usr/bin/env python3
"""Writes ../stage-views.html (static HTML, no script in the output). Run: python3 build_stage_views.py
Design source for the Stage's revision R (Design/03-stage.md, 2026-12-10): the live room. The whole room, a player's
place with the entire rig, the pedal close-up, its states, the move, and the safe area. (Revision Q's version is in git
history.) It borrows the page head (tokens, the revision P stylesheet, the icon sprite) and the shell, toolbar and
Player settings markup from ../stage.html (revision P's mockup, built by build_stage.py).

Pictures, all reduced (img/stage-r-*.jpg):
  home    build-art/look/eight/home/home_a.png, the approved whole room with the band of eight (Cycles)
  yash    the left part of the same picture: a STAND-IN for Yash's place. The prototype's own view cuts the board off
  pedal   build-art/live-test/owner/knob_50_engine.png (the prototype, its pedals still without lettering), in (g) only
  move1, move2   build-art/live-test/owner/move_2 and move_6
Every pedal seen from close by is drawn here in SVG with the plain words the art will print on it (revision R as approved
on 2026-12-10); no lettered pedal had been rendered yet. Label places are worked out from each pedal's own numbers."""
import math, os, re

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
  .r-lab.cover { background: #151515; }                              /* nothing printed shows through */
  .r-lab.cover.is-hover { background: var(--lr-bg-4); }
  .r-lab.bare { padding: 0 5px; }
  .r-lab span { font-weight: 400; color: var(--lr-text-2); font-variant-numeric: tabular-nums; }
  .r-lab.two { flex-direction: column; gap: 0; height: 32px; padding: 2px 6px; }
  .r-lab.is-hover { background: var(--lr-bg-4); }
  .r-lab.is-turn { background: var(--lr-bg-3); outline: 1px solid var(--lr-sel); }
  .r-lab.is-turn span { color: var(--lr-text-1); font-weight: 600; }
  .r-lab.is-dim, .r-lab.is-dim span { color: var(--lr-text-3); }
  .r-lab.right { transform: translate(0, -50%); } .r-lab.left { transform: translate(-100%, -50%); }
  .r-read { position: absolute; z-index: 6; transform: translate(-50%, -50%); font-size: 13px; color: #16201a; font-weight: 600; white-space: nowrap; display: flex; gap: 14px; }
  .r-lamp { position: absolute; z-index: 5; width: 14px; height: 14px; margin: -7px 0 0 -7px; border-radius: 50%; background: radial-gradient(circle, #fff 0 25%, var(--c) 45%, transparent 72%); box-shadow: 0 0 16px 5px var(--c); }
  .r-quiet { display: flex; align-items: center; height: 26px; padding: 0 7px; background: rgba(18,18,18,.7); border-radius: var(--lr-r); font-size: var(--lr-fs-s); color: var(--lr-text-2); white-space: nowrap; }
  .r-up { background: var(--lr-bg-4); }
  .r-menu { position: absolute; z-index: 12; width: 190px; padding: 4px 0; background: var(--lr-bg-4); border: 1px solid var(--lr-line); border-radius: var(--lr-r); font-size: var(--lr-fs-s); color: var(--lr-text-1); }
  .r-menu div { display: flex; align-items: center; gap: 8px; height: 22px; padding: 0 10px; } .r-menu div span { margin-left: auto; color: var(--lr-text-2); } .r-menu .is-on { background: var(--lr-bg-5); font-weight: 600; }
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
    style = f'--lr-id:var(--lr-id-{idc})'
    who = f'<span class="q-head__name">{name}</span><span class="q-head__place">&middot; {place}</span>{d}'
    if not pedal:
        return (f'<div class="q-head" data-keep="1"><span class="lr-btn" style="height:26px">{CHEV}Whole room</span><span class="r-sep">&rsaquo;</span>'
                f'<span class="q-head__who" style="{style}">{who}</span></div>')
    return (f'<div class="q-head" data-keep="1"><span class="r-quiet">Whole room</span><span class="r-sep">&rsaquo;</span><span class="q-head__who r-up" style="{style}">{CHEV}{who}</span>'
            f'<span class="r-sep">&rsaquo;</span><span class="r-pedname">{pedal}<svg width="9" height="9" style="margin-left:6px;transform:rotate(-90deg)"><use href="#i-prev"/></svg></span></div>')


WINBTN = '<span class="lr-btn r-win" data-keep="1">Open plugin window</span>'


def lab(x, y, name, val='', cls='', least=0):          # least: at least this wide, to cover the printed word under it
    v = f'<span>{val}</span>' if val else ''
    cls += ('' if name else ' bare') + (' cover' if least else '')
    return f'<div class="r-lab {cls}" data-lab="1" style="left:{x:.1f}px;top:{y:.1f}px{f";min-width:{least:.0f}px" if least else ""}">{name}{v}</div>'


def lamp(x, y, c='#9cc4ff'):
    return f'<i class="r-lamp" style="left:{x:.1f}px;top:{y:.1f}px;--c:{c}"></i>'


# ---------- the pedals, drawn with the plain words the art will print on them ----------
# Inside these functions places are in mm from the middle of the face, +y away from the player.
READ = 7             # pt: at least this tall on screen, a printed word is read; under it our label stands on it
TOP_ROW = 24         # pt above the pedal's far edge for its row of values
VOID = '#0d0c0b'


def K(x, y, word, full, val, px, py, where, turn=.5, sign=None, plain=False):
    """One knob: its place, the printed word (or sign), the full name, the value, the print's place, where its value goes."""
    return dict(kind='knob', x=x, y=y, word=word, full=full, val=val, px=px, py=py, where=where, turn=turn, sign=sign, cry=not plain and word.lower() != full.lower())


def S(x, y, word, full, val, px, py, where, lean=(0, 1), sign=None, at=None, pos=(), plain=False):
    """One switch. pos: the printed words of its positions, (word, x, y); at: where the chosen one stands."""
    return dict(kind='switch', x=x, y=y, word=word, full=full, val=val, px=px, py=py, where=where, lean=lean, sign=sign, at=at, pos=pos, cry=not plain and word.lower() != full.lower())


# The pedals' layouts, in mm: x from the middle, y down from the far edge. Copied from art/pedal_shapes.py on 2026-12-10
# (the stage-artist's, read from the plugins' own pictures), with revision R's requests to the art applied (R16): capitals of
# 2.3 to 2.5 mm, Nolly's Delay 2 with its lower names over the knobs, no BYPASS,
# no position words on the preamp, Tone King's pedal names 2.5 mm lower and Darkglass's 2. If the art changes, change these.
# knobs: (x, y, printed word, full name, value, 0..1); a word "/lo", "/hi", "/shelf" is a sign.
KCAP = dict(nolly=2.4, tk=2.5, dark=2.3)


def ped(style, name, printed, size, top, ink, knobs, switches=(), double=None, foot=None, title=None, screen=None, up=None, cap=None, **k):
    w, d = size
    Yc = lambda y: d / 2 - y
    ys = sorted({q[1] for q in knobs})
    kcap = cap or KCAP[style]
    wid = lambda t: len(t) * kcap * .98
    off = dict(nolly=(-13, 12.8), tk=(13.9, 13.9), dark=(12.2, 12.2))[style]      # the word over (-) or under the knob: the upper row, the lower
    if up:
        off = (off[0], -13)
    kn = []
    for x, y, word, full, val, t in knobs:
        sign = word[1:] if word[0] == '/' else None
        alone = sum(q[1] == y for q in knobs) == 1
        kn.append(K(x, Yc(y), '' if sign else word, full, val, x, Yc(y + off[0 if y == ys[0] else 1]), 'above' if y == ys[0] else 'beside' if alone else 'under', t, sign, plain=word in ('LO MIDS', 'HI MIDS')))
    sw, words = [], []
    for s in switches:
        kind, x, y, word, full, val, lean = s[:7]
        if kind == 'sides':                            # its two positions printed left and right of it, its name over it
            l, r = s[7]
            pos = ((l, x - 6.2 - wid(l) / 2, Yc(y)), (r, x + 6.2 + wid(r) / 2, Yc(y)))
            sw.append(S(x, Yc(y), word, full, val, x, Yc(y - 7.8), 'at', lean, at=next(p[1:] for p in pos if p[0] == val.upper()), pos=pos))
        elif kind == 'over':                           # its name over it, its value with the upper row's
            sw.append(S(x, Yc(y), '' if word[0] == '/' else word, full, val, x, Yc(y - 7), 'above', lean, sign=word[1:] if word[0] == '/' else None))
        elif kind == 'right':                          # Attack, Grunt: name over it, value at its right
            sw.append(S(x, Yc(y), word, full, val, x, Yc(y - 7.8), 'rightof', lean))
        elif kind == 'below':                          # the two "mids at": name and value under it (its positions are not printed: R16)
            sw.append(S(x, Yc(y), word, full, val, x, Yc(y + 7.8), 'undername', lean, plain=True))
    out = dict(name=name, printed=printed, w=w, d=d, top=top, ink=ink, style=style, knobs=kn, switches=sw, kcap=kcap, r=9.5 if style == 'nolly' else 9, words=words)
    if double:
        span = dict(nolly=43.5, tk=54, dark=47)[style]
        out.update(feet=[(-span, Yc(foot)), (span, Yc(foot))], name_y=Yc(title), cap=4.6,
                   lamps=[(q * span, Yc(foot - 19)) for q in (-1, 1)] if not screen else [(q * (span - 12.5), Yc(foot)) for q in (-1, 1)])
        out['words'] = words + [(t, q * span, Yc(foot - 11.5)) for q, t in zip((-1, 1), double) if t]
        if screen:
            x, y, sw_, sh = screen
            out['lcd'] = (x - sw_ / 2, Yc(y + sh / 2), sw_, sh)
    else:
        f = dict(nolly=97, tk=94.5, dark=84)[style]
        out.update(feet=[(0, Yc(f))], lamps=[dict(nolly=(0, Yc(61.5)), tk=(14.5, Yc(f)), dark=(-14.5, Yc(f)))[style]],
                   name_y=Yc(dict(nolly=76.5, tk=76, dark=69)[style]), cap=dict(nolly=5.2, tk=4.4, dark=4.0)[style])
    return out


def four(dx, y1, y2, *c):
    at = ((-dx, y1), (dx, y1), (0, y2)) if len(c) == 3 else ((-dx, y1), (dx, y1), (-dx, y2), (dx, y2))
    return [(x, y, *q) for (x, y), q in zip(at, c)]


NS, TS, DS = (66, 111), (66, 116), (66, 106.5)
LEVEL = ('LEVEL', 'Level', '50 %', .5)
N_CP = ped('nolly', 'Compressor', 'COMPRESSOR', NS, '#c4c3be', '#1c1c1c', four(18.8, 18, 40, ('COMP', 'Squeeze', '40 %', .4), LEVEL), [('sides', 0, 37.5, 'ATTACK', 'Attack', 'Smooth', (-1, 0), ('SMOOTH', 'SNAPPY'))])
N_O1 = ped('nolly', 'Overdrive 1', 'OVERDRIVE 1', NS, '#3f8772', '#f4f4f0', four(18.8, 18, 40, ('DRIVE', 'Drive', '60 %', .6), LEVEL, ('TONE', 'Tone', '45 %', .45)), [('over', 0, 19.5, '/shelf', 'Bright', 'Off', (0, -1))])
N_D1 = ped('nolly', 'Delay 1', 'DELAY 1', NS, '#7f529c', '#f4f4f0', four(18.8, 18, 40, ('MIX', 'Mix', '30 %', .3), ('FBK', 'Feedback', '45 %', .5), ('TIME', 'Time', '500 ms', .5), ('TONE', 'Tone', '50 %', .5)))
N_O2 = ped('nolly', 'Overdrive 2', 'OVERDRIVE 2', NS, '#c25a2b', '#f4f4f0', four(18.8, 18, 40, ('GAIN', 'Gain', '50 %', .5), LEVEL, ('BASS', 'Bass', '40 %', .4), ('TREBLE', 'Treble', '50 %', .5)))
N_RV = ped('nolly', 'Reverb', 'REVERB', NS, '#9e4a5e', '#f4f4f0', four(18.8, 18, 40, ('MIX', 'Mix', '30 %', .3), ('DECAY', 'Decay', '4.75s', .5), ('/lo', 'Low cut', '20 %', .2), ('/hi', 'High cut', '50 %', .5)))
N_D2 = ped('nolly', 'Delay 2', 'DELAY 2', (120, 92), '#648891', '#f4f4f0',
           [(-43.5, 21.5, 'MIX', 'Mix', '30 %', .3), (43.5, 21.5, 'FEEDBACK', 'Feedback', '35 %', .35), (-43.5, 48, '/lo', 'Low cut', '280 Hz', .5), (-14.5, 48, 'TIME', 'Time', '1/8D', .62), (14.5, 48, 'MOD', 'Mod', '20 %', .2), (43.5, 48, '/hi', 'High cut', '2.75 kHz', .5)],
           [('over', -22.8, 10.5, 'SYNC', 'Sync', 'Band tempo', (0, 0)), ('over', 22.8, 10.5, 'PING PONG', 'Ping pong', 'Off', (-1, 0))], double=('ENGAGE', 'TAP TEMPO'), foot=78.5, title=72, screen=(0, 25.5, 56, 13.5), up=True)
T_CP = ped('tk', 'Compressor', 'COMPRESSOR', TS, '#cfcecb', '#5b5848', four(17.5, 18.5, 48, ('COMP', 'Squeeze', '50 %', .5), ('VOLUME', 'Volume', '50 %', .5), ('BLEND', 'Blend', '50 %', .5)))
T_O1 = ped('tk', 'Overdrive 1', 'OVERDRIVE 1', TS, '#cfcecb', '#1e6f6d', four(17.5, 18.5, 48, ('DRIVE', 'Drive', '50 %', .5), ('LEVEL', 'Level', '41 %', .41), ('TREBLE', 'Treble', '22 %', .22), ('BASS', 'Bass', '67 %', .67)))
T_O2 = ped('tk', 'Overdrive 2', 'OVERDRIVE 2', TS, '#cfcecb', '#8c3a20', four(17.5, 18.5, 48, ('DRIVE', 'Drive', '60 %', .6), LEVEL, ('TREBLE', 'Treble', '40 %', .4), ('BASS', 'Bass', '50 %', .5)))
D_FZ = ped('dark', 'Fuzz', 'FUZZ', DS, '#97504f', '#f3e2df', four(18.2, 20, 47, ('GAIN', 'Gain', '60 %', .6), LEVEL, ('TONE', 'Tone', '50 %', .5), ('MIX', 'Mix', '90 %', .9)))
D_CH = ped('dark', 'Chorus', 'CHORUS', DS, '#b4cad8', '#37434c', four(18.2, 20, 47, ('RATE', 'Rate', '1.44 Hz', .4), ('DEPTH', 'Depth', '50 %', .5), ('MIX', 'Mix', '40 %', .4)))
D_PR = ped('dark', 'Preamp', 'PREAMP', (141, 105.5), '#3d3b3e', '#e8e8e8',
           [(x, 17.5, n.upper(), n, v, t) for x, n, v, t in ((-46.6, 'Master', '55 %', .55), (-15.5, 'Blend', '70 %', .7), (15.5, 'Level', '50 %', .5), (46.6, 'Drive', '35 %', .35))]
           + [(x, 48, p, n, v, t) for x, p, n, v, t in ((-46.6, 'BASS', 'Bass', '50 %', .5), (-15.5, 'LO MIDS', 'Low mids', '50 %', .5), (15.5, 'HI MIDS', 'High mids', '60 %', .6), (46.6, 'TREBLE', 'Treble', '45 %', .45))],
           [('right', -31.2, 36, 'ATTACK', 'Attack', 'Neutral', (0, 1)), ('right', 31.2, 36, 'GRUNT', 'Grunt', 'Cut', (0, 0)),
            ('below', -31.2, 59, 'LO MIDS', 'Low mids at', '500 Hz', (0, 1)), ('below', 31.2, 59, 'HI MIDS', 'High mids at', '750 Hz', (0, -1))],
           double=('DISTORTION', None), foot=91.5, title=91.5)


def shade_hex(c, f):
    r = [int(c[i:i + 2], 16) for i in (1, 3, 5)]
    return '#%02x%02x%02x' % tuple(max(0, min(255, round(v * f))) for v in r)


SIGN = dict(lo='M-4 1.6 L-1.4 -1.2 H4', hi='M-4 -1.2 H1.4 L4 1.6', shelf='M-3.4 1.2 H-1 L1 -1.2 H3.4')
wtext = lambda t, cap: len(t) * cap * .98           # a printed word's width, mm, about


def draw(ped, cx, cy, s):
    w, d, top, ink, st = ped['w'], ped['d'], ped['top'], ped['ink'], ped['style']
    X, Y = (lambda x: cx + x * s), (lambda y: cy - y * s)
    r = ped.get('r', 9.5)
    o = []
    if st == 'tk':
        o += [f'<rect x="{X(jx - 5):.1f}" y="{Y(d / 2 + 5):.1f}" width="{10 * s:.1f}" height="{8 * s:.1f}" fill="#6d665c"/>' for jx in (-20, 20)]
        o += [f'<rect x="{X(-w / 2):.1f}" y="{Y(-d / 2) - 14:.1f}" width="{w * s:.1f}" height="{14 + 5 * s:.1f}" rx="5" fill="{shade_hex(ink, .6)}"/>',
              f'<rect x="{X(-w / 2):.1f}" y="{Y(d / 2):.1f}" width="{w * s:.1f}" height="{d * s:.1f}" rx="{4 * s:.1f}" fill="{shade_hex(ink, 1.5)}"/>',
              f'<rect x="{X(-w / 2 + 2.4):.1f}" y="{Y(d / 2 - 2.4):.1f}" width="{(w - 4.8) * s:.1f}" height="{(d - 4.8) * s:.1f}" rx="{3 * s:.1f}" fill="{top}"/>']
    else:
        o += [f'<rect x="{X(side * (w / 2 + 2.5) - 3.5):.1f}" y="{Y(-8):.1f}" width="{7 * s:.1f}" height="{13 * s:.1f}" rx="2" fill="#1a1a1a"/>' for side in (-1, 1)]
        o += [f'<rect x="{X(-w / 2):.1f}" y="{Y(-d / 2) - 14:.1f}" width="{w * s:.1f}" height="{14 + 5 * s:.1f}" rx="5" fill="{shade_hex(top, .4)}"/>',
              f'<rect x="{X(-w / 2):.1f}" y="{Y(d / 2):.1f}" width="{w * s:.1f}" height="{d * s:.1f}" rx="{4 * s:.1f}" fill="{top}"/>']
    o.append(f'<rect x="{X(-w / 2):.1f}" y="{Y(d / 2):.1f}" width="{w * s:.1f}" height="{d * s:.1f}" rx="{4 * s:.1f}" fill="url(#r-sheen)"/>')

    def word(t, x, y, cap=ped['kcap'], weight=600):
        o.append(f'<text x="{X(x):.1f}" y="{Y(y) + cap * s / 2:.1f}" font-size="{cap / .72 * s:.2f}" font-weight="{weight}" letter-spacing="{.04 * cap * s:.2f}" text-anchor="middle" fill="{ink}">{t}</text>')

    def printed(c):
        if c['sign']:
            o.append(f'<path transform="translate({X(c["px"]):.1f} {Y(c["py"]):.1f}) scale({s:.2f})" d="{SIGN[c["sign"]]}" fill="none" stroke="{ink}" stroke-width=".55"/>')
        elif c['word']:
            word(c['word'], c['px'], c['py'])
    for k in ped['knobs']:
        x, y, a = X(k['x']), Y(k['y']), -150 + 300 * k['turn']
        printed(k)
        if st == 'tk':
            for i in range(11):                        # the numbered ring
                t = math.radians(-150 + 30 * i)
                o.append(f'<text x="{x + math.sin(t) * 10.3 * s:.1f}" y="{y - math.cos(t) * 10.3 * s + .6 * s:.1f}" font-size="{1.9 * s:.2f}" text-anchor="middle" fill="{ink}">{i}</text>')
            o.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{8.9 * s:.1f}" fill="none" stroke="{ink}" stroke-width="{.35 * s:.1f}"/><circle cx="{x + 2:.1f}" cy="{y + 4:.1f}" r="{6.6 * s:.1f}" fill="#000" opacity=".3"/>'
                     f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{6.4 * s:.1f}" fill="#d8c9a0"/><path transform="rotate({a:.0f} {x:.1f} {y:.1f})" d="M{x - 2.4 * s:.1f} {y + 5.4 * s:.1f} L{x - 1 * s:.1f} {y - 8.4 * s:.1f} L{x + 1 * s:.1f} {y - 8.4 * s:.1f} L{x + 2.4 * s:.1f} {y + 5.4 * s:.1f} Z" fill="#efe3c0" stroke="#a8966a" stroke-width=".8"/>'
                     f'<line transform="rotate({a:.0f} {x:.1f} {y:.1f})" x1="{x:.1f}" y1="{y - 2 * s:.1f}" x2="{x:.1f}" y2="{y - 8 * s:.1f}" stroke="#2a2418" stroke-width="{.6 * s:.1f}"/>')
            continue
        if st == 'nolly':
            for i in range(21):
                t = math.radians(-150 + 15 * i)
                o.append(f'<circle cx="{x + math.sin(t) * 10.1 * s:.1f}" cy="{y - math.cos(t) * 10.1 * s:.1f}" r="{.28 * s:.2f}" fill="{ink}"/>')
        rr = min(r, 8.6)
        o.append(f'<circle cx="{x + 2:.1f}" cy="{y + 4:.1f}" r="{rr * s:.1f}" fill="#000" opacity=".35"/><circle cx="{x:.1f}" cy="{y:.1f}" r="{rr * s:.1f}" fill="#191919"/>'
                 f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{rr * .7 * s:.1f}" fill="#2a2a2a" stroke="#3d3d3d"/>'
                 f'<line x1="{x:.1f}" y1="{y - rr * .25 * s:.1f}" x2="{x:.1f}" y2="{y - rr * .92 * s:.1f}" stroke="#eee" stroke-width="{1.2 * s:.1f}" transform="rotate({a:.0f} {x:.1f} {y:.1f})"/>')
    if ped.get('lcd'):
        lx, ly, lw, lh = ped['lcd']
        o.append(f'<rect x="{X(lx):.1f}" y="{Y(ly + lh):.1f}" width="{lw * s:.1f}" height="{lh * s:.1f}" rx="3" fill="#8ea396" stroke="#1f2422" stroke-width="{.8 * s:.1f}"/>')
    for t in ped['switches']:
        x, y = X(t['x']), Y(t['y'])
        printed(t)
        for wd, px, py in t['pos']:
            word(wd, px, py)
        dx, dy = t['lean'][0] * 3.2 * s, -t['lean'][1] * 3.2 * s
        o.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{3 * s:.1f}" fill="#8d877d" stroke="#3c3934"/><line x1="{x:.1f}" y1="{y:.1f}" x2="{x + dx:.1f}" y2="{y + dy:.1f}" stroke="#f1ebe0" stroke-width="{1.8 * s:.1f}" stroke-linecap="round"/>')
    for i, (x, y) in enumerate(ped['feet']):
        dead = ped.get('lcd') and i == 1               # the tap footswitch: there, and plainly not in use
        o.append(f'<circle cx="{X(x):.1f}" cy="{Y(y):.1f}" r="{7.6 * s:.1f}" fill="{"#3a3a3a" if dead else "#77726b"}"/><circle cx="{X(x):.1f}" cy="{Y(y):.1f}" r="{5.6 * s:.1f}" fill="{"#262626" if dead else "url(#r-chrome)"}"/>')
    for x, y in ped['lamps']:
        o.append(f'<circle cx="{X(x):.1f}" cy="{Y(y):.1f}" r="{1.7 * s:.1f}" fill="#0c0c0c" stroke="#7a746c"/>')
    for w_ in ped['words']:
        word(*w_)
    word(ped['printed'], 0, ped['name_y'], ped['cap'], 500)
    return ''.join(o)


DEFS = ('<defs><linearGradient id="r-sheen" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".14"/><stop offset=".5" stop-color="#fff" stop-opacity="0"/>'
        '<stop offset="1" stop-color="#000" stop-opacity=".24"/></linearGradient><radialGradient id="r-chrome" cx=".4" cy=".3"><stop offset="0" stop-color="#fff"/><stop offset=".6" stop-color="#b5aea4"/>'
        '<stop offset="1" stop-color="#615b53"/></radialGradient></defs>')


def obs(x, y, r, name):
    """Nothing to see: tells the overlap check where a knob, switch, footswitch or lamp is."""
    return f'<i data-obs="{name}" style="position:absolute;left:{x - r:.1f}px;top:{y - r:.1f}px;width:{2 * r:.1f}px;height:{2 * r:.1f}px"></i>'


def ring(x, y, r):
    return f'<i style="position:absolute;box-sizing:border-box;z-index:5;left:{x - r:.1f}px;top:{y - r:.1f}px;width:{2 * r:.1f}px;height:{2 * r:.1f}px;border:1.5px solid var(--lr-sel);border-radius:50%"></i>'


def closeup(w, h, left, ped, right, who=None, states=('On',), lit=(0,), hi=None, turn=None, dim=False, missing=None, read=None, lampc='#9cc4ff', msg='', extra='', near=True, title=None, gapl=19, gapr=19):
    """A pedal from close by. hi: the control pointed at; turn: the one being turned. Two sizes of one rule:
    printed words that can be read are left alone and only the value is added; else our name stands on the printed word."""
    s = min(5.5, (h - SAFE['bottom'] - 10 - SAFE['top'] - TOP_ROW) / ped['d'])
    cx, cy = w / 2, SAFE['top'] + TOP_ROW + ped['d'] * s / 2
    X, Y = (lambda x: cx + x * s), (lambda y: cy - y * s)
    kcap = ped['kcap']
    small = kcap * s < READ
    r = ped.get('r', 9.5)
    o = [f'<svg style="position:absolute;inset:0;font-family:inherit" width="{w}" height="{h}">{DEFS}<rect width="{w}" height="{h}" fill="{VOID}"/>']
    if near:
        o.append(f'<g opacity=".5">{draw(left, cx - (ped["w"] / 2 + gapl + left["w"] / 2) * s, cy, s)}{draw(right, cx + (ped["w"] / 2 + gapr + right["w"] / 2) * s, cy, s)}</g>')
    o.append(draw(ped, cx, cy, s) + '</svg>')
    for c in ped['knobs'] + ped['switches']:
        n, v = c['full'], c['val']
        on = n in (hi, turn)
        cls = 'is-turn' if n == turn else 'is-hover' if n == hi else ''
        own = small or c['cry']                        # our name is needed on the print
        if dim:
            v = '&hellip;'
        if n == missing:
            v, cls, own = '', 'is-dim', True
        x, px, py = X(c['x']), X(c['px']), Y(c['py'])
        cr = (r if c['kind'] == 'knob' else 3.4) * s
        o.append(obs(x, Y(c['y']), cr if c['kind'] == 'switch' else (8.9 if ped['style'] == 'tk' else min(r, 8.6)) * s, n))
        if on:
            o.append(ring(x, Y(c['y']), cr + 3))
        if c['where'] == 'above':
            if own:
                o.append(lab(px, py, n, '', cls if not v else '', wtext(c['word'], kcap) * s + 8))
            if v:
                o.append(lab(x, Y(ped['d'] / 2) - 13, *((n, v) if on and not own else ('', v)), cls))
            if on and c['kind'] == 'switch':           # a switch between knobs: a thin line from its label
                o.append(f'<i style="position:absolute;z-index:5;left:{x:.1f}px;top:{Y(ped["d"] / 2) - 4:.1f}px;width:1px;height:{Y(c["y"]) - Y(ped["d"] / 2) - cr + 1:.1f}px;background:var(--lr-sel)"></i>')
        elif c['where'] == 'under':
            below = c['py'] < c['y']                   # the word is printed under the knob: the value goes under the word
            if own:
                o.append(lab(px, py, n, '', cls if not v else '', wtext(c['word'], kcap) * s + 8))
            if v:
                y = (py + (9 if own else kcap / 2 * s + 3) if below else Y(c['y']) + r * s + 2) + 9
                o.append(lab(px, y, *((n, v) if on and not own else ('', v)), cls))
        elif c['where'] in ('rightof', 'undername'):   # the preamp's switches: no room for a name of ours at rest
            full = (n, v) if on else ('', v)
            if c['where'] == 'rightof':
                o.append(lab(x + 4.2 * s, Y(c['y']) - 1.5 * s, *full, 'right ' + cls))
            else:
                o.append(lab(x, py + kcap / 2 * s + 3 + 9, *full, cls))
        elif c['where'] == 'beside':                   # alone in its row, or a switch: the value beside the name
            if own or on:
                o.append(lab(px, py, n, v, cls, wtext(c['word'], kcap) * s + 8))
            else:
                o.append(lab(px + wtext(c['word'], kcap) / 2 * s + 4, py, '', v, 'right ' + cls))
        else:                                          # the chosen word, on the printed one
            o.append(lab(X(c['at'][0]), Y(c['at'][1]), n if on else '', v, cls, wtext(v, kcap) * s + 8))
    for wd, x, y in [w_[:3] for w_ in ped['words']]:
        if wd == 'TAP TEMPO' or small and wd == 'DISTORTION':
            o.append(lab(X(x), Y(y), wd.capitalize(), '', 'is-dim' if wd == 'TAP TEMPO' else '', wtext(wd, kcap) * s + 8))
    for i, (x, y) in enumerate(ped['feet']):
        o.append(obs(X(x), Y(y), 7.6 * s, f'footswitch {i + 1}'))
        if i < len(states) and states[i]:
            t, c = states[i] if isinstance(states[i], tuple) else (states[i], '')
            o.append(lab(X(x), min(Y(y) + 7.6 * s + 11, Y(-ped['d'] / 2) + 2), t, '', c))
    for i, (x, y) in enumerate(ped['lamps']):
        o.append(obs(X(x), Y(y), 1.7 * s, f'lamp {i + 1}'))
        if i in lit:
            o.append(lamp(X(x), Y(y), lampc))
    if read:
        lx, ly, lw, lh = ped['lcd']
        o.append(f'<div class="r-read" style="left:{X(lx + lw / 2):.1f}px;top:{Y(ly + lh / 2):.1f}px;font-size:{max(12, 4.4 * s):.0f}px">{read}</div>')
    if who:
        o.append(heading(*who, pedal=title or ped['name']) + WINBTN)
    o.append(msg + (extra(X, Y) if callable(extra) else extra))
    return f'<div class="q-room" data-room="1" style="width:{w}px;height:{h}px">{"".join(o)}</div>'


def message(text, button=None, dot=None, style=''):
    d = f'<i class="lr-dot lr-dot--{dot}" style="width:6px;height:6px"></i>' if dot else ''
    b = f'<span class="lr-btn" style="flex:none">{button}</span>' if button else ''
    return f'<div class="r-msg" data-keep="1" style="{style}">{d}{text}{b}</div>'


nolly_cp = lambda w, h, **k: closeup(w, h, N_O2, N_CP, N_O1, ('Lee', 'Front right'), **dict(dict(states=('On',), lampc='#b58cff'), **k))
toneking = lambda w, h, **k: closeup(w, h, T_CP, T_O1, T_O2, **k)
nolly_od1 = lambda w, h, **k: closeup(w, h, N_CP, N_O1, N_D1, ('Lee', 'Front right'), **dict(dict(states=('On',), lampc='#b58cff'), **k))
nolly_delay = lambda w, h, **k: closeup(w, h, N_O2, N_D2, N_RV, ('Lee', 'Front right'), **dict(dict(states=('On',), lampc='#b58cff', read='1/8D', gapl=40), **k))
darkglass = lambda w, h, **k: closeup(w, h, D_FZ, D_PR, D_CH, ('John', 'Back left', 'bass'), **dict(dict(states=('On', 'Preamp on'), lit=(0, 1), lampc='#6fa8ff', title='Preamp &middot; B7K', gapr=40), **k))
YASH_AT = ('Yash', 'Front left')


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
            + f'<div class="r-pedals" data-lab="1" style="left:{tx + 78:.0f}px;top:{ty:.0f}px">Pedals<span>turn their knobs</span><svg width="10" height="10" style="transform:scaleX(-1)"><use href="#i-prev"/></svg></div>'
            + tag('John', 'bass', *T(860, 440), '', 'warn') + tag('Ana', 'vocals', *T(1095, 845))
            + '<div class="q-hint" style="position:absolute;left:8px;top:40px;margin:0;z-index:8">This is Yash&rsquo;s place. Click a pedal to turn its knobs. Escape, or Whole room at the top left, goes back.</div>')


b = win('<b>(b) Yash&rsquo;s place, 1440 x 900: the entire rig in the picture, the pointer on a pedal.</b> The view holds his guitar, amp, microphone and the whole pedalboard inside the safe area (h). '
        'Picture: a <b>stand-in</b>, cut from the approved whole-room render because the prototype&rsquo;s view cuts the board off; the real camera stands at eye height and looks further down, his own microphone will be in it, and his amp will not touch the left edge. '
        'Three things say the pedals can be opened: the tag under the board, always there, which says what one does with them; the pedal under the pointer lights alone, with its name, whether it is on, and a pointing hand; and the first-view hint, once per launch. Overdrive 1&rsquo;s lamp is lit because the plugin says it is on.',
        1440, 900, view(YASH, 1478, 884, W1, H1, s_b, 0, 0, over_b) + strip(W1, 'Yash'),
        helpline('Overdrive 1,', 'one of Yash&rsquo;s pedals in Tone King Imperial MKII. It is on.', [('Click', 'go down to it and turn its knobs')]), insp)

# ---------- (c) the close-up, Tone King ----------
def pointer(x, y):
    return lambda X, Y: PTR.format(x=X(x), y=Y(y))


c = win('<b>(c) The close-up: Yash&rsquo;s Overdrive 1 (Tone King), 1440 x 900, Drive being turned.</b> One click on the pedal in (b). <b>The pedal carries its own words</b>, printed as on a real one; Live Room adds only what no pedal can show, the values. '
        'The knob in hand, and only that one, shows its full name and value together, with an edge round its label and a ring round the knob. The help line keeps its sentence while the knob turns. '
        'The button with the chevron is Yash, one level up; Whole room is quieter; the pedal&rsquo;s name opens a list of all his pedals.',
        1440, 900, toneking(W1, H1, who=YASH_AT, turn='Drive', extra=pointer(-14, 33)) + strip(W1, 'Yash'),
        helpline('Drive, 50 %.', 'How much grit the pedal adds.', [('Drag up or down', 'turn'), ('Shift', 'fine'), ('Double-click', 'the plugin&rsquo;s default')]), insp)

# ---------- (d) the busiest Nolly pedal and the size at which the words switch, (e) Darkglass ----------
insp_john = insp.replace('Yash', 'John').replace('Front left', 'Back left').replace('--lr-id-guitar', '--lr-id-bass').replace('Electric', 'Bass').replace('Tone King Imperial MKII', 'Darkglass Ultimate').replace('Cream combo', 'Matches the plugin').replace('Crunch 2', 'Default').replace('In 2', 'In 3')
insp_john = re.sub(r'<div class="st-list"><span style="[^"]*"></span><span class="st-list__name">(Vocals|Acoustic)</span><span class="lr-t3">\w+</span></div>', '', insp_john)
size = lambda t, w: f'<div class="mk-cap" style="width:{w}px">{t}</div>'
d = (cap('<b>(d) The busiest Nolly pedal, Delay 2, and the size at which the words would switch.</b> The room area of a 1440 x 900 window. The printed words are read as they are. Two knobs carry only a sign, so they get a name: <b>Low cut</b> and <b>High cut</b> stand on the signs. '
         'The plugin&rsquo;s word for this position of Sync is Daw; Live Room says <b>Band tempo</b>. The tap footswitch is black and a grey label stands on its word: it works only in the plugin&rsquo;s window, and a click says so (f).', 1440)
     + f'<div class="r-row" style="width:1140px">{nolly_delay(W1, H1)}</div>'
     + size('<b>The smallest window</b> (room area 860 x 442): the printed capitals are still 7 pt tall, so nothing changes but the size.', 1140)
     + f'<div class="r-row" style="width:860px">{nolly_delay(860, room_h(660))}</div>'
     + size('<b>Overdrive 1 and the compressor, also at the smallest window.</b> In the first the switch between the two upper knobs is pointed at: its name and value light up, a thin line leads to it, and it has the ring. In the second the switch has its positions printed, so our label stands on the chosen word; the plugin&rsquo;s COMP is named Squeeze, as on the phone.', 1140)
     + f'<div class="r-row" style="width:860px">{nolly_od1(860, room_h(660), hi="Bright", extra=pointer(1, 35))}</div>'
     + f'<div class="r-row" style="width:860px">{nolly_cp(860, room_h(660))}</div>'
     + size('<b>When the printed words get too small</b> (a capital under 7 pt: here with the capitals as small as the plugin has them, 1.95 mm, at the smallest window). Each name of ours stands on its printed word and covers it. There is never a second set of words, and the values have not moved.', 1140)
     + f'<div class="r-row" style="width:860px">{closeup(860, room_h(660), dict(T_CP, kcap=1.95), dict(T_O1, kcap=1.95), dict(T_O2, kcap=1.95), YASH_AT)}</div>')
e = win('<b>(e) The Darkglass preamp, eight knobs, four switches and two footswitches, at the smallest window: 1240 x 660 with Player settings at 380.</b> The hardest case: the room area is 860 x 442, and still every name is read from the pedal, with its value beside it. The footswitch the plugin calls BYPASS reads <b>Preamp on</b>, because &ldquo;Bypass on&rdquo; would say the opposite of what it does.',
        1240, 660, darkglass(860, room_h(660)) + strip(860, 'John'),
        helpline('Preamp,', 'one of John&rsquo;s pedals in Darkglass Ultimate. It is on.', [('Point', 'at a knob or switch to read what it does')]), insp_john, wide=True)
e += (size('<b>The same pedal in a 1440 x 900 window,</b> Distortion off and EQ link off in the plugin: the message says which of the two sets of tone knobs is on the pedal.', 1140)
      + f'<div class="r-row" style="width:1140px">{darkglass(W1, H1, states=("Off", "Preamp on"), lit=(1,), msg=message("With Distortion off, the preamp has its own Bass, Mids and Treble. You are turning those."))}</div>')

# ---------- (f) states ----------
CW, HS = 348, 560
def cell(html, text, w=CW):
    return f'<div class="r-cell" style="width:{w}px">{html}<div>{text}</div></div>'
NARROW = 'white-space:normal;height:auto;padding:4px 8px;width:334px;line-height:1.3'
f1 = toneking(CW, HS, near=False, states=('Off',), lit=(), turn='Drive', msg=message('Overdrive 1 is off, so you won&rsquo;t hear this yet.', 'Switch it on', style=NARROW))
f2 = toneking(CW, HS, near=False, states=('On, not heard',), lit=(), msg=message('All the pedals before the amp are switched off together in the plugin.', 'Switch the row back on', style=NARROW))
f3 = toneking(CW, HS, near=False, states=(('Loading&hellip;', 'is-dim'),), lit=(), dim=True, msg=message('It sounds as soon as it is ready.'))
f4 = toneking(CW, HS, near=False, missing='Treble')


def boardcell(tagtext, sub, notice=None, dot=None, button=None, chevron=True, w=470, style=''):
    dd = f'<i class="lr-dot lr-dot--{dot}" style="width:6px;height:6px"></i>' if dot else ''
    n = message(notice, button, dot, 'top:8px;bottom:auto;' + style) if notice else ''
    s = 470 / 800
    ch = '<svg width="10" height="10" style="transform:scaleX(-1)"><use href="#i-prev"/></svg>' if chevron else ''
    return view(YASH, 1478, 884, w, 230, s, 0, -272, lambda T: n + f'<div class="r-pedals" style="left:{max(150, T(400, 0)[0]):.0f}px;top:{T(0, 800)[1]:.0f}px">{dd}{tagtext}<span>{sub}</span>{ch}</div>')


def wahcell():
    w, h = 470, 330
    W = 170
    o = [f'<svg style="position:absolute;inset:0" width="{w}" height="{h}">{DEFS}<rect width="{w}" height="{h}" fill="{VOID}"/>'
         f'<path d="M{w / 2 - W / 2 - 6} 44 h{W + 12} l-8 224 h-{W - 4} z" fill="#b9b4ac"/><path d="M{w / 2 - W / 2 + 2} 52 h{W - 4} l-8 208 h-{W - 20} z" fill="#2b2b2b"/>'
         + ''.join(f'<rect x="{w / 2 - 62:.0f}" y="{64 + i * 14}" width="124" height="6" fill="#3c3c3c"/>' for i in range(13)) + '</svg>']
    o.append(lab(w / 2, 26, 'Position', '50 %') + lab(w / 2 + 128, 56, 'Toe') + lab(w / 2 + 128, 254, 'Heel') + lab(w / 2, 284, 'On'))
    o.append(message('Drag the pedal up towards Toe or down towards Heel.'))
    return f'<div class="q-room" data-room="1" style="width:{w}px;height:{h}px">{"".join(o)}</div>'


def menucell():
    w, h = 470, 330
    rows = [('Wah', 'off'), ('Compressor', 'off'), ('Overdrive 1', 'on'), ('Overdrive 2', 'off'), ('Chorus', 'off'), ('Delay', 'on'), ('Reverb', 'on')]
    m = ''.join(f'<div class="{"is-on" if n == "Overdrive 1" else ""}">{n}<span>{v}</span></div>' for n, v in rows)
    s = 2.7
    return (f'<div class="q-room" style="width:{w}px;height:{h}px"><svg style="position:absolute;inset:0" width="{w}" height="{h}">{DEFS}<rect width="{w}" height="{h}" fill="{VOID}"/>{draw(T_O1, w / 2 - 90, 68 + 58 * s, s)}</svg>'
            + heading('Yash', 'Front left', pedal='Overdrive 1') + f'<div class="r-menu" style="left:262px;top:38px">{m}</div></div>')


def tapcell():
    w, h = 470, 330
    s = 2.7
    cx, cy = w / 2 - 43.5 * s + 30, 110
    X, Y = (lambda x: cx + x * s), (lambda y: cy - y * s)
    return (f'<div class="q-room" data-room="1" style="width:{w}px;height:{h}px"><svg style="position:absolute;inset:0" width="{w}" height="{h}">{DEFS}<rect width="{w}" height="{h}" fill="{VOID}"/>{draw(N_D2, cx, cy + 40, s)}</svg>'
            + lab(X(43.5), Y(46 - 67) + 40, 'Tap tempo', '', 'is-dim', wtext('TAP TEMPO', 2.4) * s + 8) + PTR.format(x=X(45), y=Y(46 - 78.5) + 40)
            + message('Tap works only in the plugin&rsquo;s window for now.', 'Open plugin window') + '</div>')


quiet = 'Yash&rsquo;s electric is silent: Tone King Imperial MKII could not be loaded.'
f = (cap('<b>(f) States of the close-up, and the cases where there is none.</b>')
     + '<div class="r-row">'
     + cell(f1, '<b>A knob is turned on a pedal that is off.</b> The knobs turn all the same: one sets a pedal before stepping on it. The message comes with the first turn and stays until the pedal is on.')
     + cell(f2, '<b>The whole row before the amp is off.</b> The footswitch says On, nothing is heard, so the lamp is dark and the word says why. One button puts the row back on (the plugin&rsquo;s own switch). This message comes before the one at the left.')
     + cell(f3, '<b>The same plugin is loading again</b> (a saved band was opened). The close-up stays; the values and the lamp wait; nothing turns.')
     + cell(f4, '<b>One control cannot be reached</b> (Treble, say after a plugin update). A grey name stands on it and it has no value; it does not turn; the help line points to the plugin window.')
     + '</div><div class="r-row">'
     + cell(boardcell('Yash&rsquo;s electric is silent', 'choose its plugin again', quiet, 'bad', 'Choose it again', style='white-space:normal;height:auto;padding:4px 10px;width:400px;line-height:1.3'), '<b>The plugin could not be loaded.</b> If a pedal was open, the camera goes up and the sentence stands at the top for 6 seconds; the tag says it for as long as it is so. The help line gives the stored reason. The button loads the same plugin again, with its settings.', 470)
     + cell(boardcell('Yash&rsquo;s electric is silent', 'choose its plugin again after Stop', 'Yash&rsquo;s electric is silent in this take. Press Stop, then choose it again.', 'bad', None, False), '<b>The same while a take is recorded.</b> A plugin cannot be chosen during a take, so there is no button; the message stays until Stop.', 470)
     + cell(boardcell('Pedals', 'turn their knobs', 'Yash&rsquo;s plugin was changed to Archetype Nolly X. These are its pedals.'), '<b>The plugin was changed while a pedal was open.</b> That pedal is gone, so the camera goes up, where the new amp and board are seen. (The board in this picture is still Tone King&rsquo;s.)', 470)
     + '</div><div class="r-row">'
     + cell(wahcell(), '<b>The wah</b>, with its own first hint. It has no knob, footswitch or lamp: drag the treadle. Its On or Off stands under it, where every other pedal has it, and is a button (the plugin&rsquo;s switch is beside the pedal, not on it).', 470)
     + cell(menucell(), '<b>The pedal&rsquo;s name in the heading is a small menu</b> of all the pedals in signal order, each with on or off. A click goes there. With a row switched off it says &ldquo;on, not heard&rdquo;.', 470)
     + cell(tapcell(), '<b>The tap footswitch is clicked.</b> Black, with a grey label; the click says where it works and offers the way there.', 470)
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
     + shot(PEDAL, 'The pedal.', 'Labels appear as the camera stops; the picture sharpens just after. (The prototype&rsquo;s pedals, before their lettering.)').replace('class="q-pic" style="inset:0;background-image:url(' + PEDAL, 'class="q-pic r-dark" style="inset:0;background-image:url(' + PEDAL)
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
title = (cap('Live Room &middot; Stage tab &middot; revision R of 2026-12-10, as approved, with lettered pedals and the beginner review worked in (spec: Design/03-stage.md)').replace('<div class="mk-cap" style="', '<div class="mk-cap" style="font-size:15px;color:var(--lr-text-1);font-weight:600;')
         + cap('Nothing here is the app. Every name, value, switch and lamp shown is one the plugin reports and Live Room may set (docs/plugin-pedals.md section 8). Judge the layout, words and states; every pedal seen from close by is a plain drawing in the sizes of art/pedal_shapes.py, with the requests of R16 applied, not the art.'))
html = head_html + title + a + b + c + d + e + f + g + h_ + '\n</body>\n</html>\n'
open(os.path.join(HERE, '..', 'stage-views.html'), 'w', encoding='utf-8').write(html)
print('wrote stage-views.html', len(html))
