# Studio: ordinary playback is the same as before the track inputs (docs/track-inputs-plan.md step 6; the architect's check, realtime-rules 3.12).
#
#   A fixture song of ordinary tracks (no track has an input): four audio tracks of made-up clips at different levels and
#   pans, one muted, one through a bus with a send, one through an Apple limiter (when the tests' own plugin scan has the
#   Apple Audio Units), a fade, and the Song master. Exported offline, mix and stems, into a folder.
#
#   python3 Tests/export_same.py run <folder>           exports the fixture song with the copy that LIVEROOM_TEST_APP names
#                                                         (the current build-drums, if it is not set) into <folder>
#   python3 Tests/export_same.py compare <a> <b>        compares the two folders' files sample for sample; exit 1 on any difference
#
# The comparison against the code before the track inputs was made once, by hand, with a build of the commit before them in
# a folder of its own (git worktree); nothing else is meant to run an older build. One silent test copy, a band of its own.
import array, math, os, random, shutil, struct, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

def say(text=''): print(text); sys.stdout.flush()

def state():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now

def clip_file(path, rate, seconds, seed, kind):
    """a made-up stereo clip, the same bytes every time: a tone with a click train (kind 0), noise (1), a loud tone (2)"""
    rnd = random.Random(seed); n = int(rate * seconds); w = wave.open(path, 'wb'); w.setnchannels(2); w.setsampwidth(3); w.setframerate(rate)
    out = bytearray()
    for i in range(n):
        if kind == 0:   l = 0.3 * math.sin(2 * math.pi * 220 * i / rate) + (0.5 if i % 6000 == 0 else 0.0); r = 0.25 * math.sin(2 * math.pi * 330 * i / rate)
        elif kind == 1: l = rnd.uniform(-0.2, 0.2); r = rnd.uniform(-0.2, 0.2)
        else:           l = 0.95 * math.sin(2 * math.pi * 110 * i / rate); r = 0.9 * math.sin(2 * math.pi * 165 * i / rate)
        for v in (l, r): out += struct.pack('<i', int(8388607 * v))[:3]
    w.writeframes(bytes(out)); w.close()

def run(folder):
    shutil.rmtree(folder, ignore_errors=True); os.makedirs(folder)
    lr.own_band()
    apple = os.path.exists(lr._plugin_cache() + '/plugins.xml')
    if apple:
        try: lr.apple_effects_into(lr.DATA)
        except SystemExit: apple = False
    lr.start(wait_for_kit=False); time.sleep(2.5)
    try:
        lr.studio('new', name='Same export', wait=1.0); lr.studio('countIn', bars=0)
        st = state(); R = int(st['deviceRate'])
        if R <= 0: print('SKIPPED: no audio device rate'); sys.exit(lr.SKIPPED)
        say('copy: %s' % lr.APP); say('device %d Hz, block %s, Apple effects %s' % (R, st.get('deviceBlock'), 'yes' if apple else 'no'))
        lengths = int(R * 2.5)
        names = ['Tone', 'Noise', 'Loud', 'Bussed', 'Plain']   # (Plain: Loud's twin with no effect, to show that the effects act)
        for k, name in enumerate(names):
            f = lr.WORK + '/fixture-%d.wav' % k; clip_file(f, R, 2.5, 100 + k, [0, 1, 2, 0, 2][k])
            lr.studio('addTrack', name=name, kind='audio', member=0, source='wet', wait=0.3)
            tid = next(t['id'] for t in state()['tracks'] if t['name'] == name)
            lr.studio('addClip', track=tid, file=f, start=int(R * 0.1 * k), length=lengths, offset=0, wait=0.6)
        ids = {t['name']: t['id'] for t in state()['tracks']}
        for name, gain, pan in (('Tone', -3.0, -0.6), ('Noise', -9.0, 0.5), ('Loud', 6.0, 0.0), ('Bussed', -6.0, 0.2), ('Plain', 6.0, 0.0)):
            lr.studio('set', track=ids[name], name='gainDb', value=gain, wait=0.1); lr.studio('set', track=ids[name], name='pan', value=pan, wait=0.1)
        lr.studio('addBus', name='Send bus', master=False, wait=0.4)
        bus = next(t['id'] for t in state()['tracks'] if t['name'] == 'Send bus')
        lr.studio('send', track=ids['Bussed'], bus=bus, db=-4.0, **{'on': True}); time.sleep(0.2)
        lr.studio('output', track=ids['Noise'], bus=bus, wait=0.2)
        clips = next(t for t in state()['tracks'] if t['id'] == ids['Tone'])['clips']
        lr.studio('fades', clip=clips[0]['id'], **{'in': int(R * 0.2), 'out': int(R * 0.3)}); time.sleep(0.2)
        if apple:
            lr.studio('addEffect', track=ids['Loud'], plugin='AUPeakLimiter', wait=1.5)   # (Loud and Plain are +6 dB: 1.7 on the peaks, over the limiter's ceiling)
            for _ in range(40):
                eff = next(t for t in state()['tracks'] if t['id'] == ids['Loud'])['effects']
                if len(eff) == 1: break
                time.sleep(0.25)
            say('Loud has effects: %s' % [e.get('name', e) for e in eff])
        lr.studio('addTrack', name='Muted', kind='audio', member=0, source='wet', wait=0.3)
        m = next(t['id'] for t in state()['tracks'] if t['name'] == 'Muted')
        lr.studio('addClip', track=m, file=lr.WORK + '/fixture-1.wav', start=0, length=lengths, offset=0, wait=0.6)
        lr.studio('set', track=m, name='mute', value=True, wait=0.2)
        say('tracks: %s' % [t['name'] for t in state()['tracks']])
        for stems in (False, True):
            out = folder + ('/stems' if stems else '/mix')
            lr.studio('export', folder=out, wait=0.4, **{'from': 0, 'to': int(R * 3.0), 'stems': stems})
            for _ in range(600):
                if not state()['exporting']: break
                time.sleep(0.1)
            say('exported %s: %s' % ('stems' if stems else 'the mix', sorted(os.listdir(out)) if os.path.isdir(out) else 'NOTHING'))
        st = state(); say('last export said: %r' % st['exported'])
        if apple:
            ca, wa, ra, da = samples(folder + '/stems/Same export - Loud.wav'); cb, wb, rb, db = samples(folder + '/stems/Same export - Plain.wav')
            n = min(len(da), len(db)) // wa; diff = 0; peak = 0
            for i in range(0, n * wa, wa):
                x = int.from_bytes(da[i:i + wa], 'little', signed=True); y = int.from_bytes(db[i:i + wa], 'little', signed=True)
                if x != y: diff += 1; peak = max(peak, abs(x - y))
            top = lambda d: max(abs(int.from_bytes(d[i:i + wa], 'little', signed=True)) for i in range(0, len(d) - wa + 1, wa)) / float(1 << (8 * wa - 1))
            say('the limiter acts: Loud against its twin Plain differ in %d of %d samples, by up to %.4f; their peaks %.4f and %.4f' % (diff, n, peak / float(1 << (8 * wa - 1)), top(da), top(db)))
            if diff == 0: say('FAIL the effects did nothing'); sys.exit(1)
    finally:
        lr.stop()

def samples(path):
    w = wave.open(path, 'rb'); ch, width, n, rate = w.getnchannels(), w.getsampwidth(), w.getnframes(), w.getframerate(); raw = w.readframes(n); w.close()
    return ch, width, rate, raw

def tree(folder):
    return sorted(os.path.relpath(os.path.join(d, f), folder) for d, _, fs in os.walk(folder) for f in fs if f.endswith('.wav'))

def compare(a, b):
    fa, fb = tree(a), tree(b); bad = []
    say('files in %s: %d, in %s: %d' % (a, len(fa), b, len(fb)))
    if not fa or fa != fb: say('FAIL the two folders do not hold the same files: %s vs %s' % (fa, fb)); return 1
    total = 0; peak = 0.0
    for f in fa:
        ca, wa, ra, da = samples(os.path.join(a, f)); cb, wb, rb, db = samples(os.path.join(b, f))
        if (ca, wa, ra) != (cb, wb, rb): say('FAIL %s: format %s vs %s' % (f, (ca, wa, ra), (cb, wb, rb))); bad.append(f); continue
        n = min(len(da), len(db)) // wa; scale = float(1 << (8 * wa - 1)); differing = 0; biggest = 0; loud = 0
        for i in range(0, n * wa, wa):
            x = int.from_bytes(da[i:i + wa], 'little', signed=True); y = int.from_bytes(db[i:i + wa], 'little', signed=True)
            loud = max(loud, abs(x))
            if x != y: differing += 1; biggest = max(biggest, abs(x - y))
        same = len(da) == len(db) and differing == 0
        say('%s %s: %d channels, %d frames vs %d, loudest sample %.4f, differing samples %d, largest difference %.3g%s' %
            ('ok  ' if same else 'FAIL', f, ca, len(da) // (wa * ca), len(db) // (wb * cb), loud / scale, differing, biggest / scale,
             '' if same else ' (bytes %s)' % ('same length' if len(da) == len(db) else 'of different length')))
        total += n; peak = max(peak, biggest / scale)
        if not same: bad.append(f)
    say('%d files, %d samples compared, largest difference anywhere %.3g' % (len(fa), total, peak))
    say('SAME, sample for sample' if not bad else 'DIFFERENT: %s' % bad)
    return 1 if bad else 0

if len(sys.argv) == 3 and sys.argv[1] == 'run': run(sys.argv[2])
elif len(sys.argv) == 4 and sys.argv[1] == 'compare': sys.exit(compare(sys.argv[2], sys.argv[3]))
else: print(__doc__ if __doc__ else 'run <folder> | compare <a> <b>'); sys.exit(2)
