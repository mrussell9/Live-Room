#!/usr/bin/env python3
"""Writes ../rig-screen.html: an interactive mockup of a player's own screen sliding in over the room, instead of the camera
going down to the pedals. Run: python3 build_rig_screen.py   (macOS: pictures are made small with sips)

The page is rig_screen.css and rig_screen.js (beside this file) with the data below put in. Nothing is typed twice:
  pedals' sizes, the place of every knob, switch, lamp and printed word   build-art/live/boards.json
  which parameter each is, its steps                                     build-art/live/controls.json, controls_more.json
  what a knob reads, low, middle and high                                 docs/plugin-pedals.md 8.3
  colours of the drawn stand-ins and of the words                         art/pedal_shapes.py (read, not imported)
  the pictures                                                            build-art/rig-mockup/ (art/rig_pictures.py), if there
Where a picture is missing a plain drawn stand-in takes its place, at the same millimetres."""
import json, os, re, struct, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
MOCK = os.path.join(HERE, '..')
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
ART = os.environ.get('RIG_PICTURES') or os.path.join(REPO, 'build-art', 'rig-mockup')
IMG = os.path.join(MOCK, 'img', 'rig')
os.makedirs(IMG, exist_ok=True)


def load(*p):
    with open(os.path.join(REPO, *p), encoding='utf-8') as f:
        return json.load(f)


def text(*p):
    with open(os.path.join(REPO, *p), encoding='utf-8') as f:
        return f.read()


def picture(name, biggest):
    """A reduced copy of one of the artist's pictures in img/rig; returns its address for the page, or None."""
    src = os.path.join(ART, name)
    if not name or not os.path.exists(src):
        return None
    out = os.path.splitext(name)[0] + '.avif'
    dst = os.path.join(IMG, out)
    if not os.path.exists(dst) or os.path.getmtime(dst) < os.path.getmtime(src):
        with open(src, 'rb') as f:
            w, h = struct.unpack('>II', f.read(24)[16:24])
        k = min(1, biggest / max(w, h))
        even = lambda n: str(max(2, round(n * k / 2) * 2))     # Chromium draws nothing for one of these with an odd side
        subprocess.run(['sips', '-s', 'format', 'avif', '-s', 'formatOptions', '70', '-z', even(h), even(w), src, '--out', dst], check=True, stdout=subprocess.DEVNULL)
    return 'img/rig/' + out


# ------------------------------------------------------------------- what a knob reads (docs/plugin-pedals.md 8.3)
def ranges():
    doc = text('docs', 'plugin-pedals.md')
    doc = doc[doc.index('### 8.3'):doc.index('### 8.4')]
    out, name = {}, None
    for line in doc.splitlines():
        if line.startswith('#### '):
            name = {'Arch': 'nolly', 'Tone': 'toneking', 'Dark': 'darkglass'}[line[5:9]]
        m = re.match(r'\|[^|]*\|[^|]*\|[^|]*\| `([^`]+)` \| `([^`]+)` to `([^`]+)` \(middle `([^`]+)`\)', line)
        if m:
            out[(name, m.group(1))] = [m.group(2), m.group(4), m.group(3)]
    return out


RANGES = ranges()

# ------------------------------------------------------------------- the words (Design/03-stage.md R12, with the corrections in docs/plugin-pedals.md 9.6)
FULL = {'COMP': 'Squeeze', 'FBK': 'Feedback', '(low cut)': 'Low cut', '(high cut)': 'High cut', 'PRE DELAY': 'Pre-delay', 'LO MIDS': 'Low mids', 'HI MIDS': 'High mids'}
SAY = {
    'compression': 'Evens out loud and quiet notes.', 'drive': 'How much grit the pedal adds.', 'gain': 'How much grit the pedal adds.',
    'level': 'How loud the sound leaves the pedal.', 'volume': 'How loud the sound leaves the pedal.', 'tone': 'Darker to the left, brighter to the right.',
    'bass': 'How much low end.', 'treble': 'How much high end.', 'low_mids': 'How much of the low middle.', 'high_mids': 'How much of the high middle.',
    'blend': 'How much of the effect is mixed with your untouched sound.', 'mix': 'How much of the effect is mixed with your untouched sound.',
    'time': 'How long until the echo.', 'time_l': 'How long until the left echo.', 'time_r': 'How long until the right echo.',
    'feedback': 'How many times the echo repeats.', 'mod': 'Makes the echoes waver.', 'tape_modulation': 'Makes the echoes waver.',
    'tape_saturation': 'Makes the echoes rougher, like old tape.', 'low_cut': 'Takes low sound out of the effect.', 'high_cut': 'Takes high sound out of the effect.',
    'decay': 'How long the room rings.', 'pre_delay': 'A short gap before the reverb starts.', 'rate': 'How fast it sways.', 'depth': 'How far it sways.',
    'octave_1': 'How loud this lower note is.', 'octave_2': 'How loud this lower note is.', 'dry_level': 'How loud your untouched sound is.',
    'sensitivity': 'How easily playing opens it.', 'range': 'Where the sweep starts.', 'position': 'Where the sweep stands, from heel to toe.',
    'speed': 'Fast clamps down sooner, Slow lets more of the pick through.', 'bright': 'Adds sparkle.', 'sync': 'What the echo keeps time with.',
    'ping_pong': 'Echoes jump from side to side.', 'stereo': 'Spreads it left and right.', 'mode': 'Dual: left and right echo at their own times.',
    'low_mids_at': 'Which part of the low middle the Low mids knob changes.', 'high_mids_at': 'Which part of the high middle the High mids knob changes.',
}
OWN = {   # where one pedal's knob of the same name does something else
    ('autowah', 'attack'): 'How fast it opens.', ('autowah', 'decay'): 'How fast it closes.', ('comp', 'attack'): 'Snappy lets the pick through before it squeezes; Smooth catches it sooner.',
    ('preamp', 'master'): 'How loud the whole preamp is.', ('preamp', 'level'): 'How loud the distorted sound is, before it is blended.',
    ('preamp', 'attack'): 'How much of the string\'s bite goes into the distortion.', ('preamp', 'grunt'): 'How much low end goes into the distortion.',
}
TITLE = {'comp': 'Compressor', 'od1': 'Overdrive 1', 'od2': 'Overdrive 2', 'wah': 'Wah', 'chorus': 'Chorus', 'delay': 'Delay', 'delay1': 'Delay 1', 'delay2': 'Delay 2',
         'reverb': 'Reverb', 'autowah': 'Auto-wah', 'octaver': 'Octaver', 'fuzz': 'Fuzz', 'preamp': 'Preamp'}
DOES = {'comp': 'Evens out loud and quiet notes.', 'od1': 'Adds grit.', 'od2': 'Adds grit.', 'fuzz': 'Adds thick, rough grit.', 'wah': 'Sweeps the tone as the foot rocks.', 'autowah': 'Sweeps the tone as you play.',
        'chorus': 'Makes one sound like several.', 'delay': 'Echoes what you play.', 'delay1': 'Echoes what you play.', 'delay2': 'Echoes what you play.', 'reverb': 'Puts the sound in a room.',
        'octaver': 'Adds lower notes under yours.', 'preamp': 'Shapes the bass, with grit on its own switch.'}
ROWS = {'toneking': ('Pre FX Section Active', 'Post FX Section Active'), 'nolly': ('Active Pre FX Section', 'Active Post FX Section'), 'darkglass': ('Pre-FX Section Active', 'Post FX Section Active')}
POST = {'toneking': ('chorus', 'delay', 'reverb'), 'nolly': ('delay2', 'reverb'), 'darkglass': ('chorus', 'delay')}
ON = {'toneking': ('comp', 'od1', 'delay', 'reverb'), 'nolly': ('comp', 'od1', 'reverb'), 'darkglass': ('comp', 'preamp', 'chorus')}     # as the mockup begins


def looks():
    """The stand-ins' colours and the printed words' colour, read out of art/pedal_shapes.py."""
    src, out, family = text('art', 'pedal_shapes.py'), {}, None
    for line in src.splitlines():
        m = re.match(r'    "(nolly|toneking|darkglass)": dict\(style', line)
        if m:
            family = m.group(1)
        m = re.match(r'        dict\(id="(\w+)", name="([^"]+)"', line)
        if m and family:
            get = lambda k: (re.search(k + r'="(#[0-9A-Fa-f]{6})"', line) or [None, None])[1]
            out[(family, m.group(1))] = dict(name=m.group(2), top=get('top'), rim=get('rim'), ink=get('ink'))
    return out


LOOKS = looks()


def lamps(family, pid):
    """Where a pedal's lamps stand: as art/pedal_shapes.py puts them (boards.json lists only what can be clicked)."""
    two = {('toneking', 'delay'): (41.5, 93.5), ('nolly', 'delay2'): (31.0, 78.5), ('darkglass', 'delay'): (34.5, 91.5), ('darkglass', 'preamp'): (47.0, 72.5)}
    if (family, pid) in two:
        x, y = two[(family, pid)]
        return [(-x, y), (x, y)]
    return [{'nolly': (0, 61.5), 'toneking': (14.5, 94.5), 'darkglass': (-14.5, 84.0)}[family]]


def boards():
    shapes = {b['plugin']: b for b in load('build-art', 'live', 'boards.json')['boards']}
    tk, more = load('build-art', 'live', 'controls.json'), load('build-art', 'live', 'controls_more.json')
    lists = {'toneking': tk['controls'], 'nolly': more['boards']['boards/nolly_board.glb'], 'darkglass': more['boards']['boards/dg_board_b7k.glb']}
    out = {}
    for family, key in (('toneking', 'toneking'), ('nolly', 'nolly'), ('darkglass', 'darkglass:b7k')):
        about = {c['node']: c for c in lists[family]}
        made = os.path.join(ART, key.replace(':', '_') + '.json')
        art = json.load(open(made)) if os.path.exists(made) else None
        art_of = {p['id']: p for p in art['pedals']} if art else {}
        pedals = []
        for p in shapes[key]['pedals']:
            pid = p['pedal']
            look = LOOKS.get((family, pid), dict(name='WAH', top='#1b1b1b', rim='#8a8a8a', ink='#ddd'))
            rec = dict(id=pid, title=TITLE[pid], does=DOES[pid], mm=p['sizeMm'], post=pid in POST[family], controls=[], ink=look['ink'], top=look['top'], rim=look['rim'], on=pid in ON[family],
                       screen=p['readOut']['box'] if p.get('readOut') else None, words=[])
            names = {}
            for w in p['words']:
                names.setdefault(w['of'], w['word'])
                rec['words'].append([w['word'], w['of'], w['x'], w['y'], w['cap'], w['w']])
            counts = {}
            for c in p['controls']:
                a = about[c['node']]
                cid, kind = c['node'].split('.')[-1], c['kind']
                n = counts[kind] = counts.get(kind, -1) + 1
                one = dict(id=cid, kind=kind, x=c['at'][0], y=c['at'][1], param=a['parameter'])
                if kind in ('knob', 'treadle'):
                    printed = names.get('knob %d' % n, 'Position')
                    one.update(reach=c.get('reachMm') or 0, name=FULL.get(printed, printed.capitalize() if printed.isupper() else printed), of='knob %d' % n,
                               say=OWN.get((pid, cid)) or SAY.get(cid, ''), range=RANGES.get((family, a['parameter']), ['0 %', '50 %', '100 %']))
                    one['name'] = {'Time l': 'Time L', 'Time r': 'Time R', 'Dry level': 'Dry level'}.get(one['name'], one['name'])
                    if 'alsoParameter' in a:
                        one['also'] = a['alsoParameter']
                    rest = a['move'].get('restDeg', 0)
                    one['v'] = round(min(.82, max(.16, (150 - rest) / 300)), 3) if kind == 'knob' else .45
                elif kind == 'toggle':
                    one.update(reach=c['reachMm'], name={'low_mids_at': 'Low mids at', 'high_mids_at': 'High mids at', 'mode': 'Stereo mode'}.get(cid, cid.replace('_', ' ').capitalize()), of='toggle %d' % n,
                               say=OWN.get((pid, cid)) or SAY.get(cid, ''), steps=a['steps'], axis=a['move']['axis'], deg=a['move']['stepDeg'], v=a['steps'][0][0])
                elif kind == 'footswitch':
                    one.update(reach=9.0, name={'tap': 'Tap tempo', 'distortion': 'Distortion'}.get(cid, TITLE[pid]), of='footswitch %d' % n, v=1 if pid in ON[family] else 0)
                rec['controls'].append(one)
            if pid != 'wah':
                for i, (x, y) in enumerate(lamps(family, pid)):
                    foot = [c for c in rec['controls'] if c['kind'] == 'footswitch'][i]
                    rec['controls'].append(dict(id='lamp' + str(i), kind='lamp', x=x, y=y, param=foot['param'], row=ROWS[family][1 if rec['post'] else 0] if pid != 'preamp' else 'Preamp Section Active'))
            if pid in art_of:
                r = art_of[pid]
                rec['art'] = dict(plain=picture(r.get('pictureNoWords') or r['picture'].replace('.png', '_nowords.png'), 1200), words=picture(r['picture'], 1500), shadow=picture(r['shadow'], 600),
                                  px=r['picturePx'], box=r['boxPx'], per=art['pxPerMm'])
            pedals.append(rec)
        one = dict(family=family, pedals=pedals, rows=ROWS[family])
        if art:
            k = art['knob']
            one['knob'] = dict(src=picture(k['picture'], 8 * 200), n=k['frames'], cols=k['columns'], rows=k['rows'], mm=k['framePx'][0] / art['pxPerMm'])
            one['lamp'] = dict(src=picture(art['lamp']['on'], 240), mm=art['lamp']['framePx'][0] / art['pxPerMm'])
            stem = key.replace(':', '_') + '_toggle_'
            one['toggle'] = dict(mm=art['toggle']['framePx'][0] / art['pxPerMm'], src={s: picture(stem + s + '.png', 160) for s in ('x+0', 'x+20', 'x-20', 'y+20', 'y-20')})
        out[family] = one
    return out


def amps():
    made = os.path.join(ART, 'amps.json')
    doc = json.load(open(made)) if os.path.exists(made) else {}
    return {k: dict(src=picture(r['picture'], 1400), shadow=picture(r['shadow'], 700), px=r['picturePx'], floor=r['floorPx'], mm=r['sizeMm'], per=r['pxPerMm']) for k, r in doc.items()}


def kit():
    made = next((p for p in (os.path.join(ART, 'kit.json'), os.path.join(ART, 'drums.json')) if os.path.exists(p)), None)
    if not made:
        return None
    r = json.load(open(made))
    r['src'] = picture(r['picture'], 2200)
    return r


DATA = dict(boards=boards(), amps=amps(), kit=kit())
CSS, JS = open(os.path.join(HERE, 'rig_screen.css'), encoding='utf-8').read(), open(os.path.join(HERE, 'rig_screen.js'), encoding='utf-8').read()
stage = open(os.path.join(MOCK, 'stage.html'), encoding='utf-8').read()
ICONS = stage[stage.index('<svg width="0" height="0"'):stage.index('</defs></svg>') + 13]          # the shared icons, as build_stage_views.py takes them

page = ('<!DOCTYPE html>\n<html lang="en"><head><meta charset="utf-8"><title>Live Room: a player\'s own screen</title><link rel="stylesheet" href="tokens.css">\n<style>\n' + CSS +
        '</style></head>\n<body class="lr">' + ICONS + '\n<div id="app"></div>\n<script>const DATA = ' + json.dumps(DATA, separators=(',', ':')).replace('</', '<\\/') + ';</script>\n<script>\n' + JS + '</script>\n</body></html>\n')
with open(os.path.join(MOCK, 'rig-screen.html'), 'w', encoding='utf-8') as f:
    f.write(page)
have = [k for k, b in DATA['boards'].items() if 'knob' in b]
print('rig-screen.html: %d kB; pictures for %s; amps %s; kit %s' % (len(page) // 1024, have or 'no board yet', list(DATA['amps']) or 'none yet', 'yes' if DATA['kit'] else 'not yet'))
