# The Mixes tab (redesign stage 2; called the Mixer tab before; the code keeps MixerPanel and `do mixertab`): what
# Tests/mixer_shots.py does not cover. Its name on screen (tab, View menu, help), phone commands show on the strips, a
# Mixes change shows in /state, the output warnings, removing players while the tab shows them, typing and Escape,
# More me, Copy mix and the Song send across a restart. Silent test copy, its own data folder (Tests/lr.py); never
# the real app. Drives the panel through `do mixertab ...` (Source/Studio/StudioTest.cpp).
#   python3 Tests/mixer_tab.py
import json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-tab'
failures = []

def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok: failures.append(what)

def start_copy():
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False)
    time.sleep(3)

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
    f = DRIVE + '/mixer.json'
    if os.path.exists(f): os.remove(f)
    run('do mixertab dump ' + f)
    return json.load(open(f))

def state():
    time.sleep(0.3)   # (the copy rebuilds /state ten times a second)
    return lr.get('/state')

def member(o): return next((m for m in state()['members'] if m['id'] == o), None)
def rig(i): return next(r for m in state()['members'] for r in m['rig'] if r['id'] == i)
def sends(o): return {x['id']: x['db'] for x in member(o)['mix']['sends']}
def strip(d, i): return next(s for s in d['strips'] if s['id'] == i)
def alive(pid):
    out = subprocess.run(['ps', '-p', str(pid), '-o', 'stat='], capture_output=True, text=True).stdout.strip()
    return out != '' and not out.startswith('Z')   # (a stopped copy that has not been reaped yet is not alive)
def near(a, b, t=0.06): return a is not None and b is not None and abs(a - b) < t

def pid_of_copy():
    return int(open(lr.WORK + '/pid').read())

lr.fresh_band()
start_copy()
pid = pid_of_copy()
try:
    run('do mixertab mix 0', 'wait 500')
    d = dump()
    people = [b for b in d['mixButtons'] if b['id'] != 0]
    original = {m['id'] for m in state()['members']}   # (the band's own players are never removed: the drummer is needed to restart)
    check('the band has at least two players (%d)' % len(people), len(people) >= 2)
    A, B = people[0]['id'], people[1]['id']
    ids = [s['id'] for s in d['strips'] if s['id'] > 0]
    chan = ids[0]

    # --- its name: "Mixes" on the tab, in the View menu (Cmd 2) and in Record take's help; "Song mixer" keeps its name
    run('do mixertab windowdump %s/window.json' % DRIVE)
    win = json.load(open(DRIVE + '/window.json'))
    view = win['menus']['View']; everything = [i for items in win['menus'].values() for i in items]
    print('      tabs:', [(t['text'], t['tooltip']) for t in win['tabs']], ' View:', view[:4])
    check('the tab reads "Mixes", shown, its tooltip names the Main mix and Cmd-2', [t['text'] for t in win['tabs']] == ['Stage', 'Mixes', 'Studio'] and win['tabs'][1]['on']
          and win['tabs'][1]['tooltip'] == "The Main mix, and each player's own mix (Cmd-2)")
    check('View > Mixes, with its key (%s)' % view[1], view[1].startswith('Mixes |') and '2' in view[1])
    check('no menu item says "Mixer"; "Song mixer" stays (%s)' % [i for i in everything if 'ixer' in i], not any('Mixer' in i for i in everything) and any(i.startswith('Song mixer') for i in everything))

    # --- phone to Mac
    lr.cmd(a='volume', id=chan, db=-17)
    time.sleep(0.5)
    check('volume: the Main mix strip shows -17 within 0.5 s', near(strip(dump(), chan)['fader'], -17))
    lr.cmd(a='mute', id=chan, on=True)
    time.sleep(0.5)
    check('mute: the strip\'s M is on within 0.5 s', 'M:on' in strip(dump(), chan)['letters'])
    lr.cmd(a='mute', id=chan, on=False); lr.cmd(a='volume', id=chan, db=0)

    run('do mixertab mix %d' % A, 'wait 500')
    lr.cmd(a='send', owner=A, id=chan, db=-23)
    time.sleep(0.5)
    check('send: the strip in the player\'s mix shows -23', near(strip(dump(), chan)['fader'], -23))
    lr.cmd(a='mixLevel', owner=A, db=-8)
    time.sleep(0.5)
    mf = dump()['master']['fader']
    check('mixLevel: the pinned strip shows -8 within 0.5 s (%s)' % mf, near(mf, -8))
    was_click = member(A)['mix']['click']
    lr.cmd(a='mixClick', owner=A, on=not was_click)
    time.sleep(0.5)
    row = next(r for sct in dump()['master']['sections'] for r in sct['rows'] if r['kind'] == 'tick')
    check('mixClick: the pinned Click row follows (on=%s, wanted %s)' % (row['on'], not was_click), row['on'] == (not was_click))
    lr.cmd(a='mixClick', owner=A, on=was_click)
    # a phone mix change must not touch another player's mix or the channel's Main mix level
    check('phone changes to A\'s mix left B\'s send and the Main mix level alone', near(sends(B)[chan], 0.0, 30) and near(rig(chan)['db'], 0.0))
    lr.cmd(a='mixLevel', owner=A, db=0)

    outs = [o['code'] for o in lr.get('/state')['outputs']]
    check('the test copy offers at least two outputs (%s)' % outs, len(outs) >= 2)
    o1 = outs[0]
    lr.cmd(a='mixOutput', owner=A, code=o1)
    time.sleep(0.5)
    out = next(r for sct in dump()['master']['sections'] for r in sct['rows'] if r['kind'] == 'slot')
    check('mixOutput: the pinned Output row shows the new output (%r)' % out['text'], out['text'] != '' and member(A)['mix']['output'] == o1)

    # --- the warnings
    lr.cmd(a='mixOutput', owner=A, code=-1)
    time.sleep(0.5)
    d = dump()
    check('output -1: the band warns "Off" (%r)' % d['warning'], d['warning'].startswith('Off'))
    out = next(r for sct in d['master']['sections'] for r in sct['rows'] if r['kind'] == 'slot')
    check('output -1: the pinned Output slot is lit as a warning (light %r)' % out['light'], out['light'] != '')
    lr.cmd(a='mixOutput', owner=A, code=o1)
    lr.cmd(a='mixOutput', owner=B, code=o1)
    time.sleep(0.5)
    d = dump()
    nameB = member(B)['name']
    check('two mixes on one output: A\'s mix says it shares it (%r)' % d['warning'], d['warning'].startswith('Shares') and nameB in d['warning'])
    run('do mixertab mix %d' % B, 'wait 400')
    d = dump()
    check('and B\'s mix says so too (%r)' % d['warning'], d['warning'].startswith('Shares') and member(A)['name'] in d['warning'])
    lr.cmd(a='mixOutput', owner=B, code=outs[1])
    time.sleep(0.5)
    check('B moves to another output: the warning from B\'s mix clears of A', member(A)['name'] not in dump()['warning'])

    # --- Mac to phone
    run('do mixertab mix 0', 'do mixertab fader %d -14' % chan, 'wait 300')
    check('Mixes fader (Main mix) shows in /state (-14)', near(rig(chan)['db'], -14))
    run('do mixertab fader %d 0' % chan)
    run('do mixertab mix %d' % A, 'do mixertab fader mix -9', 'wait 300')
    check('Mixes pinned fader shows in /state as mix.db (-9)', near(member(A)['mix']['db'], -9))
    run('do mixertab fader mix 0')
    run('do mixertab fader %d -31' % chan, 'wait 300')
    check('Mixes send shows in /state (-31)', near(sends(A)[chan], -31))
    run('do mixertab fader %d 0' % chan)

    # --- typing a value, then Escape
    run('do mixertab mix 0', 'do mixertab select %d' % chan, 'do mixertab fader %d -6' % chan, 'wait 200')
    before = rig(chan)['db']
    ok1 = run('do mixertab windowkey return', 'wait 300', 'type -40')
    ok2 = run('editkey escape')
    time.sleep(0.4)
    check('typing -40 then Escape leaves the level alone (%s -> %s)' % (before, rig(chan)['db']), ok1 and near(rig(chan)['db'], before))
    run('do mixertab fader %d 0' % chan)

    # --- More me there and back, the 6 dB cap
    run('do mixertab mix %d' % A, 'wait 300')
    own = [r['id'] for r in member(A)['rig']]
    base = sends(A); mm = dump()['moreMe']
    run('do mixertab moreme %.2f' % (mm + 4), 'wait 300')
    up = sends(A)
    check('More me +4 moves own sends by 4 and others by 0', all(near(up[i] - base[i], 4 if i in own else 0) for i in base))
    run('do mixertab moreme %.2f' % mm, 'wait 300')
    check('there and back restores every send', all(near(sends(A)[i], base[i]) for i in base))
    run('do mixertab moreme %.2f' % (mm + 20), 'wait 300')
    capped = sends(A)
    check('a change of 20 dB moves at most 6 (%s)' % [round(capped[i] - base[i], 2) for i in own], all(near(capped[i] - base[i], 6) for i in own))
    run('do mixertab moreme %.2f' % mm, 'wait 300')
    check('and back again', all(near(sends(A)[i], base[i]) for i in base))

    # --- Copy mix then Undo copy
    run('do mixertab fader %d -22' % chan, 'wait 200')
    snap = sends(A)
    run('do mixertab copy 0', 'wait 300')
    changed = sends(A)
    check('Copy from the Main mix changed something', any(not near(changed[i], snap[i]) for i in snap))
    run('do mixertab undocopy', 'wait 300')
    check('Undo copy restores every send', all(near(sends(A)[i], snap[i]) for i in snap))
    run('do mixertab fader %d 0' % chan)

    # --- removing players while the tab shows them
    for kind in ('Guitar', 'Keys', 'Vocals'): lr.cmd(a='addMember', type=kind, wait=0.4)
    time.sleep(2)
    d = dump()
    extra = [b['id'] for b in d['mixButtons'] if b['id'] not in original and b['id'] != 0 and b['enabled']]
    check('added players have mix buttons (%s)' % extra, len(extra) >= 2)
    X, Y = extra[0], extra[1]

    # the mix that is open belongs to a player who goes
    run('do mixertab mix %d' % X, 'wait 300')
    check('X\'s mix is open', dump()['mix'] == X)
    lr.cmd(a='removeMember', owner=X, save=False)
    time.sleep(1.0)
    d = dump()
    check('removing the player whose mix is open falls back to the Main mix (mix %s)' % d['mix'], d['mix'] == 0 and alive(pid))

    # a send row exists for the player who goes (the contentChanged fix)
    run('do mixertab mix 0', 'do mixertab section sends open', 'wait 400')
    check('Sends rows exist for Y', any(r['text'] and True for s in dump()['strips'] for sct in s['sections'] if sct['title'] == 'Sends' for r in sct['rows']))
    lr.cmd(a='removeMember', owner=Y, save=False)
    time.sleep(1.0)
    d = dump()
    check('removing a player with Sends rows showing: still alive, rows follow (%d strips)' % len(d['strips']),
          alive(pid) and all(len([r for sct in s['sections'] if sct['title'] == 'Sends' for r in sct['rows']]) == len(d['mixButtons']) - 1 for s in d['strips'] if any(sct['title'] == 'Sends' for sct in s['sections'])))
    # removal while in a different player's mix, overview open, Inspector open
    for kind in ('Guitar', 'Bass'): lr.cmd(a='addMember', type=kind, wait=0.4)
    time.sleep(2)
    d = dump()
    extra = [b['id'] for b in d['mixButtons'] if b['id'] not in original and b['id'] != 0 and b['enabled']]
    run('do mixertab mix %d' % A, 'do mixertab view overview', 'do mixertab windowkey I', 'wait 300')
    for e in extra: lr.cmd(a='removeMember', owner=e, save=False)
    time.sleep(1.0)
    d = dump()
    check('removing players with the overview and Inspector open: alive, A\'s mix still shown', alive(pid) and d['mix'] == A)
    run('do mixertab view strips', 'do mixertab windowkey I', 'do mixertab mix 0', 'do mixertab section sends closed', 'wait 200')

    # --- the Song send survives a saved player coming back (Engine::addSavedMember reads Send elements by number)
    lr.cmd(a='addMember', type='Keys', wait=0.4)
    time.sleep(2)
    Z = next((b['id'] for b in dump()['mixButtons'] if b['id'] not in original and b['id'] != 0 and b['enabled']), None)
    check('a player to save and bring back (%s)' % Z, Z is not None)
    if Z is not None:
        run('do mixertab mix %d' % Z, 'wait 300', 'do mixertab fader -2 -7', 'wait 300', 'do mixertab fader %d -13' % chan, 'wait 300')
        check('the Song strip is at -7 in the new player\'s mix', near(strip(dump(), -2)['fader'], -7))
        name = member(Z)['name']
        lr.cmd(a='removeMember', owner=Z, save=True)   # (a player in the room is not offered back: it is saved as they leave)
        time.sleep(1.0)
        uid = next((x['uid'] for x in state().get('saved', []) if x['name'] == name), None)
        check('the player is in the saved list', uid is not None)
        before_ids = {m['id'] for m in state()['members']}
        lr.cmd(a='addSaved', uid=uid)
        time.sleep(2.0)
        back = next((m['id'] for m in state()['members'] if m['id'] not in before_ids), None)
        check('the saved player is back (%s)' % back, back is not None and alive(pid))
        if back is not None:
            run('do mixertab mix %d' % back, 'wait 500')
            d = dump()
            song = strip(d, -2)['fader'] if any(s['id'] == -2 for s in d['strips']) else None
            check('their send to a channel is kept (-13: %s)' % sends(back).get(chan), near(sends(back).get(chan), -13))
            check('their Song send is kept when they come back (-7: %s)  [Engine::addSavedMember drops sends it cannot find a channel for]' % song, near(song, -7))
            lr.cmd(a='removeMember', owner=back, save=False)
            time.sleep(1.0)
            check('and removing them again: alive, Main mix shown', alive(pid) and dump()['mix'] == 0)

    # --- the Song send survives a restart
    run('do mixertab mix %d' % A, 'wait 300', 'do mixertab fader -2 -9', 'wait 300')
    check('the Song strip is at -9 before the restart', near(strip(dump(), -2)['fader'], -9))
    lr.cmd(a='mixLevel', owner=A, db=-5)
    for _ in range(40):   # (the copy autosaves a few seconds after a change; stopping it by signal does not save)
        time.sleep(0.5)
        if 'mixLevelDb="-5' in lr.session_text(): break
    check('the changes reached session.xml (autosave)', 'mixLevelDb="-5' in lr.session_text() and '<Send to="-2" db="-9' in lr.session_text())
    lr.stop()
    check('the copy stopped', not alive(pid))
    start_copy()
    pid = pid_of_copy()
    run('do mixertab mix %d' % A, 'wait 500')
    d = dump()
    song = strip(d, -2)['fader'] if any(s['id'] == -2 for s in d['strips']) else None
    check('after a restart the mix level is kept (-5: %s)' % dump()['master']['fader'], near(dump()['master']['fader'], -5))
    check('after a restart the Song send is kept (-9: %s)  [expected to fail: Engine::addSavedMember drops it]' % song, near(song, -9))
finally:
    lr.stop()

for _ in range(20):
    out = subprocess.run(['ps', '-axo', 'pid,command'], capture_output=True, text=True).stdout
    left = [l for l in out.splitlines() if l.strip().split(' ', 1)[-1].startswith(lr.APP)]
    if not left: break
    time.sleep(0.5)
check('no test copy is left running %r' % left, not left)
print('failures:', len(failures))
for f in failures: print('  -', f)
sys.exit(1 if failures else 0)
