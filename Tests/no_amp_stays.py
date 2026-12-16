# "No amp" on a player's second guitar or bass stays (the owner, 2026-12-16). Only a picture: nothing here makes sound.
#
# Engine::applyBandXml has an old rule for bands saved before amps had a place of their own in the room: a player's second
# guitar or bass that is set to "No amp" and has no ampX in the file is given its amp back. Since ampX is no longer written
# (docs/cleanup-old-stage.md step 7) that rule fired for every file, so "No amp" on a second guitar or bass came undone at
# every load and at every scene recall. It now holds only for a band, or a scene, saved before places (no stageRoom).
#
#  1. A band with stageRoom: No amp on a second guitar and a second bass, saved, a scene recalled, the copy started again, the
#     scene recalled again: still No amp. A scene saved with No amp gives No amp when recalled over an amp that is shown.
#  2. An old band (the same file with every stageRoom taken out): unchanged. The second guitar and bass have their amps back
#     at load and when its scene is recalled; a player's first guitar set to No amp stays so, as it always did.
#  3. A band with stageRoom whose scene is an old one (no stageRoom on the scene): No amp stays at load; recalling the old
#     scene gives the amps back, as it always did.
#
# Silent test copy, its own data folder and a made-up band (Tests/lr.py own_band); never the real app, never port 8750.
#   python3 Tests/no_amp_stays.py
import json, os, re, shutil, sys, time
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-no-amp'
SESSION = lr.DATA + '/session.xml'
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)

def start_copy():
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False)
    time.sleep(2.5)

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

def places(*before):
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run(*(['do engine ' + b for b in before] + ['do engine places ' + f]))
    return json.load(open(f))

def shown():
    """whether each instrument's amp is shown, by the instrument's name ("Yash", "Yash guitar", "John", "John bass")"""
    amps = places()['amps']
    f = DRIVE + '/engine.json'
    if os.path.exists(f): os.remove(f)
    run('do engine dump ' + f)
    return {c['name']: amps[str(c['id'])]['shown'] for c in json.load(open(f))['channels']}

def ids():
    f = DRIVE + '/engine.json'
    if os.path.exists(f): os.remove(f)
    run('do engine dump ' + f)
    return {c['name']: c['id'] for c in json.load(open(f))['channels']}

def add(kind, name):
    before = set(ids().values())
    lr.cmd(a='addMember', type=kind, wait=0.4)
    new = [i for i in ids().values() if i not in before][0]
    lr.cmd(a='renameMember', owner=new, name=name, wait=0.2)
    return new

def backups(): return sorted(f for f in os.listdir(lr.DATA) if f.startswith('session.xml.'))

if __name__ == '__main__':
    print('-- a band with stageRoom: No amp on a second guitar or bass stays')
    lr.own_band()
    start_copy()
    try:
        yash, john = add('Guitar', 'Yash'), add('Bass', 'John')
        lr.cmd(a='attach', owner=yash, type='Guitar', wait=0.4)
        lr.cmd(a='attach', owner=john, type='Bass', wait=0.4)
        i = ids()
        check('Yash has a second guitar and John a second bass, each with an amp', shown() == {'Yash': True, 'Yash guitar': True, 'John': True, 'John bass': True}, shown())
        places('ampshown %d off' % i['Yash guitar'], 'ampshown %d off' % i['John bass'], 'ampshown %d off' % i['Yash'])
        no_amp = {'Yash': False, 'Yash guitar': False, 'John': True, 'John bass': False}
        check('No amp on Yash\'s second guitar, on John\'s second bass and on Yash\'s first guitar', shown() == no_amp, shown())
        lr.cmd(a='scene', n=-1, wait=0.5)   # Scene 1, with No amp on the three
        run('do engine save')
        root = ET.parse(SESSION).getroot()
        members = {m.get('name'): m for m in root.findall('Member')}
        check('the band is saved with stageRoom, the three with amp="3" (No amp), and no ampX on anyone',
              root.get('stageRoom') == lr.BIG_ROOM and [members[n].get('amp') for n in ('Yash', 'Yash guitar', 'John', 'John bass')] == ['3', '3', '0', '3']
              and not any(m.get('ampX') is not None for m in root.iter('Member')), {n: m.get('amp') for n, m in members.items()})
        check('...and its scene with stageRoom too', [sc.find('Band').get('stageRoom') for sc in root.findall('Scene')] == [lr.BIG_ROOM])
        with_room = open(SESSION, encoding='utf-8').read()
        lr.cmd(a='scene', n=0, wait=0.8)
        check('the scene recalled: still No amp', shown() == no_amp, shown())
    finally: stop_copy()
    start_copy()
    try:
        i = ids()
        check('the copy started again: still No amp on the second guitar and the second bass (it came undone at every load before)', shown() == no_amp, shown())
        lr.cmd(a='scene', n=0, wait=0.8)
        check('...and after the scene is recalled', shown() == no_amp, shown())
        places('ampshown %d on' % i['Yash guitar'])
        check('Yash\'s second guitar is given its amp again', shown()['Yash guitar'] is True)
        lr.cmd(a='scene', n=0, wait=0.8)
        check('...and the scene, saved with No amp, takes it away again when recalled', shown() == no_amp, shown())
        check('no backup was made for any of this but the one own_band\'s empty file gets (it has no stageRoom)', backups() == ['session.xml.before-stations'], backups())
    finally: stop_copy()

    print('-- an old band, saved before places (no stageRoom): unchanged')
    old = re.sub(r'\s+stageRoom="[^"]*"', '', with_room)
    check('(the same file with every stageRoom taken out: the band\'s and the scene\'s)', 'stageRoom' not in old and with_room.count('stageRoom') == 2, with_room.count('stageRoom'))
    for f in backups(): os.remove(lr.DATA + '/' + f)
    open(SESSION, 'w', encoding='utf-8').write(old)
    start_copy()
    try:
        back = {'Yash': False, 'Yash guitar': True, 'John': True, 'John bass': True}
        check('at load the second guitar and the second bass have their amps back; Yash\'s first guitar keeps No amp, as it always did', shown() == back, shown())
        i = ids()
        places('ampshown %d off' % i['Yash guitar'])
        check('(No amp set on the second guitar again)', shown()['Yash guitar'] is False)
        lr.cmd(a='scene', n=0, wait=0.8)
        check('recalling its old scene gives the amps back too, as before', shown() == back, shown())
        run('do engine save')
        check('it is kept aside once as a band from before places (session.xml.before-stations)', backups() == ['session.xml.before-stations'], backups())
    finally: stop_copy()

    print('-- a band with stageRoom whose scene is an old one')
    mixed = re.sub(r'(<Band [^>]*?)\s+stageRoom="[^"]*"', r'\1', with_room)
    check('(the same file with stageRoom taken out of the scene only)', mixed.count('stageRoom') == 1, mixed.count('stageRoom'))
    for f in backups(): os.remove(lr.DATA + '/' + f)
    open(SESSION, 'w', encoding='utf-8').write(mixed)
    start_copy()
    try:
        check('at load No amp stays on the second guitar and the second bass', shown() == no_amp, shown())
        lr.cmd(a='scene', n=0, wait=0.8)
        check('recalling the old scene (saved before places) gives their amps back, as it always did',
              shown() == {'Yash': False, 'Yash guitar': True, 'John': True, 'John bass': True}, shown())
    finally: stop_copy()

    print('\n%d checks, %d failed' % (count[0], len(failures)))
    for f in failures: print('  FAIL', f)
    sys.exit(1 if failures else 0)
