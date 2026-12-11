# The equipment room with its real pictures (Design/03-stage.md revision T, T3 and T4): each player's own gear at the front,
# every piece in it can be pointed at by its own shape, a change fades in and is outlined, and the live room is still right
# afterwards. A silent test copy (Tests/lr.py); never the real app; no sound. Pieces whose picture is not made yet are
# listed, not failed. Without a catalogue it stops with exit code 2.
#   python3 Tests/stage_gear_pictures.py [picture folder]      the pictures name plugins: keep them out of git
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/build-art/handoff/equipment'
ART = os.environ.setdefault('LIVEROOM_EQUIPMENT_ART', lr.REPO + '/build-art/equipment-catalogue')
if not os.path.exists(ART + '/stage.json'): print('no catalogue at ' + ART); sys.exit(2)
LIVE = lr.REPO + '/build-art/still-catalogue'
if os.path.exists(LIVE + '/stage.json'): os.environ.setdefault('LIVEROOM_STAGE_ART', LIVE)
DRIVE = lr.WORK + '/drive-equipment'
fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def run(*lines):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(600):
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
def do(line, wait=300): return run('do stagetab ' + line, 'wait %d' % wait)
def room():   # once its picture is there
    for _ in range(60):
        r = dump()['screen']['room']
        if not r.get('busy') and r.get('drawn') is not None: return r
        time.sleep(0.2)
    return r
def members(): time.sleep(0.3); return lr.get('/state')['members']
def rigs(): return {r['id']: r for m in members() for r in m['rig']}
def settle():
    for _ in range(180):
        if all(not r.get('loading') for r in rigs().values()): return
        time.sleep(0.5)

os.makedirs(SHOTS, exist_ok=True); lr.fresh_band(); shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE; os.environ['LIVEROOM_PLUGIN_PLACEHOLDER'] = '1'
lr.start(wait_for_kit=False); time.sleep(3)
try:
    settle(); run('do tab stage', 'size 1440 900', 'wait 900')
    do('select none', 900); before = [(p['spot'], p['item']) for p in dump()['roomView']['pieces']]
    for m in members():
        for r in m['rig']:
            do('select %d' % r['id'], 700); g = room(); spots = [p['spot'] for p in g['pieces']]
            name = '%s-%s' % (m['name'], r.get('label') or r['type'])
            check('%s: the room has its picture, with nothing unreadable' % name, not g['plain'] and not g['missing'] and g['shown'] == r['id'], g)
            centre = [p for p in g['pieces'] if p['member'] == r['id']]
            if not centre: print('      %s: no picture of it yet (%s)' % (name, g['drawn'] or 'empty front'))
            check('%s: all that is laid out is drawn' % name, all((p['spot'] + ' ' + p['item']) in g['drawn'] for p in g['pieces']), g['drawn'])
            for s in spots: check('%s: %s can be pointed at' % (name, s), do('screen room point ' + s, 100))
            run('shot %s/%s.png' % (SHOTS, name.lower().replace(' ', '-')))

    print('== a change')
    amps = [(m, r) for m in members() for r in m['rig'] if r['type'] == 'Guitar' and r.get('live')]
    m, r = amps[0]; do('select %d' % r['id'], 700); room(); was = r['plugin']
    do('screen gear press choose'); lists = [i for i in dump()['screen']['gear']['items'] if i['key'].startswith('plugin ') and not i['on']]
    amp = next((p['item'] for p in room()['pieces'] if p['spot'] == 'eq.amp'), None)
    do('screen gear press ' + lists[0]['key'], 100); settle()
    for _ in range(30):
        now = dump()['screen']['room']; new = next((p for p in now['pieces'] if p['spot'] == 'eq.amp'), None)
        if new and new['item'] != amp: break
        time.sleep(0.1)
    if amp and new: check('the other amp stands there, and is outlined', new['item'] != amp and new['lit'], (amp, new))
    else: print('      one of the two amps has no picture yet: %s, %s' % (amp, new))
    run('shot %s/changed.png' % SHOTS)
    do('screen gear press plugin ' + was, 900); settle(); do('screen gear back')

    print('== sizes, and the live room again')
    for w, h in ((1120, 720), (1920, 1080)):
        run('size %d %d' % (w, h), 'wait 900'); g = room(); check('%d x %d: the picture is there' % (w, h), not g['missing'] and bool(g['drawn']), g); run('shot %s/size-%d.png' % (SHOTS, w))
    run('size 1440 900', 'wait 600'); do('select none', 1500)
    after = [(p['spot'], p['item']) for p in dump()['roomView']['pieces']]; check('the whole room is the same as before', after == before, (before, after)); run('shot %s/whole-room.png' % SHOTS)
finally:
    lr.stop()
print('%d failed' % len(fails)); sys.exit(1 if fails else 0)
