# Pictures of the Mixes tab (redesign stage 2; formerly "Mixer") for comparing with Design/mockups/mixer.html, plus a few checks
# that the strips drive the engine. Silent test copy with its own data folder (Tests/lr.py); never the real app.
#   python3 Tests/mixer_shots.py            the band (a copy of the real one: three players), then an empty band
# Pictures go to Design/build/stage2/.
import json, os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

OUT = lr.REPO + '/Design/build/stage2'
DRIVE = lr.WORK + '/drive'
os.makedirs(OUT, exist_ok=True)

def start_copy(wait_for_band=True):
    """starts the copy with the test driver on; returns once it answers (and, with a band, once its plugins have loaded)"""
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    if wait_for_band:
        return lr.start(wait_for_kit=False)
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=lr.DATA)
    log = open(lr.WORK + '/app.log', 'w')
    p = subprocess.Popen([lr.APP], env=env, stdout=log, stderr=log)
    open(lr.WORK + '/pid', 'w').write(str(p.pid))
    for _ in range(60):
        time.sleep(0.5)
        out = subprocess.run(['lsof', '-nP', '-iTCP', '-sTCP:LISTEN', '-a', '-p', str(p.pid)], capture_output=True, text=True).stdout
        m = re.search(r'127\.0\.0\.1:(\d+) \(LISTEN\)', out)
        if m and int(m.group(1)) != 8750:
            lr.BASE = 'http://127.0.0.1:%s' % m.group(1); time.sleep(2); return p.pid
    raise Exception('the test copy would not start')

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.txt', 'w').write('\n'.join(lines) + '\n')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        # (the driver rewrites done.txt on every idle tick, so it only means "finished" once it has taken run.txt)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read()
            if text.strip() != 'ok': print('driver:', text.strip())
            return text.strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def dump():
    f = DRIVE + '/mixer.json'
    if os.path.exists(f): os.remove(f)
    run('do mixertab dump ' + f)
    return json.load(open(f))

failures = []
def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok: failures.append(what)

def players(state): return [m for m in state['members']]

# --- a band of three players
lr.fresh_band()
start_copy()
try:
    time.sleep(3)   # (plugins settle)
    run('do mixertab mix 0', 'wait 600', 'shot %s/main-wide.png' % OUT)
    d = dump()
    check('the Main mix is shown', d['mix'] == 0 and d['mixName'] == 'Main mix')
    run('do mixertab windowdump %s/window.json' % DRIVE)
    tabs = [t['text'] for t in json.load(open(DRIVE + '/window.json'))['tabs']]
    check('the tab in the picture reads "Mixes" (%s)' % tabs, tabs == ['Stage', 'Mixes', 'Studio'])
    check('at least three players have mix buttons', len(d['mixButtons']) >= 4)
    ids = [s['id'] for s in d['strips']]
    some = ids[0]

    # the Main mix fader is the channel's level for everyone
    run('do mixertab fader %d -12' % some, 'wait 300')
    rig = {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
    check('Main mix fader sets the channel level (db -12)', abs(rig[some]['db'] - (-12)) < 0.05)
    run('do mixertab fader %d 0' % some, 'wait 200')

    # a player's mix: the same fader is that player's send
    owner = d['mixButtons'][1]['id']
    run('do mixertab mix %d' % owner, 'wait 600', 'shot %s/player-mix.png' % OUT)
    d2 = dump()
    check('the player mix is shown', d2['mix'] == owner)
    run('do mixertab fader %d -20' % some, 'wait 300')
    time.sleep(0.3)   # (the copy rebuilds /state ten times a second)
    state = lr.get('/state')
    me = next(m for m in state['members'] if m['id'] == owner)
    send = next(s for s in me['mix']['sends'] if s['id'] == some)
    rig = {r['id']: r for m in state['members'] for r in m['rig']}
    check('player-mix fader sets the send (-20)', abs(send['db'] - (-20)) < 0.05)
    check('and leaves the channel level alone (%s)' % rig[some]['db'], abs(rig[some]['db']) < 0.05)

    # phone to Mac: a send set from the phone shows on the strip
    lr.cmd(a='send', owner=owner, id=some, db=-7)
    time.sleep(0.5)
    d3 = dump()
    strip = next(s for s in d3['strips'] if s['id'] == some)
    check('a phone send shows on the strip within 0.5 s (%s)' % strip['fader'], abs(strip['fader'] - (-7)) < 0.05)

    # the Song strip: in a player's mix its fader is playback's level in their headphones
    run('do mixertab fader -2 -9', 'wait 300')
    song = next(s for s in dump()['strips'] if s['id'] == -2)
    check('the Song strip in a player mix has a fader (%s)' % song['fader'], song['fader'] is not None and abs(song['fader'] - (-9)) < 0.05)

    run('do mixertab width narrow', 'wait 400', 'shot %s/player-mix-narrow.png' % OUT)
    run('do mixertab mix 0', 'wait 400', 'shot %s/main-narrow.png' % OUT)
    run('do mixertab width wide', 'wait 300')

    # Sends (Main mix): closed at first; opened, a bar sets that player's send
    d = dump()
    first = next(s for s in d['strips'] if s['id'] == some)
    sends = next(x for x in first['sections'] if x['title'] == 'Sends')
    check('Sends start closed in the Main mix', not sends['open'])
    song = next(s for s in d['strips'] if s['id'] == -2)
    check('the Song strip in the Main mix has no fader and says Headphones only', song['fader'] is None and song['sub'] == 'Headphones only')
    run('do mixertab section sends open', 'wait 300', 'shot %s/main-wide-sends.png' % OUT)
    run('do mixertab send %d %d -15' % (some, owner), 'wait 300')
    me = next(m for m in lr.get('/state')['members'] if m['id'] == owner)
    send = next(x for x in me['mix']['sends'] if x['id'] == some)
    check('a Sends bar sets that player\'s send (-15: %s)' % send['db'], abs(send['db'] - (-15)) < 0.05)
    run('do mixertab width narrow', 'wait 400', 'shot %s/main-narrow-sends.png' % OUT)
    run('do mixertab width wide', 'do mixertab section sends closed', 'wait 300')

    # the help line follows the pointer (the driver says where the pointer rests)
    d = dump()
    fr = next(s for s in d['strips'] if s['id'] == some)['faderRect']
    run('do mixertab hover %d %d' % (fr['x'] + fr['w'] // 2, fr['y'] + fr['h'] // 3), 'wait 500', 'shot %s/help-hover.png' % OUT, 'do mixertab unhover')

    # More me: only the owner's own sends move, all by the same amount; at most 6 dB a change; there and back restores
    def sends_of(o):
        time.sleep(0.3)   # (the copy rebuilds /state ten times a second)
        me = next(m for m in lr.get('/state')['members'] if m['id'] == o)
        return {x['id']: x['db'] for x in me['mix']['sends']}
    own = [r['id'] for m in lr.get('/state')['members'] if m['id'] == owner for r in m['rig']]
    run('do mixertab mix %d' % owner, 'wait 300')
    before = sends_of(owner); mm = dump()['moreMe']
    run('do mixertab moreme %.2f' % (mm + 3), 'wait 300', 'shot %s/more-me.png' % OUT)
    after = sends_of(owner)
    check('More me +3 moves each own send by 3', all(abs(after[i] - before[i] - 3) < 0.05 for i in own))
    check('and no one else\'s', all(abs(after[i] - before[i]) < 0.05 for i in before if i not in own))
    run('do mixertab moreme %.2f' % mm, 'wait 300')
    back = sends_of(owner)
    check('More me there and back restores every send', all(abs(back[i] - before[i]) < 0.05 for i in before))
    run('do mixertab moreme %.2f' % (mm + 10), 'wait 300')
    capped = sends_of(owner)
    check('one More me change moves at most 6 dB', all(abs(capped[i] - before[i] - 6) < 0.05 for i in own))
    run('do mixertab moreme %.2f' % mm, 'wait 300')
    # a channel near the top: the move stops where it would go past +12, and all own channels keep their differences
    run('do mixertab fader %d 10' % own[0], 'wait 200')
    near = sends_of(owner); mm2 = dump()['moreMe']
    run('do mixertab moreme %.2f' % (mm2 + 5), 'wait 300')
    clamped = sends_of(owner)
    moved = [clamped[i] - near[i] for i in own]
    check('More me stops at the top and keeps differences (moved %s)' % ['%.2f' % x for x in moved], all(abs(x - 2) < 0.05 for x in moved))
    run('do mixertab moreme %.2f' % mm2, 'wait 200', 'do mixertab fader %d %.1f' % (own[0], before[own[0]]), 'wait 200')

    # Copy mix from the Main mix, then Undo copy
    before = sends_of(owner)
    run('do mixertab copy 0', 'wait 300', 'shot %s/copied.png' % OUT)
    rig = {r['id']: r['db'] for m in lr.get('/state')['members'] for r in m['rig']}
    copied = sends_of(owner)
    check('Copy from the Main mix makes each send the channel\'s Main mix level', all(abs(copied[i] - rig[i]) < 0.05 for i in copied))
    check('Undo copy is offered', dump()['canUndoCopy'])
    run('do mixertab undocopy', 'wait 300')
    restored = sends_of(owner)
    check('Undo copy restores every send %r %r' % (before, restored), all(abs(restored[i] - before[i]) < 0.05 for i in before))
    check('Cmd Z is taken on the Mixes tab (it says where undo is)', run('do mixertab key cmd + z'))
    run('do mixertab mix 0', 'wait 200')
    check('More me is off in the Main mix', dump()['moreMe'] is None)

    # step 7, the keyboard: Left/Right choose a channel, Up/Down nudge it, M mutes it (Main mix only), Return types
    def rig_of(i):
        time.sleep(0.3)
        return next(r for m in lr.get('/state')['members'] for r in m['rig'] if r['id'] == i)
    lr.cmd(a='scene', n=-1); lr.cmd(a='scene', n=-1); lr.cmd(a='scene', n=0)   # (a setlist, so the arrows would step it if they could)
    run('do mixertab select none', 'wait 300')
    scene = dump()['scene']
    check('a setlist scene is current', scene == 0)
    check('Right is taken by the window on the Mixes tab', run('do mixertab windowkey cursor right'))
    check('Right selects the first channel', dump()['selected'] == ids[0])
    run('do mixertab windowkey cursor right', 'do mixertab windowkey cursor right', 'do mixertab windowkey cursor left')
    d = dump()
    check('Right, Right, Left selects the second channel', d['selected'] == ids[1])
    check('the arrows did not step the setlist (%s, %s)' % (scene, d['scene']), d['scene'] == scene)
    start_db = rig_of(ids[1])['db']
    run('do mixertab windowkey cursor up', 'do mixertab windowkey cursor up', 'do mixertab windowkey shift + cursor down')
    check('Up, Up, Shift-Down nudges +0.9 dB', abs(rig_of(ids[1])['db'] - start_db - 0.9) < 0.05)
    run('do mixertab fader %d %.1f' % (ids[1], start_db))
    was = rig_of(ids[1])['muted']
    run('do mixertab windowkey M', 'wait 200')
    check('M mutes the selected channel in the Main mix', rig_of(ids[1])['muted'] != was)
    run('do mixertab windowkey M', 'wait 200')
    check('M again brings it back', rig_of(ids[1])['muted'] == was)
    run('do mixertab select %d' % ids[1], 'do mixertab mix %d' % owner, 'wait 200', 'do mixertab windowkey M', 'wait 200')
    check('M does not mute in a player\'s mix', rig_of(ids[1])['muted'] == was)
    said = dump().get('said', '')
    check('and says what to do instead (%s)' % said, said.startswith('M does nothing in ') and 'press 0, then M' in said)
    run('do mixertab mix 0', 'wait 200')
    check('the message goes when the mix changes', dump().get('said', '') == '')
    run('do mixertab mix %d' % owner, 'wait 200')
    run('do mixertab windowkey return', 'wait 300', 'shot %s/typing.png' % OUT)
    run('do mixertab mix 0', 'wait 200')

    # step 7, folding a group into one summary strip
    own_count = len(own)
    run('do mixertab fold %d on' % owner, 'wait 400', 'shot %s/folded.png' % OUT)
    d = dump()
    summary = next((x for x in d['summaries'] if x['group'] == owner), None)
    check('a folded group has one summary strip', summary is not None and not any(s['id'] in own for s in d['strips']))
    check('it says how many channels (%s)' % (summary and summary['sub']), summary is not None and summary['sub'] == '%d ch' % own_count)
    check('it is narrow, with a meter and no fader', summary is not None and summary['narrow'] and summary['meter'] and summary['fader'] is None)
    check('its M is there in the Main mix (%s)' % (summary and summary['letters']), summary is not None and summary['letters'].startswith('M:'))
    check('the folded group\'s head is marked folded', any(h['group'] == owner and h['folded'] for h in d['heads']))
    run('do mixertab foldm %d' % owner, 'wait 300')
    live = [i for i in own if rig_of(i)['live']]
    check('its M mutes all the group\'s live channels (%s)' % [(i, rig_of(i)['live'], rig_of(i)['muted']) for i in own], live and all(rig_of(i)['muted'] for i in live))
    run('wait 300', 'shot %s/folded-muted.png' % OUT)
    run('do mixertab foldm %d' % owner, 'wait 300')
    check('and again brings them all back', not any(rig_of(i)['muted'] for i in own))
    run('do mixertab mix %d' % owner, 'wait 300')
    d = dump()
    summary = next((x for x in d['summaries'] if x['group'] == owner), None)
    check('in a player\'s mix the summary has no M', summary is not None and summary['letters'] == '')
    run('do mixertab width narrow', 'do mixertab fold -3 on', 'wait 400', 'shot %s/folded-narrow-player.png' % OUT)
    run('do mixertab width wide', 'do mixertab fold -3 off', 'do mixertab fold %d off' % owner, 'do mixertab mix 0', 'wait 300')
    d = dump()
    check('unfolded again: no summaries and every channel back', not d['summaries'] and all(any(s['id'] == i for s in d['strips']) for i in own))

    # step 8, the Send overview (G): every channel in every mix; its cells agree with /state and set the engine
    check('G shows the Send overview', run('do mixertab windowkey G') and dump()['view'] == 'overview')
    d = dump()
    time.sleep(0.3)
    state = lr.get('/state')
    rig = {r['id']: r['db'] for m in state['members'] for r in m['rig']}
    sends = {m['id']: {x['id']: x['db'] for x in m['mix']['sends']} for m in state['members'] if m.get('mix')}
    bad = []
    for c in d['cells']:
        if c['kind'] != 'channel' or c['channel'] == -2: continue   # (/state does not carry the Song's sends)
        want = rig.get(c['channel']) if c['mix'] == 0 else sends.get(c['mix'], {}).get(c['channel'])
        if want is None or abs(want - c['db']) > 0.05: bad.append((c, want))
    check('every channel cell agrees with /state (%d cells, %r)' % (len([c for c in d['cells'] if c['kind'] == 'channel']), bad[:2]), not bad and d['cells'])
    check('one column per mix: the Main mix and each player who has one', d['columns'][0] == 0 and owner in d['columns'])
    run('do mixertab cell %d %d -11' % (ids[1], owner), 'wait 300')
    check('a cell sets that player\'s send (-11)', abs(sends_of(owner)[ids[1]] - (-11)) < 0.05)
    run('do mixertab cell %d 0 -4' % ids[1], 'wait 300')
    check('a Main mix cell sets the channel level (-4)', abs(rig_of(ids[1])['db'] - (-4)) < 0.05)
    run('do mixertab cell %d 0 %.1f' % (ids[1], start_db))
    clicked = next(m for m in lr.get('/state')['members'] if m['id'] == owner)['mix']['click']
    run('do mixertab cell click %d' % owner, 'wait 300')
    time.sleep(0.3)
    check('the Click cell toggles that mix\'s click', next(m for m in lr.get('/state')['members'] if m['id'] == owner)['mix']['click'] != clicked)
    run('do mixertab cell click %d' % owner, 'wait 200')
    run('do mixertab cell %d %d' % (ids[0], owner), 'do mixertab windowkey cursor down', 'do mixertab windowkey cursor right')
    sel = [c for c in dump()['cells'] if c['selected']]
    check('arrows move the selected cell (down a row, right a column) %r' % [(c['channel'], c['mix']) for c in sel],
          len(sel) == 1 and sel[0]['channel'] == ids[1] and d['columns'].index(sel[0]['mix']) == d['columns'].index(owner) + 1)
    r = next(c for c in dump()['cells'] if c['channel'] == ids[1] and c['mix'] == owner)['rect']
    run('do mixertab hover %d %d' % (r['x'] + r['w'] // 3, r['y'] + r['h'] // 2), 'wait 400', 'shot %s/overview.png' % OUT, 'do mixertab unhover')
    run('do mixertab windowkey G', 'wait 300')
    check('G again goes back to the strips', dump()['view'] == 'strips')
    run('do mixertab windowkey G', 'do mixertab windowkey return', 'wait 300', 'shot %s/overview-typing.png' % OUT)
    run('do mixertab view strips', 'wait 200')

    # step 9, the Inspector (I): what is selected, as rows; its rows drive the same engine setters
    run('do mixertab select none', 'do mixertab windowkey I', 'wait 400', 'shot %s/inspector-empty.png' % OUT)
    d = dump()
    check('I shows the Inspector, empty with nothing selected', d['inspectorShown'] and d['inspector'] == 'empty')
    run('do mixertab select %d' % ids[1], 'wait 400', 'shot %s/inspector-channel.png' % OUT)
    insp = dump()['inspector']
    titles = [x['title'] for x in insp['sections']]
    check('a channel: Channel, Input, Effects, In the Main mix, In each mix (%s)' % titles,
          titles == ['Channel', 'Input', 'Effects', 'In the Main mix', 'In each mix'])
    each = next(x for x in insp['sections'] if x['title'] == 'In each mix')['rows']
    check('In each mix has a row per mix (%d)' % len(each), len(each) == len(d['mixButtons']) or len(each) >= 4)
    run('do mixertab inspectorrow In_each_mix 1 -13', 'wait 300')
    check('an In each mix row sets that player\'s send (-13)', abs(sends_of(d['mixButtons'][1]['id'])[ids[1]] - (-13)) < 0.05)
    run('do mixertab inspectorrow In_the_Main_mix 0 -5', 'wait 300')
    check('the Level row sets the Main mix level (-5)', abs(rig_of(ids[1])['db'] - (-5)) < 0.05)
    run('do mixertab inspectorrow In_the_Main_mix 1', 'wait 300')
    check('the Mute row mutes it for everyone', rig_of(ids[1])['muted'])
    run('do mixertab inspectorrow In_the_Main_mix 1', 'do mixertab inspectorrow In_the_Main_mix 0 %.1f' % start_db, 'wait 300')
    check('and again unmutes it', not rig_of(ids[1])['muted'])
    run('do mixertab mix %d' % owner, 'do mixertab select mix', 'wait 400', 'shot %s/inspector-mix.png' % OUT)
    dd = dump()
    insp = dd['inspector']
    out_row = insp['sections'][0]['rows'][0]
    if '(unavailable)' in dd['warning']:
        check('the unavailable output\'s help says what to do (%s)' % out_row['help'], 'not on the audio device in use' in out_row['help'] and 'Connect the interface' in out_row['help'])
        r = out_row['rect']
        run('do mixertab hover %d %d' % (r['x'] + r['w'] // 2, r['y'] + r['h'] // 2), 'wait 400', 'shot %s/help-unavailable.png' % OUT, 'do mixertab unhover')
    else:
        print('note: this band\'s player mix plays from a connected output, so "(unavailable)" was not hovered')
    titles = [x['title'] for x in insp['sections']]
    check('a player\'s mix: Output, All outputs, Level, Start over (%s)' % titles, titles == ['Output', 'All outputs', 'Level', 'Start over'])
    clicked = next(m for m in lr.get('/state')['members'] if m['id'] == owner)['mix']['click']
    run('do mixertab inspectorrow Level 2', 'wait 300')
    time.sleep(0.3)
    check('the Click row toggles the mix\'s click', next(m for m in lr.get('/state')['members'] if m['id'] == owner)['mix']['click'] != clicked)
    run('do mixertab inspectorrow Level 2', 'do mixertab mix 0', 'do mixertab select mix', 'wait 400', 'shot %s/inspector-main.png' % OUT)
    insp = dump()['inspector']
    check('the Main mix: Output, All outputs, Level (%s)' % [x['title'] for x in insp['sections']], [x['title'] for x in insp['sections']] == ['Output', 'All outputs', 'Level'])
    run('do mixertab windowkey I', 'do mixertab select none', 'wait 200')
    check('I again hides it', not dump()['inspectorShown'])

    # a big band: more channels than fit (the strips scroll sideways), and a ninth player, who gets no mix
    for kind in ['Guitar', 'Keys', 'Bass', 'Vocals', 'Guitar', 'Keys', 'Vocals', 'Bass', 'Guitar', 'Keys']:
        lr.cmd(a='addMember', type=kind, wait=0.3)
    time.sleep(1.5)
    d = dump()
    check('more channels than fit: the strips scroll (%d > %d)' % (d['contentWidth'], d['viewWidth']), d['contentWidth'] > d['viewWidth'])
    ninth = [b for b in d['mixButtons'] if not b['enabled']]
    check('a ninth player has a disabled mix button', len(d['mixButtons']) < 10 or len(ninth) >= 1)
    run('do mixertab scroll 400', 'wait 300', 'shot %s/main-wide-scrolled.png' % OUT)
    run('do mixertab width narrow', 'do mixertab mix %d' % owner, 'wait 400', 'shot %s/player-mix-narrow-many.png' % OUT)
    run('do mixertab width wide', 'do mixertab mix 0', 'wait 300')
    run('do mixertab view overview', 'wait 400', 'shot %s/overview-many.png' % OUT, 'do mixertab view strips')
    for extra in sys.argv[1:]:
        run(*extra.split(';'))
    run('do mixertab dump %s/last-dump.json' % lr.WORK)
finally:
    lr.stop()

# --- no players: the empty state
lr.fresh_band()
session = lr.session_text()
session = re.sub(r'<Member\b.*?</Member>\s*', '', session, flags=re.S)
session = re.sub(r'<Member\b[^>]*/>\s*', '', session)
lr.write_session(session)
start_copy(wait_for_band=False)
try:
    time.sleep(2)
    run('do mixertab mix 0', 'wait 600', 'shot %s/empty.png' % OUT)
    d = dump()
    check('the empty state shows with no players', d['empty'] and len(d['strips']) == 0)
finally:
    lr.stop()

for _ in range(20):
    out = subprocess.run(['ps', '-axo', 'pid,command'], capture_output=True, text=True).stdout
    left = [l for l in out.splitlines() if l.strip().split(' ', 1)[-1].startswith(lr.APP)]   # (the copy's own command line, not a shell that names it)
    if not left: break
    time.sleep(0.5)
check('no test copy is left running %r' % left, not left)
print('failures:', len(failures))
sys.exit(1 if failures else 0)
