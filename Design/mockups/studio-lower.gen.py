#!/usr/bin/env python3
# Generates Design/mockups/studio-lower.html (static HTML, no JS). Design tool only.
import random, math
OUT = "/Users/mtr/dev/drum_hardware/liveroom/Design/mockups/studio-lower.html"
M = "&#8722;"  # minus

def db(v):
    if v is None: return M + "&#8734;"
    s = "%.1f" % abs(v)
    return ("+" if v > 0 else M if v < 0 else "") + s

def fpos(v): return 0 if v is None else max(0, min(1, (v + 60) / 72))
def mpos(v): return max(0, min(1, 1 + v / 60))

FSCALE = '<div class="lr-scale"><span style="--at:1">12</span><span style="--at:.917">6</span><span style="--at:.833" class="is-unity">0</span><span style="--at:.75">6</span><span style="--at:.667">12</span><span style="--at:.5">24</span><span style="--at:.333">36</span><span style="--at:.167">48</span><span style="--at:0">&#8734;</span></div>'
MSCALE = '<div class="lr-scale lr-scale--right"><span style="--at:1">0</span><span style="--at:.8">12</span><span style="--at:.6">24</span><span style="--at:.4">36</span><span style="--at:.2">48</span><span style="--at:0">60</span></div>'
MSCALE_W = '<div class="lr-scale lr-scale--right"><span style="--at:1">0</span><span style="--at:.95">3</span><span style="--at:.9">6</span><span style="--at:.8">12</span><span style="--at:.7">18</span><span style="--at:.6">24</span><span style="--at:.4">36</span><span style="--at:.2">48</span><span style="--at:0">60</span></div>'
LB = {'I': 'mon', 'R': 'rec', 'M': 'mute', 'S': 'solo'}

def S(name, sub, idc, kind, btns="IRMS", st=None, fx=(), sends=(), out="Song master", pan=.5, gain=0.0,
      lvl=-18, clip=False, cls="", auto=False, child=False, w="full", inst=None, folder=None, silent=False):
    return dict(name=name, sub=sub, idc=idc, kind=kind, btns=btns, st=st or {}, fx=list(fx), sends=list(sends), out=out,
                pan=pan, gain=gain, lvl=lvl, clip=clip, cls=cls, auto=auto, child=child, w=w, inst=inst, folder=folder, silent=silent)

def strip(s, mode, n):
    rnd = random.Random(hash(s['name']) % 9999 + n)
    w = s['w']; narrow = w == 'narrow' or mode.get('narrow')
    isfolder = s['folder'] is not None
    cls = ['lr-strip']
    if w == 'out': cls.append('lr-strip--master')
    if narrow: cls.append('lr-strip--narrow')
    if isfolder: cls.append('sl-folderstrip')
    if s['cls']: cls.append(s['cls'])
    h = ['<div class="%s" style="--lr-id:%s">' % (' '.join(cls), s['idc'])]
    # source row
    if narrow:
        h.append('<div class="sl-src">%s</div>' % ('<span class="lr-chev%s"></span>' % ('' if s['folder'] == 'closed' else ' lr-chev--open') if isfolder else '<span class="lr-t3">%s</span>' % (n if (w != 'out' and 'lr-strip--master' not in s['cls']) else '&nbsp;')))
    else:
        left = s['kind']
        if isfolder: left = '<span class="lr-chev%s" style="display:inline-block;margin-right:4px"></span>Folder' % ('' if s['folder'] == 'closed' else ' lr-chev--open')
        h.append('<div class="sl-src"><span>%s</span><span class="lr-t3">%s</span></div>' % (left, n if w != 'out' and not isfolder else ''))
    hide = ' style="visibility:hidden"'
    if not narrow:
        # effects
        fxm = mode['fx']; rows = mode.get('fxrows', 3)
        if fxm == 'open':
            h.append('<div class="lr-strip__sect">')
            ghost = isfolder
            h.append('<div class="lr-strip__sect-title"%s><span class="lr-chev lr-chev--open sl-chv"></span>Effects</div>' % (hide if ghost else ''))
            items = []
            if s['inst']:
                items.append('<div class="lr-slot sl-inst"><span class="sl-el">%s</span></div>' % s['inst'])
            elif not ghost:
                fx = s['fx']
                show = fx if len(fx) < rows else fx[:rows - 1]
                for nm, on in show:
                    items.append('<div class="lr-slot%s"><span class="sl-el">%s</span></div>' % ('' if on else ' is-bypassed', nm))
                if len(fx) >= rows: items.append('<div class="lr-slot is-empty">+%d more</div>' % (len(fx) - rows + 1))
                else: items.append('<div class="lr-slot is-empty">+</div>')
            while len(items) < rows: items.append('<div class="lr-slot is-empty"%s>+</div>' % hide)
            h += items; h.append('</div>')
        elif fxm == 'closed':
            cnt = '' if isfolder else ('1' if s['inst'] else str(len(s['fx'])))
            h.append('<div class="lr-strip__sect"><div class="lr-strip__sect-title"%s><span class="lr-chev sl-chv"></span>Effects %s</div></div>' % (hide if isfolder else '', cnt))
        # sends
        sm = mode['sends']; rows = mode.get('sendrows', 2)
        nos = isfolder or w == 'out' or s['inst']
        if sm == 'open':
            h.append('<div class="lr-strip__sect">')
            h.append('<div class="lr-strip__sect-title"%s><span class="lr-chev lr-chev--open sl-chv"></span>Sends</div>' % (hide if nos else ''))
            items = []
            if not nos:
                for nm, v in s['sends']:
                    items.append('<div class="lr-slot lr-slot--send sl-send" style="--pos:%.3f"><span class="sl-el">%s</span><span class="lr-t3">%s</span></div>' % (fpos(v), nm, (M + "%d" % abs(v)) if v < 0 else "%d" % v))
                if len(items) < rows: items.append('<div class="lr-slot is-empty">+</div>')
            while len(items) < rows: items.append('<div class="lr-slot is-empty"%s>+</div>' % hide)
            h += items; h.append('</div>')
        elif sm == 'closed':
            h.append('<div class="lr-strip__sect"><div class="lr-strip__sect-title"%s><span class="lr-chev sl-chv"></span>Sends %d</div></div>' % (hide if nos else '', len(s['sends'])))
        # output + pan
        if mode.get('out', True):
            h.append('<div class="lr-strip__sect">')
            if isfolder: h.append('<span class="lr-select lr-select--s"%s>x</span><div class="lr-pan" style="margin-top:3px;visibility:hidden"></div>' % hide)
            elif w == 'out' and s['kind'] == 'Song master': h.append('<span class="sl-fixedout">Main mix</span><div class="lr-pan" style="margin-top:3px;visibility:hidden"></div>')
            elif w == 'out': h.append('<span class="sl-fixedout">Song master</span><div class="lr-pan" style="--pos:%.2f;margin-top:3px"></div>' % s['pan'])
            elif s['inst'] and False: pass
            else: h.append('<span class="lr-select lr-select--s"><span class="sl-el">%s</span></span><div class="lr-pan" style="--pos:%.2f;margin-top:3px"></div>' % (s['out'], s['pan']))
            h.append('</div>')
    # buttons
    b = s['btns']
    bcls = 'lr-strip__btns'
    if not narrow:
        if len(b) == 4: bcls += ' lr-strip__btns--4'
        elif len(b) == 3: bcls += ' lr-strip__btns--4 sl-btns3'
    h.append('<div class="%s">' % bcls)
    if narrow and len(b) < 4:
        h.append('<span></span>' * (4 - len(b)))
    for c in b:
        h.append('<span class="lr-lb lr-lb--%s %s">%s</span>' % (LB[c], s['st'].get(c, ''), c))
    h.append('</div>')
    # levels
    l = s['lvl']; silent = s['silent']
    if silent: lv = (0, 0); pk = (0, 0); peakdb = None
    else:
        a = l + rnd.uniform(-1.5, 1.5); bb = l + rnd.uniform(-1.5, 1.5)
        hold = rnd.uniform(4, 8)
        pa = min(0, a + hold); pb = min(0, bb + hold - 1)
        if s['clip']: pa = 0
        lv = (mpos(a), mpos(bb)); pk = (mpos(pa), mpos(pb)); peakdb = max(pa, pb) if not s['clip'] else 0.6
    meter = '<div class="lr-meter%s"><i class="lr-meter__clip%s"></i><i class="lr-meter__ch" style="--lvl:%.3f;--peak:%.3f"></i><i class="lr-meter__ch" style="--lvl:%.3f;--peak:%.3f"></i></div>' % (
        ' lr-meter--wide' if (w == 'out' and not narrow) else '', ' is-on' if s['clip'] else '', lv[0], pk[0], lv[1], pk[1])
    h.append('<div class="lr-levels">')
    if isfolder:
        h.append(meter.replace('lr-meter"', 'lr-meter lr-meter--thin"'))
    elif narrow:
        h.append('<div class="lr-fader lr-fader--narrow" style="--pos:%.3f"><i class="sl-auto%s"></i><i class="lr-fader__cap"></i></div>' % (fpos(s['gain']), ' is-on' if s['auto'] else ''))
        h.append(meter)
    else:
        h.append(FSCALE)
        h.append('<div class="lr-fader%s" style="--pos:%.3f"><i class="sl-auto%s"></i><i class="lr-fader__cap"></i></div>' % (' is-focused' if 'is-typing' in s['cls'] else '', fpos(s['gain']), ' is-on' if s['auto'] else ''))
        h.append(meter)
        h.append(MSCALE_W if (w == 'out' and not mode.get('short')) else MSCALE)
    h.append('</div>')
    # read-out
    pkt = db(peakdb) if peakdb is not None else M + '&#8734;'
    if isfolder:
        h.append('<div class="lr-strip__read"><span class="lr-field lr-field--s" style="visibility:hidden">0</span></div>')
    elif narrow:
        h.append('<div class="lr-strip__read"><span class="lr-field lr-field--s">%s</span></div>' % db(s['gain']))
    else:
        h.append('<div class="lr-strip__read"><span class="lr-field lr-field--s">%s<span class="lr-field__unit">dB</span></span><span class="lr-field lr-field--s lr-field--readout%s">%s</span></div>' % (db(s['gain']), ' is-clipped' if s['clip'] else '', pkt))
    h.append('<div class="lr-plate%s"><div class="lr-plate__name">%s</div><div class="lr-plate__sub">%s</div></div>' % (' sl-inf' if (s['child'] or isfolder) else '', s['name'], s['sub']))
    h.append('</div>')
    return ''.join(h)

D, G, B, K, V, O = ['var(--lr-id-%s)' % x for x in ('drums', 'guitar', 'bass', 'keys', 'vocals', 'other')]
NEUT = 'var(--sl-id-out)'

def song(big=False):
    t = [
        S('Drums', '5 tracks', O, 'Folder', btns='MS', folder='open', lvl=-9, w='narrow'),
        S('Drums', 'Mason', D, 'Wet', fx=[('NBandEQ', 1)], sends=[('Reverb', -18)], out='Drum bus', gain=-3.0, lvl=-10, child=True, auto=True),
        S('Kick', 'Mason', D, 'Wet &#183; out 3/4', fx=[('NBandEQ', 1), ('DynamicsProcessor', 1)], out='Drum bus', gain=-1.5, lvl=-8, child=True, clip=True),
        S('Snare', 'Mason', D, 'Wet &#183; out 5/6', fx=[('NBandEQ', 1), ('DynamicsProcessor', 0)], sends=[('Reverb', -12)], out='Drum bus', gain=-4.0, lvl=-13, child=True),
        S('Overheads', 'Mason', D, 'Wet &#183; out 7/8', fx=[('HighShelfFilter', 1)], sends=[('Reverb', -24)], out='Drum bus', gain=-8.0, lvl=-20, child=True),
        S('Drums MIDI', 'Mason', D, 'MIDI', btns='RMS', st={'M': 'is-on'}, cls='is-muted', inst='Superior Drummer 3', gain=0.0, lvl=-60, child=True, silent=True),
        S('Bass', 'John', B, 'Wet', fx=[('NBandEQ', 1), ('DynamicsProcessor', 1)], gain=-5.0, lvl=-14),
        S('Bass DI', 'John', B, 'Dry', btns='IRMS', st={'M': 'is-on'}, cls='is-muted', fx=[], gain=-6.0, lvl=-60, silent=True),
        S('Electric', 'Yash', G, 'Wet', fx=[('NBandEQ', 1)], sends=[('Reverb', -15)], pan=.28, gain=-7.5, lvl=-15, auto=True),
        S('Electric DI', 'Yash', G, 'Dry', st={'M': 'is-on'}, cls='is-muted', fx=[('Tone King Imperial', 1), ('Delay', 0)], pan=.28, gain=-9.0, lvl=-60, silent=True),
        S('Keys', 'Ana', K, 'Wet', fx=[('NBandEQ', 1)], sends=[('Reverb', -20)], pan=.7, gain=-10.0, lvl=-21),
        S('Lead vocals', 'Yash', V, 'Wet', st=({'R': 'is-on', 'I': 'is-on'} if big else {}), cls='is-selected', fx=[('NBandEQ', 1), ('DynamicsProcessor', 1), ('TDR Nova', 1), ('Valhalla Room', 0)], sends=[('Reverb', -9)], gain=-2.0, lvl=-11),
        S('Backing vocals', 'Ana', V, 'Wet', st=({'R': 'is-on'} if big else {}), fx=[('NBandEQ', 1)], sends=[('Reverb', -9)], pan=.62, gain=-8.5, lvl=-19),
    ]
    buses = [
        S('Drum bus', 'Bus', D, 'Bus', btns='MS', fx=[('DynamicsProcessor', 1), ('NBandEQ', 1)], w='out', gain=-2.0, lvl=-8),
        S('Reverb', 'Bus', O, 'Bus', btns='MS', st=({'S': 'is-safe'} if big else {}), fx=[('MatrixReverb', 1)], w='out', gain=-6.0, lvl=-22),
        S('Song master', 'To Main mix', NEUT, 'Song master', btns='MS', st={'S': 'is-disabled'}, fx=[('NBandEQ', 0), ('PeakLimiter', 1)], w='out', gain=0.0, lvl=-7),
    ]
    return t, buses

def strips(tracks, buses, mode, h):
    out = ['<div class="sl-strips" style="height:%dpx">' % h]
    n = 0
    for s in tracks:
        if s['folder'] is None: n += 1
        out.append(strip(s, mode, n))
    out.append('<span class="lr-grow sl-gap"></span>')
    for s in buses: out.append(strip(s, mode, 0))
    out.append('</div>')
    return ''.join(out)

# ---------------- timeline sliver ----------------
def sliver(rows, h=None, lanes_extra=''):
    # rows: list of (name, sub, idcolor, clips[(x,w,label,selected)])
    out = ['<div class="mk-sliver"%s><div class="mk-sliver__in">' % (' style="height:%dpx"' % h if h else '')]
    out.append('<div class="mk-sliver__heads">')
    for nm, sub, idc, clips in rows:
        out.append('<div class="lr-strip lr-strip--row" style="--lr-id:%s"><div class="lr-plate"><span class="lr-plate__name">%s</span><span class="lr-plate__sub">%s</span></div><span class="lr-lbs"><span class="lr-lb lr-lb--rec">R</span><span class="lr-lb lr-lb--mute">M</span><span class="lr-lb lr-lb--solo">S</span></span></div>' % (idc, nm, sub))
    out.append('</div><div class="mk-sliver__lanes">')
    for i, (nm, sub, idc, clips) in enumerate(rows):
        out.append('<div class="mk-lane" style="--lr-id:%s">' % idc)
        for x, w, label, sel in clips:
            out.append('<div class="mk-clip%s" style="left:%dpx;width:%dpx"><b>%s</b></div>' % (' is-sel' if sel else '', x, w, label))
        out.append('</div>')
    out.append(lanes_extra)
    out.append('</div></div></div>')
    return ''.join(out)

SL_MIX = [('Lead vocals', 'Wet', V, [(60, 520, 'Verse 1', False), (640, 380, 'Chorus', False)]),
          ('Backing vocals', 'Wet', V, [(640, 380, 'Chorus', False), (1060, 200, 'Verse 2', False)])]

def tabs(cur):
    t = []
    for nm, key in (('Mixer', 'X'), ('Editor', 'E'), ('Effects', 'D')):
        t.append('<div class="lr-tab%s">%s<span class="sl-tabkey">%s</span></div>' % (' is-current' if nm == cur else '', nm, key))
    return '<div class="lr-tabs lr-tabs--small">' + ''.join(t) + '</div>'

def ic(name, s=14): return '<svg width="%d" height="%d"><use href="#i-%s"/></svg>' % (s, s, name)

def zonebar(cur, ctx='', right='', maxed=False):
    return ('<div class="sl-zonebar">' + tabs(cur) + '<div class="sl-ctx">' + ctx + '</div><span class="lr-grow"></span>' + right +
            '<span class="lr-btn lr-btn--icon lr-btn--flat sl-zb%s">%s</span><span class="lr-btn lr-btn--icon lr-btn--flat sl-zb">%s</span></div>' % (' is-on' if maxed else '', ic('max', 12), ic('close', 12)))

def ctx(idc, a, b='', c=''):
    return '<i class="sl-ctx__id" style="background:%s"></i><span class="lr-t1" style="font-weight:600">%s</span>%s%s' % (idc, a, ('<span>%s</span>' % b) if b else '', ('<span class="lr-t3">%s</span>' % c) if c else '')

def helpline(name, text, acts, right='All changes saved'):
    a = ''.join('<span class="lr-help__act">%s</span>' % x for x in acts)
    return '<div class="lr-help"><span class="lr-help__name">%s</span><span>%s</span>%s<span class="lr-help__right"><span>%s</span><span class="lr-key">?</span></span></div>' % (name, text, a, right)

def key(k): return '<span class="lr-key">%s</span>' % k
DIV = '<div class="sl-divider"><i></i></div>'

def frame(letter, title, cap, body, extra_cls='', style=''):
    return '<section><h2 class="mk-h"><b>%s</b> %s</h2><p class="mk-p">%s</p><div class="mk-frame %s" style="%s">%s</div></section>' % (letter, title, cap, extra_cls, style, body)

MIXRIGHT = lambda fx, sends, out, narrow: ('<span class="lr-bar__label">Show</span><span class="lr-btngroup sl-zbg"><span class="lr-btn%s">Effects</span><span class="lr-btn%s">Sends</span><span class="lr-btn%s">Output</span></span><span class="lr-btn sl-zbtn%s" style="margin-left:6px">Narrow</span><span class="lr-sep"></span>' % (
    ' is-on' if fx else '', ' is-on' if sends else '', ' is-on' if out else '', ' is-on' if narrow else ''))

sections = []

# ===== (a) mixer normal =====
t, b = song()
body = sliver(SL_MIX) + DIV + '<div class="sl-zone">' + zonebar('Mixer', '<span class="lr-t3">Song mixer &#183; 12 tracks, 2 buses</span>', MIXRIGHT(1, 0, 1, 0)) + \
    strips(t, b, dict(fx='open', fxrows=3, sends='closed', out=True, short=True), 358) + '</div>' + \
    helpline('Lead vocals level', 'How loud this track plays in the song.', ['Drag<span>change</span>', key('&#8679;') + 'Drag<span>fine</span>', 'Double-click<span>0 dB</span>', 'Click the number<span>type a value</span>', 'Scroll<span>0.5 dB steps</span>'])
sections.append(frame('a', 'Mixer tab, normal height (380 px)',
    'Opened with X. Tracks left to right in track order; the Drums folder is a group with its own narrow strip; buses and the Song master are pinned at the right and do not scroll. Effects open, Sends closed (a count stays visible). Kick has clipped (red light latched, peak read-out red); Drums and Electric have level automation (light above the fader); three tracks are muted. Lead vocals is the selected track.', body))

# ===== (b) console =====
t, b = song(big=True)
toolbar_sliver = '<div class="mk-sliver mk-sliver--bar"><div class="lr-bar"><div class="lr-tabs lr-tabs--small" style="align-self:stretch"><div class="lr-tab is-current" style="height:auto">Quiet 8856</div><div class="lr-tab" style="height:auto">Harbour lights</div></div><span class="lr-sep"></span><span class="lr-btn lr-btn--l lr-btn--icon">%s</span><span class="lr-btn lr-btn--l lr-btn--icon">%s</span><span class="lr-btn lr-btn--l lr-btn--icon lr-btn--play">%s</span><span class="lr-btn lr-btn--l lr-btn--icon lr-btn--rec">%s</span><span class="lr-sep"></span><span class="lr-t1" style="font-size:20px;font-weight:500">17.1.1</span><span class="lr-t3" style="margin-left:8px">0:32.0</span><span class="lr-grow"></span><span class="lr-btn">Export</span></div></div>' % (ic('start'), ic('stop'), ic('play'), ic('rec'))
body = toolbar_sliver + '<div class="sl-zone">' + zonebar('Mixer', '<span class="lr-t3">Song mixer &#183; 12 tracks, 2 buses &#183; full height</span>', MIXRIGHT(1, 1, 1, 0), maxed=True) + \
    strips(t, b, dict(fx='open', fxrows=6, sends='open', sendrows=3, out=True), 640) + '</div>' + \
    helpline('Send to Reverb', 'How much of Snare is also sent to the Reverb bus.', ['Drag sideways<span>change</span>', key('&#8679;') + 'Drag<span>fine</span>', 'Double-click<span>type a value</span>', key('&#8997;') + 'Click<span>remove</span>', 'Click the name<span>choose another bus</span>'])
sections.append(frame('b', 'Mixer maximised: the big console',
    'Shift X, or the maximise button at the right of the lower-zone bar. The mixer takes the whole Studio area under the toolbar; the timeline is hidden until Shift X or Escape. Every strip section is open: source, effects (6 rows), sends (3 rows), output, pan. Lead vocals and Backing vocals are armed; Lead vocals also has input monitoring on. Reverb is solo-safe (yellow outline). The Song master cannot be soloed.', body))

# ===== (c) narrow + collapsed folder =====
def NS(*a, **k): k['w'] = 'narrow'; return S(*a, **k)
tn = [
    NS('Drums', '', O, 'Folder', btns='MS', folder='closed', lvl=-9, st={'M': 'is-implied'}),
    NS('Bass', '', B, 'Wet', gain=-5.0, lvl=-14),
    NS('Bass DI', '', B, 'Dry', st={'M': 'is-on'}, cls='is-muted', gain=-6, silent=True),
    NS('Guitars', '', O, 'Folder', btns='MS', folder='open', lvl=-13, st={'S': 'is-implied'}),
    NS('Electric', '', G, 'Wet', gain=-7.5, lvl=-15, child=True, st={'S': 'is-on'}, auto=True),
    NS('Electric DI', '', G, 'Dry', gain=-9, silent=True, child=True, st={'M': 'is-on'}, cls='is-muted'),
    NS('Acoustic', '', G, 'Wet', gain=-6, lvl=-17, child=True, st={'M': 'is-implied'}, cls='is-muted'),
    NS('Acoustic DI', '', G, 'Dry', gain=-12, silent=True, child=True, st={'M': 'is-on'}, cls='is-muted'),
    NS('Keys', '', K, 'Wet', gain=-10, lvl=-21, st={'M': 'is-implied'}, cls='is-muted'),
    NS('Keys MIDI', '', K, 'MIDI', btns='RMS', gain=0, silent=True, st={'M': 'is-on'}, cls='is-muted'),
    NS('Lead vocals', '', V, 'Wet', gain=-2, lvl=-11, cls='is-selected', st={'S': 'is-on'}),
    NS('Backing 1', '', V, 'Wet', gain=-8.5, lvl=-19, st={'M': 'is-implied'}, cls='is-muted'),
    NS('Backing 2', '', V, 'Wet', gain=-9, lvl=-20, st={'M': 'is-implied'}, cls='is-muted'),
    NS('Tambourine', '', O, 'Wet', gain=-14, lvl=-26, st={'M': 'is-implied'}, cls='is-muted', clip=True),
]
bn = [S('Drum bus', '', D, 'Bus', btns='MS', w='out', gain=-2, lvl=-30, st={'M': 'is-implied'}, cls='is-muted'), S('Reverb', '', O, 'Bus', btns='MS', st={'S': 'is-safe'}, w='out', gain=-6, lvl=-24)]
for x in bn: x['w'] = 'narrow'; x['cls'] += ' lr-strip--master'
bn.append(S('Song master', 'To Main mix', NEUT, 'Song master', btns='MS', st={'S': 'is-disabled'}, fx=[('PeakLimiter', 1)], w='out', gain=0.0, lvl=-12))
mixc = '<div class="sl-zone">' + zonebar('Mixer', '<span class="lr-t3">Song mixer &#183; 17 tracks, 2 buses</span>', MIXRIGHT(0, 0, 0, 1)) + strips(tn, bn, dict(fx='none', sends='none', out=False, narrow=False, short=True), 236) + '</div>'
side = lambda nm, k: '<div class="lr-panel mk-side"><div class="lr-panel__head">%s<span class="lr-key">%s</span></div><div class="mk-side__note">Main-window designer\'s panel</div></div>' % (nm, k)
body = '<div class="mk-cols">' + side('Inspector', 'I') + '<div class="mk-mid">' + sliver(SL_MIX) + DIV + mixc + '</div>' + side('Browser', 'B') + '</div>' + \
    helpline('Drums folder', 'Five tracks, shown as one strip. The meter is the loudest track inside.', ['Click the arrow<span>open</span>', key('M') + '<span>mute all inside</span>', key('S') + '<span>solo all inside</span>'])
sections.append(frame('c', 'Narrow strips, a collapsed folder, zone at its minimum height (258 px)',
    'With the inspector and browser open the lower zone is 912 px wide; Narrow (44 px strips) fits 14 strips, two buses and the Song master. The Drums folder is collapsed to one strip; Guitars is open. Electric and Lead vocals are soloed: every other strip shows the dim-blue "muted by solo" M, the folders show a dim S or M for what is inside them, Reverb is solo-safe so it keeps sounding. The Song master stays full width because it is the reference meter.', body))

# ---------------- editor helpers ----------------
BARW = 280.0; X0 = 60.0; GW = 1200
def ruler(first=9, n=5):
    out = ['<div class="sl-ruler">']
    for i in range(n):
        out.append('<span style="left:%dpx">%d</span>' % (X0 + i * BARW + 4, first + i))
    out.append('</div>')
    return ''.join(out)

def edbar(drum=False):
    tools = '<span class="lr-btngroup"><span class="lr-btn lr-btn--icon is-on">%s</span><span class="lr-btn lr-btn--icon">%s</span><span class="lr-btn lr-btn--icon">%s</span></span>' % (ic('pointer'), ic('pencil'), ic('eraser'))
    snap = '<span class="lr-btn lr-btn--icon is-on">%s</span><span class="lr-select" style="width:64px">1/16</span>' % ic('snap')
    q = '<span class="lr-btn">Quantise</span><span class="lr-select" style="width:64px">100%</span>'
    if drum:
        mid = '<span class="lr-btn">All drums</span><span class="lr-bar__label" style="margin-left:6px">Names from</span><span class="lr-t1" style="font-size:11px">Mason\'s kit</span>'
        lanes = '<span class="lr-bar__label">Lanes</span><span class="lr-btngroup"><span class="lr-btn is-on">Velocity</span><span class="lr-btn is-on">Hi-hat pedal</span><span class="lr-btn is-on">Chokes</span></span>'
    else:
        mid = '<span class="lr-btn is-on">Scale</span><span class="lr-select" style="width:44px">D</span><span class="lr-select" style="width:76px">Minor</span><span class="lr-btn" style="margin-left:6px">Fold</span>'
        lanes = '<span class="lr-bar__label">Lanes</span><span class="lr-btngroup"><span class="lr-btn is-on">Velocity</span><span class="lr-btn">Sustain</span></span>'
    return '<div class="lr-bar sl-edbar">' + tools + '<span class="lr-sep"></span>' + snap + '<span class="lr-sep"></span>' + q + '<span class="lr-sep"></span>' + mid + '<span class="lr-sep"></span><span class="lr-btn lr-btn--icon is-on">' + ic('speaker') + '</span><span class="lr-grow"></span>' + lanes + '</div>'

def info(rows):
    out = ['<div class="sl-info">']
    for r in rows:
        if r is None: out.append('<div class="sl-info__sep"></div>'); continue
        out.append('<div class="lr-row"><label>%s</label>%s</div>' % r)
    out.append('</div>')
    return ''.join(out)
def fld(v, unit='', w=70, num=True): return '<span class="lr-field lr-field--s%s" style="width:%dpx">%s%s</span>' % (' lr-field--num' if num else '', w, v, ('<span class="lr-field__unit">%s</span>' % unit) if unit else '')

# ===== (d) piano roll =====
ROWH = 14; TOP = 72; NROWS = 18
SCALE = {2, 4, 5, 7, 9, 10, 0}; ROOT = 2
NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']
def nname(n): return NAMES[n % 12] + str(n // 12 - 2)
keys = []; rowsbg = []
for i in range(NROWS):
    n = TOP - i; pc = n % 12
    black = pc in (1, 3, 6, 8, 10)
    lab = nname(n) if pc in (0, ROOT) else ''
    keys.append('<div class="sl-key%s%s">%s</div>' % (' is-black' if black else '', ' is-root' if pc == ROOT else '', lab))
    rowsbg.append('<div class="sl-prow%s%s"></div>' % ('' if pc in SCALE else ' is-out', ' is-root' if pc == ROOT else ''))
def beat(bar, b): return X0 + (bar + (b - 1) / 4.0) * BARW  # bar index 0..3, beat 1..4.99
notes = []
rnd = random.Random(7)
chords = [(57, 62, 65), (58, 62, 65), (57, 60, 65), (55, 60, 64)]
for bi, ch in enumerate(chords):
    for n in ch:
        notes.append((beat(bi, 1), BARW * .47, n, rnd.randint(70, 88), False))
        notes.append((beat(bi, 3), BARW * .22, n, rnd.randint(60, 80), False))
        notes.append((beat(bi, 4), BARW * .22, n, rnd.randint(64, 84), False))
mel = [(0, 1, 69, .5), (0, 1.5, 72, .5), (0, 2, 70, 1), (0, 3.5, 69, .5), (0, 4, 67, 1), (1, 1, 70, 1.5), (1, 2.5, 69, .5), (1, 3, 67, 1), (1, 4, 69, .5), (1, 4.5, 70, .5),
       (2, 1, 72, 1), (2, 2, 69, .5), (2, 2.5, 67, .5), (2, 3, 69, 1.5), (2, 4.5, 71, .5), (3, 1, 72, 2), (3, 3, 67, .5), (3, 3.5, 69, .5), (3, 4, 67, 1)]
for bi, b0, n, ln in mel:
    notes.append((beat(bi, b0) + (1.5 if (bi, b0) == (2, 2.5) else 0), ln * BARW / 4 - 2, n, rnd.randint(78, 122), (bi == 1 and b0 in (1, 2.5, 3))))
nh = []; vh = []
for x, w, n, v, sel in notes:
    row = TOP - n
    nh.append('<i class="sl-note%s" style="left:%.1fpx;top:%dpx;width:%.1fpx;--v:%.2f"></i>' % (' is-sel' if sel else '', x, row * ROWH, w, v / 127.0))
    vh.append('<i class="sl-stem%s" style="left:%.1fpx;height:%.1fpx"></i>' % (' is-sel' if sel else '', x, 4 + 50 * v / 127.0))
clipshade = '<i class="sl-outside" style="left:0;width:%dpx"></i><i class="sl-outside" style="left:%dpx;right:0"></i>' % (X0, X0 + 4 * BARW)
playhead = '<i class="sl-playhead" style="left:%dpx"></i>' % (X0 + 1.5 * BARW)
left = info([('Clip', fld('Verse riff', w=98, num=False)), ('Track', '<span class="lr-t1">Keys MIDI</span>'), ('Plays through', '<span class="lr-t1">Ana\'s keys</span>'), None,
             ('Selected', '<span class="lr-t1">3 notes</span>'), ('Pitch', fld('A#3', w=54)), ('Start', fld('10.1.1', w=54)), ('Length', fld('0.1.2', w=54)), ('Velocity', fld('104', w=54))])
pr = ('<div class="sl-ed"><div class="sl-ed__left">' + left + '<div class="sl-keys"><div class="sl-ruler sl-ruler--blank"></div>' + ''.join(keys) + '</div></div>'
      '<div class="sl-ed__main" style="--lr-id:%s">' % K + ruler() + '<div class="sl-grid" style="height:%dpx">' % (NROWS * ROWH) + ''.join(rowsbg) + '<div class="sl-gridlines"></div>' + clipshade + ''.join(nh) +
      '<i class="sl-band" style="left:%dpx;top:%dpx;width:250px;height:76px"></i>' % (beat(1, 1) - 8, 1 * ROWH - 4) + playhead + '</div></div></div>'
      '<div class="sl-lane" style="--lr-id:%s"><div class="sl-lane__head"><span class="lr-select lr-select--s" style="width:110px">Velocity</span><span class="lr-scale" style="margin-left:auto;height:50px;align-self:flex-end;margin-bottom:4px"><span style="--at:1">127</span><span style="--at:.5">64</span><span style="--at:0">1</span></span></div><div class="sl-lane__body" style="height:62px"><div class="sl-gridlines"></div>' % K + clipshade + ''.join(vh) + playhead + '</div></div>')
SL_KEYS = [('Keys MIDI', 'MIDI', K, [(X0, 4 * BARW, 'Verse riff', True)]), ('Lead vocals', 'Wet', V, [(X0 + 140, 760, 'Verse 1', False)])]
body = sliver(SL_KEYS) + DIV + '<div class="sl-zone">' + zonebar('Editor', ctx(K, 'Keys MIDI', 'Verse riff', '57 notes &#183; bars 9 to 13')) + edbar() + pr + '</div>' + \
    helpline('Note', 'A#3 &#183; 10.1.1 &#183; velocity 104.', ['Drag<span>move</span>', 'Right edge<span>length</span>', key('&#8997;') + 'Drag<span>copy</span>', key('&#8679;') + 'Drag<span>ignore snap</span>', 'Double-click empty row<span>add a note</span>', key('Q') + '<span>quantise</span>', key('&#9003;') + '<span>delete</span>'])
sections.append(frame('d', 'Editor tab: piano roll (melodic MIDI clip)',
    'Opened with E or by double-clicking a MIDI clip. The time axis is the timeline\'s own: same zoom, scroll, grid and playhead, so the notes sit directly under their clip. Left column is as wide as the track headers: clip and selected-note fields, then the keyboard (click a key to hear it). Scale highlight is on (D minor): rows outside the scale are darker, D rows carry a line. Three notes are selected inside a selection band. Brighter notes were played harder; the velocity lane shows the same as stems.', body))

# ===== (e) drum grid =====
PIECES = [('Crash left', 49), ('Crash right', 57), ('Ride', 51), ('Ride bell', 53), ('Hi-hat open', 46), ('Hi-hat closed', 42), ('Hi-hat pedal', 44), ('Tom 1', 48), ('Tom 2', 45), ('Floor tom', 41), ('Snare', 38), ('Snare rim', 37), ('Kick', 36)]
DR = 16
rnd = random.Random(3)
hits = []  # (x, row, vel)
def R(nm): return [p[0] for p in PIECES].index(nm)
for bi in range(4):
    fill = bi == 3
    for e in range(8):
        b0 = 1 + e * .5
        if fill and b0 >= 3: continue
        opn = (e == 7 and bi in (0, 2))
        hits.append((beat(bi, b0), R('Hi-hat open') if opn else R('Hi-hat closed'), (104 if e % 2 == 0 else 62) + rnd.randint(-8, 8)))
    for b0 in ((1, 2.5, 3) if bi % 2 == 0 else (1, 3, 3.75)):
        if fill and b0 > 3: continue
        hits.append((beat(bi, b0), R('Kick'), 112 + rnd.randint(-10, 10)))
    for b0 in (2, 4):
        if fill and b0 == 4: continue
        hits.append((beat(bi, b0), R('Snare'), 110 + rnd.randint(-8, 8)))
    for b0 in ((2.75, 4.25) if bi % 2 == 0 else (1.75,)):
        if fill and b0 > 3: continue
        hits.append((beat(bi, b0), R('Snare'), 28 + rnd.randint(-8, 10)))
    if bi in (0, 2): hits.append((beat(bi, 1), R('Crash left' if bi == 0 else 'Crash right'), 118))
    if bi == 1: hits.append((beat(bi, 4.5), R('Hi-hat pedal'), 70))
for i, (b0, nm) in enumerate([(3, 'Snare'), (3.25, 'Snare'), (3.5, 'Tom 1'), (3.75, 'Tom 1'), (4, 'Tom 2'), (4.25, 'Tom 2'), (4.5, 'Floor tom'), (4.75, 'Floor tom')]):
    hits.append((beat(3, b0), R(nm), 74 + i * 6))
hits.append((beat(3, 4.5), R('Kick'), 100)); hits.append((beat(1, 2), R('Snare rim'), 60))
hh = []; vh = []
for x, row, v in hits:
    v = max(8, min(127, v))
    sel = (row == R('Snare') and v < 45)
    hh.append('<i class="sl-hit%s" style="left:%.1fpx;top:%dpx;height:%.1fpx;--v:%.2f"></i>' % (' is-sel' if sel else '', x, row * DR + (DR - 1) - (3 + 11 * v / 127.0), 3 + 11 * v / 127.0, v / 127.0))
    vh.append('<i class="sl-stem%s" style="left:%.1fpx;height:%.1fpx"></i>' % (' is-sel' if sel else '', x, 4 + 40 * v / 127.0))
names = ''.join('<div class="sl-piece%s"><span>%s</span><span class="lr-t3">%d</span></div>' % (' is-alt' if i % 2 else '', nm, n) for i, (nm, n) in enumerate(PIECES))
drows = ''.join('<div class="sl-prow sl-prow--d%s"></div>' % (' is-out' if i % 2 else '') for i in range(len(PIECES)))
# hi-hat pedal lane (CC 4): stepped openness
pts = []; val = 20
seq = [(0, 18), (0.9, 18), (0.9, 96), (1.0, 96), (1.0, 20), (1.9, 20), (1.9, 34), (2.0, 34), (2.0, 18), (2.9, 18), (2.9, 100), (3.0, 100), (3.0, 16), (3.5, 16), (3.5, 60), (3.75, 60), (3.75, 24), (4, 24)]
LH = 34
path = 'M%.1f %d ' % (X0, LH) + ' '.join('L%.1f %.1f' % (X0 + bx * BARW, LH - 2 - (LH - 6) * v / 127.0) for bx, v in seq) + ' L%.1f %d Z' % (X0 + 4 * BARW, LH)
pedal = '<svg class="sl-cc" width="%d" height="%d" viewBox="0 0 %d %d"><path d="%s"/></svg>' % (GW, LH, GW, LH, path)
chokes = '<i class="sl-choke" style="left:%.1fpx"></i><i class="sl-choke is-off" style="left:%.1fpx"></i><i class="sl-choke" style="left:%.1fpx"></i><i class="sl-choke is-off" style="left:%.1fpx"></i>' % (beat(0, 2.5), beat(0, 2.9), beat(2, 3), beat(2, 3.3))
def lane(label, h, inner, extra=''):
    return '<div class="sl-lane" style="--lr-id:%s"><div class="sl-lane__head"><span>%s</span>%s</div><div class="sl-lane__body" style="height:%dpx"><div class="sl-gridlines"></div>%s%s%s</div></div>' % (D, label, extra, h, clipshade, inner, playhead)
left = info([('Clip', fld('Take 4', w=80, num=False)), ('Track', '<span class="lr-t1">Drums MIDI</span>'), None,
             ('Selected', '<span class="lr-t1">5 hits</span>'), ('Piece', '<span class="lr-t1">Snare</span>'), ('Velocity', fld('31', w=54)), ('Start', fld('multiple', w=54, num=False))])
dg = ('<div class="sl-ed"><div class="sl-ed__left">' + left + '</div><div class="sl-pieces"><div class="sl-ruler sl-ruler--blank"></div>' + names + '</div>'
      '<div class="sl-ed__main" style="--lr-id:%s">' % D + ruler() + '<div class="sl-grid" style="height:%dpx">' % (len(PIECES) * DR) + drows + '<div class="sl-gridlines"></div>' + clipshade + ''.join(hh) + playhead + '</div></div></div>' +
      lane('Velocity', 50, ''.join(vh), '<span class="lr-scale" style="margin-left:auto;height:40px;align-self:flex-end;margin-bottom:4px"><span style="--at:1">127</span><span style="--at:0">1</span></span>') +
      lane('Hi-hat pedal', LH, pedal, '<span class="lr-t3" style="margin-left:auto;font-size:10px;line-height:12px;text-align:right">open<br>closed</span>') +
      lane('Chokes', 18, chokes))
SL_DR = [('Drums MIDI', 'MIDI', D, [(X0, 4 * BARW, 'Take 4', True)]), ('Bass', 'Wet', B, [(X0, 4 * BARW + 40, 'Take 4', False)])]
body = sliver(SL_DR) + DIV + '<div class="sl-zone">' + zonebar('Editor', ctx(D, 'Drums MIDI', 'Take 4', '%d hits &#183; bars 9 to 13' % len(hits))) + edbar(True) + dg + '</div>' + \
    helpline('Snare', 'Note 38. A hit: taller and brighter means harder.', ['Click the name<span>hear it</span>', 'Drag<span>move</span>', key('&#8997;') + 'Drag<span>copy</span>', 'Double-click empty row<span>add a hit</span>', 'Drag in Velocity<span>change how hard</span>'])
sections.append(frame('e', 'Editor tab: drum grid (the drummer\'s MIDI)',
    'The same editor, on a track whose player is a drummer. Rows are the pieces of Mason\'s kit by name, read from his Superior Drummer kit (General MIDI names when the kit cannot be read); the note number is at the right of each name. Only the pieces this clip plays are shown; "All drums" shows the whole kit. A hit has no length, so it is a bar whose height and brightness show how hard it was hit. Five quiet snare ghost notes are selected. Below: velocity stems, the hi-hat pedal as a curve, and cymbal chokes (filled diamond: grabbed; hollow: let go).', body))

# ===== (f) audio clip =====
rnd = random.Random(11)
W = 4 * BARW; H = 190; mid = H / 2
up = []; lo = []
x = 0.0
while x <= W:
    p = x / W
    env = 0.25 + 0.55 * abs(math.sin(p * 9.4)) * (0.6 + 0.4 * math.sin(p * 37))
    if 0.46 < p < 0.52: env *= 0.08
    if p > 0.93: env *= (1 - p) / 0.07
    a = max(1.0, env * (0.55 + 0.45 * rnd.random()) * (mid - 6))
    up.append('%.1f,%.1f' % (X0 + x, mid - a)); lo.append('%.1f,%.1f' % (X0 + x, mid + a * (0.8 + 0.2 * rnd.random())))
    x += 2
FI = 90; FO = 150
wave = ('<svg class="sl-wave" width="%d" height="%d" viewBox="0 0 %d %d">' % (GW, H, GW, H) +
        '<rect class="sl-wave__clip" x="%d" y="0" width="%d" height="%d"/>' % (X0, W, H) +
        '<line class="sl-wave__zero" x1="%d" y1="%.1f" x2="%d" y2="%.1f"/>' % (X0, mid, X0 + W, mid) +
        '<polygon class="sl-wave__w" points="%s %s"/>' % (' '.join(up), ' '.join(reversed(lo))) +
        '<path class="sl-wave__fadefill" d="M%d 0 L%d 0 Q%d 0 %d %d Z"/>' % (X0, X0 + FI, X0 + FI * .35, X0, H) +
        '<path class="sl-wave__fade" d="M%d %d Q%d 0 %d 0"/>' % (X0, H, X0 + FI * .35, X0 + FI) +
        '<path class="sl-wave__fadefill" d="M%d 0 L%d 0 L%d %d Q%d 0 %d 0 Z"/>' % (X0 + W - FO, X0 + W, X0 + W, H, X0 + W - FO * .35, X0 + W - FO) +
        '<path class="sl-wave__fade" d="M%d 0 Q%d 0 %d %d"/>' % (X0 + W - FO, X0 + W - FO * .35, X0 + W, H) +
        '<rect class="sl-wave__h" x="%d" y="0" width="7" height="7"/><rect class="sl-wave__h" x="%d" y="0" width="7" height="7"/>' % (X0 + FI - 3, X0 + W - FO - 3) +
        '<line class="sl-wave__gain" x1="%d" y1="22" x2="%d" y2="22"/><rect class="sl-wave__h" x="%d" y="18" width="9" height="9"/>' % (X0, X0 + W, X0 + W / 2 - 4) +
        '</svg><span class="sl-gaintag" style="left:%dpx;top:30px">+2.0 dB</span>' % (X0 + W / 2 - 22))
abar = ('<div class="lr-bar sl-edbar"><span class="lr-btngroup"><span class="lr-btn lr-btn--icon is-on">%s</span><span class="lr-btn lr-btn--icon">%s</span></span><span class="lr-sep"></span>' % (ic('pointer'), ic('split')) +
        '<span class="lr-btn lr-btn--icon is-on">%s</span><span class="lr-select" style="width:64px">1/16</span><span class="lr-sep"></span>' % ic('snap') +
        '<span class="lr-btn">Mute clip</span><span class="lr-btn">Split at playhead</span><span class="lr-btn">Remove fades</span><span class="lr-sep"></span>'
        '<span class="lr-btn is-disabled">Reverse</span><span class="lr-btn is-disabled">Normalise</span><span class="lr-bar__label" style="margin-left:4px">later</span><span class="lr-grow"></span>'
        '<span class="lr-bar__label">Takes</span><span class="lr-select" style="width:150px">Take 4 &#183; heard</span></div>')
left = info([('Clip', fld('Verse 1', w=130, num=False)), ('File', '<span class="lr-t1 sl-el">Yash - Vocals 4.wav</span>'), ('Recorded', '<span class="lr-t1">Wet &#183; take 4</span>'), None,
             ('Start', fld('9.1.1', w=70)), ('Length', fld('4.0.0', w=70)), ('Offset', fld('0:02.150', w=70)), None,
             ('Gain', fld('+2.0', 'dB', w=70)), ('Fade in', fld('0.161', 's', w=70)), ('Fade out', fld('0.268', 's', w=70))], )
ae = ('<div class="sl-ed"><div class="sl-ed__left sl-ed__left--wide">' + left + '</div><div class="sl-ed__main" style="--lr-id:%s">' % V + ruler() +
      '<div class="sl-grid sl-grid--audio" style="height:%dpx"><div class="sl-gridlines sl-gridlines--beats"></div>' % H + wave + playhead + '</div></div></div>')
SL_VOX = [('Lead vocals', 'Wet', V, [(X0, 4 * BARW, 'Verse 1', True)]), ('Backing vocals', 'Wet', V, [(X0 + 560, 700, 'Chorus', False)])]
body = sliver(SL_VOX) + DIV + '<div class="sl-zone">' + zonebar('Editor', ctx(V, 'Lead vocals', 'Verse 1', 'audio &#183; bars 9 to 13 &#183; 0:08.0')) + abar + ae + '</div>' + \
    helpline('Fade in', '0.161 s.', ['Drag the corner handle<span>longer or shorter</span>', 'Double-click<span>remove</span>', 'Click the number<span>type a value</span>'])
sections.append(frame('f', 'Editor tab: audio clip (the view itself needs building)',
    'Double-click an audio clip, or press E with one selected. Today an audio clip can only be edited on the timeline; this view shows the same clip larger with the same handles: clip gain (line and centre handle), fade in and fade out (corner handles), and typed fields for everything the app already stores (name, start, length, offset into the file, gain, fades, mute). Nothing here changes the recording. Reverse and Normalise do not exist in the app; they are drawn disabled and marked "later".', body))

# ===== (g) effects =====
def prm(nm, val, pos, cls=''): return '<div class="sl-param %s" style="--pos:%.2f"><span>%s</span><span class="lr-t1">%s</span></div>' % (cls, pos, nm, val)
def dev(n, name, fmt, preset, body, w, lat='0.0 ms', off=False, extra=''):
    return ('<div class="sl-dev%s %s" style="width:%dpx"><div class="sl-dev__head"><i class="sl-grip"></i><span class="sl-power%s"></span><span class="sl-dev__name"><span class="lr-t3">%d</span> %s</span><span class="lr-grow"></span>'
            '<span class="lr-btn lr-btn--icon lr-btn--flat sl-zb">%s</span><span class="lr-btn lr-btn--icon lr-btn--flat sl-zb">%s</span></div>'
            '<div class="sl-dev__sub"><span class="lr-select lr-select--s sl-preset"><span class="sl-el">%s</span></span><span class="lr-t3">%s</span></div>'
            '<div class="sl-dev__body">%s</div><div class="sl-dev__foot"><span>%s</span><span>Delay %s</span></div></div>') % (
        ' is-off' if off else '', extra, w, '' if off else ' is-on', n, name, ic('window', 12), ic('close', 12), preset, fmt, body, 'Off' if off else 'On', lat)
eqcurve = '<svg class="sl-eq" width="318" height="56" viewBox="0 0 318 56"><line x1="0" y1="28" x2="318" y2="28" class="sl-eq__z"/><line x1="64" y1="0" x2="64" y2="56" class="sl-eq__g"/><line x1="159" y1="0" x2="159" y2="56" class="sl-eq__g"/><line x1="254" y1="0" x2="254" y2="56" class="sl-eq__g"/><path d="M0 50 C14 50 20 30 34 28 L96 28 C112 28 118 40 130 40 C142 40 148 28 166 28 C196 28 214 16 232 16 C250 16 262 22 318 20"/></svg>'
eqp = '<div class="sl-params sl-params--2">' + ''.join([
    prm('Global gain', '0.0 dB', .5), prm('Band 3 frequency', '2.8 kHz', .72),
    prm('Band 1 type', 'High pass', .0, 'is-choice'), prm('Band 3 gain', '+3.5 dB', .65),
    prm('Band 1 frequency', '90 Hz', .22), prm('Band 3 width', '1.2 oct', .28),
    prm('Band 1 on', 'On', 1, 'is-choice'), prm('Band 4 type', 'High shelf', 0, 'is-choice'),
    prm('Band 2 frequency', '310 Hz', .41), prm('Band 4 frequency', '9.0 kHz', .88),
    prm('Band 2 gain', M + '4.0 dB', .33), prm('Band 4 gain', '+2.0 dB', .58),
    prm('Band 2 width', '0.8 oct', .2), prm('Band 4 on', 'On', 1, 'is-choice')]) + '</div><div class="sl-more">14 of 82 settings &#183; <u>show all</u> &#183; or open its window</div>'
dynp = '<div class="sl-params">' + ''.join([prm('Threshold', M + '22.0 dB', .45), prm('Headroom', '6.0 dB', .15), prm('Attack', '4 ms', .12), prm('Release', '80 ms', .3), prm('Expansion ratio', '1.0', 0), prm('Overall gain', '+3.0 dB', .58)]) + \
    '</div><div class="sl-gr"><span>Reducing</span><div class="sl-gr__bar"><i style="width:38%"></i></div><span class="lr-t1">' + M + '4.6 dB</span></div>'
roomp = '<div class="sl-params">' + ''.join([prm('Mix', '100%', 1), prm('Predelay', '18 ms', .1), prm('Decay', '1.8 s', .32), prm('High cut', '7.2 kHz', .7), prm('Depth', '60%', .6)]) + '</div><div class="sl-more">5 of 12 settings &#183; <u>show all</u></div>'
folded = '<div class="sl-dev sl-dev--folded"><div class="sl-dev__head"><span class="sl-power is-on"></span></div><div class="sl-dev__vname"><span><span class="lr-t3">3</span>&nbsp; TDR Nova</span></div></div>'
missing = ('<div class="sl-dev is-off" style="width:160px"><div class="sl-dev__head"><i class="sl-grip"></i><span class="sl-power"></span><span class="sl-dev__name"><span class="lr-t3">5</span> OldVerb</span><span class="lr-grow"></span><span class="lr-btn lr-btn--icon lr-btn--flat sl-zb">%s</span></div>'
           '<div class="sl-dev__body sl-dev__msg"><span class="lr-status" style="padding:0;height:auto"><i class="lr-dot lr-dot--bad"></i><span class="lr-t1">Plugin not found</span></span><span>The sound passes through unchanged. Its settings are kept.</span><span class="lr-btn" style="align-self:flex-start">Remove</span></div><div class="sl-dev__foot"><span>Skipped</span><span></span></div></div>') % ic('close', 12)
addslot = '<div class="sl-add"><span class="lr-btn is-on">%sAdd effect</span><span class="lr-t3">or drag one here from the browser</span></div>' % ic('plus', 12)
endcap = '<div class="sl-end"><div class="sl-end__row"><span class="lr-t3">then</span><span class="lr-t1">Fader ' + M + '2.0 dB</span></div><div class="sl-end__row"><span class="lr-t3">to</span><span class="lr-select lr-select--s" style="width:96px">Song master</span></div></div>'
tinfo = ('<div class="sl-ed__left sl-ed__left--wide sl-fxleft"><div class="lr-strip lr-strip--row is-selected" style="--lr-id:%s"><div class="lr-plate" style="background:none;box-shadow:none"><span class="lr-plate__name">Lead vocals</span><span class="lr-plate__sub">Yash &#183; wet</span></div></div>' % V +
         info([('Source', '<span class="lr-t1">Recorded sound</span>'), ('Effects', '<span class="lr-t1">5 &#183; 1 off &#183; 1 missing</span>'), ('Delay', '<span class="lr-t1">1.3 ms</span><span class="lr-t3">made up for</span>'), None]) +
         '<div class="sl-fxleft__btns"><span class="lr-btn">All off</span><span class="lr-btn">Copy chain to...</span></div></div>')
drop = '<i class="sl-drop"></i>'
chain = ('<div class="sl-fx">' + tinfo + '<div class="sl-chain">' + '<div class="sl-in"><span>In</span></div>' +
         dev(1, 'NBandEQ', 'Apple &#183; AU', 'Vocal clean-up', eqcurve + eqp, 330) + drop +
         dev(2, 'DynamicsProcessor', 'Apple &#183; AU', 'Default', dynp, 212) + folded +
         dev(4, 'Valhalla Room', 'VST3', 'Small vocal plate', roomp, 184, lat='1.3 ms', off=True) + missing + addslot + endcap + '</div></div>')
# picker
def prow(nm, mk, hl=False): return '<div class="lr-list__item%s"><span class="lr-t1">%s</span><span class="lr-grow"></span><span class="lr-t3">%s</span></div>' % (' is-selected' if hl else '', nm, mk)
types = ''.join('<div class="lr-list__item%s">%s<span class="lr-grow"></span><span class="lr-t3">%s</span></div>' % (' is-selected' if i == 0 else '', a, c) for i, (a, c) in enumerate([('All', 31), ('Recent', 6), ('EQ', 7), ('Dynamics', 5), ('Reverb', 4), ('Delay', 3), ('Modulation', 4), ('Distortion', 3), ('Pitch', 2), ('Other', 3)]))
plist = ('<div class="lr-menu__title">EQ</div>' + prow('NBandEQ', 'Apple &#183; AU') + prow('GraphicEQ', 'Apple &#183; AU') + prow('ParametricEQ', 'Apple &#183; AU') + prow('TDR Nova', 'Tokyo Dawn Labs &#183; VST3') +
         '<div class="lr-menu__title">Dynamics</div>' + prow('DynamicsProcessor', 'Apple &#183; AU', True) + prow('MultibandCompressor', 'Apple &#183; AU') + prow('PeakLimiter', 'Apple &#183; AU') +
         '<div class="lr-menu__title">Reverb</div>' + prow('MatrixReverb', 'Apple &#183; AU') + prow('Valhalla Room', 'Valhalla DSP &#183; VST3'))
picker = ('<div class="lr-popover sl-picker"><div class="sl-picker__head"><span class="lr-field is-editing" style="flex:1"><span class="lr-t3">Search effects</span></span><span class="lr-btngroup"><span class="lr-btn is-on">By type</span><span class="lr-btn">By maker</span></span></div>'
          '<div class="sl-picker__body"><div class="sl-picker__types">' + types + '</div><div class="sl-picker__list">' + plist + '</div></div>'
          '<div class="sl-picker__foot"><span class="lr-help__act">' + key('&#8617;') + '<span>add to Lead vocals</span></span><span class="lr-help__act">' + key('&#8997;&#8617;') + '<span>add and open its window</span></span></div></div>')
SL_FX = [('Drums', 'Wet', D, [(X0, 1100, 'Take 4', False)]), ('Kick', 'Wet', D, [(X0, 1100, 'Take 4', False)]), ('Snare', 'Wet', D, [(X0, 1100, 'Take 4', False)]), ('Overheads', 'Wet', D, [(X0, 1100, 'Take 4', False)]), ('Bass', 'Wet', B, [(X0, 1140, 'Take 4', False)]), ('Electric', 'Wet', G, [(X0+70, 500, 'Verse', False), (660, 480, 'Chorus', False)]), ('Keys', 'Wet', K, [(X0, 700, 'Verse', False)]), ('Lead vocals', 'Wet', V, [(X0 + 140, 760, 'Verse 1', True)]), ('Backing vocals', 'Wet', V, [(X0 + 560, 640, 'Chorus', False)])]
body = sliver(SL_FX, h=300) + DIV + '<div class="sl-zone">' + zonebar('Effects', ctx(V, 'Lead vocals', '', 'effects, in the order the sound passes through them')) + chain + '</div>' + picker + \
    helpline('NBandEQ', 'Effect 1 on Lead vocals.', ['Click the light<span>on / off</span>', 'Drag the header<span>move earlier or later</span>', 'Double-click the header<span>fold</span>', 'Window button<span>open its own window</span>', key('&#9003;') + '<span>remove</span>'])
sections.append(frame('g', 'Effects tab: the selected track\'s chain, and the effect picker',
    'Opened with D, or by double-clicking an effect slot on a strip. The sound runs left to right: In, each effect as a device, then the fader and the output. Device header: drag grip, on/off light, position and name, open-window, remove; under it the preset and the plugin kind; at the bottom its state and the delay it adds (made up for automatically). Apple\'s units and any plugin can show a compact list of their settings as bars to drag; 3 is folded to its header; 4 is off (dimmed); 5 is a plugin that could not be found. The line between 1 and 2 is where a dragged effect would drop. "Add effect" has the picker open: types at the left, search at the top.', body, extra_cls='mk-frame--over'))

# ===== (h) export sheet + dialogs =====
def win(title, body, w, foot):
    return '<div class="lr-window sl-sheet" style="width:%dpx"><div class="lr-window__title">%s</div><div class="sl-sheet__body">%s</div><div class="sl-sheet__foot">%s</div></div>' % (w, title, body, foot)
ex1 = win('Export &#8220;Quiet 8856&#8221;',
    '<div class="lr-row"><label>Make</label><span class="lr-check is-on">The stereo mix</span><span class="lr-check is-on" style="margin-left:14px">A file for each track (stems)</span></div>'
    '<div class="lr-row"><label>Range</label><span class="lr-btngroup"><span class="lr-btn is-on">Whole song</span><span class="lr-btn">Loop range</span></span><span class="lr-t3" style="margin-left:6px">Bar 1.1 to 97.1 &#183; 3:12 long</span></div>'
    '<div class="sl-sheet__sep"></div>'
    '<div class="lr-row"><label>File type</label><span class="lr-select" style="width:84px">WAV</span><span class="lr-select" style="width:84px">24 bit</span><span class="lr-select" style="width:150px">48 kHz (the song\'s)</span></div>'
    '<div class="lr-row"><label>Level</label><span class="lr-check">Normalise to</span><span class="lr-field lr-field--num is-disabled" style="width:66px">' + M + '1.0<span class="lr-field__unit">dB</span></span></div>'
    '<div class="lr-row"><label>Tail</label><span class="lr-field lr-field--num" style="width:66px">2.0<span class="lr-field__unit">s</span></span><span class="lr-t3">extra at the end so reverb can ring out</span></div>'
    '<div class="sl-sheet__sep"></div>'
    '<div class="lr-row"><label>Name</label><span class="lr-field" style="width:240px">Quiet 8856</span></div>'
    '<div class="lr-row"><label>Save in</label><span class="lr-field sl-path" style="flex:1"><span class="lr-t3">~/Music/Live Room/Projects/</span>Quiet 8856/Exports</span><span class="lr-btn">Choose...</span></div>'
    '<div class="lr-row"><label>Will write</label><span class="lr-t1">Quiet 8856.wav</span><span class="lr-t3">and 14 track files &#183; about 1.5 GB</span></div>',
    560, '<span class="lr-grow"></span><span class="lr-btn">Cancel</span><span class="lr-btn lr-btn--default" style="min-width:76px">Export</span>')
ex2 = win('Export &#8220;Quiet 8856&#8221;',
    '<div class="lr-row"><span class="lr-t1">Rendering track 6 of 15: Bass</span><span class="lr-grow"></span><span class="lr-t1">38%</span></div>'
    '<div class="sl-progress"><i style="width:38%"></i></div>'
    '<div class="lr-row"><span class="lr-t3">About 40 s left &#183; playback is paused while exporting</span></div>',
    380, '<span class="lr-grow"></span><span class="lr-btn" style="min-width:76px">Stop</span>')
ex3 = win('Export &#8220;Quiet 8856&#8221;',
    '<div class="lr-row"><span class="lr-status" style="padding:0"><i class="lr-dot lr-dot--ok"></i><span class="lr-t1">Exported the mix and 14 tracks, each as its own file.</span></span></div>'
    '<div class="lr-row"><span class="lr-field sl-path lr-field--readout" style="flex:1;padding:0"><span class="lr-t3">~/Music/Live Room/Projects/</span>Quiet 8856/Exports</span></div>',
    380, '<span class="lr-btn">Show in Finder</span><span class="lr-grow"></span><span class="lr-btn">Export again</span><span class="lr-btn lr-btn--default" style="min-width:76px">Done</span>')
ex4 = win('Export &#8220;Quiet 8856&#8221;',
    '<div class="lr-row"><span class="lr-status" style="padding:0"><i class="lr-dot lr-dot--bad"></i><span class="lr-t1">Couldn\'t start the export.</span></span></div>'
    '<div class="sl-sheet__text">Stop recording first.</div>',
    380, '<span class="lr-grow"></span><span class="lr-btn">Cancel</span><span class="lr-btn lr-btn--default" style="min-width:76px">Export</span>')
nm = win('Rename song', '<div class="lr-row"><label>Name</label><span class="lr-field is-editing" style="flex:1"><span class="lr-field__sel">Quiet 8856</span></span></div><div class="sl-sheet__err"><i class="lr-dot lr-dot--bad"></i>There is already a song called &#8220;Harbour lights&#8221;.</div>',
    440, '<span class="lr-grow"></span><span class="lr-btn">Cancel</span><span class="lr-btn lr-btn--default" style="min-width:76px">Rename</span>')
cf = win('Delete the folder &#8220;Drums&#8221;?', '<div class="sl-sheet__text">Its 5 tracks and their 23 clips go with it. The recordings stay on disk, and Undo brings everything back.</div>',
    380, '<span class="lr-grow"></span><span class="lr-btn">Cancel</span><span class="lr-btn lr-btn--default lr-btn--danger-default" style="min-width:76px">Delete folder</span>')
body = ('<div class="mk-sheets"><div class="mk-col"><small>1 Setting up (Cmd E, or Export in the toolbar)</small>' + ex1 + '</div>'
        '<div class="mk-col"><small>2 Rendering</small>' + ex2 + '<small style="margin-top:14px">3 Done</small>' + ex3 + '<small style="margin-top:14px">4 Could not start</small>' + ex4 + '</div>'
        '<div class="mk-col"><small>5 Name dialog (new song, rename song, name a take, save song as), with a refused name</small>' + nm + '<small style="margin-top:14px">6 Confirm dialog (delete a folder, delete a take, put away an unsaved song)</small>' + cf + '</div></div>')
sections.append(frame('h', 'Export sheet and the Studio\'s dialogs',
    'A sheet attached under the Studio toolbar, not a floating card over a dimmed window. The app today has: mix always, stems tick box, whole song or loop range, folder, progress, Stop, result, Show in Finder, Export again. Needs building: choosing stems without the mix, file type, bit depth, sample rate, normalise, tail, name, and the list of what will be written. The path is shortened from the front, never cut at the end. Return presses the light button; Escape cancels.', body))

# ===== (i) settings =====
SCHEMES = [('Live Room', ['e5647a', 'f7a64f', '4f9df7', 'b58cf2', '5fd38d', '8a94a6', '4fd3d9', 'e8d24a']),
           ('Bold', ['e53e3e', 'f6921e', '2f7fe6', '9b51e0', '27ae60', '7f8794', '00b8c4', 'f2c81d']),
           ('Pastel', ['f4a3b0', 'f8cf9c', 'a3c8f8', 'd0b8f5', 'a8e0bd', 'b4bac6', 'a3e3e6', 'f1e6a0']),
           ('Neon', ['ff3b6b', 'ff9f1c', '2ec4ff', 'c77dff', '3dff9a', '9aa3b5', '00f5d4', 'faff00']),
           ('Earth', ['c8553d', 'd9a441', '4f7cac', '8e6c8a', '7ba05b', '8c8577', '5b9a94', 'c9b27c']),
           ('Colour-blind safe', ['d55e00', 'e69f00', '56b4e9', 'cc79a7', '009e73', '999999', 'f0e442', '0072b2'])]
def settings(by, chosen):
    rows = ['<div class="sl-sch sl-sch--head"><span>Scheme</span>' + ''.join('<span>%s</span>' % x for x in (['Drums', 'Guitar', 'Bass', 'Keys', 'Vocals', 'Other'] if by != 1 else ['Player 1', 'Player 2', 'Player 3', 'Player 4', 'Player 5', 'No player'])) + '<span class="sl-sch__two">%s</span></div>' % ('Spare' if by != 1 else '6 and 7')]
    for i, (nm, cols) in enumerate(SCHEMES):
        rows.append('<div class="sl-sch%s%s"><span class="sl-sch__name">%s</span>' % (' is-selected' if i == chosen and by != 2 else '', ' is-disabled' if by == 2 else '', nm) + ''.join('<span><i style="background:#%s"></i></span>' % c for c in cols[:6]) + '<span class="sl-sch__two"><i style="background:#%s"></i><i style="background:#%s"></i></span></div>' % (cols[6], cols[7]))
    cols = SCHEMES[chosen][1]
    hint = ['Goes by the track\'s name (&#8220;Bass&#8221;, &#8220;Lead guitar&#8221;, &#8220;Snare&#8221;). Rename a track to change its colour.', 'Every track of one player has that player\'s colour.', 'Each track keeps the colour chosen in Track &gt; Colour or the inspector. Schemes are not used.'][by]
    prev = ''
    for nm, sub, ci, clips in [('Drums', 'Mason', 0, [(0, 150), (156, 90)]), ('Bass', 'John', 2 if by != 1 else 1, [(0, 246)]), ('Electric', 'Yash', 1 if by != 1 else 2, [(40, 120), (170, 76)]), ('Keys', 'Ana', 3, [(80, 166)]), ('Lead vocals', 'Yash', 4 if by != 1 else 2, [(40, 100), (156, 90)])]:
        c = '#' + cols[ci]
        prev += '<div class="sl-prev__row" style="--lr-id:%s"><div class="sl-prev__head"><b>%s</b><span>%s</span></div><div class="sl-prev__lane">%s</div></div>' % (c, nm, sub, ''.join('<i style="left:%dpx;width:%dpx"></i>' % x for x in clips))
    nav = ''.join('<div class="lr-list__item%s">%s</div>' % (' is-selected' if x == 'Studio' else '', x) for x in ['Audio', 'MIDI', 'Recording', 'Phones', 'Plugins', 'Appearance', 'Studio', 'Shortcuts'])
    bg = ''.join('<span class="lr-btn%s">%s</span>' % (' is-on' if i == by else '', x) for i, x in enumerate(['Instrument', 'Player', 'Each track\'s own']))
    return ('<div class="lr-window sl-settings"><div class="lr-window__title"><span class="lr-lights"><i></i><i></i><i></i></span>Settings</div><div class="sl-settings__body"><div class="sl-settings__nav">' + nav + '</div><div class="sl-settings__page">'
            '<div class="lr-section__title sl-settings__h">Track colours</div>'
            '<div class="lr-row"><label>Colour tracks by</label><span class="lr-btngroup">' + bg + '</span></div>'
            '<div class="sl-settings__hint">' + hint + '</div>' + ''.join(rows) +
            '<div class="lr-section__title sl-settings__h" style="margin-top:12px">Preview</div><div class="sl-prev">' + prev + '</div></div></div></div>')
body = '<div class="mk-sheets"><div class="mk-col"><small>1 By instrument, scheme &#8220;Live Room&#8221; (the default)</small>' + settings(0, 0) + '</div><div class="mk-col"><small>2 By player, scheme &#8220;Colour-blind safe&#8221;: Yash\'s two tracks share a colour</small>' + settings(1, 5) + '</div></div>'
sections.append(frame('i', 'Studio settings, as a page of the one Settings window',
    'Cmd , then Studio. Everything the old "Studio settings" card had is here: colour tracks by instrument, by player, or each track\'s own colour, and the six schemes with their swatches. Changes apply at once; there is no Done button (close the window). New: the two "more players" swatches are shown, and a small preview of the current song in the chosen scheme. Scheme colours are the user\'s identity colours; they are the only non-grey colours in this window.', body))

# ===== (j) close-up =====
def cu(label, inner, w=84, h=None): return '<div class="mk-cu"><div class="mk-cu__box" style="width:%dpx;%s"><div class="mk-cu__in" style="width:%dpx">%s</div></div><small>%s</small></div>' % (w * 2, ('height:%dpx' % (h * 2)) if h else '', w, inner, label)
def sect(*items, title='Sends'): return '<div class="lr-strip__sect"><div class="lr-strip__sect-title"><span class="lr-chev lr-chev--open sl-chv"></span>%s</div>%s</div>' % (title, ''.join(items))
def send(nm, v, cls='', val=None): return '<div class="lr-slot lr-slot--send sl-send %s" style="--pos:%.3f"><span class="sl-el">%s</span><span class="%s">%s</span></div>' % (cls, fpos(v), nm, 'lr-t1' if 'is-drag' in cls else 'lr-t3', val or ((M if v < 0 else '') + ('%d' % abs(v))))
EMPTY = '<div class="lr-slot is-empty">+</div>'
smenu = '<div class="lr-menu sl-minimenu"><div class="lr-menu__title">Send Snare to</div><div class="lr-menu__item is-checked">Reverb</div><div class="lr-menu__item is-hl">Drum bus</div><div class="lr-menu__sep"></div><div class="lr-menu__item">New bus...</div></div>'
omenu = '<div class="lr-menu sl-minimenu"><div class="lr-menu__title">Output of Snare</div><div class="lr-menu__item">Song master</div><div class="lr-menu__item is-checked is-hl">Drum bus</div><div class="lr-menu__item">Reverb</div><div class="lr-menu__sep"></div><div class="lr-menu__item">New bus...</div></div>'
vmenu = '<div class="lr-menu sl-minimenu"><div class="lr-menu__title">Reverb send</div><div class="lr-menu__item">Type a level...</div><div class="lr-menu__item">Set to 0 dB</div><div class="lr-menu__item">Choose another bus<span class="lr-menu__key"></span></div><div class="lr-menu__sep"></div><div class="lr-menu__item">Remove send<span class="lr-menu__key">&#8997; click</span></div></div>'
outsel = lambda t, cls='': '<span class="lr-select lr-select--s %s"><span class="sl-el">%s</span></span>' % (cls, t)
def osect(inner): return '<div class="lr-strip__sect">%s<div class="lr-pan" style="--pos:.5;margin-top:3px"></div></div>' % inner
body = ('<div class="mk-cus">' +
        cu('1 At rest: bus name, level in dB; the lighter bar is the level', sect(send('Reverb', -12), EMPTY)) +
        cu('2 Pointer over it: bar edge brightens', sect(send('Reverb', -12, 'is-hover'), EMPTY)) +
        cu('3 Dragging sideways: outline, exact value', sect(send('Reverb', -7.5, 'is-drag', M + '7.5'), EMPTY)) +
        cu('4 Double-click: type a value, Return', sect('<div class="lr-slot lr-slot--send sl-send is-type"><span class="lr-field lr-field--s is-editing" style="width:100%;height:16px"><span class="lr-field__sel">' + M + '7.5</span></span></div>', EMPTY)) +
        cu('5 Two sends; the row is full, so no +', sect(send('Reverb', -12), send('Drum bus', 0))) +
        cu('6 Click +: choose a bus (starts at ' + M + '12 dB)', sect(send('Reverb', -12), '<div class="lr-slot is-empty is-open">+</div>') + smenu, w=150, h=156) +
        cu('7 Right-click a send (same items in the inspector)', sect(send('Reverb', -12, 'is-hover'), EMPTY) + vmenu, w=176, h=174) +
        cu('8 Output: at rest', osect(outsel('Song master')), h=44) +
        cu('9 Output: into a bus', osect(outsel('Drum bus')), h=44) +
        cu('10 Output: open', osect(outsel('Drum bus', 'is-open')) + omenu, w=150, h=160) +
        cu('11 A bus: its output is fixed', osect('<span class="sl-fixedout">Song master</span>'), h=44) + '</div>')
sections.append(frame('j', 'Close-up at 2x: send level control and output selector',
    'A send is one 18 px row: the bus name, the level, and the level drawn as a lighter bar with a bright edge. Drag sideways to change (Shift: fine), double-click to type, Option-click to remove. Today sends can only be set from a menu in eight fixed steps (0 to ' + M + '30 dB); dragging and typing any value need building, the project file already stores any value. The output selector lists the Song master and every bus; a bus\'s own output is fixed and shown as plain text.', body))

# ---------------- page ----------------
ICONS = '''<svg width="0" height="0" style="position:absolute"><defs>
<symbol id="i-play" viewBox="0 0 16 16"><path d="M4 2.5v11l9-5.5z"/></symbol>
<symbol id="i-stop" viewBox="0 0 16 16"><rect x="3.5" y="3.5" width="9" height="9"/></symbol>
<symbol id="i-rec" viewBox="0 0 16 16"><circle cx="8" cy="8" r="5"/></symbol>
<symbol id="i-start" viewBox="0 0 16 16"><path d="M3 3h2v10H3zM13 3v10L6 8z"/></symbol>
<symbol id="i-snap" viewBox="0 0 16 16"><path d="M3 2h3v6a2 2 0 0 0 4 0V2h3v6A5 5 0 0 1 3 8zm0 0h3v2H3zm7 0h3v2h-3z" fill-rule="evenodd"/></symbol>
<symbol id="i-plus" viewBox="0 0 16 16"><path d="M7.2 3h1.6v4.2H13v1.6H8.8V13H7.2V8.8H3V7.2h4.2z"/></symbol>
<symbol id="i-pointer" viewBox="0 0 16 16"><path d="M4 1.5v12l3-3 2 4.5 1.8-.8-2-4.4H13z"/></symbol>
<symbol id="i-split" viewBox="0 0 16 16"><path d="M7.3 1h1.4v14H7.3zM2 5l4 3-4 3zm12 0v6l-4-3z"/></symbol>
<symbol id="i-pencil" viewBox="0 0 16 16"><path d="M11.5 1.8l2.7 2.7-8 8L2.5 13.5l1-3.7zM10.4 4.3L4.6 10.1l1.3 1.3 5.8-5.8z" fill-rule="evenodd"/></symbol>
<symbol id="i-eraser" viewBox="0 0 16 16"><path d="M9.6 2.2l4.2 4.2-6 6H4.6L2.2 10zM3.9 10l1.4 1.4h1.8l1.2-1.2-2.5-2.5zM9 13h5v1.2H9z" fill-rule="evenodd"/></symbol>
<symbol id="i-speaker" viewBox="0 0 16 16"><path d="M2 6h2.5L8 3v10L4.5 10H2zM10 5.2a4 4 0 0 1 0 5.6l-.9-.9a2.7 2.7 0 0 0 0-3.8zM11.9 3.3a6.6 6.6 0 0 1 0 9.4l-.9-.9a5.3 5.3 0 0 0 0-7.6z"/></symbol>
<symbol id="i-max" viewBox="0 0 16 16"><path d="M2 2h5v1.6H3.6V7H2zM14 14H9v-1.6h3.4V9H14zM2 14V9h1.6v3.4H7V14zM14 2v5h-1.6V3.6H9V2z"/></symbol>
<symbol id="i-close" viewBox="0 0 16 16"><path d="M3.4 2.3L8 6.9l4.6-4.6 1.1 1.1L9.1 8l4.6 4.6-1.1 1.1L8 9.1l-4.6 4.6-1.1-1.1L6.9 8 2.3 3.4z"/></symbol>
<symbol id="i-window" viewBox="0 0 16 16"><path d="M2 3h12v10H2zm1.5 3.2v5.3h9V6.2z" fill-rule="evenodd"/></symbol>
</defs></svg>'''

CSS = r'''
/* ---------- Mockup scaffolding only (mk-): not part of the design ---------- */
html, body { margin: 0; background: #060606; }
body { padding: 20px 0 80px; }
section { width: 1440px; margin: 0 auto 44px; }
.mk-title { width: 1440px; margin: 0 auto 26px; color: var(--lr-text-2); font-size: 12px; line-height: 1.5; }
.mk-title h1 { margin: 0 0 4px; font-size: 15px; font-weight: 600; color: var(--lr-text-1); }
.mk-h { margin: 0; font-size: 13px; font-weight: 600; color: var(--lr-text-1); }
.mk-h b { display: inline-block; min-width: 18px; height: 18px; line-height: 18px; text-align: center; background: var(--lr-bg-4); border-radius: 2px; margin-right: 6px; }
.mk-p { margin: 4px 0 8px; max-width: 1180px; font-size: 12px; line-height: 1.45; color: var(--lr-text-3); }
.mk-frame { position: relative; width: 1440px; outline: 1px solid #333; background: var(--lr-bg-1); overflow: hidden; }
.mk-frame--over { overflow: visible; }
.mk-sliver { height: 57px; background: var(--lr-bg-1); overflow: hidden; position: relative; }
.mk-sliver__in { display: flex; height: 100%; opacity: .45; align-items: flex-end; }
.mk-sliver--bar { height: 32px; } .mk-sliver--bar > * { opacity: .45; }
.mk-sliver__heads { width: 240px; flex: none; background: var(--lr-bg-2); border-right: 1px solid var(--lr-line); }
.mk-sliver__heads .lr-strip--row { height: 28px; border-top: 1px solid var(--lr-line-soft); border-bottom: 0; }
.mk-sliver__lanes { flex: 1; background: var(--lr-bg-0); }
.mk-lane { height: 28px; border-top: 1px solid var(--lr-line-soft); position: relative; }
.mk-clip { position: absolute; top: 1px; bottom: 1px; background: linear-gradient(var(--lr-id) 10px, color-mix(in srgb, var(--lr-id) 38%, var(--lr-bg-0)) 10px); border-radius: 2px; overflow: hidden; }
.mk-clip b { position: absolute; top: 0; left: 4px; font-size: 9px; line-height: 10px; font-weight: 600; color: var(--lr-text-on-lit); white-space: nowrap; }
.mk-clip.is-sel { outline: 1px solid var(--lr-sel); }
.mk-cols { display: flex; } .mk-mid { flex: 1; min-width: 0; }
.mk-side { width: 264px; flex: none; opacity: .45; } .mk-side:first-child { border-right: 1px solid var(--lr-line); } .mk-side:last-child { border-left: 1px solid var(--lr-line); }
.mk-side__note { padding: 8px; font-size: 11px; color: var(--lr-text-off); }
.mk-sheets { display: flex; gap: 28px; padding: 16px 20px 24px; align-items: flex-start; }
.mk-col { display: flex; flex-direction: column; gap: 6px; align-items: flex-start; }
.mk-col > small, .mk-cu > small { font-size: 11px; color: var(--lr-text-3); }
.mk-cus { display: flex; flex-wrap: wrap; gap: 22px 22px; padding: 16px 20px 24px; align-items: flex-start; }
.mk-cu { display: flex; flex-direction: column; gap: 6px; max-width: 360px; }
.mk-cu > small { max-width: 100%; line-height: 1.35; }
.mk-cu__box { position: relative; background: var(--lr-bg-2); outline: 1px solid var(--lr-line); height: 120px; }
.mk-cu__in { transform: scale(2); transform-origin: 0 0; position: relative; }
.mk-cu__in > .lr-strip__sect { width: 84px; background: var(--lr-bg-2); }

/* ---------- Proposed additions to tokens.css (sl-): the lower zone and its occupants ---------- */
/* Lower zone frame */
.sl-divider { height: 5px; background: var(--lr-bg-3); border-top: 1px solid var(--lr-line); border-bottom: 1px solid var(--lr-line); display: flex; justify-content: center; align-items: center; cursor: row-resize; }
.sl-divider i { width: 28px; height: 1px; background: var(--lr-tick); }
.sl-zone { background: var(--lr-bg-2); }
.sl-zonebar { display: flex; align-items: center; height: var(--lr-h); background: var(--lr-bg-3); border-bottom: 1px solid var(--lr-line); padding-right: var(--lr-s2); box-shadow: inset 0 1px 0 var(--lr-sel); }
.sl-zonebar .lr-tab:first-child { border-left: 0; }
.sl-tabkey { margin-left: 6px; font-size: var(--lr-fs-scale); color: var(--lr-text-off); }
.lr-tab.is-current .sl-tabkey { color: var(--lr-text-3); }
.sl-ctx { display: flex; align-items: center; gap: var(--lr-s3); padding-left: var(--lr-s5); font-size: var(--lr-fs-s); white-space: nowrap; }
.sl-ctx__id { width: 3px; height: 12px; }
.sl-zonebar .lr-btn { height: var(--lr-h-s); min-width: var(--lr-h-s); font-size: var(--lr-fs-s); }
.sl-zonebar .lr-btn--icon { width: var(--lr-h-s); }
.sl-zonebar .lr-sep { margin: 0 var(--lr-s2) 0 var(--lr-s3); }
.sl-zb.is-on { background: var(--lr-lit); color: var(--lr-text-on-lit); }
.sl-el { overflow: hidden; text-overflow: ellipsis; min-width: 0; white-space: nowrap; }

/* Mixer */
.sl-strips { display: flex; align-items: stretch; background: var(--lr-bg-1); overflow: hidden; }
.sl-strips > .lr-strip:first-child { border-left: 0; }
.sl-gap { background: var(--lr-bg-1); }
.sl-src { display: flex; justify-content: space-between; align-items: center; height: 18px; padding: 0 var(--lr-s2); border-top: 3px solid var(--lr-id); border-bottom: 1px solid var(--lr-line-soft); font-size: var(--lr-fs-scale); color: var(--lr-text-2); white-space: nowrap; overflow: hidden; }
.lr-strip--narrow .sl-src { justify-content: center; }
.sl-chv { display: inline-block; margin-right: 3px; }
.sl-inst { background: var(--lr-bg-3); color: var(--lr-text-2); } .sl-inst::before { background: var(--lr-text-off); }
.sl-fixedout { height: var(--lr-h-s); line-height: var(--lr-h-s); padding: 0 var(--lr-s2); font-size: var(--lr-fs-s); color: var(--lr-text-3); white-space: nowrap; }
.sl-btns3 { grid-template-columns: repeat(3, 17px) !important; }
.sl-auto { position: absolute; left: 50%; top: -7px; width: 6px; height: 4px; margin-left: -3px; background: var(--lr-bg-0); }
.sl-auto.is-on { background: var(--lr-lit); }
.sl-inf { box-shadow: inset 0 -2px 0 var(--lr-tick); }
.sl-folderstrip { background: var(--lr-bg-3); }
.lr-slot .sl-el { flex: 1 1 auto; }
/* send row: same component, plus a bright edge on the level bar so there is something to take hold of */
.sl-send { background: linear-gradient(90deg, var(--lr-bg-5) calc(var(--pos, 0) * 100% - 1px), var(--lr-text-3) calc(var(--pos, 0) * 100% - 1px), var(--lr-text-3) calc(var(--pos, 0) * 100%), var(--lr-bg-1) 0); }
.sl-send.is-hover { background: linear-gradient(90deg, var(--lr-bg-5) calc(var(--pos, 0) * 100% - 2px), var(--lr-text-1) calc(var(--pos, 0) * 100% - 2px), var(--lr-text-1) calc(var(--pos, 0) * 100%), var(--lr-bg-2) 0); }
.sl-send.is-drag { outline: 1px solid var(--lr-sel); outline-offset: -1px; background: linear-gradient(90deg, var(--lr-bg-5) calc(var(--pos, 0) * 100% - 2px), var(--lr-text-1) calc(var(--pos, 0) * 100% - 2px), var(--lr-text-1) calc(var(--pos, 0) * 100%), var(--lr-bg-2) 0); }
.sl-send.is-type { padding: 0; background: none; }
.lr-slot.is-open, .lr-select.is-open { outline: 1px solid var(--lr-sel); outline-offset: -1px; color: var(--lr-text-1); }
.sl-minimenu { position: absolute; left: 3px; min-width: 0; font-size: var(--lr-fs-s); z-index: 2; }
.sl-minimenu .lr-menu__item { height: var(--lr-h-s); padding-right: var(--lr-s4); font-size: var(--lr-fs-s); }
.sl-minimenu .lr-menu__item.is-checked::before { top: 5px; }
.sl-minimenu .lr-menu__key { font-size: var(--lr-fs-scale); padding-left: 12px; }

.lr-strip .lr-select--s, .mk-cu__in .lr-select--s { gap: 1px; padding: 0 3px 0 2px; }
.lr-strip__read .lr-field--readout { font-size: var(--lr-fs-scale); padding: 0 1px; }
.lr-strip__read .lr-field__unit { margin-left: 2px; }
.lr-strip--narrow .lr-plate { min-height: 0; height: 31px; padding: 2px 2px 3px 3px; }
.lr-strip--narrow .lr-plate__name { white-space: normal; font-size: var(--lr-fs-scale); line-height: 12px; max-height: 24px; text-overflow: clip; }
/* Editor */
.sl-edbar { height: 26px; background: var(--lr-bg-2); border-bottom: 1px solid var(--lr-line); padding-left: var(--lr-s3); }
.sl-ed { display: flex; background: var(--lr-bg-2); }
.sl-ed__left { width: 240px; flex: none; display: flex; border-right: 1px solid var(--lr-line); }
.sl-ed__left--wide .sl-info { flex: 1; border-right: 0; }
.sl-info { width: 170px; flex: none; padding: var(--lr-s3) var(--lr-s3) 0 var(--lr-s4); border-right: 1px solid var(--lr-line); overflow: hidden; }
.sl-info .lr-row { min-height: 20px; margin: 0; gap: var(--lr-s2); white-space: nowrap; }
.sl-info .lr-row > label { flex: 0 0 62px; }
.sl-ed__left--wide .lr-row > label { flex-basis: 70px; }
.sl-info__sep { height: 1px; background: var(--lr-line-soft); margin: 4px -6px 4px -8px; }
.sl-keys { flex: 1; }
.sl-key { height: 14px; background: var(--lr-lit); border-bottom: 1px solid var(--lr-text-3); font-size: 9px; line-height: 13px; font-weight: 600; color: var(--lr-text-on-lit); text-align: right; padding-right: 4px; }
.sl-key.is-black { background: linear-gradient(90deg, var(--lr-bg-0) 62%, var(--lr-lit) 62%); border-bottom-color: var(--lr-bg-0); color: var(--lr-text-on-lit); }
.sl-key.is-root { box-shadow: inset 3px 0 0 var(--lr-text-on-lit); }
.sl-ed__main { flex: 1; min-width: 0; position: relative; overflow: hidden; }
.sl-ruler { position: relative; height: 15px; background: var(--lr-bg-3); border-bottom: 1px solid var(--lr-line); font-size: var(--lr-fs-scale); color: var(--lr-text-3);
  background-image: linear-gradient(90deg, var(--lr-tick) 1px, transparent 1px), linear-gradient(90deg, var(--lr-bg-5) 1px, transparent 1px); background-size: 280px 100%, 70px 5px; background-position: 60px 0, 60px 100%; background-repeat: repeat-x; }
.sl-ruler span { position: absolute; top: 1px; line-height: 12px; }
.sl-ruler--blank { background-image: none; }
.sl-grid { position: relative; background: var(--lr-bg-0); overflow: hidden; }
.sl-prow { height: 14px; border-bottom: 1px solid rgba(255,255,255,.025); }
.sl-prow.is-out { background: rgba(0,0,0,.42); }
.sl-prow.is-root { border-bottom-color: var(--lr-bg-5); }
.sl-prow--d { height: 16px; border-bottom: 1px solid var(--lr-bg-2); } .sl-prow--d.is-out { background: rgba(255,255,255,.022); }
.sl-gridlines { position: absolute; inset: 0; pointer-events: none;
  background-image: linear-gradient(90deg, var(--lr-tick) 1px, transparent 1px), linear-gradient(90deg, var(--lr-bg-4) 1px, transparent 1px), linear-gradient(90deg, var(--lr-bg-2) 1px, transparent 1px);
  background-size: 280px 100%, 70px 100%, 17.5px 100%; background-position: 60px 0; opacity: .8; }
.sl-gridlines--beats { background-image: linear-gradient(90deg, var(--lr-tick) 1px, transparent 1px), linear-gradient(90deg, var(--lr-bg-4) 1px, transparent 1px); background-size: 280px 100%, 70px 100%; }
.sl-outside { position: absolute; top: 0; bottom: 0; background: rgba(0,0,0,.45); z-index: 1; }
.sl-note { position: absolute; height: 13px; border-radius: 1px; background: color-mix(in srgb, var(--lr-id) calc(34% + var(--v) * 66%), var(--lr-bg-0)); box-shadow: inset 0 0 0 1px rgba(0,0,0,.35); }
.sl-note.is-sel { box-shadow: inset 0 0 0 1px var(--lr-sel), 0 0 0 1px var(--lr-sel); z-index: 2; }
.sl-band { position: absolute; background: var(--lr-sel-fill); border: 1px solid var(--lr-sel); z-index: 2; }
.sl-playhead { position: absolute; top: 0; bottom: 0; width: 1px; background: var(--lr-text-1); z-index: 3; }
.sl-hit { position: absolute; width: 5px; margin-left: -1px; background: color-mix(in srgb, var(--lr-id) calc(30% + var(--v) * 70%), var(--lr-bg-0)); }
.sl-hit.is-sel { box-shadow: 0 0 0 1px var(--lr-sel); z-index: 2; }
.sl-pieces { width: 0; }
.sl-ed__left:has(+ .sl-pieces) { width: 96px; } .sl-ed__left:has(+ .sl-pieces) .sl-info { width: 95px; border-right: 0; }
.sl-ed__left:has(+ .sl-pieces) .lr-row { flex-direction: column; align-items: flex-start; gap: 0; min-height: 0; margin-bottom: 3px; } .sl-ed__left:has(+ .sl-pieces) .lr-row > label { flex: none; }
.sl-pieces { width: 144px; flex: none; border-right: 1px solid var(--lr-line); }
.sl-piece { display: flex; justify-content: space-between; align-items: center; height: 16px; padding: 0 6px 0 8px; font-size: var(--lr-fs-s); color: var(--lr-text-1); border-bottom: 1px solid var(--lr-line-soft); background: var(--lr-bg-2); white-space: nowrap; }
.sl-piece.is-alt { background: var(--lr-bg-3); } .sl-piece .lr-t3 { font-size: var(--lr-fs-scale); }
.sl-lane { display: flex; border-top: 1px solid var(--lr-line); }
.sl-lane__head { width: 240px; flex: none; display: flex; align-items: flex-start; gap: 4px; padding: 3px 0 0 8px; font-size: var(--lr-fs-s); color: var(--lr-text-2); background: var(--lr-bg-2); border-right: 1px solid var(--lr-line); }
.sl-lane__head > .lr-t3 { padding-right: 6px; padding-top: 1px; }
.sl-lane__body { flex: 1; position: relative; background: var(--lr-bg-0); overflow: hidden; }
.sl-stem { position: absolute; bottom: 0; width: 1px; background: color-mix(in srgb, var(--lr-id) 80%, var(--lr-text-1)); }
.sl-stem::after { content: ""; position: absolute; left: -2px; top: -2px; width: 5px; height: 5px; background: inherit; }
.sl-stem.is-sel { background: var(--lr-sel); z-index: 2; }
.sl-cc { position: absolute; left: 0; top: 0; } .sl-cc path { fill: color-mix(in srgb, var(--lr-id) 45%, var(--lr-bg-0)); stroke: var(--lr-id); stroke-width: 1; }
.sl-choke { position: absolute; top: 5px; width: 7px; height: 7px; margin-left: -3px; background: var(--lr-id); transform: rotate(45deg); }
.sl-choke.is-off { background: none; box-shadow: inset 0 0 0 1px var(--lr-id); }
.sl-grid--audio { background: var(--lr-bg-0); }
.sl-wave { position: absolute; left: 0; top: 0; z-index: 1; }
.sl-wave__clip { fill: color-mix(in srgb, var(--lr-id) 16%, var(--lr-bg-0)); }
.sl-wave__w { fill: var(--lr-id); } .sl-wave__zero { stroke: var(--lr-id); stroke-width: 1; opacity: .5; }
.sl-wave__fadefill { fill: var(--lr-bg-0); opacity: .62; } .sl-wave__fade { fill: none; stroke: var(--lr-text-1); stroke-width: 1; }
.sl-wave__gain { stroke: var(--lr-text-1); stroke-width: 1; opacity: .8; } .sl-wave__h { fill: var(--lr-text-1); stroke: var(--lr-bg-0); stroke-width: 1; }
.sl-gaintag { position: absolute; z-index: 2; font-size: var(--lr-fs-scale); color: var(--lr-text-1); background: var(--lr-bg-0); padding: 1px 4px; border-radius: var(--lr-r); }

/* Effects */
.sl-fx { display: flex; height: 236px; background: var(--lr-bg-1); }
.sl-fxleft { flex-direction: column; background: var(--lr-bg-2); }
.sl-fxleft .sl-info { width: auto; flex: none; }
.sl-fxleft__btns { display: flex; gap: var(--lr-s2); padding: 4px 8px; }
.sl-chain { display: flex; flex: 1; min-width: 0; align-items: stretch; }
.sl-in { width: 26px; flex: none; background: var(--lr-bg-2); border-right: 1px solid var(--lr-line); display: flex; align-items: center; justify-content: center; font-size: var(--lr-fs-scale); color: var(--lr-text-3); }
.sl-dev { flex: none; display: flex; flex-direction: column; background: var(--lr-bg-2); border-right: 1px solid var(--lr-line); min-width: 0; }
.sl-dev__head { display: flex; align-items: center; gap: var(--lr-s2); height: var(--lr-h); padding: 0 2px 0 4px; background: var(--lr-bg-3); border-bottom: 1px solid var(--lr-line); flex: none; }
.sl-dev__head .lr-btn { height: var(--lr-h-s); width: var(--lr-h-s); min-width: 0; }
.sl-grip { width: 6px; height: 10px; flex: none; background-image: radial-gradient(circle, var(--lr-tick) 1px, transparent 1.2px); background-size: 3px 3px; cursor: grab; }
.sl-power { width: 10px; height: 10px; border-radius: 50%; flex: none; background: var(--lr-bg-0); border: 1px solid var(--lr-line-ctl); box-shadow: inset 0 0 0 2px var(--lr-bg-0); }
.sl-power.is-on { background: var(--lr-mon); }
.sl-dev__name { font-size: var(--lr-fs-m); font-weight: var(--lr-fw-bold); color: var(--lr-text-1); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.sl-dev__name .lr-t3 { font-weight: var(--lr-fw); margin-right: 2px; }
.sl-dev__sub { display: flex; align-items: center; justify-content: space-between; gap: var(--lr-s3); height: 24px; padding: 0 6px 0 4px; border-bottom: 1px solid var(--lr-line-soft); font-size: var(--lr-fs-scale); white-space: nowrap; flex: none; }
.sl-preset { flex: 0 1 150px; background: var(--lr-bg-3); }
.sl-dev__body { flex: 1; padding: 4px; min-height: 0; overflow: hidden; }
.sl-dev__foot { display: flex; justify-content: space-between; height: 18px; line-height: 18px; padding: 0 6px; border-top: 1px solid var(--lr-line-soft); font-size: var(--lr-fs-scale); color: var(--lr-text-3); flex: none; }
.sl-dev.is-off .sl-dev__name, .sl-dev.is-off .sl-params, .sl-dev.is-off .sl-more, .sl-dev.is-off .sl-preset { opacity: .45; }
.sl-dev--folded { width: 26px; } .sl-dev--folded .sl-dev__head { justify-content: center; padding: 0; }
.sl-dev__vname { flex: 1; position: relative; }
.sl-dev__vname > span { position: absolute; left: 13px; top: 8px; transform-origin: 0 0; transform: rotate(90deg) translateY(-50%); white-space: nowrap; font-size: var(--lr-fs-m); font-weight: var(--lr-fw-bold); color: var(--lr-text-1); line-height: 1; }
.sl-dev__vname .lr-t3 { font-weight: var(--lr-fw); }
.sl-dev__msg { display: flex; flex-direction: column; gap: 8px; padding: 8px; font-size: var(--lr-fs-s); line-height: 1.4; color: var(--lr-text-2); }
.sl-params { display: grid; grid-template-columns: 1fr; gap: 1px; }
.sl-params--2 { grid-template-columns: 1fr 1fr; column-gap: 4px; }
.sl-param { display: flex; justify-content: space-between; align-items: center; gap: 6px; height: 17px; padding: 0 4px; font-size: var(--lr-fs-scale); color: var(--lr-text-2); white-space: nowrap; border-radius: var(--lr-r);
  background: linear-gradient(90deg, var(--lr-bg-4) calc(var(--pos, 0) * 100% - 1px), var(--lr-tick) calc(var(--pos, 0) * 100% - 1px), var(--lr-tick) calc(var(--pos, 0) * 100%), var(--lr-bg-0) 0); }
.sl-param.is-choice { background: var(--lr-bg-4); }
.sl-param.is-choice::after { content: ""; border-top: 4px solid var(--lr-text-3); border-left: 3px solid transparent; border-right: 3px solid transparent; margin-left: -2px; }
.sl-param.is-choice > span:first-child { flex: 1; }
.sl-more { font-size: var(--lr-fs-scale); color: var(--lr-text-3); padding: 5px 4px 0; white-space: nowrap; }
.sl-eq { background: var(--lr-bg-0); margin-bottom: 4px; } .sl-eq path { fill: none; stroke: var(--lr-text-1); stroke-width: 1.25; } .sl-eq__z { stroke: var(--lr-tick); } .sl-eq__g { stroke: var(--lr-bg-4); }
.sl-gr { display: flex; align-items: center; gap: 6px; padding: 8px 4px 0; font-size: var(--lr-fs-scale); color: var(--lr-text-3); white-space: nowrap; }
.sl-gr__bar { flex: 1; height: 5px; background: var(--lr-bg-0); display: flex; justify-content: flex-end; } .sl-gr__bar i { background: var(--lr-text-2); }
.sl-drop { width: 2px; margin: 0 -1px; background: var(--lr-sel); z-index: 2; flex: none; }
.sl-add { width: 118px; flex: none; display: flex; flex-direction: column; align-items: flex-start; gap: 8px; padding: 8px; font-size: var(--lr-fs-s); line-height: 1.35; border-right: 1px solid var(--lr-line-soft); }
.sl-end { flex: 1; display: flex; flex-direction: column; gap: 4px; padding: 8px; font-size: var(--lr-fs-s); white-space: nowrap; }
.sl-end__row { display: flex; align-items: center; gap: 6px; } .sl-end__row .lr-t3 { width: 26px; }
.sl-picker { position: absolute; left: 808px; top: 26px; width: 452px; height: 300px; display: flex; flex-direction: column; z-index: 10; }
.sl-picker__head { display: flex; gap: var(--lr-s3); padding: var(--lr-s3); border-bottom: 1px solid var(--lr-line); }
.sl-picker__body { flex: 1; display: flex; min-height: 0; }
.sl-picker__types { width: 128px; background: var(--lr-bg-1); border-right: 1px solid var(--lr-line); padding: 2px 0; overflow: hidden; }
.sl-picker__list { flex: 1; overflow: hidden; padding: 2px 0; }
.sl-picker .lr-list__item { height: 20px; font-size: var(--lr-fs-s); }
.sl-picker .lr-menu__title { padding-left: var(--lr-s4); font-weight: var(--lr-fw-bold); }
.sl-picker__foot { display: flex; align-items: center; gap: var(--lr-s5); height: var(--lr-h); padding: 0 var(--lr-s4); background: var(--lr-bg-3); border-top: 1px solid var(--lr-line); font-size: var(--lr-fs-s); }

/* Sheets and settings */
.sl-sheet { border-top: 0; border-radius: 0 0 var(--lr-r-l) var(--lr-r-l); }
.sl-sheet__body { padding: var(--lr-s5) var(--lr-s6) var(--lr-s4); }
.sl-sheet__body .lr-row + .lr-row { margin-top: var(--lr-s2); }
.sl-sheet__sep { height: 1px; background: var(--lr-line-soft); margin: var(--lr-s4) calc(-1 * var(--lr-s6)); }
.sl-sheet__foot { display: flex; gap: var(--lr-s3); padding: var(--lr-s4) var(--lr-s6) var(--lr-s5); }
.sl-sheet__text { color: var(--lr-text-2); line-height: 1.45; }
.sl-sheet__err { display: flex; align-items: center; gap: var(--lr-s3); margin: var(--lr-s3) 0 0 102px; font-size: var(--lr-fs-s); color: var(--lr-text-1); }
.sl-path { direction: ltr; }
.sl-progress { height: 6px; background: var(--lr-bg-0); border: 1px solid var(--lr-line-soft); margin: var(--lr-s3) 0; } .sl-progress i { display: block; height: 100%; background: var(--lr-lit); }
.sl-settings { width: 680px; }
.sl-settings__body { display: flex; }
.sl-settings__nav { width: 150px; background: var(--lr-bg-1); border-right: 1px solid var(--lr-line); padding: 4px 0; }
.sl-settings__page { flex: 1; padding: 10px 16px 16px; min-width: 0; }
.sl-settings__page .lr-row > label { flex-basis: 110px; }
.sl-settings__h { border-bottom: 1px solid var(--lr-line-soft); margin-bottom: 6px; }
.sl-settings__hint { font-size: var(--lr-fs-s); color: var(--lr-text-3); margin: 4px 0 10px 116px; line-height: 1.4; }
.sl-sch { display: grid; grid-template-columns: 138px repeat(6, 48px) 1fr; align-items: center; height: 24px; padding: 0 6px 0 22px; position: relative; color: var(--lr-text-1); border-bottom: 1px solid var(--lr-line-soft); }
.sl-sch > span { display: flex; justify-content: center; } .sl-sch > span.sl-sch__name { justify-content: flex-start; }
.sl-sch i { width: 36px; height: 10px; }
.sl-sch__two { justify-content: flex-end !important; gap: 4px; } .sl-sch__two i { width: 18px; }
.sl-sch--head { height: 18px; font-size: var(--lr-fs-scale); color: var(--lr-text-3); } .sl-sch--head > span:first-child { justify-content: flex-start; }
.sl-sch.is-selected { background: var(--lr-sel-row); box-shadow: inset 0 0 0 1px var(--lr-sel); }
.sl-sch.is-selected::before { content: ""; position: absolute; left: 8px; top: 8px; width: 7px; height: 4px; border-left: 1.5px solid var(--lr-text-1); border-bottom: 1.5px solid var(--lr-text-1); transform: rotate(-45deg); }
.sl-prev { border: 1px solid var(--lr-line); background: var(--lr-bg-0); }
.sl-prev__row { display: flex; height: 18px; border-bottom: 1px solid var(--lr-line-soft); } .sl-prev__row:last-child { border-bottom: 0; }
.sl-prev__head { width: 170px; flex: none; display: flex; gap: 6px; align-items: center; padding-left: 6px; border-left: 3px solid var(--lr-id); background: var(--lr-bg-2); font-size: var(--lr-fs-s); color: var(--lr-text-3); border-right: 1px solid var(--lr-line); }
.sl-prev__head b { color: var(--lr-text-1); font-weight: var(--lr-fw-bold); }
.sl-prev__lane { flex: 1; position: relative; } .sl-prev__lane i { position: absolute; top: 2px; bottom: 2px; background: color-mix(in srgb, var(--lr-id) 38%, var(--lr-bg-0)); border-top: 4px solid var(--lr-id); border-radius: 1px; }
.lr-btn--danger-default { }
:root { --sl-id-out: var(--lr-text-2); }
'''

html = ('<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<title>Live Room: Studio lower zone and sheets</title>\n<link rel="stylesheet" href="tokens.css">\n<style>' + CSS + '</style>\n</head>\n<body class="lr">\n' + ICONS +
        '\n<div class="mk-title"><h1>Studio: lower zone (Mixer / Editor / Effects) and sheets</h1>Static mockups for Design/06-studio-lower.md. Each frame is 1440 px wide; the dimmed band above a lower zone is the timeline (owned by studio.html) for context only. Classes starting lr- are the shared components from tokens.css, unchanged. Classes starting sl- are new pieces proposed for tokens.css. Classes starting mk- are scaffolding.</div>\n' +
        '\n'.join(sections) + '\n</body>\n</html>\n')
open(OUT, 'w').write(html)
print(len(html))
