# Pictures of the Stage tab (redesign stage 3) for comparing with Design/mockups/stage.html, plus checks that
# the markers, toolbar and inspector drive the engine. Silent test copy with its own data folder (Tests/lr.py);
# never the real app.
#   python3 Tests/stage_shots.py            the band (a copy of the real one), then an empty band
# Pictures go to Design/build/stage3/.
import json, os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

OUT = lr.REPO + '/Design/build/stage3'
DRIVE = lr.WORK + '/drive'
os.makedirs(OUT, exist_ok=True)

def start_copy(wait_for_band=True, args=()):
    """starts the copy with the test driver on; returns once it answers (and, with a band, once its plugins have loaded)"""
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    if wait_for_band:
        return lr.start(wait_for_kit=False, args=args)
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
    f = DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f)
    return json.load(open(f))

failures = []
def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok: failures.append(what)

def state(): time.sleep(0.3); return lr.get('/state')
def rig_of(i): return next((r for m in state()['members'] for r in m['rig'] if r['id'] == i), None)

# --- the band (a copy of the real one)
lr.fresh_band()
start_copy()
try:
    time.sleep(3)   # (plugins settle)
    run('do tab stage', 'wait 600', 'shot %s/perform.png' % OUT)
    d = dump()
    check('the Stage opens in Perform', d['mode'] == 'perform')
    names = [i['name'] for i in d['toolbar']]
    check('Perform has no Add player, Update or Save as new (%s)' % names, not any(n.startswith('+') or n in ('Update', 'Save as new...') for n in names))
    def link_fits(m):   # the Mix link in the header row, inside the marker, clear of the + and of the name
        r, l = m['rect'], m['mixLinkRect']
        return l['y'] >= r['y'] and l['y'] + l['h'] <= r['y'] + 24 and l['x'] >= r['x'] and l['x'] + l['w'] <= r['x'] + r['w'] and m['nameRoom'] >= min(m['nameWidth'], 60)
    avail = {m['id']: m['mix']['available'] for m in state()['members']}
    print('      Mix links:', [(m['name'], m['mixLink'], m['mixLinkRect'], m['nameRoom'], m['nameWidth']) for m in d['markers']])
    check('Perform: each player with a mix of their own has the Mix link in the header row, and it fits', all((m['mixLink'] == 'Mix') == bool(avail.get(m['player'])) and (not m['mixLink'] or link_fits(m)) for m in d['markers']))
    before = state()
    run('do stagetab key P', 'do stagetab quiet', 'wait 300', 'shot %s/edit-toolbar.png' % OUT)
    d = dump()
    names = [i['name'] for i in d['toolbar']]
    check('P switches to Edit, with Add player, Update and Save as new... (%s)' % names, d['mode'] == 'edit' and 'Update' in names and 'Save as new...' in names)
    check('switching mode changes nothing in /state', [m['rig'] for m in state()['members']] == [m['rig'] for m in before['members']])
    run('do stagetab key escape', 'wait 200')
    check('Escape goes back to Perform', dump()['mode'] == 'perform')
    run('do stagetab scene new First song', 'do stagetab scene new Second song', 'wait 300')
    sc = dump()['scenes']
    check('Save as new twice makes two named scenes (%s)' % sc, sc[-2:] == ['First song', 'Second song'])
    run('do stagetab scene recall 0', 'do stagetab quiet', 'wait 300', 'shot %s/perform-scenes.png' % OUT)
    check('the scene recalled is current', dump()['scene'] == 0)
    run('do stagetab scene new Third song', 'wait 200', 'do stagetab scene recall 0', 'do stagetab quiet', 'do stagetab popover on', 'wait 500', 'shot %s/scenes-popover.png' % OUT)
    d = dump()
    check('the scene selector opens the setlist popover', d['popover'] and d['popoverRect']['w'] >= 440)
    check('in Perform the popover has no Update; Save as new... and Back to saved (%s)' % d['popoverButtons'],
          'Update' not in d['popoverButtons'] and 'Save as new...' in d['popoverButtons'] and 'Back to saved' in d['popoverButtons'])
    run('do stagetab popover row 1', 'wait 300')
    check('a click on a row recalls that scene', dump()['scene'] == 1)
    run('do stagetab popover drag 0 2', 'wait 300')
    check('dragging the grip reorders (%s)' % dump()['scenes'], dump()['scenes'] == ['Second song', 'Third song', 'First song'])
    run('do stagetab popover off', 'wait 300', 'do stagetab scene delete 1', 'do stagetab scene move 0 1', 'do stagetab scene recall 0', 'wait 300')
    check('popover closed, setlist back to two', not dump()['popover'] and dump()['scenes'] == ['First song', 'Second song'])
    run('do stagetab tempo 98', 'do stagetab signature 3', 'wait 300')
    d = dump()
    check('tempo and time signature reach the engine', abs(d['bpm'] - 98) < 0.05 and d['beatsPerBar'] == 3)
    check('the arrow keys no longer step the setlist', not run('do stagetab windowkey cursor right') or dump()['scene'] == 0)
    # markers: one per player, a row per instrument, levels locked in Perform
    d = dump(); ms = d['markers']
    players = state()['members']
    check('one marker per player (%d markers, %d players)' % (len(ms), len(players)), len(ms) == len(players))
    check('each marker has a row per instrument', all(len(mk['rows']) == len(next(p for p in players if p['id'] == mk['player'])['rig']) for mk in ms))
    def overlap(a, b): return a['x'] < b['x'] + b['w'] and b['x'] < a['x'] + a['w'] and a['y'] < b['y'] + b['h'] and b['y'] < a['y'] + a['h']
    check('no marker overlaps another', not any(overlap(a['rect'], b['rect']) for i, a in enumerate(ms) for b in ms[i + 1:]))
    check('Perform locks the faders by default', d['lock'] and all(r['locked'] for mk in ms for r in mk['rows'] if r['fader'] is not None))
    check('Perform has no + on the markers', not any(mk['plus'] for mk in ms))
    check('Perform has no inspector', not d['inspectorShown'])
    live = next(r for mk in ms for r in mk['rows'] if r['live'] == 'on')
    db = rig_of(live['id'])['db']
    run('do stagetab fader %d %.1f' % (live['id'], db - 6), 'wait 300', 'shot %s/locked.png' % OUT)
    check('a locked fader does not move (%.1f)' % rig_of(live['id'])['db'], abs(rig_of(live['id'])['db'] - db) < 0.05)
    check('touching a locked fader says why', 'Locked while performing' in dump()['said'] or 'locked' in dump()['said'].lower())
    run('do stagetab wheel %d' % live['id'], 'do stagetab doubleclick %d' % live['id'], 'wait 200')
    check('wheel and double-click do not move a locked fader either', abs(rig_of(live['id'])['db'] - db) < 0.05)
    run('do stagetab mute %d' % live['id'], 'wait 200')
    check('M on a marker row mutes', rig_of(live['id'])['muted'])
    run('do stagetab mute %d' % live['id'], 'wait 200')
    check('M again unmutes', not rig_of(live['id'])['muted'])
    run('do stagetab live %d' % live['id'], 'wait 200')
    check('the live light in Perform does not silence a live instrument', rig_of(live['id'])['live'])
    standby = next((r for mk in ms for r in mk['rows'] if r['standby']), None)
    if standby:
        run('do stagetab live %d' % standby['id'], 'wait 600')
        check('the live light on a standby instrument makes it live', rig_of(standby['id'])['live'])
        run('do stagetab live %d' % live['id'], 'wait 600')   # (and back: the one it replaced goes live again)
        check('and back again', rig_of(live['id'])['live'])
    run('do stagetab lock off', 'wait 200', 'do stagetab fader %d %.1f' % (live['id'], db - 6), 'wait 300')
    check('with levels unlocked the fader moves (%.1f -> %.1f)' % (db, rig_of(live['id'])['db']), abs(rig_of(live['id'])['db'] - (db - 6)) < 1.0)
    run('do stagetab fader %d %.1f' % (live['id'], db), 'do stagetab lock on', 'wait 200')
    run('do stagetab key P', 'wait 300')
    d = dump()
    check('Edit unlocks the faders', not any(r['locked'] for mk in d['markers'] for r in mk['rows']))
    check('Edit shows + on the markers', all(mk['plus'] for mk in d['markers']))
    check('Edit: the Mix link stays, clear of the + (%s)' % [(m['mixLinkRect'], m['nameRoom'], m['nameWidth']) for m in d['markers']],
          all(not m['mixLink'] or link_fits(m) for m in d['markers']) and any(m['mixLink'] for m in d['markers']))
    run('do stagetab select %d' % live['id'], 'do stagetab quiet', 'wait 300', 'shot %s/edit.png' % OUT)
    d = dump()
    check('the edit picture has no stale help-line message (%r)' % d['said'], d['said'] == '')
    check('selecting a row selects it', d['selected'] == live['id'])
    check('the old player strip is gone in Edit too', 'stripShown' not in d)
    check('Edit shows the inspector', d['inspectorShown'])
    ins = d.get('inspector', {})
    owner = next(mk for mk in d['markers'] if any(r['id'] == live['id'] for r in mk['rows']))
    titles = [x['title'] for x in ins.get('sections', [])]
    print('      inspector:', json.dumps(ins.get('sections'))[:600])
    check('the inspector shows the player and their instruments (%s)' % ins.get('playerName'), ins.get('player') == owner['player'] and ins.get('rows') == len(owner['rows']))
    check('the inspector has Input, Sound, Level and Output to mixes (%s)' % titles, all(t in titles for t in ('Input', 'Sound', 'Level', 'Output to mixes')))
    lev = next(x for x in ins['sections'] if x['title'] == 'Level')
    check('Level\'s first row is "Main mix" (not Level / Level) (%s)' % lev['rows'][0], lev['rows'][0].startswith('Main mix='))
    run('do stagetab inspectorrow Level 0 -9', 'wait 300')
    check('the inspector Level sets the level (%.1f)' % rig_of(live['id'])['db'], abs(rig_of(live['id'])['db'] + 9) < 0.05)
    run('do stagetab inspectorrow Level 0 %.1f' % db, 'wait 200')
    run('do stagetab inspectorrow Output_to_mixes 0 -7', 'wait 300')
    ins = dump()['inspector']
    row0 = next(x for x in ins['sections'] if x['title'] == 'Output to mixes')['rows'][0]
    check('a mix row sets that mix\'s level (%s)' % row0, row0.endswith('=-7.0'))
    run('do stagetab key I', 'wait 200')
    check('I hides the inspector', not dump()['inspectorShown'])
    run('do stagetab key I', 'wait 200')
    check('I shows it again', dump()['inspectorShown'])
    # arrows
    players = [mk['player'] for mk in d['markers']]
    run('do stagetab select %d' % players[0], 'do stagetab key cursor right', 'wait 200')
    check('Right selects the next player', dump()['selected'] == players[1])
    run('do stagetab key cursor down', 'wait 200')
    sel = dump()['selected']
    check('Down selects that player\'s next instrument', sel != players[1] and rig_of(sel) is not None)
    # names
    run('do stagetab select %d' % players[1], 'do stagetab name player Tester', 'wait 300')
    check('typing the player name renames them', next(m for m in state()['members'] if m['id'] == players[1])['name'] == 'Tester')
    # selection handed to the Mixes tab and back
    run('do stagetab select %d' % live['id'], 'do tab mixer', 'wait 300', 'do mixertab dump %s/mixer.json' % DRIVE)
    check('the Stage selection goes to the Mixes tab', json.load(open(DRIVE + '/mixer.json')).get('selected') == live['id'])
    run('do mixertab select %d' % players[1], 'do tab stage', 'wait 300')
    check('and the Mixes selection comes back', dump()['selected'] == players[1])
    # the Mix link: the Mixes tab on that player's mix (a picture of where it lands)
    run('do mixertab mix 0', 'do tab stage', 'do stagetab mixlink %d' % players[1], 'wait 500', 'do mixertab dump %s/mixer.json' % DRIVE, 'wait 200', 'shot %s/mixes-from-link.png' % OUT)
    check('the Mix link opens the Mixes tab on that player\'s mix', json.load(open(DRIVE + '/mixer.json')).get('mix') == players[1])
    run('do tab stage', 'wait 300')
    # adding: Edit, selected, inspector open
    # the Add player sheet
    before_ids = [m['id'] for m in state()['members']]
    run('do stagetab sheet on', 'do stagetab sheet tile 3', 'do stagetab quiet', 'wait 400', 'shot %s/add-sheet.png' % OUT)
    d = dump()
    print('      sheet:', d.get('sheetState'))
    check('Add player opens the sheet with defaults (%s)' % d.get('sheetState'), d['sheet'] and d['sheetState']['tile'] == 3 and d['sheetState']['add'].startswith('Add '))
    run('do stagetab sheet name Sam', 'wait 200', 'do stagetab sheet add', 'wait 800')
    d = dump()
    sam = [m for m in state()['members'] if m['id'] not in before_ids]
    check('Add Sam adds one bass player named Sam, selected, inspector open', len(sam) == 1 and sam[0]['name'] == 'Sam' and not d['sheet']
          and d['selected'] == sam[0]['id'] and d['inspectorShown'] and d['mode'] == 'edit')
    run('do stagetab sheet on', 'wait 200', 'do stagetab sheet escape', 'wait 300')
    check('Escape closes the sheet without adding', not dump()['sheet'] and len(state()['members']) == len(before_ids) + 1)
    run('do stagetab sheet off', 'do stagetab remove %d now' % sam[0]['id'], 'wait 400')
    run('do stagetab key escape', 'do stagetab add 2 to %d' % players[1], 'wait 600')
    d = dump()
    new = d['selected']
    check('after an add: Edit, the new one selected, the inspector open', d['mode'] == 'edit' and d['inspectorShown'] and new not in [r['id'] for mk in ms for r in mk['rows']])
    run('do stagetab quiet', 'wait 300', 'shot %s/edit-inspector.png' % OUT)
    run('do stagetab remove %d' % new, 'wait 400')
    check('Delete asks first (still there)', any(r['id'] == new for m in state()['members'] for r in m['rig']))
    run('do stagetab windowkey escape', 'wait 300')
    run('do stagetab remove %d now' % new, 'wait 400')
    check('removing the selected instrument removes it and nothing crashes', not any(r['id'] == new for m in state()['members'] for r in m['rig']) and dump()['selected'] == 0)
    run('do stagetab key escape', 'wait 200')
    # while a take is recorded (shown as then, without recording anything: the Record take button is not lit in this
    # picture): the sentence naming who is left out, and their rows
    # (for the picture one amp is left with nothing plugged in: a live instrument with its amp plugin, its input taken away)
    amp = next(((m['name'], r) for m in state()['members'] for r in m['rig'] if r['plugin'] and r['live'] and r['type'] != 'Drums' and not r['mic'] and r['input'] >= 0 and r['midiInput'] == ''), None)
    if amp is not None: lr.cmd(a='input', id=amp[1]['id'], ch=-1, wait=0.4)
    run('do stagetab pick unrecorded on', 'do stagetab quiet', 'wait 500', 'shot %s/recording-notice.png' % OUT)
    d = dump()
    check('the recording picture has the not-recorded sentence (%r)' % d['notice'], d['notice'].startswith('Not being recorded: '))
    if amp is not None:   # (an amp with its plugin and no input chosen: left out, and said so)
        arow = next(r for m in d['markers'] for r in m['rows'] if r['id'] == amp[1]['id'])
        want = "%s's %s (no input chosen)" % (amp[0], amp[1]['label'].lower())
        check('...naming the amp with no input, %r, its row saying so with no R (%r, %r)' % (want, arow['line'], arow['letters']),
              want in d['notice'] and arow['line'] == 'No input chosen: not being recorded' and arow['dot'] == 'orange' and 'R:' not in arow['letters'] and not arow['wash'])
        lr.cmd(a='input', id=amp[1]['id'], ch=amp[1]['input'], wait=0.4)   # (the copy's device may have fewer inputs than the band's: it gives the nearest it has)
        check('...and with an input again (%s, was %s) the take would record it' % (rig_of(amp[1]['id'])['input'], amp[1]['input']), rig_of(amp[1]['id'])['input'] >= 0 and next(r for m in dump()['markers'] for r in m['rows'] if r['id'] == amp[1]['id'])['records'])
    else:
        print('      (no live amp with an input in this band: the no-input rule is not in the picture)')
    kit = rig_of(lr.DRUMS)
    if 'Superior' in (kit['plugin'] or '') and kit['midiInput'] == '':   # (a kit with its plugin and no MIDI device chosen: left out, and said so)
        krow = next(r for m in d['markers'] for r in m['rows'] if r['id'] == lr.DRUMS)
        check('...naming the kit that no MIDI device plays, "(no drum kit chosen)", its row saying so with no R (%r, %r)' % (krow['line'], krow['letters']),
              "%s (no drum kit chosen)" % kit['label'].lower() in d['notice'] and krow['line'] == 'No drum kit chosen: not being recorded' and 'R:' not in krow['letters'] and not krow['wash'])
    run('do stagetab pick unrecorded off', 'wait 300')
    check('...and it goes at Stop', dump()['notice'] == '')
    # a player whose mix plays from nowhere: the marker says so
    first = d['markers'][0]['player']
    was = next(m for m in state()['members'] if m['id'] == first)['mix']['output']
    run('do stagetab pick hears %d -1' % first, 'do stagetab quiet', 'wait 400', 'shot %s/hears-nothing.png' % OUT)
    check('a player hearing nothing has the orange line (%r)' % next(m for m in dump()['markers'] if m['player'] == first)['hearsNothing'],
          next(m for m in dump()['markers'] if m['player'] == first)['hearsNothing'] == 'No headphones chosen')
    fm = next(m for m in dump()['markers'] if m['player'] == first)
    check('...and its Mix link is orange (%s)' % fm['mixLinkWarn'], fm['mixLinkWarn'] or not fm['mixLink'])
    run('do stagetab pick hears %d %d' % (first, was), 'wait 300')
    check('...and not once they have an output again', next(m for m in dump()['markers'] if m['player'] == first)['hearsNothing'] == '' or was < 0)
    for extra in sys.argv[1:]:
        run(*extra.split(';'))
finally:
    lr.stop()

# --- the narrowest window (1240), in Edit with the inspector open
lr.fresh_band()
start_copy(args=('--size', '1240', '760'))
try:
    time.sleep(3)
    run('do tab stage', 'do stagetab mode edit', 'do stagetab inspector on', 'wait 600')
    d = dump()
    run('do stagetab select %d' % d['markers'][0]['player'], 'do stagetab quiet', 'wait 400', 'shot %s/narrow.png' % OUT)
    d = dump()
    names = [i['name'] for i in d['toolbar']]
    def overlap(a, b): return a['x'] < b['x'] + b['w'] and b['x'] < a['x'] + a['w'] and a['y'] < b['y'] + b['h'] and b['y'] < a['y'] + a['h']
    print('      narrow toolbar:', names, ' markers narrow:', [m['narrow'] for m in d['markers']])
    check('at 1240 the toolbar keeps Perform / Edit, the scene selector, click, tempo and Tap', all(n in names for n in ('Perform', 'Edit', 'Scene', 'Click', 'Tempo', 'Tap tempo')))
    check('at 1240 no toolbar items overlap', not any(overlap(a['rect'], b['rect']) for i, a in enumerate(d['toolbar']) for b in d['toolbar'][i + 1:]))
    check('at 1240 no marker overlaps another or the inspector', not any(overlap(a['rect'], b['rect']) for i, a in enumerate(d['markers']) for b in d['markers'][i + 1:])
          and not any(overlap(m['rect'], d['inspector']['rect']) for m in d['markers']))
    print('      narrow Mix links:', [(m['name'], m['rect']['w'], m['mixLinkRect'], m['nameRoom'], m['nameWidth']) for m in d['markers']])
    check('at 1240, Edit, narrow markers: the Mix link fits in the header beside the +, the name keeps its room',
          all(not m['mixLink'] or link_fits(m) for m in d['markers']) and any(m['mixLink'] for m in d['markers']))
    run('do stagetab mode perform', 'do stagetab quiet', 'wait 400', 'shot %s/narrow-perform.png' % OUT)
    d = dump()
    check('at 1240, Perform: the Mix link fits too', all(not m['mixLink'] or link_fits(m) for m in d['markers']))
    # more players until the markers go narrow (196 px), one with a long name: the link still fits beside the name
    for name in ('Christopher', 'Sam', 'Ana', 'Bo'):
        if any(m['narrow'] for m in dump()['markers']): break
        run('do stagetab sheet on', 'do stagetab sheet tile 1', 'do stagetab sheet name ' + name, 'do stagetab sheet add', 'wait 600')
    run('do stagetab mode edit', 'do stagetab inspector on', 'do stagetab quiet', 'wait 400', 'shot %s/narrow-markers-edit.png' % OUT)
    d = dump()
    print('      196 px Mix links:', [(m['name'], m['rect']['w'], m['mixLink'], m['mixLinkRect'], m['nameRoom'], m['nameWidth']) for m in d['markers']])
    check('narrow markers (196 px) in Edit: the Mix link fits beside the + and the name keeps its room',
          any(m['narrow'] and m['rect']['w'] == 196 for m in d['markers']) and all(not m['mixLink'] or link_fits(m) for m in d['markers']) and any(m['mixLink'] for m in d['markers']))
    run('do stagetab mode perform', 'do stagetab quiet', 'wait 400', 'shot %s/narrow-markers-perform.png' % OUT)
    d = dump()
    check('narrow markers in Perform: the Mix link fits', any(m['narrow'] for m in d['markers']) and all(not m['mixLink'] or link_fits(m) for m in d['markers']))
finally:
    lr.stop()

# --- an empty band
import xml.etree.ElementTree as ET
lr.fresh_band()
tree = ET.parse(lr.DATA + '/session.xml'); root = tree.getroot()
for m in root.findall('Member'): root.remove(m)
tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
start_copy(wait_for_band=False)
try:
    run('do tab stage', 'wait 600', 'shot %s/empty.png' % OUT)
    d = dump()
    check('an empty band shows the empty card', d['empty'] and d['emptyCard'] and not d['markers'])
    check('an empty band is in Edit (nothing to perform)', d['mode'] == 'edit')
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
