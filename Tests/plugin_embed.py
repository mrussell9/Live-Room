# EMBED TRIAL (Source/PluginEmbedTrial.h): a player's real plugin window standing inside Live Room's window, in the
# Stage's room area under a 36 pt header. This is the trial's measuring script, not a regression test of a feature:
# it prints what it finds and fails only on what must hold (the plugin is shown and drawn, nothing falls over, the
# plugins' own settings files are as they were). The copy is silent and has no inputs; the band is made from nothing.
# Needs Archetype Nolly X, Tone King Imperial MKII X, Darkglass Ultimate and Superior Drummer 3 (VST3).
#
#   python3 Tests/plugin_embed.py [--size W H] [--out folder] [--mantra] [--sound SECONDS] [--only a,b,...]
#     --size    the window's contents (default 1440 900, the owner's)
#     --out     where the pictures go (default build-art/handoff/plugin-embed)
#     --mantra  a singer with Mantra as a fifth player
#     --sound   instead of the rest: six plugins, three stretches of SECONDS each (nothing embedded, one embedded,
#               a different player every 2 s): late blocks and the slowest block
#     --only    some of: embed,mouse,keys,window,clip,slide,keep,popups,sizes,swap, and (not run unless named)
#               keys2 (typing in the plugins' own text fields, then Space, R and Escape), ownview (keys and a menu with
#               the area as a view of its own), cpu (what hidden, kept editors cost)
#     --look    SECONDS: Superior Drummer on the Stage, drawn smaller to fit, the copy in front and left alone for
#               that long, for a person to look at it on the real screen and hold the mouse over the plugin's
#               controls for its tips; click the other players in the band strip to see theirs. Then it stops.
#
# The trial's words (do stagetab embed <word> ...), all in PluginEmbedTrial::test:
#   show <id> | hide | follow on|off (the Stage's selection) | keep on|off (editors kept open) | fit on|off (a resizable
#   plugin asked for the whole area) | zoomfit on|off (a fixed plugin drawn smaller to fit) | zoom <f> | scale <f> (the
#   plugin asked to scale itself) | size <w> <h> | ownview on|off (the area a view of its own, which clips the plugin) |
#   slide off|live|picture | at <fraction> | forward on|off (keys the plugin had no use for handed to Live Room) |
#   refocus on|off | givesizeback on|off | ownwindow (the header's button) | activate | focus |
#   key <space|escape|return|up|down|left|right|r|k|a|z|1> [cmd] | click/dblclick/rightclick <x> <y> |
#   click window <x> <y> | click popup <window's place in the list> <x> <y> | drag <x0> <y0> <x1> <y1> | shot <file> [plugin] | state/probe/windows <file> | winshot <n> <file>
# Mouse presses go straight to the view under the point and keys through the app's own queue; neither needs a macOS
# permission. Superior Drummer takes no press while another app is in front: the script says when that was so.
import lr, glob, hashlib, json, os, re, subprocess, sys, time

args = sys.argv[1:]
def option(name, count, default):
    if name not in args: return default
    i = args.index(name); values = args[i + 1:i + 1 + count]; del args[i:i + 1 + count]
    return values if count > 1 else (values[0] if count == 1 else True)
SIZE = option('--size', 2, ['1440', '900'])
OUT = os.path.abspath(option('--out', 1, lr.REPO + '/build-art/handoff/plugin-embed'))
MANTRA = option('--mantra', 0, False)
SOUND = float(option('--sound', 1, '0'))
ONLY = option('--only', 1, None)
LOOK = float(option('--look', 1, '0'))
PARTS = ONLY.split(',') if ONLY else ['embed', 'mouse', 'keys', 'window', 'clip', 'slide', 'keep', 'popups', 'sizes', 'swap']
DRIVE = lr.WORK + '/drive'
os.makedirs(OUT, exist_ok=True)
TAG = '%sx%s' % (SIZE[0], SIZE[1])

EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
BAND = [('Guitar', 'Archetype Nolly X'), ('Guitar', 'Tone King Imperial MKII X'), ('Bass', 'Darkglass Ultimate'), ('Drums', 'Superior Drummer 3')]
SIX = BAND + [('Guitar', 'Tone King Imperial MKII X'), ('Bass', 'Darkglass Ultimate')]
SHORT = {'Archetype Nolly X': 'nolly', 'Tone King Imperial MKII X': 'toneking', 'Darkglass Ultimate': 'darkglass', 'Superior Drummer 3': 'sd3', 'Mantra': 'mantra'}

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

# the plugins' own settings files, which every host on this Mac shares: read only, to say what changed
HOME = os.path.expanduser('~')
def watched():
    files = glob.glob(HOME + '/Library/Application Support/Neural DSP/*/*.settings') + [HOME + '/Library/Preferences/com.toontrack.superior3.plist', HOME + '/Library/Preferences/com.toontrack.common.plist']
    return {f: hashlib.sha1(open(f, 'rb').read()).hexdigest() for f in sorted(files) if os.path.exists(f)}
def window_sizes():
    out = {}
    for f in glob.glob(HOME + '/Library/Application Support/Neural DSP/*/plugin.settings'):
        m = re.search(r'pluginWindowSize="([^"]*)"', open(f).read()); out[f.split('/')[-2]] = m.group(1) if m else None
    return out

def rigs(): return [r for m in lr.get('/state')['members'] for r in m['rig']]
def run(*lines, timeout=120):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read()
            if text.strip() != 'ok': say('driver: ' + text.strip())
            return text.strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))
def embed(words, wait=0): return run('do stagetab embed ' + words, *(['wait %d' % wait] if wait else []))
def select(i, wait=1500): return run('do stagetab select %s' % (i or 'none'), 'wait %d' % wait)
def state():
    f = DRIVE + '/embed.json'
    if os.path.exists(f): os.remove(f)
    embed('state ' + f); return json.load(open(f))
def windows():
    f = DRIVE + '/windows.json'; embed('windows ' + f); return json.load(open(f))
def stage():
    f = DRIVE + '/stage.json'; run('do stagetab dump ' + f); return json.load(open(f))
def shot(name, plugin=False):
    f = OUT + '/' + name; embed('shot %s%s' % (f, ' plugin' if plugin else ''))
    say('        picture: %s' % f); return f
def playing(): return lr.get('/state')['studio']['playing']
def recording(): return lr.get('/state')['studio']['recording'] or lr.get('/state')['studio']['recordingBand']
def cpu_seconds(pid):
    t = subprocess.run(['ps', '-o', 'cputime=', '-p', str(pid)], capture_output=True, text=True).stdout.strip().split(':')
    return sum(float(x) * 60 ** n for n, x in enumerate(reversed(t))) if t != [''] else 0.0
def cpu_over(pid, secs):
    a = cpu_seconds(pid); time.sleep(secs); return 100.0 * (cpu_seconds(pid) - a) / secs
def audio(): return lr.get('/state')['studio']
def alive(pid): return subprocess.run(['ps', '-o', 'stat=', '-p', str(pid)], capture_output=True, text=True).stdout.strip()[:1] not in ('', 'Z')
def locked(): return '<true/>' in subprocess.run('ioreg -n Root -d1 -a | grep -A1 CGSSessionScreenIsLocked', shell=True, capture_output=True, text=True).stdout
def front():
    embed('activate', wait=250); return 'app in front' in state()['keyboard']
def R(d): return '%dx%d' % (d['w'], d['h'])
def last(s): return ', '.join('%s %d ms' % (k[:-2], round(v)) for k, v in s['last'].items() if k.endswith('Ms')) + (', made new' if s['last']['madeNew'] else ', already there')

def make_band(band):
    f = lr.WORK + '/empty_session.xml'; open(f, 'w', encoding='utf-8').write(EMPTY)
    lr.fixture_band(f, real_plugins=True)
    os.makedirs(DRIVE, exist_ok=True)
    for old in os.listdir(DRIVE): os.remove(DRIVE + '/' + old)
    os.environ.update(LIVEROOM_STUDIO_TEST=DRIVE, LIVEROOM_EMBED_TRIAL='1')
    pid = lr.start(wait_for_kit=False, args=('--size', SIZE[0], SIZE[1]))
    time.sleep(2); ids = []
    for kind, plugin in band:
        had = {r['id'] for r in rigs()}
        lr.cmd(a='addMember', type=kind, wait=0.3)
        for _ in range(40):
            new = [r['id'] for r in rigs() if r['id'] not in had]
            if new: break
            time.sleep(0.25)
        lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5)
        lr.cmd(a='input', id=new[0], ch=-1, wait=0.2)
        ids.append((plugin, new[0]))
    for _ in range(240):
        if all(not r.get('loading') for r in rigs()): break
        time.sleep(0.5)
    for p, i in ids: lr.cmd(a='input', id=i, ch=-1, wait=0.1)
    loaded = {r['id']: r.get('plugin') for r in rigs()}
    check('the band: %s' % ', '.join(p for p, i in ids), all(loaded.get(i) == p or p == 'Mantra' for p, i in ids), loaded)   # (a singer's row does not name its plugin in /state)
    run('do tab stage', 'wait 800')
    return pid, ids

before = watched(); sizes_before = window_sizes()
say('the plugins\' own window sizes on file before: %s' % sizes_before)
pid = None
try:
    if SOUND > 0:
        # ---- the audio thread with six plugins: nothing embedded, one embedded, a different player every 2 s
        pid, ids = make_band(SIX)
        say('the Mac is at its lock screen (nothing is drawn on the display): %s' % locked())
        dev = audio(); say('device: block %s at %s Hz, output muted (LIVEROOM_STUDIO_SILENT); no inputs' % (dev.get('deviceBlock'), dev.get('deviceRate')))
        state_ = lr.get('/state'); say('the copy\'s device, as it reports it: %s' % {k: v for k, v in list(state_.items()) + list(state_['studio'].items()) if 'evice' in k and isinstance(v, (str, int, float))})
        embed('zoomfit on'); embed('follow off'); time.sleep(5)
        def stretch(name, work):
            lr.studio('resetCounters', wait=0.3); x0 = audio().get('deviceXruns', 0)
            work(); st = audio(); blocks = max(1, st.get('blocks', 1))
            say('  %-34s %5.0f s: %s late blocks, slowest block %s us, mean %.0f us of %.0f us, underruns %s, device xruns %s, %d blocks'
                % (name, SOUND, st.get('lateBlocks'), st.get('slowestBlockMicros'), st.get('blockMicros', 0) / blocks, 1e6 * st['deviceBlock'] / st['deviceRate'], st.get('underruns'), st.get('deviceXruns', 0) - x0, blocks))
            return st
        def rest(): time.sleep(SOUND)
        def switching(kept):
            end = time.time() + SOUND; n = 0
            while time.time() < end:
                embed('show %d' % ids[n % len(ids)][1]); n += 1; time.sleep(2)
            say('        (%d switches%s)' % (n, ', editors kept open' if kept else ', an editor made each time'))
        for round_ in range(2):
            embed('show 0'); embed('keep off'); time.sleep(2)
            stretch('nothing embedded', rest)
            embed('show %d' % ids[1][1], wait=1500); stretch('Tone King embedded', rest)
            embed('show %d' % ids[3][1], wait=1500); stretch('Superior Drummer embedded', rest)
            stretch('switching, editors made each time', lambda: switching(False))
            embed('keep on'); stretch('switching, editors kept open', lambda: switching(True))
        check('the copy is still running', alive(pid))
    else:
        pid, ids = make_band(BAND + ([('Vocals', 'Mantra')] if MANTRA else []))
        ID = dict(ids); TK, SD, NO, DG = ID['Tone King Imperial MKII X'], ID['Superior Drummer 3'], ID['Archetype Nolly X'], ID['Darkglass Ultimate']
        embed('zoomfit on'); embed('forward on')
        if LOOK > 0:
            PARTS = []
            select(SD, 2500); infront = front(); s = state()
            say('Superior Drummer is on the Stage at %.0f %% (copy in front: %s, Mac locked: %s). Left alone for %.0f s: look, and hold the mouse over its controls.' % (100 * s['zoom'], infront, locked(), LOOK))
            time.sleep(LOOK); select(0, 500)
        s = state(); say('window %s, room %s; macOS lets this copy picture the screen: %s' % (R(s['windowSize']), R(s['room']), s['screenAccess']))

        if 'embed' in PARTS:
            say('\n== 1. each plugin embedded by selecting its player on the Stage (Player settings open beside it)')
            for plugin, i in ids:
                select(i, 2500); s = state(); e = s.get('editor')
                check('%s is shown inside the window and has drawn' % plugin, s['shown'] == i and e is not None and e['showing'] and s['last']['pictureMs'] > 0, s['message'])
                if e is None: continue
                say('        room %s, area under the header %s; its own size %s, %s; seen at %s%s; %s'
                    % (R(s['room']), R(s['area']), R(e['natural']), 'can be resized' if e['resizable'] else 'fixed', R(e['at']),
                       ' (drawn at %.0f %%)' % (100 * s['zoom']) if abs(s['zoom'] - 1) > 1e-3 else '', last(s)))
                check('%s stays inside the room area' % plugin, not e['spills'], e['at'])
                shot('%s-%s.png' % (SHORT[plugin], TAG))
            say('   the sizes each answers with when asked for others (asked -> given)')
            for plugin, i in ids:
                select(i, 2000); f = DRIVE + '/probe.json'; embed('probe ' + f, wait=400); rows = json.load(open(f))
                say('        %s: %s' % (plugin, '; '.join('%dx%d -> %dx%d' % (r['askedW'], r['askedH'], r.get('innerW', r['gotW']), r.get('innerH', r['gotH'])) for r in rows)))
            select(0, 600)

        if 'mouse' in PARTS:
            say('\n== 2. the mouse inside the embedded plugin')
            select(TK, 2000); infront = front(); v0 = lr.get('/values?id=%d' % TK)['v']
            embed('drag 0.577 0.446 0.577 0.30', wait=900); v1 = lr.get('/values?id=%d' % TK)['v']
            moved = [(n, v0[n], v1[n]) for n in range(len(v0)) if abs(v0[n] - v1[n]) > 1e-4]
            check('Tone King: dragging the Reverb knob up moved a parameter (copy in front: %s)' % infront, len(moved) > 0, moved)
            embed('dblclick 0.577 0.446', wait=700); v2 = lr.get('/values?id=%d' % TK)['v']
            say('        a double click on it: %s' % [(n, v1[n], v2[n]) for n in range(len(v1)) if abs(v1[n] - v2[n]) > 1e-4])
            select(SD, 2500); infront = front(); a = open(shot('mouse-sd3-before.png', True), 'rb').read()
            embed('click 0.351 0.0253', wait=1200); b = open(shot('mouse-sd3-grooves.png', True), 'rb').read()
            say('        Superior Drummer drawn at %.0f %%: a press on its Grooves tab changed its picture: %s (copy in front: %s)' % (100 * state()['zoom'], a != b, infront))
            embed('click 0.281 0.0253', wait=800); select(0, 600)

        if 'keys' in PARTS:
            say('\n== 3. the keyboard: Space (the menu bar\'s Play / Stop), a letter, Escape')
            def keys(label, forward):
                embed('forward on' if forward else 'forward off'); embed('clearkeys'); s = state()
                say('   %s\n        keyboard held by: %s; Live Room\'s focus: %s' % (label, s['keyboard'], s['focus']))
                out = {}
                for key in ('space', 'space', 'a', 'escape'):
                    was = playing(); embed('key ' + key, wait=500); s = state()
                    out[key] = (playing() != was, s['visible'])
                    say('        %-7s Play/Stop %s; reached Live Room\'s contents %s, its window frame %s; panel %s'
                        % (key, 'toggled' if playing() != was else 'unchanged', s['keysSeen'], s['keysAtTop'], 'open' if s['visible'] else 'closed')); embed('clearkeys')
                if playing(): embed('key space', wait=500)
                return out
            select(TK, 2000); infront = front(); embed('click 0.577 0.446', wait=600)
            o = keys('Tone King embedded, its knob pressed last; unused keys not handed on (copy in front: %s)' % infront, False)
            check('Space still plays and stops with the plugin pressed last', o['space'][0])
            select(TK, 2000); front(); embed('click 0.577 0.446', wait=600)
            o = keys('the same, unused keys handed on to Live Room', True)
            check('Escape closes the panel when unused keys are handed on', not o['escape'][1])
            select(SD, 2500); infront = front(); embed('click 0.5 0.6', wait=600)
            keys('Superior Drummer embedded, its kit pressed last; unused keys handed on (copy in front: %s)' % infront, True)
            select(0, 600); s = state(); say('   after the panel has closed: keyboard held by %s; Live Room\'s focus: %s' % (s['keyboard'], s['focus']))
            if playing(): embed('key space', wait=500)
            if stage()['click']: embed('focus'); embed('key k', wait=400)

        if 'window' in PARTS:
            say('\n== 4. the plugin\'s own window and the Stage: one editor, and its own window wins until it is closed (PluginEditors)')
            def shot_of(i): return lr.get('/shot?id=%d' % i, raw=True)
            def own_windows(): return [(w['title'], '%dx%d' % (w['w'], w['h'])) for w in windows() if w['visible']][1:]
            for plugin, i in ((('Tone King Imperial MKII X', TK), ('Superior Drummer 3', SD))):
                select(0, 500); lr.cmd(a='window', id=i, wait=1.5)
                check('%s: its own window opens' % plugin, lr.get('/values?id=%d' % i)['windowOpen'])
                select(i, 2000); s = state()
                check('%s: the player selected, its own window stays and the panel says so' % plugin, s['windowOpen'] and s['inOwnWindow'] and s.get('editor') is None, s['message'])
                embed('ownwindow', wait=2000); s = state()
                check('%s: "Show it here" closes that window and the plugin is here' % plugin, s.get('editor') is not None and s['editor']['showing'] and not s['windowOpen'] and not own_windows(), (s['message'], own_windows()))
                here = shot_of(i)
                check('%s: the phone\'s picture of it is taken from the Stage' % plugin, len(here) > 2000, len(here))
                lr.cmd(a='window', id=i, wait=2.0); s = state()
                check('%s: asked for its own window while here, it moves there and the panel says so' % plugin, s['windowOpen'] and s['inOwnWindow'] and s.get('editor') is None, s['message'])
                own = own_windows()
                check('%s: that window holds the plugin, not a list of sliders (468 wide)' % plugin, len(own) == 1 and not own[0][1].startswith('468x'), own)
                check('%s: the phone\'s picture of it is taken from that window' % plugin, len(shot_of(i)) > 2000)
                lr.cmd(a='windowClose', id=i, wait=2.0); s = state()
                check('%s: that window closed from the phone, it is back here' % plugin, s.get('editor') is not None and s['editor']['showing'] and not s['windowOpen'], s['message'])
                for n in range(3):   # (and three more times round)
                    lr.cmd(a='window', id=i, wait=0.8); lr.cmd(a='windowClose', id=i, wait=0.8)
                check('%s: three more times there and back, the copy still runs' % plugin, alive(pid) and state().get('editor') is not None)
            # the phone's press, on the Stage: Tone King's Gate switch (a press needs the copy in front for some plugins)
            select(TK, 2000); infront = front(); v0 = lr.get('/values?id=%d' % TK)['v']
            lr.cmd(a='click', id=TK, x=0.208, y=0.115, wait=1.0); v1 = lr.get('/values?id=%d' % TK)['v']
            say('        the phone\'s press on Tone King\'s Gate switch while it is on the Stage (copy in front: %s, Mac locked: %s): parameters changed %s'
                % (infront, locked(), [(n, v0[n], v1[n]) for n in range(len(v0)) if abs(v0[n] - v1[n]) > 1e-4]))
            if v0 != v1: lr.cmd(a='click', id=TK, x=0.208, y=0.115, wait=0.6)
            for n in range(24): select([TK, SD, NO, DG, 0][n % 5], 150)
            select(0, 800); check('24 quick changes of player (150 ms apart): the copy still runs, the panel is closed', alive(pid) and not state()['visible'])
            lr.cmd(a='window', id=NO, wait=1.2); lr.cmd(a='plugin', id=NO, name='Tone King Imperial MKII X', wait=0.5)
            for _ in range(60):
                time.sleep(0.5)
                if all(not r.get('loading') for r in rigs()): break
            check('another plugin chosen while the old one\'s own window is open: the window goes with the old plugin', not lr.get('/values?id=%d' % NO)['windowOpen'] and not own_windows() and alive(pid), own_windows())
            say('        the Neural DSP window sizes on file now: %s' % window_sizes())

        if 'clip' in PARTS:
            say('\n== 5. a plugin larger than the area: Superior Drummer at its own size (not drawn smaller)')
            embed('zoomfit off'); select(SD, 2500); s = state()
            say('        as a plain child of the window: seen at %s at %d,%d in an area of %s; over the band strip and Player settings: %s' % (R(s['editor']['at']), s['editor']['at']['x'], s['editor']['at']['y'], R(s['area']), s['editor']['spills']))
            shot('sd3-own-size-spills-%s.png' % TAG)
            select(0, 500); embed('ownview on'); select(SD, 2500); s = state()
            check('with the area as a view of its own the plugin is still shown', s.get('editor') is not None and s['editor']['showing'], s['message'])
            shot('sd3-own-size-clipped-%s.png' % TAG)
            select(TK, 2000); s = state(); say('        Tone King in the same view: %s, %s' % (R(s['editor']['at']) if s.get('editor') else None, last(s)))
            shot('toneking-ownview-%s.png' % TAG)
            select(0, 500); embed('ownview off'); embed('zoomfit on')

        if 'slide' in PARTS:
            say('\n== 6. sliding in (220 ms): the plugin\'s own view moved every frame, or a picture of it moved and the plugin shown at the end')
            def steps(s):
                gaps = s['slideSteps']['intervalsMs'][1:]; costs = s['slideSteps']['costsMs']
                return '%d steps, gaps median %.1f ms, worst %.1f ms; moving it took at most %.1f ms' % (len(costs), sorted(gaps)[len(gaps) // 2] if gaps else 0, max(gaps) if gaps else 0, max(costs) if costs else 0)
            for mode in ('live', 'picture'):
                embed('slide ' + mode)
                for rnd in range(2):
                    for plugin, i in ids[:4]:
                        select(i, 1800); s = state()
                        say('        %-8s %-26s %s; %s' % (mode, plugin, steps(s), last(s)))
            embed('slide live'); embed('keep on')
            for rnd in range(3):
                for plugin, i in ids[:4]:
                    select(i, 1800); s = state()
                    say('        live, editors kept open, round %d  %-26s %s; %s' % (rnd + 1, plugin, steps(s), last(s)))
            embed('keep off'); select(0, 500)
            embed('slide off'); select(TK, 1500); embed('at 0.5', wait=300); shot('slide-halfway-toneking-%s.png' % TAG); embed('at 0')
            select(0, 500); embed('ownview on'); embed('slide live')
            for plugin, i in ids[:4]:
                select(i, 1800); s = state(); say('        live, area a view of its own  %-26s %s; %s' % (plugin, steps(s), last(s)))
            embed('slide off'); select(TK, 1500); embed('at 0.5', wait=300); shot('slide-halfway-toneking-ownview-%s.png' % TAG); embed('at 0')
            select(0, 500); embed('ownview off')

        if 'keep' in PARTS:
            say('\n== 7. an editor made each time against editors kept open')
            def foot(): time.sleep(1.5); return state()['footprintMB']
            embed('keep off'); select(0, 800); base = foot(); say('        memory with nothing embedded: %.0f MB' % base)
            for rnd in range(2):
                for plugin, i in ids[:4]:
                    select(i, 1500); s = state(); say('        made each time, round %d  %-26s %s; memory %.0f MB' % (rnd + 1, plugin, last(s), s['footprintMB']))
            select(0, 800); closed = foot(); say('        all closed again: %.0f MB (%+.0f MB against the start)' % (closed, closed - base))
            embed('keep on')
            for rnd in range(3):
                for plugin, i in ids[:4]:
                    select(i, 1500); s = state(); say('        kept open, round %d       %-26s %s; held %d; memory %.0f MB' % (rnd + 1, plugin, last(s), len(s['held']), s['footprintMB']))
            select(0, 800); kept = foot(); say('        four editors kept open and hidden: %.0f MB (%+.0f MB against all closed)' % (kept, kept - closed))
            embed('keep off'); select(0, 500); say('        let go of again: %.0f MB' % foot())

        if 'popups' in PARTS:
            say('\n== 8. pop-ups')
            def shown_windows(): return [(w['index'], w['class'][:14], w['title'], '%dx%d' % (w['w'], w['h']), 'level %d' % w['level'], 'child' if w['child'] else '') for w in windows() if w['visible']]
            if locked(): say('        THE MAC IS AT ITS LOCK SCREEN: no app can be in front, and a plugin\'s menu closes at once when its app is not. Nothing below shows a pop-up.')
            select(TK, 2000); infront = front(); say('        windows of the copy before: %s' % shown_windows())
            embed('click 0.556 0.173', wait=1200); ws = shown_windows(); say('        Tone King\'s preset list pressed (copy in front: %s): %s' % (infront, ws))
            shot('popup-toneking-presets-window-%s.png' % TAG)
            for w in ws[1:]: embed('winshot %d %s/popup-toneking-presets-%d.png' % (w[0], OUT, w[0]))
            embed('key escape', wait=600); embed('click 0.5 0.80', wait=600); say('        after Escape and a press elsewhere: %s' % shown_windows())
            select(SD, 2500); infront = front(); embed('click 0.153 0.0245', wait=1200); ws = shown_windows(); say('        Superior Drummer\'s View menu pressed (copy in front: %s): %s' % (infront, ws))
            shot('popup-sd3-view-window-%s.png' % TAG)
            for w in ws[1:]: embed('winshot %d %s/popup-sd3-view-%d.png' % (w[0], OUT, w[0]))
            embed('key escape', wait=600); embed('click 0.5 0.6', wait=600); say('        after Escape and a press elsewhere: %s' % shown_windows())
            def popup(name, i, x, y, tag, window=False):
                select(i, 2200); infront = front(); before = shown_windows()
                embed('click %s%s %s' % ('window ' if window else '', x, y), wait=1300); ws = [w for w in shown_windows() if w not in before]
                say('        %s (copy in front: %s, Mac locked: %s): %s' % (name, infront, locked(), ws or 'no new window'))
                for w in ws: embed('winshot %d %s/popup-%s-%d.png' % (w[0], OUT, tag, w[0]))
                if ws: shot('popup-%s-window-%s.png' % (tag, TAG))
                embed('key escape', wait=700); left = [w for w in shown_windows() if w not in before]
                say('             after Escape: %s; panel %s' % (left or 'closed', 'open' if state()['visible'] else 'CLOSED'))
                if left: embed('key escape', wait=700)
            popup('Tone King\'s folder button (a file window)', TK, 0.702, 0.174, 'toneking-folder')
            popup('Tone King\'s three dots', TK, 0.725, 0.115, 'toneking-dots')
            popup('Nolly\'s preset list', NO, 0.578, 0.174, 'nolly-presets')
            popup('Darkglass\'s preset list', DG, 0.63, 0.172, 'darkglass-presets')
            popup('Superior Drummer\'s preset list', SD, 0.767, 0.024, 'sd3-preset')
            popup('Live Room\'s own scenes list, which drops over the plugin', TK, 0.16, 0.057, 'liveroom-scenes', window=True)
            popup('Live Room\'s own song list', TK, 0.85, 0.057, 'liveroom-song', window=True)
            select(TK, 2000); run('do stagetab sheet on', 'wait 800'); shot('addplayer-sheet-over-plugin-%s.png' % TAG)
            run('do stagetab sheet off', 'wait 400'); select(0, 500)

        if 'keys2' in PARTS:
            say('\n== 8b. typing in a plugin\'s own text field, and Space, R and Escape afterwards (Mac locked: %s)' % locked())
            def then_keys(label):
                for key in ('space', 'space', 'r', 'escape'):
                    was, rec = playing(), recording(); embed('clearkeys'); embed('key ' + key, wait=600); s = state()
                    say('        %-28s %-7s Play/Stop %s; recording %s -> %s; frame saw %s; panel %s'
                        % (label, key, 'toggled' if playing() != was else 'unchanged', rec, recording(), s['keysAtTop'], 'open' if s['visible'] else 'closed'))
                    if recording() and not rec: embed('key r', wait=800); say('             (the take stopped again: %s)' % (not recording()))
                if playing(): embed('focus'); embed('key space', wait=500)
                if recording(): embed('focus'); embed('key r', wait=800)
            select(SD, 2500); infront = front(); embed('click 0.351 0.0253', wait=1200); embed('click 0.0377 0.326', wait=800)
            for key in ('a', '1', 'k'): embed('key ' + key, wait=300)
            shot('keys-sd3-search-typed.png', True); say('        Superior Drummer\'s Grooves search, a 1 k typed (copy in front: %s): see the picture' % infront)
            embed('key escape', wait=600); shot('keys-sd3-search-left.png', True)
            then_keys('Superior Drummer, field left:')
            embed('click 0.281 0.0253', wait=800)
            select(SD, 2500); front(); embed('click 0.5 0.6', wait=600); then_keys('Superior Drummer, kit pressed:')
            select(TK, 2000); front(); embed('click 0.577 0.446', wait=600); then_keys('Tone King, knob pressed:')
            select(TK, 2000); front(); embed('click 0.674 0.115', wait=1200); shot('keys-toneking-saveas.png', True)
            for key in ('a', '1'): embed('key ' + key, wait=300)
            shot('keys-toneking-saveas-typed.png', True); say('        Tone King\'s Save as, a 1 typed: see the pictures (Escape next; nothing is saved)')
            embed('key escape', wait=800); shot('keys-toneking-saveas-escaped.png', True)
            then_keys('Tone King, Save as left:'); select(0, 600)

        if 'ownview' in PARTS:
            say('\n== 8c. the area as a view of its own (the real hosting): mouse, keys and a menu (Mac locked: %s)' % locked())
            select(0, 500); embed('ownview on'); embed('forward on'); select(TK, 2000); infront = front(); v0 = lr.get('/values?id=%d' % TK)['v']
            embed('drag 0.577 0.446 0.577 0.30', wait=900); v1 = lr.get('/values?id=%d' % TK)['v']
            say('        Tone King\'s Reverb knob dragged (copy in front: %s): %s' % (infront, [(n, v0[n], v1[n]) for n in range(len(v0)) if abs(v0[n] - v1[n]) > 1e-4]))
            embed('dblclick 0.577 0.446', wait=600); s = state(); say('        keyboard held by: %s; Live Room\'s focus: %s' % (s['keyboard'], s['focus']))
            for key in ('space', 'space', 'a', 'escape'):
                was = playing(); embed('clearkeys'); embed('key ' + key, wait=500); s = state()
                say('        %-7s Play/Stop %s; reached Live Room\'s contents %s, its window frame %s; panel %s' % (key, 'toggled' if playing() != was else 'unchanged', s['keysSeen'], s['keysAtTop'], 'open' if s['visible'] else 'closed'))
            if playing(): embed('focus'); embed('key space', wait=500)
            select(TK, 2000); front(); wins = [(w['title'], w['w'], w['h'], w['x'], w['y']) for w in windows() if w['visible']]
            embed('click 0.556 0.173', wait=1200); now = [(w['title'], w['w'], w['h'], w['x'], w['y']) for w in windows() if w['visible']]
            say('        Tone King\'s preset list: windows before %s, after %s' % (wins, [w for w in now if w not in wins]))
            embed('key escape', wait=600); select(SD, 2500); front(); embed('click 0.153 0.0245', wait=1200)
            say('        Superior Drummer\'s View menu: %s' % [(w['title'], w['w'], w['h']) for w in windows() if w['visible']][1:]); embed('key escape', wait=600)
            select(0, 500); embed('ownview off')

        if 'cpu' in PARTS:
            say('\n== 7b. what editors cost the app while they are kept (whole app, all threads, 10 s each; Mac locked: %s)' % locked())
            embed('keep off'); select(0, 1000); say('        nothing open:                      %5.1f %% of one core' % cpu_over(pid, 10))
            for plugin, i in ids[:4]:
                select(i, 2500); say('        %-26s shown:   %5.1f %%' % (plugin, cpu_over(pid, 10)))
            select(0, 1000); embed('keep on')
            for plugin, i in ids[:4]: select(i, 2000)
            select(0, 1500); say('        four kept open, all hidden:        %5.1f %%  (held %d)' % (cpu_over(pid, 10), len(state()['held'])))
            select(TK, 2000); say('        four kept open, Tone King shown:   %5.1f %%' % cpu_over(pid, 10))
            embed('keep off'); select(0, 1000); say('        let go of again:                   %5.1f %%' % cpu_over(pid, 10))

        if 'sizes' in PARTS:
            say('\n== 9. other window sizes (Player settings open): the room, the area under the header, and what each plugin is given')
            for w, h in ((1160, 660), (1240, 760), (1440, 900), (1920, 1080), (2560, 1440)):
                run('do stagetab windowsize %d %d' % (w, h), 'wait 600'); line = []
                for plugin, i in ids[:4]:
                    select(i, 1500); s = state(); e = s.get('editor')
                    line.append('%s %s%s%s' % (SHORT[plugin], R(e['at']) if e else '-', ' at %.0f %%' % (100 * s['zoom']) if abs(s['zoom'] - 1) > 1e-3 else '', ' SPILLS' if e and e['spills'] else ''))
                    if (w, h) == (1160, 660): shot('%s-%dx%d.png' % (SHORT[plugin], w, h))
                say('        window %dx%d: room %s, area %s: %s' % (w, h, R(s['room']), R(s['area']), '; '.join(line)))
            run('do stagetab windowsize %s %s' % (SIZE[0], SIZE[1]), 'wait 600'); select(0, 500)

        if 'swap' in PARTS:
            say('\n== 10. the plugin taken away while it is embedded')
            has = {r['id']: r.get('plugin') for r in rigs()}[NO]; other = 'Archetype Nolly X' if has != 'Archetype Nolly X' else 'Tone King Imperial MKII X'
            select(NO, 2000); lr.cmd(a='plugin', id=NO, name=other, wait=0.5)
            for _ in range(60):
                time.sleep(0.5)
                if all(not r.get('loading') for r in rigs()): break
            time.sleep(2); s = state()
            check('the plugin changed for another while embedded: the copy runs and the new one is shown', alive(pid) and s.get('editor') is not None and s['plugin'] == other, (s['plugin'], s['message']))
            select(0, 500)
        check('the copy is still running at the end', alive(pid))
finally:
    lr.stop(); time.sleep(1.5)

after = watched(); sizes_after = window_sizes()
changed = [f for f in after if before.get(f) != after[f]] + [f for f in before if f not in after]
say('\nthe plugins\' own window sizes on file after: %s' % sizes_after)
check('the plugins\' own settings files are as they were before the run', not changed, [f.replace(HOME, '~') for f in changed])
left = subprocess.run('ps -axo pid,command | grep "MacOS/Live Room" | grep -v grep', shell=True, capture_output=True, text=True).stdout.strip()
say('Live Room copies running now: %s' % (left or 'none'))
print('\nall passed' if not fails else '\n%d FAILED:\n  %s' % (len(fails), '\n  '.join(fails)))
sys.exit(1 if fails else 0)
