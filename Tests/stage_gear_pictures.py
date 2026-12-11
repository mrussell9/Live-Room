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
    do('select none', 900); wholeNow = dump()['roomView']['pieces']; before = [(p['spot'], p['item']) for p in wholeNow]
    made = json.load(open(os.environ['LIVEROOM_STAGE_ART'] + '/stage.json'))['layers'] if os.environ.get('LIVEROOM_STAGE_ART') else {}
    def agree(name, rid, eq):   # the equipment room and the whole room show the same amp, instrument, board, kit and keys for one instrument
        for p in eq:
            kind = p['spot'].split('.')[1]
            if kind not in ('amp', 'stand', 'board', 'kit', 'keys'): continue
            there = [w for w in wholeNow if w['member'] == rid and w['spot'].split('.')[1] == kind]
            if there: check('%s: the whole room has the same %s (%s)' % (name, kind, p['item']), there[0]['item'] == p['item'], (p['item'], there[0]['spot'], there[0]['item']))
            elif any(p['item'] in made.get(sp, []) for sp in made if sp.endswith('.' + kind)): print('      %s: the whole room shows no %s for it (it is not shown there: %s)' % (name, kind, p['item']))
            else: print('NOT CHECKED: %s\'s %s in the whole room (no picture of %s there)' % (name, kind, p['item']))
    for m in members():
        for r in m['rig']:
            do('select %d' % r['id'], 700); g = room(); spots = [p['spot'] for p in g['pieces']]
            name = '%s-%s' % (m['name'], r.get('label') or r['type'])
            check('%s: the room has its picture, with nothing unreadable' % name, not g['plain'] and not g['missing'] and g['shown'] == r['id'], g)
            centre = [p for p in g['pieces'] if p['member'] == r['id']]
            if not centre: print('      %s: no picture of it yet (%s)' % (name, g['drawn'] or 'empty front'))
            check('%s: all that is laid out is drawn' % name, all((p['spot'] + ' ' + p['item']) in g['drawn'] for p in g['pieces']), g['drawn'])
            for s in spots: check('%s: %s can be pointed at' % (name, s), do('screen room point ' + s, 100))
            agree(name, r['id'], centre)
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

    print('== the whole way: the room, a player, another guitar, another plugin, and the room again')
    do('select none', 1500); whole = {(p['spot'], p['item']) for p in dump()['roomView']['pieces'] if p['member'] == r['id']}
    run('shot %s/way-1-room.png' % SHOTS); do('select %d' % r['id'], 900); room(); run('shot %s/way-2-gear.png' % SHOTS)
    looks = [i for i in dump()['screen']['gear']['items'] if i['key'].startswith('look ')]; had = next(i['key'] for i in looks if i['on'])
    stood = next((p['item'] for p in room()['pieces'] if p['spot'] == 'eq.stand'), None)
    do('screen gear press ' + next(i['key'] for i in looks if not i['on']), 900); now = room(); stands = next((p['item'] for p in now['pieces'] if p['spot'] == 'eq.stand'), None)
    check('the other guitar stands in the equipment room', stands is not None and stands != stood and 'eq.stand ' + stands in now['drawn'], (stood, stands, now['drawn']))
    run('shot %s/way-3-another-guitar.png' % SHOTS)
    do('screen gear press choose'); do('screen gear press ' + lists[0]['key'], 300); settle(); do('screen gear back', 1200); now = room()
    plays = next((p['item'] for p in now['pieces'] if p['spot'] == 'eq.amp'), None)
    check('the other plugin\'s amp stands there', plays is not None and plays != amp and 'eq.amp ' + plays in now['drawn'], (amp, plays))
    run('shot %s/way-4-another-plugin.png' % SHOTS); do('select none', 1300)
    run('shot %s/way-5-room-outlined.png' % SHOTS); time.sleep(1.5)
    then = {(p['spot'], p['item']) for p in dump()['roomView']['pieces'] if p['member'] == r['id']}
    made = json.load(open(os.environ['LIVEROOM_STAGE_ART'] + '/stage.json'))['layers'] if os.environ.get('LIVEROOM_STAGE_ART') else {}
    at = next(s for s, _ in whole if s.endswith('.stand')).split('.')[0]; family = plays.split('_')[0]   # (the two rooms need not have the same one of a plugin's amps yet)
    if stands in made.get(at + '.stand', []): check('the whole room has the new guitar', any(i == stands for _, i in then), (whole, then))
    else: print('NOT CHECKED: the new guitar in the whole room (no picture of %s at %s yet)' % (stands, at))
    if plays in made.get(at + '.amp', []) or any(i.startswith(family) for s, i in then if s.endswith('.amp')): check('...and the new amp', any(i.startswith(family) for s, i in then if s.endswith('.amp')), (whole, then))
    else: print('NOT CHECKED: the new amp in the whole room (no picture of %s at %s yet)' % (plays, at))
    run('shot %s/way-6-room.png' % SHOTS); do('select %d' % r['id'], 900)
    do('screen gear press ' + had); do('screen gear press choose'); do('screen gear press plugin ' + was, 900); settle(); do('screen gear back')

    print('== sizes, and the live room again')
    for w, h in ((1120, 720), (1920, 1080)):
        run('size %d %d' % (w, h), 'wait 900'); g = room(); check('%d x %d: the picture is there' % (w, h), not g['missing'] and bool(g['drawn']), g); run('shot %s/size-%d.png' % (SHOTS, w))
    run('size 1440 900', 'wait 600'); do('select none', 1500)
    after = [(p['spot'], p['item']) for p in dump()['roomView']['pieces']]; check('the whole room is the same as before', after == before, (before, after)); run('shot %s/whole-room.png' % SHOTS)
finally:
    lr.stop()
print('%d failed' % len(fails)); sys.exit(1 if fails else 0)
