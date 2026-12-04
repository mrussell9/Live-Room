# With Superior Drummer, velocity curves and the hi-hat's positions are the plugin's own. Changing one in Live Room
# writes it into the plugin; one changed inside the plugin is taken into Live Room's copy (kept with the member, by
# note); and the copy is written into a kit that is new. Live Room itself changes no hit and no pedal number on the way.
# Run: python3 Tests/drum_settings.py
import lr, sys, time, re, os
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def piece(kind):
    return next(p for p in drummap()['pieces'] if p.get('kind') == kind and not p.get('empty') and p['curve'])
def same(a, b): return a is not None and len(a) == len(b) and all(abs(x[0] - y[0]) < 0.001 and abs(x[1] - y[1]) < 0.001 for x, y in zip(a, b))
def pad_block(text, pad):
    """the lines of one pad in the plugin's settings (between its braces)"""
    lines = text.split('\n'); out = []; depth = 0
    for l in lines:
        if depth == 0:
            if l == 'pad %s {' % pad: depth = 1
            continue
        depth += l.endswith('{') - (l == '}')
        if depth == 0: return '\n'.join(out) + '\n'
        out.append(l)
    return ''
def curve_in(text, pad):
    """that pad's curve as the plugin holds it: [[x, y]...], or None"""
    m = re.search(r'^curve \{\n(.*?)^\}', pad_block(text, pad), re.S | re.M)
    if not m: return None
    return [[float(w[2]), float(w[1])] for w in (l.split() for l in m.group(1).strip().split('\n')) if len(w) == 3]
def with_curve(text, pad, points):
    """the settings with that pad's curve changed, as the plugin's own window would leave them"""
    block = pad_block(text, pad); lines = 'curve {\n' + ''.join('%d %g %g\n' % (i, y, x) for i, (x, y) in enumerate(points)) + '}\n'
    new = re.sub(r'^curve \{\n.*?^\}\n', '', block, flags=re.S | re.M) + lines
    return text.replace('pad %s {\n%s' % (pad, block), 'pad %s {\n%s' % (pad, new))
def passed(notes, messages=()):
    """what the plugin was handed, for notes [(note, velocity)...] and raw messages [(seconds, [bytes])...]"""
    studio('midiLog', member=lr.DRUMS, clear=True); g = SR // 4; lead = SR // 2
    studio('locate', pos=0)
    studio('notes', member=lr.DRUMS, delay=0, notes=[dict(pos=lead + i * g, note=n, vel=v, len=2400) for i, (n, v) in enumerate(notes)], messages=[dict(pos=int(SR * t), bytes=b) for t, b in messages])
    studio('play'); time.sleep(len(notes) * 0.25 + 1.4); studio('stop', wait=0.5); studio('notes', member=lr.DRUMS, delay=0, notes=[])
    f = lr.WORK + '/sent.txt'; studio('midiLog', member=lr.DRUMS, file=f, wait=0.4)
    return [tuple(int(x) for x in l.split()[1:4]) for l in open(f)]
def stored(): return re.findall(r'<Velocity notes="([^"]*)" points="([^"]*)"', session_text())
def stored_for(note):
    return next((p for n, p in stored() if str(note) in n.split()), None)

A = [[0, 0], [0.5, 0.8], [1, 1]]
B = [[0, 0.1], [0.3, 0.6], [0.7, 0.9], [1, 1]]
STRAIGHT = [[0, 0], [1, 1]]
kits = None

fresh_band()
try:
    start(); quiet_band()
    kits = [x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets']]
    first = next(k for k in kits if 'Dry Yamaha Rock' in k); load_kit(first)
    kick = piece('Kick'); box = kick['box']; pads = [a for a in kick['pads'] if not a['control'] and a['notes']]; note = pads[0]['notes'][0]

    print('what an earlier version kept is gone: the curves are the plugin\'s')
    check('nothing kept for the drummer from before', not stored(), stored())
    check('the kick starts with a straight line', same(kick['curve'], STRAIGHT), kick['curve'])

    print('a curve set in Live Room is written into Superior Drummer')
    r = change(a='padCurve', box=box, points=A); check('accepted', r['ok'], r)
    text = drumstate()
    check('every pad of the kick has it in the plugin', all(same(curve_in(text, a['pad']), A) for a in pads), [curve_in(text, a['pad']) for a in pads])
    check('the page shows the plugin\'s curve', same(piece('Kick')['curve'], A))
    log = passed([(note, 40), (note, 90)])
    check('Live Room itself changes no hit on the way', [(b, c) for a, b, c in log if a & 0xf0 == 0x90 and c] == [(note, 40), (note, 90)], log)
    check('saved', saved()); check('a copy is kept with the member, by note', stored_for(note) is not None, stored())

    print('a curve changed inside Superior Drummer is taken into the copy')
    writestate(with_curve(drumstate(), pads[0]['pad'], B))
    check('the plugin holds it', same(curve_in(drumstate(), pads[0]['pad']), B), curve_in(drumstate(), pads[0]['pad']))
    drummap()   # (any look at the drums takes it in)
    check('saved', saved())
    got = stored_for(note); want = ' '.join('%.4f,%.4f' % (x, y) for x, y in B)
    check('the copy for that pad\'s note is the new curve', got == want, (got, want))

    print('a new kit gets the copy')
    r = change(a='padCurve', box=box, points=A); check('the whole kick set again', r['ok'], r)
    other = next((k for k in kits if k != first and 'Yamaha' not in k), None)
    load_kit(other); time.sleep(2.0); k2 = piece('Kick'); text = drumstate()
    p2 = [a for a in k2['pads'] if not a['control'] and note in a['notes']]
    check('the other kit has a kick pad on that note', bool(p2), other)
    check('its kick has the curve, in the plugin', bool(p2) and same(curve_in(text, p2[0]['pad']), A), (other, p2 and curve_in(text, p2[0]['pad'])))
    load_kit(first); time.sleep(2.0)
    check('and back again', same(piece('Kick')['curve'], A), piece('Kick')['curve'])

    print('a straight line takes the curve out of both')
    r = change(a='padDefaults', what='curve', box=box); check('accepted', r['ok'], r)
    check('no curve on the kick in the plugin', all(curve_in(drumstate(), a['pad']) is None for a in pads))
    check('saved', saved()); check('none kept for it', stored_for(note) is None, stored())

    print('the hi-hat: where each sound begins is the plugin\'s own')
    ped = drummap()['pedal']; own = ped['own']
    check('the kit says where its sounds begin', len(own) >= 3 and ped['at'] == own, ped)
    moved = [min(127, v + 3) for v in own]
    r = change(a='padHat', at=moved); check('accepted', r['ok'], r)
    ped = drummap()['pedal']; check('Superior Drummer now begins them there', ped['own'] == moved and ped['at'] == moved, ped)
    log = passed([(note, 1)], [(0.1 + 0.02 * k, [0xB0, ped['cc'], v]) for k, v in enumerate((0, 20, 64, 100, 127))])
    check('Live Room passes the pedal on as it came', [c for a, b, c in log if a & 0xf0 == 0xb0 and b == ped['cc']] == [0, 20, 64, 100, 127], log)
    check('saved', saved()); check('a copy is kept', 'at="%s"' % ' '.join(str(v) for v in moved) in session_text(), re.findall(r'<Sounds[^>]*>', session_text()))
    r = change(a='padHat', at=[200] * len(own)); check('numbers that are not pedal positions are refused', not r['ok'], r)

    print('set inside Superior Drummer (its own calibration): taken into the copy')
    again = [max(0, v - 2) for v in own]; text = drumstate(); block = pad_block(text, 'hatsCtrl'); lines = block.split('\n'); k = 0; inside = False
    for i, l in enumerate(lines):
        if l == 'curve {': inside = True; continue
        w = l.split()
        if inside and len(w) == 3:
            if 0 < int(w[0]) <= len(again): lines[i] = '%s %s %g' % (w[0], w[1], again[int(w[0]) - 1] / 127.0)
        elif inside: inside = False
    writestate(text.replace(block, '\n'.join(lines)))
    ped = drummap()['pedal']; check('the page shows it', ped['own'] == again, (ped['own'], again))
    check('saved', saved()); check('the copy follows', 'at="%s"' % ' '.join(str(v) for v in again) in session_text(), re.findall(r'<Sounds[^>]*>', session_text()))

    print('back to the kit\'s own')
    r = change(a='padHat', reset=True); check('accepted', r['ok'], r)
    check('as a kit has them before anything is set', drummap()['pedal']['own'] == [8, 30, 60, 90, 105, 120, 126][:len(own)], drummap()['pedal']['own'])

    print('"follow the pedal" is still Live Room\'s: a hi-hat hit goes to the kit\'s trigger pad, so the pedal chooses the sound')
    ped = drummap()['pedal']; bow = next(n for n in (42, 46) if n in ped['tip'])
    r = change(a='padHat', follow=True); check('switched on', r['ok'] and drummap()['pedal']['follow'], r)
    log = passed([(bow, 100)]); check('a bow hit is passed on as the tip trigger', [(b, c) for a, b, c in log if a & 0xf0 == 0x90 and c] == [(ped['tipTrigger'], 100)], log)
    r = change(a='padHat', follow=False); log = passed([(bow, 100)])
    check('off: the note as played', [(b, c) for a, b, c in log if a & 0xf0 == 0x90 and c] == [(bow, 100)], log)

    print('stopped and started again')
    r = change(a='padCurve', box=box, points=A); change(a='padHat', at=moved); check('saved', saved()); stop(); time.sleep(0.5); start()
    check('the curve is still in the plugin', same(piece('Kick')['curve'], A), piece('Kick')['curve'])
    check('and the hi-hat', drummap()['pedal']['own'] == moved, drummap()['pedal'])
finally:
    stop()
print('\nall passed' if not fails else '\nFAILED: ' + '; '.join(fails)); sys.exit(1 if fails else 0)
