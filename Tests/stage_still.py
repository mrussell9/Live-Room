# The still room's cost (docs/stage-photoreal-plan.md 10.3): what the photoreal Stage adds to the app's memory, and
# whether building its pictures disturbs the audio thread. A full band in the room at one window size, in a test copy:
#   1. memory: the copy's footprint (vmmap -summary: now, the highest it reached, and by kind) once the band is in the
#      room, after use (the band composited again and again, Player settings opened and closed, the window made larger
#      and smaller) and after a rest; the same band and the same steps without the art (the plain room); the difference, the middle of
#      --runs runs. The footprint differs between runs: one run is not a figure.
#   2. --sound: the band's amp plugins are loaded either way; with this the same number of seconds at rest and in use
#      are compared for late blocks, the device's own count and the slowest block (nothing is heard: no inputs, and
#      the helpers mute a test copy).
#   3. --picture <file.png>: the composite in view written out, to hold one build's picture against another's.
#   python3 Tests/stage_still.py [catalogue folder] [--runs N] [--size W H] [--maximise] [--players N] [--sound] [--amps] [--only art|plain] [--picture file]
#   --maximise: the window made as large as the screen allows (a screen's real row), after it starts at --size
#   On Windows (docs/windows-port-plan.md 2.3.1, point 7): the band is the made-up band of eight on the built-in amp
#   (Tests/stage_reference.py's; no plugin of this computer's), the memory is the copy's own figures from the Stage's dump
#   (the private working set as "now", the highest private commit as "highest", the commit and the graphics card's
#   memory by kind), and with the art the room's paint is timed (`room paint 50`): the first paint of a new frame and
#   the middle and worst of 50 repaints.
#   --amps: six amp plugins in the band instead of three, two each of Tone King, Nolly and Darkglass: the six-plugin late-block
#           count that Tests/stage_live.py made for the dropped 3D room, kept here (plan 10.7). The memory figures are then of
#           another band: compare like with like
# The figures in the plan (10.3) under "the earlier room" are of woodroom-a (fourteen places, twelve players), measured
# before the app's places became the eight of woodroom-b. Give the folder of a catalogue that fits the app's eight places
# (the stage-artist's build-art/still-catalogue until it is in Assets/stage); with one that does not fit, the app refuses
# it and this test says so and stops.
# The band is made with the phone's commands (Tests/stage_leads.py's helpers), as a band is in the other Stage tests: the
# Add player sheet this test used to drive is not the way players are added any more.
# Silent test copy with its own data folder (Tests/lr.py); never the real app. One copy at a time.
import functools, json, os, re, shutil, statistics, subprocess, sys, time
print = functools.partial(print, flush=True)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import stage_leads as L

def option(name, count, default):
    if name not in sys.argv: return default
    i = sys.argv.index(name)
    got = sys.argv[i + 1:i + 1 + count]
    del sys.argv[i:i + 1 + count]
    return True if count == 0 else (got[0] if count == 1 else got)

RUNS = int(option('--runs', 1, '3'))
SIZE = tuple(int(v) for v in option('--size', 2, ('1440', '900')))
PLAYERS = int(option('--players', 1, '8'))
SOUND = option('--sound', 0, False)
AMPS = option('--amps', 0, False)
ONLY = option('--only', 1, '')
PICTURE = option('--picture', 1, '')
MAXIMISE = option('--maximise', 0, False)
BUNDLED = os.path.normpath(os.path.dirname(lr.APP) + ('/Resources/stage' if lr.WIN else '/../Resources/stage'))   # (Windows: Resources beside the exe)
ART = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else BUNDLED
DRIVE = lr.WORK + '/drive'
USES = 20          # composites in the "use" part
LARGER = (SIZE[0] + 200, SIZE[1] + 120)
# (kind, plugin, acoustic): the amp sims are loaded, so the room shows each player's own amp and the audio thread has work;
# drums, keys and vocals get no plugin asked for. The first eight are the band of the app's eight places.
BAND = [('Guitar', 'Tone King', False), ('Bass', 'Darkglass', False), ('Drums', None, False), ('Keys', None, False),
        ('Vocals', None, False), ('Guitar', 'Nolly', False), ('Vocals', None, False), ('Guitar', None, True),
        ('Bass', 'Darkglass', False), ('Keys', None, False), ('Vocals', None, False), ('Drums', None, False)]

# --amps: six of the eight play through an amp plugin, for the audio count (with --sound: late blocks in use and at rest)
if AMPS:
    BAND[4] = ('Guitar', 'Nolly', False)
    BAND[6] = ('Guitar', 'Tone King', False)
    BAND[7] = ('Bass', 'Darkglass', False)

failures, count = [], [0]
def check(what, ok, detail=None):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail is None else '   %r' % (detail,)))
    if not ok: failures.append(what)

def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read()
            if text.strip() != 'ok': print('driver:', text.strip())
            return text.strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def dump():
    f = DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f)
    return json.load(open(f))

def settled(art, timeout=30.0):
    if not art:
        time.sleep(0.3)
        return dump()
    end = time.time() + timeout
    while True:
        d = dump()
        rv = d.get('roomView', {})
        if (not rv.get('busy') and rv.get('frame', {}).get('current')) or time.time() > end: return d
        time.sleep(0.2)

def megabytes(text):
    m = re.match(r'([\d.]+)([KMG])', text)
    return float(m.group(1)) * {'K': 1 / 1024, 'M': 1, 'G': 1024}[m.group(2)] if m else 0.0

def memory(pid):
    """the footprint now, the highest it has been, and the dirty and swapped megabytes of the kinds that matter here"""
    if lr.WIN:   # (no vmmap: the copy's own figures, PlatformWin.cpp; "highest" is the private commit's peak)
        rv = dump().get('roomView', {})
        return {'now': rv.get('footprintMB', 0.0), 'peak': rv.get('peakCommitMB', 0.0),
                'kinds': {'commit': round(rv.get('commitMB', 0.0), 1), 'card': round(rv.get('cardMB', 0.0), 1)}}
    out = subprocess.run(['vmmap', '-summary', str(pid)], capture_output=True, text=True).stdout
    r = {'kinds': {}}
    for l in out.splitlines():
        if l.startswith('Physical footprint:'): r['now'] = megabytes(l.split(':')[1].strip())
        elif l.startswith('Physical footprint (peak):'): r['peak'] = megabytes(l.split(':')[1].strip())
        else:
            m = re.match(r'(MALLOC_LARGE(?: \(empty\))?|MALLOC_SMALL|MALLOC_TINY|CG image|CoreGraphics|IOSurface|ImageIO|IOAccelerator|VM_ALLOCATE|mapped file)\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)', l)
            if m: r['kinds'][m.group(1)] = round(megabytes(m.group(4)) + megabytes(m.group(5)), 1)   # dirty + swapped
    return r

def audio():
    st = lr.get('/state')['studio']
    return {k: st.get(k) for k in ('lateBlocks', 'underruns', 'slowestBlockMicros', 'deviceXruns', 'blocks', 'blockMicros')}

def use(art, d):
    """the band composited again, Player settings opened and closed, the window larger and smaller: USES changes"""
    first = d['markers'][0]['player']
    for k in range(USES):
        if k % 5 == 4:   run('do stagetab select %s' % ('none' if k % 10 == 9 else '%d' % first), 'wait 300')
        elif k % 5 == 2 and MAXIMISE: run('maximise off' if k % 10 == 2 else 'maximise', 'wait 300')
        elif k % 5 == 2: run('size %d %d' % (LARGER if k % 10 == 2 else SIZE), 'wait 300')
        elif art:        run('do stagetab room again', 'wait 100')
        else:            run('wait 100')
        settled(art)
    run('maximise' if MAXIMISE else 'size %d %d' % SIZE, 'do stagetab select none', 'wait 300')
    return settled(art)

def one(art, n):
    shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
    lr.plugins_into(lr.DATA, real=not lr.WIN)   # (the tests' own scan of this Mac's plugins; skipped without it)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    if art and ART != BUNDLED: os.environ['LIVEROOM_STAGE_ART'] = ART
    else: os.environ.pop('LIVEROOM_STAGE_ART', None)
    os.environ['LIVEROOM_NO_STAGE_ART'] = '' if art else '1'
    pid = None
    for _ in range(240):   # (another session's test copy may be running: wait for it, never stop it)
        if not lr.running_test_copies():
            try: pid = lr.start(wait_for_kit=False, args=('--size', str(SIZE[0]), str(SIZE[1]))); break
            except RuntimeError as e:
                if 'another test copy' not in str(e): raise
        time.sleep(5)
    if pid is None: raise Exception('another test copy ran for twenty minutes: gave up')
    r = {}
    try:
        time.sleep(2)
        run('do tab stage', 'wait 600')
        if MAXIMISE: run('maximise', 'wait 1500')
        if lr.WIN:
            from stage_reference import made_up_eight
            made_up_eight()
        else:
            for i in range(PLAYERS):
                kind, plugin, acoustic = BAND[i % len(BAND)]
                L.add(kind, plugin, acoustic)   # (a plugin that is not on this Mac is said at the end, and the player stands without it)
        run('wait 600')
        run('do stagetab select none', 'do stagetab quiet', 'wait 1500')
        d = settled(art)
        if art and not d.get('photoreal'):
            # (the app's places are the eight of woodroom-b: a catalogue of another room's places is refused)
            print('skipped: this copy has no catalogue that fits its places (%s)' % ART); lr.stop(); sys.exit(0)
        if n == 0:
            check('%s: the Stage is %s' % ('art' if art else 'plain', 'the photoreal room' if art else 'the plain room (no pictures)'), bool(d.get('photoreal')) == art)
            if art:
                f = d['roomView']['frame']
                print('        composite %dx%d in %.0f ms (plate %.0f ms); held: picture %.1f, plate at this size %.1f, decoded layers %.1f, layers at this size %.1f, outlines and patches %.1f, masks %.2f MB'
                      % (f['w'], f['h'], f['ms'], f['baseMs'], f['pictureMB'], f['baseMB'], f['cacheMB'], f.get('scaledMB', 0), f['outlineMB'], f['maskMB']))
        r['loaded'] = memory(pid)
        if art and lr.WIN and n == 0:   # (the room's paint on this computer's drawing: the plan's 2.3.1, point 5)
            pf = DRIVE + '/paint.json'
            if os.path.exists(pf): os.remove(pf)
            run('do stagetab room paint 50 ' + pf)
            for _ in range(300):
                if os.path.exists(pf): break
                time.sleep(0.1)
            if os.path.exists(pf):
                p = json.load(open(pf)); r['paint'] = p
                print('        paint (room %dx%d pt, picture %dx%d): the first of a new frame %.1f ms%s; then 50: middle %.2f ms, worst %.2f ms'
                      % (p['roomW'], p['roomH'], p.get('w', 0), p.get('h', 0), p['firstMs'], ' (with the fade)' if p['firstWhileFading'] else '', p['middleMs'], p['worstMs']))
            else:
                check('the room\'s paint was timed', False)
            settled(art)
        if SOUND:
            seconds = None
            for name in ('use', 'rest'):
                lr.studio('resetCounters', wait=0.3)
                before = audio(); t0 = time.time()
                if name == 'use': use(art, d)
                else: time.sleep(seconds)
                seconds = time.time() - t0
                a = audio()
                a['deviceXruns'] = (a['deviceXruns'] or 0) - (before['deviceXruns'] or 0)
                a['seconds'] = round(seconds, 1)
                a['meanBlockMicros'] = round((a['blockMicros'] or 0) / max(1, a['blocks'] or 1), 1)
                r['audio_' + name] = a
        else:
            use(art, d)
        r['used'] = memory(pid)
        time.sleep(5)
        r['rested'] = memory(pid)
        if art and PICTURE and n == 0:
            check('the composite written to ' + PICTURE, run('do stagetab room picture ' + PICTURE))
    finally:
        lr.stop()
    return r

def middle(values): return statistics.median(values)

if __name__ == '__main__':
    print('-- %d players at %d x %d, %d runs each; art from %s' % (PLAYERS, SIZE[0], SIZE[1], RUNS, ART))
    results = {}
    for art in (True, False):
        if ONLY and ONLY != ('art' if art else 'plain'): continue
        name = 'art' if art else 'plain'
        results[name] = []
        for n in range(RUNS):
            r = one(art, n)
            results[name].append(r)
            print('   %-5s run %d: loaded %.0f MB, after use %.0f, after 5 s rest %.0f; highest %.0f; by kind after rest: %s'
                  % (name, n + 1, r['loaded']['now'], r['used']['now'], r['rested']['now'], r['rested']['peak'],
                     ', '.join('%s %.0f' % kv for kv in sorted(r['rested']['kinds'].items()) if kv[1] >= 1)))
            if lr.WIN:   # (the graphics card's memory at each moment: what a picture shown and painted holds there)
                print('         card: loaded %.0f MB, after use %.0f, after 5 s rest %.0f' % tuple(r[k]['kinds'].get('card', 0) for k in ('loaded', 'used', 'rested')))
            for half in ('use', 'rest'):
                a = r.get('audio_' + half)
                if a: print('         audio, %-4s %5.1f s: %s late blocks, %s underruns, device xruns %s, slowest block %s us, mean %s us'
                            % (half, a['seconds'], a['lateBlocks'], a['underruns'], a['deviceXruns'], a['slowestBlockMicros'], a['meanBlockMicros']))
            time.sleep(1)
    summary = {}
    for name, runs in results.items():
        summary[name] = {k: middle([r[k]['now'] for r in runs]) for k in ('loaded', 'used', 'rested')}
        summary[name]['peak'] = middle([r['rested']['peak'] for r in runs])
        print('\n   %-5s middle of %d: loaded %.0f MB, after use %.0f, after rest %.0f, highest %.0f' % (name, len(runs), summary[name]['loaded'], summary[name]['used'], summary[name]['rested'], summary[name]['peak']))
    if 'art' in summary and 'plain' in summary:
        a, p = summary['art'], summary['plain']
        print('\n-- the art adds: %.0f MB loaded, %.0f MB after use, %.0f MB after rest; highest %.0f MB more'
              % (a['loaded'] - p['loaded'], a['used'] - p['used'], a['rested'] - p['rested'], a['peak'] - p['peak']))
    if SOUND:
        for name, runs in results.items():
            late = {h: sum((r['audio_' + h]['lateBlocks'] or 0) for r in runs) for h in ('use', 'rest')}
            xr = {h: sum((r['audio_' + h]['deviceXruns'] or 0) for r in runs) for h in ('use', 'rest')}
            slow = {h: [r['audio_' + h]['slowestBlockMicros'] for r in runs] for h in ('use', 'rest')}
            print('   %-5s audio over %d runs: late blocks %d in use, %d at rest; device xruns %d and %d; slowest block in use %s us, at rest %s us' % (name, len(runs), late['use'], late['rest'], xr['use'], xr['rest'], slow['use'], slow['rest']))
            if name == 'art':
                check('building the room\'s pictures made no late block', late['use'] == 0, late)
                check('...and no device xrun', xr['use'] <= xr['rest'], xr)
    json.dump(dict(size=SIZE, players=PLAYERS, runs=RUNS, art=ART, results=results, summary=summary), open(lr.WORK + '/stage_still.json', 'w'), indent=1)
    for what in sorted(set(L.not_run)): print('not as asked: ' + what)
    print('\n%d checks, %d failed' % (count[0], len(failures)))
    sys.exit(1 if failures else 0)
