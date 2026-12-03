# The hi-hat pedal: "follow the pedal" (a hi-hat hit is passed to Superior Drummer as its trigger note, so the pedal's
# position chooses the sound) and the pedal's range ("fully open at", "fully closed at"). Measured by ear's stand-in:
# how long each hit rings. Run: python3 Tests/hat_pedal.py
import lr, sys, time, math, re
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
GAP = 2.0
def rings(hits):
    """[(note, pedal position or None)...] one every two seconds, the pedal put there a quarter of a second before each:
    how each rings, as (level 0.2-0.5 s after the hit, level 0.5-1.5 s after it) in dB. An open hi-hat rings on, a closed one doesn't."""
    f = lr.WORK + '/hat.wav'; g = int(GAP * SR); lead = SR // 2
    studio('locate', pos=0); studio('capture', seconds=len(hits) * GAP + 3)
    studio('notes', member=lr.DRUMS, delay=0, notes=[dict(pos=lead + i * g, note=n, vel=100, len=2400) for i, (n, cc) in enumerate(hits)],
           messages=[dict(pos=lead + i * g - SR // 4, bytes=[0xB0, 4, cc]) for i, (n, cc) in enumerate(hits) if cc is not None])
    studio('play'); time.sleep(len(hits) * GAP + 1.2); studio('stop', wait=0.5); studio('capture', file=f, wait=0.8); studio('notes', member=lr.DRUMS, delay=0, notes=[])
    L = readwav(f)[0]
    def rms(i, a, b):
        seg = L[lead + i * g + int(SR * a): lead + i * g + int(SR * b)]; return 10 * math.log10(sum(x * x for x in seg) / max(1, len(seg)) + 1e-12)
    return [(rms(i, 0.2, 0.5), rms(i, 0.5, 1.5)) for i in range(len(hits))]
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
def shut(r): return r[0] < -65 and r[1] < -95     # nothing left of it a fifth of a second after the hit
def near(a, b):
    """two hits ring alike: both shut, or both ringing at much the same level (the plugin plays a different recording
    of the same sound each time: measured up to 1 dB apart early on, 4 dB later)"""
    return (shut(a) and shut(b)) or (not shut(a) and not shut(b) and abs(a[0] - b[0]) < 1.8 and abs(a[1] - b[1]) < 5.0)
def show(name, r): print('     %-34s rings %6.1f dB at 0.2-0.5 s, %6.1f dB at 0.5-1.5 s' % (name, r[0], r[1])); sys.stdout.flush()

fresh_band(); start(); quiet_band()
change(a='padDefaults', what='curve', box=-1)   # (the real band's velocity curves: not what is being measured here)
hat = piece('Hi-hat'); P = pedal(); TIP, EDGE = P['tipTrigger'], P['edgeTrigger']
print('the hi-hat in this kit: tip notes %s -> Tip Trigger %d; edge notes %s -> Edge Trigger %d; the pedal is CC %d' % (P['tip'], TIP, P['edge'], EDGE, P['cc']))
check('it starts as it comes: off, 0 and 127', (P['follow'], P['openAt'], P['closedAt']) == (False, 0, 127), P)
check('the kit\'s own names give the notes', 42 in P['tip'] and 46 in P['tip'] and 22 in P['edge'] and 26 in P['edge'] and 44 not in P['tip'] + P['edge'] and 65 not in P['tip'] + P['edge'] and TIP not in P['tip'] and P['cc'] == 4)

print('--- Superior Drummer\'s trigger sounds do follow the pedal (measured before anything is built on it)')
CCS = [0, 40, 80, 110, 127]
tip = rings([(TIP, c) for c in CCS]); edge = rings([(EDGE, c) for c in CCS]); plain = rings([(42, 0), (22, 0), (46, 0), (42, 127), (46, 127)])
for c, r in zip(CCS, tip): show('Tip Trigger, pedal at %d' % c, r)
for c, r in zip(CCS, edge): show('Edge Trigger, pedal at %d' % c, r)
for n, r in zip(('note 42 (Closed Tip)', 'note 22 (Closed Edge)', 'note 46 (Open 2)', 'note 42, pedal at 127', 'note 46, pedal at 127'), plain): show(n, r)
check('the tip trigger rings less at each step from open (0) to closed (127)', all(tip[i + 1][1] < tip[i][1] - 1.5 for i in range(4)), ['%.1f' % r[1] for r in tip])
check('the edge trigger too', all(edge[i + 1][1] < edge[i][1] - 1.5 for i in range(4)), ['%.1f' % r[1] for r in edge])
check('fully closed (127), the tip trigger is shut, as tight as the Closed Tip note or tighter', shut(tip[4]) and tip[4][0] < plain[0][0] + 3.0, 'trigger %.1f / %.1f, note 42 %.1f / %.1f' % (tip[4] + plain[0]))
check('and the edge trigger is tighter than the Closed Edge note', edge[4][0] < plain[1][0] - 3.0, 'trigger %.1f, note 22 %.1f at 0.2-0.5 s' % (edge[4][0], plain[1][0]))
check('the notes themselves take no notice of the pedal: closed stays shut, open rings', near(plain[0], plain[3]) and near(plain[2], plain[4]) and shut(plain[0]) and not shut(plain[2]))

print('--- off: every note and the pedal pass as they came')
HITS = [(42, 100), (46, 90), (22, 80), (26, 70), (44, 60), (38, 50), (TIP, 40)]
log = passed(HITS, [(0.2, [0xB0, 4, 110]), (0.25, [0xB6, 4, 64])])
check('notes as played', ons(log) == HITS, ons(log)); check('pedal as sent', ccs(log) == [(4, 110), (4, 64)], ccs(log))

print('--- on: bow hits become the Tip Trigger, edge hits the Edge Trigger, and the pedal chooses the sound')
r = change(a='padHat', follow=True); check('switched on (took %d ms, nothing written to the plugin)' % r['ms'], r['ok'] and pedal()['follow'] and drummap()['stateWrites'] == 0, r['message'])
log = passed(HITS, [(0.2, [0xB0, 4, 110])])
check('42 and 46 are passed on as %d, 22 and 26 as %d; the foot chick (44), the snare and the rest as played; velocities kept' % (TIP, EDGE),
      ons(log) == [(TIP, 100), (TIP, 90), (EDGE, 80), (EDGE, 70), (44, 60), (38, 50), (TIP, 40)], ons(log))
check('each note is let go under the name it went by', sorted(offs(log)) == sorted([TIP, TIP, EDGE, EDGE, 44, 38, TIP]), offs(log))
on = rings([(42, 0), (42, 80), (42, 127), (46, 127), (46, 0), (22, 127), (22, 0)])
for n, r in zip(('note 42, pedal at 0', 'note 42, pedal at 80', 'note 42, pedal at 127', 'note 46, pedal at 127', 'note 46, pedal at 0', 'note 22, pedal at 127', 'note 22, pedal at 0'), on): show(n, r)
check('the "closed" note with the pedal open rings like the trigger wide open', near(on[0], tip[0]) and on[0][1] > plain[0][1] + 20, '%.1f against %.1f closed' % (on[0][1], plain[0][1]))
check('half way it is half open: it rings, but less', near(on[1], tip[2]) and on[1][0] < on[0][0] - 1.5 and on[1][1] < on[0][1] - 3, '%.1f / %.1f' % on[1]); check('closed it is shut', shut(on[2]) and near(on[2], tip[4]))
check('the "open" note with the pedal closed is shut, and open with it open', shut(on[3]) and near(on[4], tip[0]))
check('the edge likewise, and closed it is the tight edge (tighter than the Closed Edge note was)', shut(on[5]) and on[5][0] < plain[1][0] - 3.0 and near(on[6], edge[0]), '%.1f against %.1f' % (on[5][0], plain[1][0]))

print('--- the pedal\'s range: "fully closed at" 105, "fully open at" 20')
before = rings([(42, 110), (42, 20)]); show('note 42, pedal at 110, range as it comes', before[0])
r = change(a='padHat', openAt=20, closedAt=105); check('set', r['ok'] and (pedal()['openAt'], pedal()['closedAt']) == (20, 105), r['message'])
want = lambda v: max(0, min(127, math.floor(127 * (v - 20) / 85 + 0.5)))
log = passed([(42, 100)], [(0.1 + 0.02 * i, [0xB0, 4, v]) for i, v in enumerate((0, 20, 21, 62, 104, 105, 110, 127))] + [(0.4, [0xB0, 16, 110]), (0.42, [0xB1, 5, 110])])
got = [c for n, c in ccs(log) if n == 4]
check('0 and 20 become 0; 105, 110 and 127 become 127; between is a straight line', got == [want(v) for v in (0, 20, 21, 62, 104, 105, 110, 127)] and got[:2] == [0, 0] and got[-3:] == [127, 127, 127], got)
check('no other controller is touched', sorted((b, c) for a, b, c in log if a & 0xf0 == 0xb0 and b != 4) == [(5, 110), (16, 110)])
after = rings([(42, 110), (42, 20)]); show('note 42, pedal at 110, closed at 105', after[0]); show('note 42, pedal at 20, open at 20', after[1])
check('a hit with the pedal at 110 now sounds as 127 did: shut (and rang before)', shut(after[0]) and not shut(before[0]), 'before %.1f, now %.1f, at 127 %.1f' % (before[0][1], after[0][1], tip[4][1]))
check('and at 20 as wide open as 0 was', near(after[1], tip[0]) and after[1][1] > before[1][1] - 1, 'before %.1f, now %.1f, at 0 %.1f' % (before[1][1], after[1][1], tip[0][1]))
change(a='padHat', follow=False); log = passed([(42, 100), (44, 100)], [(0.2, [0xB0, 4, 110])])
check('the range holds with "follow the pedal" off (the pedal\'s own sounds use it): notes as played, the pedal stretched', ons(log) == [(42, 100), (44, 100)] and ccs(log) == [(4, 127)], (ons(log), ccs(log)))
off = rings([(42, 0), (46, 127), (22, 0)])
check('off again: 42, 46 and 22 sound as they did at the start, wherever the pedal is', near(off[0], plain[0]) and shut(off[0]) and near(off[1], plain[2]) and not shut(off[1]) and near(off[2], plain[1]) and abs(off[2][0] - plain[1][0]) < 3, ['%.1f/%.1f' % r for r in off])
change(a='padHat', follow=True)

print('--- requests that make no sense change nothing')
was = pedal()
for bad in (dict(openAt=105), dict(closedAt=20), dict(openAt=-1), dict(closedAt=128), dict(openAt=30.5), dict(follow='yes'), dict(closedAt='low'), dict()):
    r = change(a='padHat', **bad); check('refused: %s' % bad, not r['ok'] and pedal() == was, r['message'])

print('--- where the foot is, for the phone: with the hits it already asks for')
h0 = get('/drumhits?after=1000000000'); cmd(a='drumPedal', at=117, wait=0.1); h1 = get('/drumhits?after=1000000000'); cmd(a='drumPedal', at=117, wait=0.1); h2 = get('/drumhits?after=1000000000')
check('the position as the kit sent it (not stretched), and a count that goes up each time it moves', h1['pedal'] == 117 and h1['pedalSeq'] == h0['pedalSeq'] + 1 and h2['pedalSeq'] == h1['pedalSeq'] + 1 and h0['pedal'] in (-1, 117), (h0['pedal'], h1['pedal'], h1['pedalSeq']))

print('--- another kit, a scene, and a relaunch')
cmd(a='scene', n=-1, wait=1.0)   # scene 0, kept with the pedal followed and the range 20..105
kits = [x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets']]; other = next((k for k in kits if 'Dry Yamaha Rock' in k), None)
if other and drummap().get('preset') != other:
    load_kit(other); P2 = pedal(); log = passed([(42, 100), (22, 100)])
    check('kit "%s": settings kept, and its own hi-hat notes are used' % other, (P2['follow'], P2['openAt'], P2['closedAt']) == (True, 20, 105) and ons(log) == [(P2['tipTrigger'], 100), (P2['edgeTrigger'], 100)], (P2, ons(log)))
change(a='padHat', follow=False, openAt=0, closedAt=127); cmd(a='scene', n=0, wait=5.0)
check('a scene neither carries nor changes the pedal\'s settings', (pedal()['follow'], pedal()['openAt'], pedal()['closedAt']) == (False, 0, 127), pedal())
change(a='padHat', follow=True, openAt=20, closedAt=105)
check('saved', saved()); x = session_text(); scenes = x[x.index('<Scene'):] if '<Scene' in x else ''
check('session.xml: the member has it, the scene has not', re.search(r'<HatPedal follow="1" openAt="20" closedAt="105"', x[:x.index('<Scene')] if scenes else x) is not None and '<HatPedal' not in scenes, re.findall(r'<HatPedal[^>]*>', x))
stop()
# a velocity curve on note 42 alone, written into the stored band as Live Room writes it: hits at 100 count as 50
x = session_text(); i = x.index('<HatPedal'); write_session(x[:i] + '<Velocity notes="42" points="0,0 1,0.5"/>' + x[i:])
start(wait_for_kit=False); time.sleep(4.0); quiet_band()
log = passed([(42, 100), (TIP, 100), (22, 100)], [(0.2, [0xB0, 4, 110])])   # (before anything has asked for the kit's notes: they come from the stored settings)
check('after a relaunch, before the phone has looked: followed, with the range', [n for n, v in ons(log)] == [pedal()['tipTrigger'], TIP, pedal()['edgeTrigger']] and ccs(log) == [(4, 127)], (ons(log), ccs(log)))
check('the velocity curve is that of the note as played: 42 at 100 goes on at 50, the trigger note played itself at 100', [v for n, v in ons(log)] == [50, 100, 100], ons(log))
check('and the phone is told the same', (pedal()['follow'], pedal()['openAt'], pedal()['closedAt']) == (True, 20, 105), pedal())
stop()
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
