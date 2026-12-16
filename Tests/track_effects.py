# Studio: effect plugins on an audio track. One is added, heard, turned off and on, removed, brought back by
# undo, and is still there after Live Room is started again; a dry track takes them too, a MIDI track takes none. The tone used is at -90 dB, so
# nothing is heard. Run: python3 Tests/track_effects.py [plugin name, default Darkglass]
import lr, sys, time, math, wave, struct
from lr import *
PLUGIN = sys.argv[1] if len(sys.argv) > 1 else 'Darkglass'
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def tracks(): return get('/state')['studio']['tracks']
def track(name): return next(x for x in tracks() if x['name'] == name)
def effects(): return track('Take')['effects']
def loaded(seconds=40):
    for _ in range(seconds * 2):
        e = effects()
        if e and all(x['loaded'] or (x['status'] and x['status'] != 'Loading...') for x in e): break
        time.sleep(0.5)
    return effects()
def heard():
    f = lr.WORK + '/level.wav'
    studio('locate', pos=0); studio('capture', seconds=3.0); studio('play'); time.sleep(2.0)
    studio('stop', wait=0.4); studio('capture', file=f, wait=0.6)
    L = lr.readwav(f)[0][SR // 2: SR + SR // 2]
    return 10 * math.log10(sum(x * x for x in L) / max(1, len(L)) + 1e-16)

made_up_band(real_plugins=True); start(); quiet_band()
try:
    tone = lr.WORK + '/tone.wav'; w = wave.open(tone, 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(SR)
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * 10 ** (-90 / 20) * math.sin(2 * math.pi * 150 * i / SR)))[:3] for i in range(SR * 3))); w.close()
    studio('addTrack', name='Take', kind='audio', source='wet', wait=0.4)
    studio('addTrack', name='Bare', kind='audio', source='dry', wait=0.4)
    t = track('Take')['id']
    studio('addClip', track=t, file=tone, start=0, length=SR * 3, offset=0, wait=0.8)
    plain = heard(); check('the tone plays', -100 < plain < -85, plain)

    studio('addTrack', name='Notes', kind='midi', wait=0.4)
    studio('addEffect', track=track('Notes')['id'], plugin=PLUGIN, wait=0.5)
    check('a MIDI track takes no effect', not track('Notes')['effects'], track('Notes'))

    studio('addEffect', track=t, plugin=PLUGIN, wait=0.5)
    e = loaded(); check('an effect is added to the recorded track and loads', len(e) == 1 and e[0]['loaded'] and not e[0]['status'], e)
    fx = e[0]['id']; wet = heard()
    print('        plain %.1f dB, through %s %.1f dB' % (plain, e[0]['name'], wet))
    check('the track is heard through it', abs(wet - plain) > 1.0 and wet > -130, (plain, wet))

    studio('bypassEffect', effect=fx, on=True, wait=0.5); off = heard()
    check('turned off, the track plays as it was recorded', abs(off - plain) < 0.5, (plain, off))
    studio('bypassEffect', effect=fx, on=False, wait=0.5); on = heard()
    check('turned on again, it is heard through it again', abs(on - wet) < 1.5, (wet, on))

    studio('removeEffect', effect=fx, wait=0.6)
    check('removed, it is gone', not effects() and abs(heard() - plain) < 0.5)
    studio('undo', wait=0.6); e = loaded()
    check('undo brings it back, with its settings', len(e) == 1 and e[0]['loaded'] and e[0]['saved'] > 0, e)
    check('and it is heard again', abs(heard() - wet) < 1.5)

    # the dry track: the bare input, built on with effects of its own
    studio('set', track=t, name='mute', value=True, wait=0.3)
    d = track('Bare')['id']
    studio('addClip', track=d, file=tone, start=0, length=SR * 3, offset=0, wait=0.8)
    bare = heard(); check('a dry track plays as it was recorded', abs(bare - plain) < 0.5, (plain, bare))
    studio('addEffect', track=d, plugin=PLUGIN, wait=0.5)
    for _ in range(80):
        de = track('Bare')['effects']
        if de and (de[0]['loaded'] or (de[0]['status'] and de[0]['status'] != 'Loading...')): break
        time.sleep(0.5)
    check('a dry track takes an effect', len(de) == 1 and de[0]['loaded'], de)
    built = heard(); check('and is heard through it', abs(built - wet) < 1.5, (wet, built))
    studio('set', track=d, name='mute', value=True, wait=0.3)
    studio('set', track=t, name='mute', value=False, wait=0.3)

    check('saved', saved()); time.sleep(4.0); stop(); start()
    e = loaded(); check('it is still on the track after starting again', len(e) == 1 and e[0]['loaded'], e)
    check('and sounds the same', abs(heard() - wet) < 1.5)
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
