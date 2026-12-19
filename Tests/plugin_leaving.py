# A plugin on its way out is kept a moment and destroyed from the run loop (Source/LeavingPlugins.h; plugin-host, 2026-12-18).
# The crash behind it: Archetype Nolly X (Neural DSP) took a test copy down from a message of its own, just after its editor
# and several of its instances had been deleted in quick succession ("Live Room-2026-12-18-183736.ips", -194209, -205741:
# EXC_BAD_ACCESS at 0x17d in the plugin's code, called from the run loop, nothing of ours on the stack). It came 3 times
# in 3 runs that evening and then not once in some twenty more, so a run of this that passes does not show the crash is
# cured. What it does show is that the plugins leave the way LeavingPlugins.h says, read from the copy's own trace
# (LIVEROOM_TRACE_PLUGINS, Source/PluginTrace.h), and that the copy lives through the sequences that crashed.
# Parts (python3 Tests/plugin_leaving.py --only studio,stage,amp):
#   studio   a Studio track: the effect added and taken off at once (while it loads); added, waited for, opened in the
#            panel and taken off 200 ms later (the shape of the crash); then Tests/plugin_edges.py's four rounds of four
#            effects added with no wait, the first opened, all taken off
#   stage    a player given the plugin and at once another, six times, with the players' tabs switched meanwhile; an
#            effect put on the player's chain and taken off; the player removed
#   amp      two players on the built-in Neural Amp Modeler: when one's amp is taken away, the band's count of what its
#            amps take (amp::Library::room) drops at once, not when the amp is destroyed two seconds later (found by the
#            architect's review: the next amp's pedals would have been refused the room)
# After each part, from the trace: every plugin left on the message thread, with no editor of its own still standing;
# each waited the grace time, and at least eight ticks of the timer (a plugin loading meanwhile holds the message
# thread and must not use the wait up), before it was destroyed; no two were destroyed back to back; and at Quit (the driver's `do quit`) the ones still waiting were destroyed in the engine's end.
# Each part on a silent test copy of its own with its own data folder; never the real app. Needs the Mac's real plugins
# in the tests' own cache (python3 Tests/lr.py scan-plugins): skipped without it, or if this Mac lacks the plugin.
#   --plugin NAME   the plugin to do it with (default Archetype Nolly X)      --other NAME   the one it alternates with
#   --wait SECONDS  how long the copy is watched after each part (default 6)
import os, re, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

def option(name, default):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default
PARTS = option('--only', 'studio,stage,amp').split(',')
PLUGIN = option('--plugin', 'Archetype Nolly X')
OTHER = option('--other', 'Tone King Imperial MKII X')
WATCH = float(option('--wait', '6'))
GRACE_MS, GRACE_TICKS, MIN_TICK_MS = 2000, 8, 50          # LeavingPlugins::graceMs, graceTicks, minTickMs
REPORTS = os.path.expanduser('~/Library/Logs/DiagnosticReports')
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
fails = []
CRASHES0 = set(os.listdir(REPORTS)) if os.path.isdir(REPORTS) else set()
def new_reports(): return sorted(f for f in (set(os.listdir(REPORTS)) - CRASHES0) if f.startswith('Live Room')) if os.path.isdir(REPORTS) else []
def say(text=''): print(text); sys.stdout.flush()
def check(what, ok, detail=''):
    say('  %s  %s%s' % ('ok  ' if ok else 'FAIL', what, '' if ok else '   <- %s' % (detail,)))
    if not ok: fails.append(what)

def alive():
    try: return lr.get('/state') is not None
    except Exception: return False
def watched(seconds=None):
    """the copy answers all through the wait"""
    end = time.time() + (WATCH if seconds is None else seconds)
    while time.time() < end:
        if not alive(): return False
        time.sleep(0.25)
    return alive()
def tracks(): return lr.get('/state')['studio']['tracks']
def track(name): return next(t for t in tracks() if t['name'] == name)
def effects(name): return track(name)['effects']
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def settle(n=120):
    for _ in range(n):
        time.sleep(0.5)
        try:
            if all(not r.get('loading') for r in rigs().values()): return True
        except Exception: return False
    return False
def add_player(kind):
    had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
    for _ in range(40):
        new = [i for i in rigs() if i not in had]
        if new: return new[0]
        time.sleep(0.25)
    raise Exception('no player was added')
def have(name):
    cache = open(lr._plugin_cache() + '/plugins.xml', encoding='utf-8', errors='replace').read()
    return ('name="%s"' % name) in cache

DRIVE = lr.WORK + '/drive-pluginleaving'
LOG = lr.WORK + '/app.log'
def begin():
    f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
    lr.fixture_band(f, real_plugins=True)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE; os.environ['LIVEROOM_TRACE_PLUGINS'] = '1'; os.environ.pop('LIVEROOM_PLUGIN_PLACEHOLDER', None)
    pid = lr.start(wait_for_kit=False); time.sleep(2); return pid
def run(*lines, timeout=60):
    """the copy's driver (Source/Studio/StudioTest.cpp): the lines are done in order on the message thread"""
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for i in range(timeout * 100):
        time.sleep(0.01)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done): return open(done).read().strip() == 'ok'
        if i % 100 == 99 and not alive(): return False
    return False
def wait_loaded(name='Vocals', n=120):
    for _ in range(n):
        e = effects(name)
        if e and all(x['loaded'] for x in e): return e
        time.sleep(0.5)
    return effects(name)
def wait_none(name='Vocals', n=40):
    for _ in range(n):
        if not effects(name): return True
        time.sleep(0.25)
    return False

# ---- the trace
def trace_lines():
    if not os.path.exists(LOG): return []
    out = []
    for line in open(LOG, encoding='utf-8', errors='replace'):
        m = re.match(r'TRACE (\d+\.\d) ([Mx]) (.*)', line.strip())
        if m: out.append((float(m.group(1)), m.group(2), m.group(3)))
    return out

def read_trace(lines, before_quit):
    """what the trace says, in order. Returns (problems, left, waits, gaps, still, ticks, held): left: how many plugins
    left; waits: how long each waited that was destroyed before Quit; gaps: the times between two such; still: how many
    were waiting at the end of `lines`; ticks: how many ticks each of them had seen; held: how many were let go with
    another hold still on their node."""
    problems = []; editors = {}; making = None; waiting = {}; waits = []; gaps = []; last = None; left = 0; ticks = []; held = 0
    for i, (t, thread, text) in enumerate(lines):
        w = text.split()
        if text.startswith(('plugin ', 'editor ')) and thread != 'M': problems.append('not on the message thread: ' + text)
        if text.startswith('editor making'):
            making = text[text.index(' of 0x') + 4:].split()[0]
        elif text.startswith('editor made'):
            if making and w[2] != '0x0': editors.setdefault(making, set()).add(w[2])
            making = None
        elif text.startswith('editor going'):
            for of in editors.values(): of.discard(text[text.index(') 0x') + 2:].split()[0])
        elif text.startswith('plugin leaving'):
            left += 1
            if editors.get(w[2]): problems.append('left with its editor still standing: ' + text)
            if w[2] in waiting: problems.append('left twice: ' + text)
            waiting[w[2]] = t
        elif text.startswith('plugin going'):
            if w[2] not in waiting: problems.append('destroyed without having waited: ' + text); continue
            since = waiting.pop(w[2])
            if i < before_quit:
                if '(closing)' in text: problems.append('closing before Quit: ' + text)
                waits.append(t - since)
                m = re.search(r'after (\d+) ticks', text); ticks.append(int(m.group(1)) if m else -1)
                m = re.search(r', (\d+) other holds', text); held += 1 if m and int(m.group(1)) > 0 else 0
                if last is not None: gaps.append(t - last)
            if i + 1 >= len(lines) or lines[i + 1][2] != 'plugin gone': problems.append('no "plugin gone" straight after: ' + text)
            elif i < before_quit: last = lines[i + 1][0]   # (the next one's wait is counted from this one's destructor's end)
    return problems, left, waits, gaps, len(waiting), ticks, held

def trace_checks(part, at_least, leave_some=None):
    """leave_some: done just before Quit, so that plugins are still waiting when the copy is asked to end"""
    if not alive():
        check('%s: the copy is alive at the end of the part' % part, False); return
    if leave_some: leave_some()
    lines = trace_lines(); n = len(lines)
    run('do quit', timeout=3); time.sleep(1.0)   # (the app's own Quit, so that the engine ends in order; lr.stop's signal ends the copy where it stands)
    lr.stop(); time.sleep(1.0)
    after = trace_lines()
    problems, left, waits, gaps, still, ticks, held = read_trace(after[:n], n)
    check('%s: at least %d plugins left through LeavingPlugins (%d)' % (part, at_least, left), left >= at_least, left)
    check('%s: each on the message thread, with no editor of its own standing, once (%d problems)' % (part, len(problems)), not problems, problems[:6])
    check('%s: each waited at least %d ms before it was destroyed (%d destroyed before Quit, shortest %s ms)' % (part, GRACE_MS, len(waits), '%.0f' % min(waits) if waits else '-'),
          bool(waits) and min(waits) >= GRACE_MS - 20, sorted(waits)[:5])
    check('%s: ...and at least %d ticks of the timer (fewest: %s)' % (part, GRACE_TICKS, min(ticks) if ticks else '-'), bool(ticks) and min(ticks) >= GRACE_TICKS, sorted(ticks)[:5])
    if held: say('        %d of them were let go with another hold still on their node (the graph\'s: the plugin went later, inside JUCE)' % held)
    check('%s: never two back to back: at least %d ms from one\'s end to the next one\'s beginning (shortest: %s ms)' % (part, MIN_TICK_MS, '%.0f' % min(gaps) if gaps else '-'), not gaps or min(gaps) >= MIN_TICK_MS - 2, sorted(gaps)[:5])
    if leave_some: check('%s: some were still waiting when the copy was asked to quit (%d)' % (part, still), still > 0, still)
    at_quit = still; problems, left, waits, gaps, still, ticks, held = read_trace(after, n)
    quit_ok = any('(closing)' in text for _, _, text in after[n:])
    check('%s: at Quit the ones still waiting were destroyed, in the engine\'s end (left waiting: %d; %d problems)' % (part, still, len(problems)), (quit_ok or at_quit == 0) and still == 0 and not problems, problems[:6] or 'no "(closing)" line')
    shutil.copy(LOG, lr.WORK + '/pluginleaving-%s.log' % part)

# ---- the parts
def rounds(V, n=4):
    """as Tests/plugin_edges.py's abuse part: four effects added with no wait, the first opened, all taken off"""
    for _ in range(n):
        for p in (PLUGIN, 'AUDelay', 'AUParametricEQ', OTHER): lr.studio('addEffect', track=V, plugin=p, wait=0.0)
        time.sleep(0.4)
        if not alive(): return False
        ids = [e['id'] for e in effects('Vocals')]
        if ids: run('do effects open %d %d' % (V, ids[0]), 'wait 100')
        for e in ids: lr.studio('removeEffect', effect=e, wait=0.0)
        time.sleep(0.4)
    return watched()

def part_studio():
    say('\n== studio: %s as a Studio track\'s effect' % PLUGIN)
    run('do tab studio', 'wait 700')
    lr.studio('addTrack', name='Vocals', kind='audio', source='wet', wait=0.4); V = track('Vocals')['id']
    caught = 0
    for _ in range(3):
        lr.studio('addEffect', track=V, plugin=PLUGIN, wait=0.0)
        e = []
        for _ in range(200):
            e = effects('Vocals')
            if e: break
            time.sleep(0.01)
        caught += sum(1 for x in e if not x['loaded'])
        for x in e: lr.studio('removeEffect', effect=x['id'], wait=0.0)
        wait_none(); time.sleep(0.3)
    check('added and taken off at once, three times (%d caught still loading): the copy answers, the track has no effect' % caught, alive() and wait_none(), effects('Vocals') if alive() else 'gone')
    lr.studio('addEffect', track=V, plugin=PLUGIN, wait=0.2); e = wait_loaded()
    check('the effect loaded', bool(e) and all(x['loaded'] for x in e), e)
    if e:
        run('do effects open %d %d' % (V, e[0]['id']), 'wait 200'); lr.studio('removeEffect', effect=e[0]['id'], wait=0.0)
    check('opened in the panel and taken off 200 ms later: the copy answers for %g s afterwards' % WATCH, watched())
    check('four rounds of four effects added with no wait, the first opened, all taken off: the copy answers for %g s afterwards' % WATCH, rounds(V))
    def last():
        lr.studio('addEffect', track=V, plugin='AUDelay', wait=0.2); e = wait_loaded()
        for x in e: lr.studio('removeEffect', effect=x['id'], wait=0.0)
        wait_none(); time.sleep(0.3)
    trace_checks('studio', 1 + 4, last)

def part_stage():
    say('\n== stage: %s as a player\'s plugin' % PLUGIN)
    G = add_player('Guitar'); B = add_player('Bass'); settle()
    run('do tab stage', 'size 1440 900', 'wait 600')
    for i in range(6):
        lr.cmd(a='plugin', id=G, name=(PLUGIN, OTHER)[i % 2], wait=0.0)
        run('do stagetab activate %d' % G, 'do stagetab activate %d' % B, 'do stagetab activate %d' % G, 'wait 100')
    ok = settle()
    check('six plugins chosen with the tabs switched meanwhile: the last one loads (%s), the copy answers for 3 s' % (rigs()[G].get('plugin') if alive() else 'gone'), ok and watched(3))
    lr.cmd(a='effectAdd', id=G, name='Test effect', wait=0.3)   # (the test copy's own: Source/TestEffect.h; a chain takes no Audio Unit)
    for _ in range(60):
        fx = rigs()[G].get('effects') or []
        if fx and all(not x.get('loading') for x in fx): break
        time.sleep(0.25)
    check('an effect on the player\'s chain loaded', bool(fx), lr.get('/state').get('lastEffect'))
    for x in fx: lr.cmd(a='effectRemove', id=G, effect=x['id'], wait=0.3)
    check('...and taken off: the copy answers for %g s afterwards' % WATCH, watched())
    def last():
        owner = next(m['id'] for m in lr.get('/state')['members'] if any(r['id'] == G for r in m['rig']))
        lr.cmd(a='removeMember', owner=owner, wait=0.5)
    trace_checks('stage', 2 + 1 + 1, last)

def part_amp():
    NAM = 'Neural Amp Modeler'
    say('\n== amp: a %s that leaves is out of the band\'s count at once' % NAM)
    def amps(i): return lr.get('/amps?id=%d' % i)
    def ready(i):
        for _ in range(200):
            a = amps(i)
            if a.get('isAmp') and not a['loading']: return a
            time.sleep(0.05)
        return amps(i)
    A = add_player('Guitar'); B = add_player('Guitar')
    for i in (A, B): lr.cmd(a='plugin', id=i, name=NAM, wait=0.3)
    settle(); a = ready(A); ready(B)
    check('both players have the built-in amp', bool(a.get('isAmp')) and bool(amps(B).get('isAmp')), (a.get('isAmp'), amps(B).get('isAmp')))
    at = next(p['i'] for p in lr.get('/params?id=%d' % A)['params'] if p['name'] == 'Transpose')
    lr.cmd(a='param', id=A, i=at, v=10 / 24.0, wait=0.4)   # (Transpose counts 1 in the room, with or without an amp sound)
    took = ready(A)['roomTaken']; before = amps(B)['room']['used']
    check('the first one takes room (%.2f of the %.2f counted)' % (took, before), took >= 1.0 and before >= took, (took, before))
    lr.cmd(a='plugin', id=A, name='', wait=0.0); time.sleep(0.4)   # (No plugin: Engine::clearPlugin)
    now = amps(B)['room']['used']
    check('0.4 s after it is taken away the band\'s count is without it (%.2f, was %.2f)' % (now, before), abs(now - (before - took)) < 1e-6, (before, took, now))
    check('the copy answers for 3 s afterwards', watched(3))
    trace_checks('amp', 1)

lr.need_real_plugins()
if not have(PLUGIN) or not have(OTHER):
    say('this Mac does not have %s and %s: nothing checked' % (PLUGIN, OTHER)); sys.exit(lr.SKIPPED)
try:
    for name in PARTS:
        begin()
        try:
            {'studio': part_studio, 'stage': part_stage, 'amp': part_amp}[name]()
        except Exception as e:
            check('part %s ran to its end' % name, False, repr(e))
            if os.path.exists(LOG): shutil.copy(LOG, lr.WORK + '/pluginleaving-%s.log' % name)
        lr.stop(); time.sleep(1.5)
finally:
    lr.stop()
time.sleep(1.5)
reports = new_reports()
check('no crash report from these copies (%s)' % (reports or 'none'), not reports, reports)
print('\nall passed' if not fails else '\n%d FAILED:\n  %s' % (len(fails), '\n  '.join(fails)))
sys.exit(1 if fails else 0)
