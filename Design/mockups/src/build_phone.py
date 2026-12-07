#!/usr/bin/env python3
"""Writes ../phone.html (static HTML, no script in the output). Run: python3 build_phone.py
Design source for the phone remote mockups; the spec is Design/04-mixer-and-phone.md."""
import os

M = "&#8722;"


def fpos(db):
    if db >= -12:
        return round(1 - (12 - db) / 72, 3)
    return round(max(0, 0.667 - (-12 - db) / 72), 3)


def mpos(db):
    return round(max(0, min(1, 1 + db / 60)), 3)


def dbt(db):
    return ("+" if db > 0.04 else M if db < -0.04 else "") + f"{abs(db):.1f} dB"


ID = dict(v="var(--lr-id-vocals)", g="var(--lr-id-guitar)", b="var(--lr-id-bass)", d="var(--lr-id-drums)", o="var(--lr-id-other)")

ICONS = '''<svg width="0" height="0" style="position:absolute"><defs>
<symbol id="p-mix" viewBox="0 0 24 24"><path d="M5 3h2v8H5zm0 13h2v5H5zM3.5 12h5v3h-5zM11 3h2v3h-2zm0 8h2v10h-2zM9.5 7h5v3h-5zM17 3h2v10h-2zm0 15h2v3h-2zm-1.5-4h5v3h-5z"/></symbol>
<symbol id="p-sound" viewBox="0 0 24 24"><path d="M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18zm0 2.2a6.8 6.8 0 1 1 0 13.6 6.8 6.8 0 0 1 0-13.6zm3.6 2.1-4.4 3.5 1.4 1.5z" fill-rule="evenodd"/></symbol>
<symbol id="p-kit" viewBox="0 0 24 24"><path d="M12 6c4.4 0 8 1.3 8 3v7c0 1.7-3.6 3-8 3s-8-1.3-8-3V9c0-1.700 3.6-3 8-3zm0 1.800c-3.500 0-5.900.900-5.900 1.400S8.500 10.600 12 10.600s5.900-.900 5.900-1.400S15.500 7.800 12 7.800zM6 12v4c.400.500 1.300.900 2.500 1.100v-4.200C7.500 12.700 6.600 12.400 6 12zm4.500 1.200v4.200a16 16 0 0 0 3 0v-4.200a16 16 0 0 1-3 0zm5 -.3v4.200c1.200-.200 2.100-.600 2.500-1.100v-4c-.600.400-1.500.700-2.500.900z" fill-rule="evenodd"/></symbol>
<symbol id="p-song" viewBox="0 0 24 24"><path d="M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18zm0 2.200a6.800 6.800 0 1 1 0 13.600 6.800 6.800 0 0 1 0-13.600zM12 8.500a3.500 3.500 0 1 0 0 7 3.500 3.500 0 0 0 0-7z" fill-rule="evenodd"/></symbol>
<symbol id="p-play" viewBox="0 0 16 16"><path d="M4 2.500v11l9-5.500z"/></symbol>
<symbol id="p-stop" viewBox="0 0 16 16"><rect x="3.500" y="3.500" width="9" height="9"/></symbol>
<symbol id="p-click" viewBox="0 0 16 16"><path d="M6 2h4l3 12H3zm.900 1.500L5 12h6L9.100 3.500zM7.400 10l3.900-6 1 .700L8.600 10z" fill-rule="evenodd"/></symbol>
</defs></svg>'''


def status():
    return ('<div class="ph-status"><span>20:14</span><span class="ph-status__r"><svg width="17" height="11" viewBox="0 0 17 11"><path d="M0 7h3v4H0zm4.500-2h3v6h-3zM9 2.500h3V11H9zM13.500 0h3v11h-3z"/></svg>'
            '<svg width="25" height="12" viewBox="0 0 25 12"><rect x=".5" y=".5" width="21" height="11" rx="3" fill="none" stroke="currentColor" opacity=".5"/><rect x="2" y="2" width="16" height="8" rx="1.500"/><rect x="23" y="4" width="2" height="4" rx="1"/></svg></span></div>')


def namebar(name, idc, sub, state="ok"):
    dot = {"ok": "lr-dot--ok", "warn": "lr-dot--warn", "bad": "lr-dot--bad"}[state]
    return (f'<div class="ph-name" style="--lr-id:{ID[idc]}"><i class="ph-name__id"></i><div class="ph-name__t"><b>{name}</b><span>{sub}</span></div>'
            f'<span class="ph-conn"><i class="lr-dot {dot}"></i></span><span class="ph-more">&#8943;</span></div>')


def tabs(cur, kit=False):
    items = [("mix", "My mix", "p-mix"), ("sound", "My sound", "p-sound")] + ([("kit", "Kit", "p-kit")] if kit else []) + [("song", "Song", "p-song")]
    return '<div class="ph-tabs">' + "".join(
        f'<div class="ph-tab{" is-current" if k == cur else ""}"><svg width="24" height="24"><use href="#{ic}"/></svg><span>{label}</span></div>' for k, label, ic in items) + '</div>'


def fader(name, sub, db, lvl=None, idc=None, *, me=False, chev=None, dim=False, val=None, cls="", clip=False, tag=""):
    st = f'--pos:{fpos(db)};' + (f'--lr-id:{ID[idc]};' if idc else '')
    mt = ""
    if lvl is not None:
        mt = (f'<div class="lr-meter lr-meter--h"><i class="lr-meter__clip{" is-on" if clip else ""}"></i><i class="lr-meter__ch" style="--lvl:{mpos(lvl)};--peak:{mpos(lvl + 5)}"></i></div>')
    else:
        mt = '<div class="lr-meter lr-meter--h is-off"><i class="lr-meter__clip"></i><i class="lr-meter__ch"></i></div>'
    metag = '<span class="ph-metag">me</span>' if me else ""
    ch = ""
    if chev == "closed": ch = '<span class="ph-chev">&#8250;</span>'
    elif chev == "open": ch = '<span class="ph-chev is-open">&#8250;</span>'
    return (f'<div class="ph-f{" has-id" if idc else ""}{" is-dim" if dim else ""}{" has-chev" if chev else ""} {cls}" style="{st}">'
            f'<div class="ph-f__main"><div class="ph-f__top"><span class="ph-f__name">{name}</span>{metag}<span class="ph-f__sub">{sub}</span>{tag}<b class="ph-f__val">{val or dbt(db)}</b></div>'
            f'<div class="ph-f__track"><i class="ph-f__unity"></i><i class="ph-f__thumb"></i></div>{mt}</div>{ch}</div>')


def frame(caption, inner, cls=""):
    return f'<div class="pk-item"><div class="pk-cap">{caption}</div><div class="ph lr {cls}">{status()}{inner}</div></div>'


def moreme(v=3, compact=False):
    pos = 0.5 + v / 24
    if compact:
        return (f'<div class="ph-me ph-me--compact" style="--pos:{pos}"><div class="ph-me__head"><span>More me</span><b>+{v} dB</b></div>'
                '<div class="ph-me__track"><i class="ph-me__zero"></i><i class="ph-me__thumb"></i></div></div>')
    return (f'<div class="ph-me" style="--pos:{pos}"><div class="ph-me__head"><div><span class="ph-me__title">More me</span>'
            '<span class="ph-me__sub">Your vocals and guitar against the rest of the band</span></div><b>+3<small> dB</small></b></div>'
            '<div class="ph-me__track"><i class="ph-me__zero"></i><i class="ph-me__thumb"></i></div>'
            '<div class="ph-me__ends"><span>More band</span><span>Even</span><span>More me</span></div></div>')


def dock(db=-6.0, lvl=-12, muted=False):
    return (f'<div class="ph-dock"><span class="ph-lb ph-lb--mute{" is-on" if muted else ""}">M</span>'
            + fader("My headphones", "everything I hear", db, lvl, cls="ph-f--dock") + '</div>')


# ------------------------------------------------------------------ 1 who are you
def who(name, idc, sub, taken=""):
    t = f'<span class="ph-who__taken"><i class="lr-dot lr-dot--ok"></i>{taken}</span>' if taken else ""
    return (f'<div class="ph-who" style="--lr-id:{ID[idc]}"><div class="ph-who__t"><b>{name}</b><span>{sub}</span></div>{t}<span class="ph-more">&#8943;</span></div>')


LOGO = '<svg class="ph-logo" viewBox="0 0 18 18"><rect x="1.500" y="1.500" width="15" height="15" rx="3" fill="none" stroke="#e8e8e8" stroke-width="1.600"/><circle cx="9" cy="9" r="3" fill="#e5533d"/></svg>'

S1 = frame("1 &middot; First open: &ldquo;Who are you?&rdquo; One tap binds this phone to a player; it is remembered.",
           f'''<div class="ph-body ph-body--pad">
<div class="ph-brand">{LOGO}<span>Live Room</span><span class="ph-brand__room"><i class="lr-dot lr-dot--ok"></i>Rehearsal room</span></div>
<h1 class="ph-h1">Who are you?</h1>
<p class="ph-hint">Pick yourself to control your own headphones and your own sound.</p>
{who("Yash", "g", "Vocals &middot; Electric &middot; Acoustic")}
{who("John", "b", "Bass &middot; Electric", "John&rsquo;s phone")}
{who("Mason", "d", "Drums &middot; Vocal mic", "Mason&rsquo;s phone")}
<div class="ph-btn ph-btn--wide ph-btn--quiet">+ Add a player</div>
<h2 class="ph-h2">The band</h2>
<div class="ph-rowbtn"><i class="lr-dot"></i><div class="ph-rowbtn__t"><b>Song and takes</b><span>Quiet 8856 &middot; 4 takes</span></div><span class="ph-chev">&#8250;</span></div>
<div class="ph-grow"></div>
<div class="ph-foot">Other rooms on this network &#8250;</div>
</div><div class="ph-home"></div>''')

# ------------------------------------------------------------------ 2 My mix
GROUPS = [("Vocals", "2 channels", -3.0, -16, "v"), ("Guitars", "3 channels", -6.0, -13, "g"), ("Bass", "John", -9.0, -14, "b"), ("Drums", "Mason", -6.0, -6, "d")]


def mymix_body(lost=False):
    rows = "".join(fader(n, s, db, lvl, idc, chev="closed") for n, s, db, lvl, idc in GROUPS)
    return f'''<div class="ph-body">
{moreme()}
<div class="ph-list">{rows}</div>
<div class="ph-tools"{' style="display:none"' if lost else ''}><span class="ph-btn is-on"><svg width="16" height="16"><use href="#p-click"/></svg>Click</span><span class="ph-btn">All channels</span><span class="ph-btn">Undo</span></div>
</div>{dock()}'''


S2 = frame("2 &middot; My mix. &ldquo;More me&rdquo; first, then four groups; my headphone level and mute-me stay docked under the thumb.",
           namebar("Yash", "g", "My mix &middot; Outputs 3-4") + mymix_body() + tabs("mix"))

# ------------------------------------------------------------------ 3 My mix expanded
S3 = frame("3 &middot; My mix, scrolled, Guitars opened to its channels. &ldquo;More me&rdquo; shrinks to a bar that stays on top.",
           namebar("Yash", "g", "My mix &middot; Outputs 3-4") + f'''<div class="ph-body">
{moreme(3, compact=True)}
<div class="ph-list">
{fader("Vocals", "2 channels", -3.0, -16, "v", chev="closed")}
{fader("Guitars", "3 channels", -6.0, -13, "g", chev="open")}
<div class="ph-sub">
{fader("Electric", "Yash", 0.0, -11, "g", me=True)}
{fader("Acoustic", "Yash &middot; standby", 3.0, None, "g", me=True, dim=True)}
{fader("Electric", "John &middot; standby", -12.0, None, "g", dim=True)}
</div>
{fader("Bass", "John", -9.0, -14, "b", chev="closed")}
{fader("Drums", "Mason", -6.0, -6, "d", chev="closed", clip=True)}
</div>
</div>''' + dock() + tabs("mix"))

# ------------------------------------------------------------------ 4 My sound (guitar)
def knob(label, val, pos, cls=""):
    return f'<div class="amp-k {cls}"><i class="amp-k__dial" style="--pos:{pos}"></i><span>{label}</span><em>{val}</em></div>'


def switcher(items):
    dot = '<i class="lr-dot lr-dot--ok"></i>'
    return '<div class="ph-seg">' + "".join(
        f'<span class="{"is-on" if on else ""}">{dot if live else ""}{n}</span>' for n, on, live in items) + '</div>'


def soundcard(vol, lvl, live=True, has_live=True):
    lv = f'<span class="ph-btn ph-btn--live{" is-on" if live else ""}">Live</span>' if has_live else ""
    return (f'<div class="ph-card"><div class="ph-card__row">{lv}<span class="ph-lb ph-lb--mute">M</span>'
            + fader("Volume for everyone", "", vol, lvl, cls="ph-f--inline") + '</div></div>')


def presetbar(name, edited=False):
    ed = '<em>edited</em>' if edited else ""
    return (f'<div class="ph-preset"><span class="ph-btn ph-btn--sq">&#8249;</span><span class="ph-preset__name"><small>Preset</small><b>{name}</b>{ed}</span>'
            '<span class="ph-btn ph-btn--sq">&#8250;</span><span class="ph-btn">Bypass</span></div>')


def chips(items, cur):
    return '<div class="ph-chips">' + "".join(f'<span class="{"is-on" if i == cur else ""}">{n}</span>' for i, n in enumerate(items)) + '</div>'


AMP = f'''<div class="amp"><div class="amp__tolex"><span class="amp__badge">Imperial <small>MK II</small></span><span class="amp__power"><i class="lr-dot lr-dot--ok"></i>Amp on</span></div>
<div class="amp__face">
<div class="amp__row"><div class="amp__grp is-live"><div class="amp__lab"><i class="lr-dot lr-dot--ok"></i>Rhythm channel</div><div class="amp__knobs">{knob("Volume", "4.5", .45)}{knob("Treble", "6.0", .6)}{knob("Bass", "5.0", .5)}</div></div></div>
<div class="amp__row"><div class="amp__grp"><div class="amp__lab"><i class="lr-dot"></i>Lead channel</div><div class="amp__knobs">{knob("Volume", "5.5", .55)}{knob("Tone", "7.0", .7)}{knob("Mid bite", "3.0", .3)}</div></div></div>
<div class="amp__row"><div class="amp__grp"><div class="amp__lab">Reverb</div><div class="amp__knobs">{knob("Reverb", "2.5", .25)}</div></div>
<div class="amp__grp"><div class="amp__lab">Tremolo</div><div class="amp__knobs">{knob("Speed", "4.0", .4)}{knob("Depth", "0.0", 0)}</div></div></div>
<div class="amp__sw"><span class="ph-seg ph-seg--amp"><span class="is-on">Rhythm</span><span>Lead</span></span></div>
</div></div>'''

S4 = frame("4 &middot; My sound for a guitarist: instrument switch, live / mute / volume for everyone, presets, then the amp as hardware (sections as today).",
           namebar("Yash", "g", "My sound &middot; Electric") + f'''<div class="ph-body">
{switcher([("Vocals", False, True), ("Electric", True, True), ("Acoustic", False, False)])}
{soundcard(-14.0, -11)}
{presetbar("Clean sparkle", True)}
{chips(["Utility", "Amp", "Pedals", "Cab", "EQ", "Post FX"], 1)}
{AMP}
</div>''' + tabs("sound"))

# ------------------------------------------------------------------ 5 My sound (vocals)
def bar(label, val, pos, hero=False):
    return f'<div class="ph-bar{" ph-bar--hero" if hero else ""}" style="--pos:{pos}"><span>{label}</span><b>{val}</b></div>'


def tile(name, val, on=False, off=False):
    return f'<div class="ph-tile{" is-on" if on else ""}{" is-off" if off else ""}"><b>{name}</b><span>{val}</span></div>'


S5 = frame("5 &middot; My sound for vocals (Mantra): the same top, then modules as tiles; the open module&rsquo;s controls are wide bars you drag sideways.",
           namebar("Yash", "g", "My sound &middot; Vocals") + f'''<div class="ph-body">
{switcher([("Vocals", True, True), ("Electric", False, True), ("Acoustic", False, False)])}
{soundcard(-4.0, -14, has_live=False)}
{presetbar("Warm lead")}
{chips(["Correction", "Harmonies", "FX", "Setup"], 0)}
<div class="ph-tiles">{tile("Tune", "12 ms", on=True)}{tile("Gate", "Off", off=True)}{tile("Sculpt", "40%")}{tile("De-esser", "30%")}{tile("EQ", "3 bands")}{tile("Comp", "Tube")}</div>
<div class="ph-panel"><div class="ph-panel__head"><b>Tune</b><span class="ph-switch is-on"><i></i></span></div>
<div class="ph-rowbtn ph-rowbtn--in"><div class="ph-rowbtn__t"><span>Key</span><b>C major</b></div><span class="ph-chev">&#8250;</span></div>
{bar("Attack", "12 ms", .3, hero=True)}
{bar("Tolerance", "20 ct", .2)}
{bar("Humanize", "35%", .35)}
<div class="ph-rowbtn ph-rowbtn--in"><div class="ph-rowbtn__t"><b>Retune</b></div><span class="ph-switch is-on"><i></i></span></div>
</div>
</div>''' + tabs("sound"))

# ------------------------------------------------------------------ 6 Kit
KIT = '''<svg class="kit" viewBox="0 0 358 226">
<rect x="0.500" y="0.500" width="357" height="225" rx="8" class="kit__floor"/>
<g class="kit__cym"><circle cx="64" cy="50" r="36"/><circle cx="64" cy="50" r="12"/><circle cx="64" cy="50" r="2.500" class="kit__dot"/><text x="64" y="76">Crash</text></g>
<g class="kit__cym"><circle cx="270" cy="38" r="31"/><circle cx="270" cy="38" r="10"/><circle cx="270" cy="38" r="2.500" class="kit__dot"/><text x="270" y="61">Crash 2</text></g>
<g class="kit__cym"><circle cx="314" cy="116" r="38"/><circle cx="314" cy="116" r="13"/><circle cx="314" cy="116" r="2.500" class="kit__dot"/><text x="314" y="144">Ride</text></g>
<g class="kit__cym is-hit"><circle cx="40" cy="138" r="29"/><circle cx="40" cy="138" r="10"/><circle cx="40" cy="138" r="2.500" class="kit__dot"/><text x="40" y="160">Hi-hat</text></g>
<g class="kit__drum"><rect x="136" y="98" width="86" height="78" rx="10"/><text x="179" y="141">Kick</text></g>
<g class="kit__drum"><circle cx="146" cy="62" r="27"/><text x="146" y="66">Tom 1</text></g>
<g class="kit__drum"><circle cx="207" cy="64" r="29"/><text x="207" y="68">Tom 2</text></g>
<g class="kit__drum"><circle cx="256" cy="178" r="36"/><text x="256" y="182">Floor</text></g>
<g class="kit__drum is-sel"><circle cx="100" cy="166" r="33"/><text x="100" y="170">Snare</text></g>
<circle cx="180" cy="208" r="13" class="kit__stool"/>
</svg>'''

S6 = frame("6 &middot; Kit, for the drummer (Superior Drummer): the kit from above, tap a piece, its level and deeper settings below. A take is being recorded: the red strip shows it on every screen.",
           namebar("Mason", "d", "Kit &middot; Superior Drummer 3") + f'''<div class="ph-rec"><i class="lr-dot lr-dot--rec"></i><b>Recording</b><span>Take 5</span><span class="ph-grow"></span><span class="lr-num">1:23</span><span class="ph-chev">&#8250;</span></div>
<div class="ph-body">
{presetbar("Death &amp; Darkness").replace('<span class="ph-btn">Bypass</span>', '<span class="ph-btn">Kit setup</span>')}
{KIT}
<div class="ph-tools"><span class="ph-btn">Whole kit</span><span class="ph-btn is-on">Follow the kit</span><span class="ph-btn">Window</span></div>
<div class="ph-panel"><div class="ph-panel__head"><b>Snare</b><span class="ph-panel__sub">14&Prime; Black Beauty &middot; sticks</span><span class="ph-btn ph-btn--s">Change drum &#8250;</span></div>
<div class="ph-step"><span class="ph-btn ph-btn--sq">{M}</span>{fader("Level", "in the kit&rsquo;s own mix", -2.0, -10, cls="ph-f--inline")}<span class="ph-btn ph-btn--sq">+</span></div>
<div class="ph-rowbtn ph-rowbtn--in"><div class="ph-rowbtn__t"><b>Level of each hit</b><span>Centre, rimshot, sidestick, 3 more</span></div><span class="ph-chev">&#8250;</span></div>
<div class="ph-rowbtn ph-rowbtn--in"><div class="ph-rowbtn__t"><b>Velocity curve</b><span>Softer</span></div><span class="ph-chev">&#8250;</span></div>
<div class="ph-rowbtn ph-rowbtn--in"><div class="ph-rowbtn__t"><b>Notes</b><span>38 &middot; D1, 40 &middot; E1, 37 &middot; C#1</span></div><span class="ph-chev">&#8250;</span></div>
</div>
</div>''' + tabs("kit", kit=True))

# ------------------------------------------------------------------ 7 Song
def take(name, facts, heard=False, playing=False):
    icon = "p-stop" if playing else "p-play"
    h = '<em>Heard</em> &middot; ' if heard else ""
    return (f'<div class="ph-take{" is-heard" if heard else ""}"><div class="ph-rowbtn__t"><b>{name}</b><span>{h}{facts}</span></div>'
            f'<span class="ph-btn ph-btn--sq{" ph-btn--play is-on" if playing else ""}"><svg width="16" height="16"><use href="#{icon}"/></svg></span><span class="ph-more">&#8943;</span></div>')


S7 = frame("7 &middot; Song: record a take, set the count-in, and listen back through the room. Same for every player.",
           namebar("Yash", "g", "Song &middot; Quiet 8856") + f'''<div class="ph-body">
<div class="ph-rowbtn"><div class="ph-rowbtn__t"><span>Song</span><b>Quiet 8856</b></div><span class="ph-chev">&#8250;</span></div>
<div class="ph-recmain"><span class="ph-recbtn"><i></i></span><div class="ph-recmain__t"><b>Record take</b><span>4 takes so far</span><span>Everyone is recorded at once</span></div></div>
<div class="ph-field"><span>Count-in bars</span><span class="ph-seg ph-seg--s"><span>Off</span><span>1</span><span class="is-on">2</span><span>3</span><span>4</span></span></div>
<h2 class="ph-h2">Takes of Quiet 8856</h2>
<div class="ph-takes">
{take("Take 4", "1:12 / 3:58", heard=True, playing=True)}
{take("Take 3", "4:02 &middot; 20:01")}
{take("Take 2", "0:41 &middot; 19:52")}
{take("Take 1", "3:55 &middot; 19:40")}
</div>
<p class="ph-hint">Tap a take to make it the one the whole band hears. Play listens back through the room.</p>
</div>''' + tabs("song"))

# ------------------------------------------------------------------ 8 reconnecting
S8 = frame("8 &middot; Reconnecting (phone slept or Wi-Fi blipped). Last known levels stay on screen, dimmed and locked; nothing is sent until the Mac&rsquo;s values have been read back.",
           namebar("Yash", "g", "My mix &middot; Outputs 3-4", "warn")
           + '<div class="ph-lost"><i class="lr-dot lr-dot--warn"></i><div><b>Reconnecting to Live Room&hellip;</b><span>Your mix is safe on the Mac and still playing. These are the last levels this phone saw.</span></div></div>'
           + mymix_body(True).replace('class="ph-body"', 'class="ph-body is-lost"').replace('class="ph-dock"', 'class="ph-dock is-lost"') + tabs("mix"), "")

# ------------------------------------------------------------------ 9 lock
S9 = frame("9 &middot; A room with a password (as today): asked once, then remembered on this phone.",
           f'''<div class="ph-body ph-body--pad">
<div class="ph-brand">{LOGO}<span>Live Room</span></div>
<h1 class="ph-h1">Rehearsal room</h1>
<p class="ph-hint">This room asks for a password.</p>
<div class="ph-input"><span>Password</span></div>
<div class="ph-btn ph-btn--wide is-on">Join</div>
<p class="ph-hint ph-hint--bad"><i class="lr-dot lr-dot--bad"></i>That is not the password.</p>
<div class="ph-grow"></div>
<div class="ph-foot">Other rooms on this network &#8250;</div>
</div><div class="ph-home"></div>''')

CSS = '''
  html, body { margin: 0; background: #060606; }
  body { padding: 28px 0 80px; }
  .pk-h1 { width: 1668px; margin: 0 auto 6px; font-size: 15px; font-weight: 600; color: var(--lr-text-1); }
  .pk-p { width: 1668px; margin: 0 auto 26px; font-size: 13px; color: var(--lr-text-3); }
  .pk-row { display: flex; flex-wrap: wrap; gap: 44px 36px; width: 1668px; margin: 0 auto; }
  .pk-item { width: 390px; }
  .pk-cap { font-size: 12px; line-height: 1.4; color: var(--lr-text-2); height: 76px; }

  /* Phone parts (ph-). Same tokens as the desktop; only sizes and radii are larger, for touch. */
  .ph { --ph-r: 8px; width: 390px; height: 844px; border-radius: 40px; overflow: hidden; position: relative; display: flex; flex-direction: column; background: var(--lr-bg-1); outline: 1px solid #3a3a3a; font-size: 15px; line-height: 1.25; color: var(--lr-text-2); }
  .ph svg { fill: currentColor; }
  .ph-status { height: 47px; flex: none; display: flex; align-items: flex-end; justify-content: space-between; padding: 0 30px 9px 34px; font-size: 15px; font-weight: 600; color: var(--lr-text-1); background: var(--lr-bg-3); }
  .ph-status__r { display: flex; gap: 6px; align-items: center; }
  .ph-name { height: 52px; flex: none; display: flex; align-items: center; gap: 10px; padding: 0 4px 0 0; background: var(--lr-bg-3); border-bottom: 1px solid var(--lr-line); }
  .ph-name__id { width: 5px; align-self: stretch; background: var(--lr-id); }
  .ph-name__t { flex: 1; display: flex; flex-direction: column; min-width: 0; padding-left: 4px; }
  .ph-name__t b { font-size: 17px; font-weight: 600; color: var(--lr-text-1); }
  .ph-name__t span { font-size: 12px; color: var(--lr-text-3); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .ph-conn { width: 24px; display: flex; justify-content: center; }
  .ph-conn .lr-dot { width: 10px; height: 10px; }
  .ph-more { width: 44px; height: 44px; flex: none; display: flex; align-items: center; justify-content: center; font-size: 22px; color: var(--lr-text-2); }
  .ph-body { flex: 1; min-height: 0; overflow: hidden; display: flex; flex-direction: column; gap: 10px; padding: 12px 16px 0; }
  .ph-body--pad { padding-top: 20px; }
  .ph-grow { flex: 1; }
  .ph-tabs { height: 83px; flex: none; display: flex; padding-bottom: 34px; background: var(--lr-bg-3); border-top: 1px solid var(--lr-line); position: relative; }
  .ph-tabs::after, .ph-home::after { content: ""; position: absolute; left: 50%; bottom: 8px; width: 134px; height: 5px; margin-left: -67px; border-radius: 3px; background: var(--lr-text-2); }
  .ph-home { height: 34px; flex: none; position: relative; }
  .ph-tab { flex: 1; display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 2px; font-size: 11px; font-weight: 500; color: var(--lr-text-3); position: relative; }
  .ph-tab.is-current { color: var(--lr-text-1); }
  .ph-tab.is-current::before { content: ""; position: absolute; top: -1px; left: 18px; right: 18px; height: 2px; background: var(--lr-lit); }

  .ph-btn { height: 44px; min-width: 44px; padding: 0 14px; display: inline-flex; align-items: center; justify-content: center; gap: 6px; flex: none; font-size: 15px; font-weight: 500; color: var(--lr-text-1); background: var(--lr-bg-4); border: 1px solid var(--lr-line-ctl); border-radius: var(--ph-r); white-space: nowrap; }
  .ph-btn.is-on { background: var(--lr-lit); color: var(--lr-text-on-lit); }
  .ph-btn--wide { width: 100%; flex: none; }
  .ph-btn--quiet { background: transparent; border-color: var(--lr-line-soft); color: var(--lr-text-2); }
  .ph-btn--sq { width: 44px; padding: 0; font-size: 22px; }
  .ph-btn--s { height: 32px; min-width: 0; padding: 0 10px; font-size: 13px; }
  .ph-btn--live.is-on { background: var(--lr-mon); color: var(--lr-text-on-lit); }
  .ph-btn--play.is-on { background: var(--lr-mon); color: var(--lr-text-on-lit); }
  .ph-lb { width: 44px; height: 44px; flex: none; display: inline-flex; align-items: center; justify-content: center; font-size: 17px; font-weight: 600; color: var(--lr-text-2); background: var(--lr-bg-4); border: 1px solid var(--lr-line-ctl); border-radius: var(--ph-r); }
  .ph-lb--mute.is-on { background: var(--lr-mute); color: #fff; }
  .ph-chev { width: 36px; height: 44px; flex: none; display: flex; align-items: center; justify-content: center; font-size: 24px; color: var(--lr-text-3); }
  .ph-chev.is-open { transform: rotate(90deg); color: var(--lr-text-1); }
  .ph-seg { display: flex; height: 44px; flex: none; background: var(--lr-bg-0); border: 1px solid var(--lr-line-soft); border-radius: var(--ph-r); padding: 2px; gap: 2px; }
  .ph-seg > span { flex: 1; display: flex; align-items: center; justify-content: center; gap: 6px; border-radius: 6px; font-size: 14px; font-weight: 500; color: var(--lr-text-2); }
  .ph-seg > span.is-on { background: var(--lr-lit); color: var(--lr-text-on-lit); }
  .ph-seg--s { width: 210px; height: 40px; }
  .ph-switch { width: 50px; height: 30px; flex: none; border-radius: 15px; background: var(--lr-bg-0); border: 1px solid var(--lr-tick); position: relative; }
  .ph-switch > i { position: absolute; top: 3px; left: 3px; width: 22px; height: 22px; border-radius: 50%; background: var(--lr-text-3); }
  .ph-switch.is-on { background: var(--lr-lit); border-color: var(--lr-lit); } .ph-switch.is-on > i { left: 23px; background: var(--lr-bg-0); }

  /* fader row: name and value on top, a 40 px high touch track, a real meter under it */
  .ph-f { display: flex; align-items: center; min-height: 62px; }
  .ph-f.has-id { border-left: 4px solid var(--lr-id); padding-left: 10px; }
  .ph-f__main { flex: 1; min-width: 0; }
  .ph-f__top { display: flex; align-items: baseline; gap: 6px; height: 18px; white-space: nowrap; }
  .ph-f__name { font-size: 15px; font-weight: 600; color: var(--lr-text-1); }
  .ph-f__sub { font-size: 12px; color: var(--lr-text-3); overflow: hidden; text-overflow: ellipsis; }
  .ph-f__val { margin-left: auto; font-size: 15px; font-weight: 500; color: var(--lr-text-1); font-variant-numeric: tabular-nums; }
  .ph-f__track { position: relative; height: 34px; margin: 1px 0; }
  .ph-f__track::before { content: ""; position: absolute; left: 0; right: 0; top: 50%; height: 6px; margin-top: -3px; background: var(--lr-bg-0); border: 1px solid var(--lr-line-soft); border-radius: 3px; }
  .ph-f__unity { position: absolute; left: calc(15px + .833 * (100% - 30px)); top: 4px; bottom: 4px; width: 1px; background: var(--lr-tick); }
  .ph-f__thumb { position: absolute; top: 1px; bottom: 1px; width: 30px; left: calc(var(--pos) * (100% - 30px)); border-radius: 5px; background: linear-gradient(90deg, #dcdcdc, #a4a4a4); border: 1px solid #0a0a0a; }
  .ph-f__thumb::after { content: ""; position: absolute; left: 50%; top: 5px; bottom: 5px; width: 2px; margin-left: -1px; background: #1a1a1a; }
  .ph-f .lr-meter--h { padding-right: 0; margin-right: 8px; width: auto; }
  .ph-f .lr-meter--h .lr-meter__ch { height: 4px; }
  .ph-f.is-dim .ph-f__name, .ph-f.is-dim .ph-f__track, .ph-f.is-dim .ph-f__val { opacity: .45; }
  .ph-metag { font-size: 11px; font-weight: 600; line-height: 15px; padding: 0 5px; border-radius: 3px; color: var(--lr-text-on-lit); background: var(--lr-id); }
  .ph-list { display: flex; flex-direction: column; gap: 6px; }
  .ph-list > .ph-f, .ph-sub > .ph-f { background: var(--lr-bg-2); border-radius: 0 var(--ph-r) var(--ph-r) 0; padding-top: 5px; padding-bottom: 6px; padding-right: 2px; }
  .ph-list > .ph-f:not(.has-chev), .ph-sub > .ph-f { padding-right: 12px; }
  .ph-sub { display: flex; flex-direction: column; gap: 4px; margin: -2px 0 2px 18px; }
  .ph-sub > .ph-f { background: var(--lr-bg-3); min-height: 58px; }
  .ph-tools { display: flex; gap: 8px; flex: none; }
  .ph-tools > .ph-btn { flex: 1; padding: 0 6px; }

  /* more me */
  .ph-me { flex: none; background: var(--lr-bg-2); border: 1px solid var(--lr-line-soft); border-radius: 12px; padding: 12px 14px 10px; }
  .ph-me__head { display: flex; align-items: flex-start; justify-content: space-between; gap: 10px; }
  .ph-me__title { display: block; font-size: 20px; font-weight: 600; color: var(--lr-text-1); }
  .ph-me__sub { display: block; font-size: 12px; color: var(--lr-text-3); margin-top: 2px; max-width: 200px; }
  .ph-me__head > b { font-size: 40px; line-height: 1; font-weight: 500; color: var(--lr-text-1); font-variant-numeric: tabular-nums; white-space: nowrap; }
  .ph-me__head > b small { font-size: 15px; color: var(--lr-text-3); font-weight: 400; }
  .ph-me__track { position: relative; height: 64px; margin-top: 12px; background: var(--lr-bg-0); border: 1px solid var(--lr-line-soft); border-radius: 10px; }
  .ph-me__zero { position: absolute; left: 50%; top: 8px; bottom: 8px; width: 2px; margin-left: -1px; background: var(--lr-tick); }
  .ph-me__thumb { position: absolute; top: 3px; bottom: 3px; width: 52px; left: calc(3px + var(--pos) * (100% - 58px)); border-radius: 8px; background: linear-gradient(90deg, #e2e2e2, #a8a8a8); border: 1px solid #0a0a0a; }
  .ph-me__thumb::after { content: ""; position: absolute; left: 50%; top: 10px; bottom: 10px; width: 2px; margin-left: -1px; background: #1a1a1a; }
  .ph-me__ends { display: flex; justify-content: space-between; font-size: 12px; color: var(--lr-text-3); margin-top: 6px; }
  .ph-me--compact { padding: 6px 12px 8px; border-radius: var(--ph-r); }
  .ph-me--compact .ph-me__head { align-items: baseline; font-size: 15px; font-weight: 600; color: var(--lr-text-1); }
  .ph-me--compact .ph-me__head > b { font-size: 15px; }
  .ph-me--compact .ph-me__track { height: 36px; margin-top: 4px; border-radius: 6px; }
  .ph-me--compact .ph-me__thumb { width: 40px; left: calc(3px + var(--pos) * (100% - 46px)); border-radius: 5px; }
  .ph-me--compact .ph-me__thumb::after { top: 6px; bottom: 6px; }
  .ph-dock { flex: none; display: flex; align-items: center; gap: 10px; padding: 8px 16px; background: var(--lr-bg-2); border-top: 1px solid var(--lr-line); }
  .ph-f--dock { flex: 1; }

  .ph-card, .ph-panel { flex: none; background: var(--lr-bg-2); border: 1px solid var(--lr-line-soft); border-radius: var(--ph-r); padding: 8px 10px; }
  .ph-card__row { display: flex; align-items: center; gap: 8px; }
  .ph-f--inline { flex: 1; min-width: 0; min-height: 56px; }
  .ph-preset { display: flex; gap: 6px; flex: none; }
  .ph-preset__name { flex: 1; min-width: 0; height: 44px; display: flex; flex-direction: column; justify-content: center; padding: 0 10px; background: var(--lr-bg-0); border: 1px solid var(--lr-line-soft); border-radius: var(--ph-r); position: relative; }
  .ph-preset__name small { font-size: 11px; color: var(--lr-text-3); }
  .ph-preset__name b { font-size: 15px; font-weight: 600; color: var(--lr-text-1); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .ph-preset__name em { position: absolute; right: 8px; top: 5px; font-size: 11px; font-style: normal; color: var(--lr-text-3); }
  .ph-chips { display: flex; gap: 0; flex: none; border-bottom: 1px solid var(--lr-line-soft); margin: 0 -16px; padding: 0 10px; }
  .ph-chips > span { height: 40px; padding: 0 9px; display: flex; align-items: center; font-size: 14px; font-weight: 500; color: var(--lr-text-3); position: relative; white-space: nowrap; }
  .ph-chips > span.is-on { color: var(--lr-text-1); }
  .ph-chips > span.is-on::after { content: ""; position: absolute; left: 6px; right: 6px; bottom: -1px; height: 2px; background: var(--lr-lit); }

  /* the amp: a picture of the hardware, toned to sit in neutral chrome (content, like the Stage's room) */
  .amp { flex: none; border-radius: 10px; overflow: hidden; border: 1px solid #0a0a0a; }
  .amp__tolex { height: 34px; display: flex; align-items: center; justify-content: space-between; padding: 0 12px; background: #2f5d5a; color: #e9e4d6; font-size: 13px; }
  .amp__badge { font-weight: 600; font-style: italic; font-size: 15px; } .amp__badge small { font-size: 11px; font-style: normal; font-weight: 400; opacity: .8; }
  .amp__power { display: flex; align-items: center; gap: 6px; font-size: 12px; }
  .amp__face { background: #cfc7b3; color: #2a2620; padding: 8px 10px 10px; display: flex; flex-direction: column; gap: 6px; }
  .amp__row { display: flex; gap: 10px; }
  .amp__grp { flex: 1; border-top: 1px solid #8f8873; padding-top: 3px; }
  .amp__grp.is-live .amp__lab { font-weight: 700; }
  .amp__lab { font-size: 11px; display: flex; align-items: center; gap: 5px; color: #3b362c; margin-bottom: 3px; }
  .amp__lab .lr-dot { width: 7px; height: 7px; background: #8f8873; } .amp__lab .lr-dot--ok { background: #1f9a48; }
  .amp__knobs { display: flex; justify-content: space-around; }
  .amp-k { width: 64px; display: flex; flex-direction: column; align-items: center; font-size: 11px; line-height: 1.2; }
  .amp-k__dial { width: 44px; height: 44px; border-radius: 50%; background: radial-gradient(circle at 50% 40%, #3a3835, #151413 70%); border: 1px solid #000; position: relative; transform: rotate(calc(-135deg + var(--pos) * 270deg)); margin-bottom: 3px; box-shadow: 0 0 0 3px #b9b09a; }
  .amp-k__dial::after { content: ""; position: absolute; left: 50%; top: -3px; width: 4px; height: 20px; margin-left: -2px; background: #f1ede2; border-radius: 2px; }
  .amp-k em { font-style: normal; font-weight: 700; font-variant-numeric: tabular-nums; }
  .amp__sw { display: flex; justify-content: center; margin-top: 2px; }
  .ph-seg--amp { width: 220px; height: 40px; background: #1c1b19; border-color: #000; } .ph-seg--amp > span { color: #cfc7b3; } .ph-seg--amp > span.is-on { background: #e9e4d6; color: #1c1b19; }

  .ph-tiles { display: flex; gap: 6px; flex: none; margin-right: -16px; overflow: hidden; }
  .ph-tile { flex: 0 0 62px; height: 56px; display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 2px; background: var(--lr-bg-3); border: 1px solid var(--lr-line-ctl); border-radius: var(--ph-r); font-size: 11px; color: var(--lr-text-3); }
  .ph-tile b { font-size: 13px; font-weight: 600; color: var(--lr-text-1); }
  .ph-tile.is-on { background: var(--lr-bg-5); box-shadow: inset 0 0 0 1px var(--lr-sel); }
  .ph-tile.is-off b { color: var(--lr-text-3); }
  .ph-panel { display: flex; flex-direction: column; gap: 6px; }
  .ph-panel__head { display: flex; align-items: center; gap: 8px; min-height: 32px; }
  .ph-panel__head b { font-size: 17px; font-weight: 600; color: var(--lr-text-1); }
  .ph-panel__sub { flex: 1; font-size: 12px; color: var(--lr-text-3); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .ph-panel__head .ph-switch { margin-left: auto; }
  .ph-bar { height: 44px; flex: none; display: flex; align-items: center; justify-content: space-between; padding: 0 12px; border-radius: 6px; font-size: 15px; color: var(--lr-text-1); background: linear-gradient(90deg, var(--lr-bg-5) calc(var(--pos) * 100%), var(--lr-bg-0) 0); border: 1px solid var(--lr-line-soft); }
  .ph-bar b { font-weight: 500; font-variant-numeric: tabular-nums; }
  .ph-bar--hero { height: 56px; font-size: 17px; } .ph-bar--hero b { font-size: 20px; }
  .ph-rowbtn { min-height: 52px; flex: none; display: flex; align-items: center; gap: 10px; padding: 0 2px 0 12px; background: var(--lr-bg-2); border: 1px solid var(--lr-line-soft); border-radius: var(--ph-r); }
  .ph-rowbtn--in { background: var(--lr-bg-3); min-height: 46px; border-color: var(--lr-line-ctl); }
  .ph-rowbtn--in .ph-switch { margin-right: 8px; }
  .ph-rowbtn__t { flex: 1; min-width: 0; display: flex; flex-direction: column; }
  .ph-rowbtn__t b { font-size: 15px; font-weight: 600; color: var(--lr-text-1); }
  .ph-rowbtn__t span { font-size: 12px; color: var(--lr-text-3); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .ph-step { display: flex; align-items: center; gap: 8px; }

  /* kit */
  .kit { width: 100%; height: auto; flex: none; display: block; }
  .kit__floor { fill: var(--lr-bg-0); stroke: var(--lr-line-soft); }
  .kit text { fill: var(--lr-text-2); font: 500 10px var(--lr-font); text-anchor: middle; stroke: none; }
  .kit__drum > circle, .kit__drum > rect { fill: var(--lr-bg-4); stroke: var(--lr-tick); stroke-width: 1.500; }
  .kit__cym > circle { fill: rgba(255,255,255,.04); stroke: var(--lr-text-3); stroke-width: 1; }
  .kit__cym > .kit__dot { fill: var(--lr-text-3); }
  .kit__drum.is-sel > circle { fill: var(--lr-bg-5); stroke: var(--lr-sel); stroke-width: 2.500; } .kit__drum.is-sel text { fill: var(--lr-text-1); font-weight: 600; }
  .kit__cym.is-hit > circle:first-child { stroke: var(--lr-mon); stroke-width: 2.500; }
  .kit__stool { fill: var(--lr-bg-2); stroke: var(--lr-line-soft); }
  .ph-rec { height: 34px; flex: none; display: flex; align-items: center; gap: 8px; padding: 0 2px 0 16px; background: linear-gradient(var(--lr-rec-wash), var(--lr-rec-wash)), var(--lr-bg-2); border-bottom: 1px solid var(--lr-line); font-size: 13px; color: var(--lr-text-2); }
  .ph-rec b { color: var(--lr-text-1); font-weight: 600; } .ph-rec .ph-chev { height: 34px; font-size: 20px; }

  /* song */
  .ph-recmain { flex: none; display: flex; align-items: center; gap: 16px; padding: 12px; background: var(--lr-bg-2); border: 1px solid var(--lr-line-soft); border-radius: 12px; }
  .ph-recbtn { width: 96px; height: 96px; flex: none; border-radius: 50%; background: var(--lr-bg-4); border: 1px solid var(--lr-line-ctl); display: flex; align-items: center; justify-content: center; }
  .ph-recbtn > i { width: 44px; height: 44px; border-radius: 50%; background: var(--lr-rec); }
  .ph-recmain__t { display: flex; flex-direction: column; gap: 2px; font-size: 13px; color: var(--lr-text-3); }
  .ph-recmain__t b { font-size: 20px; font-weight: 600; color: var(--lr-text-1); }
  .ph-field { display: flex; align-items: center; justify-content: space-between; flex: none; font-size: 15px; color: var(--lr-text-1); }
  .ph-takes { display: flex; flex-direction: column; gap: 4px; }
  .ph-take { min-height: 54px; display: flex; align-items: center; gap: 6px; padding: 0 0 0 12px; background: var(--lr-bg-2); border-radius: var(--ph-r); border-left: 4px solid transparent; }
  .ph-take.is-heard { background: var(--lr-bg-3); border-left-color: var(--lr-lit); }
  .ph-take em { font-style: normal; font-weight: 600; color: var(--lr-text-1); }

  /* first open, lock, lost */
  .ph-brand { display: flex; align-items: center; gap: 8px; font-size: 15px; font-weight: 600; color: var(--lr-text-1); }
  .ph-logo { width: 22px; height: 22px; }
  .ph-brand__room { margin-left: auto; display: flex; align-items: center; gap: 6px; font-weight: 400; font-size: 13px; color: var(--lr-text-2); }
  .ph-h1 { margin: 14px 0 0; font-size: 30px; font-weight: 600; color: var(--lr-text-1); }
  .ph-h2 { margin: 10px 0 0; font-size: 13px; font-weight: 600; color: var(--lr-text-2); }
  .ph-hint { margin: 0 0 6px; font-size: 14px; line-height: 1.4; color: var(--lr-text-3); }
  .ph-hint--bad { display: flex; align-items: center; gap: 8px; color: var(--lr-text-1); }
  .ph-who { min-height: 68px; flex: none; display: flex; align-items: center; gap: 8px; padding: 0 0 0 14px; background: var(--lr-bg-2); border-left: 5px solid var(--lr-id); border-radius: 0 var(--ph-r) var(--ph-r) 0; }
  .ph-who__t { flex: 1; min-width: 0; display: flex; flex-direction: column; gap: 2px; }
  .ph-who__t b { font-size: 20px; font-weight: 600; color: var(--lr-text-1); }
  .ph-who__t span { font-size: 13px; color: var(--lr-text-3); }
  .ph-who__taken { display: flex; align-items: center; gap: 5px; font-size: 12px; color: var(--lr-text-3); white-space: nowrap; }
  .ph-foot { text-align: center; font-size: 13px; color: var(--lr-text-3); height: 44px; line-height: 44px; }
  .ph-input { height: 48px; flex: none; display: flex; align-items: center; padding: 0 12px; background: var(--lr-bg-0); border: 1px solid var(--lr-sel); border-radius: var(--ph-r); color: var(--lr-text-off); }
  .ph-lost { flex: none; display: flex; gap: 10px; align-items: flex-start; padding: 10px 16px; background: var(--lr-bg-3); border-bottom: 1px solid var(--lr-line); }
  .ph-lost .lr-dot { width: 10px; height: 10px; margin-top: 4px; }
  .ph-lost b { display: block; font-size: 15px; font-weight: 600; color: var(--lr-text-1); }
  .ph-lost span { display: block; font-size: 13px; line-height: 1.35; color: var(--lr-text-2); margin-top: 2px; }
  .is-lost > * { opacity: .4; }
'''

HTML = f'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Live Room: phone remote mockups</title>
<link rel="stylesheet" href="tokens.css">
<style>{CSS}</style>
</head>
<body class="lr">
{ICONS}
<div class="pk-h1">Live Room &middot; phone remote &middot; nine screens at 390 x 844 (spec: Design/04-mixer-and-phone.md)</div>
<div class="pk-p">Same colour meanings as the desktop: blue = mute, yellow = solo, red = record and clip, green = live / signal / connected. The stripe beside a name is that player&rsquo;s or instrument&rsquo;s identity colour.</div>
<div class="pk-row">
{S1}{S2}{S3}{S4}{S5}{S6}{S7}{S8}{S9}
</div>
</body>
</html>
'''

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "phone.html")
with open(out, "w") as f:
    f.write(HTML)
print("wrote", os.path.normpath(out), len(HTML))
