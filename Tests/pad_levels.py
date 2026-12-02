# Each way of hitting a drum has a level of its own in Superior Drummer (the hi-hat's foot chick against its
# closed hits, the snare's rimshot against its centre). Run: python3 Tests/pad_levels.py
import lr, sys, time, math
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else ''))
    if not ok: fails.append(what)
def pads(label): return {a['pad']: a for a in piece(label)['pads']}
def pad_of(label, note): return next(a['pad'] for a in piece(label)['pads'] if note in a['notes'])
REPS = 4   # the plugin plays a different recording each time a pad is hit, a dB or two apart: so several hits, averaged
def loud(notes):   # hits of each at velocity 100: mean peak dB
    f = lr.WORK + '/cap.wav'; gap = 1.2; g = int(gap * SR); lead = SR // 2; seq = [n for n in notes for _ in range(REPS)]
    play([(n, 100) for n in seq], gap=gap, capture=f); L = readwav(f)[0]
    pk = [20 * math.log10(max(abs(x) for x in L[lead + i * g - 480: lead + (i + 1) * g - 480]) + 1e-10) for i in range(len(seq))]
    return [sum(pk[i * REPS:(i + 1) * REPS]) / REPS for i in range(len(notes))]
def state_level(pad):
    L = drumstate().split('\n'); i = L.index('pad %s {' % pad); j = i + L[i:].index('}'); v = [l for l in L[i:j] if l.startswith('pvolume ')]
    return round(20 * math.log10(float(v[0].split()[1])), 1) if v else 0.0

fresh_band(); start(); quiet_band(); load_kit(next(x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets'] if 'Dry Yamaha Rock' in x['name']))
hat = piece('Hi-hat'); box = hat['box']
print('the hi-hat\'s pads that a note plays, and their levels now:')
for a in reversed(hat['pads']):
    if a['notes'] and not a['control']: print('     %-16s %-14s notes %-14s %+.1f dB' % (a['label'], a['pad'], a['notes'], a['db']))
NOTES = [22, 42, 46, 44, 7, 8]; names = ['closed edge 22', 'closed tip 42', 'open 46', 'pedal 44', 'edge trigger 7', 'tip trigger 8']
base = loud(NOTES); print('  at their levels now      ', ' | '.join('%s %.1f' % x for x in zip(names, base)))

print('--- one pad\'s level changes that pad\'s hits and no others')
pedal = pad_of('Hi-hat', 44); was = pads('Hi-hat')[pedal]['db']
r = change(a='padLevel', box=box, pad=pedal, db=was - 9); now = loud(NOTES); d = [b - a for a, b in zip(base, now)]
print('  pedal %+.1f -> %+.1f dB     ' % (was, was - 9), ' | '.join('%s %+.1f' % x for x in zip(names, d)), '| write took', r['ms'], 'ms')
check('the pedal\'s hits are 9 dB quieter', abs(d[3] + 9) < 1.2, '%.2f dB' % d[3]); check('no other way of hitting the hi-hat changed', all(abs(x) < 1.2 for i, x in enumerate(d) if i != 3), ['%.2f' % x for x in d])
check('read back from the plugin\'s settings and from /drummap', abs(state_level(pedal) - (was - 9)) < 0.06 and abs(pads('Hi-hat')[pedal]['db'] - (was - 9)) < 0.06, state_level(pedal))
kick = notes_of('Kick')[0]; snare_before = loud([38, kick])
change(a='padLevel', box=box, pad=pedal, db=was)

print('--- what an electronic kit plays: one note for the edge, and the pedal (CC 4) says how open')
def ekit(cc):   # note 7 (the edge trigger) with the pedal held at that position: mean peak dB
    f = lr.WORK + '/cap.wav'; gap = 1.2; g = int(gap * SR); lead = SR // 2
    studio('locate', pos=0); studio('capture', seconds=REPS * gap + 3)
    studio('notes', member=lr.DRUMS, delay=0, notes=[dict(pos=lead + i * g, note=7, vel=100, len=2400) for i in range(REPS)], messages=[dict(pos=lead // 2, bytes=[0xB0, 4, cc])])
    studio('play'); time.sleep(REPS * gap + 1.2); studio('stop', wait=0.5); studio('capture', file=f, wait=0.8); studio('notes', member=lr.DRUMS, delay=0, notes=[])
    L = readwav(f)[0]; return sum(20 * math.log10(max(abs(x) for x in L[lead + i * g - 480: lead + (i + 1) * g - 480]) + 1e-10) for i in range(REPS)) / REPS
labels = {a['pad']: a['label'] for a in hat['pads']}
opens = [p for p, l in labels.items() if 'Open' in l and 'Pedal' not in l]; closeds = [p for p, l in labels.items() if ('Closed' in l or 'Tight' in l) and 'Pedal' not in l]
trig = pad_of('Hi-hat', 7); e0 = (ekit(0), ekit(127))
change(a='padLevel', box=box, pad=trig, db=pads('Hi-hat')[trig]['db'] - 9); e1 = (ekit(0), ekit(127)); change(a='padLevel', box=box, pad=trig, db=pads('Hi-hat')[trig]['db'] + 9)
print('  the trigger pad\'s own level 9 dB down: pedal open %+.1f, pedal closed %+.1f' % (e1[0] - e0[0], e1[1] - e0[1]))
check('the trigger pad has no level of its own to speak of', abs(e1[0] - e0[0]) < 1.2 and abs(e1[1] - e0[1]) < 1.2)
l0 = {k: v['db'] for k, v in pads('Hi-hat').items()}
r = change(a='padLevel', box=box, pads=opens, by=-9); l1 = {k: v['db'] for k, v in pads('Hi-hat').items()}; e2 = (ekit(0), ekit(127)); n2 = loud([46, 22])
print('  every open sound 9 dB down (%d pads, one write of %d ms): e-kit hit with the pedal open %+.1f, with it closed %+.1f; note 46 (open) %+.1f, note 22 (closed) %+.1f' % (len(opens), r['ms'], e2[0] - e0[0], e2[1] - e0[1], n2[0] - base[2], n2[1] - base[0]))
check('all the open pads moved 9 dB and nothing else did', all(abs(l1[k] - l0[k] + 9) < 0.11 for k in opens) and all(abs(l1[k] - l0[k]) < 0.06 for k in l0 if k not in opens))
check('an e-kit hit with the pedal open is 9 dB quieter, with it closed unchanged', abs(e2[0] - e0[0] + 9) < 1.5 and abs(e2[1] - e0[1]) < 1.5)
change(a='padLevel', box=box, pads=opens, by=9); change(a='padLevel', box=box, pads=closeds, by=-9); e3 = (ekit(0), ekit(127)); change(a='padLevel', box=box, pads=closeds, by=9)
print('  every closed sound 9 dB down: e-kit hit with the pedal open %+.1f, with it closed %+.1f' % (e3[0] - e0[0], e3[1] - e0[1]))
check('and the other way round for the closed sounds', abs(e3[0] - e0[0]) < 1.5 and abs(e3[1] - e0[1] + 9) < 1.5)
r = change(a='padLevel', box=box, pads=opens + ['nosuch'], by=-3); check('a group with a pad that is not there changes nothing', not r['ok'] and {k: v['db'] for k, v in pads('Hi-hat').items()} == l0, r['message'])
closed = pad_of('Hi-hat', 22)

print('--- the drum\'s own Level moves every pad by as much, keeping their balance')
change(a='padLevel', box=box, pad=pedal, db=was - 6); l0 = {k: v['db'] for k, v in pads('Hi-hat').items()}; piece_db = next(k['db'] for k in get('/values?id=%d' % lr.DRUMS)['kit'] if k['box'] == box)
cmd(a='kitLevel', id=lr.DRUMS, box=box, db=piece_db + 2, wait=4.0); l1 = {k: v['db'] for k, v in pads('Hi-hat').items()}
check('every pad of the hi-hat went up 2 dB, the pedal still 6 dB under', all(abs(l1[k] - l0[k] - 2) < 0.11 for k in l0) and abs((l1[pedal] - l1[closed]) - (l0[pedal] - l0[closed])) < 0.11, 'closed %+.1f -> %+.1f, pedal %+.1f -> %+.1f' % (l0[closed], l1[closed], l0[pedal], l1[pedal]))
cmd(a='kitLevel', id=lr.DRUMS, box=box, db=piece_db, wait=4.0); change(a='padLevel', box=box, pad=pedal, db=was)
check('the snare and the kick are as they were', max(abs(a - b) for a, b in zip(snare_before, loud([38, kick]))) < 1.2)

print('--- the same on another drum: the snare\'s rimshot against its centre')
sbox = piece('Snare')['box']; rim = pad_of('Snare', 40); s0 = loud([38, 40]); r0 = pads('Snare')[rim]['db']
change(a='padLevel', box=sbox, pad=rim, db=r0 - 6); s1 = loud([38, 40]); change(a='padLevel', box=sbox, pad=rim, db=r0)
# (the rimshot is heard through the snare's other microphones too, so 6 dB on the pad is rather less than 6 dB at the mix)
check('rimshot set 6 dB down: clearly quieter, centre unchanged', -7.2 < s1[1] - s0[1] < -3 and abs(s1[0] - s0[0]) < 1.2, 'centre %+.2f, rimshot %+.2f' % (s1[0] - s0[0], s1[1] - s0[1]))

print('--- requests that make no sense change nothing')
t0 = drumstate()
for bad in (dict(box=box, pad=pedal, db=40), dict(box=box, pad=pedal, db='loud'), dict(box=box, pad='nosuch', db=-3), dict(box=777, pad=pedal, db=-3), dict(box=box, pad=pedal)):
    r = change(a='padLevel', **bad); check('refused: %s' % bad, not r['ok'] and drumstate() == t0, r['message'])

print('--- does a level change interrupt the drums? hats every 125 ms, three changes on the way')
n = 48; step = 6000; f = lr.WORK + '/int.wav'
studio('locate', pos=0); studio('capture', seconds=10)
studio('notes', member=lr.DRUMS, delay=0, notes=[dict(pos=24000 + i * step, note=42, vel=100, len=1200) for i in range(n)])
studio('play'); time.sleep(2.2); ms = []
for db in (was - 3, was - 6, was): ms.append(change(a='padLevel', box=box, pad=pedal, db=db)['ms']); time.sleep(1.0)
time.sleep(2.5); studio('stop', wait=0.5); studio('capture', file=f, wait=0.8); studio('notes', member=lr.DRUMS, delay=0, notes=[])
L = readwav(f)[0]; pk = [max(abs(x) for x in L[24000 + i * step: 24000 + (i + 1) * step]) for i in range(n)]; worst = run = 0
for x in L[24000: 24000 + n * step]:
    run = run + 1 if x == 0.0 else 0; worst = max(worst, run)
heard = sum(1 for q in pk if q > 0.25 * max(pk))
print('  writes took %s ms; %d of %d hits heard; longest silence %d samples (%.0f ms)' % (ms, heard, n, worst, worst / 48.0))
check('no hit is lost', heard == n)
stop()
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
