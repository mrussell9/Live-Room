# The Stage's Player settings (owner's review 2026-12-08: since revision S it stands beside a
# player's screen, which Whole room, Escape or a click on empty floor closes), the edges Tests/stage_tab.py does not reach: the Add player sheet open while it closes, Escape and a click on the floor
# while a name is being typed in it, removing the last player, the selection across the tabs (both ways, an instrument, the Mix
# strip, the Studio), scenes, a restart after it was open, and the phone adding and removing players while it is closed or open.
# Silent test copy with its own data folder (Tests/lr.py); never the real app. Nothing here records or makes sound.
#   python3 Tests/stage_edges.py
import json, os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, strip

DRIVE = lr.WORK + '/drive-stageedges'
failures = []

def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok: failures.append(what)

def start_copy(args=()):
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False, args=args)   # (also a band with no drummer: it never waits for one)
    time.sleep(3)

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
def lane_ok(d): return not strip.problems(d)   # (the band strip's rule, P3)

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

    # --- Add player with a player's screen open: the screen goes away first (a plugin would be above the sheet: revision S, S5)
    run('do stagetab select %d' % Y, 'wait 600', 'do stagetab settings on', 'wait 200')
    check('Yash selected, Player settings open', open_on(dump(), Y))
    run('do stagetab sheet on', 'wait 900')
    d = dump()
    check('Add player: the whole room, and the sheet over it (%s, %s)' % (d['sheet'], d['selected']), d['sheet'] and closed(d))
    run('do stagetab key escape', 'wait 300')
    d = dump()
    check('Escape closes the sheet, in the whole room (%s, %s)' % (d['sheet'], d['selected']), not d['sheet'] and closed(d))
    run('do stagetab select %d' % Y, 'wait 600', 'do stagetab sheet on', 'do stagetab key escape', 'wait 900')
    check('Escape while the screen is still going away: the sheet does not come', not dump()['sheet'])
    run('do stagetab sheet on', 'wait 300', 'do stagetab floor', 'wait 300')
    d = dump()
    print('      (a click on empty floor with the sheet open: sheet %s, selected %s)' % (d['sheet'], d['selected']))
    before = len(players())
    run('do stagetab sheet tile 3', 'do stagetab sheet name Edge', 'wait 200', 'do stagetab sheet add', 'wait 900')
    d = dump()
    new = next((m for m in players() if m['name'] == 'Edge'), None)
    check('Add on the sheet adds the player (%d -> %d) and opens their screen' % (before, len(players())), new is not None and len(players()) == before + 1 and d['selected'] == new['id'] and d['screen']['open'] and not d['sheet'])

    # --- a name being typed in Player settings
    run('do stagetab select %d' % Y, 'wait 600', 'do stagetab settings on', 'wait 200')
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
    run('do stagetab key escape', 'wait 700')
    check('...a second Escape (no field) then goes back to the whole room', closed(dump()))
    # a half-typed name, then the three ways out: what happens to the name?
    for how, tail, lines in (('Whole room', 'x', ['do stagetab screen press back']), ('a click on empty floor', 'floor', ['do stagetab floor']), ('Escape on the Stage', 'esc', ['do stagetab key escape'])):
        typed = 'Zed ' + tail
        run('do stagetab select %d' % Y, 'wait 600', 'do stagetab settings on', 'do stagetab typing player ' + typed, 'wait 200', *lines, 'wait 700')
        d = dump(); name = owner(Y)['name']
        print('      (%s with "%s" typed: Yash is now %r, panel %s)' % (how, typed, name, 'closed' if closed(d) else 'open'))
        check('%s goes back to the whole room with a name half typed' % how, closed(d))
        check('%s: the name is the typed one or the old one, never empty or half (%r)' % (how, name), name in (was, typed))
        run('do stagetab select %d' % Y, 'do stagetab name player %s' % was, 'wait 300')   # (put it back)
        run('do stagetab select none', 'wait 200')
    check('the copy is alive after all of that', alive(pid))

    # --- selection across the tabs
    run('do stagetab select %d' % Y, 'wait 600', 'do stagetab settings on', 'do tab mixer', 'wait 300', 'do tab stage', 'wait 300')
    check('Stage -> Mixes -> Stage: Yash is still selected, panel open', open_on(dump(), Y))
    run('do tab mixer', 'wait 300', 'do mixertab select none', 'wait 200', 'do tab stage', 'wait 300')
    d = dump()
    print('      (Mixes with its selection cleared, back on the Stage: selected %s, panel %s)' % (d['selected'], d['inspectorShown']))
    # (information only: no click on Mixes leaves nobody selected, only this hook does; the Stage keeps its own selection then)
    run('do stagetab select none', 'wait 700', 'do tab mixer', 'wait 300')
    ych = owner(Y)['rig'][0]['id']
    run('do mixertab select %d' % ych, 'wait 200', 'do tab stage', 'wait 400')
    d = dump()
    check('Mixes: a channel selected there, then the Stage: the whole room stays the whole room (revision S) (%s)' % d['selected'], closed(d))
    run('do stagetab select %d' % J, 'wait 600', 'do tab mixer', 'wait 300', 'do mixertab select %d' % ych, 'wait 200', 'do tab stage', 'wait 500')
    d = dump()
    check('...with a player\'s screen open: the channel chosen on Mixes is the one shown (%s)' % d['selected'], d['selected'] == ych and d['screen']['open'])
    # an instrument that is not the player's first
    run('do stagetab add 1 to %d' % J, 'wait 500')
    extra = max(r['id'] for r in owner(J)['rig'])
    run('do stagetab select %d' % Y, 'wait 600', 'do tab mixer', 'wait 300', 'do mixertab select %d' % extra, 'wait 200', 'do tab stage', 'wait 500')
    d = dump()
    check('a second instrument selected on Mixes, then the Stage: that instrument is shown, on John\'s screen (%s)' % d['selected'],
          d['selected'] == extra and d['screen']['open'] and d['screen']['shown'] == extra)
    run('do tab mixer', 'wait 300', 'do mixertab select mix', 'wait 200', 'do tab stage', 'wait 300')
    d = dump()
    print('      (the Mix strip selected on Mixes, back on the Stage: selected %s, panel %s)' % (d['selected'], d['inspectorShown']))
    check('...the Mix strip is no player: nobody is left half selected (closed on nobody, or open on a real player)', closed(d) or (d['selected'] > 0 and d['screen']['open']))
    # the Studio
    run('do stagetab select %d' % Y, 'wait 600', 'do stagetab settings on', 'do tab studio', 'wait 500', 'do tab stage', 'wait 400')
    check('Stage -> Studio -> Stage: Yash still selected, panel open', open_on(dump(), Y))
    run('do stagetab select none', 'wait 700', 'do tab studio', 'wait 500', 'do tab mixer', 'wait 300', 'do tab stage', 'wait 400')
    check('Stage (nobody) -> Studio -> Mixes -> Stage: still nobody, panel closed', closed(dump()))
    run('do stagetab select %d' % Y, 'wait 600', 'do stagetab settings on', 'do tab studio', 'wait 500', 'do tab mixer', 'wait 300', 'do tab stage', 'wait 400')
    check('Stage (Yash) -> Studio -> Mixes -> Stage: Yash still selected', open_on(dump(), Y))

    # --- scenes: recall does not change the selection or the panel; a scene never stores them
    run('do stagetab select %d' % Y, 'wait 600', 'do stagetab settings on', 'do stagetab scene new Edge scene', 'wait 400', 'do stagetab scene recall 0', 'wait 600')
    d = dump()
    check('a scene recalled with Yash selected: still selected, panel open (%s, %s)' % (d['selected'], d['inspectorShown']), open_on(d, Y))
    run('do stagetab select none', 'wait 700', 'do stagetab scene recall 0', 'wait 600')
    check('a scene recalled with nobody selected: still nobody, panel closed', closed(dump()))

    # --- the phone adds and removes players
    run('do stagetab select none', 'wait 700')
    n0 = len(players()); lr.cmd(a='addMember', type='bass', acoustic=False, wait=1.0)
    d = dump()
    check('the phone adds a player with Player settings closed: it stays closed, nobody selected (%d -> %d)' % (n0, len(players())), len(players()) == n0 + 1 and closed(d) and len(d['markers']) == n0 + 1)
    check('...and the band strip re-flows under the room, none overlapping', lane_ok(d) and d['room']['w'] == full)
    run('do stagetab select %d' % Y, 'wait 600', 'do stagetab settings on', 'wait 200')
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
    check('the phone removes the player shown: the whole room, and the help line says who went (%r)' % d['said'], lane_ok(d) and closed(d) and d['said'] == 'Yash is not in the band now.')
    check('...and the room has the full width (%d)' % d['room']['w'], d['room']['w'] == full)

    # --- removing the last player (on the desktop, the panel open on them)
    for m in players()[1:]:
        run('do stagetab remove %d now' % m['id'], 'wait 400')
    only = players()
    check('one player left (%d)' % len(only), len(only) == 1)
    run('do stagetab select %d' % only[0]['id'], 'wait 600', 'do stagetab settings on', 'wait 200')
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
    check('Add player on an empty band opens the new player\'s screen (%s)' % d['selected'], d['selected'] != 0 and d['screen']['open'] and len(d['markers']) == 1)
    run('do stagetab select %d' % d['selected'], 'do stagetab settings on', 'wait 300')
    time.sleep(2.0)   # (saved with Player settings open)
finally:
    lr.stop()
check('the copy saved and exited', not alive(pid))

start_copy()
pid = int(open(lr.WORK + '/pid').read())
try:
    run('do tab stage', 'wait 600')
    d = dump()
    check('restarted after being open on a player: opens closed, nobody selected (%s, %s)' % (d['selected'], d['inspectorShown']), closed(d))
    run('do stagetab select %d' % players()[0]['id'], 'wait 600', 'do stagetab settings on', 'wait 300')
    d = dump()
    check('...and it opens again beside a player at a width between 280 and 380 (%s)' % d['inspectorWidth'], d['inspectorShown'] and 280 <= d['inspectorWidth'] <= 380)
finally:
    lr.stop()
check('the copy exited', not alive(pid))

print('\n%s' % ('all passed' if not failures else '%d failed' % len(failures)))
for f in failures: print('  FAIL', f)
sys.exit(1 if failures else 0)
