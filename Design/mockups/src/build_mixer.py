#!/usr/bin/env python3
"""Writes ../mixer.html (static HTML, no script in the output). Run: python3 build_mixer.py
Design source for the Mixes tab mockups; the spec is Design/04-mixer-and-phone.md part 1,
as revised on 2026-12-07 (one home per setting: no Send overview, inspector, Wide / Narrow,
Input, Effects or Sends on the strips; strips fill the width) and on 2026-12-08 at the owner's
request (above each fader: a state note, the pan bar and the button row with M, mute in this mix;
Lim and "Too loud: lower Mix level" on the pinned Mix strip; pre-fader meters in a player's mix),
then the beginner-advocate's fixes the same day ("Centre", "off", the Pan caption, blue "Muted for
everyone ›", "Muted for all / + this mix", the fader line on a pre-fader meter, the mix button's dot)."""
import os

M = "&#8722;"  # minus sign


def fpos(db):
    """Fader law from tokens.css: +12 = 1, 6 dB per 1/12 down to -12, then 12 dB per 1/6."""
    if db is None:
        return 0
    if db >= -12:
        return round(1 - (12 - db) / 72, 3)
    return round(max(0, 0.667 - (-12 - db) / 72), 3)


def mpos(db):
    return round(max(0, min(1, 1 + db / 60)), 3)


def dbt(db, unit=False):
    if db is None:
        return "&#8734;"
    s = ("+" if db > 0.04 else M if db < -0.04 else "") + f"{abs(db):.1f}"
    return s + ('<span class="lr-field__unit">dB</span>' if unit else "")


FSCALE = '<div class="lr-scale"><span style="--at:1">12</span><span style="--at:.917">6</span><span style="--at:.833" class="is-unity">0</span><span style="--at:.75">6</span><span style="--at:.667">12</span><span style="--at:.5">24</span><span style="--at:.333">36</span><span style="--at:.167">48</span><span style="--at:0">&#8734;</span></div>'
MSCALE = '<div class="lr-scale lr-scale--right"><span style="--at:1">0</span><span style="--at:.9">6</span><span style="--at:.8">12</span><span style="--at:.7">18</span><span style="--at:.6">24</span><span style="--at:.4">36</span><span style="--at:.2">48</span><span style="--at:0">60</span></div>'
TICKS = '<div class="lr-scale mx-ticks"><span style="--at:1"></span><span style="--at:.9"></span><span style="--at:.8"></span><span style="--at:.6"></span><span style="--at:.4"></span><span style="--at:.2"></span><span style="--at:0"></span></div>'

ID = dict(v="var(--lr-id-vocals)", g="var(--lr-id-guitar)", b="var(--lr-id-bass)", d="var(--lr-id-drums)",
          k="var(--lr-id-keys)", o="var(--lr-id-other)", mix="#bdbdbd")

PLAYERS = [("Yash", "g"), ("John", "b"), ("Mason", "d")]


def meter(lvl, peak, clip=False, off=False, wide=False, fline=None):
    cls = "lr-meter" + (" lr-meter--wide" if wide else "") + (" is-off" if off else "")
    fl = "" if fline is None else f'<i class="mx-fline" style="--fp:{fline}"></i>'
    if off:
        return f'<div class="{cls}"><i class="lr-meter__clip"></i><i class="lr-meter__ch"></i><i class="lr-meter__ch"></i></div>'
    l, p = mpos(lvl), mpos(peak)
    l2, p2 = mpos(lvl - 1.6), mpos(peak - 1.1)
    return (f'<div class="{cls}"><i class="lr-meter__clip{" is-on" if clip else ""}"></i>'
            f'<i class="lr-meter__ch" style="--lvl:{l};--peak:{p}"></i><i class="lr-meter__ch" style="--lvl:{l2};--peak:{p2}"></i>{fl}</div>')


# ------------------------------------------------------------------ chrome
ICONS = '''<svg width="0" height="0" style="position:absolute"><defs>
<symbol id="i-gear" viewBox="0 0 16 16"><circle cx="8" cy="8" r="5.6" fill="none" stroke="currentColor" stroke-width="2.6" stroke-dasharray="2.3 2.1"/><circle cx="8" cy="8" r="3.6" fill="none" stroke="currentColor" stroke-width="2.2"/></symbol>
<symbol id="i-phone" viewBox="0 0 16 16"><path d="M5 1h6a1 1 0 0 1 1 1v12a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V2a1 1 0 0 1 1-1zm.5 2v9h5V3zM7 13v1h2v-1z" fill-rule="evenodd"/></symbol>
<symbol id="i-click" viewBox="0 0 16 16"><path d="M6 2h4l3 12H3zm.9 1.5L5 12h6L9.1 3.5zM7.4 10l3.9-6 1 .7L8.6 10z" fill-rule="evenodd"/></symbol>
<symbol id="i-plus" viewBox="0 0 16 16"><path d="M7.2 3h1.6v4.2H13v1.6H8.8V13H7.2V8.8H3V7.2h4.2z"/></symbol>
<symbol id="i-prev" viewBox="0 0 16 16"><path d="M10 3 5 8l5 5V3z"/></symbol>
<symbol id="i-next" viewBox="0 0 16 16"><path d="m6 3 5 5-5 5V3z"/></symbol>
<symbol id="i-insp" viewBox="0 0 16 16"><path d="M2 3h12v10H2zm1.5 1.5v7H9v-7zm7 0v7h2v-7z" fill-rule="evenodd"/></symbol>
<symbol id="i-strips" viewBox="0 0 16 16"><path d="M3 2h2v12H3zm4 0h2v12H7zm4 0h2v12h-2z"/></symbol>
<symbol id="i-grid" viewBox="0 0 16 16"><path d="M2 3h3v2H2zm4.5 0h3v2h-3zM11 3h3v2h-3zM2 7h3v2H2zm4.5 0h3v2h-3zM11 7h3v2h-3zM2 11h3v2H2zm4.5 0h3v2h-3zm4.5 0h3v2h-3z"/></symbol>
</defs></svg>'''

MACBAR = '''<div class="mk-macbar"><span>&#63743;</span><span class="app">Live Room</span><span>File</span><span>Edit</span><span>View</span><span>Track</span><span>Transport</span><span>Window</span><span>Help</span><span class="right lr-num">Sun 6 Dec&nbsp;&nbsp;20:14</span></div>'''


def shell(phones="3", lvl=-9, peak=-4, lim=True, db=-3.0, engine=True, quiet=False):
    eng = ('<span class="lr-status"><i class="lr-dot lr-dot--ok"></i>UMC1820 &middot; 48 kHz &middot; 5.8 ms</span>')
    mtr = ('<i class="lr-meter__ch" style="--lvl:0;--peak:0"></i><i class="lr-meter__ch" style="--lvl:0;--peak:0"></i>' if quiet else
           f'<i class="lr-meter__ch" style="--lvl:{mpos(lvl)};--peak:{mpos(peak)}"></i><i class="lr-meter__ch" style="--lvl:{mpos(lvl-1.5)};--peak:{mpos(peak-1)}"></i>')
    return f'''<div class="lr-bar lr-bar--shell" style="position:relative;padding-left:0">
<span class="lr-lights"><i></i><i></i><i></i></span>
<svg class="mk-logo" viewBox="0 0 18 18"><rect x="1.5" y="1.5" width="15" height="15" rx="3" fill="none" stroke="#e8e8e8" stroke-width="1.6"/><circle cx="9" cy="9" r="3" fill="#e5533d"/></svg>
<div class="lr-tabs"><div class="lr-tab">Stage</div><div class="lr-tab is-current">Mixes</div><div class="lr-tab">Studio</div></div>
<span class="lr-grow"></span>
<span class="lr-status" title="Not recording"><i class="lr-dot"></i></span><span class="lr-sep"></span>
{eng}
<span class="lr-status" style="gap:3px"><svg width="14" height="14"><use href="#i-phone"/></svg>{phones}</span><span class="lr-sep"></span>
<div class="mk-master"><span class="lr-bar__label">Output</span><div class="mk-master__meter"><div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i>{mtr}</div>
<div class="lr-scale lr-scale--h"><span style="--at:0">60</span><span style="--at:.2">48</span><span style="--at:.4">36</span><span style="--at:.6">24</span><span style="--at:.8">12</span><span style="--at:.9">6</span><span style="--at:1">0</span></div></div>
<span class="lr-led lr-led--limit{" is-on" if lim and not quiet else ""}">Lim</span>
<div class="lr-fader lr-fader--h" style="width:76px;--pos:{fpos(db)}"><i class="lr-fader__cap"></i></div>
<span class="lr-field lr-field--num" style="width:62px">{dbt(db)}<span class="lr-field__unit">dB</span></span></div>
<span class="lr-sep"></span><span class="lr-btn lr-btn--icon lr-btn--flat"><svg width="16" height="16"><use href="#i-gear"/></svg></span></div>'''


def helpline(name, text, acts=(), right="All changes saved", msg=""):
    a = "".join(f'<span class="lr-help__act">{k}<span>{v}</span></span>' for k, v in acts)
    m = f'<span>{msg}</span>' if msg else ""
    return (f'<div class="lr-help"><span class="lr-help__name">{name}</span><span>{text}</span>{a}'
            f'<span class="lr-help__right">{m}<span>{right}</span><span class="lr-key">?</span></span></div>')


def K(k):
    return f'<span class="lr-key">{k}</span>'


def pantext(pan):
    a = round(abs(pan) * 100)
    return "Centre" if a == 0 else ("L" if pan < 0 else "R") + str(a)


def tops(*, pan=None, mono=False, m=None, note="", note_cls="", lim=None, cap=False):
    """The rows above the fader (1.4, revision 2026-12-08): state note 30, pan 14 + 14 (+4), button row 24.
    pan None: no pan on this strip (Song, folded, pinned), the rows blank. m None: no M (Main mix, Song...).
    lim: None, False (idle) or True (lit), the pinned strip's light in the button row."""
    n = f'<div class="mx-note {note_cls}">{note}</div>'
    if pan is None:
        p = '<div class="mx-panro"></div><div class="mx-pan mx-pan--none"></div>'
    elif mono:
        p = '<div class="mx-panro is-off">off</div><div class="mx-pan is-disabled"></div>'
    else:
        lo, hi = sorted((0.5, 0.5 + pan / 2))
        c = '<span class="mx-pancap">Pan</span>' if cap else ""
        p = (f'<div class="mx-panro{" has-cap" if cap else ""}">{c}{pantext(pan)}</div><div class="mx-pan" style="--pos:{0.5 + pan / 2};--lo:{lo};--hi:{hi}">'
             '<i class="mx-pan__fill"></i><i class="mx-pan__mid"></i><i class="mx-pan__cap"></i></div>')
    b = ""
    if m is not None:
        b = f'<span class="lr-lb lr-lb--mute{" is-on" if m else ""}">M</span>'
    elif lim is not None:
        b = f'<span class="lr-led lr-led--limit{" is-on" if lim else ""}">Lim</span>'
    return f'<div class="mx-tops">{n}{p}<div class="mx-btnrow">{b}</div></div>'


def strip(name, sub, idc, db, lvl=-18, peak=-12, *, w=120, clip=False, standby=False, muted=False, sel=False, own=False,
          pan=0.0, mono=False, m=None, mutehere=False, cap=False):
    """One channel strip on the Mixes tab: one level, one pan and (player mixes) one mute in one mix.
    w is the automatic width (1.5): from 80 px down the scales become ticks and the peak read-out goes.
    m: None in the Main mix (no M), else whether this mix's M is lit. muted: muted for everyone (the Stage's)."""
    cls = ["lr-strip", "mx-auto"]
    if sel: cls.append("is-selected")
    if muted: cls.append("is-muted")
    if mutehere and not muted: cls.append("mx-mutedhere")
    if standby: cls.append("mx-standby")
    if own: cls.append("mx-me")
    small = w < 80
    if small: cls.append("mx-small")
    h = [f'<div class="{" ".join(cls)}" style="--lr-id:{ID[idc]};width:{w}px">']
    h.append('<div class="mx-slack"></div>')
    if muted and m:
        note, ncls = ("Muted for all<br>+ this mix" if w >= 80 else "Muted: all<br>+ this mix"), "mx-note--all"
    elif muted:
        note, ncls = "Muted for<br>everyone&nbsp;&rsaquo;", "mx-note--all"
    elif m:
        note, ncls = "Muted in<br>this mix", "mx-note--here"
    else:
        note, ncls = "", ""
    h.append(tops(pan=pan, mono=mono, m=m, note=note, note_cls=ncls, cap=cap))
    if m is not None and db is None and not standby:
        cls.append("mx-fbottom")
        h[0] = h[0].replace('class="lr-strip mx-auto', 'class="lr-strip mx-fbottom mx-auto', 1)
    fcls = "lr-fader" + (" lr-fader--narrow" if small else "") + (" is-disabled" if standby else "")
    h.append('<div class="lr-levels">')
    dark = muted and m is not None   # pre-fader meter in a player's mix: nothing reaches any mix
    fl = fpos(db) if m is not None and not standby and not dark else None   # the fader's level across a pre-fader meter (1.4.5)
    if dark:
        lvl, peak = -99, -99
    if small:
        h.append(f'{TICKS}<div class="{fcls}" style="--pos:{fpos(db)}"><i class="lr-fader__cap"></i></div>{meter(lvl, peak, clip, standby, fline=fl)}{TICKS}')
    else:
        h.append(f'{FSCALE}<div class="{fcls}" style="--pos:{fpos(db)}"><i class="lr-fader__cap"></i></div>{meter(lvl, peak, clip, standby, fline=fl)}{MSCALE}')
    h.append('</div>')
    pk = "" if standby or dark else ("+0.4" if clip else dbt(peak))
    if small:
        h.append(f'<div class="lr-strip__read mx-read1"><span class="lr-field lr-field--s">{dbt(db)}</span></div>')
    else:
        h.append(f'<div class="lr-strip__read"><span class="lr-field lr-field--s">{dbt(db, w >= 100)}</span><span class="lr-field lr-field--s lr-field--readout{" is-clipped" if clip else ""}">{pk}</span></div>')
    tag = '<span class="mx-metag">own</span>' if own else ""
    sub2 = "muted for everyone" if muted else sub
    h.append(f'<div class="lr-plate"><div class="lr-plate__name">{name}</div><div class="lr-plate__sub">{sub2}{tag}</div></div></div>')
    return "".join(h)


def folded(count, idc, lvl, peak, w):
    small = w < 80
    return (f'<div class="lr-strip mx-auto mx-sum" style="--lr-id:{ID[idc]};width:{w}px"><div class="mx-slack"></div>{tops()}'
            f'<div class="lr-levels">{TICKS if small else MSCALE.replace("lr-scale--right","")}{meter(lvl, peak, wide=True)}</div>'
            f'<div class="lr-strip__read mx-read1"><span class="lr-field lr-field--s lr-field--readout">{dbt(peak)}</span></div>'
            f'<div class="lr-plate"><div class="lr-plate__name">{count} ch</div><div class="lr-plate__sub">folded</div></div></div>')


def mixstrip(player, idc, db, lvl, peak, out, lim=False, loud=False):
    """The pinned strip, player mixes only: the mix level, Lim and "Too loud: lower Mix level". Output and click are in the toolbar."""
    t = tops(lim=lim, note="Too loud:<br>lower Mix level" if loud else "", note_cls="mx-note--loud")
    return (f'<div class="mx-pinned"><div class="mx-group mx-group--pin"><div class="mx-group__head mx-group__head--plain">Mix</div><div class="mx-group__strips">'
            f'<div class="lr-strip lr-strip--master mx-mixstrip" style="--lr-id:{ID[idc]}"><div class="mx-slack"></div>{t}'
            f'<div class="lr-levels">{FSCALE}<div class="lr-fader" style="--pos:{fpos(db)}"><i class="lr-fader__cap"></i></div>{meter(lvl, peak, wide=True)}{MSCALE}</div>'
            f'<div class="lr-strip__read"><span class="lr-field lr-field--s">{dbt(db, True)}</span><span class="lr-field lr-field--s lr-field--readout">{dbt(peak)}</span></div>'
            f'<div class="lr-plate"><div class="lr-plate__name">{player}&rsquo;s mix</div><div class="lr-plate__sub">Level</div></div></div></div></div></div>')


def group(name, idc, strips, *, folded_=False):
    chev = '<span class="lr-chev"></span>' if folded_ else '<span class="lr-chev lr-chev--open"></span>'
    return (f'<div class="mx-group" style="--lr-id:{ID[idc]}"><div class="mx-group__head">{chev}<span class="mx-group__name">{name}</span></div>'
            f'<div class="mx-group__strips">{"".join(strips)}</div></div>')


def mixbtn(name, idc, on=False, dot=False):
    d = '<i class="mx-mixbtn__dot"></i>' if dot else ""
    return f'<span class="lr-btn mx-mixbtn{" is-on" if on else ""}" style="--lr-id:{ID[idc]}"><i class="mx-mixbtn__id"></i>{name}{d}</span>'


def toolbar(players, sel=None, *, loud=None, moreme=0.0, out="Outputs 1-2", out_warn=False, click=None, record=True, menu_open=False, tight=False):
    """sel: None for the Main mix, else the player's name."""
    btns = mixbtn("Main mix", "mix", sel is None) + "".join(mixbtn(n, c, n == sel, n == loud) for n, c in players)
    pl = sel is not None
    dis = "" if pl else " is-disabled"
    mm = (f'<span class="lr-bar__label{"" if pl else " lr-off"}">More me</span>'
          f'<div class="lr-fader lr-fader--h mx-moreme{dis}" style="{"width:56px;" if tight else ""}--pos:{0.5 + (moreme if pl else 0) / 24}"><i class="mx-moreme__zero"></i><i class="lr-fader__cap"></i></div>'
          f'<span class="lr-field lr-field--num{dis}" style="width:58px">{dbt(moreme) if pl else "&ndash;"}<span class="lr-field__unit">dB</span></span>')
    copy = f'<span class="lr-select{"" if pl else " mx-dis"}" style="width:{98 if tight else 118}px">Copy mix from</span>'
    cap = "Hears through" if pl else "Output"
    outc = f'<span class="lr-bar__label">{cap}</span><span class="lr-select mx-out{" mx-warnsel" if out_warn else ""}{" is-open" if menu_open else ""}" style="width:{132 if tight else 136}px">{out}</span>'
    clk = ""
    if pl:
        clk = f'<span class="lr-check mx-tbcheck{" is-on" if click else ""}">Hears the click</span>'
    rec = (('' if tight else '<span class="lr-bar__label" style="margin-left:6px">Song</span>') + f'<span class="lr-select" style="width:{80 if tight else 130}px">Quiet 8856</span>'
           '<span class="lr-btn lr-btn--l lr-btn--rec mx-record"><svg width="12" height="12" viewBox="0 0 16 16"><circle cx="8" cy="8" r="5" fill="currentColor"/></svg>Record take</span>') if record else ""
    return (f'<div class="lr-bar"><span class="lr-btngroup">{btns}</span><span class="lr-sep"></span>{mm}<span class="lr-sep"></span>{copy}'
            f'<span class="lr-sep"></span>{outc}{clk}<span class="lr-grow"></span>{rec}</div>')


def mixhead(player=None, idc="mix", text="", right=""):
    if player:
        return (f'<div class="mx-mixhead is-player" style="--mix-id:{ID[idc]}"><span class="mx-mixhead__tag">Editing</span><span class="mx-mixhead__name">{player}&rsquo;s mix</span>'
                f'<span>{text}</span><span class="lr-grow"></span>{right}</div>')
    return f'<div class="mx-mixhead"><span class="mx-mixhead__name">Main mix</span><span>{text}</span><span class="lr-grow"></span>{right}</div>'


def screen(caption, tb, body, hl, width=1440, **sh):
    return f'''<div class="mk-cap2" style="width:{width}px">{caption}</div>
<div class="mk-screen" style="width:{width}px">{MACBAR}<div class="mk-window">{shell(**sh)}{tb}<div class="mx-body">{body}</div>{hl}</div></div>'''


def width_for(area, n):
    return max(64, min(160, area // n))


BAND3 = [("Yash", "g"), ("John", "b"), ("Mason", "d")]
BAND4 = BAND3 + [("Priya", "k")]

# ------------------------------------------------------------------ (a) Main mix, three players
W = width_for(1440 - 2 * 3, 7)
ya = [strip("Vocals", "Yash", "v", -4.0, -14, -8.2, w=W, cap=True),
      strip("Electric", "Yash", "g", -6.0, -11, -6.1, w=W, sel=True, pan=-0.3),
      strip("Acoustic", "Yash &middot; standby", "g", 0.0, w=W, standby=True)]
jo = [strip("Bass", "John", "b", -8.0, -13, -7.4, w=W),
      strip("Electric", "John &middot; standby", "g", 0.0, w=W, standby=True, pan=0.3)]
ma = [strip("Drums", "Mason", "d", -10.0, -5, -0.2, w=W, clip=True),
      strip("Vocal mic", "Mason", "v", -6.0, -40, -31, w=W, muted=True)]
body_a = ('<div class="mx-main">' + mixhead(text="What the room hears &middot; 7 channels &middot; 1 muted, 2 on standby &middot; Song playback: players&rsquo; headphones only")
          + '<div class="mx-surface"><div class="mx-groups">' + group("Yash", "g", ya) + group("John", "b", jo) + group("Mason", "d", ma)
          + '<div class="mx-fill"></div></div></div></div>')
help_a = helpline("Pan, Electric in the Main mix", "Where it sits between the room&rsquo;s left and right speakers, and where its takes play back: L30. Headphones have their own pan in each player&rsquo;s mix.",
                  [("Drag", "change"), (K("&#8679;") + "Drag", "fine"), ("Double-click", "centre"), ("Click the number", "type")])
A = screen(f"<b>(a) Main mix, three players (7 channels) at 1440.</b> Strips fill the width up to 160 px each ({W} px here, capped; the rest is background). "
           "Above each fader (revision 2026-12-08): the state note, the pan (Yash&rsquo;s electric at L30 in the room, the hover help shown) and an empty button row: "
           "the Main mix has no M, so the faders stay where they are in every mix. Mason&rsquo;s vocal mic was muted on his Stage marker: grey "
           "&ldquo;Muted for everyone&rdquo; above the pan and on the plate, both links to the Stage. No pinned strip: the Main mix&rsquo;s overall level is Output in the top bar. More me and Copy mix from are "
           "disabled; the room&rsquo;s output is chosen in the toolbar.",
           toolbar(BAND3, None, out="Outputs 1-2"), body_a, help_a)

# ------------------------------------------------------------------ (b) Yash's mix, four players
W = width_for(1440 - 100 - 2 * 5, 10)
yb = [strip("Vocals", "Yash", "v", 3.0, -14, -8.2, w=W, own=True, m=False, cap=True),
      strip("Electric", "Yash", "g", 0.0, -11, -6.1, w=W, own=True, m=False, pan=0.2),
      strip("Acoustic", "standby", "g", 3.0, w=W, own=True, standby=True, m=False)]
jb = [strip("Bass", "John", "b", -9.0, -13, -7.4, w=W, m=False),
      strip("Electric", "John &middot; standby", "g", -12.0, w=W, standby=True, m=False, pan=-0.6)]
mb = [strip("Drums", "Mason", "d", -40.0, -6, -1.5, w=W, m=False),
      strip("Vocal mic", "Mason", "v", -12.0, -40, -31, w=W, muted=True, m=False)]
pb = [strip("Keys", "Priya", "k", -10.0, -16, -10.0, w=W, m=True, mutehere=True, pan=-0.45),
      strip("Vocals", "Priya", "v", -8.0, -19, -12.0, w=W, m=False, pan=0.3)]
rb = [strip("Song", "Playback", "o", -6.0, -60, -60, w=W, standby=False, pan=None)]
rb[0] = rb[0].replace('<div class="lr-meter', '<div style="visibility:hidden" class="lr-meter', 1)
body_b = ('<div class="mx-main">' + mixhead("Yash", "g", "What Yash hears in their headphones. Nobody else&rsquo;s mix changes &middot; 9 channels")
          + '<div class="mx-surface is-player" style="--mix-id:var(--lr-id-guitar)"><div class="mx-groups">'
          + group("Yash", "g", yb) + group("John", "b", jb) + group("Mason", "d", mb) + group("Priya", "k", pb) + group("Song", "o", rb)
          + '<div class="mx-fill"></div></div>' + mixstrip("Yash", "g", 4.0, -1, -0.3, "Outputs 3-4", lim=True, loud=True) + '</div></div>')
help_b = helpline("Muted in Yash&rsquo;s mix", "Yash does not hear Keys; everyone else does.",
                  [("Click", "hear it again"), ("M", "")])
B = screen(f"<b>(b) Yash&rsquo;s mix, four players (9 channels and Song) at 1440.</b> {W} px strips fill the width beside the pinned mix level. "
           "The band, the fader wells and the pinned strip take Yash&rsquo;s colour; his channels carry the <i>own</i> tag. "
           "Revision 2026-12-08: each strip has its own pan in Yash&rsquo;s headphones and an M, mute in this mix. Priya&rsquo;s keys are muted in this mix "
           "(M lit blue, blue &ldquo;Muted in this mix&rdquo;, meter still moving, dimmed); Mason&rsquo;s vocal mic is muted for everyone "
           "(M unlit, grey &ldquo;Muted for everyone&rdquo;, meter dark). Mason&rsquo;s drums are pulled down to &minus;40 dB yet the pre-fader meter still shows them. "
           "The Song strip has no pan and no M. Yash&rsquo;s mix is pushed up and limiting: Lim lit and &ldquo;Too loud: lower Mix level&rdquo; on the Mix strip, and an orange dot on Yash&rsquo;s mix button. "
           "A thin line crosses each pre-fader meter at its fader&rsquo;s level; one &ldquo;Pan&rdquo; caption names the row on the first strip.",
           toolbar(BAND4, "Yash", loud="Yash", moreme=3.0, out="Outputs 3-4", click=True), body_b, help_b)

# ------------------------------------------------------------------ (c) eight players at 1240, from "No headphones chosen"
BAND8 = BAND4 + [("Sam", "b"), ("Lee", "g"), ("Ana", "v"), ("Kit", "d")]
W = width_for(1240 - 100 - 2 * 9, 17)
chans = [("Yash", "g", [("Vocals", "v", -6.0), ("Electric", "g", -8.0)]), ("John", "b", [("Bass", "b", 3.0), ("Vocals", "v", -4.0)]),
         ("Mason", "d", [("Drums", "d", -2.0), ("Vocal mic", "v", -10.0)]), ("Priya", "k", [("Keys", "k", -9.0), ("Vocals", "v", -12.0)]),
         ("Sam", "b", [("Bass", "b", -9.0), ("Vocals", "v", -12.0)]), ("Lee", "g", [("Electric", "g", -10.0), ("Acoustic", "g", -14.0)]),
         ("Ana", "v", [("Vocals", "v", -6.0), ("Keys", "k", -12.0)]), ("Kit", "d", [("Pads", "d", -12.0), ("Vocals", "v", -14.0)])]
groups = ""
for i, (p, c, cs) in enumerate(chans):
    groups += group(p, c, [strip(n, p, ic, d, -14 - 2 * k, -8 - 2 * k, w=W, own=(p == "John"), m=False, cap=(i == 0 and k == 0),
                                 pan=[0.0, -0.3, 0.25, 1.0][(i + k) % 4]) for k, (n, ic, d) in enumerate(cs)])
groups += group("Song", "o", [strip("Song", "Playback", "o", -6.0, -60, -60, w=W, pan=None).replace('<div class="lr-meter', '<div style="visibility:hidden" class="lr-meter', 1)])
menu = ('<div class="lr-menu mx-outmenu"><div class="lr-menu__title">Where John hears</div><div class="lr-menu__sep"></div>'
        '<div class="lr-menu__item"><span>No headphones chosen</span><span class="lr-t3">John hears nothing</span></div><div class="lr-menu__sep"></div>'
        '<div class="lr-menu__item"><span>Outputs 1-2</span><span class="lr-t3">Main mix</span></div>'
        '<div class="lr-menu__item"><span>Outputs 3-4</span><span class="lr-t3">Yash&rsquo;s mix</span></div>'
        '<div class="lr-menu__item is-hl"><span>Outputs 5-6</span><span class="lr-t3">free</span></div>'
        '<div class="lr-menu__item"><span>Outputs 7-8</span><span class="lr-t3">Mason&rsquo;s mix</span></div>'
        '<div class="lr-menu__sep"></div><div class="lr-menu__title">One output: same sound in both ears</div>'
        '<div class="lr-menu__item"><span>Output 5</span><span class="lr-t3">free</span></div><div class="lr-menu__item"><span>Output 6</span><span class="lr-t3">free</span></div></div>')
body_c = ('<div class="mx-main" style="position:relative">' + mixhead("John", "b", "What John hears in their headphones &middot; 16 channels",
          '<span class="mx-warn"><i class="lr-dot lr-dot--warn"></i>No headphones chosen: John hears nothing</span>')
          + '<div class="mx-surface is-player" style="--mix-id:var(--lr-id-bass)"><div class="mx-groups">' + groups + '<div class="mx-fill"></div></div>'
          + mixstrip("John", "b", 0.0, -60, -60, "No headphones chosen") + '</div>' + menu + '</div>')
help_c = helpline("Hears through", "Which output on the interface John&rsquo;s mix plays from. John&rsquo;s headphones should be plugged in there.", [("Click", "choose")])
C = screen(f"<b>(c) Eight players at the smallest window, 1240, arriving from &ldquo;No headphones chosen&rdquo; on John&rsquo;s Stage marker.</b> "
           f"17 strips narrow to {W} px (from 80 px down the scales are ticks and the peak read-out goes; below 64 the area would scroll). "
           "Pan and M keep their places at this width: the bar narrows, the read-out (up to R100) stays whole, M is 16 px. "
           "The tab opened on John&rsquo;s mix with the Hears through menu already open; each output says who plays there, which replaces the old inspector&rsquo;s output table.",
           toolbar(BAND8, "John", moreme=0.0, out="No headphones chosen", out_warn=True, click=True, menu_open=True, tight=True), body_c, help_c, width=1240)

# ------------------------------------------------------------------ (d) empty
body_d = ('<div class="mx-main">' + mixhead(text="What the room hears &middot; no channels yet")
          + '<div class="mx-surface"><div class="mx-groups"><div class="mx-fill"><div class="lr-empty"><div class="lr-empty__title">No players yet</div>'
            '<div class="lr-empty__text">Each player you add on the Stage gets a channel here for every instrument and microphone, and a headphone mix of their own.</div>'
            '<div class="lr-empty__actions"><span class="lr-btn lr-btn--default">Go to Stage</span></div></div></div></div></div></div>')
help_d = helpline("Mixes", "Nothing to mix yet. Players are added on the Stage.", [(K("&#8984;1"), "Stage")])
D = screen("<b>(d) Empty state.</b> One button, Go to Stage (players are added there, not here). The toolbar&rsquo;s Output works already, so the room&rsquo;s speakers can be chosen first.",
           toolbar([], None, out="Outputs 1-2", record=True), body_d, help_d, phones="0", quiet=True, db=0.0)

# ------------------------------------------------------------------ (e) close-up: the top of the strip, every state (revision 2026-12-08)
def states(w):
    return [strip("Electric", "Yash", "g", -3.0, -12, -7, w=w, m=False, pan=-0.3),
            strip("Keys", "Priya", "k", -6.0, -14, -9, w=w, m=True, mutehere=True),
            strip("Vocal mic", "Mason", "v", -6.0, -40, -31, w=w, m=False, muted=True),
            strip("Bass", "John", "b", -6.0, -14, -9, w=w, m=True, muted=True, pan=0.5),
            strip("Acoustic", "John &middot; standby", "g", -6.0, w=w, m=False, standby=True, pan=1.0),
            strip("Drums", "Mason", "d", None, -8, -3, w=w, m=False)]


mono = [strip("Electric", "Yash", "g", -3.0, -12, -7, w=119, m=False, mono=True),
        strip("Bass", "John", "b", -6.0, -14, -9, w=119, m=False, mono=True)]
body_e = ('<div class="mx-surface is-player" style="--mix-id:var(--lr-id-guitar)"><div class="mx-groups">'
          + group("At 119 px", "g", [states(119)[0].replace('<div class="mx-panro">', '<div class="mx-panro has-cap"><span class="mx-pancap">Pan</span>', 1)] + states(119)[1:])
          + group("At 64 px", "g", states(64))
          + group("One output: pan off", "o", mono) + '<div class="mx-fill"></div></div>'
          + mixstrip("Yash", "g", -2.0, -12, -6, "", lim=False) + mixstrip("Yash", "g", 4.0, -1, -0.3, "", lim=True, loud=True) + '</div>')
head_e = mixhead("Yash", "g", "What Yash hears in their headphones", '<span>One output: pan is off &middot; choose a pair in Hears through</span>')
E = ('<div class="mk-cap2" style="width:1600px"><b>(e) Close-up of the strip&rsquo;s top, every state, in a player&rsquo;s mix (revision 2026-12-08).</b> '
     "Top to bottom above the fader: headroom, the 30 px state note, the pan read-out and bar (14 + 14 px, 4 px space), the 24 px button row. "
     "Left to right in each group: panned L30; muted in this mix (lit M, blue words, meter moving dimmed); muted for everyone (M unlit, blue underlined words with &rsaquo; that lead to the Stage, meter dark; a click on M opens the two-item menu); "
     "both (M lit, &ldquo;Muted for all / + this mix&rdquo;, at 64 px &ldquo;Muted: all / + this mix&rdquo;); standby (all dimmed but the plate, the pan still set); a fader at the bottom (meter at 45%, the line at the fader&rsquo;s level). "
     "At 64 px the words take two lines whole and &ldquo;Centre&rdquo; and R100 fit. "
     "A mix on one output: every pan reads &ldquo;off&rdquo;, no thumb, the reason once in the header band (the band above shows that sentence as it reads for such a mix; in the app it appears only when the chosen mix plays from one output). The pinned Mix strip: Lim idle, then lit with &ldquo;Too loud: lower Mix level&rdquo;.</div>"
     f'<div class="mk-screen mx-close" style="width:1600px;height:540px"><div class="mx-body"><div class="mx-main">{head_e}{body_e}</div></div></div>')

CSS = '''
  /* Mockup scaffolding (mk-), as in shell.html. */
  html, body { margin: 0; background: #060606; }
  body { padding: 24px 0 80px; }
  .mk-screen { width: 1440px; height: 900px; margin: 0 auto 56px; position: relative; display: flex; flex-direction: column; overflow: hidden; outline: 1px solid #333; }
  .mk-macbar { height: 24px; flex: none; display: flex; align-items: center; padding: 0 14px; background: #1d1d1d; color: #e8e8e8; font-size: 13px; border-bottom: 1px solid #000; }
  .mk-macbar > span { padding: 0 9px; height: 22px; display: flex; align-items: center; }
  .mk-macbar > span.app { font-weight: 600; }
  .mk-macbar .right { margin-left: auto; color: #cfcfcf; }
  .mk-window { flex: 1; display: flex; flex-direction: column; min-height: 0; }
  .mk-logo { width: 18px; height: 18px; margin: 0 10px 0 70px; flex: none; }
  .mk-master { display: flex; align-items: center; gap: 6px; }
  .mk-master__meter { width: 132px; padding-right: 8px; }
  .mk-master__meter .lr-scale { margin-top: 3px; }
  .mk-cap2 { width: 1440px; margin: 0 auto 8px; font-size: 13px; line-height: 1.4; color: var(--lr-text-2); }
  .mk-h1 { width: 1440px; margin: 0 auto 20px; font-size: 15px; font-weight: 600; color: var(--lr-text-1); }

  /* Mixer-tab parts (mx-). Proposed additions to tokens.css; they use only existing tokens.
     The one new idea is --mix-id: the identity colour of the player whose mix is being edited. */
  .mx-body { flex: 1; display: flex; min-height: 0; background: var(--lr-bg-1); }
  .mx-main { flex: 1; display: flex; flex-direction: column; min-width: 0; }
  .mx-mixhead { height: 26px; flex: none; display: flex; align-items: center; gap: 8px; padding: 0 8px; background: var(--lr-bg-2); border-bottom: 1px solid var(--lr-line); font-size: var(--lr-fs-s); color: var(--lr-text-2); white-space: nowrap; overflow: hidden; }
  .mx-mixhead__name { font-size: var(--lr-fs-l); font-weight: var(--lr-fw-bold); color: var(--lr-text-1); margin-right: 4px; }
  .mx-mixhead.is-player { background: color-mix(in srgb, var(--mix-id) 24%, var(--lr-bg-2)); box-shadow: inset 0 3px 0 var(--mix-id); color: var(--lr-text-1); padding-top: 2px; }
  .mx-mixhead__tag { font-size: var(--lr-fs-s); font-weight: var(--lr-fw-bold); color: var(--lr-text-on-lit); background: var(--mix-id); padding: 1px 6px; border-radius: var(--lr-r); }
  .mx-back { height: 18px; margin-left: 8px; gap: 6px; }
  .mx-surface { flex: 1; display: flex; min-height: 0; }
  .mx-groups { flex: 1; display: flex; min-width: 0; overflow: hidden; }
  .mx-fill { flex: 1; background: var(--lr-bg-1); min-width: 0; }
  .mx-group { display: flex; flex-direction: column; flex: none; border-right: 2px solid var(--lr-line); }
  .mx-group__head { height: 20px; flex: none; display: flex; align-items: center; gap: 5px; padding: 0 6px 0 5px; background: var(--lr-bg-3); border-bottom: 1px solid var(--lr-line); border-left: 3px solid var(--lr-id); font-size: var(--lr-fs-s); font-weight: var(--lr-fw-bold); color: var(--lr-text-1); white-space: nowrap; overflow: hidden; }
  .mx-group__head--plain { border-left: 0; padding-left: 8px; color: var(--lr-text-2); }
  .mx-group__note { margin-left: auto; font-weight: var(--lr-fw); color: var(--lr-text-3); overflow: hidden; text-overflow: ellipsis; }
  .mx-group__strips { flex: 1; display: flex; min-height: 0; }
  .mx-group__strips > .lr-strip:last-child { border-right: 0; }
  .mx-pinned { display: flex; flex: none; border-left: 2px solid var(--lr-line); }
  .mx-pinned .mx-group:last-child { border-right: 0; }
  .mx-pinned .lr-strip--master { border-left: 0; }
  .mx-phone { display: inline-flex; color: var(--lr-text-off); position: relative; }
  .mx-phone.is-on { color: var(--lr-text-2); }
  .mx-phone.is-on::after { content: ""; position: absolute; right: -3px; top: -2px; width: 5px; height: 5px; border-radius: 50%; background: var(--lr-ok); }
  .mx-phone.is-busy { color: var(--lr-text-1); }
  .mx-phone.is-busy::after { box-shadow: 0 0 0 2px rgba(63, 191, 95, 0.35); }
  .mx-mixhead .mx-phone { margin-left: 8px; margin-right: 2px; }
  .mx-mixbtn { padding: 0 9px 0 0; gap: 6px; overflow: hidden; }
  .mx-mixbtn__id { width: 3px; align-self: stretch; background: var(--lr-id); margin-right: 3px; }
  .mx-mixbtn.is-on .mx-phone, .mx-mixbtn.is-on .mx-phone.is-on { color: var(--lr-text-on-lit); }
  .mx-moreme { width: 110px; }
  .mx-moreme__zero { position: absolute; left: 50%; top: 1px; bottom: 1px; width: 1px; background: var(--lr-tick); }
  .lr-off, .mx-dis { color: var(--lr-text-off); }
  .mx-dis { background: var(--lr-bg-3); }
  .lr-field.is-disabled .lr-field__unit { color: var(--lr-text-off); }
  .mx-chev { display: inline-block; margin-right: 4px; }
  .lr-strip__sect-title { display: flex; align-items: center; }
  .mx-r { margin-left: auto; color: var(--lr-text-2); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; max-width: 48px; }
  .mx-send { padding-left: 0; gap: 0; }
  .mx-send::before { content: ""; display: block; width: 3px; height: 100%; border-radius: 0; background: var(--lr-id); margin-right: 4px; flex: none; }
  .mx-send > span:first-child { flex: 1; overflow: hidden; }
  .mx-send > span:last-child { padding-right: 4px; }
  .mx-standby > *:not(.lr-plate) { opacity: .42; }
  .mx-standby .lr-plate__name { color: var(--lr-text-3); }
  .mx-metag { display: inline-block; font-size: var(--lr-fs-scale); font-weight: var(--lr-fw-bold); line-height: 12px; padding: 0 4px; margin-left: 5px; border-radius: var(--lr-r); color: var(--lr-text-on-lit); background: var(--lr-id); vertical-align: 1px; }
  .mx-surface.is-player .mx-groups .lr-strip .lr-levels { background: color-mix(in srgb, var(--mix-id) 7%, transparent); }
  .mx-surface.is-player .mx-groups .lr-strip.mx-me .lr-levels { background: color-mix(in srgb, var(--mix-id) 20%, transparent); }
  .mx-surface.is-player .mx-groups { box-shadow: inset 0 0 0 0 transparent; }
  .mx-mixstrip { background: color-mix(in srgb, var(--lr-id) 14%, var(--lr-bg-3)); }
  .mx-smgroup { margin-top: 2px; display: flex; }
  .mx-smgroup .lr-btn, .mx-smgroup2 .lr-btn { height: var(--lr-h-s); flex: 1; padding: 0 3px; min-width: 0; }
  .mx-smgroup2 { flex: none; width: 100px; }
  .mx-check { font-size: var(--lr-fs-s); padding: 2px 3px; }
  .mx-ro { background: transparent; border-color: transparent; color: var(--lr-text-2); padding: 0 2px; }
  .mx-ticks { width: 6px; }
  .mx-slack { flex: 1 1 0; min-height: 0; }
  .mx-groups .lr-levels, .mx-pinned .lr-levels { flex: 0 1 500px; }
  .mx-groups .lr-strip__read, .mx-pinned .lr-strip__read { flex: none; }
  .lr-strip__read .lr-field { padding: 0 1px; } .lr-strip__read .lr-field__unit { margin-left: 2px; }
  .mx-nsect { padding: 2px 1px; }
  .mx-nslot { padding: 0 2px; font-size: var(--lr-fs-scale); justify-content: center; } .mx-nslot::before { display: none; }
  .mx-nsect .mx-send { font-size: var(--lr-fs-scale); }
  .mx-grid > * { overflow: hidden; }
  .mx-insp .lr-row .lr-fader--h, .mx-cell .lr-fader--h { width: auto; flex: 1 1 40px; min-width: 0; }
  .lr-strip--narrow .lr-plate { padding: 3px 2px 4px; text-align: center; }
  .lr-strip--narrow .lr-plate__name { font-size: var(--lr-fs-s); }
  .lr-strip--narrow .lr-levels { gap: 2px; padding-left: 0; padding-right: 0; }
  .mx-sum { background: var(--lr-bg-1); }
  .mx-warn { display: inline-flex; align-items: center; gap: 5px; color: var(--lr-warn); }
  /* inspector */
  .mx-insp { width: 264px; flex: none; border-left: 1px solid var(--lr-line); overflow: hidden; }
  .mx-insp__title { border-left: 3px solid var(--lr-id); padding: 6px 8px 7px; background: var(--lr-bg-3); }
  .mx-insp .lr-row > label { flex-basis: 84px; }
  .mx-insp .lr-section:first-of-type { border-top: 1px solid var(--lr-line); }
  .mx-routes { margin-top: 6px; border: 1px solid var(--lr-line-soft); background: var(--lr-bg-1); }
  .mx-route { display: grid; grid-template-columns: 34px 3px 1fr auto; gap: 6px; align-items: center; height: 20px; padding: 0 6px; font-size: var(--lr-fs-s); color: var(--lr-text-2); }
  .mx-route + .mx-route { border-top: 1px solid var(--lr-line-soft); }
  .mx-route > i { width: 3px; height: 12px; background: var(--lr-id); }
  .mx-route.is-this { background: var(--lr-bg-4); color: var(--lr-text-1); }
  .mx-route.is-free { color: var(--lr-text-off); } .mx-route.is-free > i { background: transparent; }
  .mx-insp .lr-strip--row .lr-plate { flex: 0 0 96px; }
  .mx-insp .lr-strip--row .lr-fader { flex: 1 1 60px; }
  .mx-insp .lr-strip--row .lr-plate__name { font-weight: var(--lr-fw); font-size: var(--lr-fs-s); }
  .mx-cur { background: var(--lr-bg-3); }
  .mx-insp .lr-select { white-space: nowrap; overflow: hidden; }
  /* send overview */
  .mx-gridwrap { flex: 1; min-width: 0; background: var(--lr-bg-1); overflow: hidden; }
  .mx-grid { display: grid; grid-template-columns: 280px repeat(4, minmax(0, 1fr)); background: var(--lr-bg-2); border-bottom: 1px solid var(--lr-line); }
  .mx-grid > * { border-right: 1px solid var(--lr-line); border-bottom: 1px solid var(--lr-line-soft); min-width: 0; }
  .mx-colhead { height: 40px; padding: 4px 8px 0; background: var(--lr-bg-3); border-top: 3px solid var(--lr-id); border-bottom: 1px solid var(--lr-line) !important; }
  .mx-colhead--corner { border-top-color: var(--lr-bg-3); }
  .mx-colhead__name { font-size: var(--lr-fs-l); font-weight: var(--lr-fw-bold); color: var(--lr-text-1); display: flex; align-items: center; gap: 8px; }
  .mx-colhead__sub { font-size: var(--lr-fs-s); margin-top: 1px; white-space: nowrap; overflow: hidden; }
  .mx-ghead { grid-column: 1 / -1; height: 20px; display: flex; align-items: center; gap: 5px; padding: 0 6px 0 5px; background: var(--lr-bg-3); border-left: 3px solid var(--lr-id); font-size: var(--lr-fs-s); font-weight: var(--lr-fw-bold); color: var(--lr-text-1); border-bottom: 1px solid var(--lr-line) !important; }
  .mx-ghead--foot { border-left: 0; padding-left: 8px; color: var(--lr-text-2); border-top: 1px solid var(--lr-line); }
  .mx-rowhead { height: 26px; display: flex; align-items: center; gap: 6px; padding: 0 8px 0 0; border-left: 3px solid var(--lr-id); }
  .mx-rowhead__name { flex: 0 0 74px; padding-left: 6px; font-size: var(--lr-fs-m); font-weight: var(--lr-fw-bold); color: var(--lr-text-1); white-space: nowrap; }
  .mx-rowhead__sub { flex: 1; font-size: var(--lr-fs-s); color: var(--lr-text-3); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .mx-rowhead__meter { flex: 0 0 56px; margin-right: 6px; }
  .mx-rowhead.is-dim .mx-rowhead__name, .mx-rowhead.is-dim .mx-rowhead__meter { opacity: .45; }
  .mx-rowhead--foot { border-left-color: transparent; }
  .mx-rowhead--foot .mx-rowhead__name { flex: 1; font-weight: var(--lr-fw); color: var(--lr-text-2); font-size: var(--lr-fs-s); }
  .mx-cell { height: 26px; padding: 3px 6px; display: flex; align-items: center; gap: 6px; }
  .mx-cell .lr-slot { flex: 1; height: 18px; padding: 0 6px 0 0; font-variant-numeric: tabular-nums; }
  .mx-cell .lr-slot > span:last-child { color: var(--lr-text-1); }
  .mx-cell .lr-slot .lr-t3:last-child { color: var(--lr-text-off); }
  .mx-cell.is-dim .lr-slot { opacity: .45; }
  .mx-cell.is-me { background: color-mix(in srgb, var(--lr-id) 10%, transparent); }
  .mx-cell.is-sel .lr-slot { outline: 1px solid var(--lr-sel); outline-offset: 1px; }
  .mx-cell--foot { font-size: var(--lr-fs-s); }
  .mx-warnsel { color: var(--lr-warn); }
  /* revision 2026-12-07 */
  .mx-auto { flex: none; }
  .mx-auto .lr-levels { padding-left: 4px; padding-right: 4px; }
  .mx-read1 { grid-template-columns: 1fr; }
  .mx-auto .lr-plate__name, .mx-auto .lr-plate__sub { overflow: hidden; text-overflow: ellipsis; }
  .mx-tbcheck { margin-left: 10px; font-size: var(--lr-fs-s); white-space: nowrap; }
  .lr-bar .lr-bar__label, .lr-bar .lr-select, .lr-bar .lr-field, .mx-mixbtn { white-space: nowrap; flex: none; }
  .mx-mixbtn { padding-right: 7px; }
  .mx-out.is-open { outline: 1px solid var(--lr-sel); }
  .mx-record { padding: 0 14px; font-size: var(--lr-fs-m); min-width: 120px; gap: 6px; }
  .mx-outmenu { position: absolute; z-index: 30; left: 822px; top: 0; width: 290px; }
  .mx-outmenu .lr-menu__item { justify-content: space-between; gap: 24px; }
  .mk-cap2 b { color: var(--lr-text-1); }
  /* revision 2026-12-08: state note, pan, button row above the fader (Design/04 1.4) */
  .mx-tops { flex: none; display: flex; flex-direction: column; }
  .mx-note { height: 30px; display: flex; align-items: flex-end; justify-content: center; text-align: center; padding: 0 3px 1px;
             font-size: var(--lr-fs-s); font-weight: var(--lr-fw-bold); line-height: 14px; overflow: hidden; }
  .mx-small .mx-note { letter-spacing: -0.6px; padding: 0 1px 1px; }
  .mx-note--here { color: var(--lr-mute); }
  .mx-note--all { color: var(--lr-text-2); text-decoration: underline; text-decoration-color: var(--lr-text-off); text-underline-offset: 2px; }
  .mx-note--loud { color: var(--lr-warn); }
  .mx-panro { height: 14px; text-align: center; font-size: 11px; line-height: 14px; color: var(--lr-text-2); font-variant-numeric: tabular-nums; }
  .mx-panro.is-off { color: var(--lr-text-off); }
  .mx-pan { position: relative; height: 14px; margin: 0 auto 4px; width: calc(100% - 10px); max-width: 100px; }
  .mx-pan::before { content: ""; position: absolute; left: 3px; right: 3px; top: 5px; height: 4px; border-radius: 2px; background: var(--lr-bg-0); box-shadow: 0 0 0 1px rgba(255,255,255,.06); }
  .mx-pan__fill { position: absolute; top: 5px; height: 4px; left: calc(3px + (100% - 6px) * var(--lo)); width: calc((100% - 6px) * (var(--hi) - var(--lo))); background: #8a8a8a; border-radius: 2px; }
  .mx-pan__mid { position: absolute; left: calc(50% - 0.5px); top: 3px; width: 1px; height: 8px; background: #5a5a5a; }
  .mx-pan__cap { position: absolute; top: 1px; left: calc(3px + (100% - 6px) * var(--pos) - 2px); width: 4px; height: 12px; border-radius: 1.5px; background: var(--lr-text-1); box-shadow: 0 0 0 1px rgba(0,0,0,.5); }
  .mx-pan.is-disabled::before { background: var(--lr-bg-3); }
  .mx-pan.is-disabled::after { content: ""; position: absolute; left: calc(50% - 0.5px); top: 3px; width: 1px; height: 8px; background: #3a3a3a; }
  .mx-pan--none::before { display: none; }
  .mx-btnrow { height: 24px; display: flex; align-items: center; justify-content: center; }
  .mx-small .mx-btnrow .lr-lb { width: 16px; height: 16px; }
  .mx-mutedhere .lr-meter { opacity: .45; }
  .mx-surface.is-player .mx-groups .lr-strip:not(.mx-sum) .mx-slack,
  .mx-surface.is-player .mx-groups .lr-strip:not(.mx-sum) .mx-tops { background: color-mix(in srgb, var(--mix-id) 7%, transparent); }
  .mx-surface.is-player .mx-groups .lr-strip.mx-me .mx-slack,
  .mx-surface.is-player .mx-groups .lr-strip.mx-me .mx-tops { background: color-mix(in srgb, var(--mix-id) 20%, transparent); }
  .mx-close .mx-group__head { white-space: nowrap; }
  .mx-note--all { color: var(--lr-mute); text-decoration-color: var(--lr-mute); }
  .mx-note { height: 28px; margin-bottom: 2px; }
  .mx-panro { position: relative; }
  .mx-panro.has-cap { padding-left: 21px; }
  .mx-pancap { position: absolute; left: 3px; top: 0; font-size: var(--lr-fs-scale); color: var(--lr-text-3); }
  .mx-fline { position: absolute; left: -1px; right: -1px; bottom: calc(var(--fp) * 100%); height: 1px; background: var(--lr-text-2); z-index: 2; }
  .mx-fbottom .lr-meter { opacity: .45; }
  .mx-mixbtn__dot { width: 6px; height: 6px; border-radius: 50%; background: var(--lr-warn); margin-left: 5px; }
'''


HTML = f'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Live Room: Mixes tab mockups</title>
<link rel="stylesheet" href="tokens.css">
<style>{CSS}</style>
</head>
<body class="lr">
{ICONS}
<div class="mk-h1">Live Room &middot; Mixes tab &middot; revised 2026-12-07, one home per setting; 2026-12-08, pan, mute in this mix, limiter light (spec: Design/04-mixer-and-phone.md part 1)</div>
{A}
{B}
{C}
{D}
{E}
</body>
</html>
'''

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "mixer.html")
with open(out, "w") as f:
    f.write(HTML)
print("wrote", os.path.normpath(out), len(HTML))
