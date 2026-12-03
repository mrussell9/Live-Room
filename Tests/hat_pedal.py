# The hi-hat pedal: "follow the pedal" (a hi-hat hit is passed to Superior Drummer as its trigger note, so the pedal's
# position chooses the sound) and where each of the hi-hat's sounds begins, as pedal numbers of the player's own kit.
# Measured: each hit is played alone and its ring compared with the sound's own note. Run: python3 Tests/hat_pedal.py
import lr, sys, time, math, re, os
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def ring(note, cc=None, vel=100):
    """one hit, alone, the pedal put there a quarter of a second before: its level in dB over 0-0.05, 0.05-0.2, 0.2-0.5 and
    0.5-1 s (nothing under -85 dB is told apart). Played alone from a standstill the plugin gives the same recording each time."""
    f = lr.WORK + '/hat.wav'; lead = SR // 2
    studio('locate', pos=0); studio('capture', seconds=3.0)
    studio('notes', member=lr.DRUMS, delay=0, notes=[dict(pos=lead, note=note, vel=vel, len=2400)], messages=[dict(pos=lead // 2, bytes=[0xB0, 4, cc])] if cc is not None else [])
    studio('play'); time.sleep(2.4); studio('stop', wait=0.4); studio('capture', file=f, wait=0.6); studio('notes', member=lr.DRUMS, delay=0, notes=[])
    L = readwav(f)[0]
    def rms(a, b):
        seg = L[lead + int(SR * a): lead + int(SR * b)]; return max(-85.0, round(10 * math.log10(sum(x * x for x in seg) / max(1, len(seg)) + 1e-12), 1))
    return (rms(0, 0.05), rms(0.05, 0.2), rms(0.2, 0.5), rms(0.5, 1.0))
def apart(a, b): return sum(abs(x - y) for x, y in zip(a, b))
def which(r, refs):
    """the sound whose own note rings most like this hit, and by how much they differ (dB, summed over the four stretches).
    (Each sound has two references: the plugin plays one recording the first time a sound follows another, and another after.)"""
    far = lambda k: min(apart(v, r) for v in refs[k]); best = min(refs, key=far); return best, far(best)
def passed(notes, messages=()):
    """what the plugin was handed: [(status, data 1, data 2)...] for notes [(note, velocity)...] 0.25 s apart, and raw messages [(seconds, [bytes])...]"""
    studio('midiLog', member=lr.DRUMS, clear=True); g = SR // 4; lead = SR // 2
    studio('locate', pos=0)
    studio('notes', member=lr.DRUMS, delay=0, notes=[dict(pos=lead + i * g, note=n, vel=v, len=2400) for i, (n, v) in enumerate(notes)], messages=[dict(pos=int(SR * t), bytes=b) for t, b in messages])
    studio('play'); time.sleep(len(notes) * 0.25 + 1.4); studio('stop', wait=0.5); studio('notes', member=lr.DRUMS, delay=0, notes=[])
    f = lr.WORK + '/sent.txt'; studio('midiLog', member=lr.DRUMS, file=f, wait=0.4)
    return [tuple(int(x) for x in l.split()[1:4]) for l in open(f)]
def ons(log): return [(b, c) for a, b, c in log if a & 0xf0 == 0x90 and c]
def offs(log): return [b for a, b, c in log if a & 0xf0 == 0x80 or (a & 0xf0 == 0x90 and not c)]
def ccs(log): return [(b, c) for a, b, c in log if a & 0xf0 == 0xb0 and b in (1, 4)]
def pedal(): return drummap()['pedal']
def pedal_through(values):
    """what each pedal number is passed on as"""
    out = []
    for i in range(0, len(values), 40):
        if os.path.exists(lr.WORK + '/sent.txt'): os.remove(lr.WORK + '/sent.txt')
        part = values[i:i + 40]; log = passed([(38, 1)], [(0.1 + 0.01 * k, [0xB0, 4, v]) for k, v in enumerate(part)]); got = [c for n, c in ccs(log) if n == 4]; assert len(got) == len(part), (part, got); out += got
    return out
def band(starts, v): return sum(1 for s in starts if s <= v)

fresh_band(); start(); quiet_band()
change(a='padDefaults', what='curve', box=-1)   # (the real band's velocity curves: not what is being measured here)
P = pedal(); TIP, EDGE, OWN, SOUNDS = P['tipTrigger'], P['edgeTrigger'], P['own'], P['sounds']
print('the hi-hat in this kit: tip notes %s -> Tip Trigger %d; edge notes %s -> Edge Trigger %d; the pedal is CC %d' % (P['tip'], TIP, P['edge'], EDGE, P['cc']))
print('its sounds, open to closed: %s; Superior Drummer begins each after the first at %s (from the pedal\'s curve in its settings)' % (SOUNDS, OWN))
check('it starts as it comes: off, Superior Drummer\'s own positions', P['follow'] is False and P['at'] == OWN, P)
check('the kit\'s own names give the notes', 42 in P['tip'] and 46 in P['tip'] and 22 in P['edge'] and 26 in P['edge'] and 44 not in P['tip'] + P['edge'] and 65 not in P['tip'] + P['edge'] and TIP not in P['tip'] and P['cc'] == 4)
check('seven sounds, named by the kit', SOUNDS == ['Open 5', 'Open 4', 'Open 3', 'Open 2', 'Open 1', 'Closed', 'Tight'] and len(OWN) == 6 and OWN == sorted(OWN), (SOUNDS, OWN))
NOTE = {}   # a note that plays each sound itself
for a in piece('Hi-hat')['pads']:
    label = 'Closed' if a['label'] == 'Closed Tip' else 'Tight' if a['label'] == 'Tight Tip' else a['label']
    if label in SOUNDS and a['notes']: NOTE[label] = a['notes'][0]

print('--- each sound\'s own note, alone (the references), and where Superior Drummer itself changes from one to the next')
REF = {}
for name in SOUNDS: REF[name] = [ring(NOTE[name], 0), ring(NOTE[name], 0)]; print('     %-8s note %3d   %s' % (name, NOTE[name], REF[name])); sys.stdout.flush()
least = min(apart(x, y) for a in SOUNDS for b in SOUNDS if a != b for x in REF[a] for y in REF[b])
check('the references differ from each other', least > 3.0, '%.1f dB at the least' % least)
closed_edge = ring(22, 0); tight_edge_note = next((a['notes'][0] for a in piece('Hi-hat')['pads'] if a['label'] == 'Tight Edge' and a['notes']), None)
bad = []
for k, s in enumerate(OWN):   # one below each of its positions, and right on it
    for v, want in ((s - 1, SOUNDS[k]), (s, SOUNDS[k + 1])):
        got, by = which(ring(TIP, v), REF); print('     Tip Trigger, pedal at %3d: %-7s (%.1f dB from its note)' % (v, got, by)); sys.stdout.flush()
        if got != want or by > 3.0: bad.append((v, want, got, by))
check('the Tip Trigger plays each sound up to the number before its neighbour\'s position, and the neighbour from it on', not bad, bad)
e = ring(EDGE, 127); e2 = ring(EDGE, OWN[-1] - 2)
check('the Edge Trigger closed is the Closed Edge note\'s sound, and tightest it is tighter', apart(e2, closed_edge) < 1.5 and e[2] < closed_edge[2] - 3, 'closed %s, note 22 %s, tightest %s' % (e2, closed_edge, e))

print('--- off: every note and the pedal pass as they came')
HITS = [(42, 100), (46, 90), (22, 80), (26, 70), (44, 60), (38, 50), (TIP, 40)]
log = passed(HITS, [(0.2, [0xB0, 4, 110]), (0.25, [0xB6, 4, 64])])
check('notes as played', ons(log) == HITS, ons(log)); check('pedal as sent', ccs(log) == [(4, 110), (4, 64)], ccs(log))
check('every pedal number passes as it is', pedal_through(list(range(128))) == list(range(128)))

print('--- on: bow hits become the Tip Trigger, edge hits the Edge Trigger, and the pedal chooses the sound')
r = change(a='padHat', follow=True); check('switched on (took %d ms, nothing written to the plugin)' % r['ms'], r['ok'] and pedal()['follow'] and drummap()['stateWrites'] == 0, r['message'])
log = passed(HITS, [(0.2, [0xB0, 4, 110])])
check('42 and 46 are passed on as %d, 22 and 26 as %d; the foot chick (44), the snare and the rest as played; velocities kept' % (TIP, EDGE),
      ons(log) == [(TIP, 100), (TIP, 90), (EDGE, 80), (EDGE, 70), (44, 60), (38, 50), (TIP, 40)], ons(log))
check('each note is let go under the name it went by', sorted(offs(log)) == sorted([TIP, TIP, EDGE, EDGE, 44, 38, TIP]), offs(log))
for note, v, want in ((42, 0, 'Open 5'), (42, OWN[3] - 5, 'Open 2'), (42, 127, 'Tight'), (46, 127, 'Tight'), (46, 0, 'Open 5')):
    got, by = which(ring(note, v), REF); check('note %d with the pedal at %d plays %s' % (note, v, want), got == want and by < 3.0, '%s, %.1f dB from its note' % (got, by))
r22 = ring(22, 127); check('the edge note with the pedal shut is the tight edge', apart(r22, e) < 1.5, r22)

print('--- a position for each sound: the player says at which pedal number each begins')
AT = [20, 40, 60, 80, 100, 115]
r = change(a='padHat', at=AT); check('set to %s (took %d ms, nothing written to the plugin)' % (AT, r['ms']), r['ok'] and pedal()['at'] == AT and pedal()['own'] == OWN and drummap()['stateWrites'] == 0, r['message'])
out = pedal_through(list(range(128)))
check('every pedal number is passed on as one inside Superior Drummer\'s stretch for the sound the player\'s positions give it', all(band(OWN, o) == band(AT, v) for v, o in enumerate(out)), [(v, o) for v, o in enumerate(out) if band(OWN, o) != band(AT, v)][:6])
check('never going back as the pedal goes down, and the ends stay the ends', out == sorted(out) and out[0] == 0 and out[127] == 127, (out[0], out[127]))
bad = []
for k, s in enumerate(AT):   # the last number of each sound and the first of the next: "100" means 99 and 100 are different sounds
    for v, want in ((s - 1, SOUNDS[k]), (s, SOUNDS[k + 1])):
        got, by = which(ring(42, v), REF); print('     note 42, pedal at %3d (passed on as %3d): %-7s (%.1f dB from its note)' % (v, out[v], got, by)); sys.stdout.flush()
        if got != want or by > 3.0: bad.append((v, want, got, by))
check('measured: at each position the sound changes, one number below it is still the sound before', not bad, bad)
got = [which(ring(42, v), REF) for v in (0, 127)]; check('and the ends: 0 is %s, 127 is %s' % (SOUNDS[0], SOUNDS[-1]), [g[0] for g in got] == [SOUNDS[0], SOUNDS[-1]] and max(g[1] for g in got) < 3.0, got)

print('--- two positions alike leave out the sound between them; 128 is "never"')
r = change(a='padHat', at=[20, 40, 40, 80, 100, 128]); check('set', r['ok'] and pedal()['at'] == [20, 40, 40, 80, 100, 128], r['message'])
got = [which(ring(42, v), REF) for v in (39, 40, 127)]
check('39 is Open 4 and 40 is Open 2 (no Open 3); 127 is Closed (no Tight)', [g[0] for g in got] == ['Open 4', 'Open 2', 'Closed'] and max(g[1] for g in got) < 3.0, got)
out2 = pedal_through(list(range(128))); check('no pedal number reaches the sounds left out', {band(OWN, o) for o in out2} == {0, 1, 3, 4, 5}, sorted({band(OWN, o) for o in out2}))

print('--- with "follow the pedal" off the positions still shape the pedal for Superior Drummer; the notes are as played')
change(a='padHat', at=AT); change(a='padHat', follow=False); log = passed([(42, 100), (44, 100)], [(0.2, [0xB0, 4, 116]), (0.3, [0xB0, 16, 110]), (0.32, [0xB1, 5, 110])])
check('notes as played, the pedal passed on by the positions (116 is Tight: %d and up)' % OWN[-1], ons(log) == [(42, 100), (44, 100)] and ccs(log)[0][1] >= OWN[-1], (ons(log), ccs(log)))
check('no other controller is touched', sorted((b, c) for a, b, c in log if a & 0xf0 == 0xb0 and b != 4) == [(5, 110), (16, 110)])
got = [which(ring(n, v), REF) for n, v in ((42, 0), (46, 127))]; check('42 and 46 sound as they did at the start, wherever the pedal is', [g[0] for g in got] == ['Closed', 'Open 2'] and max(g[1] for g in got) < 3.0, got)
change(a='padHat', follow=True)

print('--- requests that make no sense change nothing')
was = pedal()
for bad in (dict(at=[20, 40, 60]), dict(at=[20, 40, 60, 80, 100, 99]), dict(at=[-1, 40, 60, 80, 100, 115]), dict(at=[20, 40, 60, 80, 100, 129]), dict(at=[20, 40, 60.5, 80, 100, 115]), dict(at='low'), dict(at=[]), dict(follow='yes'), dict()):
    r = change(a='padHat', **bad); check('refused: %s' % bad, not r['ok'] and pedal() == was, r['message'])

print('--- back to Superior Drummer\'s own')
r = change(a='padHat', reset=True); check('reset: the positions are its own, the switch stays on', r['ok'] and pedal()['at'] == OWN and pedal()['follow'] is True, pedal())
check('and every pedal number passes as it is again', pedal_through(list(range(128))) == list(range(128)))
change(a='padHat', at=AT)

print('--- where the foot is, for the phone: with the hits it already asks for')
h0 = get('/drumhits?after=1000000000'); cmd(a='drumPedal', at=117, wait=0.1); cmd(a='drumHit', note=42, vel=90, wait=0.1); h1 = get('/drumhits?after=%d' % h0['seq']); cmd(a='drumPedal', at=101, wait=0.1); cmd(a='drumHit', note=46, vel=80, wait=0.1); h2 = get('/drumhits?after=%d' % h1['seq'])
check('the position as the kit sent it (not as passed on), a count that goes up each time it moves, and each hit says where the pedal was',
      h1['pedal'] == 117 and h1['pedalSeq'] == h0['pedalSeq'] + 1 and h2['pedalSeq'] == h1['pedalSeq'] + 1 and h1['hits'][-1][1:] == [42, 90, 0, 117] and h2['hits'][-1][1:] == [46, 80, 0, 101], (h1, h2))

print('--- another kit, a scene, and a relaunch')
cmd(a='scene', n=-1, wait=1.0)   # scene 0, kept with the pedal followed and the positions set
first = drummap().get('preset'); kits = [x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets']]; other = next((k for k in kits if 'Dry Yamaha Rock' in k), None)
if other and first != other:
    load_kit(other); P2 = pedal(); log = passed([(42, 100), (22, 100)])
    print('     kit "%s": sounds %s, Superior Drummer\'s own positions %s' % (other, P2['sounds'], P2['own']))
    check('another kit: the switch is kept, its own hi-hat notes are used', P2['follow'] is True and ons(log) == [(P2['tipTrigger'], 100), (P2['edgeTrigger'], 100)], ons(log))
    if len(P2['own']) != len(OWN):
        check('its hi-hat has another number of sounds, so it starts at Superior Drummer\'s own (and the pedal passes as it is)', P2['at'] == P2['own'] and len(P2['sounds']) == len(P2['own']) + 1 and pedal_through([0, 50, 100, 127]) == [0, 50, 100, 127], P2)
        r = change(a='padHat', at=AT); check('positions for seven sounds are refused for it', not r['ok'], r['message'])
        mine = [min(128, s + 2) for s in P2['own']]; r = change(a='padHat', at=mine); check('it takes positions of its own', r['ok'] and pedal()['at'] == mine, r['message'])
        a, b = ring(42, mine[2] - 1), ring(42, mine[2]); check('measured on it: the sound changes at the position set (%d), not one below' % mine[2], apart(a, b) > 3.0, '%s / %s' % (a, b))
    else: check('the same number of sounds: the positions are kept', P2['at'] == AT, P2)
change(a='padHat', follow=False, reset=True); cmd(a='scene', n=0, wait=6.0); P3 = pedal()
check('a scene neither carries nor changes the pedal\'s settings (it brought the first kit back: its positions are the ones set for it)', P3['follow'] is False and P3['at'] == AT and P3['own'] == OWN, P3)
change(a='padHat', follow=True)
check('saved', saved()); x = session_text(); scenes = x[x.index('<Scene'):] if '<Scene' in x else ''
check('session.xml: the member has it, the scene has not', re.search(r'<HatPedal follow="1">\s*<Sounds count="7" at="20 40 60 80 100 115"/>', x[:x.index('<Scene')] if scenes else x) is not None and '<HatPedal' not in scenes, re.findall(r'<HatPedal.*?</HatPedal>|<HatPedal[^>]*/>', x, re.S))
stop()
# a velocity curve on note 42 alone, written into the stored band as Live Room writes it: hits at 100 count as 50
x = session_text(); i = x.index('<HatPedal'); write_session(x[:i] + '<Velocity notes="42" points="0,0 1,0.5"/>' + x[i:])
start(wait_for_kit=False); time.sleep(4.0); quiet_band()
log = passed([(42, 100), (TIP, 100), (22, 100)], [(0.2, [0xB0, 4, 110])])   # (before anything has asked for the kit's notes: they come from the stored settings)
check('after a relaunch, before the phone has looked: followed, with the positions (110 is passed on inside Closed)', [n for n, v in ons(log)] == [TIP, TIP, EDGE] and band(OWN, ccs(log)[0][1]) == band(AT, 110), (ons(log), ccs(log)))
check('the velocity curve is that of the note as played: 42 at 100 goes on at 50, the trigger note played itself at 100', [v for n, v in ons(log)] == [50, 100, 100], ons(log))
check('and the phone is told the same', pedal()['follow'] is True and pedal()['at'] == AT, pedal())
stop()

print('--- a band kept by the version before: "fully open at" 40 and "fully closed at" 123 become positions')
x = session_text(); x = re.sub(r'<HatPedal.*?</HatPedal>', '<HatPedal follow="1" openAt="40" closedAt="123"/>', x, flags=re.S); assert 'openAt="40"' in x; write_session(x)
start(wait_for_kit=False); time.sleep(4.0); quiet_band()
out = pedal_through(list(range(128))); old = [max(0, min(127, math.floor(127 * (v - 40) / 83 + 0.5))) for v in range(128)]   # what that version passed on
wrong = [(v, old[v], out[v]) for v in range(128) if band(OWN, old[v]) != band(OWN, out[v])]
check('before the phone has looked: every pedal number plays the sound it did under the two limits', not wrong, wrong[:8])
P4 = pedal(); print('     positions now:', P4['at'])
check('the phone is shown six positions in order, the switch still on', P4['follow'] is True and len(P4['at']) == 6 and P4['at'] == sorted(P4['at']) and P4['at'] != OWN and P4['at'][0] > 40 and P4['at'][-1] <= 123, P4)
check('saved', saved()); x = session_text(); check('and it is kept in the new form', 'openAt' not in x and re.search(r'<Sounds count="7" at="%s"/>' % ' '.join(str(v) for v in P4['at']), x) is not None, re.findall(r'<HatPedal.*?</HatPedal>', x, re.S))
stop()
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
