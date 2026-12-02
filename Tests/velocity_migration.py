# Bands kept by older builds held velocity curves inside Superior Drummer's stored settings, or by drum name.
# They are put right once, at launch, in what is stored. Run: python3 Tests/velocity_migration.py
import lr, time, re, sys, os
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else ''))
    if not ok: fails.append(what)
SOFT = [[0, 0], [0.5, 0.25], [1, 1]]; HARD = [[0, 0], [0.5, 0.75], [1, 1]]
shaped = lambda points, vels=(10, 40, 64, 100, 127): [js_curve(points, v) for v in vels]
out = lambda note, vels=(10, 40, 64, 100, 127): [v for n, v in sent([(note, v) for v in vels])]

def inside(text, box, points, rounded=False):
    """Superior Drummer's settings text with that curve on every pad of one drum that is hit: what the phone of an older build wrote"""
    L = text.split('\n'); a = L.index('instbox %d {' % box); b = next(i for i in range(a + 1, len(L)) if L[i].startswith('instbox '))
    controls = {l.split()[1] for l in L[a:b] if l.startswith('alias ') and 'CC' in l}
    res = L[:a]; pad = None; depth = 0; skipping = False
    for line in L[a:b]:
        if pad is None and line.startswith('pad ') and line.endswith('{'): pad = line.split()[1]; depth = 1; res.append(line); continue
        if pad is not None:
            mine = pad not in controls and not pad.endswith('Ctrl')
            if skipping:
                skipping = line != '}'; continue
            if depth == 1 and mine and line in ('curve {', 'veltrafooff'): skipping = line == 'curve {'; continue
            if depth == 1 and line == '}':
                if mine and points: res += ['curve {'] + (['linear 0'] if rounded else []) + ['%d %g %g' % (i, y, x) for i, (x, y) in enumerate(points)] + ['}']
                pad = None; res.append(line); continue
            depth += line.count('{') - line.count('}')
        res.append(line)
    return '\n'.join(res + L[b:])
def curves_inside(box):
    L = drumstate().split('\n'); a = L.index('instbox %d {' % box); b = next(i for i in range(a + 1, len(L)) if L[i].startswith('instbox ')); return sum(1 for l in L[a:b] if l == 'curve {')
def old_form(text): return text.replace(' velocityForm="2"', '')
def snare(): return piece('Snare')

print('=== 1. a band from before Live Room kept curves: one inside Superior Drummer, in the session and in two scenes')
fresh_band(); start(); quiet_band(); load_kit(next(x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets'] if 'Dry Yamaha Rock' in x['name']))
change(a='padDefaults', what='curve', box=-1); box = snare()['box']; clean = drumstate()
writestate(inside(clean, box, HARD), wait=2.5); cmd(a='scene', n=-1, wait=1.0)          # scene 0: another curve than the session's
writestate(inside(clean, box, SOFT), wait=2.5); cmd(a='scene', n=-1, wait=1.0)          # scene 1: the session's curve
kicknote = notes_of('Kick')[0]
before = loudness(38); beforekick = loudness(kicknote, [40, 100])
print('  before: snare', row(before), '| kick', row(beforekick), '| curve blocks inside the plugin on the snare:', curves_inside(box), '| Live Room has', snare()['curve'])
check('saved', saved()); stop(); write_session(old_form(session_text()))
check('the stored band is in the old form', 'velocityForm' not in session_text() and '<Velocity' not in session_text())
stop(); start(); quiet_band(); d = drummap()
check('a copy of the file was kept first', os.path.exists(lr.DATA + '/session.xml.before-velocity'))
check('Live Room now has the curve, for the snare\'s notes', snare()['curve'] == [[0.0, 0.0], [0.5, 0.25], [1.0, 1.0]] and not snare()['differs'], snare()['curve'])
check('and the plugin was started with the kit\'s own (no curve inside, nothing written to it)', curves_inside(box) == 0 and not snare()['inPlugin'] and d['stateWrites'] == 0, 'state writes since launch: %d' % d['stateWrites'])
after = loudness(38); afterkick = loudness(kicknote, [40, 100])
print('  after:  snare', row(after), '| kick', row(afterkick))
check('sounds the same before and after (within 0.6 dB)', max(abs(a - b) for a, b in zip(before + beforekick, after + afterkick)) < 0.6, 'worst %.2f dB' % max(abs(a - b) for a, b in zip(before + beforekick, after + afterkick)))
x = session_text(); check('session.xml: curve by note on the member, none in the scenes, marked as done', 'velocityForm="2"' in x and '<Velocity notes=' in x[:x.index('<Scene')] and '<Velocity' not in x[x.index('<Scene'):])
w = drummap()['stateWrites']; cmd(a='scene', n=1, wait=5.0); d = drummap()
check('recalling the scene that held the same curve: nothing written, nothing inside the plugin, heard once', d['stateWrites'] == w and curves_inside(box) == 0 and out(38) == shaped(SOFT), 'writes %d -> %d, snare sent %s' % (w, d['stateWrites'], out(38)))
again = loudness(38); check('and it sounds as before', max(abs(a - b) for a, b in zip(before, again)) < 0.6, row(again))
cmd(a='scene', n=0, wait=5.0); d = drummap(); s = snare()
check('recalling the scene whose curve differed: its settings were left alone, no write, and the page is told the plugin has a curve too', d['stateWrites'] == w and curves_inside(box) > 0 and s['inPlugin'] and s['curve'] == [[0.0, 0.0], [0.5, 0.25], [1.0, 1.0]], 'curve blocks inside %d, inPlugin %s' % (curves_inside(box), s['inPlugin']))
cmd(a='scene', n=1, wait=5.0); check('saved', saved())
stamp = os.path.getmtime(lr.DATA + '/session.xml.before-velocity'); stop(); start(); quiet_band(); d = drummap()
check('a relaunch does none of it again', os.path.getmtime(lr.DATA + '/session.xml.before-velocity') == stamp and d['stateWrites'] == 0 and snare()['curve'] == [[0.0, 0.0], [0.5, 0.25], [1.0, 1.0]] and out(38) == shaped(SOFT))

print('=== 2. a band from the build that kept curves by drum name')
snarenotes = notes_of('Snare'); change(a='padDefaults', what='curve', box=-1); check('saved', saved()); stop()
x = old_form(session_text()); tag = re.search(r'<Member id="%d"[^>]*>' % lr.DRUMS, x).group(0)
x = x.replace(tag, tag[:-1] + ' velocityImported="1">\n      <Velocity drum="Snare" points="0.0000,0.0000 0.5000,0.7500 1.0000,1.0000"/>'); write_session(x)
os.remove(lr.DATA + '/session.xml.before-velocity')
start(); quiet_band(); x = session_text()
check('the snare\'s curve is now kept for the notes the snare had', snare()['curve'] == [[0.0, 0.0], [0.5, 0.75], [1.0, 1.0]] and all(out(n, (64,)) == [js_curve(HARD, 64)] for n in snarenotes[:3]), re.findall(r'<Velocity[^>]*>', x))
check('rewritten in the new form, with a copy kept', 'drum="Snare"' not in x and 'velocityImported' not in x and 'velocityForm="2"' in x and os.path.exists(lr.DATA + '/session.xml.before-velocity'))

print('=== 3. curves that can\'t be brought over exactly stay inside the plugin, and the page says so')
change(a='padDefaults', what='curve', box=-1); clean = inside(drumstate(), box, None)
for label, text in (('rounded (linear 0)', inside(clean, box, [[0, 0], [0.4, 0.7], [1, 1]], rounded=True)), ('kit preset unknown', inside(clean, box, SOFT).replace('DrumsMixerPresetName "', 'DrumsMixerPresetName "No Such '))):
    writestate(text, wait=2.5); b = loudness(38); check('saved', saved()); stop(); write_session(old_form(session_text())); start(); quiet_band(); s = snare()
    check('%s: left where it was' % label, curves_inside(box) > 0 and s['inPlugin'] and s['curve'] == [[0.0, 0.0], [1.0, 1.0]] and max(abs(a - c) for a, c in zip(b, loudness(38))) < 0.6)

print('=== 4. a saved member from an older build')
writestate(inside(clean, box, SOFT), wait=2.5); owner = next(m['id'] for m in get('/state')['members'] if any(r['id'] == lr.DRUMS for r in m['rig']))
cmd(a='saveMember', owner=owner, wait=2.0); lib = lr.DATA + '/members.xml'; x = open(lib, encoding='utf-8').read()
check('saved to the library', 'SavedMember' in x); open(lib, 'w', encoding='utf-8').write(old_form(x)); stop(); start()
x = open(lib, encoding='utf-8').read()
check('library: curve brought over by note, a copy kept, marked as done', '<Velocity notes=' in x and 'velocityForm="2"' in x and os.path.exists(lib + '.before-velocity'), re.findall(r'<Velocity[^>]*>', x))
stop()
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
