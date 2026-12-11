# The Stage tab (redesign stages 3 and 3b, one home per setting), behaviour: what Tests/stage_shots.py (pictures, the marker
# lane sweep) does not cover. One Stage with no modes: gear drags always (not under 4 px), M, the one-way live light and
# Player settings > State, the Add player sheet reaching the engine, a click on a player opens their screen (revision S), Escape or
# a click on empty floor closes it, Player settings opens from its header (its sections; no Sound, Level or Output to mixes), a warning line opening its menu there, the right-click menu (commands only), the
# Stage's "No headphones chosen" opening that player's mix with Hears through's menu open, the "Mix" link, names, source and
# plugin surviving a restart, Remove (the confirm's action), scenes, the View menu, Record take with no band, Record take refusing
# a band whose only instruments are a kit with no MIDI device and an amp with no input ("Nothing can be recorded yet: ..."), and
# who a take leaves out, in the list behind the sign. Silent test copy, its own data folder (Tests/lr.py); never the real app. Nothing here
# records or makes sound. Drives the panel through `do stagetab ...` (StagePanel::test, reached from Source/Studio/StudioTest.cpp).
#   python3 Tests/stage_tab.py
import json, os, re, shutil, subprocess, sys, time
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, strip

DRIVE = lr.WORK + '/drive-stagetab'
failures = []

def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok: failures.append(what)

def start_copy(wait_for_band=True):
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    if wait_for_band:
        lr.start(wait_for_kit=False)
        time.sleep(3)
        return
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=lr.DATA)
    lr.refuse_if_another_copy()
    p = subprocess.Popen([lr.APP], env=env, stdout=open(lr.WORK + '/app.log', 'w'), stderr=subprocess.STDOUT)
    open(lr.WORK + '/pid', 'w').write(str(p.pid))
    for _ in range(60):
        time.sleep(0.5)
        out = subprocess.run(['lsof', '-nP', '-iTCP', '-sTCP:LISTEN', '-a', '-p', str(p.pid)], capture_output=True, text=True).stdout
        m = re.search(r'127\.0\.0\.1:(\d+) \(LISTEN\)', out)
        if m and int(m.group(1)) != 8750:
            lr.BASE = 'http://127.0.0.1:%s' % m.group(1); time.sleep(2); return
    raise Exception('the test copy would not start')

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    # (written whole, then renamed into place: the driver polls for run.txt and must never read it half-written)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        # (the driver rewrites done.txt on every idle tick, so it only means "finished" once it has taken run.txt)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def dump():
    f = DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f)
    return json.load(open(f))

def state():
    time.sleep(0.3)   # (the copy rebuilds /state ten times a second)
    return lr.get('/state')

def owner(i): return next((m for m in state()['members'] if m['id'] == i), None)
def rig(i): return next((r for m in state()['members'] for r in m['rig'] if r['id'] == i), None)
def sends(o): return {x['id']: x['db'] for x in owner(o)['mix']['sends']}
def near(a, b, t=0.06): return a is not None and b is not None and abs(a - b) < t
def marker(d, player): return next(m for m in d['markers'] if m['player'] == player)
def mrow(d, i): return next(r for m in d['markers'] for r in m['rows'] if r['id'] == i)
def section(d, title): return next((s for s in d['inspector']['sections'] if s['title'] == title), None)
def alive(pid):
    out = subprocess.run(['ps', '-p', str(pid), '-o', 'stat='], capture_output=True, text=True).stdout.strip()
    return out != '' and not out.startswith('Z')
def settle(test, seconds=20):
    for _ in range(int(seconds * 4)):
        if test(): return True
        time.sleep(0.25)
    return False

# ============================================================ the band (a copy of the real one)
lr.fresh_band()
start_copy()
pid = int(open(lr.WORK + '/pid').read())
try:
    run('do tab stage', 'wait 600')
    d = dump()
    band = state()['members']
    yash = next(m for m in band if m['name'] == 'Yash')
    john = next(m for m in band if m['name'] == 'John')
    Y, J = yash['id'], john['id']
    electric = next(r['id'] for r in yash['rig'] if r['label'] == 'Electric' and r['live'])
    acoustic = next(r['id'] for r in yash['rig'] if r['label'] == 'Acoustic')
    vocal = next(r['id'] for r in yash['rig'] if r['label'] == 'Vocals')
    check('the band has Yash with a live electric and a standby acoustic (%s, %s)' % (electric, acoustic), not rig(acoustic)['live'] and rig(electric)['live'])

    # --- one Stage: no modes. Player settings opens with a selection and closes three ways (owner's review, 2026-12-08)
    check('the dump has no mode, lock or narrow markers any more (%s)' % [k for k in ('mode', 'lock', 'narrow', 'editing') if k in d], not any(k in d for k in ('mode', 'lock', 'narrow', 'editing')))
    check('the app opens with nobody selected and Player settings closed; the room is the whole width (%s, %s, room %s)' % (d['selected'], d['inspectorShown'], d['room']['w']),
          d['selected'] == 0 and not d['inspectorShown'] and 'inspector' not in d)
    # a click on a player opens their screen (Design/03-stage.md revision S; its header and states: Tests/stage_screen.py)
    check('a marker\'s help says what a click does (%r)' % d['markers'][0]['help'], all(m['help'].endswith('Click: open their sound') for m in d['markers']))
    check('no leaders and no lanes: the markers are the band strip under the room (P3) %s' % strip.problems(d), 'leadersBy' not in d and 'lanes' not in d and not strip.problems(d))
    full = d['room']['w']
    run('do stagetab select %d' % electric, 'wait 700')
    d = dump()
    check('selecting an instrument with a plugin opens the player\'s screen, Player settings closed (%s, %s)' % (d['selected'], d['inspectorShown']), d['selected'] == electric and d['screen']['arrived'] and not d['inspectorShown'])
    check('...the room under it keeps its width (%d -> %d)' % (full, d['room']['w']), d['room']['w'] == full)
    run('do stagetab screen press settings', 'wait 300')
    d = dump()
    check('Player settings, in the header, opens it for them, at its width (%s)' % d.get('inspector', {}).get('rect'),
          d['inspectorShown'] and d['inspector']['player'] == Y and d['inspector']['header'] == 'Player settings' and d['inspector']['rect']['w'] == d['inspectorWidth'])
    check('...its header has a close x, with help (%r: %r)' % (d['inspector']['closeName'], d['inspector']['closeHelp']),
          d['inspector']['closeName'] == 'Close Player settings' and 'sound stays open' in d['inspector']['closeHelp'])
    run('do stagetab close', 'wait 200')
    d = dump()
    check('the x closes only Player settings: the player stays open (%s, %s)' % (d['selected'], d['inspectorShown']), d['selected'] == electric and d['screen']['open'] and not d['inspectorShown'])
    run('do stagetab select %d' % J, 'wait 400')
    check('another player: Player settings stays closed', dump()['selected'] != electric and not dump()['inspectorShown'])
    check('Escape is taken by the Stage', run('do stagetab key escape', 'wait 700'))
    d = dump()
    check('...and goes back to the whole room, nobody selected (%s)' % d['selected'], d['selected'] == 0 and not d['screen']['visible'])
    check('...Escape with nobody selected is not the Stage\'s (the window\'s, as before)', not run('do stagetab key escape'))
    run('do stagetab select %d' % J, 'wait 500', 'do stagetab floor', 'wait 700')
    d = dump()
    check('a click on empty floor (%s) deselects (%s)' % (d['floorAt'], d['selected']), d['floorAt'] is not None and d['selected'] == 0)
    run('do stagetab sheet on', 'wait 300', 'do stagetab key escape', 'wait 300')
    d = dump()
    check('Escape with the Add player sheet open closes the sheet first', not d['sheet'])
    run('do stagetab select %d' % Y, 'wait 200')
    check('P and I are not the Stage\'s keys any more', not run('do stagetab key P') and not run('do stagetab key I'))

    # --- dragging gear: always, but not under 4 px
    p0 = marker(dump(), Y); x0, y0 = p0['posX'], p0['posY']
    run('do stagetab drag %d 3 0' % Y, 'wait 200')
    p1 = marker(dump(), Y)
    check('a 3 px drag does not move the gear (%.4f -> %.4f)' % (x0, p1['posX']), near(p1['posX'], x0, 1e-5) and near(p1['posY'], y0, 1e-5))
    run('do stagetab drag %d 70 -30' % Y, 'wait 200')
    p2 = marker(dump(), Y)
    if dump().get('photoreal'):   # (the photoreal room moves a player between places, not to a free position: Tests/stage_photo.py checks it)
        print('      (photoreal room, from %s: no free position to drag to; place moves are stage_photo\'s)' % dump().get('artFolder'))
    else:
        check('a longer drag moves it, with no mode to switch (%.3f,%.3f -> %.3f,%.3f)' % (x0, y0, p2['posX'], p2['posY']), abs(p2['posX'] - x0) > 0.005 or abs(p2['posY'] - y0) > 0.005)
    run('do stagetab drag %d -70 30' % Y, 'wait 200')

    # --- markers are status only: no fader, a line only for a problem
    d = dump()
    check('no marker row has a fader (%s)' % [r['fader'] for m in d['markers'] for r in m['rows'] if r['fader'] is not None],
          all(r['fader'] is None for m in d['markers'] for r in m['rows']))
    er = mrow(d, electric)
    check('a healthy row (Yash\'s electric on its amp) has no line under it (%r)' % er['line'], er['line'] == '')
    check('...and its help names the plugin it plays through (%r)' % er['help'], 'playing through ' + rig(electric)['plugin'] in er['help'])
    mh = er['meterHelp']
    check('the meter\'s help names both homes of a level (%r)' % mh, "Louder in Yash's headphones: Mix link. Louder in the room: Mixes tab, Main mix." in mh)

    # --- M
    run('do stagetab mute %d' % electric, 'wait 200')
    check('M on a marker row mutes it', rig(electric)['muted'])
    check('...and the marker row shows it', 'M:on' in mrow(dump(), electric)['letters'])
    run('do stagetab mute %d' % electric, 'wait 200')
    check('M again unmutes', not rig(electric)['muted'])

    # --- the live light is one-way; standby is set in Player settings > State
    run('do stagetab live %d' % electric, 'wait 400')
    d = dump()
    check('a click on a live light leaves it live and says where standby is (%r)' % d['said'], rig(electric)['live'] and d['said'].startswith('Already live') and 'Player settings, State' in d['said'])
    run('do stagetab live %d' % acoustic, 'wait 500')
    check('a click on a standby light makes it live, the other goes to standby', rig(acoustic)['live'] and not rig(electric)['live'])
    run('do stagetab live %d' % electric, 'wait 500')
    check('...and back', rig(electric)['live'] and not rig(acoustic)['live'])
    run('do stagetab live %d' % vocal, 'wait 300')
    check('a microphone has no standby: its light does nothing', rig(vocal)['live'])
    run('do stagetab select %d' % electric, 'wait 600', 'do stagetab screen press settings', 'wait 300')
    d = dump()
    first = d['inspector']['sections'][0]
    check('Player settings opens on a State row for an instrument (%s)' % first, first['title'] == '' and first['rows'][0] == 'State=Live')
    run('do stagetab state %d standby' % electric, 'wait 500')
    check('State > Standby puts the electric on standby (and nothing live in its place)', not rig(electric)['live'] and not rig(acoustic)['live'])
    d = dump()
    check('...the State row and the list say standby (%s, %s)' % (d['inspector']['sections'][0]['rows'][0], d['inspector']['list']),
          d['inspector']['sections'][0]['rows'][0] == 'State=Standby' and 'Electric=standby' in d['inspector']['list'])
    run('do stagetab state %d live' % electric, 'wait 500')
    check('State > Live makes it live again', rig(electric)['live'])
    # --- Player settings' list: every row says live or standby; the warning dot left of the name; a click on the word switches it
    run('do stagetab select %d' % electric, 'wait 300')
    d = dump()
    lrows = d['inspector']['listRows']
    print('      list rows:', [(r['name'], r['state'], r['switchable'], r['warning']) for r in lrows])
    check('every row of the list says "live" or "standby" (%s)' % [(r['name'], r['state']) for r in lrows], lrows and all(r['state'] in ('live', 'standby') for r in lrows))
    vr = next(r for r in lrows if r['id'] == vocal)
    check('...a microphone reads "live", and its word is not a switch (%s, %s)' % (vr['state'], vr['switchable']), vr['state'] == 'live' and not vr['switchable'] and 'always live' in vr['help'])
    check('...the warning dot\'s place is left of the name, the word at the right end (%s)' % [(r['dotRect']['x'], r['wordRect']['x'], r['rect']['x'] + r['rect']['w']) for r in lrows],
          all(r['rect']['x'] < r['dotRect']['x'] < r['wordRect']['x'] and r['wordRect']['x'] + r['wordRect']['w'] <= r['rect']['x'] + r['rect']['w'] + 4 for r in lrows))
    check('...every row has room drawn for its word, a microphone\'s too (%s)' % [(r['name'], r['wordRect']['w']) for r in lrows], all(r['wordRect']['w'] >= 20 for r in lrows))
    run('do stagetab liststate %d' % electric, 'wait 500')
    check('a click on "live" (the electric) puts it on standby, as State does', not rig(electric)['live'] and not rig(acoustic)['live'] and 'Electric=standby' in dump()['inspector']['list'])
    run('do stagetab liststate %d' % acoustic, 'wait 500')
    check('a click on "standby" (the acoustic) makes it live; the others stay on standby', rig(acoustic)['live'] and not rig(electric)['live'])
    run('do stagetab liststate %d' % electric, 'wait 500')
    check('...and the electric back: live, the acoustic on standby', rig(electric)['live'] and not rig(acoustic)['live'] and dump()['selected'] == electric)
    run('do stagetab liststate %d' % vocal, 'wait 300')
    check('a click on a microphone\'s word changes nothing', rig(vocal)['live'] and rig(electric)['live'])
    run('do stagetab listname %d' % acoustic, 'wait 300')
    check('a click on the name only shows it (selected, still on standby)', dump()['selected'] == acoustic and not rig(acoustic)['live'] and rig(electric)['live'])
    help_ = next(r for r in dump()['inspector']['listRows'] if r['id'] == electric)['help']
    check('...the word\'s help says what a click does (%r)' % help_, 'Click live: put it on standby' in help_)

    run('do stagetab select %d' % vocal, 'wait 300')
    check('a microphone has no State row (%s)' % dump()['inspector']['sections'][0]['rows'][:1], not any(r.startswith('State=') for sct in dump()['inspector']['sections'] for r in sct['rows']))

    # --- Player settings: what it holds, and what it no longer does
    run('do stagetab select %d' % electric, 'wait 300')
    d = dump()
    titles = [x['title'] for x in d['inspector']['sections']]
    check('Player settings has State and Input, and no Sound, Level or Output to mixes (%s)' % titles,
          'Input' in titles and 'Sound' not in titles and 'Level' not in titles and 'Output to mixes' not in titles)
    rows = [r for x in d['inspector']['sections'] for r in x['rows']]
    check('...no Main mix, Mute, Hears through or Open Main mix row anywhere (%s)' % rows,
          not any(r.startswith(('Main mix=', 'Mute', 'Hears through=', '=Open Main mix')) for r in rows))
    check('...the plugin, its preset and its window are in the header instead (%s)' % rows, not any(r.startswith(('Plugin=', 'Preset=')) for r in rows) and d['screen']['sound'] == rig(electric)['plugin'])
    check('...its list has a row per instrument, with live / standby (%s)' % d['inspector']['list'], len(d['inspector']['list']) == len(yash['rig']) and 'Electric=live' in d['inspector']['list'])

    # --- right-click: commands only, no plugin list
    run('do stagetab menu %d' % electric, 'wait 200')
    menu = dump()['menu']
    print('      right-click menu:', menu)
    check('the right-click menu has Open plugin window, Save player and Remove..., and no plugin names (%s)' % menu,
          any(i.startswith('Open plugin window') for i in menu) and any(i.startswith('Save') for i in menu) and any(i.startswith('Remove') for i in menu)
          and not any(rig(electric)['plugin'] in i or 'Archetype' in i or 'Darkglass' in i for i in menu))
    run('do stagetab menu %d' % lr.DRUMS, 'wait 200')
    dm = dump()['menu']
    if 'Superior' in (rig(lr.DRUMS)['plugin'] or ''):
        check('...a kit on Superior Drummer adds Drum pads... and Hi-hat pedal... (%s)' % dm, 'Drum pads...' in dm and 'Hi-hat pedal...' in dm)

    # --- the View menu: no Stage modes, inspector or lock
    w = DRIVE + '/window.json'
    run('do stagetab windowdump ' + w)
    view = json.load(open(w))['menus']['View']
    print('      View menu:', view)
    check('View has no Stage: Edit, Stage: Inspector, Lock levels or Send overview (%s)' % view,
          not any(i.split(' | ')[0] in ('Stage: Edit', 'Stage: Inspector', 'Lock levels', 'Send overview', 'Inspector') for i in view))

    # --- the Add player sheet reaches the engine
    before_ids = {m['id'] for m in state()['members']}
    run('do stagetab sheet on', 'wait 900', 'do stagetab sheet tile 3', 'do stagetab sheet name Sam', 'do stagetab sheet sound Darkglass', 'wait 200')
    ss = dump()['sheetState']
    check('the sheet: Input starts on "Choose an input", the phone box reads as a sentence (%r, %r)' % (ss['input'], ss['code']), ss['input'] in ('', 'Choose an input') and ss['code'] == 'Show the code for their phone (their own mix)')
    check('...Hears through offers "No headphones chosen", never "Off" or "Nowhere yet" (%s)' % ss['hearsItems'], ss['hearsItems'][0].startswith('No headphones chosen') and 'Off' not in ss['hearsItems'] and not any('Nowhere' in i for i in ss['hearsItems']))
    run('do stagetab sheet hears Output 2', 'wait 200')
    ss = dump()['sheetState']
    check('the sheet shows what was chosen (%s)' % ss, ss['name'] == 'Sam' and 'Darkglass' in ss['sound'] and ss['hears'] == 'Output 2' and ss['add'] == 'Add Sam')
    run('do stagetab sheet add', 'wait 900')
    d = dump()
    new = [m for m in state()['members'] if m['id'] not in before_ids]
    check('Add Sam: one new player', len(new) == 1)
    S = new[0]['id']
    check('...named Sam, a bass, with the plugin chosen', new[0]['name'] == 'Sam' and new[0]['what'] == 'Bass' and new[0]['rig'][0]['plugin'] == 'Darkglass Ultimate')
    check('...hearing through the output chosen (%s)' % new[0]['mix']['output'], new[0]['mix']['output'] == 1)
    check('...Sam\'s screen is open', d['selected'] == S and d['screen']['open'] and not d['sheet'])
    check('Sam is on the Stage as a marker', any(m['player'] == S for m in d['markers']))

    run('do stagetab sheet on', 'wait 900', 'do stagetab sheet tile 1', 'do stagetab sheet name Pat', 'do stagetab sheet sound No sound', 'do stagetab sheet hears No headphones chosen', 'wait 200', 'do stagetab sheet add', 'wait 600')
    pat = next(m for m in state()['members'] if m['id'] not in before_ids and m['id'] != S)
    P = pat['id']; PR = pat['rig'][0]['id']
    check('Pat: an electric with no sound and no headphone output (%r, %s)' % (pat['rig'][0]['plugin'], pat['mix']['output']), pat['name'] == 'Pat' and pat['rig'][0]['plugin'] == '' and pat['mix']['output'] == -1)
    row = mrow(dump(), PR)
    check('Pat\'s marker says what is missing (%r)' % row['line'], row['line'] == 'No input chosen')
    d = dump()
    check('Pat hears nothing: the marker says so under the name (%r)' % marker(d, P)['hearsNothing'], marker(d, P)['hearsNothing'] == 'No headphones chosen')
    check('...and no one with an output has that line', all(m['hearsNothing'] == '' for m in d['markers'] if m['player'] != P and owner(m['player'])['mix']['output'] >= 0))

    # --- a warning line opens its menu in Player settings
    run('do stagetab select %d' % electric, 'do stagetab warning %d' % PR, 'wait 700')
    d = dump()
    check('a click on Pat\'s "No input chosen" selects Pat\'s electric and opens Player settings\' Source menu (%s, %r)' % (d['selected'], d['inspector']['openedRow']),
          d['selected'] == PR and d['inspector']['openedRow'] == 'Source')
    run('do stagetab quiet', 'wait 200')
    check('a healthy row has no warning to click', not run('do stagetab warning %d' % electric))

    # --- "No headphones chosen": Pat's mix on the Mixes tab, with Hears through's menu open
    def mixes_tab():
        f = DRIVE + '/mixer.json'
        if os.path.exists(f): os.remove(f)
        run('do mixertab dump ' + f)   # (shows the Mixes tab on the Main mix only if it was not already showing)
        return json.load(open(f))
    run('do stagetab hearsline %d' % P, 'wait 800')
    mx = mixes_tab()
    check('a click on it shows the Mixes tab on Pat\'s mix (%s, %r)' % (mx['mix'], mx['mixName']), mx['mix'] == P and mx['mixName'] == "Pat's mix")
    # (JUCE closes a popup menu when the app is not in front, as a test copy behind other windows may be: opened counts)
    check('...with Hears through\'s menu opened, reading "No headphones chosen" (open %s, opened %s, %r, %r)' % (mx['outputMenuOpen'], mx['outputMenuOpens'], mx['outputCaption'], mx['outputText']),
          (mx['outputMenuOpen'] or mx['outputMenuOpens'] > 0) and mx['outputCaption'] == 'Hears through' and mx['outputText'] == 'No headphones chosen' and mx['outputWarn'])
    print('      output menu:', mx['outputMenu'])
    check('...the menu is titled for Pat and says who plays where (%s)' % mx['outputMenu'][:4],
          mx['outputMenu'][0] == '# Where Pat hears' and mx['outputMenu'][1].startswith('No headphones chosen | Pat hears nothing') and any(' | ' in i and ('free' in i or 'mix' in i) for i in mx['outputMenu'][2:]))
    run('do mixertab closemenu', 'wait 300')
    check('...and nothing was chosen for Pat (%s)' % owner(P)['mix']['output'], owner(P)['mix']['output'] == -1)

    # --- the Mix link on a marker: the Mixes tab on that player's mix; nothing else changes
    def levels():
        st = state()
        return ({r['id']: (round(r['db'], 2), r['muted'], r['live'], r['input']) for m in st['members'] for r in m['rig']},
                {m['id']: (m['mix']['output'], round(m['mix'].get('db', 0), 2), {x['id']: round(x['db'], 2) for x in m['mix']['sends']}) for m in st['members']})
    run('do tab stage', 'do stagetab select %d' % electric, 'do stagetab quiet', 'wait 300')
    d = dump()
    avail = {m['id']: m['mix']['available'] for m in state()['members']}
    check('every player with a mix of their own has "Mix" in the marker header, the others none (%s)' % [(m['name'], m['mixLink']) for m in d['markers']],
          all((m['mixLink'] == 'Mix') == bool(avail.get(m['player'])) for m in d['markers']))
    mj = marker(d, J)
    check('...inside the header, clear of the name\'s start (%s in %s)' % (mj['mixLinkRect'], mj['rect']),
          mj['mixLinkRect']['y'] >= mj['rect']['y'] and mj['mixLinkRect']['y'] + mj['mixLinkRect']['h'] <= mj['rect']['y'] + 24
          and mj['mixLinkRect']['x'] + mj['mixLinkRect']['w'] <= mj['rect']['x'] + mj['rect']['w'] and mj['nameRoom'] >= mj['nameWidth'])
    check('...its help says what it opens and that nothing changes (%r)' % mj['mixLinkHelp'],
          mj['mixLinkHelp'].startswith('What John hears in their headphones, on the Mixes tab') and 'Nothing changes' in mj['mixLinkHelp'])
    mp = marker(d, P)
    check('...Pat\'s link stays neutral grey while Pat hears nothing: the orange "No headphones chosen" line is the one warning (%s, %r)' % ([(m['name'], m['mixLinkWarn']) for m in d['markers']], mp['hearsNothing']),
          not any(m['mixLinkWarn'] for m in d['markers']) and mp['hearsNothing'] == 'No headphones chosen')
    lv0, sel0 = levels(), d['selected']
    run('do stagetab mixlink %d' % J, 'wait 500')
    mx = mixes_tab()
    check('the link opens the Mixes tab on John\'s mix (%s, %r)' % (mx['mix'], mx['mixName']), mx['mix'] == J and mx['mixName'] == "John's mix")
    check('...with the Stage\'s selection handed over as for the tab, not John (%s)' % mx.get('selected'), mx.get('selected') == electric)
    check('...and no menu open (%s)' % mx['outputMenuOpen'], not mx['outputMenuOpen'])
    w = DRIVE + '/window.json'
    run('do mixertab windowdump ' + w)
    win = json.load(open(w))
    check('the tab is called Mixes and is the one shown (%s)' % [(t['text'], t['on']) for t in win['tabs']], [t['text'] for t in win['tabs']] == ['Stage', 'Mixes', 'Studio'] and win['tabs'][1]['on'])
    run('do tab stage', 'wait 300')
    d = dump()
    check('...back on the Stage: the same selection (%s)' % d['selected'], d['selected'] == sel0)
    check('...and no level, mute, live, input, send or output changed', levels() == lv0)

    run('do stagetab sheet on', 'wait 100', 'do stagetab sheet off', 'wait 900')   # (cancelled before the player's screen has gone: it must not open afterwards)
    check('...and the sheet does not open afterwards', not dump()['sheet'])
    run('do stagetab sheet on', 'wait 900', 'do stagetab sheet off', 'wait 300')
    check('opening the sheet and cancelling adds no one', len(state()['members']) == len(before_ids) + 2)

    # --- while a take is recorded: who is left out (shown as while recording, without recording: pick unrecorded on)
    # (Pat has no input and no sound; Yash's microphone has no input in a test copy)
    def needs():
        f = DRIVE + '/needs.json'
        if os.path.exists(f): os.remove(f)
        run('do stagetab windowdump ' + f)
        return json.load(open(f))['needs']
    def unrecorded():
        run('do stagetab pick unrecorded on', 'wait 300')
        d = dump()
        d['over the room'] = d['notice']
        d['notice'] = '\n'.join(needs()['list'])   # (the list behind the sign: every one of them, with the reason)
        left_out = {(owner(m['player'])['name'], rig(r['id'])['label']) for m in d['markers'] for r in m['rows'] if not r['standby'] and not r['records']}
        recorded = {(owner(m['player'])['name'], rig(r['id'])['label']) for m in d['markers'] for r in m['rows'] if r['records']}
        return d, left_out, recorded
    named = lambda said, who, lab: ("%s's %s" % (who, lab.lower())) in said
    d, left_out, recorded = unrecorded()
    said = d['notice']
    check('Studio would leave out Pat\'s electric (%s)' % sorted(left_out), ('Pat', 'Electric') in left_out)
    check('the list names every one of them, and nothing is written over the room (%r)' % said, all(named(said, w, l) for w, l in left_out) and d['over the room'] == '' and d['noticeRect'] is None)
    check('...and none that would be recorded (%s)' % sorted(recorded), not any(named(said, w, l) for w, l in recorded))
    check('...with the reason the marker gives: "Pat\'s electric (no input chosen)"', "Pat's electric is not being recorded: no input chosen." in said)
    check('...a standby instrument is not named (Yash\'s acoustic)', not named(said, 'Yash', 'Acoustic'))
    check('the sign says how many (%r)' % needs()['sign'], needs()['sign'] == '%d left out' % len(left_out))
    lines = {r['id']: (r['line'], r['dot']) for m in d['markers'] for r in m['rows']}
    check('...and each left-out row says it is not being recorded, in orange (%r)' % (lines[PR],), lines[PR] == ('No input chosen: not being recorded', 'orange'))
    check('...the recorded rows have the red wash and no such line', all(r['wash'] and 'not being recorded' not in r['line'] for m in d['markers'] for r in m['rows'] if r['records'] and not r['standby']))
    check('...and the left-out rows have no R light and no red wash', not any(r['wash'] or 'R:' in r['letters'] for m in d['markers'] for r in m['rows'] if not r['records']))
    K = lr.DRUMS
    kit = rig(K)
    kit_owner = next(owner(m['player'])['name'] for m in d['markers'] for r in m['rows'] if r['id'] == K)
    print('      the kit: %s\'s %s, plugin %r, MIDI device %r, module sound %s' % (kit_owner, kit['label'], kit['plugin'], kit['midiInput'], kit['moduleSound']))
    has_kit_plugin = 'Superior' in (kit['plugin'] or '')
    if has_kit_plugin:
        check('the test band\'s kit has no MIDI device chosen, and is live', kit['midiInput'] == '' and kit['live'])
        check('a kit with its plugin and no MIDI device chosen would not be recorded', (kit_owner, kit['label']) in left_out and not mrow(d, K)['records'])
        want = "%s's %s are not being recorded: no drum kit chosen." % (kit_owner, kit['label'].lower())
        check('...the sentence names it with the marker\'s reason: %r (%r)' % (want, said), want in said)
        check('...its row reads "No drum kit chosen: not being recorded", in orange (%r)' % (lines[K],), lines[K] == ('No drum kit chosen: not being recorded', 'orange'))
        check('...with no R light and no red wash (%r)' % mrow(d, K)['letters'], 'R:' not in mrow(d, K)['letters'] and not mrow(d, K)['wash'])
        lr.cmd(a='midiInput', id=K, device='*', wait=0.3)   # (every MIDI device; a test copy listens to no real one)
        d2, left2, recorded2 = unrecorded()
        check('once a MIDI device is chosen the take would record it: R, the wash, and the sentence no longer names it (%r, %r)' % (d2['notice'], mrow(d2, K)['line']),
              (kit_owner, kit['label']) in recorded2 and mrow(d2, K)['records'] and 'R:on' in mrow(d2, K)['letters'] and mrow(d2, K)['wash']
              and "%s's %s are not being recorded" % (kit_owner, kit['label'].lower()) not in d2['notice']   # (it is listed as silent: a test copy has no MIDI device connected)
              and 'not being recorded' not in mrow(d2, K)['line'])
        check('...and the others left out are still named (%r)' % d2['notice'], "Pat's electric is not being recorded: no input chosen." in d2['notice'])
        lr.cmd(a='midiInput', id=K, device='', wait=0.3)
        d, left_out, recorded = unrecorded()
        check('with the device taken away again it is left out again, the same sentence as before', d['notice'] == said and (kit_owner, kit['label']) in left_out)
    else:
        print('      (no kit plugin in this band: the no-MIDI-device rule is not checked here)')
    run('do stagetab quiet', 'wait 9000')
    check('the list stays: 9 s later and after the help line is cleared', '\n'.join(needs()['list']) == said)
    run('do stagetab pick unrecorded off', 'wait 400')
    d = dump()
    check('at Stop the list says "will not be" instead (%r)' % needs()['list'], needs()['list'] and not any('not being recorded' in t for t in needs()['list']))
    check('at Stop it goes, and the rows read as before (%r)' % mrow(d, PR)['line'], d['notice'] == '' and d['noticeRect'] is None and 'not being recorded' not in mrow(d, PR)['line'])

    # --- Player settings: names
    SR = new[0]['rig'][0]['id']
    run('do stagetab select %d' % SR, 'do stagetab name player Samuel', 'do stagetab name instrument Low end', 'wait 300')
    check('the player name typed in Player settings reaches the engine', owner(S)['name'] == 'Samuel')
    check('the instrument name too (%r)' % rig(SR)['label'], rig(SR)['label'] == 'Low end')
    check('...and the marker follows', marker(dump(), S)['name'] == 'Samuel')

    # --- Player settings: source, plugin
    run('do stagetab select %d' % electric, 'wait 300')
    if not dump()['inspectorShown']: run('do stagetab screen press settings', 'wait 300')
    was_in = rig(electric)['input']
    check('Yash\'s electric has an input to begin with (%s)' % was_in, was_in >= 0)
    run('do stagetab pick input %d No input' % electric, 'wait 300')
    check('Source > No input reaches the engine (%s -> %s)' % (was_in, rig(electric)['input']), rig(electric)['input'] == -1)
    d = dump()
    check('...and the marker says there is no input, in orange (%r)' % (mrow(d, electric)['line'],), mrow(d, electric)['line'] == 'No input chosen' and mrow(d, electric)['dot'] == 'orange')
    src = section(d, 'Input')['rows'][0]
    check('...and Player settings\' Source says the same words (%r)' % src, src == 'Source=No input chosen')
    check('Yash\'s electric keeps its amp plugin (%r) and is live' % rig(electric)['plugin'], rig(electric)['plugin'] != '' and rig(electric)['live'])
    d, left_out, recorded = unrecorded()
    erow = mrow(d, electric)
    check('an instrument with its amp plugin and no input chosen would not be recorded (%s)' % sorted(left_out), ('Yash', 'Electric') in left_out and ('Yash', 'Electric') not in recorded and not erow['records'])
    check('...its row reads "No input chosen: not being recorded", in orange (%r, %s)' % (erow['line'], erow['dot']), (erow['line'], erow['dot']) == ('No input chosen: not being recorded', 'orange'))
    check('...with no R light and no red wash (%r)' % erow['letters'], 'R:' not in erow['letters'] and not erow['wash'])
    check('...and the sentence names it "Yash\'s electric (no input chosen)" (%r)' % d['notice'], "Yash's electric is not being recorded: no input chosen." in d['notice'])
    lr.cmd(a='input', id=electric, ch=was_in, wait=0.3)   # (the copy's device may have fewer inputs than the band's: it gives the nearest it has)
    d2, left2, recorded2 = unrecorded()
    e2 = mrow(d2, electric)
    check('with its input chosen again (%s) the take would record it: R, the wash, and the sentence no longer names it (%r, %r, %r, wash %s)' % (rig(electric)['input'], d2['notice'], e2['line'], e2['letters'], e2['wash']),
          rig(electric)['input'] >= 0 and ('Yash', 'Electric') in recorded2 and e2['records'] and 'R:on' in e2['letters'] and e2['wash']
          and not named(d2['notice'], 'Yash', 'Electric') and 'not being recorded' not in e2['line'] and 'No input' not in e2['line'])
    lr.cmd(a='input', id=electric, ch=-1, wait=0.3)
    d3, left3, recorded3 = unrecorded()
    check('on No input again it is left out again, the same sentence as before', rig(electric)['input'] == -1 and d3['notice'] == d['notice'] and ('Yash', 'Electric') in left3)
    run('do stagetab pick unrecorded off', 'wait 300')
    d = dump()
    check('at Stop its row reads "No input chosen" again (%r)' % mrow(d, electric)['line'], d['notice'] == '' and mrow(d, electric)['line'] == 'No input chosen' and mrow(d, electric)['dot'] == 'orange')
    run('do stagetab live %d' % acoustic, 'wait 500')
    row = mrow(dump(), electric)
    check('on standby, the missing input is grey, not orange (%r, %s)' % (row['line'], row['dot']), not rig(electric)['live'] and row['line'] == 'No input chosen' and row['dot'] == 'grey')
    run('do stagetab live %d' % electric, 'wait 500')
    check('...and orange again once it is live', rig(electric)['live'] and mrow(dump(), electric)['dot'] == 'orange')
    drums = [r for m in dump()['markers'] for r in m['rows'] if (rig(r['id']) or {}).get('type') == 'Drums']
    print('      drums rows:', [(r['line'], r['dot']) for r in drums])
    if drums and any('Superior' in (rig(r['id'])['plugin'] or '') for r in drums):
        check('a kit with no MIDI device reads "No drum kit chosen"', any(r['line'] == 'No drum kit chosen' for r in drums))
    run('do stagetab select %d' % PR, 'do stagetab pick plugin %d Archetype Nolly' % PR, 'wait 500')
    check('Plugin > Archetype Nolly X assigns it', settle(lambda: rig(PR)['plugin'] == 'Archetype Nolly X'))
    check('...and, newly chosen for an instrument with no input yet, the amp starts on the first input (%s)' % rig(PR)['input'], rig(PR)['input'] == 0)
    check('...and, healthy now, the row has no line; its help names the plugin (%r, %r)' % (mrow(dump(), PR)['line'], mrow(dump(), PR)['help']),
          settle(lambda: mrow(dump(), PR)['line'] == '') and 'playing through Archetype Nolly X' in mrow(dump(), PR)['help'])
    d, left_out, recorded = unrecorded()
    said = d['notice']
    check('after Pat gets a plugin the band take would record Pat and the sentence no longer names Pat (%r)' % said, ('Pat', 'Electric') in recorded and not named(said, 'Pat', 'Electric'))
    run('do stagetab pick unrecorded off', 'wait 300')
    amp = next((r for r in section(dump(), 'In the room')['rows'] if r.startswith('Amp shown=')), None)
    check('Player settings names the room\'s amp "Amp shown", following the plugin as "Matches the plugin" (%r)' % amp, amp == 'Amp shown=Matches the plugin')

    # --- level, mute, Hears through, a mix send: set where they live now (the Mixes tab, here through the engine), kept over a restart
    lr.cmd(a='volume', id=SR, db=-9, wait=0.3)
    check('a level set for Samuel\'s bass (%.2f)' % rig(SR)['db'], near(rig(SR)['db'], -9.0))
    run('do stagetab mute %d' % SR, 'wait 300')
    check('M on its marker mutes it', rig(SR)['muted'])
    run('do stagetab pick hears %d 0' % S, 'wait 300')
    check('Hears through reaches the engine (%s)' % owner(S)['mix']['output'], owner(S)['mix']['output'] == 0)
    lr.cmd(a='send', owner=J, id=SR, db=-7, wait=0.3)
    check('a send of Samuel\'s bass in John\'s mix (%.1f)' % sends(J)[SR], near(sends(J)[SR], -7.0))

    # --- scenes
    lev0 = rig(electric)['db']
    run('do stagetab scene new One', 'wait 300')
    check('Save as new makes scene "One", current', dump()['scenes'] == ['One'] and dump()['scene'] == 0)
    def set_level(i, db): lr.cmd(a='volume', id=i, db=db, wait=0.3)
    set_level(electric, -20)
    check('a level changed after the scene (%.1f)' % rig(electric)['db'], near(rig(electric)['db'], -20, 1.0))
    run('do stagetab scene new Two', 'wait 300')
    check('a second scene, Two, becomes current', dump()['scenes'] == ['One', 'Two'] and dump()['scene'] == 1)
    run('do stagetab scene recall 0', 'wait 600')
    check('recall One puts the first level back (%.1f)' % rig(electric)['db'], near(rig(electric)['db'], lev0, 1.0) and dump()['scene'] == 0)
    set_level(electric, -12)
    run('do stagetab scene update', 'wait 300')
    run('do stagetab scene recall 1', 'wait 600', 'do stagetab scene recall 0', 'wait 600')
    check('Update keeps the changed level in One (%.1f)' % rig(electric)['db'], near(rig(electric)['db'], -12, 1.0))
    set_level(electric, -3)
    run('do stagetab scene revert', 'wait 600')
    check('Revert drops an unsaved change (%.1f)' % rig(electric)['db'], near(rig(electric)['db'], -12, 1.0))
    run('do stagetab scene rename 1 Chorus', 'wait 300')
    check('rename (%s)' % dump()['scenes'], dump()['scenes'] == ['One', 'Chorus'])
    run('do stagetab scene move 1 -1', 'wait 300')
    check('move earlier reorders (%s)' % dump()['scenes'], dump()['scenes'] == ['Chorus', 'One'])
    run('do stagetab scene delete 0', 'wait 300')
    check('delete removes it (%s)' % dump()['scenes'], dump()['scenes'] == ['One'])
    run('do stagetab popover on', 'wait 600')
    d = dump()
    check('the setlist popover always has Update, "Save as new..." and "Back to saved" (%s)' % d.get('popoverButtons'),
          d['popover'] and d['popoverButtons'][:2] == ['Update', 'Save as new...'] and 'Back to saved' in d['popoverButtons'] and 'Revert' not in d['popoverButtons'])
    run('do stagetab popover off', 'wait 300')
    check('...and closes', not dump()['popover'])

    # --- while a take is recorded, which instrument is live cannot change: not from the live light (drawn disabled),
    #     not from Player settings (State, the list's word), not from a phone
    lr.cmd(a='countIn', bars=0, wait=0.3)
    lr.studio('new', name='Guard %d' % (time.time() % 100000), wait=1.0)
    run('do stagetab select %d' % electric, 'wait 200')
    lr.cmd(a='bandRecord', wait=1.5)
    recording = state()['band']['recording'] or state()['studio']['recording']
    check('a take is being recorded (in the silent test copy) (%s)' % recording, recording)
    if recording:
        d = dump()
        print('      live light while recording:', mrow(d, acoustic).get('liveEnabled'), mrow(d, acoustic).get('liveHelp'))
        check('...the live lights are drawn disabled, their help says why (%s, %r)' % (mrow(d, acoustic).get('liveEnabled'), mrow(d, acoustic).get('liveHelp')),
              mrow(d, acoustic).get('liveEnabled') is False and mrow(d, electric).get('liveEnabled') is False and 'Stop' in (mrow(d, acoustic).get('liveHelp') or ''))
        run('do stagetab live %d' % acoustic, 'wait 400')
        d = dump()
        check('...a click on a standby light is refused and says why (%r)' % d['said'], not rig(acoustic)['live'] and rig(electric)['live'] and d['said'] == 'Not while recording: press Stop first.')
        run('do stagetab say', 'do stagetab state %d standby' % electric, 'wait 400')
        check('...State is refused too (%r)' % dump()['said'], rig(electric)['live'] and dump()['said'] == 'Not while recording: press Stop first.')
        run('do stagetab liststate %d' % acoustic, 'wait 400')
        check('...and the list\'s word', rig(electric)['live'] and not rig(acoustic)['live'])
        lr.cmd(a='live', owner=Y, id=acoustic, wait=0.6)
        check('...and a phone\'s Live button (the /cmd "live")', rig(electric)['live'] and not rig(acoustic)['live'])
        lr.cmd(a='live', owner=Y, id=-1, wait=0.6)
        check('...even "nothing live" from a phone', rig(electric)['live'])
    lr.cmd(a='bandStop', wait=2.5)
    check('Stop: the take ends (%s)' % state()['band']['recording'], not state()['band']['recording'])
    d = dump()
    check('...the live lights are enabled again', mrow(d, acoustic).get('liveEnabled') is True)
    lr.cmd(a='live', owner=Y, id=acoustic, wait=0.6)
    check('...and a phone can switch again', rig(acoustic)['live'] and not rig(electric)['live'])
    lr.cmd(a='live', owner=Y, id=electric, wait=0.6)

    # --- selection, Stage <-> Mixes; the tab and Cmd 2 always show the Main mix
    run('do stagetab select %d' % electric, 'do tab mixer', 'wait 400', 'do mixertab dump %s/mixer.json' % DRIVE)
    mx = json.load(open(DRIVE + '/mixer.json'))
    check('Stage -> Mixes: the same channel is selected, on the Main mix (%s, %s)' % (mx.get('selected'), mx['mix']), mx.get('selected') == electric and mx['mix'] == 0)
    run('do mixertab select %d' % PR, 'do tab stage', 'wait 400')
    d = dump()
    check('Mixes -> Stage: and back, their screen open on it', d['selected'] == PR and d['screen']['open'])
    run('do stagetab key escape', 'wait 700', 'do tab mixer', 'wait 300', 'do tab stage', 'wait 300')
    d = dump()
    check('the whole room, to Mixes and back: still the whole room (%s, %s)' % (d['selected'], d['inspectorShown']), d['selected'] == 0 and not d['inspectorShown'])
    time.sleep(1.5)   # (saved)
finally:
    lr.stop()
check('the copy saved and exited', not alive(pid))

# ============================================================ the same band, after a restart
start_copy()
pid = int(open(lr.WORK + '/pid').read())
try:
    check('restart: Samuel is still named so', owner(S) is not None and owner(S)['name'] == 'Samuel')
    check('restart: the instrument name (%r)' % rig(SR)['label'], rig(SR)['label'] == 'Low end')
    check('restart: the level (%.2f) and the mute' % rig(SR)['db'], near(rig(SR)['db'], -9.0) and rig(SR)['muted'])
    check('restart: Hears through (%s)' % owner(S)['mix']['output'], owner(S)['mix']['output'] == 0)
    check('restart: the mix send for John (%.1f)' % sends(J)[SR], near(sends(J)[SR], -7.0))
    check('restart: the source taken from Yash\'s electric stays taken (input is %s)' % rig(electric)['input'], rig(electric)['input'] == -1)
    check('restart: Pat\'s plugin (%r)' % rig(PR)['plugin'], settle(lambda: rig(PR)['plugin'] == 'Archetype Nolly X'))
    check('restart: Pat has no headphone output', owner(P)['mix']['output'] == -1)
    run('do tab stage', 'wait 500')
    d = dump()
    check('restart: scene "One" is there; nobody selected and Player settings closed, as the app always opens (%s, %s)' % (d['selected'], d['inspectorShown']),
          d['scenes'] == ['One'] and d['selected'] == 0 and not d['inspectorShown'])

    # --- a scene that has to load the plugin again puts "No input" back too (the plugin taken off, then the scene recalled)
    amp = rig(electric)['plugin']
    run('do stagetab pick plugin %d No plugin' % electric, 'wait 400')
    check('Yash\'s electric has its plugin (%r) taken off' % amp, amp != '' and rig(electric)['plugin'] == '')
    run('do stagetab scene recall 0', 'wait 600')
    check('recall One loads the plugin again', settle(lambda: rig(electric)['plugin'] == amp))
    check('...and the electric still has no input (%s)' % rig(electric)['input'], rig(electric)['input'] == -1)

    # --- Remove
    run('do stagetab select %d' % SR, 'do stagetab remove %d' % S, 'wait 400')
    check('Remove... asks first: Samuel is still there', owner(S) is not None)
    run('do stagetab windowkey escape', 'wait 300')
    check('...and Cancel leaves them there', owner(S) is not None)
    run('do stagetab remove %d now' % S, 'wait 600')
    st = state()
    check('the confirm\'s Remove removes the player and the instrument', owner(S) is None and not any(r['id'] == SR for m in st['members'] for r in m['rig']))
    check('...and every send to them from every mix', all(SR not in sends(m['id']) for m in st['members']))
    d = dump()
    check('...the Stage has no marker for them and shows the whole room (%s), no crash' % d['selected'], not any(m['player'] == S for m in d['markers']) and d['selected'] == 0 and alive(pid))
    check('...the others are untouched', owner(P) is not None and owner(Y) is not None and owner(J) is not None and rig(PR)['plugin'] == 'Archetype Nolly X')
    run('do stagetab add 3 to %d' % J, 'wait 500')
    keys = next(r['id'] for r in owner(J)['rig'] if r['label'] == 'Keys')
    check('an instrument added to John (id %s) gets a row on his marker' % keys, any(r['id'] == keys for r in marker(dump(), J)['rows']))
    n = len(owner(J)['rig'])
    run('do stagetab remove %d now' % keys, 'wait 500')
    check('removing just the instrument leaves John and the rest of his rig (%d -> %d)' % (n, len(owner(J)['rig'])), owner(J) is not None and len(owner(J)['rig']) == n - 1 and not any(keys in sends(m['id']) for m in state()['members']))
    run('do stagetab remove 999999 now', 'wait 200')
    check('removing something that is not there does nothing', alive(pid) and len(state()['members']) == 4)

    # --- a player with no mix of their own (the ninth: there are eight mixes) has no Mix link
    for i in range(12):
        if not all(m['mix']['available'] for m in state()['members']): break
        run('do stagetab sheet on', 'wait 900', 'do stagetab sheet tile 1', 'do stagetab sheet name Extra%d' % i, 'do stagetab sheet add', 'wait 700')
    nomix = [m['id'] for m in state()['members'] if not m['mix']['available']]
    d = dump()
    check('a player with no mix of their own (%s) has no Mix link; the others have one' % nomix,
          nomix and all(marker(d, i)['mixLink'] == '' for i in nomix) and all(m['mixLink'] == 'Mix' for m in d['markers'] if m['player'] not in nomix))
    if nomix:
        check('...and asking for it there does nothing', not run('do stagetab mixlink %d' % nomix[0]) and alive(pid))
finally:
    lr.stop()

# ============================================================ a band whose only instrument is a kit with no MIDI device
# (the take leaves such a kit out, so Record take refuses: it says why, not "nobody in the band"; then an amp with no input beside it)
lr.fresh_band()
tree = ET.parse(lr.DATA + '/session.xml'); root = tree.getroot()
drummer = next((m for m in root.findall('Member') if m.get('type') == '0' and 'Superior' in ((m.find('PLUGIN').get('name', '') if m.find('PLUGIN') is not None else ''))), None)
if drummer is None:
    print('      (no kit plugin in this band: the "Nothing can be recorded yet" refusal is not checked here)')
else:
    for m in root.findall('Member'):
        if m is not drummer: root.remove(m)
    drummer.attrib.pop('midiInput', None)
    tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
    start_copy()
    pid = int(open(lr.WORK + '/pid').read())
    try:
        run('do tab stage', 'wait 600')
        members = state()['members']
        kit = next((r for m in members for r in m['rig'] if 'Superior' in (r.get('plugin') or '')), None)
        print('      the band: %s' % [(m['name'], [(r['label'], r['plugin'], r['midiInput'], r['input']) for r in m['rig']]) for m in members])
        check('the band is one player whose only instrument is the kit, with no MIDI device chosen', len(members) == 1 and kit is not None and kit['midiInput'] == '' and len(members[0]['rig']) == 1)
        def taking(): return {k: state()['studio'][k] for k in ('recording', 'recordingBand', 'countingIn', 'rolling', 'tracks', 'bandTakes', 'takeName')}
        rec0 = taking()
        run('do stagetab windowkey R', 'wait 1500')
        said = state()['studio']['message']
        want = "Nothing can be recorded yet: %s's %s (no drum kit chosen)." % (members[0]['name'], kit['label'].lower())
        check('Record take refuses and says why: %r (%r)' % (want, said), said == want)
        check('...and nothing was recorded, counted in or made', taking() == rec0 and not rec0['recording'] and not rec0['countingIn'])
        # a bass with its amp plugin and no input chosen joins the band: it is left out too, and the refusal names both
        run('do stagetab sheet on', 'wait 900', 'do stagetab sheet tile 3', 'do stagetab sheet name Sam', 'do stagetab sheet sound Darkglass', 'wait 200', 'do stagetab sheet add', 'wait 900')
        sam = next((m for m in state()['members'] if m['name'] == 'Sam'), None)
        check('Sam is added with a bass on its amp plugin (%r)' % (sam and sam['rig'][0]['plugin']), sam is not None and 'Darkglass' in sam['rig'][0]['plugin'] and sam['rig'][0]['live'])
        if sam is not None:
            SB = sam['rig'][0]['id']
            print('      Sam\'s bass as added: input %s' % rig(SB)['input'])
            lr.cmd(a='input', id=SB, ch=-1, wait=0.4)
            check('...and no input chosen (%s)' % rig(SB)['input'], rig(SB)['input'] == -1)
            brow = mrow(dump(), SB)
            check('its row reads "No input chosen", in orange (%r, %s)' % (brow['line'], brow['dot']), (brow['line'], brow['dot']) == ('No input chosen', 'orange'))
            rec1 = taking()
            run('do stagetab windowkey R', 'wait 1500')
            said = state()['studio']['message']
            want = "Nothing can be recorded yet: %s's %s (no drum kit chosen), Sam's %s (no input chosen)." % (members[0]['name'], kit['label'].lower(), rig(SB)['label'].lower())
            check('Record take refuses and names both, each with its row\'s reason: %r (%r)' % (want, said), said == want)
            check('...and nothing was recorded, counted in or made', taking() == rec1 and not rec1['recording'] and not rec1['countingIn'])
    finally:
        lr.stop()

# ============================================================ an empty band
lr.fresh_band()
tree = ET.parse(lr.DATA + '/session.xml'); root = tree.getroot()
for m in root.findall('Member'): root.remove(m)
tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
start_copy(wait_for_band=False)
pid = int(open(lr.WORK + '/pid').read())
try:
    run('do tab stage', 'wait 600')
    d = dump()
    by = {i['name']: i for i in d['toolbar']}
    print('      toolbar:', {k: v['enabled'] for k, v in by.items()})
    check('an empty band shows the empty card and no Player settings', d['emptyCard'] and not d['inspectorShown'])
    check('Add player is there and enabled; the scene arrows are disabled (%s)' % {k: v['enabled'] for k, v in by.items()},
          any(k.startswith('Add player') or k.startswith('+') for k in by) and all(v['enabled'] for k, v in by.items() if k.startswith('Add player') or k.startswith('+'))
          and not any(v['enabled'] for k, v in by.items() if 'revious' in k or k.startswith('Next')))
    def taking(): return {k: state()['studio'][k] for k in ('recording', 'recordingBand', 'countingIn', 'rolling', 'tracks', 'bandTakes', 'takeName')}
    rec0 = taking()
    run('do stagetab windowkey R', 'wait 1500')
    s1 = state()
    check('Record take does nothing with no band (R: nothing recording, counting in or made)', not s1['members'] and taking() == rec0 and not rec0['recording'] and not rec0['countingIn'])
    run('do stagetab sheet on', 'wait 900', 'do stagetab sheet tile 2', 'do stagetab sheet name Quinn', 'do stagetab sheet add', 'wait 800')
    d = dump()
    q = state()['members']
    check('the first player, added from the empty Stage: their screen open (%s)' % [m['name'] for m in q], len(q) == 1 and q[0]['name'] == 'Quinn' and d['selected'] == q[0]['id'] and d['screen']['open'] and not d['emptyCard'])
    check('...an acoustic guitar is what the tile made', q and q[0]['what'] == 'Guitar' and q[0]['rig'][0]['label'] == 'Acoustic')
finally:
    lr.stop()

for _ in range(20):
    out = subprocess.run(['ps', '-axo', 'pid,command'], capture_output=True, text=True).stdout
    left = [l for l in out.splitlines() if l.strip().split(' ', 1)[-1].startswith(lr.APP)]
    if not left: break
    time.sleep(0.5)
check('no test copy is left running %r' % left, not left)
print('checks failed: %d' % len(failures))
sys.exit(1 if failures else 0)
