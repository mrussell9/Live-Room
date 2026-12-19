# The Studio's effects panel (Design/03-stage.md T10): a track's effects under the tracks, one of them open. A silent test
# copy with its own data folder (Tests/lr.py) and the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the
# real band's session is read); never the real app; nothing is played or recorded. The plugin's own view is a
# placeholder here (LIVEROOM_PLUGIN_PLACEHOLDER), which keeps the calls it was given. The effects are macOS's own.
#   python3 Tests/studio_effects_panel.py [picture folder]
import json, os, re, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/build-art/handoff/studio-effects'
DRIVE = lr.WORK + '/drive-effectspanel'
fails = []
TAKE = 'Recording. Press Stop to change effects.'
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)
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
def key(k): run('key ' + k, 'wait 400')
def shot(name): run('shot %s/%s.png' % (SHOTS, name))
def tracks(): return lr.get('/state')['studio']['tracks']
def track(name): return next(t for t in tracks() if t['name'] == name)
def chain(name): return [(e['id'], e['name']) for e in track(name)['effects']]
def buttons(p): return [b['text'] for b in p['buttons']]
def loaded(name):
    for _ in range(40):
        if all(e['loaded'] for e in track(name)['effects']): return
        time.sleep(0.5)
def row(name):
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('dump ' + f); d = json.load(open(f)); return d, next(r for r in d['rows'] if r['id'] == track(name)['id'])
def header(name):   # scrolled to, and a click on its header
    d, r = row(name); run('do scroll %d %d' % (d['scrollX'], r['y'] + d['scrollY']), 'wait 200'); d, r = row(name)
    run('mouse headers down 8 %d' % (r['y'] + 12), 'mouse headers up 8 %d' % (r['y'] + 12), 'wait 400')

os.makedirs(SHOTS, exist_ok=True)
lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml', apple_effects=True)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ['LIVEROOM_PLUGIN_PLACEHOLDER'] = '1'
lr.start(wait_for_kit=False); time.sleep(3)
try:
    run('do tab studio', 'size 1440 900', 'wait 800')
    for name in ('Lead vocals', 'Guitar', 'Bass', 'Keys', 'Strings', 'Backing vocals'): lr.studio('addTrack', name=name, kind='audio', source='wet', wait=0.3)
    lr.studio('addTrack', name='Notes', kind='midi', wait=0.4)
    V = track('Lead vocals')['id']
    for p in ('AUParametricEQ', 'AUPeakLimiter', 'AUDelay'): lr.studio('addEffect', track=V, plugin=p, wait=0.5)
    loaded('Lead vocals'); ids = [i for i, _ in chain('Lead vocals')]
    last = 'Backing vocals'; lr.studio('addEffect', track=track(last)['id'], plugin='AUMatrixReverb', wait=0.5); loaded(last)

    print('== opening')
    p = panel(); check('it is offered where a plugin can be shown, and closed at first', p['available'] and not p['open'])
    fx('open %d %d' % (V, ids[1])); p = panel()
    check('a click on an effect opens the panel with it', p['open'] and p['effect'] == ids[1] and p['state'] == 'plugin', (p['open'], p['effect'], p['state']))
    check('...the others are cards in the chain, in the order the sound passes (Revision S1)', [f['id'] for f in p['folds']] == [ids[0], ids[2]] and p['folds'][0]['rect']['x'] < p['titleRect']['x'] < p['folds'][1]['rect']['x'], (p['folds'], p['titleRect']))
    check('...the chain stands above the effect\'s window', all(f['rect']['y'] + f['rect']['h'] <= p['bar']['y'] for f in p['folds']) and p['bar']['y'] + p['bar']['h'] <= p['body']['y'], (p['bar'], p['body']))
    check('...its plugin has the place', p['placeShown'] and p['place']['effect'] == 'effect %d' % ids[1] and p['place']['live'], p['place'])
    check('...the header has Bigger and Own window; no Close (the zone\'s bar has it, 06 section 1)', buttons(p)[:2] == ['Bigger', 'Own window'] and 'Close' not in buttons(p), buttons(p))
    check('...and its track is marked', p['marked'] == V)
    shot('01-open')
    fx('fold %d' % ids[0]); p = panel(); check('a click on a folded one opens it instead', p['effect'] == ids[0] and [f['id'] for f in p['folds']] == ids[1:], p['folds'])
    calls = p['place']['calls'].split('; '); check('...the place was told once', calls[-1] == 'effect %d' % ids[0] or 'rest' in calls[-1], calls[-4:])

    fx('take on'); p = panel(); add = next(b for b in p['buttons'] if b['text'] == 'Add effect')
    check('during a take: Add effect is grey, and the header says why', not add['enabled'] and p['recording'] == TAKE, (add, p['recording'])); shot('14-in-a-take')
    fx('take off'); check('...and not after it', panel()['recording'] == '')

    print('== height')
    fx('place wants 800 360'); p = panel(); check('as high as the plugin needs (its 136 px header: the chain, 88, and the bar under it, 48 (EffectsPanel::header, Revision S1 step 4; it was 32); no grip: the zone\'s divider is the one to drag)', p['bounds']['h'] == 360 + 136, p['bounds'])
    fx('place wants 800 900'); p = panel(); check('...up to 56 % of the window', p['bounds']['h'] == int(p['windowHeight'] * 56 / 100), (p['bounds'], p['windowHeight']))
    shot('02-high')
    fx('press Bigger'); p = panel(); check('Bigger: the ruler and the track keep their room', p['bigger'] and p['viewHeight'] >= min(p['rowHeight'], 160) and p['rowTop'] >= 0 and 'Smaller' in buttons(p), (p['viewHeight'], p['rowHeight'], p['rowTop']))
    shot('03-bigger'); fx('press Smaller'); fx('height 300'); check('dragged to a height, it stays', panel()['bounds']['h'] == 300)
    fx('height 10'); check('...never too low to use (EffectsPanel::smallest, 280; it was 200)', panel()['bounds']['h'] == 280, panel()['bounds']); fx('height 0')

    print('== following the track')
    header(last); p = panel()
    check('another track clicked: its effects', p['track'] == track(last)['id'] and p['title'] == 'MatrixReverb', (p['track'], p['title']))
    check('...and it stands in sight above the panel', p['rowTop'] >= 0 and p['rowTop'] + min(p['rowHeight'], p['viewHeight']) <= p['viewHeight'], (p['rowTop'], p['rowHeight'], p['viewHeight']))
    shot('04-another-track')
    header('Guitar'); p = panel(); check('a track without effects says so, and offers one', p['state'] == 'none' and p['heading'] == 'No effects on Guitar.' and 'Add effect' in buttons(p), (p['heading'], buttons(p)))
    check('...no plugin is left in the window', not p['placeShown'] and not p['place']['effect'], p['place']); shot('05-none')
    fx('take on'); p = panel(); add = next(b for b in p['buttons'] if b['text'] == 'Add effect')
    check('...during a take Add effect is grey, and why is said over it', not add['enabled'] and p['sentence'] == TAKE, (add, p['sentence'])); shot('13-none-in-a-take'); fx('take off')
    header('Notes'); p = panel(); check('a MIDI track without a player says why it is silent', p['state'] == 'midi' and p['heading'] == 'Notes is silent.', p['heading'])
    header('Lead vocals'); check('back: the one that was open', panel()['effect'] == ids[0], panel()['effect'])

    print('== on and off, own window, removing')
    fx('light %d' % ids[1]); p = panel(); check('a folded one\'s light turns it off, and it stays folded', next(f for f in p['folds'] if f['id'] == ids[1])['off'] and p['effect'] == ids[0])
    fx('light %d' % ids[1])
    high = panel()['bounds']['h']; fx('press Own window', 900); p = panel(); check('Own window: the panel gave its view up and says where it is', p['state'] == 'ownWindow' and not p['place']['effect'] and buttons(p)[-2:] == ['Bring it to the front', 'Show it here'], (p['state'], buttons(p)))
    check('...at the height it had', p['bounds']['h'] == high, (p['bounds']['h'], high))
    shot('06-own-window'); fx('press Show it here', 700); p = panel(); check('...and back', p['state'] == 'plugin' and p['place']['effect'] == 'effect %d' % ids[0], p['state'])
    lr.studio('removeEffect', effect=ids[0], wait=0.7); p = panel()
    check('the open one removed: its view is given up first, the next one opens', p['effect'] == ids[1] and p['place']['effect'] == 'effect %d' % ids[1] and 'no effect' in p['place']['calls'], (p['effect'], p['place']['calls'][-120:]))
    lr.studio('undo', wait=0.8); loaded('Lead vocals'); check('undo: it is back in the chain', len(panel()['folds']) == 2)

    print('== a plugin larger than its place')
    fx('open %d %d' % (V, ids[1])); fx('place wants 900 380'); p = panel(); check('one that can be made to fit: no bars', p['bars'].strip() == '', p['bars'])
    fx('place wants 900 900 fixed'); p = panel(); check('one that cannot, too high: a bar down the side', p['bars'].strip() == 'down', p['bars'])
    fx('scroll 0 120'); check('...the bar moves the plugin', panel()['place']['scrolled'] == '0 120', panel()['place']['scrolled'])
    fx('scroll 0 5000'); far = int(panel()['place']['scrolled'].split()[1]); check('...no further than its end', 120 < far < 900, far); shot('12-larger-than-the-place')
    fx('place wants 3000 900 fixed'); check('...too wide as well: both bars', panel()['bars'].split() == ['down', 'across'], panel()['bars'])
    fx('place wants 900 380'); p = panel(); check('...and none again when it fits', p['bars'].strip() == '' and p['place']['scrolled'] == '0 0', (p['bars'], p['place']['scrolled']))

    print('== what is changed in the panel is kept with the song')
    fx('open %d %d' % (V, ids[1])); before = panel()['control']; new = 0.25 if before > 0.5 else 0.75
    fx('turn %d 0 %s' % (ids[1], new), 3600)   # (it is read every three seconds while it shows)
    run('do newsong Another', 'wait 900'); check('another song: no plugin of the one before is left', not panel()['place']['effect'] and not panel()['open'], panel()['place'])
    home = os.path.join(lr.WORK, 'data', 'Projects')   # (the song had no folder before it was left: it is given one then)
    song = max((f for f in os.listdir(home) if f != 'Another'), key=lambda f: os.path.getmtime(os.path.join(home, f, 'project.xml')))
    run('do switchsong %s' % song, 'wait 1500'); loaded('Lead vocals')
    V = track('Lead vocals')['id']; ids = [e['id'] for e in track('Lead vocals')['effects']]; fx('open %d %d' % (V, ids[1])); p = panel()
    check('the song opened again: the change made in the panel is there', abs(p['control'] - new) < 0.02 and abs(before - new) > 0.1, (before, new, p['control']))

    print('== an effect that cannot be loaded')
    run('do newsong Third', 'wait 900'); f = os.path.join(home, song, 'project.xml'); text = open(f, encoding='utf-8').read()
    broken = re.sub(r'<FX [^>]*AUDelay[^>]*>', lambda m: re.sub(r' plugin="[^"]*"', ' plugin="AudioUnit-Gone-0-0"', m.group(0)), text); assert broken != text
    open(f, 'w', encoding='utf-8').write(broken); run('do switchsong %s' % song, 'wait 1500')
    V = track('Lead vocals')['id']; ids = [e['id'] for e in track('Lead vocals')['effects']]; fx('open %d %d' % (V, ids[2])); p = panel()
    check('it says so, and offers to load it again before removing it', p['state'] == 'failed' and buttons(p)[-2:] == ['Load it again', 'Remove it'], (p['state'], buttons(p))); shot('15-failed')
    fx('press Load it again', 900); check('...tried again: still in the chain, and still said', panel()['state'] == 'failed' and len(track('Lead vocals')['effects']) == 3)
    run('do newsong Fourth', 'wait 900'); open(f, 'w', encoding='utf-8').write(text); run('do switchsong %s' % song, 'wait 1500'); loaded('Lead vocals')
    V = track('Lead vocals')['id']; ids = [e['id'] for e in track('Lead vocals')['effects']]; fx('open %d %d' % (V, ids[1]))

    print('== one place for three')
    key('x'); check('the mixer takes its place', not panel()['open']); shot('07-mixer')
    key('d'); p = panel(); check('D opens it again, on the same track', p['open'] and p['track'] == V)
    key('escape'); key('escape'); p = panel(); check('Escape closes it, and no plugin is left', not p['open'] and not p['place']['effect'], (p['open'], p['place']['effect']))
    key('d'); run('do settings', 'wait 500'); check('a sheet over the Studio: the plugin is covered', panel()['place']['covers'] == 'sheet', panel()['place']['covers'])
    run('do close', 'wait 500'); check('...and uncovered after it', panel()['place']['covers'] == '' and panel()['place']['live'])
    run('do tab stage', 'wait 600'); check('another tab: the plugin is not at rest in the window', not panel()['place']['atRest']); run('do tab studio', 'wait 600'); check('...back: it is', panel()['place']['live'])

    print('== a drummer\'s MIDI track')
    # the made-up band's drummer, given a MIDI track of their own (never the real band's)
    drummer = next((m for m in lr.get('/state')['members'] for r in m.get('rig', []) if r.get('type') == 'Drums'), None)
    midi = None
    if drummer:
        lr.studio('addTrack', name='Drums', kind='midi', member=drummer['id'], wait=0.5); midi = track('Drums')
        for _ in range(60):
            if all(not r.get('loading') for m in lr.get('/state')['members'] for r in m['rig']): break
            time.sleep(0.5)
        header(midi['name'])
    p = panel()
    if midi is None:
        print('   (skipped: the made-up band has no drummer)')
    elif p['heading'] != 'Superior Drummer 3 needs more room.':
        print('   (skipped: the made-up drummer plays no Superior Drummer in this copy; the panel says %r, buttons %s)' % (p['heading'], buttons(p)))
    else:
        check('Superior Drummer: it needs more room', 'Open it on the Stage' in buttons(p), buttons(p)); shot('08-drums')
        fx('press Open it on the Stage', 1200); s = DRIVE + '/st.json'; run('do stagetab dump ' + s); d = json.load(open(s))
        # (the player tabs, docs/stage-tabs-plan.md c1: the drummer's tab, its Plugins page, the plugin in its place)
        check('...it opens on the Stage: the drummer\'s tab, Plugins', d['section'] == 'plugins' and d['tab'] == drummer['id'] and d['screen']['state'] == 'plugin', (d['tab'], d['section'], d['instrument'], d['screen']['state'])); shot('09-on-the-stage')
        run('do tab studio', 'wait 900'); p = panel(); check('...and the Studio tab comes back to the panel', p['open'] and p['place']['atRest'], (p['open'], p['place'])); shot('10-back-in-the-studio')

    print('== small window')
    header('Lead vocals'); run('size 1100 700', 'wait 700'); p = panel()
    check('the smallest window: the track still in sight', p['viewHeight'] >= min(p['rowHeight'], 160) and p['rowTop'] >= 0, (p['viewHeight'], p['rowHeight'], p['rowTop']))
    cards = [p['titleRect']] + [f['rect'] for f in p['folds']] + [v for v in p['cards'].values() if v['w'] > 0 and v is not p['cards']['switch']]
    right = max(c['x'] + c['w'] for c in cards)
    check('...and the chain fits the width', right <= p['bounds']['w'], (right, p['bounds']['w'])); shot('11-small')
finally:
    lr.stop()
print('%d failed' % len(fails)); sys.exit(1 if fails else 0)
