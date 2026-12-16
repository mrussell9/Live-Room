# Studio: track effects in time. An effect that delays its track's sound (a limiter looking ahead, a pitch shifter) is
# made up for, so the track stays in time with the others; and an effect's tail (an echo, a reverb) rings on after the
# timeline stops. The tone used is at -80 dB: nothing is heard. Run: python3 Tests/track_effect_timing.py
import lr, sys, time, math, wave, struct
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def track(name): return next(x for x in get('/state')['studio']['tracks'] if x['name'] == name)
def loaded(name):
    for _ in range(80):
        e = track(name)['effects']
        if e and all(x['loaded'] or (x['status'] and x['status'] != 'Loading...') for x in e): break
        time.sleep(0.5)
    return track(name)['effects']
def take(seconds, always=False):
    f = lr.WORK + '/level.wav'
    studio('locate', pos=0); studio('capture', seconds=4.0, always=always); studio('play'); time.sleep(seconds)
    studio('stop', wait=1.6 if always else 0.4); studio('capture', file=f, wait=0.6)
    return lr.readwav(f)[0]
def onset(samples): return next((i for i, x in enumerate(samples) if abs(x) > 2e-5), -1)
def db(samples): return 10 * math.log10(sum(x * x for x in samples) / max(1, len(samples)) + 1e-18)

made_up_band(real_plugins=True); start(); quiet_band()   # (the Mac's Audio Units, from the tests' own scan)
try:
    tone = lr.WORK + '/tone.wav'; w = wave.open(tone, 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(SR)
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * 10 ** (-80 / 20) * math.sin(2 * math.pi * 1000 * i / SR)))[:3] for i in range(SR))); w.close()
    studio('addTrack', name='Late', kind='audio', source='wet', wait=0.4); t = track('Late')['id']
    studio('addClip', track=t, file=tone, start=SR // 2, length=SR, offset=0, wait=0.8)
    plain = onset(take(1.2)); check('the tone starts half a second in', abs(plain - SR // 2) < 512, plain)   # (give or take what the test's own tap adds)

    # an effect that delays what passes through it
    late = None
    for name in ('AUPeakLimiter', 'AUNewPitch', 'AUPitch', 'AUMultibandCompressor'):
        studio('addEffect', track=t, plugin=name, wait=0.5); e = loaded('Late')
        if e and e[0]['loaded'] and e[0]['latency'] > 16: late = e[0]; break
        if e: studio('removeEffect', effect=e[0]['id'], wait=0.4)
    if late is None: print('        no installed effect delays its sound: the timing check is passed over')
    else:
        through = onset(take(1.2))
        print('        %s is %d samples late; the tone starts at %d plain, %d through it' % (late['name'], late['latency'], plain, through))
        check('a track through an effect that delays it still starts in time', abs(through - plain) <= max(8, late['latency'] // 8), (plain, through, late['latency']))
        studio('removeEffect', effect=late['id'], wait=0.5)

    # a tail: an echo goes on sounding after the timeline has stopped
    studio('addEffect', track=t, plugin='AUDelay', wait=0.5); e = loaded('Late')
    if not (e and e[0]['loaded']): print('        AUDelay is not here: the tail check is passed over')
    else:
        heard = take(1.6, always=True)   # the tone runs 0.5 .. 1.5 s; stopped at about 1.6 s; the echo comes a second after the tone
        first = onset(heard); after = heard[first + int(SR * 1.3): first + int(SR * 1.9)]
        print('        %.1f dB in the six tenths of a second after the stop' % db(after))
        check('an echo rings on after the timeline stops', db(after) > -120, db(after))
        studio('bypassEffect', effect=e[0]['id'], on=True, wait=0.5); heard = take(1.6, always=True); first = onset(heard)
        check('and with the effect off there is nothing after the stop', db(heard[first + int(SR * 1.3): first + int(SR * 1.9)]) < -150)
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
