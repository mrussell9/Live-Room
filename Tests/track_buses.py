# Studio: buses, sends and the master. A track can play into a bus instead of the main mix, or send a share of its
# sound to one as well; a bus has its own volume, mute and effects; everything passes through the master last. Also:
# an effect can be moved earlier or later in a track's chain. The tone is at -70 dB: nothing is heard.
# Run: python3 Tests/track_buses.py
import lr, sys, time, math, wave, struct
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def tracks(): return get('/state')['studio']['tracks']
def track(name): return next(x for x in tracks() if x['name'] == name)
def loaded(name):
    for _ in range(80):
        e = track(name)['effects']
        if all(x['loaded'] or (x['status'] and x['status'] != 'Loading...') for x in e): break
        time.sleep(0.5)
    return track(name)['effects']
def take():
    f = lr.WORK + '/level.wav'
    studio('locate', pos=0); studio('capture', seconds=3.0); studio('play'); time.sleep(1.6)
    studio('stop', wait=0.4); studio('capture', file=f, wait=0.6)
    return lr.readwav(f)[0]
def heard():
    L = take()[SR // 2: SR + SR // 4]
    return 10 * math.log10(sum(x * x for x in L) / max(1, len(L)) + 1e-16)
def onset(samples): return next((i for i, x in enumerate(samples) if abs(x) > 5e-5), -1)

made_up_band(real_plugins=True); start(); quiet_band()   # (the Mac's Audio Units, from the tests' own scan)
try:
    tone = lr.WORK + '/tone.wav'; w = wave.open(tone, 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(SR)
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * 10 ** (-70 / 20) * math.sin(2 * math.pi * 150 * i / SR)))[:3] for i in range(SR * 2))); w.close()
    studio('addTrack', name='A', kind='audio', source='wet', wait=0.4); a = track('A')['id']
    studio('addClip', track=a, file=tone, start=SR // 4, length=SR * 2, offset=0, wait=0.8)
    plain = heard(); check('the tone plays', -80 < plain < -60, plain); at = onset(take())

    print('a bus')
    studio('addBus', name='Group', wait=0.4); g = track('Group'); bus = g['id']
    check('a bus is added', g['bus'] and not g['master'], g)
    studio('output', track=a, bus=bus, wait=0.4)
    check('the track plays into it', track('A')['output'] == bus, track('A'))
    check('and is heard as before', abs(heard() - plain) < 0.5)
    studio('set', track=bus, name='gainDb', value=-12, wait=0.3); check('the bus\'s volume turns it down', abs(heard() - (plain - 12)) < 0.7, heard() - plain)
    studio('set', track=bus, name='gainDb', value=0, wait=0.3)
    studio('set', track=bus, name='mute', value=True, wait=0.3); check('muting the bus silences it', heard() < -140)
    studio('set', track=bus, name='mute', value=False, wait=0.3)
    studio('addEffect', track=bus, plugin='AUPeakLimiter', wait=0.5); e = loaded('Group')
    if e and e[0]['loaded'] and e[0]['latency'] > 16:
        check('a bus effect that delays the sound is made up for', abs(onset(take()) - at) <= 12, (at, e[0]['latency']))
        studio('removeEffect', effect=e[0]['id'], wait=0.4)

    print('a send')
    studio('output', track=a, bus=0, wait=0.3); check('back to the main mix', track('A')['output'] == 0 and abs(heard() - plain) < 0.5)
    studio('send', track=a, bus=bus, db=0, on=True, wait=0.4)
    check('a send is kept on the track', track('A')['sends'] == [{'bus': bus, 'db': 0.0}], track('A')['sends'])
    both = heard(); check('the track is heard direct and through the bus as well', abs(both - (plain + 6.02)) < 0.7, both - plain)
    studio('send', track=a, bus=bus, db=-6, on=True, wait=0.4); less = heard()
    check('the send\'s level sets how much', abs(less - (plain + 20 * math.log10(1 + 10 ** (-6 / 20)))) < 0.7, less - plain)
    studio('addEffect', track=bus, plugin='AUHipass', wait=0.5); e = loaded('Group')
    if e and e[0]['loaded']:
        check('what was sent passes through the bus\'s effects', abs(heard() - plain) < 0.7, heard() - plain)   # (the filter takes this low tone away)
        studio('removeEffect', effect=e[0]['id'], wait=0.4)
    studio('send', track=a, bus=bus, on=False, wait=0.4); check('the send is taken off', track('A')['sends'] == [] and abs(heard() - plain) < 0.5)

    print('solo')
    studio('addTrack', name='B', kind='audio', source='wet', wait=0.4); b = track('B')['id']
    studio('addClip', track=b, file=tone, start=SR // 4, length=SR * 2, offset=0, wait=0.8)
    studio('output', track=a, bus=bus, wait=0.3); two = heard(); check('two tracks', abs(two - (plain + 6.02)) < 0.7, two - plain)
    studio('set', track=bus, name='solo', value=True, wait=0.3); check('soloing the bus leaves only what plays into it', abs(heard() - plain) < 0.7, heard() - plain)
    studio('set', track=bus, name='solo', value=False, wait=0.2)
    studio('set', track=a, name='solo', value=True, wait=0.3); check('soloing a track keeps the bus it plays into', abs(heard() - plain) < 0.7, heard() - plain)
    studio('set', track=a, name='solo', value=False, wait=0.2); studio('set', track=b, name='mute', value=True, wait=0.3)

    print('the master')
    m = track('Song master')   # (every song has one, from the start: docs/stage4-plan.md 1.5)
    check('the song has its master', m['bus'] and m['master'], m)
    studio('addBus', name='Second master', master=True, wait=0.4); check('there is only ever one', not any(x['name'] == 'Second master' for x in tracks()))
    check('everything is heard through it', abs(heard() - plain) < 0.5)
    studio('set', track=m['id'], name='gainDb', value=-20, wait=0.3); check('its volume turns the whole song down', abs(heard() - (plain - 20)) < 0.7, heard() - plain)
    studio('set', track=m['id'], name='gainDb', value=0, wait=0.3)
    studio('addEffect', track=m['id'], plugin='AUHipass', wait=0.5); e = loaded('Song master')
    if e and e[0]['loaded']: check('its effects are on everything', heard() < plain - 30, heard() - plain); studio('removeEffect', effect=e[0]['id'], wait=0.4)

    print('the order of effects')
    studio('addEffect', track=a, plugin='AUHipass', wait=0.5); studio('addEffect', track=a, plugin='AUDelay', wait=0.5); e = loaded('A')
    names = [x['name'] for x in e]; studio('moveEffect', effect=e[1]['id'], by=-1, wait=0.5)
    check('an effect moves earlier', [x['name'] for x in track('A')['effects']] == names[::-1], track('A')['effects'])
    studio('undo', wait=0.5); check('and undo puts it back', [x['name'] for x in track('A')['effects']] == names)
    for x in track('A')['effects']: studio('removeEffect', effect=x['id'], wait=0.3)

    print('kept')
    check('saved', saved()); time.sleep(3.0); stop(); start()
    check('the bus, the master and the routing are there after starting again',
          track('A')['output'] == track('Group')['id'] and track('Group')['bus'] and track('Song master')['master'], (track('A'), track('Group')))
    check('and it sounds the same', abs(heard() - plain) < 0.5)
    studio('removeTrack', track=track('Group')['id'], wait=0.5)
    check('with its bus deleted, a track plays into the main mix again', track('A')['output'] == 0 and abs(heard() - plain) < 0.5, track('A'))
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
