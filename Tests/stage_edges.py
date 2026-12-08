# The Stage's Player settings (owner's review 2026-12-08: it closes with its x, a click on empty floor or Escape, and opens on a
# selection), the edges Tests/stage_tab.py does not reach: the Add player sheet open while it closes, Escape and a click on the floor
# while a name is being typed in it, removing the last player, the selection across the tabs (both ways, an instrument, the Mix
# strip, the Studio), scenes, a restart after it was open, and the phone adding and removing players while it is closed or open.
# Silent test copy with its own data folder (Tests/lr.py); never the real app. Nothing here records or makes sound.
#   python3 Tests/stage_edges.py
import json, os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-stageedges'
failures = []

def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok: failures.append(what)

def start_copy(args=(), drummer=True):
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    if drummer:
        lr.start(wait_for_kit=False, args=args)
        time.sleep(3)
        return
    # (a band with no drummer: lr.start would wait for one and give up, leaving the copy running)
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=lr.DATA)
    p = subprocess.Popen([lr.APP] + list(args), env=env, stdout=open(lr.WORK + '/app.log', 'w'), stderr=subprocess.STDOUT)
    open(lr.WORK + '/pid', 'w').write(str(p.pid))
    for _ in range(60):
        time.sleep(0.5)
        out = subprocess.run(['lsof', '-nP', '-iTCP', '-sTCP:LISTEN', '-a', '-p', str(p.pid)], capture_output=True, text=True).stdout
        m = re.search(r'127\.0\.0\.1:(\d+) \(LISTEN\)', out)
        if m and int(m.group(1)) != 8750:
            lr.BASE = 'http://127.0.0.1:%s' % m.group(1); time.sleep(2); return
    p.terminate()
    raise Exception('the test copy would not start')

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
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

def state(): time.sleep(0.4); return lr.get('/state')
def players(): return state()['members']
def owner(i): return next((m for m in state()['members'] if m['id'] == i), None)
def alive(pid):
    out = subprocess.run(['ps', '-p', str(pid), '-o', 'stat='], capture_output=True, text=True).stdout.strip()
    return out != '' and not out.startswith('Z')
def open_on(d, who): return d['selected'] == who and d['inspectorShown'] and d['inspector']['player'] == who
def closed(d): return d['selected'] == 0 and not d['inspectorShown']
def overlap(a, b): return a['x'] < b['x'] + b['w'] and b['x'] < a['x'] + a['w'] and a['y'] < b['y'] + b['h'] and b['y'] < a['y'] + a['h']
def inside(a, b): return a['x'] >= b['x'] and a['y'] >= b['y'] and a['x'] + a['w'] <= b['x'] + b['w'] and a['y'] + a['h'] <= b['y'] + b['h']
def lane_ok(d): return all(inside(m['rect'], d['room']) for m in d['markers']) and not any(overlap(a['rect'], b['rect']) for i, a in enumerate(d['markers']) for b in d['markers'][i + 1:])

lr.fresh_band()
start_copy()
pid = int(open(lr.WORK + '/pid').read())
try:
    run('do tab stage', 'wait 600')
    d = dump()
    band = players()
    Y = next(m for m in band if m['name'] == 'Yash')['id']; J = next(m for m in band if m['name'] == 'John')['id']
    check('the band opens with nobody selected and Player settings closed', closed(d))
    full = d['room']['w']

    # --- closing with the Add player sheet open
    run('do stagetab select %d' % Y, 'do stagetab sheet on', 'wait 300')
    d = dump()
    check('Add player sheet over an open Player settings: both open, Yash selected (sheet %s)' % d['sheet'], d['sheet'] and open_on(d, Y))
    run('do stagetab key escape', 'wait 300')
    d = dump()
    check('Escape closes the sheet first and leaves Yash selected, Player settings open (%s, %s)' % (d['sheet'], d['selected']), not d['sheet'] and open_on(d, Y))
    run('do stagetab sheet on', 'wait 300', 'do stagetab close', 'wait 300')
    d = dump()
    check('the x with the sheet open closes Player settings and deselects (%s, %s); the sheet is still there (%s)' % (d['selected'], d['inspectorShown'], d['sheet']), closed(d) and d['sheet'])
    run('do stagetab floor', 'wait 300')
    d = dump()
    print('      (a click on empty floor with the sheet open: sheet %s, selected %s)' % (d['sheet'], d['selected']))
    before = len(players())
    run('do stagetab sheet tile 3', 'do stagetab sheet name Edge', 'wait 200', 'do stagetab sheet add', 'wait 900')
    d = dump()
    new = next((m for m in players() if m['name'] == 'Edge'), None)
    check('Add on the sheet adds the player (%d -> %d) and opens Player settings on them' % (before, len(players())), new is not None and len(players()) == before + 1 and open_on(d, new['id']) and not d['sheet'])

    # --- a name being typed in Player settings
    run('do stagetab select %d' % Y, 'wait 200')
    d = dump(); was = d['inspector']['playerName']
    run('do stagetab typing player Zed', 'wait 200')
    d = dump()
    # (a test copy runs in the background and cannot be given the keyboard focus, so the field is refilled from the engine at the next
    # refresh and a half-typed name cannot be held: what follows checks the keys and the closing, not a name that survives it)
    print('      (typed into the field: %r; it has the keyboard focus: %s; panel open on Yash: %s)' % (d['inspector']['playerName'], d['inspector']['playerNameFocus'], open_on(d, Y)))
    run('do stagetab fieldkey player escape', 'wait 200')
    d = dump()
    check('Escape in the name field is the field\'s (taker %r), the panel stays open on Yash and the name is as it was (%r)' % (d['fieldKeyTaker'], d['inspector']['playerName']),
          d['fieldKeyTaker'] == 'the text field' and open_on(d, Y) and d['inspector']['playerName'] == was and owner(Y)['name'] == was)
    run('do stagetab key escape', 'wait 200')
    check('...a second Escape (no field) then closes it', closed(dump()))
    # a half-typed name, then the three ways out: what happens to the name?
    for how, tail, lines in (('the x', 'x', ['do stagetab close']), ('a click on empty floor', 'floor', ['do stagetab floor']), ('Escape on the Stage', 'esc', ['do stagetab key escape'])):
        typed = 'Zed ' + tail
        run('do stagetab select %d' % Y, 'wait 200', 'do stagetab typing player ' + typed, 'wait 200', *lines, 'wait 400')
        d = dump(); name = owner(Y)['name']
        print('      (%s with "%s" typed: Yash is now %r, panel %s)' % (how, typed, name, 'closed' if closed(d) else 'open'))
        check('%s closes Player settings with a name half typed' % how, closed(d))
        check('%s: the name is the typed one or the old one, never empty or half (%r)' % (how, name), name in (was, typed))
        run('do stagetab select %d' % Y, 'do stagetab name player %s' % was, 'wait 300')   # (put it back)
        run('do stagetab select none', 'wait 200')
    check('the copy is alive after all of that', alive(pid))

    # --- selection across the tabs
    run('do stagetab select %d' % Y, 'wait 200', 'do tab mixer', 'wait 300', 'do tab stage', 'wait 300')
    check('Stage -> Mixes -> Stage: Yash is still selected, panel open', open_on(dump(), Y))
    run('do tab mixer', 'wait 300', 'do mixertab select none', 'wait 200', 'do tab stage', 'wait 300')
    d = dump()
    print('      (Mixes with its selection cleared, back on the Stage: selected %s, panel %s)' % (d['selected'], d['inspectorShown']))
    # (information only: no click on Mixes leaves nobody selected, only this hook does; the Stage keeps its own selection then)
    run('do stagetab select none', 'wait 200', 'do tab mixer', 'wait 300')
    ych = owner(Y)['rig'][0]['id']
    run('do mixertab select %d' % ych, 'wait 200', 'do tab stage', 'wait 400')
    d = dump()
    check('Mixes: a channel selected there, then the Stage: Player settings opens on its player (%s)' % d['selected'], d['selected'] == ych and d['inspectorShown'] and d['inspector']['player'] == Y)
    # an instrument that is not the player's first
    run('do stagetab add 1 to %d' % J, 'wait 500')
    extra = max(r['id'] for r in owner(J)['rig'])
    run('do stagetab select none', 'wait 200', 'do tab mixer', 'wait 300', 'do mixertab select %d' % extra, 'wait 200', 'do tab stage', 'wait 400')
    d = dump()
    check('a second instrument selected on Mixes, then the Stage: that instrument is selected, panel open on John (%s)' % d['selected'],
          d['selected'] == extra and d['inspectorShown'] and d['inspector']['player'] == J)
    run('do tab mixer', 'wait 300', 'do mixertab select mix', 'wait 200', 'do tab stage', 'wait 300')
    d = dump()
    print('      (the Mix strip selected on Mixes, back on the Stage: selected %s, panel %s)' % (d['selected'], d['inspectorShown']))
    check('...the Mix strip is no player: nobody is left half selected (closed on nobody, or open on a real player)', closed(d) or (d['selected'] > 0 and d['inspectorShown']))
    # the Studio
    run('do stagetab select %d' % Y, 'wait 200', 'do tab studio', 'wait 500', 'do tab stage', 'wait 400')
    check('Stage -> Studio -> Stage: Yash still selected, panel open', open_on(dump(), Y))
    run('do stagetab select none', 'wait 200', 'do tab studio', 'wait 500', 'do tab mixer', 'wait 300', 'do tab stage', 'wait 400')
    check('Stage (nobody) -> Studio -> Mixes -> Stage: still nobody, panel closed', closed(dump()))
    run('do stagetab select %d' % Y, 'wait 200', 'do tab studio', 'wait 500', 'do tab mixer', 'wait 300', 'do tab stage', 'wait 400')
    check('Stage (Yash) -> Studio -> Mixes -> Stage: Yash still selected', open_on(dump(), Y))

    # --- scenes: recall does not change the selection or the panel; a scene never stores them
    run('do stagetab select %d' % Y, 'wait 200', 'do stagetab scene new Edge scene', 'wait 400', 'do stagetab scene recall 0', 'wait 600')
    d = dump()
    check('a scene recalled with Yash selected: still selected, panel open (%s, %s)' % (d['selected'], d['inspectorShown']), open_on(d, Y))
    run('do stagetab select none', 'wait 200', 'do stagetab scene recall 0', 'wait 600')
    check('a scene recalled with nobody selected: still nobody, panel closed', closed(dump()))

    # --- the phone adds and removes players
    run('do stagetab select none', 'wait 200')
    n0 = len(players()); lr.cmd(a='addMember', type='bass', acoustic=False, wait=1.0)
    d = dump()
    check('the phone adds a player with Player settings closed: it stays closed, nobody selected (%d -> %d)' % (n0, len(players())), len(players()) == n0 + 1 and closed(d) and len(d['markers']) == n0 + 1)
    check('...and the lane re-flows inside the room, none overlapping', lane_ok(d) and d['room']['w'] == full)
    run('do stagetab select %d' % Y, 'wait 300')
    lr.cmd(a='addMember', type='keys', acoustic=False, wait=1.0)
    d = dump()
    check('the phone adds a player with Player settings open on Yash: still open on Yash (%d players)' % len(players()), open_on(d, Y) and lane_ok(d))
    last = players()[-1]['id']
    lr.cmd(a='removeMember', owner=last, wait=1.0)
    d = dump()
    check('the phone removes another player: Player settings stays open on Yash', open_on(d, Y) and lane_ok(d))
    lr.cmd(a='removeMember', owner=Y, wait=1.0)
    d = dump()
    print('      (the phone removed the selected player: selected %s, panel %s)' % (d['selected'], d['inspectorShown']))
    check('the phone removes the selected player: the panel is closed on nobody, or open on a player who is there', lane_ok(d) and (closed(d) or (d['inspectorShown'] and owner(d['inspector']['player']) is not None)))
    check('...and the room has the full width if it closed (%d)' % d['room']['w'], d['inspectorShown'] or d['room']['w'] == full)

    # --- removing the last player (on the desktop, the panel open on them)
    for m in players()[1:]:
        run('do stagetab remove %d now' % m['id'], 'wait 400')
    only = players()
    check('one player left (%d)' % len(only), len(only) == 1)
    run('do stagetab select %d' % only[0]['id'], 'wait 200')
    check('...selected, Player settings open', open_on(dump(), only[0]['id']))
    run('do stagetab remove %d now' % only[0]['id'], 'wait 600')
    d = dump()
    check('removing the last player: nobody selected, Player settings gone, the empty room shown (%s, %s, empty %s, card %s)' % (d['selected'], d['inspectorShown'], d['empty'], d['emptyCard']),
          closed(d) and d['empty'] and d['emptyCard'] and alive(pid))
    check('...Escape is nobody\'s, and a click on the empty room does not crash', not run('do stagetab key escape') and alive(pid))
    run('do stagetab floor', 'wait 200')
    check('...still alive', alive(pid))
    run('do stagetab add 1', 'wait 800')
    d = dump()
    check('Add player on an empty band selects the new player and opens Player settings (%s)' % d['selected'], d['selected'] != 0 and d['inspectorShown'] and len(d['markers']) == 1)
    run('do stagetab select %d' % d['selected'], 'wait 300')
    time.sleep(2.0)   # (saved with Player settings open)
finally:
    lr.stop()
check('the copy saved and exited', not alive(pid))

start_copy(drummer=False)
pid = int(open(lr.WORK + '/pid').read())
try:
    run('do tab stage', 'wait 600')
    d = dump()
    check('restarted after being open on a player: opens closed, nobody selected (%s, %s)' % (d['selected'], d['inspectorShown']), closed(d))
    run('do stagetab select %d' % players()[0]['id'], 'wait 300')
    d = dump()
    check('...selecting opens it again at a width between 280 and 380 (%s)' % d['inspectorWidth'], d['inspectorShown'] and 280 <= d['inspectorWidth'] <= 380)
finally:
    lr.stop()
check('the copy exited', not alive(pid))

print('\n%s' % ('all passed' if not failures else '%d failed' % len(failures)))
for f in failures: print('  FAIL', f)
sys.exit(1 if failures else 0)
