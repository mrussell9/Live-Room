# Studio: folders inside folders. A folder can be put in another (never in itself or in what it holds); what is in
# it moves with it and stays straight after it; an outer folder's mute and solo act on everything inside, at any
# depth; deleting a folder as a track lets what is in it out one level; deleting it as a folder takes it all.
# The tone is at -70 dB: nothing is heard. Run: python3 Tests/nested_folders.py [folder for a picture]
import lr, sys, os, time, math, wave, struct
from lr import *
SHOTS = sys.argv[1] if len(sys.argv) > 1 else None
if SHOTS: os.environ['LIVEROOM_STUDIO_TEST'] = SHOTS
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def tracks(): return get('/state')['studio']['tracks']
def track(name): return next(x for x in tracks() if x['name'] == name)
def names(): return [t['name'] for t in tracks() if not t.get('master')]   # (without the Song master every song has, pinned first since 2026-12-13)
def parent(name):
    p = track(name)['parent']
    return next((t['name'] for t in tracks() if t['id'] == p), None) if p else None
def heard():
    f = lr.WORK + '/level.wav'
    studio('locate', pos=0); studio('capture', seconds=3.0); studio('play'); time.sleep(1.6)
    studio('stop', wait=0.4); studio('capture', file=f, wait=0.6)
    L = lr.readwav(f)[0][SR // 2: SR + SR // 4]
    return 10 * math.log10(sum(x * x for x in L) / max(1, len(L)) + 1e-16)

made_up_band(); start(); quiet_band()
try:
    tone = lr.WORK + '/tone.wav'; w = wave.open(tone, 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(SR)
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * 10 ** (-70 / 20) * math.sin(2 * math.pi * 150 * i / SR)))[:3] for i in range(SR * 2))); w.close()
    for n in ('Drums', 'Kit'): studio('addFolder', name=n, wait=0.3)
    for n in ('Kick', 'Snare', 'Room', 'Bass'): studio('addTrack', name=n, kind='audio', source='wet', wait=0.3)
    studio('addClip', track=track('Kick')['id'], file=tone, start=SR // 4, length=SR * 2, offset=0, wait=0.8)
    plain = heard(); check('the tone plays', -80 < plain < -60, plain)

    D, K = track('Drums')['id'], track('Kit')['id']
    studio('setParent', track=track('Kick')['id'], folder=K, wait=0.3); studio('setParent', track=track('Snare')['id'], folder=K, wait=0.3)
    studio('setParent', track=track('Room')['id'], folder=D, wait=0.3)
    studio('setParent', track=K, folder=D, wait=0.4)
    check('a folder goes inside another', parent('Kit') == 'Drums', parent('Kit'))
    check('and everything follows its folder, in order', names() == ['Drums', 'Room', 'Kit', 'Kick', 'Snare', 'Bass'], names())
    check('its tracks are still its own', parent('Kick') == 'Kit' and parent('Room') == 'Drums')
    studio('setParent', track=D, folder=K, wait=0.3)
    check('a folder never goes inside what it holds', parent('Drums') is None and parent('Kit') == 'Drums', (parent('Drums'), parent('Kit')))
    studio('setParent', track=D, folder=D, wait=0.3); check('nor inside itself', parent('Drums') is None)

    studio('set', track=D, name='mute', value=True, wait=0.4); check('muting the outer folder silences a track two folders down', heard() < -140)
    studio('set', track=D, name='mute', value=False, wait=0.3)
    studio('addClip', track=track('Bass')['id'], file=tone, start=SR // 4, length=SR * 2, offset=0, wait=0.8)
    both = heard(); check('two tracks play', abs(both - (plain + 6.02)) < 0.7, both - plain)
    studio('set', track=D, name='solo', value=True, wait=0.4); check('soloing the outer folder leaves only what is inside it', abs(heard() - plain) < 0.5, heard() - plain)
    studio('set', track=D, name='solo', value=False, wait=0.3)

    studio('moveTrack', track=D, to=6, wait=0.4)   # (the index counts the Song master at 0: 6 is the end of seven tracks)
    check('moving the outer folder takes all of it along', names() == ['Bass', 'Drums', 'Room', 'Kit', 'Kick', 'Snare'], names())
    if SHOTS:
        done = SHOTS + '/done.txt'
        if os.path.exists(done): os.remove(done)
        open(SHOTS + '/run.txt', 'w').write('do tab studio\nwait 500\nshot %s/nested.png\n' % SHOTS)
        for _ in range(100):
            if os.path.exists(done): break
            time.sleep(0.1)

    check('saved', saved()); time.sleep(3.0); stop(); start()
    check('it is all there after starting again', names() == ['Bass', 'Drums', 'Room', 'Kit', 'Kick', 'Snare'] and parent('Kit') == 'Drums' and parent('Snare') == 'Kit', names())

    studio('removeTrack', track=track('Kit')['id'], wait=0.4)
    check('removing the inner folder alone lets its tracks out one level', 'Kit' not in names() and parent('Kick') == 'Drums' == parent('Snare'), [(n, parent(n)) for n in names()])
    studio('undo', wait=0.4); check('undo puts it back', parent('Kit') == 'Drums' and parent('Kick') == 'Kit', [(n, parent(n)) for n in names()])
    studio('removeFolder', track=track('Drums')['id'], wait=0.5)
    check('deleting the outer folder takes everything inside, folders too', names() == ['Bass'], names())
    studio('undo', wait=0.4); check('and one undo brings it all back', names() == ['Bass', 'Drums', 'Room', 'Kit', 'Kick', 'Snare'], names())
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
