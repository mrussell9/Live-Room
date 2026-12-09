#!/usr/bin/env python3
"""Writes ../stage-views.html (static HTML, no script in the output). Run: python3 build_stage_views.py
Design source for the Stage's revision Q (Design/03-stage.md, 2026-12-09): the small room, the whole room and a
view for each player. It borrows the page head (tokens, the revision P stylesheet, the icon sprite) and the shell,
toolbar and Player settings markup from ../stage.html (revision P's mockup, built by build_stage.py), so the two
mockups share their components. Run build_stage.py first if that file changes.

Pictures: img/stage-q-home.jpg (build-art/look/fix3/home/home_a.png) and img/stage-q-guitar1.jpg
(build-art/look/fix3/close/c_guitar1_amp.png), both approved by the owner on 2026-12-09, reduced to 1600 px.
Positions below are in the 1400 x 840 frame of those renders and are placed by hand."""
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
  .q-swatch { position: relative; overflow: hidden; height: 44px; background: url(img/stage-q-guitar1.jpg) 0 18% / 140% auto; outline: 1px solid #333; }
'''

HOME, G1, CLOSE = 'img/stage-q-home.jpg', 'img/stage-q-guitar1-eye.jpg', 'img/stage-q-guitar1.jpg'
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


STRIP_H = 127
ROOM_H = 900 - 24 - 36 - 32 - 22 - STRIP_H - 1

# ---------- (a) the whole room ----------
john_ol = (poly([(308, 368), (398, 362), (402, 508), (380, 514), (436, 512), (440, 532), (458, 540), (455, 562), (326, 562), (322, 540), (310, 512)], '#b4b4b4', 1)
           + poly([(380, 352), (402, 350), (412, 440), (432, 470), (432, 505), (378, 508), (376, 468), (392, 440)], '#b4b4b4', 1))
tags_a = [('Yash', 'guitar', 215, 742), ('John', 'bass', 392, 572, 'is-hover', 'warn'), ('Ana', 'vocals', 512, 776),
          ('Mason', 'drums', 700, 560), ('Priya', 'keys', 960, 545, '', 'warn'), ('Lee', 'guitar', 1205, 728)]
a_body = room(HOME, 1440, ROOM_H, tags_a, john_ol, lambda T: PTR.format(x=T(398, 578)[0] + 14, y=T(398, 578)[1] + 6)) + \
    f'<div class="pr-strip" style="height:{STRIP_H}px">{band(230, hover="John")}</div>'
a = screen('<b>(a) The whole room, 1440 x 900: nobody selected, the pointer on John&rsquo;s tag.</b> What the app opens on. The approved render (<code>home_a</code>), shown whole by P1&rsquo;s rule, '
           'with a blurred copy at the sides standing in for the margin the real render will have. The art&rsquo;s band of six: Yash at Front left (Strat, cream Tone King, its board), John at Back left (bass, Darkglass 8x10, board), '
           'Ana at Front middle (the microphone), Mason on the Drum riser, Priya at Back right (keys), Lee at Front right (Les Paul, Nolly stack, board). Every player has a <b>name tag</b>; John&rsquo;s and Priya&rsquo;s have warning dots. '
           'Pointing at John&rsquo;s tag outlines his gear (drawn here by hand, roughly; the app uses the masks) and lights his strip entry. The strip is in the order they stand, left to right across this view. '
           'A click would select John, open Player settings and take the camera to his place. The rugs are only art. No free place in this art; with one, its offer pill would show here, quiet (see (d)).',
           1440, 900, a_body,
           helpline('John.', 'Stands at Back left. No headphones chosen.', [('Click', 'show John&rsquo;s place and settings'), ('Drag', 'move to another place')]))

# ---------- (b) guitar 1's view ----------
RW = 1440 - 300
strat = [(735, 310), (772, 312), (764, 380), (760, 545), (800, 560), (808, 640), (790, 690), (740, 705), (695, 690), (688, 620), (700, 560), (742, 545), (740, 380)]
amp_ = [(620, 448), (795, 438), (797, 600), (625, 602)]
ol_b = poly(strat, '#62c8e8', 1) + poly(amp_, '#62c8e8', 1)
tags_b = [('John', 'bass', 1215, 668, '', 'warn'), ('Ana', 'vocals', 1062, 790)]
head = ('<div class="q-head"><span class="lr-btn"><svg width="12" height="12"><use href="#i-prev"/></svg>Whole room</span>'
        '<span class="q-head__who" style="--lr-id:var(--lr-id-guitar)"><span class="q-head__name">Yash</span><span class="q-head__place">&middot; Front left</span></span>'
        '<span class="q-hint">Showing Yash&rsquo;s place. Click Whole room, top left, or press Escape to see the whole band.</span></div>')
b_body = room(G1, RW, ROOM_H, tags_b, ol_b, lambda T: head + PTR.format(x=T(700, 520)[0], y=T(700, 520)[1])) + \
    f'<div class="pr-strip" style="height:{STRIP_H}px">{band(180, sel="Yash")}</div>'
b = screen('<b>(b) Yash&rsquo;s place (guitar 1&rsquo;s view) at eye height, 1440 x 900, Player settings open, the first view of this launch.</b> One click on Yash&rsquo;s gear, tag or strip entry selected him (strip entry, Player settings) and moved the camera here. '
           'The picture is the study&rsquo;s <code>p_guitar1</code>, the eye-height camera the owner chose: his cream Tone King and the Strat. It is an older look, rendered before the pedalboards and the slate rugs, so <b>no board shows</b> and the rugs are the old Persian ones; the board&rsquo;s size at this height is worked out in Q2 (about 20 to 30 pt a pedal), and its help is shown in (d). '
           'The <b>heading</b> at the top left names whose place this is, and all of it goes back to the whole room. Beside it, the <b>first-view hint</b>, once per launch, until the next click or key. Yash has no tag here; '
           'John (his rig at the right, warning dot kept) and Ana (her microphone in the foreground) are in frame and keep theirs: a click on either goes to them. The selected Electric and its amp have a 1 pt selection outline (drawn by hand). '
           'The pointer is on the amp. A click on bare floor or rug here does nothing. The strip, under every view, keeps its order.',
           1440, 900, b_body,
           helpline('Yash&rsquo;s amp,', 'for the electric (the live one).', [('Click', 'select the electric'), ('Double-click', 'plugin window')]),
           insp)

# ---------- (c) the move ----------
fx, fy = 170 / 1400 * 100, 620 / 840 * 100
def shot(title, text, layers):
    frames = ''.join(f'<i style="background-image:url({img});--ox:{fx:.1f}%;--oy:{fy:.1f}%;transform:scale({sc});opacity:{op}"></i>' for img, sc, op in layers)
    return f'<div class="q-shot"><div class="q-frame">{frames}{{extra}}</div><div><b>{title}</b> {text}</div></div>'
mini_head = ('<div class="q-head" style="transform:scale(.62);transform-origin:0 0"><span class="lr-btn"><svg width="12" height="12"><use href="#i-prev"/></svg>Whole room</span>'
             '<span class="q-head__who" style="--lr-id:var(--lr-id-guitar)"><span class="q-head__name">Yash</span><span class="q-head__place">&middot; Front left</span></span></div>')
c = ('<div class="mk-cap" style="width:1440px"><b>(c) The move, whole room to Yash&rsquo;s place: push, then dissolve.</b> Real art at each step; the timing is Q8&rsquo;s. Player settings has already taken its width when the push starts (not shown in these frames). With Reduce motion: frame 1, then frame 4 when it is ready. '
     'If the pushes cannot hold about 50 frames a second, a plain 180 ms crossfade replaces frames 2 and 3.</div><div class="q-story">'
     + shot('0 ms, the click.', 'Strip entry and Player settings change at once; tags fade out over 100 ms; the new view is asked for.', [(HOME, 1, 1)]).replace('{extra}', PTR.format(x=48, y=150))
     + shot('0 to 300 ms, push.', 'The whole room grows toward Yash&rsquo;s focus box, up to 1.5 times, eased out. If his view is late, it holds here.', [(HOME, 1.5, 1)]).replace('{extra}', '')
     + shot('Ready + 90 ms, dissolve.', 'The heading changes and his view fades in over 180 ms, drawn from 1.06 times down to its true size. If it is late, the push eases back to 1.4 times and waits.', [(HOME, 1.5, 1), (G1, 1.03, .5)]).replace('{extra}', '')
     + shot('Settled.', 'The others&rsquo; tags appear (and, once per launch, the hint). Back to the whole room is the same, reversed; to a player out of frame, by way of the whole room.', [(G1, 1, 1)]).replace('{extra}', mini_head)
     + '</div>')

# ---------- (d) details ----------
menu = ('<div class="lr-menu" style="position:relative;width:250px"><div class="lr-menu__item is-checked">Front left</div>'
        '<div class="lr-menu__item is-hl">Back left<span class="r" style="margin-left:auto;padding-left:16px;color:var(--lr-text-3)">John &middot; swap</span></div>'
        '<div class="lr-menu__item">Front middle<span class="r" style="margin-left:auto;padding-left:16px;color:var(--lr-text-3)">Ana &middot; swap</span></div>'
        '<div class="lr-menu__item">Back right<span class="r" style="margin-left:auto;padding-left:16px;color:var(--lr-text-3)">free</span></div>'
        '<div class="lr-menu__item">Front right<span class="r" style="margin-left:auto;padding-left:16px;color:var(--lr-text-3)">Lee &middot; swap</span></div></div>')
def headv(name, place, dot=None, idc="guitar"):
    d = f'<i class="lr-dot lr-dot--{dot}"></i>' if dot else ''
    return ('<div class="q-swatch"><div class="q-head"><span class="lr-btn"><svg width="12" height="12"><use href="#i-prev"/></svg>Whole room</span>'
            f'<span class="q-head__who" style="--lr-id:var(--lr-id-{idc})"><span class="q-head__name">{name}</span>'
            f'<span class="q-head__place">&middot; {place}</span>{d}</span></div></div>')
notice = ('<div class="q-swatch" style="width:860px;height:84px"><div class="q-head"><span class="lr-btn"><svg width="12" height="12"><use href="#i-prev"/></svg>Whole room</span>'
          '<span class="q-head__who" style="--lr-id:var(--lr-id-guitar)"><span class="q-head__name">Yash</span><span class="q-head__place">&middot; Front left</span></span></div>'
          '<div class="pr-notice" style="top:42px"><i class="lr-dot lr-dot--warn"></i>Not being recorded: Priya&rsquo;s keys (no sound chosen), John&rsquo;s bass (no input chosen).</div></div>')
offers = ('<div style="display:flex;gap:10px;position:relative;flex-wrap:wrap">'
          '<div class="pr-offer" style="position:relative;transform:none"><svg width="12" height="12"><use href="#i-plus"/></svg>Add a player here</div>'
          '<div class="pr-offer" style="position:relative;transform:none"><svg width="12" height="12"><use href="#i-plus"/></svg>Add a drummer here</div>'
          '<div class="pr-offer q-quiet" style="position:relative;transform:none"><svg width="12" height="12"><use href="#i-plus"/></svg>Add a player here</div></div>')
board_demo = ('<div style="position:relative;height:170px;overflow:hidden;outline:1px solid #333;background:url(img/stage-q-guitar1.jpg) 62% 88% / 190% auto">'
              '<svg style="position:absolute;left:420px;top:92px;width:14px;height:20px" viewBox="0 0 14 20"><path d="M5 1.5a1.5 1.5 0 0 1 3 0V9l1-.2a1.4 1.4 0 0 1 1.6 1l.3-.1a1.4 1.4 0 0 1 1.7 1.1 1.4 1.4 0 0 1 1.4 1.4V15c0 2.5-2 4.5-4.5 4.5H7.5A4.5 4.5 0 0 1 3.2 16L1 12a1.3 1.3 0 0 1 2.2-1.3L5 13z" fill="#fff" stroke="#000"/></svg></div>'
              '<div class="lr-help" style="border:1px solid var(--lr-line);white-space:normal;height:auto;padding:4px 8px;flex-wrap:wrap;gap:4px 12px"><span class="lr-help__name">Yash&rsquo;s pedals:</span><span>a picture of the pedals in Tone King Imperial MKII. To turn them on or off, open the plugin.</span><span class="lr-help__act">Click<span>open the plugin window</span></span></div>')
d = ('<div class="mk-cap" style="width:1440px"><b>(d) Details.</b></div><div class="q-details">'
     f'<div class="q-col" style="width:400px"><h4>The heading</h4>{headv("Yash", "Front left")}{headv("John", "Back left", "warn", "bass")}{headv("Christopher-Jean Baptiste", "Back right", "bad", "keys")}'
     '<div>Plain; with a warning (orange) or a failed plugin (red), the dot the tag would have carried; a long name is cut at 160 pt, the place never.</div></div>'
     f'<div class="q-col" style="width:300px"><h4>Free places, in the whole room</h4>{offers}<div>On every free place whenever nobody is selected: full contrast with no players or one (first two), quiet once two or more are in (third), full again when pointed at, with the floor patch under it (not drawn). Help line: &ldquo;Front right. Free. Anyone but a drummer can stand here.&rdquo;</div></div>'
     f'<div class="q-col" style="width:250px"><h4>Stands at, one list</h4>{menu}<div>Yash&rsquo;s menu: the floor places left to right as they stand, his own ticked. No title, no kinds, no disabled rows. While it is open the room shows the whole room, with Back left lit (P6).</div></div>'
     '</div><div class="q-details">'
     f'<div class="q-col" style="width:540px"><h4>The pedalboard, pointed at in Yash&rsquo;s own view (on the close-up, the one render with a board)</h4>{board_demo}<div>A pointing hand: a single click opens the plugin window, where the pedals are switched. No pedal is drawn on.</div></div>'
     f'<div class="q-col" style="width:860px"><h4>&ldquo;Not being recorded&rdquo; meets the heading (room column 860 pt: 1240 x 660, Player settings 380)</h4>{notice}'
     '<div>Centred at the top, it would touch the heading, so it moves 8 pt under it, still centred. In the whole room, and wherever it clears the heading, it stays at the top centre (P3).</div></div>'
     '</div>')

head_html = (f'<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>Live Room: Stage mockups (revision Q: the whole room and a player&rsquo;s place)</title>\n'
             f'<link rel="stylesheet" href="tokens.css">\n<style>{CSS}</style>\n</head>\n<body class="lr">{sprites}')
title = ('<div class="mk-cap" style="font-size:15px;color:var(--lr-text-1);font-weight:600">Live Room &middot; Stage tab &middot; revision Q of 2026-12-09: the whole room and each player&rsquo;s place (spec: Design/03-stage.md)</div>'
         '<div class="mk-cap">The pictures are renders, flattened (the whole room and the close-up approved on 2026-12-09; the eye-height guitarist&rsquo;s view from the earlier study): the real room is composited from layers, so the band, tags and outlines here are placed by hand. Judge the layout, heading, tags, strip and states; the outlines are rough.</div>')
html = head_html + title + a + b + c + d + '\n</body>\n</html>\n'
open(os.path.join(HERE, '..', 'stage-views.html'), 'w', encoding='utf-8').write(html)
print('wrote stage-views.html', len(html))
