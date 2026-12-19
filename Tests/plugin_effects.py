# A track's effect inside the Studio's effects panel: the plugin's real view in the second plugin place
# (Source/PluginScreen.h, Source/PluginEditors.h takeForStudio; docs/architecture.md section 6). What is checked:
#   1. a VST3 effect (a Neural DSP amp used as a track effect) and an Audio Unit (macOS's own) each show in the panel;
#      the place keeps one editor, the one it shows
#   2. the Stage's place and the Studio's are never live together: tab to tab both ways, one host view in sight
#   3. the editor is gone before its plugin: the open effect removed, undone, an added effect taken back, the song
#      closed and another opened and the first opened again, each while its editor is live
#   4. the effect's own window: the panel's goes first, by the panel's button and by the Studio's command
#   5. a plugin larger than the panel is scrolled, not cut off for good
#   6. what is changed in the panel is kept with the song
# and that the plugins' own settings files (Tests/plugin_files.py has the long version) are as they were.
#   python3 Tests/plugin_effects.py
# A silent test copy with its own data folder; never the real app, no input, nothing heard, nothing recorded.
import glob, json, os, plistlib, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-plugineffects'
SHOTS = lr.REPO + '/build-art/handoff/plugin-screen-native'
HOME = os.path.expanduser('~')
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
TK, NO, DG = 'Tone King Imperial MKII X', 'Archetype Nolly X', 'Darkglass Ultimate'
fails = []
# what stands above the plugin's place in the Effects panel: the chain (88 px) and the bar under it (48), EffectsPanel::header, and 10 more that
# measured (place 358 of a 504 px panel at 900 high). It was 60 before the Studio restyle (Revision S1 step 4, 2026-12-18).
PANEL_ABOVE_PLACE = 146

def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()
def locked():
    out = subprocess.run('ioreg -n Root -d1 -a | grep -A1 CGSSessionScreenIsLocked', shell=True, capture_output=True, text=True).stdout
    return '<true/>' in out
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
def panel():
    f = DRIVE + '/fx.json'
    if os.path.exists(f): os.remove(f)
    run('do effects dump ' + f); return json.load(open(f))
def place(): return panel()['place']
def stage():
    f = DRIVE + '/st.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))['screen']['plugin']
def live(read=place, wanted=True, seconds=10.0, effect=None):
    end = time.time() + seconds
    while True:
        p = read()
        if (bool(p.get('live')) == wanted and (effect is None or p.get('effect') == 'effect %d' % effect)) or time.time() > end: return p
        time.sleep(0.2)
def tracks(): return lr.get('/state')['studio']['tracks']
def track(name): return next(t for t in tracks() if t['name'] == name)
def chain(name): return [e['id'] for e in track(name)['effects']]
def loaded(name):
    for _ in range(120):
        e = track(name)['effects']
        if e and all(x['loaded'] for x in e): return True
        time.sleep(0.5)
    return False
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def settle(n=240):
    for _ in range(n):
        time.sleep(0.5)
        try:
            if all(not r.get('loading') for r in rigs().values()): return
        except Exception: pass
def alive(): return lr.get('/state') is not None
def kept(p): return [k['member'] for k in p['kept'] if k['alive']]

# the plugins' own files, which every program on this Mac shares (BoxState is Superior Drummer's to write: not here)
FILES = [f for f in sorted(glob.glob(HOME + '/Library/Application Support/Neural DSP/*/*.settings'))
         + [HOME + '/Library/Preferences/com.toontrack.superior3.plist', HOME + '/Library/Preferences/com.toontrack.common.plist',
            HOME + '/Library/Application Support/Toontrack/Superior3/DefaultProject'] if os.path.exists(f)]
def meaning(f, data):
    if f.endswith('.plist'):
        try: return plistlib.loads(data)
        except Exception: return data
    return data
def read(): return {f: meaning(f, open(f, 'rb').read()) for f in FILES}
START = read()
def same(what):
    now = read(); d = [f.replace(HOME + '/Library/', '') for f in FILES if now[f] != START[f]]
    check(what + ': the %d files are as they were' % len(FILES), not d, d)

f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
lr.fixture_band(f, real_plugins=True)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ.pop('LIVEROOM_PLUGIN_PLACEHOLDER', None)
lr.start(wait_for_kit=False); time.sleep(2); settle()
try:
    say('Mac locked: %s' % locked())
    ids = []
    for kind, plugin in (('Guitar', TK), ('Bass', DG)):
        had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
        for _ in range(40):
            new = [i for i in rigs() if i not in had]
            if new: break
            time.sleep(0.25)
        lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); lr.cmd(a='input', id=new[0], ch=-1, wait=0.2); ids.append(new[0])
    settle(); G, B = ids
    run('do tab studio', 'size 1440 900', 'wait 800')
    lr.studio('addTrack', name='Vocals', kind='audio', source='wet', wait=0.4); V = track('Vocals')['id']
    for p in (NO, 'AUDelay', 'AUParametricEQ'): lr.studio('addEffect', track=V, plugin=p, wait=0.6)
    check('a track with three effects: a Neural DSP VST3 (Nolly), and two Audio Units', loaded('Vocals') and len(chain('Vocals')) == 3, track('Vocals')['effects'])
    nolly, delay, eq = chain('Vocals')
    same('the effects loaded, no view made')

    say('\n== 1. a VST3 and an Audio Unit in the panel')
    p = panel(); check('the Studio offers the panel (canShowEffects)', p['available'], p['available'])
    fx('open %d %d' % (V, nolly)); pl = live(effect=nolly); p = panel()
    check('Nolly, a VST3, opened as a track effect: its real view is in the panel', p['state'] == 'plugin' and pl['live'] and pl['state'] == 'ready' and pl['effects'] and pl['effect'] == 'effect %d' % nolly and pl['hostShowing'], (p['state'], {k: pl[k] for k in ('live', 'state', 'effect', 'hostShowing', 'wanted', 'bounds')}))
    check('...one editor made and kept, inside the panel\'s place', kept(pl) == [nolly] and pl['made'] == 1 and pl['bounds']['w'] > 100 and pl['bounds']['h'] > 100 and pl['bounds']['w'] <= pl['area']['w'] and pl['bounds']['h'] <= pl['area']['h'], (kept(pl), pl['made'], pl['bounds'], pl['area']))
    say('        Nolly in the panel: its own window would be %s, it stands at %s in %s; whole %s' % (pl['wanted'], pl['bounds'], pl['area'], pl['wholeFits']))
    check('...the panel is as high as the plugin would like, up to 56 %% of the window (the place %d high, the window %d)' % (pl['area']['h'], p['windowHeight']), pl['area']['h'] >= min(int(pl['wanted'].split('x')[1]), int(p['windowHeight'] * 56 / 100) - PANEL_ABOVE_PLACE), (pl['area'], pl['wanted'], p['windowHeight']))
    time.sleep(0.8); same('Nolly showing as an effect')
    os.makedirs(SHOTS, exist_ok=True); fx('place windowshot %s/effect-nolly.png' % SHOTS, 600)
    fx('fold %d' % delay); pl = live(effect=delay)
    check('AUDelay, an Audio Unit, opened instead: its view is in the panel', pl['live'] and pl['state'] == 'ready' and pl['effect'] == 'effect %d' % delay, {k: pl[k] for k in ('live', 'state', 'effect', 'wanted', 'bounds')})
    check('...and Nolly\'s editor was handed back first: the place keeps the one it shows', kept(pl) == [delay] and pl['made'] == 2 and pl['letGo'] == 0, (kept(pl), pl['made'], pl['letGo']))
    say('        AUDelay in the panel: asked for %s, stands at %s' % (pl['wanted'], pl['bounds']))
    same('Nolly\'s editor handed back, an Audio Unit showing')
    fx('fold %d' % nolly); pl = live(effect=nolly); check('back to Nolly: made again, shown', pl['live'] and kept(pl) == [nolly] and pl['made'] == 3, (pl['live'], kept(pl), pl['made']))

    say('\n== 2. never two plugin views in the window')
    check('with the effect live: one place live, one host view in sight (%s)' % pl['windowChildViews'], pl['placesLive'] == 1 and pl['hostViewsVisible'] == 1 and pl['isLiveOne'] and pl['windowChildViews'].endswith(' 1 not hidden'), (pl['placesLive'], pl['hostViewsVisible'], pl['windowChildViews']))
    for turn in (1, 2):
        run('do tab stage', 'wait 600'); run('do stagetab activate %d' % G, 'wait 300'); st = live(stage); pl = place()
        check('to the Stage (%d), the guitarist\'s Tone King opened: the Stage\'s place is live and the Studio\'s is not; one host view in sight (%s)' % (turn, st['windowChildViews']),
              st['live'] and not pl['live'] and st['placesLive'] == 1 and st['hostViewsVisible'] == 1 and st['isLiveOne'] and st['windowChildViews'].endswith(' 1 not hidden') and not st['effects'], (st['live'], pl['live'], st['placesLive'], st['hostViewsVisible'], st['windowChildViews']))
        check('...the effect\'s editor is still kept, hidden, in its own place', kept(pl) == [nolly] and not pl['hostShowing'], (kept(pl), pl['hostShowing']))
        run('do tab studio', 'wait 600'); pl = live(effect=nolly)   # (the Stage's place is not asked here: asking it shows the Stage tab)
        check('back to the Studio (%d): the effect is live again and is the only place live, so the Stage\'s is not; one host view in sight (%s)' % (turn, pl['windowChildViews']),
              pl['live'] and pl['placesLive'] == 1 and pl['hostViewsVisible'] == 1 and pl['isLiveOne'] and pl['windowChildViews'].endswith(' 1 not hidden'), (pl['live'], pl['placesLive'], pl['hostViewsVisible'], pl['windowChildViews']))
    run('do tab mixer', 'wait 600'); pl = place()
    check('a tab with neither: nothing live, no host view in sight (%s)' % pl['windowChildViews'], not pl['live'] and pl['placesLive'] == 0 and pl['hostViewsVisible'] == 0 and pl['windowChildViews'].endswith(' 0 not hidden'), (pl['placesLive'], pl['hostViewsVisible'], pl['windowChildViews']))
    run('do tab studio', 'wait 600'); live(effect=nolly)
    # The rule in the code, not in which tab shows: on the Stage with the player's plugin live, the Studio's place is
    # put in the window by force (a test word; its tab is hidden, so it would never ask). The Stage's must leave first.
    run('do tab stage', 'wait 600'); run('do stagetab activate %d' % G, 'wait 300'); st = live(stage); pl = place()
    fx('place golive', 700); st2 = live(stage); pl2 = place()
    check('the Studio\'s place forced into the window while the Stage\'s is live: it went live (%d times live, then %d) and the Stage\'s was made to leave first (%d times, then %d)' % (pl['timesLive'], pl2['timesLive'], st['madeToLeave'], st2['madeToLeave']),
          st['live'] and pl2['timesLive'] == pl['timesLive'] + 1 and st2['madeToLeave'] == st['madeToLeave'] + 1, (st['live'], pl['timesLive'], pl2['timesLive'], st['madeToLeave'], st2['madeToLeave']))
    check('...and when the forced one has left again (its tab is hidden), the Stage\'s comes back by itself: one live, one host view in sight (%s)' % st2['windowChildViews'],
          st2['live'] and not pl2['live'] and st2['placesLive'] == 1 and st2['hostViewsVisible'] == 1 and not st2['yielded'] and st2['windowChildViews'].endswith(' 1 not hidden'), (st2['live'], pl2['live'], st2['placesLive'], st2['hostViewsVisible'], st2['yielded']))
    run('do tab studio', 'wait 600'); live(effect=nolly)
    same('tab to tab with an effect and a player\'s plugin kept')

    say('\n== 3. the editor is gone before its plugin')
    made = place()['made']
    lr.studio('removeEffect', effect=nolly, wait=1.0); p = panel(); pl = live(effect=delay)
    check('the open effect removed while its view is live: the copy is alive, the next one is shown', alive() and p['effect'] == delay and pl['live'] and kept(pl) == [delay], (p['effect'], pl['live'], kept(pl)))
    lr.studio('undo', wait=1.0)
    for _ in range(40):   # (a busy Mac: the undo is waited for, then the plugin's loading)
        if len(chain('Vocals')) == 3: break
        time.sleep(0.25)
    loaded('Vocals'); now = chain('Vocals')
    check('undo: it is back in the chain, loaded', len(now) == 3 and alive(), now)
    nolly = [i for i in now if i not in (delay, eq)][0] if len(now) == 3 else nolly
    fx('open %d %d' % (V, nolly)); pl = live(effect=nolly); check('...and opens in the panel again', pl['live'] and kept(pl) == [nolly], (pl['live'], kept(pl)))
    lr.studio('addEffect', track=V, plugin=TK, wait=0.8); loaded('Vocals'); tone = [i for i in chain('Vocals') if i not in (nolly, delay, eq)]
    check('a fourth effect added (Tone King)', len(tone) == 1, chain('Vocals'))
    if tone:
        fx('open %d %d' % (V, tone[0])); pl = live(effect=tone[0]); check('...and opened: live', pl['live'] and kept(pl) == tone, (pl['live'], kept(pl)))
        lr.studio('undo', wait=1.0)
        for _ in range(40):
            if tone[0] not in chain('Vocals'): break
            time.sleep(0.25)
        pl = place(); p = panel()
        check('Add effect taken back while its view is live: the copy is alive, its editor is not kept, the effect is gone', alive() and tone[0] not in kept(pl) and tone[0] not in chain('Vocals') and pl.get('effect') != 'effect %d' % tone[0], (kept(pl), chain('Vocals'), pl.get('effect')))
    same('an effect removed, undone, added and taken back')
    fx('open %d %d' % (V, nolly)); pl = live(effect=nolly)
    run('do newsong Another', 'wait 1200'); pl = place()
    check('the song closed and another opened while the effect\'s view is live: the copy is alive, no editor of the song before is kept', alive() and kept(pl) == [] and not pl['live'] and not pl['effect'], (kept(pl), pl['live'], pl['effect']))
    home = os.path.join(lr.WORK, 'data', 'Projects')
    song = max((f for f in os.listdir(home) if f != 'Another'), key=lambda f: os.path.getmtime(os.path.join(home, f, 'project.xml')))
    run('do switchsong %s' % song, 'wait 1500'); loaded('Vocals'); V = track('Vocals')['id']; nolly, delay, eq = chain('Vocals')[:3]
    fx('open %d %d' % (V, nolly)); pl = live(effect=nolly)
    check('the first song opened again: its effect shows in the panel', pl['live'] and kept(pl) == [nolly] and pl['placesLive'] == 1, (pl['live'], kept(pl)))
    same('a song closed and opened with an effect showing')

    say('\n== 4. its own window')
    fx('press Own window', 1200); p = panel(); pl = place()
    check('Own window from the panel: the panel\'s editor went first, the place shows nobody', p['state'] == 'ownWindow' and kept(pl) == [] and not pl['live'] and not pl['effect'] and alive(), (p['state'], kept(pl), pl['live'], pl['effect']))
    time.sleep(0.8); same('Nolly in its own window as an effect')
    fx('press Show it here', 1000); pl = live(effect=nolly); check('Show it here: back in the panel', pl['live'] and kept(pl) == [nolly], (panel()['state'], pl['live']))
    time.sleep(0.5); same('...and back in the panel')
    lr.studio('openEffect', effect=nolly, wait=1.5); p = panel(); pl = place()
    check('the own window asked for by the Studio\'s own command while the view is in the panel: the panel\'s editor went first (PluginEditors::releaseEffect), the panel says where it is', alive() and p['state'] == 'ownWindow' and kept(pl) == [] and not pl['live'], (p['state'], kept(pl), pl['live']))
    time.sleep(0.8); same('...by that road too')
    fx('press Show it here', 1000); pl = live(effect=nolly); check('...and back', pl['live'] and kept(pl) == [nolly], (panel()['state'], pl['live']))

    say('\n== 5. larger than the panel')
    fx('height 200', 800); pl = live(effect=nolly); h = next(k['at']['h'] for k in pl['kept'] if k['member'] == nolly)
    say('        the panel at its lowest: the place is %s, Nolly is %d high there (its own window would be %s), whole %s' % (pl['area'], h, pl['wanted'], pl['wholeFits']))
    if not pl['wholeFits']:
        check('...how far it can be scrolled is said for the bars: its height less the place\'s (%s)' % pl['mostScroll'], pl['mostScroll'] == '0 %d' % (h - pl['area']['h']), (pl['mostScroll'], h, pl['area']))
        fx('place scroll 0 10000', 300); pl = place(); sx, sy = [int(x) for x in pl['scrolled'].split()]
        check('a plugin taller than its place is scrolled to its bottom edge and no further (%s of %d less %d)' % (pl['scrolled'], h, pl['area']['h']), sy == h - pl['area']['h'] and sx == 0 and pl['live'], (pl['scrolled'], h, pl['area']))
        fx('place scroll 0 0', 300); check('...and back to its top', place()['scrolled'] == '0 0', place()['scrolled'])
        # the panel's own bar (the ux-designer's, 92e5a44): beside the plugin's view, never over it, and it moves the plugin
        p = panel(); pl = p['place']; inWindow = pl['inWindow']
        check('the panel shows its bar at the right, beside the place (the place %d wide in a body of %d)' % (pl['area']['w'], p['body']['w']), 'down' in p['bars'] and pl['area']['w'] < p['body']['w'] and pl['live'], (p['bars'], pl['area'], p['body']))
        fx('scroll 0 120', 400); pl = place()
        check('the bar moved to 120 moves the plugin by 120', pl['scrolled'] == '0 120' and pl['live'], pl['scrolled'])
        os.makedirs(SHOTS, exist_ok=True); fx('place windowshot %s/effect-scrolled.png' % SHOTS, 600)
        say('        picture: %s/effect-scrolled.png (the place in the window: %s)' % (SHOTS, inWindow))
        fx('scroll 0 0', 300)
    else:
        say('        NOT CHECKED: scrolling. Nolly answered the panel\'s lowest height with a size that fits (it can be resized)')
    fx('height 0', 800); pl = live(effect=nolly); time.sleep(0.5)
    check('at the panel\'s usual height all of it is in sight: nothing to scroll', place()['mostScroll'] == '0 0' and place()['wholeFits'], (place()['mostScroll'], place()['wholeFits']))
    same('the panel made low and high again')

    say('\n== 6. what is changed in the panel is kept with the song')
    fx('fold %d' % delay); live(effect=delay); before = panel()['control']; new = 0.25 if before > 0.5 else 0.75
    fx('turn %d 0 %s' % (delay, new), 3600)   # (read every three seconds while it shows)
    run('do newsong Third', 'wait 1200')
    run('do switchsong %s' % song, 'wait 1500'); loaded('Vocals'); V = track('Vocals')['id']; nolly, delay, eq = chain('Vocals')[:3]
    fx('open %d %d' % (V, delay)); pl = live(effect=delay); p = panel()
    check('an effect changed while it stood in the panel, another song, back: the change is there', abs(p['control'] - new) < 0.02 and abs(before - new) > 0.1 and pl['live'], (before, new, p['control']))

    say('\n== at the end')
    fx('fold %d' % nolly); live(effect=nolly); time.sleep(0.5)
    check('the copy is alive, one place live', alive() and place()['placesLive'] == 1)
finally:
    lr.stop()
time.sleep(1.5)
same('after quitting with Nolly showing as an effect')
print('\nall passed' if not fails else '\n%d FAILED:\n  %s' % (len(fails), '\n  '.join(fails)))
sys.exit(1 if fails else 0)
