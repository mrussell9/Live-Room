# Studio: separate outputs. A drum plugin has an output for each drum (Superior Drummer: 16 stereo pairs). A track
# can record one of those pairs instead of the drummer's whole sound; such tracks are made muted, beside the
# drummer's own track, and are armed and recorded with it. The drummer's own tracks are unaffected. The kit as
# loaded sends everything out of the first pair, so Out 1/2 holds the hits and Out 3/4 holds silence.
# The copy's own output is muted: nothing is heard. Run: python3 Tests/drum_outputs.py
import lr, sys, time, math, wave
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def st(): return get('/state')['studio']
def tracks(): return [t for t in st()['tracks'] if not t.get('master')]   # (not the Song master every song has, pinned first since 2026-12-13)
def outs(): return [t for t in tracks() if t['pluginOut']]
def own(): return [t for t in tracks() if t['kind'] != 'folder' and not t['pluginOut']]
def level(t):
    if not t['clips']: return None
    w = wave.open(st()['folder'] + '/media/' + t['clips'][-1]['file'], 'rb'); d = w.readframes(w.getnframes()); w.close()   # (24 bit)
    v = [int.from_bytes(d[i:i + 3], 'little', signed=True) / 8388608.0 for i in range(0, len(d) - 2, 3)]
    return 10 * math.log10(sum(x * x for x in v) / max(1, len(v)) + 1e-16)

drum_band(); start(); quiet_band()
try:
    rig = next(r for m in get('/state')['members'] for r in m['rig'] if r['id'] == lr.DRUMS)
    check('the drum plugin has many outputs', rig.get('outs', 0) >= 4, rig.get('outs'))
    studio('arm', member=lr.DRUMS, on=True, wait=0.6)
    wet = next(t for t in own() if t['kind'] == 'audio'); check('the drummer has their two tracks', len(own()) == 2, [t['name'] for t in own()])

    studio('addOutputs', track=wet['id'], pairs=[0, 1], wait=0.6); o = outs()
    check('a track is made for each output asked for', [t['pluginOut'] for t in o] == [1, 2], [(t['name'], t['pluginOut']) for t in tracks()])
    check('named after the output', o and o[0]['name'].endswith('Out 1/2') and o[1]['name'].endswith('Out 3/4'), [t['name'] for t in o])
    check('just under the drummer\'s track', [t['id'] for t in tracks()][:3] == [wet['id'], o[0]['id'], o[1]['id']], [t['name'] for t in tracks()])
    check('muted, and armed like it', all(t['mute'] and t['armed'] for t in o), o)
    studio('addOutputs', track=wet['id'], pairs=[1, 99], wait=0.4); check('an output is given one track only; one the plugin lacks, none', len(outs()) == 2, len(outs()))
    studio('arm', member=lr.DRUMS, on=False, wait=0.3); studio('arm', member=lr.DRUMS, on=True, wait=0.5)
    check('arming the drummer again makes no new tracks, and arms the outputs too', len(own()) == 2 and all(t['armed'] for t in outs()), [(t['name'], t['armed']) for t in tracks()])

    kick = lr.notes_of('Kick')[0] if True else 36
    studio('locate', pos=0)
    studio('notes', member=lr.DRUMS, delay=0, notes=[dict(pos=SR + i * SR // 2, note=kick, vel=110, len=2400) for i in range(4)])
    studio('countIn', bars=0)   # (a new band has 1 bar since 2026-12-23: this take starts at the press, as it was written)
    studio('record', wait=4.5); studio('stop', wait=2.0); studio('notes', member=lr.DRUMS, delay=0, notes=[])
    wet = next(t for t in own() if t['kind'] == 'audio'); o = outs()
    lw, l1, l2 = level(wet), level(o[0]), level(o[1])
    check('the drummer\'s own track is recorded as ever', lw is not None and lw > -60, lw)
    check('the first output holds the hits', l1 is not None and abs(l1 - lw) < 1.0, (l1, lw))
    check('an output nothing is sent to holds silence', l2 is not None and l2 < -120, l2)
    check('all three are the same length', len({t['clips'][-1]['length'] for t in [wet] + o}) == 1, [t['clips'][-1]['length'] for t in [wet] + o])

    for t in outs(): studio('removeTrack', track=t['id'], wait=0.3)
    studio('addOutputs', track=wet['id'], wait=0.6)
    check('asked for the outputs in use, it makes the one that has sounded', [t['pluginOut'] for t in outs()] == [1], [t['pluginOut'] for t in outs()])

    check('saved', saved()); time.sleep(3.0); stop(); start()
    check('an output track is still one after starting again', [t['pluginOut'] for t in outs()] == [1] and len(own()) == 2, [(t['name'], t['pluginOut']) for t in tracks()])
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
