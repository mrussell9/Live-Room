# Velocity curves are kept by Live Room per incoming MIDI note. Run: python3 Tests/velocity_engine.py
import lr, time, re, sys, os
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else ''))
    if not ok: fails.append(what)
SOFT = [[0, 0], [0.5, 0.25], [1, 1]]; HARD = [[0, 0], [0.5, 0.75], [1, 1]]; EVEN = [[0, 0.45], [1, 0.85]]
def shaped(points, vels=(10, 40, 64, 100, 127)): return [js_curve(points, v) for v in vels]
def out(note, vels=(10, 40, 64, 100, 127)): return [v for n, v in sent([(note, v) for v in vels])]

fresh_band(); start(); quiet_band()
names = [x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets']]
kit = lambda part: next(n for n in names if part.lower() in n.lower())
LUDWIGS, AYOTTE, PREMIER, YAMAHA = kit('The Ludwigs'), kit('Ayotte Default'), kit('Premier'), kit('Dry Yamaha Rock')

print('--- no curves: what is played is what the plugin gets')
change(a='padDefaults', what='curve', box=-1)
notes = [(38, 1), (38, 64), (38, 127), (36, 90), (42, 33), (49, 77)]
got = sent_bytes(notes); want = [x for n, v in notes for x in ((0x90, n, v), (0x80, n, 0))]
check('byte-identical with no curves', sorted(got) == sorted(want), '%d messages' % len(got))

print('--- a curve belongs to the pad (the note), whatever the kit calls it:', LUDWIGS, '->', AYOTTE, '->', PREMIER)
load_kit(LUDWIGS)
who = lambda note: [p['label'] for p in drummap()['pieces'] if not p['empty'] and any(note in a['notes'] for a in p['pads'] if not a['control'])]
drum49 = who(49)[0]; tom = 'Rack tom 1'; tomnotes = notes_of(tom)
r = change(a='padCurve', box=piece(drum49)['box'], points=SOFT); r2 = change(a='padCurve', box=piece(tom)['box'], points=HARD)
print('  on %s: note 49 is %s (its notes %s), softer curve; %s is notes %s, harder curve' % (LUDWIGS, drum49, notes_of(drum49), tom, tomnotes))
before49 = out(49); beforetom = {n: out(n) for n in tomnotes}
check('note 49 shaped on the first kit', before49 == shaped(SOFT), before49)
for name in (AYOTTE, PREMIER):
    load_kit(name)
    check('%s: note 49 (now %s) reaches the plugin shaped the same' % (name, who(49)), out(49) == before49, out(49))
    check('%s: the tom pad\'s notes %s (now %s) shaped the same' % (name, tomnotes, [who(n) for n in tomnotes]), all(out(n) == beforetom[n] for n in tomnotes))
    p = [x for x in drummap()['pieces'] if x.get('label') in who(49)][0]
    print('     the page shows for %s: curve %s, some pads differ: %s' % (p['label'], p['curve'], p['differs']))
    other = [x for x in drummap()['pieces'] if not x['empty'] and x['curve'] and x['label'] not in who(49) and x['label'].startswith('Cymbal')][:1]
    for o in other: check('%s: another cymbal (%s, notes %s) is not given that curve' % (name, o['label'], notes_of(o['label'])[:4]), all(out(n, (64,)) == [64] for n in notes_of(o['label'])[:2] if n != 49))

print('--- one drum whose pads differ, and making them the same')
p = next((x for x in drummap()['pieces'] if x.get('differs')), None)
if p is None: print('  (no drum of this kit has pads that differ)')
else:
    r = change(a='padCurve', box=p['box'], points=p['curve']); q = [x for x in drummap()['pieces'] if x['box'] == p['box']][0]
    check('%s: after "give every pad this curve" none differ' % p['label'], not q['differs'] and q['curve'] == p['curve'])

print('--- whole kit is every note, so it holds for any kit; its reset clears everything')
change(a='padCurve', box=-1, points=EVEN); d = drummap()
check('every note has it', d['kitCurve'] == [[0.0, 0.45], [1.0, 0.85]] and not d['kitDiffers'] and [out(n, (64,)) for n in (0, 3, 38, 49, 127)] == [[js_curve(EVEN, 64)]] * 5)
load_kit(YAMAHA); check('still every drum after another kit', all(x['curve'] == [[0.0, 0.45], [1.0, 0.85]] for x in drummap()['pieces'] if x['curve']))
change(a='padDefaults', what='curve', box=-1); d = drummap()
check('reset clears all', d['kitCurve'] == [[0.0, 1.0 * 0], [1.0, 1.0]] and out(38, (64,)) == [64] and out(49, (64,)) == [64])
hat = piece('Hi-hat'); check('the hi-hat pedal (a controller) is not in the notes shaped', all(a['control'] is False or not a['notes'] for a in hat['pads']))

print('--- the earlier loudness table (kit %s, snare, velocities %s)' % (YAMAHA, VELS))
REF = {'straight': [-44.1, -42.4, -31.3, -25.6, -21.2, -17.8, -10.6], 'softer': [-49.5, -45.8, -42.3, -38.3, -25.9, -19.9, -10.7],
       'harder': [-43.9, -38.3, -25.6, -19.3, -17.6, -16.8, -10.5], 'even': [-25.4, -25.0, -22.7, -21.1, -19.5, -18.4, -17.0]}
snare = piece('Snare')['box']; straight = loudness(38); offset = sum(a - b for a, b in zip(straight, REF['straight'])) / len(straight)
print('  straight  ', row(straight), ' (reference %s; this band plays %.1f dB from the one it was measured with)' % (row(REF['straight']), offset))
kick_note = notes_of('Kick')[0]; kick0 = loudness(kick_note, [40, 100])
for name, pts in (('softer', SOFT), ('harder', HARD), ('even', EVEN)):
    r = change(a='padCurve', box=snare, points=pts); now = loudness(38); worst = max(abs((a - offset) - b) for a, b in zip(now, REF[name]))
    print('  %-9s ' % name, row(now), ' reference', row(REF[name]), ' edit took', r['ms'], 'ms')
    check('%s matches the reference within 0.6 dB once the level offset is taken off' % name, worst < 0.6, 'worst %.2f dB' % worst)
kick1 = loudness(kick_note, [40, 100]); check('kick unaffected by the snare\'s curve', max(abs(a - b) for a, b in zip(kick0, kick1)) < 0.3, row(kick0) + ' /' + row(kick1))

print('--- the table is the page\'s own arithmetic (halves round up): every velocity, several curves')
bad = 0
for pts in (SOFT, HARD, EVEN, [[0, 0], [0.35, 0.16], [0.7, 0.5], [1, 1]], [[0, 0], [0.3, 0.5], [0.65, 0.84], [1, 1]], [[0, 0.3], [0.5, 0.64], [1, 0.9]], [[0, 0], [0.37, 0.265], [0.65, 0.84], [1, 1]], [[0, 0.004], [1, 0.5]]):
    change(a='padCurve', box=snare, points=pts); got = [v for n, v in sent([(38, v) for v in range(1, 128)])]
    bad += sum(1 for v, o in zip(range(1, 128), got) if o != js_curve(pts, v)); assert len(got) == 127
check('all 8 x 127 velocities as the page says', bad == 0, '%d differ' % bad)
check('never silent, never above 127', min(got) >= 1 and max(got) <= 127)

print('--- malformed requests change nothing')
change(a='padCurve', box=snare, points=SOFT); was = drummap()['pieces']
for b in (dict(points=[[0, 0], [0.6, 0.5], [0.4, 0.7], [1, 1]]), dict(points=[[0, 0], [0.5, 1.2], [1, 1]]), dict(points=[[0, 0]]), dict(points='x'), dict(points=[[i / 10, i / 10] for i in range(11)]), dict(points=[[0, 0], ['a', 1], [1, 1]])):
    r = change(a='padCurve', box=snare, **b); check('refused: %s' % str(b)[:50], not r['ok'] and drummap()['pieces'] == was)
r = change(a='padCurve', box=777, points=SOFT); check('a drum that is not there', not r['ok'], r['message'])

print('--- scenes neither carry nor change curves, and recalling one writes nothing to the plugin')
change(a='padDefaults', what='curve', box=-1); cmd(a='scene', n=-1, wait=1.0)        # scene 0 kept before any curve
change(a='padCurve', box=snare, points=SOFT); cmd(a='scene', n=-1, wait=1.0)        # scene 1 kept with the curve set
change(a='padCurve', box=snare, points=HARD)
w0 = drummap()['stateWrites']; cmd(a='scene', n=0, wait=4.0); d = drummap()
check('scene kept before the curve, recalled: the curve is still there', d['pieces'][[x['box'] for x in d['pieces']].index(snare)]['curve'] == [[0.0, 0.0], [0.5, 0.75], [1.0, 1.0]] and out(38) == shaped(HARD), out(38))
check('no settings were written into the plugin by the recall', d['stateWrites'] == w0, 'writes %d -> %d' % (w0, d['stateWrites']))
cmd(a='scene', n=1, wait=4.0); check('scene kept under another curve, recalled: still the curve set last', out(38) == shaped(HARD))
check('saved', saved()); x = session_text()
scenes = x[x.index('<Scene'):] if '<Scene' in x else ''
check('session.xml: the member has the curve by note, the scenes have none', '<Velocity notes=' in x[:x.index('<Scene')] and '<Velocity' not in scenes and 'velocityForm="2"' in x, re.findall(r'<Velocity[^>]*>', x))

print('--- nothing reads the plugin\'s settings behind the player\'s back: 30 seconds with curves set')
r0 = drummap(); time.sleep(30); r1 = drummap()
check('state reads over 30 s', r1['stateReads'] - r0['stateReads'] == 1, 'reads %d -> %d (the one is this check asking for the map), writes %d -> %d' % (r0['stateReads'], r1['stateReads'], r0['stateWrites'], r1['stateWrites']))

print('--- a relaunch')
backup = lr.DATA + '/session.xml.before-velocity'; stamp = os.path.getmtime(backup) if os.path.exists(backup) else None
stop(); start(); quiet_band()
check('curve still there and applied', piece('Snare')['curve'] == [[0.0, 0.0], [0.5, 0.75], [1.0, 1.0]] and out(38) == shaped(HARD), out(38))
check('nothing was put right again (the copy kept at the first launch is untouched), and nothing written to the plugin', (os.path.getmtime(backup) if os.path.exists(backup) else None) == stamp and drummap()['stateWrites'] == 0)

print('--- editing while playing: hats every 125 ms, three edits on the way')
n = 48; step = 6000; f = lr.WORK + '/int.wav'
studio('locate', pos=0); studio('capture', seconds=10)
studio('notes', member=lr.DRUMS, delay=0, notes=[dict(pos=24000 + i * step, note=42, vel=100, len=1200) for i in range(n)])
studio('play'); time.sleep(2.2); ms = []
for pts in (SOFT, EVEN, HARD): ms.append(change(a='padCurve', box=snare, points=pts)['ms']); time.sleep(1.0)
time.sleep(2.5); studio('stop', wait=0.5); studio('capture', file=f, wait=0.8); studio('notes', member=lr.DRUMS, delay=0, notes=[])
L = readwav(f)[0]; pk = [max(abs(x) for x in L[24000 + i * step: 24000 + (i + 1) * step]) for i in range(n)]; worst = run = 0
for x in L[24000: 24000 + n * step]:
    run = run + 1 if x == 0.0 else 0; worst = max(worst, run)
check('no hit lost, no gap', sum(1 for q in pk if q > 0.25 * max(pk)) == n and worst < 8, 'edits took %s ms, %d of %d hits, longest run of zero samples %d' % (ms, sum(1 for q in pk if q > 0.25 * max(pk)), n, worst))
stop()
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
