# Pictures of a room's catalogue in a test copy (docs/rooms-plan.md step A3: the stage-artist's look at each room's full
# catalogue): the made-up band (Mason on drums, Yash singing with an electric and an acoustic, John on bass) in the room,
# then the storage area full (Yash's spare guitars on the rack, as many as it has slots, a keyboard at every wall spot,
# a second kit in its cases, all on standby), then the room empty (every player taken out). Checks only that the Stage
# draws the given pictures and what it draws where (the dump's pieces); how it looks is for whoever looks at the shots.
#   python3 Tests/stage_room_shots.py <big|small|solo> <catalogue folder> [picture folder] [--size W H]   (default 1240 x 775)
# The catalogue folder is given to the copy as LIVEROOM_STAGE_ART, LIVEROOM_SMALL_ART or LIVEROOM_SOLO_ART.
# Silent test copy, its own data folder (Tests/lr.py); never the real app, never port 8750. Nothing is recorded or heard.
import functools, json, os, shutil, sys, time
print = functools.partial(print, flush=True)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SIZE = (1240, 775)
if '--size' in sys.argv:
    i = sys.argv.index('--size'); SIZE = (int(sys.argv[i + 1]), int(sys.argv[i + 2])); del sys.argv[i:i + 3]
ROOMS = {'big': (lr.BIG_ROOM, 'LIVEROOM_STAGE_ART'), 'small': (lr.SMALL_ROOM, 'LIVEROOM_SMALL_ART'), 'solo': (lr.SOLO_ROOM, 'LIVEROOM_SOLO_ART')}
if len(sys.argv) < 3 or sys.argv[1] not in ROOMS or not os.path.exists(os.path.join(sys.argv[2], 'stage.json')):
    print('NOT RUN: give a room (big, small or solo) and its catalogue folder (one with a stage.json)'); sys.exit(lr.SKIPPED)
ROOM, VAR = ROOMS[sys.argv[1]]
ART = os.path.abspath(sys.argv[2])
SHOTS = os.path.abspath(sys.argv[3]) if len(sys.argv) > 3 else lr.WORK + '/shots-room-' + sys.argv[1]
DRIVE = lr.WORK + '/drive-room-shots'
CAT = json.load(open(ART + '/stage.json'))
SLOTS = len([s for s in CAT['spots'] if s.get('station') == 'store' and s.get('kind') == 'rack'])
WALLS = len([s for s in CAT['spots'] if s.get('station') == 'store' and s.get('kind') == 'wall'])

fails, total = [], [0]
def check(what, ok, detail=''):
    total[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else ''))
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
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f, encoding='utf-8'))
def state(): time.sleep(0.3); return lr.get('/state')
def settled():
    d = dump()
    for _ in range(40):
        if d.get('roomShown') == ROOM and (d.get('roomView') or {}).get('frame'): return d
        time.sleep(0.3); d = dump()
    return d
def pieces(d): return (d.get('roomView') or {}).get('pieces', [])
def shot(name): run('wait 1200', 'shot %s/%s' % (SHOTS, name))
def rig(pid): return next(m for m in state()['members'] if m['id'] == pid)['rig']

os.makedirs(SHOTS, exist_ok=True)
lr.made_up_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
for v in ('LIVEROOM_STAGE_ART', 'LIVEROOM_SMALL_ART', 'LIVEROOM_SOLO_ART', 'LIVEROOM_NO_STAGE_ART'): os.environ.pop(v, None)
os.environ[VAR] = ART
print('-- %s (%s) from %s, at %d x %d; %d rack slots, %d wall spots' % (sys.argv[1], ROOM, ART, SIZE[0], SIZE[1], SLOTS, WALLS))
lr.start(wait_for_kit=False, args=('--size', str(SIZE[0]), str(SIZE[1])), room=ROOM)
try:
    time.sleep(2)
    run('do tab stage', 'size %d %d' % SIZE, 'wait 800')
    members = state()['members']
    if ROOM == lr.SOLO_ROOM:                          # (the Solo room holds one player: Yash, the others out)
        for m in members:
            if 'Yash' not in m['name']: run('do stagetab remove %d now' % m['id'], 'wait 600')
        members = state()['members']
    run('do engine room ' + ROOM, 'wait 1500')
    yash = next(m for m in members if 'Yash' in m['name'])
    electric = next(r['id'] for r in rig(yash['id']) if r['live'] and r['type'] != 'Vocals')

    # 1. the band
    d = settled()
    check('the Stage draws the given pictures (photoreal %s, room %s, folder %s)' % (d.get('photoreal'), d.get('roomShown'), d.get('artFolder')),
          bool(d.get('photoreal')) and d.get('roomShown') == ROOM)
    print('   the band: %s' % sorted('%s=%s' % (p['spot'], p['item']) for p in pieces(d)))
    check('a stool at each place with a live guitar or bass on its stand',
          all(any(q['spot'] == p['spot'].split('.')[0] + '.stool' for q in pieces(d)) for p in pieces(d) if p['spot'].endswith('.stand')))
    shot('1-%s-band.png' % sys.argv[1])

    # 2. the storage area full: Yash's spares on standby
    for _ in range(SLOTS):
        run('do stagetab add 1 to %d' % yash['id'], 'wait 400')
    for _ in range(WALLS):
        run('do stagetab add 3 to %d' % yash['id'], 'wait 400')
    run('do stagetab add 0 to %d' % yash['id'], 'wait 400')
    run('do stagetab live %d' % electric, 'wait 900', 'do stagetab select none', 'wait 600')
    d = settled()
    store = sorted(p['spot'] for p in pieces(d) if p['spot'].startswith('store.'))
    print('   stored: %s' % store)
    check('the rack full: its frame and its %d slots' % SLOTS, SLOTS == 0 or ('store.rack' in store and all('store.rack%d' % k in store for k in range(1, SLOTS + 1))))
    check('a keyboard at each of the %d wall spots' % WALLS, all('store.wall%d' % k in store for k in range(1, WALLS + 1)))
    check('a kit in its cases', 'store.cases' in store)
    shot('2-%s-storage-full.png' % sys.argv[1])

    # 3. the room empty
    for m in state()['members']:
        run('do stagetab remove %d now' % m['id'], 'wait 600')
    d = settled()
    check('the room empty: nothing drawn (%s)' % [p['spot'] for p in pieces(d)], not pieces(d))
    shot('3-%s-empty.png' % sys.argv[1])
finally:
    lr.stop()
print('%d checks, %d failed%s; pictures in %s' % (total[0], len(fails), (': ' + '; '.join(fails)) if fails else '', SHOTS))
sys.exit(1 if fails else 0)
