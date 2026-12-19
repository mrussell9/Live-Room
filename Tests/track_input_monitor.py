# Studio: hearing a track's own input (docs/track-inputs-plan.md 2.2, 8; step 3: the engine).
#
#   Hear it "when armed" (left to itself), "always", "never"; the track armed or not; the timeline stopped, playing and
#   recording: the input is in the Main mix or it is not, at its own size.
#   The gate trap: while the track is recorded over, what is already on it is silent and the input is still heard.
#   Every switch (Hear it, arming, a mute) is a fade of about 10 ms, never a step.
#   Through a track effect that delays its sound: heard late by what the engine says (inputDelay), the take on time
#   to the sample; and putting an effect in or taking it out under a heard input is a fade to nothing and back,
#   never a jump. (That part needs Apple's Audio Units in the tests' own scan: passed over without it.)
#
# One silent test copy with a band of its own (nobody in it). A made-up tone stands in for the interface's input
# (`studio do=inputSignal`): the interface's own input is never heard or recorded. Nothing of the real band is read.
#   python3 Tests/track_input_monitor.py
import math, os, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def state():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def by_id(st, i): return next((t for t in st['tracks'] if t['id'] == i), None)

PERIOD = 48          # the tone: one cycle in 48 samples (a quarter of it is 12 samples, for its size at every sample)
LEVEL = 0.25
R = 48000
F = lr.WORK + '/own-input-heard.wav'

def tone(level=LEVEL, mode='sine'):
    lr.studio('inputSignal', input=0, mode=mode, level=level, frequency=R / PERIOD, period=12000, delay=0, wait=0.2)

def size(x):
    """the tone's size (a sine's peak from its mean square) over the middle of what was captured"""
    mid = x[len(x) // 4: 3 * len(x) // 4]
    return math.sqrt(2 * sum(v * v for v in mid) / max(1, len(mid)))

def main_mix(seconds=0.5, during=None):
    """the Main mix as it is, stopped or rolling: both sides"""
    lr.studio('capture', seconds=6.0, always=True, wait=0.05)
    if during: during()
    else: time.sleep(seconds)
    lr.studio('capture', file=F, wait=0.4)
    return lr.readwav(F)[:2]

def heard(seconds=0.5):
    left, right = main_mix(seconds)
    return size(left), size(right)

def is_there(got, level=LEVEL): return all(abs(g - level) < level * 0.03 for g in got)
def is_absent(got): return all(g < 1e-5 for g in got)

def envelope(x):
    """the tone's size at every sample: a sine and itself a quarter cycle on"""
    q = PERIOD // 4
    return [math.sqrt(x[i] * x[i] + x[i + q] * x[i + q]) for i in range(len(x) - q)]

def fade(x, level, rising):
    """how a switch went in what was captured: (how many samples the tone took between 2% and 98% of its size,
    the largest change of its size from one sample to the next, the largest step of the samples themselves)"""
    env = envelope(x)
    low, high = 0.02 * level, 0.98 * level
    if rising:
        a = next((i for i, e in enumerate(env) if e > low), None)
        b = next((i for i, e in enumerate(env) if e > high), None)
    else:
        a = next((i for i, e in enumerate(env) if e < high), None)
        b = next((i for i in range(a or 0, len(env)) if env[i] < low), None)
    took = (b - a) if a is not None and b is not None else -1
    return took, max(abs(env[i + 1] - env[i]) for i in range(len(env) - 1)), max(abs(x[i + 1] - x[i]) for i in range(len(x) - 1))

def is_fade(what, x, level, rising, ms=10.0):
    took, env_step, step = fade(x, level, rising)
    whole = R * ms / 1000.0                       # the samples the whole way takes
    own = level * 2 * math.pi / PERIOD            # the tone's own largest step
    check('%s: a fade of %.1f ms (between 2%% and 98%%: %d samples, %.0f expected), its size never moving more than %.5f a sample (%.5f is the fade\'s own), no step in the samples (%.4f, the tone\'s own %.4f)'
          % (what, took / R * 1000.0 / 0.96, took, whole * 0.96, env_step, level / whole, step, own),
          abs(took - whole * 0.96) <= max(PERIOD, whole * 0.1) and env_step <= 3.0 * level / whole and step <= own * 1.02 + level / whole,
          (took, env_step, step))

effects = lr.real_plugins_cached()
lr.own_band()
if effects: lr.apple_effects_into(lr.DATA)
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    song = 'Hear it %d' % (time.time() % 100000)
    lr.studio('new', name=song, wait=1.0)
    lr.studio('countIn', bars=0)
    st = state()
    R = int(st.get('deviceRate', 0))
    if R <= 0 or st['trackInputs'] < 1:
        print('SKIPPED: this Mac offers the test copy no audio input (%d wired, device rate %d): nothing to hear' % (st['trackInputs'], R))
        sys.exit(lr.SKIPPED)
    check('the Main mix has its way out with nobody in the band', st['mainMixWired'] is True)
    tone()
    lr.studio('addAudioTrack', name='Voice', wait=0.4)
    T = state()['trackInput']
    def arm(on): lr.studio('armTrack', track=T, on=on, wait=0.25)
    def hear(mode): lr.studio('trackMonitor', track=T, mode=mode, wait=0.25)
    say('   (the device runs at %d Hz, blocks of %s: the tone is %.0f Hz at %.2f)' % (R, st.get('deviceBlock'), R / PERIOD, LEVEL))

    say('== 1. stopped and playing: when armed / always / never, armed or not')
    for rolling in (False, True):
        if rolling: lr.studio('locate', pos=0); lr.studio('play', wait=0.3)
        for mode, armed, want in (('auto', True, True), ('auto', False, False), ('on', False, True), ('on', True, True),
                                  ('off', True, False), ('off', False, False)):
            hear(mode); arm(armed)
            got = heard()
            t = by_id(state(), T)
            words = {'auto': 'when armed', 'on': 'always', 'off': 'never'}[mode]
            check('%s, Hear it %s, %s: %s (%.4f, %.4f), and the engine says so'
                  % ('playing' if rolling else 'stopped', words, 'armed' if armed else 'not armed', 'heard at its own size on both sides' if want else 'not heard', got[0], got[1]),
                  (is_there(got) if want else is_absent(got)) and t['inputHeard'] is want and state()['playing'] is rolling, (got, t['inputHeard']))
        if rolling: lr.studio('stop', wait=0.4)
    hear('auto'); arm(True)
    level = by_id(state(), T)['inputLevel']
    time.sleep(0.3)
    level = by_id(state(), T)['inputLevel']
    check('the input\'s own meter shows the tone as it comes in (%.3f)' % level, abs(level - LEVEL) < 0.01, level)

    say('== 2. every switch is a fade')
    for what, switch, rising in (('Hear it to never', lambda: hear('off'), False), ('Hear it back to when armed', lambda: hear('auto'), True),
                                 ('R off', lambda: arm(False), False), ('R on', lambda: arm(True), True)):
        left, _ = main_mix(during=lambda: (time.sleep(0.4), switch(), time.sleep(0.4)))
        is_fade(what, left, LEVEL, rising)
    for what, value, rising in (('a mute, stopped', True, False), ('and off again', False, True)):
        left, _ = main_mix(during=lambda: (time.sleep(0.4), lr.studio('set', track=T, name='mute', value=value, wait=0.1), time.sleep(0.4)))
        took, env_step, step = fade(left, LEVEL, rising)
        check('%s: the input goes %s without a step (its size moves %.5f a sample at most over %d samples, the samples %.4f)'
              % (what, 'in' if rising else 'out', env_step, took, step), took > 100 and env_step <= 3.0 * LEVEL / (R * 0.005) and (is_absent if not rising else is_there)((size(left[-R // 8:]),)),   # (a mute is the 5 ms every track's mute is)
              (took, env_step, step, size(left[-R // 8:])))

    say('== 3. recording: the gate trap')
    lr.studio('resetCounters')
    lr.studio('locate', pos=0)
    got = [None]
    def take(seconds=1.2):
        lr.studio('recordTake', wait=0.5)
        got[0] = state()['recording']
        time.sleep(seconds)
    left, right = main_mix(during=take)
    lr.studio('stop', wait=1.3)
    first = (size(left[-R // 2:]), size(right[-R // 2:]))
    check('a first take: the input is heard while it is recorded (%.4f, %.4f)' % first, got[0] and is_there(first), (got[0], first))
    st = state()
    check('...and is on the track: one clip', len(by_id(st, T)['clips']) == 1, by_id(st, T)['clips'])
    tone(0.1)
    lr.studio('locate', pos=0)
    left, right = main_mix(during=take)
    lr.studio('stop', wait=1.3)
    second = (size(left[-R // 2:]), size(right[-R // 2:]))
    check('a second take over it, the tone now at 0.10: only the input is heard (%.4f, %.4f), not what was on the track (0.25) with it'
          % second, got[0] and is_there(second, 0.1), second)
    hear('off')
    lr.studio('locate', pos=0)
    left, right = main_mix(during=take)
    lr.studio('stop', wait=1.3)
    third = (size(left[-R // 2:]), size(right[-R // 2:]))
    check('a third with Hear it at never: nothing is heard (%.6f, %.6f), and the take is still kept' % third,
          got[0] and is_absent(third) and len(by_id(state(), T)['clips']) >= 3, (third, len(by_id(state(), T)['clips'])))
    arm(False); tone(LEVEL, 'silence')
    lr.studio('locate', pos=0); lr.studio('play', wait=0.2)
    back = heard(0.5)
    lr.studio('stop', wait=0.4)
    check('played back, the newest take is what the track plays (0.10: %.4f, %.4f)' % back, is_there(back, 0.1), back)
    st = state()
    check('nothing dropped, no late block, no underrun (dropped %s, late blocks %s, underruns %s, slowest block %s us)'
          % (st['dropped'], st['lateBlocks'], st['underruns'], st['slowestBlockMicros']), st['dropped'] == 0 and st['lateBlocks'] == 0 and st['underruns'] == 0)

    # a track that has played, muted while nothing of it sounds, then armed: its gate must not be found open
    hear('auto'); tone(LEVEL)
    lr.studio('set', track=T, name='mute', value=True, wait=0.3)
    left, right = main_mix(during=lambda: (time.sleep(0.3), arm(True), time.sleep(0.3)))
    leak = max(max(abs(v) for v in left), max(abs(v) for v in right))
    check('muted while stopped, then armed: nothing of its input gets through the mute, not for a moment (the largest sample %.6f)' % leak,
          leak < 1e-6 and by_id(state(), T)['inputHeard'] is True, leak)
    lr.studio('set', track=T, name='mute', value=False, wait=0.3)
    check('...and with the mute off it is heard', is_there(heard()))

    # another song under a heard input: it fades, it is not cut
    left, _ = main_mix(during=lambda: (time.sleep(0.4), lr.studio('new', name=song + ' other', wait=0.6)))
    is_fade('another song opened under a heard input', left, LEVEL, False)
    check('...and nothing is heard in the new song', is_absent((size(left[-R // 8:]),)) and state()['project'] == song + ' other', state()['project'])

    say('== 4. through a track effect')
    if not effects:
        say('        passed over: no Apple Audio Units in the tests\' own plugin scan (python3 Tests/lr.py scan-plugins)')
    else:
        def loaded():
            for _ in range(80):
                e = by_id(lr.get('/state')['studio'], T)['effects']
                if e and all(x['loaded'] or (x['status'] and x['status'] != 'Loading...') for x in e): return e
                time.sleep(0.25)
            return by_id(lr.get('/state')['studio'], T)['effects']
        # a new song, so the track is empty again
        lr.studio('new', name=song + ' fx', wait=1.0); lr.studio('countIn', bars=0)
        tone(LEVEL)
        lr.studio('addAudioTrack', name='Through', wait=0.4)
        T = state()['trackInput']
        check('a new track, its input heard', is_there(heard()), by_id(state(), T))

        # in and out under the input being heard
        def put_in(): time.sleep(0.5); lr.studio('addEffect', track=T, plugin='AUPeakLimiter', wait=0.2); loaded(); time.sleep(0.6)
        left, _ = main_mix(during=put_in)
        e = loaded()
        if not (e and e[0]['loaded']):
            say('        AUPeakLimiter did not load here: the rest is passed over')
        else:
            late = e[0]['latency']
            env = envelope(left)
            env_step = max(abs(env[i + 1] - env[i]) for i in range(len(env) - 1))
            quiet = min(env[R // 4: len(env) - R // 4])
            check('an effect put in under a heard input: a fade to nothing (%.5f at its quietest) and back, its size never moving more than %.5f a sample (%.5f is the fade\'s own)'
                  % (quiet, env_step, LEVEL / (R * 0.01)), quiet < LEVEL * 0.03 and env_step <= 3.0 * LEVEL / (R * 0.01) and size(left[-R // 4:]) > LEVEL * 0.5, (quiet, env_step))
            t = by_id(state(), T)
            say('        %s delays its sound by %d samples; the engine says the input is heard %d late' % (e[0]['name'], late, t['inputDelay']))
            check('the engine says how late the input is heard: the effect\'s own delay', t['inputDelay'] == late, (t['inputDelay'], late))

            # heard late, recorded on time
            if late > 0:
                st = state()
                loop = st['graphLatency'] + st['deviceOut'] + st['deviceBlock'] + st['deviceIn']
                def first_impulse(delay):
                    lr.studio('inputSignal', input=0, mode='impulses', level=0.2, period=12000, delay=delay, wait=0.2)
                    lr.studio('locate', pos=0); lr.studio('capture', seconds=4.0); lr.studio('play'); time.sleep(0.9); lr.studio('stop', wait=0.4)
                    lr.studio('capture', file=F, wait=0.5)
                    x = lr.readwav(F)[0]
                    peak = max(abs(v) for v in x[6000:30000])
                    return next(i for i in range(6000, 30000) if abs(x[i]) >= peak * 0.999)
                through = first_impulse(0)
                lr.studio('bypassEffect', effect=e[0]['id'], on=True, wait=0.6)
                plain = first_impulse(0)
                lr.studio('bypassEffect', effect=e[0]['id'], on=False, wait=0.6)
                check('the input is heard that much late through it (the impulse at %d plain, %d through: %d later, the effect\'s delay %d)'
                      % (plain, through, through - plain, late), abs((through - plain) - late) <= 4, (plain, through, late))
                lr.studio('inputSignal', input=0, mode='impulses', level=0.2, period=12000, delay=loop, wait=0.2)
                lr.studio('locate', pos=0); lr.studio('recordTake', wait=0.5); time.sleep(1.4); lr.studio('stop', wait=1.4)
                st = state(); clips = by_id(st, T)['clips']
                check('a take through it: one clip', len(clips) == 1, clips)
                if clips:
                    clip = clips[0]
                    w = wave.open(st['folder'] + '/media/' + clip['file']); n, width, data = w.getnchannels(), w.getsampwidth(), w.readframes(w.getnframes()); w.close()
                    x = [int.from_bytes(data[i:i + width], 'little', signed=True) / float(1 << (8 * width - 1)) for i in range(0, len(data) - width * n + 1, width * n)]
                    at = [clip['start'] + (i - clip['offset']) for i, v in enumerate(x) if abs(v) > 0.1]
                    wanted = [p for p in range(0, clip['start'] + clip['length'] - loop, 12000) if p >= clip['start']]   # (the made-up impulses are made only while the timeline rolls, each late by the way round: the last stretch of a take, that long, has none)
                    check('...is the input as it came in, on time to the sample: not late, and not the effect\'s sound (%s)' % at[:5],
                          len(at) >= 3 and at == wanted and all(abs(abs(x[i]) - 0.2) < 1e-4 for i, v in enumerate(x) if abs(v) > 0.1), (at, wanted))
                lr.studio('undo', wait=0.4)
            tone(LEVEL)
            time.sleep(0.4)
            def take_out(): time.sleep(0.5); lr.studio('removeEffect', effect=e[0]['id'], wait=0.2); time.sleep(0.7)
            left, _ = main_mix(during=take_out)
            env = envelope(left)
            env_step = max(abs(env[i + 1] - env[i]) for i in range(len(env) - 1))
            quiet = min(env[R // 4: len(env) - R // 4])
            check('taken out again: a fade to nothing (%.5f) and back to the input as it is (%.4f), its size never moving more than %.5f a sample'
                  % (quiet, size(left[-R // 4:]), env_step), quiet < LEVEL * 0.03 and env_step <= 3.0 * LEVEL / (R * 0.01) and abs(size(left[-R // 4:]) - LEVEL) < LEVEL * 0.03, (quiet, env_step))   # (the size is measured over a quarter cycle: a fade that turns round at nothing reads 2.5% there)
    st = state()
    check('no heard input was cut because an effect was passed over, and no hold gave up (cut %s, given up %s)' % (st['inputsCut'], st['inputHoldsGivenUp']),
          st['inputsCut'] == 0 and st['inputHoldsGivenUp'] == 0, (st['inputsCut'], st['inputHoldsGivenUp']))
    lr.studio('inputSignal', input=0, mode='off')
finally:
    lr.stop()

print()
print('ALL PASS %d' % count[0] if not failures else 'FAILED %d of %d:\n  ' % (len(failures), count[0]) + '\n  '.join(failures))
sys.exit(1 if failures else 0)
