# The storage area and the stool, drawn (docs/rooms-plan.md step U2; sections 11 to 13; Design/09-rooms.md R7).
# The made-up band (Tests/lr.py, NO_PLUGINS) cut to one player, Yash (his microphone, his electric live, his acoustic on
# standby), in the Solo room, with LIVEROOM_SOLO_ART naming the Solo room's trial catalogue (the stage-artist's A2):
#   1. the acoustic stands on the guitar rack (store.rack1), the rack's frame with it, the stool beside the live electric;
#      Gear's line on the acoustic says "Put away on the guitar rack in the live room."
#   2. pointing at it names it ("Yash's acoustic, on the guitar rack, on standby. · Click: Yash's gear"); a click opens
#      Yash's Gear with the acoustic chosen, and it stays on standby (a click never makes anything live)
#   3. a keyboard and a kit of his on standby: against the wall (store.wall1) and in their cases (store.cases)
#   4. more guitars than the rack's slots: the first ones drawn, the last one's Gear line says the guitar rack is full
#   5. the acoustic live: it leaves the rack (and the stool stands with it); with nothing on standby, no frame
# Pictures to look at: 01 to 04 in the picture folder. Silent test copy, its own data folder; never the real app.
#   python3 Tests/stage_storage.py <Solo room catalogue folder> [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

if len(sys.argv) < 2 or not os.path.exists(os.path.join(sys.argv[1], 'stage.json')):
    print('NOT RUN: name the Solo room catalogue folder (one with a stage.json)'); sys.exit(lr.SKIPPED)
ART = os.path.abspath(sys.argv[1])
SHOTS = os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else lr.WORK + '/shots-storage'
DRIVE = lr.WORK + '/drive-storage'
SIZE = (1440, 900)
DOT = ' · '

fails, total = [], [0]
def check(what, ok, detail=''):
    total[0] += 1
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
    run('do stagetab dump ' + f); return json.load(open(f, encoding='utf-8'))
def state(): time.sleep(0.3); return lr.get('/state')
def settled():
    d = dump()
    for _ in range(40):
        rv = d.get('roomView') or {}
        if d.get('roomShown') == lr.SOLO_ROOM and rv.get('frame'): return d
        time.sleep(0.3); d = dump()
    return d
def pieces(d): return (d.get('roomView') or {}).get('pieces', [])
def at(d, spot): return [p for p in pieces(d) if p['spot'] == spot]
def gear_text(d): return ' '.join((p[1] if len(p) >= 5 else p[0]) for p in (line.split('|') for line in d['screen']['gear']['text'].splitlines()))
def shot(name): run('wait 900', 'shot %s/%s' % (SHOTS, name))
def rig(pid): return next(m for m in state()['members'] if m['id'] == pid)['rig']
def standby(mid): return not next(r for m in state()['members'] for r in m['rig'] if r['id'] == mid)['live']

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
    mine = rig(yash['id'])
    print('   Yash\'s: %s' % [(r['id'], r['label'], r['type'], r['live']) for r in mine])
    electric = next(r['id'] for r in mine if r['live'] and r['type'] != 'Vocals')
    acoustic = next(r['id'] for r in mine if r['label'] == 'Acoustic')

    # 1. the acoustic on the rack
    d = settled()
    rack1, frame, stool = at(d, 'store.rack1'), at(d, 'store.rack'), at(d, 'solo.stool')
    check('the acoustic stands on the guitar rack, slot 1 (%s)' % rack1, len(rack1) == 1 and rack1[0]['item'] == 'acoustic' and rack1[0]['member'] == acoustic and rack1[0]['owner'] == yash['id'])
    check('...the rack\'s frame with it, no player\'s (%s)' % frame, len(frame) == 1 and frame[0]['item'] == 'rack' and frame[0]['member'] == 0)
    order = [p['spot'] for p in pieces(d)]
    check('...drawn before the instrument on it (far to near)', 'store.rack' in order and order.index('store.rack') < order.index('store.rack1'), order)
    check('the stool beside the live electric, carrying it (%s)' % stool, len(stool) == 1 and stool[0]['member'] == electric)
    check('nothing else in storage (%s)' % [p['spot'] for p in pieces(d) if p['spot'].startswith('store.')],
          sorted(p['spot'] for p in pieces(d) if p['spot'].startswith('store.')) == ['store.rack', 'store.rack1'])
    shot('01-solo-rack-acoustic.png')
    run('do stagetab select %d' % acoustic, 'wait 900'); d = dump(); g = gear_text(d)
    check('Gear on the acoustic: "Put away on the guitar rack in the live room."', 'Put away on the guitar rack in the live room.' in g, g[:400])
    check('...and not the old standby line', 'it is on standby. Only what is live is shown there.' not in g)
    shot('02-gear-acoustic-put-away.png')
    run('do stagetab select none', 'wait 900')

    # 2. pointing and clicking
    d = settled(); r = at(d, 'store.rack1')[0]['rect']
    x, y = r['x'] + r['w'] * 0.45, r['y'] + r['h'] * 0.75   # (the body: the neck is thin)
    run('wait 1500', 'do stagetab room point %d %d' % (x, y), 'wait 300'); rv = dump()['roomView']   # (after the screen has gone: the room's crop settled)
    check('pointing at it: Yash\'s acoustic, on the rack (%r %r)' % (rv.get('helpName'), rv.get('help')),
          rv.get('hoverMember') == acoustic and rv.get('helpName') == "Yash's acoustic," and rv.get('help') == 'on the guitar rack, on standby.' + DOT + "Click: Yash's gear")
    run('do stagetab room click %d %d' % (x, y), 'wait 1000'); d = dump()
    check('a click opens Yash\'s Gear with the acoustic chosen (%s, %s)' % (d['screen'].get('open'), d.get('selected')),
          d['screen'].get('open') and d.get('selected') == acoustic, (d['screen'].get('view'), d.get('selected')))
    check('...and it stays on standby (a click never makes it live)', standby(acoustic) is True)
    run('do stagetab select none', 'wait 900')

    # 3. a keyboard and a kit of his, on standby
    run('do stagetab add 3 to %d' % yash['id'], 'wait 600', 'do stagetab add 0 to %d' % yash['id'], 'wait 600', 'do stagetab select none', 'wait 600')
    mine = rig(yash['id'])
    keys = next(r['id'] for r in mine if r['type'] == 'Keys')
    kit = next(r['id'] for r in mine if r['type'] == 'Drums')
    run('do stagetab live %d' % electric, 'wait 900')
    print('   standby: electric %s, acoustic %s, keys %s, kit %s' % (standby(electric), standby(acoustic), standby(keys), standby(kit)))
    d = settled()
    wall, cases = at(d, 'store.wall1'), at(d, 'store.cases')
    check('the keyboard against the wall (%s)' % wall, len(wall) == 1 and wall[0]['item'] == 'keys' and wall[0]['member'] == keys)
    check('the kit in its cases (%s)' % cases, len(cases) == 1 and cases[0]['item'] == 'drum_cases' and cases[0]['member'] == kit)
    shot('03-solo-wall-cases.png')
    run('do stagetab select %d' % keys, 'wait 900'); g = gear_text(dump())
    check('Gear on the keyboard: "Put away against the wall in the live room."', 'Put away against the wall in the live room.' in g, g[:400])
    run('do stagetab select %d' % kit, 'wait 900'); g = gear_text(dump())
    check('Gear on the kit: "Packed in its cases in the live room."', 'Packed in its cases in the live room.' in g, g[:400])
    run('do stagetab select none', 'wait 900')

    # 4. more guitars than slots
    slots = len([s for s in json.load(open(ART + '/stage.json'))['spots'] if s.get('station') == 'store' and s.get('kind') == 'rack'])
    for _ in range(slots):
        run('do stagetab add 1 to %d' % yash['id'], 'wait 500')
    run('do stagetab live %d' % electric, 'wait 900', 'do stagetab select none', 'wait 600')
    guitars = [r['id'] for r in rig(yash['id']) if r['id'] not in (electric, acoustic, keys, kit) and r['type'] in ('Guitar', 'Electric', 'Bass') and not r['live']]
    d = settled(); onrack = sorted(p['spot'] for p in pieces(d) if p['spot'].startswith('store.rack') and p['spot'] != 'store.rack')
    check('the rack\'s %d slots all taken, the first ones in order (%s)' % (slots, onrack), len(onrack) == slots and at(d, 'store.rack1')[0]['member'] == acoustic)
    last = guitars[-1]
    check('...the last guitar is not drawn', all(p['member'] != last for p in pieces(d)))
    shot('04-solo-rack-full.png')
    run('do stagetab select %d' % last, 'wait 900'); g = gear_text(dump())
    check('Gear on it: "Not shown in the live room: the guitar rack is full. It plays as normal when it is live."',
          'Not shown in the live room: the guitar rack is full. It plays as normal when it is live.' in g, g[:400])
    run('do stagetab select none', 'wait 900')

    # 5. the acoustic live; then nothing on standby
    run('do stagetab live %d' % acoustic, 'wait 1200'); d = settled()
    check('the acoustic live: not on the rack any more, on the stand (%s)' % [p['spot'] for p in pieces(d) if p['member'] == acoustic],
          all(not p['spot'].startswith('store.') for p in pieces(d) if p['member'] == acoustic) and any(p['member'] == acoustic for p in pieces(d)))
    check('...and the stool stands with it', any(p['spot'] == 'solo.stool' and p['member'] == acoustic for p in pieces(d)))
    for mid in [electric, keys, kit] + guitars:
        run('do stagetab remove %d now' % mid, 'wait 500')
    d = settled()
    check('nothing on standby: no storage drawn, no empty frame (%s)' % [p['spot'] for p in pieces(d) if p['spot'].startswith('store.')],
          not any(p['spot'].startswith('store.') for p in pieces(d)))
finally:
    lr.stop()
    os.environ.pop('LIVEROOM_SOLO_ART', None)

print('%d checks, %s' % (total[0], 'ALL OK' if not fails else '%d FAILED: %s' % (len(fails), fails)))
sys.exit(1 if fails else 0)
