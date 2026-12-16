# The band's room as a phone sees it (docs/rooms-plan.md section 9, Design/09-rooms.md R9, docs/protocol.md sections 5, 6
# and 9): `room` in /state, and the phone's addMember and addSaved in a full room.
#
#  1. The Big room: `room` says woodroom-b, holds 0 (no limit), never full, no `bigger`; nine players added from a phone,
#     none refused. A new band whose room is not chosen yet: `chosen` false, the Big room's rules, nothing refused.
#  2. The Small room: four players, then `full` and `bigger` (the Big room); a fifth addMember does nothing (no player made)
#     and `lastAdd` says why to the phone that sent it (its tag, ok false, reason "full"); an instrument, a microphone
#     and an audio source are still attached in the full room; a saved player is refused while full and brought back once
#     a place is free; a saved player that does not exist is "unknown", not "full"; an unknown kind is "unknown".
#  3. Two phones adding at the same moment with one place left: exactly one player is made.
#  4. The Solo room: holds 1, full at one player, `bigger` is the Small room. A scene with two players recalled in the
#     Solo room is refused whole, and `room.sceneRefused` names the room that holds it (the Small room, not `bigger`'s
#     answer for one player more).
#  5. The page (mobile-app's part, Assets/remote.html): added below by mobile-app, in WebKit at 390 and 320 wide.
#
# Silent test copy, its own data folder and made-up bands (Tests/lr.py own_band); never the real app, never port 8750.
#   python3 Tests/phone_room.py
import json, os, shutil, sys, threading, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-phone-room'
BIG, SMALL, SOLO = lr.BIG_ROOM, lr.SMALL_ROOM, lr.SOLO_ROOM
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)

def start_copy(room=BIG):
    """a new band (no band file) in that room (None: not chosen yet), with the Stage's driver for what no phone can do"""
    lr.own_band(session=None)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False, room=room)
    time.sleep(2.0)

def stop_copy():
    lr.stop(); time.sleep(1.0)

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

def state(): return lr.get('/state')
def room(): return state()['room']
def players(): return state()['members']

def settle(test, seconds=3.0):
    """/state is rebuilt ten times a second: wait until it answers `test`"""
    s = None
    for _ in range(int(seconds * 20)):
        s = state()
        if test(s): return s
        time.sleep(0.05)
    return s

def add(kind='Guitar', tag=0, **extra):
    lr.cmd(a='addMember', type=kind, tag=tag, **extra)
    return settle(lambda s: s['room']['lastAdd']['tag'] == tag)

def add_saved(uid, tag):
    lr.cmd(a='addSaved', uid=uid, tag=tag)
    return settle(lambda s: s['room']['lastAdd']['tag'] == tag)

def last_add(s): return s['room']['lastAdd']

try:
    # 1. The Big room, and a new band with no room chosen
    print('-- 1. the Big room')
    start_copy(BIG)
    r = room()
    check('Big: id woodroom-b, named "Big room"', r['id'] == BIG and r['name'] == 'Big room', r)
    check('Big: holds 0 (no limit), not full, chosen', r['holds'] == 0 and r['full'] is False and r['chosen'] is True, r)
    check('Big: no bigger room', 'bigger' not in r, r)
    check('Big: no scene refused, lastAdd empty', 'sceneRefused' not in r and r['lastAdd'] == {'tag': 0, 'ok': True, 'reason': ''}, r)
    for i in range(9):
        s = add('Guitar' if i % 2 else 'Bass', tag=100 + i)
    check('Big: nine players added from a phone, none refused', len(s['members']) == 9 and s['room']['players'] == 9 and last_add(s)['ok'], s['room'])
    check('Big: still not full at nine', s['room']['full'] is False and 'bigger' not in s['room'], s['room'])
    stop_copy()

    start_copy(None)
    r = room()
    check('not chosen: chosen false, the Big room\'s rules', r['chosen'] is False and r['id'] == BIG and r['holds'] == 0 and not r['full'], r)
    s = add('Drums', tag=5)
    check('not chosen: a phone\'s player is not refused', len(s['members']) == 1 and last_add(s) == {'tag': 5, 'ok': True, 'reason': ''}, last_add(s))
    stop_copy()

    # 2. The Small room
    print('-- 2. the Small room')
    start_copy(SMALL)
    r = room()
    check('Small: id small-a, "Small room", holds 4, empty', r['id'] == SMALL and r['name'] == 'Small room' and r['holds'] == 4 and r['players'] == 0 and not r['full'], r)
    check('Small: bigger is the Big room even when not full', r.get('bigger') == {'id': BIG, 'name': 'Big room', 'holds': 0}, r)
    for i, kind in enumerate(['Drums', 'Guitar', 'Bass', 'Vocals']):
        s = add(kind, tag=10 + i)
        check('Small: player %d (%s) added' % (i + 1, kind), last_add(s) == {'tag': 10 + i, 'ok': True, 'reason': ''} and s['room']['players'] == i + 1, last_add(s))
    r = s['room']
    check('Small at 4: full', r['full'] is True and r['players'] == 4, r)
    check('Small at 4: bigger is the Big room', r.get('bigger', {}).get('id') == BIG and r['bigger']['name'] == 'Big room', r)
    ids = [m['id'] for m in s['members']]
    s = add('Keys', tag=20)
    check('Small full: a fifth addMember makes nobody', [m['id'] for m in s['members']] == ids and s['room']['players'] == 4, [m['id'] for m in s['members']])
    check('Small full: lastAdd tells the phone why (tag, ok false, "full")', last_add(s) == {'tag': 20, 'ok': False, 'reason': 'full'}, last_add(s))
    s = add('Banjo', tag=21)
    check('an unknown kind is "unknown", not "full"', last_add(s) == {'tag': 21, 'ok': False, 'reason': 'unknown'}, last_add(s))

    guitarist = next(m for m in s['members'] if m['what'] == 'Guitar')
    rig_before = len(guitarist['rig'])
    lr.cmd(a='attach', owner=guitarist['id'], type='Keys', wait=0.5)
    lr.cmd(a='attach', owner=guitarist['id'], type='source', wait=0.5)
    s = settle(lambda s: len(next(m for m in s['members'] if m['id'] == guitarist['id'])['rig']) >= rig_before + 2)
    g = next(m for m in s['members'] if m['id'] == guitarist['id'])
    check('Small full: an instrument and an audio source still attached', len(g['rig']) == rig_before + 2 and s['room']['players'] == 4, (rig_before, len(g['rig'])))
    bassist = next(m for m in s['members'] if m['what'] == 'Bass')
    if bassist['canAddMic']:
        lr.cmd(a='attach', owner=bassist['id'], type='Vocals', wait=0.5)
        s = state(); b = next(m for m in s['members'] if m['id'] == bassist['id'])
        check('Small full: a microphone still attached', any(x.get('mic') for x in b['rig']) and s['room']['players'] == 4 and s['room']['full'], [x.get('mic') for x in b['rig']])
    else:
        check('Small full: the bass player can take a microphone', False, bassist)

    # a saved player: refused while full, brought back once a place is free
    lr.cmd(a='removeMember', owner=bassist['id'], save=True, wait=0.5)
    s = settle(lambda s: len(s['saved']) == 1 and s['room']['players'] == 3)
    check('a player saved and removed: 3 players, not full', s['room']['players'] == 3 and not s['room']['full'] and len(s['saved']) == 1, s['room'])
    uid = s['saved'][0]['uid']
    s = add('Keys', tag=30)
    check('the fourth place taken by a new player: full again', last_add(s)['ok'] and s['room']['full'], s['room'])
    ids = [m['id'] for m in s['members']]
    s = add_saved(uid, tag=31)
    check('Small full: addSaved makes nobody', [m['id'] for m in s['members']] == ids and len(s['saved']) == 1, [m['id'] for m in s['members']])
    check('Small full: addSaved says "full"', last_add(s) == {'tag': 31, 'ok': False, 'reason': 'full'}, last_add(s))
    keys = next(m for m in s['members'] if m['id'] not in [guitarist['id']] and m['what'] == 'Keys')
    lr.cmd(a='removeMember', owner=keys['id'], save=False, wait=0.5)
    s = settle(lambda s: s['room']['players'] == 3)
    s = add_saved('no-such-player', tag=32)
    check('a saved player that does not exist is "unknown", not "full"', last_add(s) == {'tag': 32, 'ok': False, 'reason': 'unknown'} and s['room']['players'] == 3, last_add(s))
    s = add_saved(uid, tag=33)
    check('a place free: the saved player comes back', last_add(s) == {'tag': 33, 'ok': True, 'reason': ''} and s['room']['players'] == 4 and s['room']['full'] and s['saved'] == [], (last_add(s), s['room']))

    # 3. Two phones adding at the same moment with one place left
    print('-- 3. two phones at once')
    last = s['members'][-1]
    lr.cmd(a='removeMember', owner=last['id'], save=False, wait=0.5)
    s = settle(lambda s: s['room']['players'] == 3)
    check('one place left', s['room']['players'] == 3 and not s['room']['full'], s['room'])
    ids = [m['id'] for m in s['members']]
    go = threading.Barrier(2)
    def phone(tag, kind):
        go.wait(); lr.cmd(a='addMember', type=kind, tag=tag)
    t = [threading.Thread(target=phone, args=(41, 'Guitar')), threading.Thread(target=phone, args=(42, 'Keys'))]
    for x in t: x.start()
    for x in t: x.join()
    time.sleep(0.6)
    s = state()
    new = [m for m in s['members'] if m['id'] not in ids]
    check('two at once: exactly one player made', len(new) == 1 and s['room']['players'] == 4 and s['room']['full'], [m['what'] for m in new])
    check('two at once: lastAdd is the second, refused as full', last_add(s)['tag'] in (41, 42) and last_add(s)['ok'] is False and last_add(s)['reason'] == 'full', last_add(s))
    stop_copy()

    # 4. The Solo room, and a scene refused for the room
    print('-- 4. the Solo room')
    start_copy(SOLO)
    r = room()
    check('Solo: id solo-a, "Solo room", holds 1', r['id'] == SOLO and r['name'] == 'Solo room' and r['holds'] == 1 and not r['full'], r)
    s = add('Guitar', tag=50)
    check('Solo: one player, full', last_add(s)['ok'] and s['room']['full'] and s['room']['players'] == 1, s['room'])
    check('Solo full: bigger is the Small room', s['room'].get('bigger') == {'id': SMALL, 'name': 'Small room', 'holds': 4}, s['room'])
    s = add('Drums', tag=51)
    check('Solo full: a second player refused, "full"', last_add(s) == {'tag': 51, 'ok': False, 'reason': 'full'} and len(s['members']) == 1, last_add(s))
    stop_copy()

    start_copy(BIG)
    add('Drums', tag=60); s = add('Guitar', tag=61)
    lr.cmd(a='scene', n=-1, wait=0.5)
    drummer = next(m for m in s['members'] if m['what'] == 'Drums')
    lr.cmd(a='removeMember', owner=drummer['id'], save=False, wait=0.5)
    check('moved to the Solo room with one player', run('do engine room ' + SOLO) and settle(lambda s: s['room']['id'] == SOLO)['room']['id'] == SOLO)
    check('no scene refused yet', 'sceneRefused' not in room(), room())
    lr.cmd(a='scene', n=0, wait=0.6)
    s = settle(lambda s: 'sceneRefused' in s['room'])
    r = s['room']
    check('a two-player scene in the Solo room: refused whole (still one player)', len(s['members']) == 1 and r['players'] == 1, r)
    sr = r.get('sceneRefused', {})
    check('sceneRefused: the scene, its players and the room\'s limit', sr.get('scene') == 0 and sr.get('players') == 2 and sr.get('holds') == 1 and isinstance(sr.get('name'), str) and sr['name'] != '', sr)
    check('sceneRefused: roomFor is the Small room (the room that holds the scene)', sr.get('roomFor') == {'id': SMALL, 'name': 'Small room', 'holds': 4}, sr)
    check('a move forgets the refusal', run('do engine room ' + SMALL) and 'sceneRefused' not in settle(lambda s: 'sceneRefused' not in s['room'])['room'])
    stop_copy()

finally:
    stop_copy()
    left = os.popen('ps -axo pid,command | grep "build-drums.*MacOS/Live Room" | grep -v grep').read().strip()
    if left: print('a test copy is still running:', left)

print('\n%d checks, %d failed' % (count[0], len(failures)))
for f in failures: print('  FAIL', f)
sys.exit(1 if failures else 0)
