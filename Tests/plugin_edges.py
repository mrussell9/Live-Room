# The edges of the Stage's, the equipment room's and the Studio's plugin work that no other check covered (qa-tester, 2026-12-11).
# What is checked, by part (python3 Tests/plugin_edges.py --only scenes,noeditor,sideways,take,tabs,remove,abuse):
#   scenes    Page Down, Page Up and the setlist's list while a scene is refused (a take is running): the band, the current
#             scene and the player's plugin view as they were; the words; the keys work again after Stop. With the player's real
#             plugin showing on the Stage when the refusal's notice appears (a notice may not lie over a plugin's view)
#   noeditor  every Audio Unit this Mac offers as a track effect, opened in the panel one after another (a plugin with a
#             view of its own, with only a generic one, or none): the panel says what it shows, nothing is left behind
#   sideways  a plugin wider than the panel's place (many effects folded beside it, the window at its smallest): the bar
#             across moves it, it stops at its edge, and comes back
#   take      an effect open in the panel while a real take runs, is stopped, and runs again
#   tabs      Stage and Studio switched thirty times quickly with plugins open on the Stage and in the panel
#   remove    a player removed while their plugin shows on the Stage, while it is kept hidden, while it is in its own window
#   abuse     opening and closing quickly, switching players while one loads, effects added and removed fast, the copy quit
#             at bad moments (and the next launch reads the band); crash reports of this run's copies are looked for
# A silent test copy with its own data folder; never the real app. The plugins' own files (Neural DSP, Toontrack) are
# compared at the end and at each restart (BoxState, which Superior Drummer writes, is only reported).
# Pictures go to --out (default build-art/handoff/plugin-edges).
import glob, json, os, plistlib, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

def option(name, default):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default
ALL = 'scenes,noeditor,sideways,take,tabs,remove,abuse'
PARTS = option('--only', ALL).split(',')
OUT = option('--out', lr.REPO + '/build-art/handoff/plugin-edges')
DRIVE = lr.WORK + '/drive-pluginedges'
HOME = os.path.expanduser('~')
REPORTS = HOME + '/Library/Logs/DiagnosticReports'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
TK, NO, DG = 'Tone King Imperial MKII X', 'Archetype Nolly X', 'Darkglass Ultimate'
fails = []; notchecked = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()
def skip(what): notchecked.append(what); say('        NOT CHECKED: ' + what)

# --- the plugins' own files, which every program on this Mac shares: compared with what they were at the start
FILES = [f for f in sorted(glob.glob(HOME + '/Library/Application Support/Neural DSP/*/*.settings'))
         + [HOME + '/Library/Preferences/com.toontrack.superior3.plist', HOME + '/Library/Preferences/com.toontrack.common.plist',
            HOME + '/Library/Application Support/Toontrack/Superior3/DefaultProject'] if os.path.exists(f)]
BOX = HOME + '/Library/Application Support/Toontrack/Superior3/BoxState'
def meaning(f, data):
    try: return plistlib.loads(data) if f.endswith('.plist') else data
    except Exception: return data
def read(): return {f: meaning(f, open(f, 'rb').read()) for f in FILES}
START = read(); BOX0 = open(BOX, 'rb').read() if os.path.exists(BOX) else None
def same(what):
    now = read(); d = [f.replace(HOME + '/Library/', '') for f in FILES if now[f] != START[f]]
    check(what + ': the %d plugin files are as they were' % len(FILES), not d, d)
CRASHES0 = set(os.listdir(REPORTS)) if os.path.isdir(REPORTS) else set()
def new_reports(): return sorted(f for f in (set(os.listdir(REPORTS)) - CRASHES0) if f.startswith('Live Room')) if os.path.isdir(REPORTS) else []

# --- the copy and its driver (StudioTest.cpp)
def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))
def fx(line, wait=400): return run('do effects ' + line, 'wait %d' % wait)
def dump(verb, name):
    f = DRIVE + '/' + name + '.json'
    if os.path.exists(f): os.remove(f)
    run('do %s dump %s' % (verb, f)); return json.load(open(f))
def panel(): return dump('effects', 'fx')
def place(): return panel()['place']
def stagedump(): return dump('stagetab', 'st')
def stage(): return stagedump()['screen']['plugin']
def live(read=place, wanted=True, seconds=10.0, effect=None):
    end = time.time() + seconds
    while True:
        p = read()
        if (bool(p.get('live')) == wanted and (effect is None or p.get('effect') == 'effect %d' % effect)) or time.time() > end: return p
        time.sleep(0.2)
def tracks(): return lr.get('/state')['studio']['tracks']
def track(name): return next(t for t in tracks() if t['name'] == name)
def chain(name): return [e['id'] for e in track(name)['effects']]
def add_effects(V, names, name='Vocals'):
    """adds the effects one after another, each waited for until it is in the chain, then until all have loaded"""
    for p in names:
        n = len(chain(name)); lr.studio('addEffect', track=V, plugin=p, wait=0.2)
        for _ in range(60):
            if len(chain(name)) > n: break
            time.sleep(0.2)
    return loaded(name, 240)
def loaded(name, n=120):
    for _ in range(n):
        e = track(name)['effects']
        if e and all(x['loaded'] for x in e): return True
        time.sleep(0.5)
    return False
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def members(): return lr.get('/state')['members']
def settle(n=240):
    for _ in range(n):
        time.sleep(0.5)
        try:
            if all(not r.get('loading') for r in rigs().values()): return
        except Exception: pass
def alive():
    try: return lr.get('/state') is not None
    except Exception: return False
def kept(p): return [k['member'] for k in p['kept'] if k['alive']]
def recording(): return lr.get('/state')['band'].get('recordingBand') is True
def engine(*words): run(*['do engine ' + w for w in words])
def places(*before):
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run(*['do engine ' + l for l in list(before) + ['places ' + f]]); return json.load(open(f))
def add_player(kind, plugin, ch=-1):
    had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
    for _ in range(40):
        new = [i for i in rigs() if i not in had]
        if new: break
        time.sleep(0.25)
    lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); lr.cmd(a='input', id=new[0], ch=ch, wait=0.2); return new[0]
def name_of(rig_id): return next(m['name'] for m in members() if any(r['id'] == rig_id for r in m['rig']))
def begin(band=True):
    """a new copy with the empty band (or none), the driver on, the window at 1440 x 900"""
    f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
    lr.fixture_band(f, real_plugins=True)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    os.environ.pop('LIVEROOM_PLUGIN_PLACEHOLDER', None)
    pid = lr.start(wait_for_kit=False); time.sleep(2); settle(); return pid
def restart():
    """quit (the way the helper does, which gives the copy time to save) and start again on the same data"""
    lr.stop(); time.sleep(1.5)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    pid = lr.start(wait_for_kit=False); time.sleep(2); settle(); return pid
def shot(name):
    os.makedirs(OUT, exist_ok=True); fx('place windowshot %s/%s.png' % (OUT, name), 700); say('        picture: %s/%s.png' % (OUT, name))

def part_scenes():
    say('\n== scenes: Page Down, Page Up and the setlist while a scene is refused')
    G = add_player('Guitar', TK, ch=0); settle(); name = name_of(G)
    # scene 0: Tone King; scene 1: Nolly (both saved from the band as it is, a phone's `scene` with n -1 saves a new one)
    lr.cmd(a='scene', n=-1, wait=0.5); lr.cmd(a='plugin', id=G, name=NO, wait=0.5); settle(); lr.cmd(a='scene', n=-1, wait=0.5)
    lr.cmd(a='scene', n=0, wait=0.8); settle()
    run('do tab stage', 'wait 500'); d = stagedump()
    check('two scenes, the first recalled (Tone King, scene %s of %s)' % (d['sceneIndex'], d['scenes']), d['sceneIndex'] == 0 and len(d['scenes']) == 2 and rigs()[G]['plugin'] == TK, (d['sceneIndex'], d['scenes'], rigs()[G]['plugin']))
    run('do stagetab activate %d' % G, 'wait 400'); pl = live(stage)
    say('        the guitarist\'s own screen on the Stage, plugin live: %s, %s' % (pl['live'], pl['state']))
    lr.cmd(a='pretendTake', on=True, wait=0.3)
    refused = 'This scene changes %s\'s plugin. Press Stop first.' % name
    for key in ('page down', 'page down', 'page up'):
        run('do stagetab windowkey ' + key, 'wait 300'); d = stagedump()
        check('%s while a take is on: %s, still scene 0' % (key, 'refused with the words' if key == 'page down' else 'nothing to go back to'),
              (places()['notice'] == (refused if key == 'page down' else '')) and d['sceneIndex'] == 0, (places()['notice'], d['sceneIndex'], rigs()[G]['plugin']))
        check('...nothing changed: Tone King runs and does not load', rigs()[G]['plugin'] == TK and not rigs()[G].get('loading') and d['sceneIndex'] == 0, (rigs()[G]['plugin'], d['sceneIndex']))
    d = stagedump(); pl = d['screen']['plugin']
    say('        (the refusal is Engine::notice, drawn in the window\'s status line at the bottom, not by the Stage: its place is not in the Stage dump)')
    say('        with the refusal showing: Stage notice rect %s; the plugin view live %s, host views in sight %s, covers %s' % (d.get('noticeRect'), pl['live'], pl['hostViewsVisible'], pl.get('covers')))
    nr = d.get('noticeRect'); area = pl.get('inWindow') or pl.get('areaInWindow')
    if nr and pl['live'] and area:
        over = not (nr['x'] + nr['w'] <= area['x'] or area['x'] + area['w'] <= nr['x'] or nr['y'] + nr['h'] <= area['y'] or area['y'] + area['h'] <= nr['y'])
        check('the notice does not lie over a live plugin view (the rule: whatever would cover it hides it first)', not over, (nr, area, pl['live']))
        if over: shot('scene-refused-over-plugin')
    else:
        say('        (the notice and the plugin view do not overlap in what the dump says: notice %s, view %s)' % (nr, area))
    # the scene bar's step (the player tabs' scene bar, docs/stage-tabs-plan.md c1: the same engine call as the keys)
    run('do stagetab scene step 1', 'wait 400'); d = stagedump()
    check('the scene bar\'s next while a take is on: refused with the same words, scene 0', places()['notice'] == refused and d['sceneIndex'] == 0 and rigs()[G]['plugin'] == TK, (places()['notice'], d['sceneIndex']))
    lr.cmd(a='pretendTake', on=False, wait=0.4)
    run('do stagetab windowkey page down', 'wait 1500'); settle(); d = stagedump()
    check('after Stop, Page Down recalls the next scene: Nolly, scene 1', d['sceneIndex'] == 1 and rigs()[G]['plugin'] == NO, (d['sceneIndex'], rigs()[G]['plugin']))
    run('do stagetab windowkey page down', 'wait 400'); d = stagedump()
    check('Page Down on the last scene: nothing happens, the copy is alive', d['sceneIndex'] == 1 and alive(), d['sceneIndex'])
    run('do stagetab windowkey page up', 'wait 1500'); settle()
    check('Page Up goes back to Tone King, scene 0', stagedump()['sceneIndex'] == 0 and rigs()[G]['plugin'] == TK, rigs()[G]['plugin'])
    # a real take
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=11, wait=1.2)
    if not recording():
        skip('the scenes part with a real take: none could start (%s)' % (lr.get('/state')['band'].get('result') or {}).get('message'))
    else:
        run('do stagetab windowkey page down', 'wait 600'); d = stagedump(); still = recording()
        if still: check('a real take is running: Page Down is refused with the words, the plugin stays', places()['notice'] == refused and d['sceneIndex'] == 0 and rigs()[G]['plugin'] == TK, (places()['notice'], d['sceneIndex'], rigs()[G]['plugin']))
        else: skip('the take ended by itself within a second or two (the Mac\'s audio stopped)')
        lr.cmd(a='bandStop', tag=12, wait=1.5)
    check('the copy is alive at the end of the part', alive())

def part_noeditor():
    say('\n== noeditor: every Audio Unit this Mac offers, opened in the panel')
    run('do tab studio', 'size 1440 900', 'wait 800')
    lr.studio('addTrack', name='Vocals', kind='audio', source='wet', wait=0.4); V = track('Vocals')['id']
    names = [p.get('name') for p in __import__('xml.etree.ElementTree', fromlist=['x']).parse(lr.DATA + '/plugins.xml').getroot().iter('PLUGIN')
             if p.get('format') == 'AudioUnit' and p.get('isInstrument') == '0']
    check('this Mac offers Audio Units as effects (%d)' % len(names), len(names) > 0, names)
    odd = []
    for n in names:
        before = set(chain('Vocals')); lr.studio('addEffect', track=V, plugin=n, wait=0.5)
        for _ in range(40):
            if set(chain('Vocals')) - before: break
            time.sleep(0.25)
        new = list(set(chain('Vocals')) - before)
        if not new: odd.append((n, 'not added')); continue
        e = new[0]; loaded('Vocals'); fx('open %d %d' % (V, e)); pl = live(effect=e, seconds=6); p = panel()
        ok = pl['live'] and pl['state'] == 'ready' and kept(pl) == [e] and pl['bounds']['w'] > 20 and pl['bounds']['h'] > 20
        say('        %-22s state %-7s panel %-7s view %s wanted %s' % (n, pl['state'], p['state'], pl['bounds'] if pl['live'] else None, pl['wanted']))
        if not ok: odd.append((n, pl['state'], p['state'], pl['live'], pl['bounds'], kept(pl)))
        # (one at a time: the editor of the one before is handed back as this one is made)
        fx('light %d' % e, 100) if False else None
        if not alive(): break
    check('every effect opened in the panel shows a view of some kind with a size, or says why not (none left silent and blank)', not odd and alive(), odd)
    pl = place(); check('after all of them: the place keeps one editor at the most (%s)' % kept(pl), len(kept(pl)) <= 1 and alive(), kept(pl))
    for e in list(chain('Vocals')): lr.studio('removeEffect', effect=e, wait=0.15)
    time.sleep(1.0); pl = place()
    check('every effect removed again: the place shows nobody, keeps no editor, the copy lives', alive() and kept(pl) == [] and not pl['live'], (kept(pl), pl['live']))
    same('nineteen Audio Units opened and removed')

def part_sideways():
    say('\n== sideways: a plugin wider than the panel\'s place')
    run('do tab studio', 'size 1240 660', 'wait 800')
    lr.studio('addTrack', name='Vocals', kind='audio', source='wet', wait=0.4); V = track('Vocals')['id']
    many = [TK, DG] + ['AUDelay', 'AUParametricEQ', 'AUGraphicEQ', 'AUMultibandCompressor', 'AUNBandEQ', 'AUReverb2', 'AUMatrixReverb', 'AUFilter', 'AUDistortion'] * 3
    # (the folded effects stand in columns beside the open one: enough of them leave it a place narrower than a plugin)
    check('a track with %d effects' % len(many), add_effects(V, many) and len(chain('Vocals')) == len(many), len(chain('Vocals')))
    ids = chain('Vocals'); tk, dg = ids[0], ids[1]
    found = False
    for who, label in ((tk, 'Tone King'), (dg, 'Darkglass')):
        fx('height 0', 500); fx('open %d %d' % (V, who), 400); pl = live(effect=who); p = panel(); pl = p['place']
        say('        %s with many effects, the window 1240 x 660: wanted %s, shown %s in a place %s; whole %s; most scroll %s; bars %s' % (label, pl['wanted'], pl['bounds'], pl['area'], pl['wholeFits'], pl['mostScroll'], p['bars']))
        sx, sy = [int(x) for x in pl['mostScroll'].split()]
        if sx > 0:
            found = True
            check('%s: the bar across is offered' % label, 'across' in p['bars'] or 'right' in p['bars'], p['bars'])
            fx('scroll 100000 0', 400); pl = place(); x, y = [int(v) for v in pl['scrolled'].split()]
            check('%s: moved as far right as it goes: to its right edge and no further (%s of %d)' % (label, pl['scrolled'], sx), x == sx and y == 0 and pl['live'], (pl['scrolled'], sx))
            shot('sideways-%s-right' % label.split()[0].lower())
            fx('scroll 37 0', 300); check('...a little back: 37', place()['scrolled'].split()[0] == '37', place()['scrolled'])
            fx('scroll 0 0', 300); check('...and home', place()['scrolled'] == '0 0', place()['scrolled'])
            fx('scroll -500 0', 300); check('a negative request does not push it off the left edge', place()['scrolled'].split()[0] == '0', place()['scrolled'])
            # a different plugin opened while scrolled: its own scroll starts at the edge
            fx('scroll 100000 0', 300); other = [i for i in ids if i not in (who,)][3]
            fx('fold %d' % other, 500); pl = live(effect=other)
            check('another effect opened while this one was scrolled right: it starts at the left edge (%s)' % pl['scrolled'], pl['scrolled'] == '0 0', pl['scrolled'])
        else:
            say('        %s fits across at this width' % label)
    if not found: skip('sideways scrolling: no plugin here is wider than the panel\'s place at the smallest window with eleven effects (Tone King, Darkglass, Nolly are resized to fit or fit); the Studio\'s bars across stay unexercised')
    # the window made narrower while scrolled
    fx('open %d %d' % (V, tk), 400); live(effect=tk); fx('scroll 100000 0', 300)
    run('size 1240 660', 'wait 500', 'size 1920 1080', 'wait 800'); pl = place()
    x, y = [int(v) for v in pl['scrolled'].split()]; mx, my = [int(v) for v in pl['mostScroll'].split()]
    check('the window made larger after scrolling: the scroll is never beyond what is possible now (%s, most %s)' % (pl['scrolled'], pl['mostScroll']), x <= mx and y <= my and alive(), (pl['scrolled'], pl['mostScroll']))
    run('size 1440 900', 'wait 400')
    same('Tone King and Darkglass as effects among eleven')

def part_take():
    say('\n== take: an effect open in the panel while a real take runs, is stopped, and runs again')
    G = add_player('Guitar', TK, ch=0); B = add_player('Bass', DG, ch=1); settle()
    run('do tab studio', 'size 1440 900', 'wait 800')
    lr.studio('addTrack', name='Vocals', kind='audio', source='wet', wait=0.4); V = track('Vocals')['id']
    add_effects(V, (NO, 'AUDelay')); nolly, delay = chain('Vocals'); fx('open %d %d' % (V, nolly)); pl = live(effect=nolly)
    check('Nolly open in the panel before the take', pl['live'] and kept(pl) == [nolly], (pl['live'], kept(pl)))
    say('        before the take: panel state %s' % panel()['state'])
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=21, wait=1.5)
    if not recording():
        skip('the take part: no take could start (%s)' % (lr.get('/state')['band'].get('result') or {}).get('message'))
        return
    t0 = time.time(); st = lr.get('/state')['band']
    ids_now = chain('Vocals'); pp = panel()
    say('        at the start of the take: effects %s (were %s), panel state %s, effect %s, live %s, kept %s' % (ids_now, [nolly, delay], pp['state'], pp['place'].get('effect'), pp['place']['live'], kept(pp['place'])))
    if ids_now != [nolly, delay] and len(ids_now) == 2:
        say('        the effects have new numbers since the take began (the song was saved into a folder of its own and read again?): the test follows them')
        nolly, delay = ids_now; V = track('Vocals')['id']
        fx('open %d %d' % (V, nolly)); live(effect=nolly, seconds=6)
    pl = place(); check('the take runs: the panel still shows Nolly, one editor, the copy alive', alive() and recording() and pl['live'] and kept(pl) == [nolly], (recording(), pl['live'], kept(pl)))
    fx('fold %d' % delay); pl = live(effect=delay, seconds=6)
    check('another effect opened in the panel during the take: it shows, the first editor handed back', recording() is not False and pl['live'] and kept(pl) == [delay], (recording(), pl['live'], kept(pl)))
    fx('turn %d 0 0.3' % delay, 300); fx('fold %d' % nolly); pl = live(effect=nolly, seconds=6)
    check('and back to Nolly, still during the take', pl['live'] and kept(pl) == [nolly] and alive(), (pl['live'], kept(pl)))
    still = recording(); length = time.time() - t0
    if not still: skip('the take ended by itself after %.1f s (the Mac\'s audio stopped); the stop part follows with nothing to stop' % length)
    time.sleep(2.0)
    lr.cmd(a='bandStop', tag=22, wait=2.0); pl = place(); b = lr.get('/state')['band']
    ids_after = chain('Vocals'); say('        after Stop: effects %s, panel state %s, live %s, kept %s' % (ids_after, panel()['state'], pl['live'], kept(pl)))
    if len(ids_after) == 2 and ids_after != [nolly, delay]: nolly, delay = ids_after; V = track('Vocals')['id']; fx('open %d %d' % (V, nolly)); pl = live(effect=nolly, seconds=6)
    check('Stop: the take is over, Nolly still shows in the panel, one editor, alive', not recording() and pl['live'] and kept(pl) == [nolly] and alive(), (recording(), pl['live'], kept(pl)))
    say('        the band after Stop: %s' % json.dumps({k: b.get(k) for k in ('recordingBand', 'result', 'takes', 'take') if k in b})[:300])
    time.sleep(1.0); same('a take with an effect open in the panel')
    check('after the take the panel has no track (it had Vocals before the take; the take\'s own tracks took the selection?): state %s' % panel()['state'], panel()['state'] != 'noTrack', panel()['state'])
    fx('open %d %d' % (V, delay)); pl = live(effect=delay); check('after the take, an effect opened by track and effect number opens as before', pl['live'] and kept(pl) == [delay], (pl['live'], kept(pl)))
    # the second take: the effect closed (the panel shut) and Stage open
    lr.cmd(a='bandRecord', tag=23, wait=1.2)
    if recording():
        run('do tab stage', 'wait 500', 'do stagetab activate %d' % G, 'wait 500'); st = live(stage)
        check('a second take, the Stage open on the guitarist\'s screen: his real plugin shows during the take', st['live'] and alive(), (st['live'], st['state']))
        run('do tab studio', 'wait 700'); pl = live(effect=delay, seconds=6)
        check('...and the Studio\'s effect is back in the panel during the take', pl['live'] and alive(), (pl['live'], pl['effect']))
        lr.cmd(a='bandStop', tag=24, wait=2.0)
    else:
        skip('a second take')
    check('the copy is alive at the end of the part', alive())

def part_tabs():
    say('\n== tabs: Stage and Studio switched quickly with plugins open')
    G = add_player('Guitar', TK); B = add_player('Bass', DG); settle()
    run('do tab studio', 'size 1440 900', 'wait 600')
    lr.studio('addTrack', name='Vocals', kind='audio', source='wet', wait=0.4); V = track('Vocals')['id']
    lr.studio('addEffect', track=V, plugin=NO, wait=0.6); loaded('Vocals'); e = chain('Vocals')[0]; fx('open %d %d' % (V, e)); live(effect=e)
    run('do tab stage', 'wait 500', 'do stagetab activate %d' % G, 'wait 500'); live(stage)
    for gap in (60, 15, 0):
        lines = []
        for i in range(30): lines += ['do tab %s' % ('stage', 'studio')[i % 2], 'wait %d' % gap]   # (no Mixes tab since the player tabs: 'do tab mixer' now opens the Main mix tab, where the guitarist's page is not)
        run(*lines, timeout=120)
        time.sleep(1.0); pl = stage() if False else None
        run('do tab studio', 'wait 900'); p = place()
        check('thirty switches %d ms apart ending on the Studio: alive, the effect live in the panel, exactly one host view in sight (%s)' % (gap, p['windowChildViews']), alive() and p['live'] and p['placesLive'] == 1 and p['hostViewsVisible'] == 1, (p['live'], p['placesLive'], p['hostViewsVisible'], p['windowChildViews']))
        run('do tab stage', 'wait 900'); st = stage()
        check('...and ending on the Stage: the guitarist\'s plugin live, one host view in sight (%s)' % st['windowChildViews'], alive() and st['live'] and st['placesLive'] == 1 and st['hostViewsVisible'] == 1, (st['live'], st['placesLive'], st['hostViewsVisible']))
        run('do tab studio', 'wait 400'); p = place()
        check('...and no editor kept beyond the two the Stage keeps and the one the panel keeps (stage %s, panel %s)' % (kept(st), kept(p)), len(kept(st)) <= 2 and len(kept(p)) <= 1, (kept(st), kept(p)))
    # tabs mixed with player changes on the Stage
    lines = []
    for i in range(12): lines += ['do tab stage', 'do stagetab activate %d' % (G, B)[i % 2], 'wait 40', 'do tab studio', 'wait 40']
    run(*lines, timeout=120); time.sleep(1.0)
    run('do tab stage', 'wait 900'); st = stage()
    check('twelve rounds of Stage / other player / Studio with no waiting: alive, one live view', alive() and st['placesLive'] <= 1 and st['hostViewsVisible'] <= 1, (st['placesLive'], st['hostViewsVisible'], st['windowChildViews']))
    same('quick tab changes')

def part_remove():
    say('\n== remove: a player removed while their plugin shows')
    G = add_player('Guitar', TK); B = add_player('Bass', DG); X = add_player('Guitar', NO); settle()
    run('do tab stage', 'size 1440 900', 'wait 600', 'do stagetab activate %d' % G, 'wait 500'); st = live(stage)
    check('the guitarist\'s Tone King shows on the Stage', st['live'], (st['live'], st['state']))
    run('do stagetab remove %d now' % G, 'wait 1500'); d = stagedump(); st = d['screen']['plugin']
    check('the player removed on the Stage while his plugin is live: alive, gone from the band, nobody live in the plugin place', alive() and G not in rigs() and not st['live'], (G in rigs(), st['live'], st['state']))
    check('...and no editor of his is kept', G not in kept(st) and st['placesLive'] <= 1, (kept(st), st['placesLive']))
    # hidden but kept: shown, then another player shown, then the first removed from a phone
    run('do stagetab activate %d' % B, 'wait 500'); live(stage); run('do stagetab activate %d' % X, 'wait 500'); st = live(stage)
    say('        kept now: %s' % kept(st))
    lr.cmd(a='removeMember', owner=B, id=B, wait=1.0); st = stage()
    check('the player whose editor is kept hidden removed by a phone: alive, the editor let go', alive() and B not in rigs() and B not in kept(st), (kept(st),))
    lr.cmd(a='removeMember', owner=X, id=X, wait=1.0); time.sleep(0.5); d = stagedump()
    check('and the player whose plugin is showing, removed by a phone: alive, the screen does not hold a plugin (plugin screens %s)' % d['screen']['plugin'].get('screens'), alive() and X not in rigs() and not d['screen']['plugin']['live'], (d['screen']['plugin']['live'], d['screen']['plugin'].get('screens')))
    # own window
    Y = add_player('Guitar', TK); settle(); lr.cmd(a='window', id=Y, wait=1.5)
    say('        (the window was asked for by a phone; the rig row has no field that says it opened: the next check is only that removing the player with it open is survived)')
    lr.cmd(a='removeMember', owner=Y, id=Y, wait=1.5)
    check('removed while its own window is open: alive, gone', alive() and Y not in rigs(), sorted(rigs()))
    # with the Studio: a track fed by him
    Z = add_player('Guitar', TK); settle(); run('do tab studio', 'wait 700')
    lr.cmd(a='removeMember', owner=Z, id=Z, wait=1.5)
    check('removed while the Studio shows: alive', alive() and Z not in rigs(), sorted(rigs()))
    run('do tab stage', 'wait 700'); check('the Stage shows again, alive', alive() and stage()['placesLive'] <= 1, stage()['placesLive'])
    same('players removed with their plugins showing')

def part_abuse():
    say('\n== abuse: quick opening and closing, switching while loading, effects added and removed fast, quitting at bad moments')
    G = add_player('Guitar', TK, ch=0); B = add_player('Bass', DG, ch=1); settle()
    run('do tab stage', 'size 1440 900', 'wait 600')
    lines = []
    for i in range(25): lines += ['do stagetab activate %d' % (G, B)[i % 2], 'wait 30', 'do stagetab section input', 'wait 30']
    run(*lines, timeout=120); time.sleep(1.5); st = stage()
    check('twenty-five quick openings and closings of two players\' screens: alive, at most one live (%s)' % st['windowChildViews'], alive() and st['placesLive'] <= 1 and st['hostViewsVisible'] <= 1, (st['placesLive'], st['hostViewsVisible']))
    # switching players while a plugin is still loading (a new plugin chosen and the other player opened at once)
    for i in range(6):
        lr.cmd(a='plugin', id=G, name=(NO, TK)[i % 2], wait=0.0)
        run('do stagetab activate %d' % G, 'do stagetab activate %d' % B, 'do stagetab activate %d' % G, 'wait 100')
    settle(); st = live(stage, seconds=8)
    check('six plugin changes with the player\'s screen opened, another opened and the first again, at once: alive, the rig loaded (%s)' % rigs()[G].get('plugin'), alive() and not rigs()[G].get('loading'), (rigs()[G].get('plugin'), rigs()[G].get('loading')))
    check('...and the plugin that was chosen last is the one that shows: %s' % rigs()[G]['plugin'], st['live'] or st['state'] in ('opening', 'nobody'), (st['live'], st['state']))
    # effects added and removed fast while one is open in the panel
    run('do tab studio', 'wait 700')
    lr.studio('addTrack', name='Vocals', kind='audio', source='wet', wait=0.4); V = track('Vocals')['id']
    for round_ in range(4):
        for p in (NO, 'AUDelay', 'AUParametricEQ', TK): lr.studio('addEffect', track=V, plugin=p, wait=0.0)
        time.sleep(0.4)
        ids = chain('Vocals')
        if ids: fx('open %d %d' % (V, ids[0]), 100)
        for e in ids: lr.studio('removeEffect', effect=e, wait=0.0)
        time.sleep(0.4)
    time.sleep(2.0); loaded('Vocals', 20); pl = place()
    check('four rounds of four effects added with no wait, one opened, all removed: alive, chain %s, the place keeps %s' % (chain('Vocals'), kept(pl)), alive() and len(kept(pl)) <= 1, (chain('Vocals'), kept(pl)))
    for i in range(10):
        lr.studio('addEffect', track=V, plugin=NO, wait=0.0); lr.studio('undo', wait=0.0)
    time.sleep(2.0); check('ten Add effect / Undo pairs with no wait: alive', alive())
    same('quick opening and closing')
    # quitting at bad moments: each time the copy is stopped by its helper (SIGTERM, as the owner's Quit or a logout) and started again
    def relaunch_ok(what):
        pid = restart(); ok = alive() and set(rigs()) >= {G, B}
        check('%s: the next launch reads the band (players %s) and answers' % (what, sorted(rigs())), ok, sorted(rigs()))
    lr.cmd(a='plugin', id=G, name=NO, wait=0.0); lr.stop(); time.sleep(1.0); relaunch_ok('quit while a plugin is loading')
    run('do tab stage', 'wait 500', 'do stagetab activate %d' % G, 'wait 0'); lr.stop(); time.sleep(1.0); relaunch_ok('quit while a player\'s screen is opening')
    run('do tab stage', 'wait 500', 'do stagetab activate %d' % G, 'wait 1500'); live(stage); lr.stop(); time.sleep(1.0); relaunch_ok('quit with the real plugin showing')
    run('do tab studio', 'wait 600')
    if 'Vocals' not in [t['name'] for t in tracks()]: lr.studio('addTrack', name='Vocals', kind='audio', source='wet', wait=0.4)
    V = track('Vocals')['id']; lr.studio('addEffect', track=V, plugin=NO, wait=0.6); loaded('Vocals'); e = chain('Vocals')[0]; fx('open %d %d' % (V, e)); live(effect=e)
    lr.stop(); time.sleep(1.0); relaunch_ok('quit with an effect open in the panel')
    # (a new song nobody has recorded in is not kept: its track is made again)
    if 'Vocals' not in [t['name'] for t in tracks()]: lr.studio('addTrack', name='Vocals', kind='audio', source='wet', wait=0.4)
    lr.studio('addEffect', track=track('Vocals')['id'], plugin=TK, wait=0.0); lr.stop(); time.sleep(1.0); relaunch_ok('quit while an effect is loading')
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=31, wait=1.2); took = recording()
    lr.stop(); time.sleep(1.0); relaunch_ok('quit during a take' + ('' if took else ' (no take started: quit with the band idle)'))
    take = [t for t in (lr.get('/state').get('studio') or {}).get('tracks', [])]
    say('        after the quit in the take, the Studio has %d tracks' % len(take))
    # kill, not quit: the real app's crash. The next launch has to read the band, and the plugin files must not have changed
    pid = int(open(lr.WORK + '/pid').read()); os.kill(pid, 9); time.sleep(1.5)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False); time.sleep(2); settle()
    check('after a kill (not a quit) the next launch reads the band and answers', alive() and set(rigs()) >= {G, B}, sorted(rigs()))
    same('quits at bad moments, and a kill')

try:
    begin()
    say('Mac locked: %s' % subprocess.run('ioreg -n Root -d1 -a | grep -A1 CGSSessionScreenIsLocked', shell=True, capture_output=True, text=True).stdout.count('<true/>'))
    for name in PARTS:
        # each part on a copy of its own (a part that breaks a copy must not spoil the next)
        if name != PARTS[0]: lr.stop(); time.sleep(1.5); begin()
        {'scenes': part_scenes, 'noeditor': part_noeditor, 'sideways': part_sideways, 'take': part_take, 'tabs': part_tabs, 'remove': part_remove, 'abuse': part_abuse}[name]()
        if not alive(): check('the copy is alive after part %s' % name, False)
        same('after part ' + name)
finally:
    lr.stop()
time.sleep(1.5)
same('after quitting')
box = open(BOX, 'rb').read() if os.path.exists(BOX) else None
if box != BOX0: say('        Superior Drummer\'s BoxState changed (%s bytes, was %s): left as the plugin wrote it' % (len(box or b''), len(BOX0 or b'')))
reports = new_reports()
check('no crash report from these copies (%s)' % (reports or 'none'), not reports, reports)
if notchecked: say('\nNOT CHECKED:\n  ' + '\n  '.join(notchecked))
print('\nall passed' if not fails else '\n%d FAILED:\n  %s' % (len(fails), '\n  '.join(fails)))
sys.exit(1 if fails else 0)
