# The live 3D room, phase L0 (docs/stage-photoreal-plan.md 9.3, 9.9, 9.11): the prototype in a test copy.
# Needs the test build made with the live room on (cmake -S . -B build-drums -DLIVEROOM_STAGE_LIVE=ON) and Filament in
# third_party/filament. The copy is started with LIVEROOM_STAGE_LIVE=<the exported room> and is otherwise the usual
# silent test copy with its own data folder (Tests/lr.py); never the real app.
#
#   python3 Tests/stage_live.py [folder] [--seconds N] [--rounds R] [--tier T] [--frames] [--band] [--size W H] [--knob <control> <plugin> <parameter>] [--baseline]
#
#   folder      the exported room (default build-art/live)
#   --seconds   how long each half of the audio comparison runs (default 60; the plan's rule asks for 600; 0 leaves it out)
#   --band      six players with their amp plugins loaded (no inputs: nothing is heard), so the audio thread has work
#   --knob      binds a part of the model to a plugin parameter and turns it (needs --band)
#   --baseline  the same copy and band with no live room: only its memory is read, to take away from the other figure
#
# What it does:
#   1. the room loads and draws; the engine's notes on what it loaded
#   2. at rest it draws nothing (frames counted over 10 s)
#   3. pictures: the whole room and guitar 1's view as the engine drew them, and the window put together
#   4. a move from the whole room to guitar 1 and back: frame times
#   5. the audio thread at rest and with a move every 2 s: late blocks, the slowest block, the device's own count
#   6. the GPU's share, the copy's CPU and power while moving and at rest (ioreg, top)
#   7. memory by kind (vmmap --summary), three readings
#   8. a knob bound to a plugin's parameter: the part follows the plugin, and a turn sets the plugin
# Pictures and figures go to build-art/live-test/ (not in git). Look at the pictures.
import json, os, re, shutil, statistics, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

args = sys.argv[1:]
def option(name, count=1, default=None):
    if name not in args: return default
    i = args.index(name); values = args[i + 1:i + 1 + count]; del args[i:i + 1 + count]
    return values if count > 1 else (values[0] if count == 1 else True)
SECONDS = float(option('--seconds', 1, '60'))
BAND = option('--band', 0, False)
TIER = option('--tier', 1, None)                # hold this tier (0 full, 1, 2) for the audio halves, the frames and the knob, in place of the view's own choice
FRAMES = option('--frames', 0, False)           # six pictures along the move home -> guitar1 -> pedal_od1 (the export's cameras), into OUT/owner
STRIP = option('--strip', 2, None)              # <from> <to>: every frame around the end of that move (drawn at tier 1, its still at the full tier), into OUT/strip
ROUNDS = int(option('--rounds', 1, '1'))       # the at-rest and moving halves alternate this many times (plan 9.3's long test: --band --seconds 60 --rounds 5)

def blender_running():
    # a Blender bake on the same GPU and CPU makes every timing here worthless: the figures are printed, marked, and must be repeated
    out = subprocess.run(['ps', '-axo', 'comm='], capture_output=True, text=True).stdout
    return any(line.strip().endswith('/Contents/MacOS/Blender') for line in out.splitlines())
SIZE = option('--size', 2, ['1440', '900'])
KNOB = option('--knob', 3, None)
VIEW = option('--view', 1, 'p_guitar1')
FIRSTMOVE = option('--firstmove', 0, False)     # the first move after loading, as with a player in the band: its frames, its gaps and why (run it with and without LIVEROOM_STAGE_LIVE_WARM=1)
SESSION = option('--session', 1, None)          # <seconds at rest>: what the memory settles at: ten moves through every view and tier, then the rest; no picture taken
BASELINE = option('--baseline', 0, False)      # the same copy without the live room: its memory only, to take away
ROOM = os.path.abspath(args[0]) if args else lr.REPO + '/build-art/live'
STUDY = ROOM + '/study.json' if os.path.exists(ROOM + '/study.json') else lr.REPO + '/art/stage/study.json'
OUT = lr.REPO + '/build-art/live-test'
DRIVE = lr.WORK + '/drive'
os.makedirs(OUT, exist_ok=True)

failures = []
figures = {}
def check(what, ok, detail=None):
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if detail is None else '   %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)

def run(*lines, timeout=120):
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

def room(words, wait=0): return run('do stagetab liveroom ' + words, *(['wait %d' % wait] if wait else []))
def stats(reset=False):
    f = DRIVE + '/live.json'
    if os.path.exists(f): os.remove(f)
    room('stats %s%s' % (f, ' reset' if reset else ''))
    return json.load(open(f))
def audio(): return lr.get('/state')['studio']
def others(): return subprocess.run('ps -axo pid,command | grep "MacOS/Live Room" | grep -v grep', shell=True, capture_output=True, text=True).stdout.strip()

def gpu_share():
    out = subprocess.run(['ioreg', '-r', '-d', '1', '-w', '0', '-c', 'IOAccelerator'], capture_output=True, text=True).stdout
    m = re.search(r'"Device Utilization %"=(\d+)', out)
    return int(m.group(1)) if m else None

def top(pid):
    """the copy's CPU % and top's power figure, over one second"""
    out = subprocess.run(['top', '-l', '2', '-s', '1', '-pid', str(pid), '-stats', 'pid,cpu,power'], capture_output=True, text=True).stdout
    rows = [l.split() for l in out.splitlines() if l.strip().startswith(str(pid))]
    return (float(rows[-1][1]), float(rows[-1][2])) if rows else (None, None)

def memory(pid):
    out = subprocess.run(['vmmap', '--summary', str(pid)], capture_output=True, text=True).stdout
    found = {}
    m = re.search(r'Physical footprint:\s+([\d.]+)([KMG])', out)
    unit = {'K': 1 / 1024, 'M': 1.0, 'G': 1024.0}
    if m: found['footprint'] = round(float(m.group(1)) * unit[m.group(2)], 1)
    for line in out.splitlines():
        # REGION TYPE   VIRTUAL  RESIDENT  DIRTY  SWAPPED ...
        m = re.match(r'^([A-Za-z_][A-Za-z_ ().-]*?)\s+([\d.]+[KMG])\s+([\d.]+[KMG])\s+([\d.]+[KMG])\s+([\d.]+[KMG])', line)
        if m and m.group(1).strip() not in ('TOTAL', 'TOTAL, minus reserved VM space'):
            mb = lambda s: float(s[:-1]) * unit[s[-1]]
            dirty = mb(m.group(4)) + mb(m.group(5))
            if dirty >= 4.0: found[m.group(1).strip()] = round(dirty, 1)
    return found

def moving(seconds, sample=None):
    """a move every 2 s, between the whole room and the player's view, for `seconds`; calls sample() once per move"""
    end = time.time() + seconds; there = False; taken = []
    while time.time() < end:
        there = not there
        began = time.time()
        room('view %s 0.8' % (VIEW if there else 'home_a'))
        if sample is not None:
            time.sleep(0.25); taken.append(sample())
        time.sleep(max(0.0, 2.0 - (time.time() - began)))
    room('view home_a 0.8', wait=1200)
    return taken

EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
PLAYERS = [('Guitar', 'Tone King Imperial MKII X'), ('Guitar', 'Archetype Nolly X'), ('Bass', 'Darkglass Ultimate'),
           ('Guitar', 'Tone King Imperial MKII X'), ('Guitar', 'Archetype Nolly X'), ('Bass', 'Darkglass Ultimate')]
def rigs(): return [r for m in lr.get('/state')['members'] for r in m['rig']]

before = others()
if before: print('running before the test:\n' + before)
assert os.path.isdir(ROOM), 'no exported room at ' + ROOM
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.makedirs(lr.WORK, exist_ok=True)
open(lr.WORK + '/empty_session.xml', 'w', encoding='utf-8').write(EMPTY)
lr.fixture_band(lr.WORK + '/empty_session.xml')
os.environ.update(LIVEROOM_STUDIO_TEST=DRIVE, LIVEROOM_STAGE_LIVE=ROOM, LIVEROOM_STAGE_STUDY=STUDY, LIVEROOM_NO_STAGE_ART='1')
if BASELINE: os.environ.pop('LIVEROOM_STAGE_LIVE')
pid = lr.start(wait_for_kit=False, args=('--size', SIZE[0], SIZE[1]))
try:
    time.sleep(2)
    ids = {}
    if BAND:
        for kind, plugin in PLAYERS:
            had = {r['id'] for r in rigs()}
            lr.cmd(a='addMember', type=kind, wait=0.3)
            for _ in range(40):
                new = [r['id'] for r in rigs() if r['id'] not in had]
                if new: break
                time.sleep(0.25)
            lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5)
            lr.cmd(a='input', id=new[0], ch=-1, wait=0.2)
            ids.setdefault(plugin, new[0])
        for _ in range(120):
            if all(not r.get('loading') for r in rigs()): break
            time.sleep(0.5)
        loaded = [r.get('plugin') for r in rigs()]
        check('six players with their amp plugins, no inputs', len(loaded) == 6 and all(loaded), loaded)
        time.sleep(3)

    run('do tab stage', 'wait 800')

    if BASELINE:
        time.sleep(5)
        readings = []
        for i in range(3): time.sleep(2); readings.append(memory(pid))
        kinds = sorted({k for r in readings for k in r})
        base = {k: statistics.median([r.get(k, 0.0) for r in readings]) for k in kinds}
        print('        without the live room, memory (MB, median of 3): ' + ', '.join('%s %.0f' % (k, base[k]) for k in sorted(kinds, key=lambda k: -base[k])[:10]))
        json.dump(base, open(OUT + '/baseline%s.json' % ('_band' if BAND else ''), 'w'), indent=1)
        raise SystemExit(0)

    # 1. it loads and draws
    s = {}
    for _ in range(240):
        s = stats()
        if s.get('ready') or s.get('error'): break
        time.sleep(0.5)
    check('the room loaded and a frame was drawn', s.get('ready') and not s.get('error'), 'in %.0f ms; %s' % (s.get('loadMs', 0), s.get('error', '')))
    for n in s.get('notes', []): print('        ' + n)
    print('        %s triangles, %s objects, %s lights (%s with shadows), drawn at %s x %s' % (s.get('triangles'), s.get('objects'), s.get('lights'), s.get('shadowedLights'), s.get('width'), s.get('height')))
    figures['loaded'] = {k: s.get(k) for k in ('loadMs', 'triangles', 'objects', 'lights', 'shadowedLights', 'width', 'height', 'notes')}
    check('the overlay (Live Room\'s own interface over the engine\'s view) is on the window', s.get('overlayOnDesktop'), s.get('overlayBounds'))

    if FIRSTMOVE:
        # The first move after loading and the three after it, as with a player in the band (drawn at tier 1). A gap is the
        # time from one frame of a move to the next; the engine says what came before each one over 25 ms.
        room('cheapmoves on'); room('view home_a')
        time.sleep(3.0); stats(reset=True); time.sleep(0.3)
        total = {'gaps': 0, 'skipped': 0, 'frames': 0}
        for leg, view in enumerate((VIEW, 'home_a', VIEW, 'home_a')):
            room('view %s 0.8' % view, wait=1600)
            m = stats()
            print('        move %d after loading: %d frames; between frames median %.2f worst %.2f ms; gaps over 25 ms: %d; ticks the engine said to skip: %d; render thread worst %.2f ms; GPU worst %.2f ms%s'
                  % (leg + 1, m['framesSinceReset'], m['intervalMs']['median'], m['intervalMs']['worst'], m.get('gapsOver25', 0), m.get('skippedFrames', 0),
                     m['frameMs']['worst'], m['gpuMs']['worst'], '   [Blender is running: not a result]' if blender_running() else ''))
            for g in m.get('gaps', []): print('          ' + g)
            total['gaps'] += m.get('gapsOver25', 0); total['skipped'] += m.get('skippedFrames', 0); total['frames'] += m['framesSinceReset']
            stats(reset=True); time.sleep(0.3)
        print('        four moves: %(frames)d frames, %(gaps)d gaps over 25 ms, %(skipped)d ticks skipped' % total)
        for n in stats().get('notes', []):
            if 'warmed' in n: print('        ' + n)
        raise SystemExit(0)

    if SESSION is not None:
        # What a session's memory settles at (plan 9.6): no picture is taken, so none of the test's own buffers are in it.
        # The moves as the Stage makes them with a player in the band (drawn at tier 1, the still at the full tier), two
        # with tier 1 held and two with tier 2, through the export's views and the study's.
        def reading(name):
            m = memory(pid); g = stats().get('gpuMB', 0.0)
            print('        %-20s footprint %.0f MB, GPU by Metal\'s count %.0f MB: %s' % (name, m.get('footprint', 0), g,
                  ', '.join('%s %.0f' % (k, m[k]) for k in sorted((k for k in m if k != 'footprint'), key=lambda k: -m[k])[:9])))
            sys.stdout.flush()
            figures.setdefault('session', {})[name] = dict(m, gpuMB=g)
            return m
        room('cheapmoves on')
        time.sleep(1.0); reading('loaded')
        views = ['guitar1', 'pedal_od1', 'guitar1', 'home', 'p_drums', 'home', 'p_guitar1', 'p_bass', 'p_vocals', 'home']
        for i, (view, tier) in enumerate(zip(views, [0, 0, 0, 0, 1, 1, 2, 2, 0, 0])):
            room('tier %d' % tier); room('view %s 1.2' % view, wait=2100)
            if i == 3: reading('after four moves')
        time.sleep(1.0); reading('after ten moves')
        a = stats()['frames']; time.sleep(float(SESSION)); b = stats()['frames']
        settled = reading('after %g s at rest' % float(SESSION))
        check('at rest the engine drew no frame', b == a, '%d frames' % (b - a))
        try: base = json.load(open(OUT + '/baseline.json')).get('footprint')
        except Exception: base = None
        if base: print('        over the same copy without the live room (%.0f MB, from --baseline): %.0f MB' % (base, settled.get('footprint', 0) - base))
        json.dump(figures, open(OUT + '/session.json', 'w'), indent=1)
        raise SystemExit(1 if failures else 0)

    if STRIP:
        folder = OUT + '/strip_%s_%s' % tuple(STRIP)
        os.makedirs(folder, exist_ok=True)
        for f in os.listdir(folder):
            if f.startswith('strip_') and f.endswith('.png'): os.remove(os.path.join(folder, f))
        room('tier 0'); room('cheapmoves on'); room('view %s' % STRIP[0], wait=1500)
        room('strip ' + folder); room('view %s 6.0' % STRIP[1], wait=6000)       # (slow: writing a frame takes about 0.4 s, and the move runs by the clock)
        for _ in range(60):
            time.sleep(0.5)
            if len([f for f in os.listdir(folder) if f.startswith('strip_')]) >= 24 and not stats()['moving']: break
        time.sleep(1.0)
        made = sorted(f for f in os.listdir(folder) if f.startswith('strip_'))
        check('the frames around the end of the move were written', len(made) >= 24, '%d in %s' % (len(made), folder))
        print('        ' + ' '.join(f[6:-4] for f in made))
        # the same still at tier 1, to tell what the change of tier alone does (the last moving frame is not quite at the end)
        room('cheapmoves off'); room('tier 1', wait=400); room('shot %s/still_tier1.png' % folder, wait=1500)
        room('tier 0', wait=400); room('shot %s/still_tier0.png' % folder, wait=1500)
        room('tier auto'); room('cheapmoves auto')
        raise SystemExit(1 if failures else 0)

    # 2. nothing is drawn at rest
    room('view home_a', wait=1500)
    a = stats()['frames']; time.sleep(10); b = stats()['frames']
    check('at rest for 10 s the engine drew no frame', b == a, '%d frames' % (b - a))
    figures['framesAtRest10s'] = b - a

    # 7. memory by kind, before any picture is taken (a picture's read-back buffer and the window's snapshot are this
    #    test's own, and freed large blocks stay in the footprint: plan 9.6)
    readings = []
    for i in range(3):
        room('view %s 0.8' % VIEW, wait=1200); room('view home_a 0.8', wait=1200)
        readings.append(memory(pid))
    kinds = sorted({k for r in readings for k in r})
    figures['memoryMB'] = {k: statistics.median([r.get(k, 0.0) for r in readings]) for k in kinds}
    figures['memoryReadings'] = [r.get('footprint') for r in readings]
    print('        memory before any picture (MB, dirty and swapped, median of 3; footprints %s): ' % figures['memoryReadings'] + ', '.join('%s %.0f' % (k, figures['memoryMB'][k]) for k in sorted(kinds, key=lambda k: -figures['memoryMB'][k])[:10]))

    if TIER is not None: room('tier %s' % TIER, wait=500)

    # 3. pictures
    for name, view in (('home', 'home_a'), ('player', VIEW)):
        room('view ' + view, wait=600)
        shots = stats()['shots']
        room('shot %s/%s_engine.png' % (OUT, name))
        for _ in range(100):
            if stats()['shots'] > shots: break
            time.sleep(0.1)
        room('windowshot %s/%s_window.png' % (OUT, name), wait=300)
        # the window as the window server shows it would prove the overlay sits over the Metal view; without the owner's
        # Screen Recording permission (or with the display asleep) macOS hands back a blank picture, which proves nothing
        screen = '%s/%s_screen.png' % (OUT, name)
        if os.path.exists(screen): os.remove(screen)
        got = run('do stagetab liveroom screenshot ' + screen, 'wait 200')
        if got and os.path.exists(screen) and os.path.getsize(screen) < 200000:
            os.remove(screen); got = False
        figures.setdefault('screenPictures', {})[name] = bool(got)
        if not got: print('        (no usable picture of the window from the window server: the overlay over the engine\'s view is not seen by this test)')
        check('picture: %s (%s)' % (name, view), os.path.exists('%s/%s_engine.png' % (OUT, name)) and os.path.exists('%s/%s_window.png' % (OUT, name)))
    room('view home_a', wait=600)

    # 4. the move
    stats(reset=True); time.sleep(0.3)
    for i in range(6):
        room('view %s 0.8' % (VIEW if i % 2 == 0 else 'home_a'), wait=1300)
    m = stats()
    print('        the move, 6 legs of 0.8 s: %d frames; frame (render thread) median %.2f p95 %.2f worst %.2f ms; GPU median %.2f p95 %.2f worst %.2f ms; between frames median %.2f worst %.2f ms; %d frames took the render thread over 25 ms'
          % (m['framesSinceReset'], m['frameMs']['median'], m['frameMs']['p95'], m['frameMs']['worst'], m['gpuMs']['median'], m['gpuMs']['p95'], m['gpuMs']['worst'],
             m['intervalMs']['median'], m['intervalMs']['worst'], m['slowFrames']))
    check('the move drew about 60 frames a second', m['framesSinceReset'] >= 6 * 0.8 * 60 * 0.85, '%d frames in 4.8 s of moving' % m['framesSinceReset'])
    # (two different things, which the line above once ran together: "slow frames" are frames the render thread took over
    # 25 ms to hand to the engine; a gap is the time from one frame of a move to the next, and can be long with no slow
    # frame when the engine skips a frame because its GPU work is behind, or the thread wakes late. The engine says which.)
    print('        gaps over 25 ms between frames: %d; ticks the engine said to skip: %d' % (m.get('gapsOver25', 0), m.get('skippedFrames', 0)))
    for g in m.get('gaps', []): print('          ' + g)
    check('no frame of the move was later than 25 ms after the one before', m['intervalMs']['worst'] <= 25.0, 'worst %.1f ms' % m['intervalMs']['worst'])
    figures['move'] = {k: m[k] for k in ('framesSinceReset', 'frameMs', 'gpuMs', 'intervalMs', 'slowFrames', 'tier')}

    # 5 and 6. the audio thread, the GPU and the power: at rest, then moving
    if SECONDS > 0:
        def half(name, work):
            # a late block while the band's plugins loaded holds the cheapest tier for 20 s, and leaving it is a change that
            # draws: wait it out, so "no frame at rest" measures rest (both six-plugin runs drew 2 frames this way)
            for _ in range(60):
                if stats().get('lateHold', 0) == 0: break
                time.sleep(0.5)
            lr.studio('resetCounters', wait=0.3)
            xruns = audio().get('deviceXruns', 0)
            s0 = stats(); frames = s0['frames']
            samples = work()
            st = audio()
            s1 = stats(); made = s1['frames'] - frames
            st['deviceXruns'] = st.get('deviceXruns', 0) - xruns      # (the device's count is never set back: what this half added)
            why = dict(tier=(s0['tier'], s1['tier']), thermal=(s0['thermal'], s1['thermal']), lateHold=(s0['lateHold'], s1['lateHold']), recording=(s0['recording'], s1['recording']))
            blocks = max(1, st.get('blocks', 1))
            r = dict(lateBlocks=st.get('lateBlocks'), underruns=st.get('underruns'), slowestBlockMicros=st.get('slowestBlockMicros'), deviceXruns=st.get('deviceXruns'),
                     blocks=st.get('blocks'), meanBlockMicros=round(st.get('blockMicros', 0) / blocks, 1), frames=made, state=why,
                     gpuShare=[x[0] for x in samples], cpu=[x[1] for x in samples], power=[x[2] for x in samples])
            med = lambda v: statistics.median([x for x in v if x is not None]) if any(x is not None for x in v) else None
            r['gpuShareMedian'], r['cpuMedian'], r['powerMedian'] = med(r['gpuShare']), med(r['cpuMedian'] if False else r['cpu']), med(r['power'])
            print('        %-7s %5.0f s: %s late blocks, slowest block %s us, mean %s us, device xruns %s, %d frames drawn; GPU %s%%, CPU %s%%, power %s'
                  % (name, SECONDS, r['lateBlocks'], r['slowestBlockMicros'], r['meanBlockMicros'], r['deviceXruns'], made, r['gpuShareMedian'], r['cpuMedian'], r['powerMedian']))
            print('                 tier, warmth, late-audio hold, recording at its start and end: %s' % why)
            return r
        def sample():
            g = gpu_share(); c, p = top(pid); return (g, c, p)
        def resting():
            end = time.time() + SECONDS; taken = []
            while time.time() < end: taken.append(sample()); time.sleep(1.0)
            return taken
        # alternating halves: one slow block in one half of one pair says little; the same lean over several pairs says more
        if TIER is not None: room('tier %s' % TIER, wait=500)
        baking = blender_running()
        rests, moves = [], []
        for n in range(ROUNDS):
            rests.append(half('at rest', resting))
            moves.append(half('moving', lambda: moving(SECONDS, sample)))
            baking = baking or blender_running()
        def together(halves):
            blocks = sum(h['blocks'] or 0 for h in halves)
            return dict(lateBlocks=sum(h['lateBlocks'] or 0 for h in halves), underruns=sum(h['underruns'] or 0 for h in halves),
                        deviceXruns=sum(h['deviceXruns'] or 0 for h in halves), blocks=blocks, frames=sum(h['frames'] for h in halves),
                        slowestBlockMicros=max(h['slowestBlockMicros'] or 0 for h in halves),
                        slowestBlockMicrosEach=[h['slowestBlockMicros'] for h in halves],
                        slowestBlockMicrosMedian=statistics.median([h['slowestBlockMicros'] or 0 for h in halves]),
                        meanBlockMicros=round(sum((h['meanBlockMicros'] or 0) * (h['blocks'] or 0) for h in halves) / max(1, blocks), 1), halves=halves)
        rest, move = together(rests), together(moves)
        figures['audio'] = dict(seconds=SECONDS, rounds=ROUNDS, band=bool(BAND), blenderRunning=baking, rest=rest, moving=move)
        if ROUNDS > 1:
            print('        %d rounds: slowest block of each half at rest %s us, moving %s us; moving was the slower in %d of %d pairs'
                  % (ROUNDS, rest['slowestBlockMicrosEach'], move['slowestBlockMicrosEach'],
                     sum(1 for a, b in zip(rests, moves) if (b['slowestBlockMicros'] or 0) > (a['slowestBlockMicros'] or 0)), ROUNDS))
        check('no Blender process ran during the audio halves (if one did, every timing above is to be repeated)', not baking)
        check('at rest through the whole run the engine drew no frame', rest['frames'] == 0, '%d frames' % rest['frames'])
        check('moving made no more late blocks than at rest', move['lateBlocks'] <= rest['lateBlocks'], '%s moving, %s at rest' % (move['lateBlocks'], rest['lateBlocks']))
        check('moving made no more device xruns than at rest', move['deviceXruns'] <= rest['deviceXruns'], '%s moving, %s at rest' % (move['deviceXruns'], rest['deviceXruns']))
        check('the slowest audio block while moving is within 20% of the slowest at rest', move['slowestBlockMicros'] <= rest['slowestBlockMicros'] * 1.2 + 50,
              '%s us moving, %s us at rest' % (move['slowestBlockMicros'], rest['slowestBlockMicros']))
        if ROUNDS > 1:
            check('the middle slowest block of the moving halves is within 20% of the middle one at rest',
                  move['slowestBlockMicrosMedian'] <= rest['slowestBlockMicrosMedian'] * 1.2 + 50,
                  '%s us moving, %s us at rest' % (move['slowestBlockMicrosMedian'], rest['slowestBlockMicrosMedian']))

    # the tiers: the same move drawn more cheaply
    figures['tiers'] = {}
    for tier in (1, 2):
        room('tier %d' % tier, wait=300); stats(reset=True)
        for i in range(4): room('view %s 0.8' % (VIEW if i % 2 == 0 else 'home_a'), wait=1300)
        t = stats()
        figures['tiers'][tier] = {k: t[k] for k in ('framesSinceReset', 'frameMs', 'gpuMs', 'intervalMs', 'slowFrames')}
        room('view %s' % VIEW, wait=400); room('shot %s/player_tier%d_engine.png' % (OUT, tier), wait=600)
        print('        tier %d: GPU median %.2f p95 %.2f ms' % (tier, t['gpuMs']['median'], t['gpuMs']['p95']))
    room('tier auto'); room('view home_a', wait=400)

    after = memory(pid)
    figures['memoryAfterPicturesMB'] = after
    print('        memory after the pictures and tiers: footprint %s (MALLOC_LARGE (empty) %s)' % (after.get('footprint'), after.get('MALLOC_LARGE (empty)')))

    # 8. the knob
    OWNER = OUT + '/owner'
    os.makedirs(OWNER, exist_ok=True)
    if TIER is not None: room('tier %s' % TIER, wait=500)
    if FRAMES:
        # the move as it is drawn: a slow move, a picture asked for every 0.9 s while it runs (the engine writes what it has just drawn)
        room('view home', wait=900)
        n = 0
        for to in ('guitar1', 'pedal_od1'):
            room('view %s 3.0' % to, wait=350)
            for _ in range(3):
                n += 1
                room('shot %s/move_%d_engine.png' % (OWNER, n), wait=900)
            time.sleep(1.2)
        figures['moveFrames'] = n
        room('view home 0.9', wait=1400)

    if KNOB and BAND:
        control, plugin, parameter = KNOB
        member = ids.get(plugin)
        ok = room('bind %s %s %s' % (control, member, parameter))
        check('the plugin has a parameter called "%s"' % parameter, ok)
        if ok:
            seen = []
            for v in (0.2, 0.8, 0.5):
                room('turn %s %s' % (control, v), wait=300)
                b = [x for x in stats()['bindings'] if x['control'] == control][0]
                seen.append((v, round(b['value'], 3), b.get('text')))
            check('a turn on the Stage sets the plugin\'s own parameter', all(abs(v - got) < 0.02 for v, got, _ in seen), seen)
            figures['knob'] = dict(control=control, plugin=plugin, parameter=parameter, seen=seen, pictured=False)
            for name in ('knob_low', 'knob_high'):      # (none left over from another room)
                if os.path.exists('%s/%s_engine.png' % (OUT, name)): os.remove('%s/%s_engine.png' % (OUT, name))
            if os.path.exists(ROOM + '/cameras.json') and 'pedal_od1' in json.load(open(ROOM + '/cameras.json')) and room('view pedal_od1 0.9', wait=1400):
                shown = []
                for v, name in ((0.2, 'knob_20'), (0.5, 'knob_50'), (0.8, 'knob_80')):
                    room('turn %s %s' % (control, v), wait=500)
                    b = [x for x in stats()['bindings'] if x['control'] == control][0]      # (what the plugin itself says after the turn)
                    room('shot %s/%s_engine.png' % (OWNER, name), wait=900)
                    shown.append((name, v, round(b['value'], 3), b.get('text')))
                print('        the knob pictured at three settings, with the plugin\'s own read-back: %s' % shown)
                figures['knob']['pictured'] = True; figures['knob']['shown'] = shown
                room('view home_a 0.9', wait=1400)
            else:
                print('        (this room has no close-up view of a pedal: the plugin was set and read back, the knob was not pictured)')

    json.dump(figures, open(OUT + '/figures%s.json' % ('_band' if BAND else ''), 'w'), indent=1)
finally:
    lr.stop()
    time.sleep(1.0)
    after = others()
    print('running after the test: ' + (after if after else 'no Live Room at all (the installed app was not running before either)' if not before else 'nothing'))
print('\n%d failed' % len(failures) if failures else '\nall passed')
for f in failures: print('   ' + f)
sys.exit(1 if failures else 0)
