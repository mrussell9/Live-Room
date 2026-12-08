# The Stage tab (redesign stage 3), behaviour: what Tests/stage_shots.py (pictures, a first set of checks) does not cover.
# Perform / Edit and the lock on a marker, M, the live light in each mode, the Add player sheet reaching the engine, the
# inspector's edits reaching the engine and surviving a restart, Remove (the confirm's action), scenes, Record take with no
# band, Record take refusing a band whose only instruments are a kit with no MIDI device and an amp with no input ("Nothing can be
# recorded yet: ..."), and the "Not being recorded" sentence (a kit with no MIDI device chosen and an amp with no input chosen among
# those left out), the selection going to the Mixes tab and back, the "Mix" link on a marker (the Mixes tab on that player's mix, in
# Perform and Edit, nothing else changed; none on a player with no mix of their own), the tab's name. Silent test copy, its own data
# folder (Tests/lr.py); never the real app. Nothing here records or makes sound. Drives the panel through
# `do stagetab ...` (StagePanel::test, reached from Source/Studio/StudioTest.cpp).
#   python3 Tests/stage_tab.py
import json, os, re, shutil, subprocess, sys, time
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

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
    open(DRIVE + '/run.txt', 'w').write('\n'.join(lines) + '\n')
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
    check('the band has Yash with a live electric and a standby acoustic (%s, %s)' % (electric, acoustic), not rig(acoustic)['live'] and rig(electric)['live'])

    # --- Perform and Edit: dragging gear
    check('the Stage opens in Perform', d['mode'] == 'perform')
    p0 = marker(d, Y); x0, y0 = p0['posX'], p0['posY']
    run('do stagetab drag %d 70 40' % Y, 'wait 200')
    p1 = marker(dump(), Y)
    check('Perform: dragging a player\'s gear does not move them (%.3f,%.3f -> %.3f,%.3f)' % (x0, y0, p1['posX'], p1['posY']), near(p1['posX'], x0, 1e-4) and near(p1['posY'], y0, 1e-4))
    run('do stagetab key P', 'wait 200')
    check('P goes to Edit', dump()['mode'] == 'edit')
    run('do stagetab drag %d 70 40' % Y, 'wait 200')
    p2 = marker(dump(), Y)
    check('Edit: the same drag moves them (%.3f,%.3f -> %.3f,%.3f)' % (p1['posX'], p1['posY'], p2['posX'], p2['posY']), abs(p2['posX'] - x0) > 0.005 or abs(p2['posY'] - y0) > 0.005)
    run('do stagetab drag %d -70 -40' % Y, 'wait 200', 'do stagetab key escape', 'wait 200')
    check('Escape goes back to Perform', dump()['mode'] == 'perform')

    # --- the lock on a marker's level
    d = dump()
    check('Perform: Lock levels is on and every marker fader is locked', d['lock'] and all(r['locked'] for m in d['markers'] for r in m['rows'] if r['fader'] is not None))
    db = rig(electric)['db']
    run('do stagetab fader %d %.1f' % (electric, db - 8), 'wait 300')
    d = dump()
    check('Perform, locked: a fader drag leaves the level (%.2f -> %.2f)' % (db, rig(electric)['db']), near(rig(electric)['db'], db))
    check('...and the help line says why (%r)' % d['said'], d['said'].startswith('Levels are locked while you perform'))
    check('...and that players keep their own levels on their phone', 'their own levels from their phone' in d['said'])
    fh = mrow(d, electric)['faderHelp']
    check('the marker fader\'s help: the Main mix only, headphones are set per mix (%r)' % fh, fh.startswith('Level in the Main mix') and "Headphones are set in each player's mix" in fh and 'every mix' not in fh)
    run('do stagetab wheel %d' % electric, 'do stagetab doubleclick %d' % electric, 'wait 200')
    check('...and neither does the wheel or a double-click', near(rig(electric)['db'], db))
    run('do stagetab mute %d' % electric, 'wait 200')
    check('M mutes in Perform even though levels are locked', rig(electric)['muted'])
    check('...and the marker row shows it', 'M:on' in mrow(dump(), electric)['letters'])
    run('do stagetab mute %d' % electric, 'wait 200')
    check('M again unmutes', not rig(electric)['muted'])
    run('do stagetab lock off', 'wait 200')
    check('View > Lock levels off: the faders unlock in Perform', not any(r['locked'] for m in dump()['markers'] for r in m['rows']))
    run('do stagetab fader %d %.1f' % (electric, db - 8), 'wait 300')
    check('...and a drag moves the level (%.2f -> %.2f)' % (db, rig(electric)['db']), near(rig(electric)['db'], db - 8, 1.0))
    run('do stagetab fader %d %.1f' % (electric, db), 'do stagetab lock on', 'wait 300')
    check('level put back', near(rig(electric)['db'], db, 1.0))

    # --- the live light
    run('do stagetab live %d' % electric, 'wait 400')
    d = dump()
    check('Perform: the live light on a live instrument leaves it live and says so (%r)' % d['said'], rig(electric)['live'] and d['said'].startswith('Already live'))
    run('do stagetab key P', 'wait 200')
    d = dump()
    check('going to Edit clears that Perform message (%r)' % d['said'], d['mode'] == 'edit' and d['said'] == '')
    run('do stagetab key escape', 'wait 200')
    run('do stagetab live %d' % acoustic, 'wait 500')
    check('Perform: the light on a standby instrument makes it live, the other goes to standby', rig(acoustic)['live'] and not rig(electric)['live'])
    run('do stagetab live %d' % electric, 'wait 500')
    check('...and back', rig(electric)['live'] and not rig(acoustic)['live'])
    run('do stagetab key P', 'wait 200', 'do stagetab live %d' % electric, 'wait 500')
    check('Edit: a click on a live light puts it on standby', not rig(electric)['live'] and not rig(acoustic)['live'])
    run('do stagetab live %d' % electric, 'wait 500')
    check('Edit: a click on a standby light makes it live again', rig(electric)['live'])
    vocal = next(r['id'] for r in yash['rig'] if r['label'] == 'Vocals')
    run('do stagetab live %d' % vocal, 'wait 300')
    check('a microphone has no standby: its light does nothing', rig(vocal)['live'])

    # --- the Add player sheet reaches the engine
    before_ids = {m['id'] for m in state()['members']}
    run('do stagetab sheet on', 'do stagetab sheet tile 3', 'do stagetab sheet name Sam', 'do stagetab sheet sound Darkglass', 'wait 200')
    ss = dump()['sheetState']
    check('the sheet: Input starts on "Choose later", the phone box reads as a sentence (%r, %r)' % (ss['input'], ss['code']), ss['input'] == 'Choose later' and ss['code'] == 'Show the code for their phone (their own mix)')
    check('...Hears through offers "Nowhere yet", never "Off" (%s)' % ss['hearsItems'], ss['hearsItems'][0].startswith('Nowhere yet') and 'Off' not in ss['hearsItems'])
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
    check('...the Stage is in Edit, Sam is selected and the inspector is open', d['mode'] == 'edit' and d['selected'] == S and d['inspectorShown'] and d['inspector']['player'] == S and not d['sheet'])
    check('Sam is on the Stage as a marker', any(m['player'] == S for m in d['markers']))

    run('do stagetab sheet on', 'do stagetab sheet tile 1', 'do stagetab sheet name Pat', 'do stagetab sheet sound No sound', 'do stagetab sheet hears Nowhere yet', 'wait 200', 'do stagetab sheet add', 'wait 600')
    pat = next(m for m in state()['members'] if m['id'] not in before_ids and m['id'] != S)
    P = pat['id']; PR = pat['rig'][0]['id']
    check('Pat: an electric with no sound and no headphone output (%r, %s)' % (pat['rig'][0]['plugin'], pat['mix']['output']), pat['name'] == 'Pat' and pat['rig'][0]['plugin'] == '' and pat['mix']['output'] == -1)
    row = mrow(dump(), PR)
    check('Pat\'s marker says what is missing (%r)' % row['line'], 'No sound' in row['line'] or 'No input' in row['line'])
    d = dump()
    check('Pat hears nothing: the marker says so under the name (%r)' % marker(d, P)['hearsNothing'], marker(d, P)['hearsNothing'] == 'No headphones chosen')
    check('...and no one with an output has that line', all(m['hearsNothing'] == '' for m in d['markers'] if m['player'] != P and owner(m['player'])['mix']['output'] >= 0))
    run('do stagetab key escape', 'wait 200', 'do stagetab hearsline %d' % P, 'wait 700')
    d = dump()
    hrow = next((r for r in section(d, 'Output to mixes')['rows'] if r.startswith('Hears through=')), '') if d.get('inspector') else ''
    check('clicking it in Perform: Edit, Pat selected, the inspector open at Hears through, "Nowhere yet" (%s, %s, %r)' % (d['mode'], d['selected'], hrow),
          d['mode'] == 'edit' and d['selected'] == P and d['inspectorShown'] and hrow == 'Hears through=Nowhere yet')
    run('do stagetab quiet', 'wait 200')
    check('...and nothing was chosen for Pat (%s)' % owner(P)['mix']['output'], owner(P)['mix']['output'] == -1)
    # --- the Mix link on a marker: the Mixes tab on that player's mix, in Perform and in Edit; nothing else changes
    def levels():
        st = state()
        return ({r['id']: (round(r['db'], 2), r['muted'], r['live'], r['input']) for m in st['members'] for r in m['rig']},
                {m['id']: (m['mix']['output'], round(m['mix'].get('db', 0), 2), {x['id']: round(x['db'], 2) for x in m['mix']['sends']}) for m in st['members']})
    def mixes_tab():
        f = DRIVE + '/mixer.json'
        if os.path.exists(f): os.remove(f)
        run('do mixertab dump ' + f)   # (shows the Mixes tab on the Main mix only if it was not already showing)
        return json.load(open(f))
    run('do mixertab mix 0', 'do tab stage', 'do stagetab mode perform', 'do stagetab select %d' % electric, 'do stagetab quiet', 'wait 300')
    d = dump()
    avail = {m['id']: m['mix']['available'] for m in state()['members']}
    check('Perform: every player with a mix of their own has "Mix" in the marker header, the others none (%s)' % [(m['name'], m['mixLink']) for m in d['markers']],
          all((m['mixLink'] == 'Mix') == bool(avail.get(m['player'])) for m in d['markers']))
    mj = marker(d, J)
    check('...inside the header, clear of the name\'s start (%s in %s)' % (mj['mixLinkRect'], mj['rect']),
          mj['mixLinkRect']['y'] >= mj['rect']['y'] and mj['mixLinkRect']['y'] + mj['mixLinkRect']['h'] <= mj['rect']['y'] + 24
          and mj['mixLinkRect']['x'] + mj['mixLinkRect']['w'] <= mj['rect']['x'] + mj['rect']['w'] and mj['nameRoom'] >= mj['nameWidth'])
    check('...its help says what it opens and that nothing changes (%r)' % mj['mixLinkHelp'],
          mj['mixLinkHelp'].startswith('What John hears in their headphones. Opens John\'s mix in the Mixes tab') and 'nothing changes' in mj['mixLinkHelp'])
    lv0, sel0 = levels(), d['selected']
    run('do stagetab mixlink %d' % J, 'wait 500')
    mx = mixes_tab()
    check('Perform: the link opens the Mixes tab on John\'s mix (%s, %r)' % (mx['mix'], mx['mixName']), mx['mix'] == J and mx['mixName'] == "John's mix")
    check('...with the Stage\'s selection handed over as for the tab, not John (%s)' % mx.get('selected'), mx.get('selected') == electric)
    w = DRIVE + '/window.json'
    run('do mixertab windowdump ' + w)
    win = json.load(open(w))
    check('the tab is called Mixes and is the one shown (%s)' % [(t['text'], t['on']) for t in win['tabs']], [t['text'] for t in win['tabs']] == ['Stage', 'Mixes', 'Studio'] and win['tabs'][1]['on'])
    run('do tab stage', 'wait 300')
    d = dump()
    check('...back on the Stage: still Perform, the lock on, the same selection (%s, %s, %s)' % (d['mode'], d['lock'], d['selected']), d['mode'] == 'perform' and d['lock'] and d['selected'] == sel0)
    check('...and no level, mute, live, input, send or output changed', levels() == lv0)

    run('do mixertab mix 0', 'do tab stage', 'do stagetab mode edit', 'do stagetab select %d' % electric, 'do stagetab quiet', 'wait 300')
    d = dump()
    mp = marker(d, P)
    check('Edit: Pat (hearing nothing) has the link beside the +, and the Hears nothing line (%r, %r)' % (mp['mixLink'], mp['hearsNothing']),
          mp['mixLink'] == 'Mix' and mp['plus'] and mp['hearsNothing'] != '')
    check('...its help names the marker\'s "No headphones chosen" line, not "below" (%r)' % mp['mixLinkHelp'],
          'Pat hears nothing yet: click "No headphones chosen" on this marker to choose where they hear.' in mp['mixLinkHelp'] and 'below' not in mp['mixLinkHelp'])
    check('...and the link is orange while Pat hears nothing; nobody else\'s is (%s)' % [(m['name'], m['mixLinkWarn']) for m in d['markers']],
          mp['mixLinkWarn'] and not any(m['mixLinkWarn'] for m in d['markers'] if m['player'] != P))
    lv0, sel0 = levels(), d['selected']
    run('do stagetab mixlink %d' % P, 'wait 500')
    mx = mixes_tab()
    check('Edit: the link opens the Mixes tab on Pat\'s mix (%s)' % mx['mix'], mx['mix'] == P)
    run('do tab stage', 'wait 300')
    d = dump()
    check('...back on the Stage: still Edit, the selection not moved to Pat (%s, %s)' % (d['mode'], d['selected']), d['mode'] == 'edit' and d['selected'] == sel0)
    check('...and no level, mute, live, input, send or output changed; Pat still hears nothing', levels() == lv0 and owner(P)['mix']['output'] == -1)
    run('do stagetab mode perform', 'wait 200')

    run('do stagetab sheet on', 'wait 100', 'do stagetab sheet off', 'wait 300')
    check('opening the sheet and cancelling adds no one', len(state()['members']) == len(before_ids) + 2)

    # --- while a take is recorded: who is left out (shown as while recording, without recording: pick unrecorded on)
    # (Pat has no input and no sound; Yash's microphone has no input in a test copy)
    def unrecorded():
        run('do stagetab pick unrecorded on', 'wait 300')
        d = dump()
        left_out = {(owner(m['player'])['name'], rig(r['id'])['label']) for m in d['markers'] for r in m['rows'] if not r['standby'] and not r['records']}
        recorded = {(owner(m['player'])['name'], rig(r['id'])['label']) for m in d['markers'] for r in m['rows'] if r['records']}
        return d, left_out, recorded
    named = lambda said, who, lab: ("%s's %s" % (who, lab.lower())) in said
    d, left_out, recorded = unrecorded()
    said = d['notice']
    check('Studio would leave out Pat\'s electric (%s)' % sorted(left_out), ('Pat', 'Electric') in left_out)
    check('one sentence on the Stage names every one of them (%r)' % said, said.startswith('Not being recorded: ') and all(named(said, w, l) for w, l in left_out) and said.endswith('.') and d['noticeRect'] is not None)
    check('...and none that would be recorded (%s)' % sorted(recorded), not any(named(said, w, l) for w, l in recorded))
    check('...with the reason the marker gives: "Pat\'s electric (no input chosen)"', "Pat's electric (no input chosen)" in said)
    check('...a standby instrument is not named (Yash\'s acoustic)', not named(said, 'Yash', 'Acoustic'))
    lines = {r['id']: (r['line'], r['dot']) for m in d['markers'] for r in m['rows']}
    check('...and each left-out row says it is not being recorded, in orange (%r)' % (lines[PR],), lines[PR] == ('No input chosen: not being recorded', 'orange'))
    check('...the recorded rows have the red wash and no such line', all(r['wash'] and 'not being recorded' not in r['line'] for m in d['markers'] for r in m['rows'] if r['records'] and not r['standby']))
    check('...and the left-out rows have no R light and no red wash', not any(r['wash'] or 'R:' in r['letters'] for m in d['markers'] for r in m['rows'] if not r['records']))
    # a drum kit with its plugin and no MIDI device chosen is played by nothing: the take leaves it out (no silent track)
    K = lr.DRUMS
    kit = rig(K)
    kit_owner = next(owner(m['player'])['name'] for m in d['markers'] for r in m['rows'] if r['id'] == K)
    print('      the kit: %s\'s %s, plugin %r, MIDI device %r, module sound %s' % (kit_owner, kit['label'], kit['plugin'], kit['midiInput'], kit['moduleSound']))
    has_kit_plugin = 'Superior' in (kit['plugin'] or '')
    if has_kit_plugin:
        check('the test band\'s kit has no MIDI device chosen, and is live', kit['midiInput'] == '' and kit['live'])
        check('a kit with its plugin and no MIDI device chosen would not be recorded', (kit_owner, kit['label']) in left_out and not mrow(d, K)['records'])
        want = "%s's %s (no drum kit chosen)" % (kit_owner, kit['label'].lower())
        check('...the sentence names it with the marker\'s reason: %r (%r)' % (want, said), want in said)
        check('...its row reads "No drum kit chosen: not being recorded", in orange (%r)' % (lines[K],), lines[K] == ('No drum kit chosen: not being recorded', 'orange'))
        check('...with no R light and no red wash (%r)' % mrow(d, K)['letters'], 'R:' not in mrow(d, K)['letters'] and not mrow(d, K)['wash'])
        lr.cmd(a='midiInput', id=K, device='*', wait=0.3)   # (every MIDI device; a test copy listens to no real one)
        d2, left2, recorded2 = unrecorded()
        check('once a MIDI device is chosen the take would record it: R, the wash, and the sentence no longer names it (%r, %r)' % (d2['notice'], mrow(d2, K)['line']),
              (kit_owner, kit['label']) in recorded2 and mrow(d2, K)['records'] and 'R:on' in mrow(d2, K)['letters'] and mrow(d2, K)['wash']
              and not named(d2['notice'], kit_owner, kit['label']) and 'not being recorded' not in mrow(d2, K)['line'])
        check('...and the others left out are still named (%r)' % d2['notice'], "Pat's electric (no input chosen)" in d2['notice'])
        lr.cmd(a='midiInput', id=K, device='', wait=0.3)
        d, left_out, recorded = unrecorded()
        check('with the device taken away again it is left out again, the same sentence as before', d['notice'] == said and (kit_owner, kit['label']) in left_out)
    else:
        print('      (no kit plugin in this band: the no-MIDI-device rule is not checked here)')
    run('do stagetab quiet', 'wait 9000')
    d = dump()
    check('the sentence stays: 9 s later and after the help line is cleared (%r)' % d['notice'], d['notice'] == said)
    run('do stagetab mode edit', 'wait 200', 'do stagetab mode perform', 'wait 200')
    check('...and across Perform / Edit', dump()['notice'] == said)
    run('do stagetab pick unrecorded off', 'do stagetab mode edit', 'wait 400')
    d = dump()
    check('at Stop it goes, and the rows read as before (%r)' % mrow(d, PR)['line'], d['notice'] == '' and d['noticeRect'] is None and 'not being recorded' not in mrow(d, PR)['line'])

    # --- the inspector: names
    SR = new[0]['rig'][0]['id']
    run('do stagetab select %d' % SR, 'do stagetab name player Samuel', 'do stagetab name instrument Low end', 'wait 300')
    check('the player name typed in the inspector reaches the engine', owner(S)['name'] == 'Samuel')
    check('the instrument name too (%r)' % rig(SR)['label'], rig(SR)['label'] == 'Low end')
    check('...and the marker follows', marker(dump(), S)['name'] == 'Samuel')

    # --- the inspector: source, plugin
    run('do stagetab select %d' % electric, 'wait 300')
    was_in = rig(electric)['input']
    check('Yash\'s electric has an input to begin with (%s)' % was_in, was_in >= 0)
    run('do stagetab pick input %d No input' % electric, 'wait 300')
    check('Source > No input reaches the engine (%s -> %s)' % (was_in, rig(electric)['input']), rig(electric)['input'] == -1)
    d = dump()
    check('...and the marker says there is no input, in orange (%r)' % (mrow(d, electric)['line'],), mrow(d, electric)['line'] == 'No input chosen' and mrow(d, electric)['dot'] == 'orange')
    src = section(d, 'Input')['rows'][0]
    check('...and the inspector\'s Source says the same words (%r)' % src, src == 'Source=No input chosen')
    # an amp with nothing plugged into it: an instrument with its amp or effect plugin and no input chosen is left out of a
    # take, like any other instrument with no input (no silent track)
    check('Yash\'s electric keeps its amp plugin (%r) and is live' % rig(electric)['plugin'], rig(electric)['plugin'] != '' and rig(electric)['live'])
    d, left_out, recorded = unrecorded()
    erow = mrow(d, electric)
    check('an instrument with its amp plugin and no input chosen would not be recorded (%s)' % sorted(left_out), ('Yash', 'Electric') in left_out and ('Yash', 'Electric') not in recorded and not erow['records'])
    check('...its row reads "No input chosen: not being recorded", in orange (%r, %s)' % (erow['line'], erow['dot']), (erow['line'], erow['dot']) == ('No input chosen: not being recorded', 'orange'))
    check('...with no R light and no red wash (%r)' % erow['letters'], 'R:' not in erow['letters'] and not erow['wash'])
    check('...and the sentence names it "Yash\'s electric (no input chosen)" (%r)' % d['notice'], "Yash's electric (no input chosen)" in d['notice'])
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
    check('...and the sound line reads the plugin (%r)' % mrow(dump(), PR)['line'], 'Nolly' in mrow(dump(), PR)['line'])

    d, left_out, recorded = unrecorded()
    said = d['notice']
    check('after Pat gets a plugin the band take would record Pat and the sentence no longer names Pat (%r)' % said, ('Pat', 'Electric') in recorded and not named(said, 'Pat', 'Electric'))
    run('do stagetab pick unrecorded off', 'wait 300')
    ins = dump()['inspector']
    amp = next((r for r in section(dump(), 'Sound')['rows'] if r.startswith('Amp shown=')), None)
    check('the inspector names the room\'s amp "Amp shown", following the plugin as "Matches the plugin" (%r)' % amp, amp == 'Amp shown=Matches the plugin')

    # --- level, mute, Hears through, a mix send
    run('do stagetab select %d' % SR, 'wait 300')
    d = dump()
    print('      sections:', json.dumps(d['inspector']['sections']))
    lv = section(d, 'Level')
    check('the Level section\'s first row is "Main mix", not "Level" (%s)' % lv['rows'][0], lv['rows'][0].startswith('Main mix='))
    check('...and its help says it does not change anyone\'s headphones (%r)' % lv['helps'][0], 'Main mix' in lv['helps'][0] and "does not change anyone's headphones" in lv['helps'][0])
    om = section(d, 'Output to mixes')
    own = [(r, h) for r, h, t in zip(om['rows'], om['helps'], om['tags']) if t]
    check('the player\'s own mix row is tagged "own", its help says they hear themselves (%s)' % own, len(own) == 1 and om['tags'].count('own') == 1 and 'hearing themselves' in own[0][1])
    run('do stagetab inspectorrow Level 0 -9', 'wait 300')
    check('Level reaches the engine (%.2f)' % rig(SR)['db'], near(rig(SR)['db'], -9.0))
    lev = section(dump(), 'Level')['rows']
    mute_row = next((i for i, r in enumerate(lev) if r.lower().startswith('mute')), None)
    check('the Level section has a mute row (%s)' % lev, mute_row is not None)
    if mute_row is not None:
        run('do stagetab inspectorrow Level %d' % mute_row, 'wait 300')
        check('Mute in the inspector mutes it', rig(SR)['muted'])
        check('...and the marker shows M on', 'M:on' in mrow(dump(), SR)['letters'])
    run('do stagetab pick hears %d 0' % S, 'wait 300')
    check('Hears through reaches the engine (%s)' % owner(S)['mix']['output'], owner(S)['mix']['output'] == 0)
    mixes = section(dump(), 'Output to mixes')['rows']
    print('      mixes:', mixes)
    all_before = {m['id']: sends(m['id']) for m in state()['members']}
    idx = next(i for i, r in enumerate(mixes) if r.startswith('John'))
    run('do stagetab inspectorrow Output_to_mixes %d -7' % idx, 'wait 300')
    after = {m['id']: sends(m['id']) for m in state()['members']}
    check('a mix row sets that player\'s send of this instrument (%.1f)' % after[J][SR], near(after[J][SR], -7.0))
    check('...and no other send of any mix moved', all(near(after[o].get(i), all_before[o].get(i)) for o in after for i in after[o] if not (o == J and i == SR)))
    check('...and the instrument\'s Main mix level is not that send (%.1f)' % rig(SR)['db'], near(rig(SR)['db'], -9.0))

    # --- scenes
    lev0 = rig(electric)['db']
    run('do stagetab scene new One', 'wait 300')
    check('Save as new makes scene "One", current', dump()['scenes'] == ['One'] and dump()['scene'] == 0)
    def set_level(i, db):   # (in Edit with the inspector open the markers are narrow and have no fader: the inspector's Level row)
        run('do stagetab select %d' % i, 'do stagetab inspectorrow Level 0 %.1f' % db, 'wait 300')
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
    run('do stagetab mode edit', 'do stagetab popover on', 'wait 600')
    d = dump()
    check('the scenes popover opens; in Edit it has Update, "Save as new...", "Back to saved" (%s)' % d.get('popoverButtons'),
          d['popover'] and d['popoverButtons'][:2] == ['Update', 'Save as new...'] and 'Back to saved' in d['popoverButtons'] and 'Revert' not in d['popoverButtons'])
    run('do stagetab mode perform', 'wait 600')
    d = dump()
    check('...in Perform it has no Update, and keeps Save as new... (%s)' % d.get('popoverButtons'), 'Update' not in d['popoverButtons'] and 'Save as new...' in d['popoverButtons'])
    run('do stagetab popover off', 'wait 300')
    check('...and closes', not dump()['popover'])

    # --- selection, Stage <-> Mixes
    run('do stagetab select %d' % electric, 'do tab mixer', 'wait 400', 'do mixertab dump %s/mixer.json' % DRIVE)
    check('Stage -> Mixes: the same channel is selected', json.load(open(DRIVE + '/mixer.json')).get('selected') == electric)
    run('do mixertab select %d' % PR, 'do tab stage', 'wait 400')
    check('Mixes -> Stage: and back', dump()['selected'] == PR)
    run('do stagetab mode edit', 'do stagetab select %d' % electric, 'wait 300')
    d = dump()
    lv, om = section(d, 'Level'), section(d, 'Output to mixes')
    check('the inspector\'s "Open Main mix" sits in Level right after the Main mix row, and no longer under the mixes (%s, %s)' % (lv['rows'], om['rows'][-2:]),
          lv['rows'][0].startswith('Main mix=') and lv['rows'][1] == '=Open Main mix' and not any('Open' in r for r in om['rows'])
          and lv['helps'][1] == 'Opens the Mixes tab on the Main mix, with this channel selected.')
    run('do mixertab mix %d' % J, 'do tab stage', 'do stagetab mode edit', 'do stagetab select %d' % electric, 'do stagetab inspectorrow Level 1', 'wait 500')
    mx = mixes_tab()
    check('...and it opens the Mixes tab on the Main mix with this channel selected (%s, %s)' % (mx['mix'], mx.get('selected')), mx['mix'] == 0 and mx.get('selected') == electric)
    run('do tab stage', 'wait 300')
    run('do stagetab mode perform', 'wait 200')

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
    check('restart: scene "One" is there, and the Stage starts in Perform with the lock on', d['scenes'] == ['One'] and d['mode'] == 'perform' and d['lock'])

    # --- a scene that has to load the plugin again puts "No input" back too (the plugin taken off, then the scene recalled)
    amp = rig(electric)['plugin']
    run('do stagetab pick plugin %d No plugin' % electric, 'wait 400')
    check('Yash\'s electric has its plugin (%r) taken off' % amp, amp != '' and rig(electric)['plugin'] == '')
    run('do stagetab scene recall 0', 'wait 600')
    check('recall One loads the plugin again', settle(lambda: rig(electric)['plugin'] == amp))
    check('...and the electric still has no input (%s)' % rig(electric)['input'], rig(electric)['input'] == -1)

    # --- Remove
    run('do stagetab mode edit', 'do stagetab select %d' % SR, 'do stagetab remove %d' % S, 'wait 400')
    check('Remove... asks first: Samuel is still there', owner(S) is not None)
    run('do stagetab windowkey escape', 'wait 300')
    check('...and Cancel leaves them there', owner(S) is not None)
    run('do stagetab remove %d now' % S, 'wait 600')
    st = state()
    check('the confirm\'s Remove removes the player and the instrument', owner(S) is None and not any(r['id'] == SR for m in st['members'] for r in m['rig']))
    check('...and every send to them from every mix', all(SR not in sends(m['id']) for m in st['members']))
    d = dump()
    check('...and the Stage has no marker for them, no selection, no crash', not any(m['player'] == S for m in d['markers']) and d['selected'] == 0 and alive(pid))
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
        run('do stagetab sheet on', 'do stagetab sheet tile 1', 'do stagetab sheet name Extra%d' % i, 'do stagetab sheet add', 'wait 500')
    nomix = [m['id'] for m in state()['members'] if not m['mix']['available']]
    d = dump()
    check('a player with no mix of their own (%s) has no Mix link; the others have one' % nomix,
          nomix and all(marker(d, i)['mixLink'] == '' for i in nomix) and all(m['mixLink'] == 'Mix' for m in d['markers'] if m['player'] not in nomix))
    if nomix:
        run('do stagetab mixlink %d' % nomix[0], 'wait 200')   # (the driver says there is none; nothing happens)
        check('...and asking for it there does nothing', dump()['mode'] in ('edit', 'perform') and alive(pid))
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
        run('do stagetab sheet on', 'do stagetab sheet tile 3', 'do stagetab sheet name Sam', 'do stagetab sheet sound Darkglass', 'wait 200', 'do stagetab sheet add', 'wait 900')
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
    check('an empty band opens in Edit with the empty card', d['mode'] == 'edit' and d['emptyCard'])
    check('the scene arrows and Save as new are disabled', not any(v['enabled'] for k, v in by.items() if 'revious' in k or 'ext' in k or k == 'Save as new'))
    def taking(): return {k: state()['studio'][k] for k in ('recording', 'recordingBand', 'countingIn', 'rolling', 'tracks', 'bandTakes', 'takeName')}
    rec0 = taking()
    run('do stagetab windowkey R', 'wait 1500')
    s1 = state()
    check('Record take does nothing with no band (R: nothing recording, counting in or made)', not s1['members'] and taking() == rec0 and not rec0['recording'] and not rec0['countingIn'])
    run('do stagetab key P', 'wait 200')
    check('P cannot leave Edit with no one to perform', dump()['mode'] == 'edit')
    run('do stagetab sheet on', 'do stagetab sheet tile 2', 'do stagetab sheet name Quinn', 'do stagetab sheet add', 'wait 800')
    d = dump()
    q = state()['members']
    check('the first player, added from the empty Stage: Edit, selected, inspector open (%s)' % [m['name'] for m in q], len(q) == 1 and q[0]['name'] == 'Quinn' and d['mode'] == 'edit' and d['selected'] == q[0]['id'] and d['inspectorShown'] and not d['emptyCard'])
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
