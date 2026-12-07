#!/usr/bin/env python3
"""Writes ../mixer.html (static HTML, no script in the output). Run: python3 build_mixer.py
Design source for the Mixer tab mockups; the spec is Design/04-mixer-and-phone.md."""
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


def meter(lvl, peak, clip=False, off=False, wide=False):
    cls = "lr-meter" + (" lr-meter--wide" if wide else "") + (" is-off" if off else "")
    if off:
        return f'<div class="{cls}"><i class="lr-meter__clip"></i><i class="lr-meter__ch"></i><i class="lr-meter__ch"></i></div>'
    l, p = mpos(lvl), mpos(peak)
    l2, p2 = mpos(lvl - 1.6), mpos(peak - 1.1)
    return (f'<div class="{cls}"><i class="lr-meter__clip{" is-on" if clip else ""}"></i>'
            f'<i class="lr-meter__ch" style="--lvl:{l};--peak:{p}"></i><i class="lr-meter__ch" style="--lvl:{l2};--peak:{p2}"></i></div>')


def strip(name, sub, idc, db, lvl=-18, peak=-12, *, short=None, inp="In 1", fx=(), sends=None, pan=.5, pantxt="C",
          mute="", solo="", clip=False, standby=False, sel=False, me=False, mode="main", narrow=False, typing=False,
          focus=False, collapsed=False):
    """mode: main (Main mix), mix (a player's mix)."""
    cls = ["lr-strip"]
    if narrow: cls.append("lr-strip--narrow")
    if sel: cls.append("is-selected")
    if mute in ("is-on", "is-implied"): cls.append("is-muted")
    if standby: cls.append("mx-standby")
    if me: cls.append("mx-me")
    h = [f'<div class="{" ".join(cls)}" style="--lr-id:{ID[idc]}">']
    off = standby
    if not narrow:
        if not collapsed:
            h.append(f'<div class="lr-strip__sect"><div class="lr-strip__sect-title">Input</div><span class="lr-select lr-select--s">{inp}</span></div>')
            h.append('<div class="lr-strip__sect"><div class="lr-strip__sect-title">Effects</div>')
            for f in fx:
                byp = f.startswith("~")
                h.append(f'<div class="lr-slot{" is-bypassed" if byp else ""}">{f.lstrip("~")}</div>')
            h.append('<div class="lr-slot is-empty">+</div>')
            for _ in range(max(0, 1 - len(fx))):
                h.append('<div class="lr-slot is-empty" style="visibility:hidden">+</div>')
            h.append('</div>')
            if mode == "main": h.append('<div class="lr-strip__sect"><div class="lr-strip__sect-title">Sends</div>')
            for (pn, pid), sv in (zip(PLAYERS, sends or (None, None, None)) if mode == "main" else ()):
                if sv is None:
                    h.append(f'<div class="lr-slot lr-slot--send mx-send" style="--pos:0;--lr-id:{ID[pid]}"><span>{pn}</span><span class="lr-t3">off</span></div>')
                else:
                    h.append(f'<div class="lr-slot lr-slot--send mx-send" style="--pos:{fpos(sv)};--lr-id:{ID[pid]}"><span>{pn}</span><span class="lr-t3">{dbt(sv).replace(".0","")}</span></div>')
            if mode == "main": h.append('</div>')
        else:
            n = len(fx)
            h.append(f'<div class="lr-strip__sect"><div class="lr-strip__sect-title"><span class="lr-chev mx-chev"></span>Input<span class="mx-r">{inp}</span></div></div>')
            h.append(f'<div class="lr-strip__sect"><div class="lr-strip__sect-title"><span class="lr-chev mx-chev"></span>Effects<span class="mx-r">{n}</span></div></div>')
            if mode == "main":
                h.append('<div class="lr-strip__sect"><div class="lr-strip__sect-title"><span class="lr-chev mx-chev"></span>Sends<span class="mx-r">3</span></div></div>')
        h.append(f'<div class="lr-strip__sect"><div class="lr-strip__sect-title">Pan<span class="mx-r">{pantxt}</span></div><div class="lr-pan" style="--pos:{pan}"></div></div>')
    else:
        if inp:
            h.append(f'<div class="lr-strip__sect mx-nsect"><span class="lr-slot mx-nslot">{inp}</span>' + "".join(f'<span class="lr-slot mx-nslot">{f}</span>' for f in fx) + ('' if fx else '<span class="lr-slot is-empty mx-nslot">+</span>') + '</div>')
        if sends:
            h.append('<div class="lr-strip__sect mx-nsect">' + "".join(
                f'<div class="lr-slot lr-slot--send mx-send" style="--pos:{fpos(sv) if sv is not None else 0};--lr-id:{ID[pid]}"><span></span><span class="lr-t3">{dbt(sv).replace(".0","") if sv is not None else "off"}</span></div>'
                for pid, sv in sends) + '</div>')
    if narrow:
        h.append('<div class="mx-slack"></div>')
    else:
        h.insert(len(h) - 1, '<div class="mx-slack"></div>')   # slack sits above Pan
    dis = " is-disabled" if standby else ""
    h.append(f'<div class="lr-strip__btns"><span class="lr-lb lr-lb--mute {mute}{dis}">M</span><span class="lr-lb lr-lb--solo {solo}{dis}">S</span></div>')
    fcls = "lr-fader" + (" lr-fader--narrow" if narrow else "") + (" is-focused" if focus else "") + (" is-disabled" if standby else "")
    h.append('<div class="lr-levels">')
    if narrow:
        h.append(f'<div class="{fcls}" style="--pos:{fpos(db)}"><i class="lr-fader__cap"></i></div>{meter(lvl, peak, clip, off)}{TICKS}')
    else:
        h.append(f'{FSCALE}<div class="{fcls}" style="--pos:{fpos(db)}"><i class="lr-fader__cap"></i></div>{meter(lvl, peak, clip, off)}{MSCALE}')
    h.append('</div>')
    pk = "" if off else (("+0.4" if clip else dbt(peak)))
    if narrow:
        h.append(f'<div class="lr-strip__read"><span class="lr-field lr-field--s">{dbt(db)}</span></div>')
    elif typing:
        h.append(f'<div class="lr-strip__read"><span class="lr-field lr-field--s is-editing"><span class="lr-field__sel">{dbt(db)}</span></span><span class="lr-field lr-field--s lr-field--readout">{pk}</span></div>')
    else:
        h.append(f'<div class="lr-strip__read"><span class="lr-field lr-field--s">{dbt(db, True)}</span><span class="lr-field lr-field--s lr-field--readout{" is-clipped" if clip else ""}">{pk}</span></div>')
    nm = (short or name) if narrow else name
    metag = '<span class="mx-metag">me</span>' if me and not narrow else ""
    h.append(f'<div class="lr-plate"><div class="lr-plate__name">{nm}</div><div class="lr-plate__sub">{sub}{metag}</div></div></div>')
    return "".join(h)


def mixstrip(name, sub, db, lvl, peak, *, out="Outputs 1-2", idc="mix", player=False, mono=False, click=None, sel=False,
             off=False, clip=False):
    h = [f'<div class="lr-strip lr-strip--master{" is-selected" if sel else ""}{" mx-mixstrip" if player else ""}" style="--lr-id:{ID[idc]}">']
    h.append(f'<div class="lr-strip__sect"><div class="lr-strip__sect-title">Output</div><span class="lr-select lr-select--s">{out}</span>'
             f'<span class="lr-btngroup mx-smgroup"><span class="lr-btn{"" if mono else " is-on"}">Stereo</span><span class="lr-btn{" is-on" if mono else ""}">Mono</span></span></div>')
    if click is not None:
        h.append(f'<div class="lr-strip__sect"><span class="lr-check mx-check{" is-on" if click else ""}">Click</span></div>')
    h.append('<div class="mx-slack"></div><div class="lr-strip__btns"><span class="lr-lb lr-lb--mute">M</span><span class="lr-lb lr-lb--solo is-disabled">S</span></div>')
    h.append(f'<div class="lr-levels">{FSCALE}<div class="lr-fader" style="--pos:{fpos(db)}"><i class="lr-fader__cap"></i></div>{meter(lvl, peak, clip, off, wide=True)}{MSCALE}</div>')
    h.append(f'<div class="lr-strip__read"><span class="lr-field lr-field--s">{dbt(db, True)}</span><span class="lr-field lr-field--s lr-field--readout">{"" if off else dbt(peak)}</span></div>')
    h.append(f'<div class="lr-plate"><div class="lr-plate__name">{name}</div><div class="lr-plate__sub">{sub}</div></div></div>')
    return "".join(h)


def outstrip(db=-3.0, lvl=-9, peak=-4, lim=True, off=False):
    h = ['<div class="lr-strip lr-strip--master mx-out" style="--lr-id:#e8e8e8">']
    h.append(f'<div class="lr-strip__sect"><div class="lr-strip__sect-title">Limiter</div><div class="lr-slot">Limiter<span class="lr-grow"></span><span class="lr-led lr-led--limit{" is-on" if lim else ""}">Lim</span></div></div>')
    h.append('<div class="lr-strip__sect"><div class="lr-strip__sect-title">To interface</div><span class="lr-field lr-field--s mx-ro">UMC1820</span></div>')
    h.append('<div class="mx-slack"></div><div class="lr-strip__btns" style="grid-template-columns:var(--lr-h-s)"><span class="lr-lb lr-lb--mute">M</span></div>')
    h.append(f'<div class="lr-levels">{FSCALE}<div class="lr-fader" style="--pos:{fpos(db)}"><i class="lr-fader__cap"></i></div>{meter(lvl, peak, False, off, wide=True)}{MSCALE}</div>')
    h.append(f'<div class="lr-strip__read"><span class="lr-field lr-field--s">{dbt(db, True)}</span><span class="lr-field lr-field--s lr-field--readout">{"" if off else dbt(peak)}</span></div>')
    h.append('<div class="lr-plate"><div class="lr-plate__name">Output master</div><div class="lr-plate__sub">Everything out</div></div></div>')
    return "".join(h)


PHONE = '<svg width="11" height="11" viewBox="0 0 16 16"><use href="#i-phone"/></svg>'


def group(name, idc, strips, *, phone=None, note="", collapsed=False, narrow=False):
    ph = ""
    if phone == "on": ph = f'<span class="mx-phone is-on" title="Phone connected">{PHONE}</span>'
    elif phone == "off": ph = f'<span class="mx-phone">{PHONE}</span>'
    elif phone == "busy": ph = f'<span class="mx-phone is-on is-busy">{PHONE}</span>'
    chev = '<span class="lr-chev"></span>' if collapsed else '<span class="lr-chev lr-chev--open"></span>'
    nt = f'<span class="mx-group__note">{note}</span>' if note else ""
    return (f'<div class="mx-group" style="--lr-id:{ID[idc]}"><div class="mx-group__head">{chev}<span class="mx-group__name">{name}</span>{ph}{nt}</div>'
            f'<div class="mx-group__strips">{"".join(strips)}</div></div>')


def collapsed_strip(count, idc, lvl, peak):
    return (f'<div class="lr-strip lr-strip--narrow mx-sum" style="--lr-id:{ID[idc]}">'
            '<div class="mx-slack"></div><div class="lr-strip__btns"><span class="lr-lb lr-lb--mute">M</span><span class="lr-lb lr-lb--solo">S</span></div>'
            f'<div class="lr-levels">{meter(lvl, peak, wide=True)}{TICKS}</div>'
            f'<div class="lr-strip__read"><span class="lr-field lr-field--s lr-field--readout">{dbt(peak)}</span></div>'
            f'<div class="lr-plate"><div class="lr-plate__name">{count} ch</div></div></div>')


def pinned(mix_html, out_html, mixlabel="Mix"):
    return ('<div class="mx-pinned">'
            f'<div class="mx-group mx-group--pin"><div class="mx-group__head mx-group__head--plain">{mixlabel}</div><div class="mx-group__strips">{mix_html}</div></div>'
            f'<div class="mx-group mx-group--pin"><div class="mx-group__head mx-group__head--plain">Output</div><div class="mx-group__strips">{out_html}</div></div></div>')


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
<div class="lr-tabs"><div class="lr-tab">Stage</div><div class="lr-tab is-current">Mixer</div><div class="lr-tab">Studio</div></div>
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


def mixbtn(name, idc, on=False, phone=None, key=""):
    ph = ""
    if phone: ph = f'<span class="mx-phone{" is-on" if phone in ("on", "busy") else ""}{" is-busy" if phone == "busy" else ""}">{PHONE}</span>'
    return f'<span class="lr-btn mx-mixbtn{" is-on" if on else ""}" style="--lr-id:{ID[idc]}"><i class="mx-mixbtn__id"></i>{name}{ph}</span>'


def toolbar(sel=0, *, view="strips", width="wide", insp=False, moreme=None, out="Outputs 1-2", click=None, players=True,
            phones=("on", "on", "on"), extra=()):
    names = [("Main mix", "mix", None)]
    if players:
        names += [(p, c, ph) for (p, c), ph in zip(PLAYERS, phones)]
    names += list(extra)
    btns = "".join(mixbtn(n, c, i == sel, ph) for i, (n, c, ph) in enumerate(names))
    is_player = sel > 0
    mm_dis = "" if is_player else " is-disabled"
    mmv = moreme if moreme is not None else 0.0
    mm = (f'<span class="lr-bar__label{" lr-off" if not is_player else ""}">More me</span>'
          f'<div class="lr-fader lr-fader--h mx-moreme{mm_dis}" style="--pos:{0.5 + mmv / 24}"><i class="mx-moreme__zero"></i><i class="lr-fader__cap"></i></div>'
          f'<span class="lr-field lr-field--num{mm_dis}" style="width:62px">{dbt(mmv) if is_player else "&ndash;"}<span class="lr-field__unit">dB</span></span>')
    copy = f'<span class="lr-select{" mx-dis" if not is_player else ""}" style="width:118px">Copy mix from</span>'
    clk = ""
    if click is not None:
        clk = f'<span class="lr-btn lr-btn--icon{" is-on" if click else ""}" title="Click in this mix"><svg width="14" height="14"><use href="#i-click"/></svg></span>'
    else:
        clk = '<span class="lr-btn lr-btn--icon is-disabled"><svg width="14" height="14"><use href="#i-click"/></svg></span>'
    return f'''<div class="lr-bar"><span class="lr-bar__label">Mix</span><span class="lr-btngroup">{btns}</span>
<span class="lr-sep"></span>{mm}<span class="lr-sep"></span>{copy}
<span class="lr-sep"></span><span class="lr-bar__label">Output</span><span class="lr-select" style="width:112px">{out}</span>{clk}
<span class="lr-grow"></span>
<span class="lr-btngroup"><span class="lr-btn{" is-on" if view == "strips" else ""}"><svg width="14" height="14"><use href="#i-strips"/></svg>Strips</span><span class="lr-btn{" is-on" if view == "grid" else ""}"><svg width="14" height="14"><use href="#i-grid"/></svg>Send overview</span></span>
<span class="lr-sep"></span>
<span class="lr-btngroup"><span class="lr-btn{" is-on" if width == "wide" else ""}{" is-disabled" if view == "grid" else ""}">Wide</span><span class="lr-btn{" is-on" if width == "narrow" else ""}{" is-disabled" if view == "grid" else ""}">Narrow</span></span>
<span class="lr-sep"></span>
<span class="lr-btn lr-btn--icon{" is-on" if insp else ""}"><svg width="14" height="14"><use href="#i-insp"/></svg></span></div>'''


def helpline(name, text, acts=(), right="All changes saved", msg=""):
    a = "".join(f'<span class="lr-help__act">{k}<span>{v}</span></span>' for k, v in acts)
    m = f'<span>{msg}</span>' if msg else ""
    return (f'<div class="lr-help"><span class="lr-help__name">{name}</span><span>{text}</span>{a}'
            f'<span class="lr-help__right">{m}<span>{right}</span><span class="lr-key">?</span></span></div>')


def K(k):
    return f'<span class="lr-key">{k}</span>'


def screen(caption, tb, body, hl, **sh):
    return f'''<div class="mk-cap2">{caption}</div>
<div class="mk-screen">{MACBAR}<div class="mk-window">{shell(**sh)}{tb}<div class="mx-body">{body}</div>{hl}</div></div>'''


def mixhead(player=None, idc="mix", text="", right=""):
    if player:
        return (f'<div class="mx-mixhead is-player" style="--mix-id:{ID[idc]}"><span class="mx-mixhead__tag">Editing</span><span class="mx-mixhead__name">{player}&rsquo;s mix</span>'
                f'<span>{text}</span><span class="lr-grow"></span>{right}</div>')
    return f'<div class="mx-mixhead"><span class="mx-mixhead__name">Main mix</span><span>{text}</span><span class="lr-grow"></span>{right}</div>'


# ------------------------------------------------------------------ (a) Main mix
def main_strips(sel=None, collapsed=False):
    kw = dict(mode="main", collapsed=collapsed)
    y = [strip("Vocals", "Yash", "v", -4.0, -14, -8.2, inp="In 1", fx=["Mantra"], sends=(0.0, -9.0, -12.0), sel=sel == "voc", **kw),
         strip("Electric", "Yash", "g", -14.0, -11, -6.1, inp="In 2", fx=["Tone King"], sends=(-3.0, -12.0, -9.0), pan=.36, pantxt="L28", sel=sel == "el", typing=False, focus=sel == "el", **kw),
         strip("Acoustic", "Yash &middot; standby", "g", 0.0, inp="In 2", fx=[], sends=(0.0, -12.0, -12.0), standby=True, **kw)]
    j = [strip("Bass", "John", "b", -8.0, -13, -7.4, inp="In 3", fx=["Darkglass"], sends=(-9.0, 0.0, -4.0), **kw),
         strip("Electric", "John &middot; standby", "g", 0.0, inp="In 3", fx=["Nolly"], sends=(-12.0, 0.0, -12.0), pan=.64, pantxt="R28", standby=True, **kw)]
    m = [strip("Drums", "Mason", "d", -10.0, -5, -0.2, inp="EFNOTE", fx=["Superior"], sends=(-6.0, -6.0, -3.0), clip=True, **kw),
         strip("Vocal mic", "Mason", "v", -6.0, -40, -31, inp="In 5", fx=["~Mantra"], sends=(-12.0, -12.0, None), mute="is-on", **kw)]
    r = [strip("Song", "Playback", "o", 0.0, inp="Song", fx=[], sends=(0.0, 0.0, 0.0), standby=False, lvl=-60, peak=-60, **kw),
         strip("Click", "Players only", "o", -9.0, -22, -15, inp="120 bpm", fx=[], sends=(-9.0, -12.0, -6.0), mute="is-implied", **kw)]
    return y, j, m, r


y, j, m, r = main_strips()
body_a = ('<div class="mx-main">' + mixhead(text="What the room hears and what is recorded &middot; 9 channels &middot; 1 muted, 2 on standby",
                                           right='<span class="lr-t3">Phones:</span><span class="mx-phone is-on">' + PHONE + '</span>Yash<span class="mx-phone is-on is-busy">' + PHONE + '</span>John (adjusting)<span class="mx-phone is-on">' + PHONE + '</span>Mason')
          + '<div class="mx-surface"><div class="mx-groups">'
          + group("Yash", "g", y, phone="on") + group("John", "b", j, phone="busy") + group("Mason", "d", m, phone="on") + group("Room", "o", r)
          + '<div class="mx-fill"></div></div>'
          + pinned(mixstrip("Main mix", "Outputs 1-2", 0.0, -8, -4.2), outstrip()) + '</div></div>')
help_a = helpline("Drums &middot; clip light", "This channel went over 0 dB. The light stays on until you click it.",
                  [("Click", "clear"), (K("&#8997;") + "Click", "clear all")], msg='<i class="lr-dot lr-dot--warn" style="display:inline-block;margin-right:5px"></i>Drums clipped at 20:13')
A = screen("(a) Main mix selected. The band is playing: meters live, Drums has a latched clip light, Mason&rsquo;s vocal mic is muted, two guitars are on standby.",
           toolbar(0, out="Outputs 1-2"), body_a, help_a)

# ------------------------------------------------------------------ (b) Yash's mix
def mix_strips(narrow=False):
    kw = dict(mode="mix", narrow=narrow)
    y = [strip("Vocals", "Yash", "v", 3.0, -14, -8.2, short="Vox", inp="In 1", fx=["Mantra"], me=True, **kw),
         strip("Electric", "Yash", "g", 0.0, -11, -6.1, short="E-gtr", inp="In 2", fx=["Tone King"], me=True, pan=.4, pantxt="L20", **kw),
         strip("Acoustic", "Standby", "g", 3.0, short="Ac-gtr", inp="In 2", fx=[], me=True, standby=True, **kw)]
    j = [strip("Bass", "John", "b", -9.0, -13, -7.4, inp="In 3", fx=["Darkglass"], **kw),
         strip("Electric", "John &middot; standby", "g", -12.0, short="E-gtr", inp="In 3", fx=["Nolly"], pan=.7, pantxt="R40", standby=True, **kw)]
    m = [strip("Drums", "Mason", "d", -6.0, -5, -0.2, inp="EFNOTE", fx=["Superior"], clip=True, solo="", **kw),
         strip("Vocal mic", "Mason &middot; muted", "v", -12.0, -40, -31, short="Vox", inp="In 5", fx=["Mantra"], mute="is-implied", **kw)]
    r = [strip("Song", "Playback", "o", 0.0, inp="Song", fx=[], lvl=-60, peak=-60, **kw),
         strip("Click", "120 bpm", "o", -9.0, -22, -15, inp="120 bpm", fx=[], **kw)]
    return y, j, m, r


def insp_mix():
    return '''<div class="lr-panel is-focused mx-insp"><div class="lr-panel__head">Inspector<span class="lr-key">I</span></div>
<div class="mx-insp__title" style="--lr-id:var(--lr-id-guitar)"><div class="lr-plate__name">Yash&rsquo;s mix</div><div class="lr-plate__sub">Headphone mix &middot; 9 channels</div></div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Output</div>
<div class="lr-row"><label>Plays from</label><span class="lr-select lr-grow">Outputs 3-4</span></div>
<div class="lr-row"><label>Width</label><span class="lr-btngroup"><span class="lr-btn is-on">Stereo</span><span class="lr-btn">Mono</span></span></div>
<div class="mx-routes">
<div class="mx-route"><span class="lr-num">1-2</span><i style="--lr-id:#bdbdbd"></i><span>Main mix</span><span class="lr-t3">Speakers</span></div>
<div class="mx-route is-this"><span class="lr-num">3-4</span><i style="--lr-id:var(--lr-id-guitar)"></i><span>Yash&rsquo;s mix</span><span class="lr-t3">Stereo</span></div>
<div class="mx-route"><span class="lr-num">5-6</span><i style="--lr-id:var(--lr-id-bass)"></i><span>John&rsquo;s mix</span><span class="lr-t3">Stereo</span></div>
<div class="mx-route"><span class="lr-num">7</span><i style="--lr-id:var(--lr-id-drums)"></i><span>Mason&rsquo;s mix</span><span class="lr-t3">Mono</span></div>
<div class="mx-route is-free"><span class="lr-num">8</span><i></i><span>Free</span><span></span></div>
<div class="mx-route is-free"><span class="lr-num">9-10</span><i></i><span>Free</span><span></span></div>
</div></div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Level</div>
<div class="lr-row"><label>Mix level</label><div class="lr-fader lr-fader--h lr-grow" style="--pos:.75"><i class="lr-fader__cap"></i></div><span class="lr-field lr-field--num" style="width:62px">&#8722;6.0<span class="lr-field__unit">dB</span></span></div>
<div class="lr-row"><label>More me</label><div class="lr-fader lr-fader--h lr-grow mx-moreme" style="--pos:.625"><i class="mx-moreme__zero"></i><i class="lr-fader__cap"></i></div><span class="lr-field lr-field--num" style="width:62px">+3.0<span class="lr-field__unit">dB</span></span></div>
<div class="lr-row"><label>&ldquo;Me&rdquo; channels</label><span class="lr-t1">Vocals, Electric, Acoustic</span></div>
<div class="lr-row"><label>Click</label><span class="lr-check is-on">Click in this mix</span></div>
</div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Phone</div>
<div class="lr-row"><label>Yash&rsquo;s phone</label><i class="lr-dot lr-dot--ok"></i><span class="lr-t1">Connected</span></div>
<div class="lr-row"><label>Last change</label><span class="lr-t1">More me, 20:12</span></div>
</div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Start again from</div>
<div class="lr-row"><span class="lr-select lr-grow">Copy mix from</span></div>
<div class="lr-row"><span class="lr-btn">Reset to Main mix</span><span class="lr-btn">Clear &ldquo;more me&rdquo;</span></div>
</div></div>'''


y, j, m, r = mix_strips()
body_b = ('<div class="mx-main">' + mixhead("Yash", "g", "What Yash hears in his headphones. Nobody else&rsquo;s mix changes &middot; Outputs 3-4, stereo &middot; More me +3.0 dB",
                                            right='<span class="mx-phone is-on">' + PHONE + '</span>Yash&rsquo;s phone connected<span class="lr-btn mx-back">Back to Main mix' + K("0") + '</span>')
          + '<div class="mx-surface is-player" style="--mix-id:var(--lr-id-guitar)"><div class="mx-groups">'
          + group("Yash", "g", y, phone="on", note="me") + group("John", "b", j, phone="on") + group("Mason", "d", m, phone="on") + group("Room", "o", r)
          + '<div class="mx-fill"></div></div>'
          + pinned(mixstrip("Yash&rsquo;s mix", "Outputs 3-4", -6.0, -10, -5.5, out="Outputs 3-4", idc="g", player=True, click=True, sel=True), outstrip(), "Yash&rsquo;s mix")
          + '</div></div>' + insp_mix())
help_b = helpline("More me", "Raises Yash&rsquo;s own channels against everyone else in this mix only.",
                  [("Drag", "change"), (K("&#8679;") + "Drag", "fine"), ("Double-click", "0 dB"), ("Click the number", "type a value")])
B = screen("(b) Yash&rsquo;s mix selected. The header band, the 3 px line and the fader wells take Yash&rsquo;s colour; his own channels are marked &ldquo;me&rdquo;; &ldquo;More me&rdquo; is live; the mix strip and the inspector show which interface outputs feed whose headphones.",
           toolbar(1, moreme=3.0, out="Outputs 3-4", click=True, insp=True), body_b, help_b)


# ------------------------------------------------------------------ (c) Send overview
def cell(db, me=False, off=False, dim=False, sel=False, idc=None):
    cls = "mx-cell" + (" is-me" if me else "") + (" is-dim" if dim else "") + (" is-sel" if sel else "")
    st = f' style="--lr-id:{ID[idc]}"' if idc else ""
    if off or db is None:
        return f'<div class="{cls}"{st}><div class="lr-slot lr-slot--send" style="--pos:0"><span></span><span class="lr-t3">off</span></div></div>'
    tag = '<span class="mx-metag">me</span>' if me else "<span></span>"
    return f'<div class="{cls}"{st}><div class="lr-slot lr-slot--send" style="--pos:{fpos(db)}">{tag}<span>{dbt(db)}</span></div></div>'


def grow(name, sub, idc, lvl, vals, *, mute="", standby=False, me=None, sel=None, clip=False):
    dim = bool(mute) or standby
    mt = (f'<div class="lr-meter lr-meter--h{" is-off" if standby else ""}"><i class="lr-meter__clip{" is-on" if clip else ""}"></i>'
          f'<i class="lr-meter__ch" style="--lvl:{mpos(lvl)};--peak:{mpos(lvl+6)}"></i><i class="lr-meter__ch" style="--lvl:{mpos(lvl-2)};--peak:{mpos(lvl+5)}"></i></div>')
    h = [f'<div class="mx-rowhead{" is-dim" if dim else ""}" style="--lr-id:{ID[idc]}"><span class="mx-rowhead__name">{name}</span><span class="mx-rowhead__sub">{sub}</span>'
         f'<span class="lr-lb lr-lb--mute {mute}">M</span><span class="mx-rowhead__meter">{mt}</span></div>']
    pid = [None, "g", "b", "d"]
    for i, v in enumerate(vals):
        h.append(cell(v, me=(me == i), dim=dim, sel=(sel == i), idc=pid[i]))
    return "".join(h)


def ghead(name, idc, phone=None):
    ph = f'<span class="mx-phone{" is-on" if phone else ""}">{PHONE}</span>' if phone is not None else ""
    return f'<div class="mx-ghead" style="--lr-id:{ID[idc]}"><span class="lr-chev lr-chev--open"></span>{name}{ph}</div>'


def colhead(name, sub, idc, phone=None, warn=""):
    ph = f'<span class="mx-phone{" is-on" if phone else ""}">{PHONE}</span>' if phone is not None else ""
    w = f'<span class="mx-warn"><i class="lr-dot lr-dot--warn"></i>{warn}</span>' if warn else f'<span class="lr-t3">{sub}</span>'
    return f'<div class="mx-colhead" style="--lr-id:{ID[idc]}"><div class="mx-colhead__name">{name}{ph}</div><div class="mx-colhead__sub">{w}</div></div>'


def frow(label, cells):
    return f'<div class="mx-rowhead mx-rowhead--foot"><span class="mx-rowhead__name">{label}</span></div>' + "".join(f'<div class="mx-cell mx-cell--foot">{c}</div>' for c in cells)


def hf(db, w=None):
    return (f'<div class="lr-fader lr-fader--h lr-grow" style="--pos:{fpos(db)}"><i class="lr-fader__cap"></i></div>'
            f'<span class="lr-field lr-field--s lr-field--num" style="width:48px">{dbt(db)}</span>')


grid = ['<div class="mx-grid">',
        '<div class="mx-colhead mx-colhead--corner"><div class="mx-colhead__name">Channel</div><div class="mx-colhead__sub lr-t3">Level of each channel in each mix</div></div>',
        colhead("Main mix", "Outputs 1-2 &middot; stereo", "mix"),
        colhead("Yash&rsquo;s mix", "Outputs 3-4 &middot; stereo", "g", phone=True),
        colhead("John&rsquo;s mix", "", "b", phone=True, warn="Off: no output chosen"),
        colhead("Mason&rsquo;s mix", "Output 7 &middot; mono", "d", phone=True),
        ghead("Yash", "g"),
        grow("Vocals", "Mantra", "v", -14, (-4.0, 3.0, -9.0, -12.0), me=1),
        grow("Electric", "Tone King", "g", -11, (-14.0, 0.0, -12.0, -9.0), me=1, sel=3),
        grow("Acoustic", "Standby", "g", -60, (0.0, 3.0, -12.0, -12.0), me=1, standby=True),
        ghead("John", "b"),
        grow("Bass", "Darkglass", "b", -13, (-8.0, -9.0, 0.0, -4.0), me=2),
        grow("Electric", "Standby", "g", -60, (0.0, -12.0, 0.0, -12.0), me=2, standby=True),
        ghead("Mason", "d"),
        grow("Drums", "Superior Drummer 3", "d", -5, (-10.0, -6.0, -6.0, -3.0), me=3, clip=True),
        grow("Vocal mic", "Muted for everyone", "v", -40, (-6.0, -12.0, -12.0, None), me=3, mute="is-on"),
        ghead("Room", "o"),
        grow("Song", "Quiet 8856", "o", -60, (0.0, 0.0, 0.0, 0.0)),
        grow("Click", "120 bpm", "o", -22, (None, -9.0, -12.0, -6.0)),
        '<div class="mx-ghead mx-ghead--foot">The mix itself</div>',
        frow("More me", ['<span class="lr-t3">Not for the Main mix</span>', hf(3.0).replace(f"--pos:{fpos(3.0)}", "--pos:.625"), hf(0.0).replace(f"--pos:{fpos(0.0)}", "--pos:.5"), hf(6.0).replace(f"--pos:{fpos(6.0)}", "--pos:.75")]),
        frow("Mix level", [hf(0.0), hf(-6.0), hf(0.0), hf(-3.0)]),
        frow("Click in this mix", ['<span class="lr-t3">Not for the Main mix</span>', '<span class="lr-check is-on">On</span>', '<span class="lr-check is-on">On</span>', '<span class="lr-check is-on">On</span>']),
        frow("Output", ['<span class="lr-select lr-select--s lr-grow">Outputs 1-2</span><span class="lr-btngroup mx-smgroup2"><span class="lr-btn is-on">Stereo</span><span class="lr-btn">Mono</span></span>',
                        '<span class="lr-select lr-select--s lr-grow">Outputs 3-4</span><span class="lr-btngroup mx-smgroup2"><span class="lr-btn is-on">Stereo</span><span class="lr-btn">Mono</span></span>',
                        '<span class="lr-select lr-select--s lr-grow mx-warnsel">Off</span><span class="lr-btngroup mx-smgroup2"><span class="lr-btn is-disabled">Stereo</span><span class="lr-btn is-disabled">Mono</span></span>',
                        '<span class="lr-select lr-select--s lr-grow">Output 7</span><span class="lr-btngroup mx-smgroup2"><span class="lr-btn">Stereo</span><span class="lr-btn is-on">Mono</span></span>']),
        '</div>']
body_c = ('<div class="mx-main"><div class="mx-mixhead"><span class="mx-mixhead__name">Send overview</span><span>Every channel in every mix. Rows are channels, columns are mixes. Double-click a column name to open that mix as faders.</span><span class="lr-grow"></span>'
          '<span class="mx-warn"><i class="lr-dot lr-dot--warn"></i>John&rsquo;s mix is off: choose its output to hear it</span></div>'
          '<div class="mx-surface"><div class="mx-gridwrap">' + "".join(grid) + '</div>'
          + '<div class="mx-pinned"><div class="mx-group mx-group--pin"><div class="mx-group__head mx-group__head--plain">Output</div><div class="mx-group__strips">' + outstrip() + '</div></div></div>'
          + '</div></div>')
help_c = helpline("Electric in Mason&rsquo;s mix", "How loud Yash&rsquo;s electric guitar is in Mason&rsquo;s headphones.",
                  [("Drag sideways", "change"), (K("&#8679;") + "Drag", "fine"), ("Double-click", "0 dB"), ("Type", "a value"), (K("&#8592;&#8593;&#8595;&#8594;"), "move"), (K("G"), "back to strips")])
C = screen("(c) Send overview (G): the whole matrix for the person at the Mac. One cell is selected; John&rsquo;s mix shows the &ldquo;off&rdquo; warning; each player&rsquo;s own channels are marked &ldquo;me&rdquo;.",
           toolbar(0, view="grid", out="Outputs 1-2"), body_c, help_c)


# ------------------------------------------------------------------ (d) narrow, many channels
P5 = ["g", "b", "d", "k", "o"]


def ns(name, idc, db, lvl, peak, inp=None, fx=(), sends=None, **kw):
    return strip(name, "", idc, db, lvl, peak, narrow=True, inp=inp, fx=fx, sends=list(zip(P5, sends)) if sends else None, **kw)


gy = [ns("Vox", "v", -4.0, -14, -8, "In 1", ["Mantra"], (0, -9, -12, -6, -9)), ns("E-gtr", "g", -14.0, -11, -6, "In 2", ["ToneK"], (-3, -12, -9, -12, -12)), ns("Ac-gtr", "g", 0.0, 0, 0, "In 2", [], (0, -12, -12, -12, -12), standby=True)]
gm = [ns("Drums", "d", -10.0, -5, -0.2, "MIDI", ["SD3"], (-6, -6, -3, -9, -6), clip=True), ns("Kick", "d", 0.0, -8, -3), ns("Snare", "d", -2.0, -10, -4, sel=True), ns("Hi-hat", "d", -6.0, -20, -12),
      ns("Tom 1", "d", 0.0, -30, -14), ns("Tom 2", "d", 0.0, -34, -15), ns("Floor", "d", 1.5, -36, -13), ns("Ride", "d", -4.0, -24, -16),
      ns("Crash", "d", -3.0, -28, -9), ns("Vox", "v", -6.0, -40, -31, "In 5", ["Mantra"], (-12, -12, None, -12, -12), mute="is-on")]
ga = [ns("Keys", "k", -8.0, -16, -10, "MIDI", ["Keys"], (-9, -9, -12, 0, -9)), ns("Synth", "k", -12.0, -22, -15, "In 6", [], (-12, -12, -12, -3, -12)), ns("Vox", "v", -5.0, -19, -12, "In 7", ["Mantra"], (-6, -9, -12, 3, -9))]
gl = [ns("Sax", "o", -7.0, -15, -9, "In 8", [], (-9, -12, -12, -9, 0)), ns("Perc", "o", -11.0, -26, -14, "In 9", [], (-12, -12, -9, -12, 0))]
gr = [ns("Song", "o", 0.0, -60, -60, "Song", [], (0, 0, 0, 0, 0)), ns("Click", "o", -9.0, -22, -15, "120", [], (-9, -12, -6, -9, -12), mute="is-implied")]
body_d = ('<div class="mx-main">' + mixhead(text="What the room hears and what is recorded &middot; 22 channels &middot; John&rsquo;s group is collapsed &middot; kit pieces shown for Drums",
                                           right='<span class="mx-warn"><i class="lr-dot lr-dot--warn"></i>Ana&rsquo;s and Leo&rsquo;s mixes share Outputs 7-8</span>')
          + '<div class="mx-surface"><div class="mx-groups">'
          + group("Yash", "g", gy, phone="on", narrow=True)
          + group("John", "b", [collapsed_strip(2, "b", -13, -7.4)], collapsed=True)
          + group("Mason", "d", gm, phone="on", note="Drums + 8 kit pieces + mic")
          + group("Ana", "k", ga, phone="on") + group("Leo", "o", gl, phone="off") + group("Room", "o", gr)
          + '<div class="mx-fill"></div></div>'
          + pinned(mixstrip("Main mix", "Outputs 1-2", 0.0, -8, -4.2), outstrip()) + '</div></div>')
help_d = helpline("Snare (kit piece)", "Level of the snare inside Superior Drummer&rsquo;s own mix. Applied when you let go.",
                  [("Drag", "change"), ("Double-click", "0 dB"), (K("M") + K("S"), "mute / solo the selected channel")])
D = screen("(d) Narrow strips (44 px), 22 channels in a five-player band: John&rsquo;s group collapsed to one summary strip, the drum kit opened into its pieces, short names on the plates.",
           toolbar(0, width="narrow", out="Outputs 1-2", phones=("on", "on", "on"), extra=[("Ana", "k", "on"), ("Leo", "o", "off")]), body_d, help_d, phones="4")


# ------------------------------------------------------------------ (e) inspector for a channel
def insp_channel():
    def row(name, idc, db, me=False, cur=False, off=False):
        return (f'<div class="lr-strip lr-strip--row{" mx-cur" if cur else ""}" style="--lr-id:{ID[idc]}"><div class="lr-plate"><span class="lr-plate__name">{name}</span>'
                f'{"<span class=mx-metag>me</span>" if me else ""}</div>'
                f'<div class="lr-fader lr-fader--h" style="--pos:{fpos(db)}"><i class="lr-fader__cap"></i></div><span class="lr-field lr-field--s lr-field--num" style="width:46px">{dbt(db)}</span></div>')
    return f'''<div class="lr-panel is-focused mx-insp"><div class="lr-panel__head">Inspector<span class="lr-key">I</span></div>
<div class="mx-insp__title" style="--lr-id:var(--lr-id-guitar)"><div class="lr-plate__name">Electric</div><div class="lr-plate__sub">Yash &middot; electric guitar &middot; live</div></div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Channel</div>
<div class="lr-row"><label>Name</label><span class="lr-field lr-grow">Electric</span></div>
<div class="lr-row"><label>Short name</label><span class="lr-field" style="width:70px">E-gtr</span></div>
<div class="lr-row"><label>State</label><span class="lr-btngroup"><span class="lr-btn is-on">Live</span><span class="lr-btn">Standby</span></span></div>
</div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Input</div>
<div class="lr-row"><label>From</label><span class="lr-select lr-grow">In 2 &middot; UMC1820</span></div>
<div class="lr-row"><label>Signal</label><div class="lr-grow" style="padding-right:8px"><div class="lr-meter lr-meter--h"><i class="lr-meter__clip"></i><i class="lr-meter__ch" style="--lvl:.72;--peak:.84"></i></div></div><span class="lr-t3 lr-num">&#8722;9.6</span></div>
</div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>Effects</div>
<div class="lr-slot">Tone King Imperial MKII<span class="lr-grow"></span><span class="lr-t3">Open</span></div>
<div class="lr-row" style="margin-top:3px"><label>Preset</label><span class="lr-btn lr-btn--icon"><svg width="14" height="14"><use href="#i-prev"/></svg></span><span class="lr-select lr-grow">Clean sparkle</span><span class="lr-btn lr-btn--icon"><svg width="14" height="14"><use href="#i-next"/></svg></span></div>
<div class="lr-slot is-empty" style="margin-top:3px">+ Add effect</div>
</div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev lr-chev--open"></span>In the Main mix</div>
<div class="lr-row"><label>Level</label><span class="lr-field lr-field--num" style="width:66px">&#8722;14.0<span class="lr-field__unit">dB</span></span><span class="lr-lbs" style="margin-left:auto"><span class="lr-lb lr-lb--l lr-lb--mute">M</span><span class="lr-lb lr-lb--l lr-lb--solo">S</span></span></div>
<div class="lr-row"><label>Pan</label><div class="lr-pan lr-grow" style="--pos:.36"></div><span class="lr-field lr-field--num" style="width:46px">L28</span></div>
<div class="lr-row"><label>Peak</label><span class="lr-t1 lr-num">&#8722;6.1 dB</span><span class="lr-btn" style="margin-left:auto">Clear</span></div>
</div>
<div class="lr-section" style="padding-left:0;padding-right:0"><div class="lr-section__title" style="padding:0 8px"><span class="lr-chev lr-chev--open"></span>In each mix</div>
{row("Main mix", "mix", -14.0, cur=True)}{row("Yash&rsquo;s mix", "g", 0.0, me=True)}{row("John&rsquo;s mix", "b", -12.0)}{row("Mason&rsquo;s mix", "d", -9.0)}
</div>
<div class="lr-section"><div class="lr-section__title"><span class="lr-chev"></span>Recording<span class="lr-t3" style="font-weight:400;margin-left:auto">Wet, dry</span></div></div>
</div>'''


y, j, m, r = main_strips(sel="el")
body_e = ('<div class="mx-main">' + mixhead(text="What the room hears and what is recorded &middot; 9 channels &middot; 1 muted, 2 on standby")
          + '<div class="mx-surface"><div class="mx-groups">'
          + group("Yash", "g", y, phone="on") + group("John", "b", j, phone="on") + group("Mason", "d", m, phone="on") + group("Room", "o", r)
          + '<div class="mx-fill"></div></div>'
          + pinned(mixstrip("Main mix", "Outputs 1-2", 0.0, -8, -4.2), outstrip()) + '</div></div>' + insp_channel())
help_e = helpline("Electric &middot; fader", "Level of Yash&rsquo;s electric guitar in the Main mix.",
                  [("Drag", "change"), (K("&#8679;") + "Drag", "fine"), ("Double-click", "0 dB"), ("Scroll", "0.5 dB steps"), (K("&#8997;") + "Click M or S", "all channels")])
E = screen("(e) Inspector (I) for the selected strip: Yash&rsquo;s Electric. The plate is outlined, the fader has keyboard focus, and the inspector shows the channel&rsquo;s input, effects, level here, and its level in every mix.",
           toolbar(0, out="Outputs 1-2", insp=True), body_e, help_e)

# ------------------------------------------------------------------ (f) empty
body_f = ('<div class="mx-main">' + mixhead(text="What the room hears and what is recorded &middot; no channels yet")
          + '<div class="mx-surface"><div class="mx-groups"><div class="mx-fill"><div class="lr-empty"><div class="lr-empty__title">No players yet</div>'
            '<div class="lr-empty__text">Each player you add on the Stage gets a channel here for every instrument and microphone, and a headphone mix of their own.</div>'
            '<div class="lr-empty__actions"><span class="lr-btn lr-btn--default">Go to Stage</span><span class="lr-btn">Add player...</span><span class="lr-btn">Set up the room...</span></div></div></div></div>'
          + pinned(mixstrip("Main mix", "Outputs 1-2", 0.0, -60, -60, off=True), outstrip(0.0, off=True, lim=False)) + '</div></div>')
help_f = helpline("Mixer", "Nothing to mix yet. Players are added on the Stage.", [(K("&#8984;1"), "Stage"), (K("&#8679;&#8984;N"), "add player")])
F = screen("(f) Empty state, before any player exists. The mix selector holds only the Main mix; the Main mix and Output master strips stay so the output can already be chosen.",
           toolbar(0, players=False, out="Outputs 1-2"), body_f, help_f, phones="0", quiet=True, db=0.0)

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
'''

HTML = f'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Live Room: Mixer tab mockups</title>
<link rel="stylesheet" href="tokens.css">
<style>{CSS}</style>
</head>
<body class="lr">
{ICONS}
<div class="mk-h1">Live Room &middot; Mixer tab &middot; six states at 1440 x 900 (spec: Design/04-mixer-and-phone.md)</div>
{A}
{B}
{C}
{D}
{E}
{F}
</body>
</html>
'''

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "mixer.html")
with open(out, "w") as f:
    f.write(HTML)
print("wrote", os.path.normpath(out), len(HTML))
