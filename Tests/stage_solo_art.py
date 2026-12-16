# The Solo room's catalogue in a test copy (docs/rooms-plan.md step A2: the stage-artist's trial, LIVEROOM_SOLO_ART).
# The made-up band (Tests/lr.py, NO_PLUGINS) cut to one player, Yash (his microphone, his electric live on the built-in
# amp, his acoustic on standby), moved to the Solo room, with LIVEROOM_SOLO_ART naming a catalogue folder:
#   - the Stage reads it: photoreal, the band's room solo-a, the folder the one given, a picture on screen;
#   - Yash stands at the one place, "solo";
#   - a picture to look at: the room with Yash in it (01-solo-yash.png) and the Stage's dump beside it.
# The storage area and the stool are drawn only once the reader has them (step U2); until then the catalogue's storage
# and stool spots are read and not drawn, which this check does not judge. Silent test copy, its own data folder; never
# the real app. Nothing is recorded or heard.
#   python3 Tests/stage_solo_art.py <catalogue folder> [picture folder]      (default build-art/rooms-a2/shots)
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

if len(sys.argv) < 2 or not os.path.exists(os.path.join(sys.argv[1], 'stage.json')):
    print('NOT RUN: name the Solo room catalogue folder (one with a stage.json)'); sys.exit(lr.SKIPPED)
ART = os.path.abspath(sys.argv[1])
SHOTS = os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else lr.REPO + '/build-art/rooms-a2/shots'
DRIVE = lr.WORK + '/drive-stagesolo'
SIZE = (1440, 900)

fails = []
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
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))
def state(): time.sleep(0.3); return lr.get('/state')
def settled(d, room):
    for _ in range(40):
        if d.get('roomShown') == room and (not d.get('photoreal') or (d.get('roomView') or {}).get('frame')): return d
        time.sleep(0.3); d = dump()
    return d

os.makedirs(SHOTS, exist_ok=True)
lr.made_up_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
for v in ('LIVEROOM_STAGE_ART', 'LIVEROOM_SMALL_ART', 'LIVEROOM_SOLO_ART', 'LIVEROOM_NO_STAGE_ART'): os.environ.pop(v, None)
os.environ['LIVEROOM_SOLO_ART'] = ART
lr.start(wait_for_kit=False, args=('--size', str(SIZE[0]), str(SIZE[1])))
try:
    time.sleep(2)
    run('do tab stage', 'size %d %d' % SIZE, 'wait 800')
    members = state()['members']
    yash = next(m for m in members if 'Yash' in m['name'])
    for m in members:
        if m['id'] != yash['id']:
            run('do stagetab remove %d now' % m['id'], 'wait 600')
    run('do engine room ' + lr.SOLO_ROOM, 'wait 1500')
    d = settled(dump(), lr.SOLO_ROOM)
    print('   the Stage: photoreal %s, room %s, folder %s' % (d.get('photoreal'), d.get('roomShown'), d.get('artFolder')))
    check('the Solo room\'s pictures are read (photoreal, room solo-a, the folder given)',
          d.get('photoreal') is True and d.get('roomShown') == lr.SOLO_ROOM and os.path.realpath(d.get('artFolder', '')) == os.path.realpath(ART), d.get('artFolder'))
    check('...and a picture is on screen', bool((d.get('roomView') or {}).get('frame')))
    st = state()
    print('   players: %s' % [(m['name'], m.get('station'), m.get('notInRoom')) for m in st['members']])
    check('Yash stands at the one place, "solo"', any(m['id'] == yash['id'] and m.get('station') == 'solo' for m in st['members']), [m.get('station') for m in st['members']])
    run('do stagetab quiet', 'wait 1200', 'shot %s/01-solo-yash.png' % SHOTS)
    json.dump(d, open(SHOTS + '/01-dump.json', 'w'), indent=1)
finally:
    lr.stop()
    os.environ.pop('LIVEROOM_SOLO_ART', None)

print('%d failed' % len(fails) if fails else 'all passed')
sys.exit(1 if fails else 0)
