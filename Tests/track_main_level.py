# Studio: a recorded track (wet or dry) plays at its player's volume in the main mix, as that is now. A take is recorded
# before that volume, so without this the room's balance is lost on playback. A track of no one plays at its own
# volume alone. The tone used is at -70 dB: nothing is heard. Run: python3 Tests/track_main_level.py
import lr, sys, time, math, wave, struct
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def tracks(): return get('/state')['studio']['tracks']
def heard():
    """plays two seconds of the song and says how loud the main mix was, in dB"""
    f = lr.WORK + '/level.wav'
    studio('locate', pos=0); studio('capture', seconds=3.0); studio('play'); time.sleep(2.0)
    studio('stop', wait=0.4); studio('capture', file=f, wait=0.6)
    L = lr.readwav(f)[0][SR // 2: SR + SR // 2]
    return 10 * math.log10(sum(x * x for x in L) / max(1, len(L)) + 1e-14)

fresh_band(); start(); quiet_band()
try:
    tone = lr.WORK + '/tone.wav'; w = wave.open(tone, 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(SR)
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * 10 ** (-70 / 20) * math.sin(2 * math.pi * 150 * i / SR)))[:3] for i in range(SR * 3))); w.close()
    studio('addTrack', name='Drums take', kind='audio', source='wet', member=lr.DRUMS, wait=0.4)
    t = next(x for x in tracks() if x['name'] == 'Drums take')
    studio('addClip', track=t['id'], file=tone, start=0, length=SR * 3, offset=0, wait=0.8)

    cmd(a='volume', id=lr.DRUMS, db=0, wait=0.4); at0 = heard()
    cmd(a='volume', id=lr.DRUMS, db=-20, wait=0.4); at20 = heard()
    check('the tone is heard in the main mix', -80 < at0 < -65, at0)
    check('the player\'s main mix volume turns their recorded track down with it', abs((at0 - at20) - 20) < 1.5, (at0, at20))
    cmd(a='volume', id=lr.DRUMS, db=6, wait=0.4); up = heard()
    check('and up', abs((up - at0) - 6) < 1.5, (at0, up))

    # the dry track: the bare input, straight into the mix (not through the player's plugin), at the same level
    studio('set', track=t['id'], name='mute', value=True, wait=0.3)
    studio('addTrack', name='Drums bare', kind='audio', source='dry', member=lr.DRUMS, wait=0.4)
    d = next(x for x in tracks() if x['name'] == 'Drums bare')
    studio('addClip', track=d['id'], file=tone, start=0, length=SR * 3, offset=0, wait=0.8)
    cmd(a='volume', id=lr.DRUMS, db=0, wait=0.4); bare0 = heard()
    check('a dry track plays the bare recording into the mix', abs(bare0 - at0) < 1.5, (at0, bare0))
    cmd(a='volume', id=lr.DRUMS, db=-20, wait=0.4); bare20 = heard()
    check('at its player\'s main mix volume too', abs((bare0 - bare20) - 20) < 1.5, (bare0, bare20))
    studio('set', track=d['id'], name='mute', value=True, wait=0.3)
    studio('set', track=t['id'], name='mute', value=False, wait=0.3)

    studio('set', track=t['id'], name='member', value='', wait=0.4)
    cmd(a='volume', id=lr.DRUMS, db=-20, wait=0.4); alone = heard()
    check('a track of no one plays at its own volume alone', abs(alone - at0) < 1.5, (at0, alone))
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
