# "No amp" on a player's second guitar or bass stays (the owner, 2026-12-16). Only whether the amp sounds: nothing here
# makes sound.
#
# Engine::applyBandXml had an old rule for bands saved before amps had a place of their own in the room: a player's
# second guitar or bass set to "No amp" with no ampX in the file was given its amp back. It held only for a band with no
# stageRoom; since stageRoom is no longer written (docs/stage-tabs-plan.md c2) it would have fired for every file, so it
# is gone. No amp is set here as a phone sets it (`amp`, choice -1).
#
#  1. No amp on a second guitar, a second bass and a first guitar; a scene saved; the band saved (no stageRoom, no
#     station, no ampX in it); the scene recalled; the copy started again; the scene recalled again: still No amp. A
#     scene saved with No amp gives No amp when recalled over an amp that is shown.
#  2. The same file as an older Live Room wrote it (stageRoom on the band and its scene, no ampX): No amp stays at load
#     and when its scene is recalled (an old file no longer gets amps back), and the file is kept once as
#     session.xml.before-stage-tabs when it is first written.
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

def amp(id, on): lr.cmd(a='amp', id=id, choice=0 if on else -1, wait=0.3)

if __name__ == '__main__':
    print('-- No amp on a second guitar or bass stays')
    lr.own_band()
    start_copy()
    try:
        yash, john = add('Guitar', 'Yash'), add('Bass', 'John')
        lr.cmd(a='attach', owner=yash, type='Guitar', wait=0.4)
        lr.cmd(a='attach', owner=john, type='Bass', wait=0.4)
        i = ids()
        check('Yash has a second guitar and John a second bass, each with an amp', shown() == {'Yash': True, 'Yash guitar': True, 'John': True, 'John bass': True}, shown())
        amp(i['Yash guitar'], False); amp(i['John bass'], False); amp(i['Yash'], False)
        no_amp = {'Yash': False, 'Yash guitar': False, 'John': True, 'John bass': False}
        check('No amp on Yash\'s second guitar, on John\'s second bass and on Yash\'s first guitar (from a phone)', shown() == no_amp, shown())
        lr.cmd(a='scene', n=-1, wait=0.5)   # Scene 1, with No amp on the three
        run('do engine save')
        root = ET.parse(SESSION).getroot()
        members = {m.get('name'): m for m in root.findall('Member')}
        check('the band is saved with the three at amp="3" (No amp), and no stageRoom, station or ampX anywhere',
              [members[n].get('amp') for n in ('Yash', 'Yash guitar', 'John', 'John bass')] == ['3', '3', '0', '3']
              and not any(e.get(a) is not None for e in root.iter() for a in ('stageRoom', 'station', 'ampX')), {n: m.get('amp') for n, m in members.items()})
        saved = open(SESSION, encoding='utf-8').read()
        lr.cmd(a='scene', n=0, wait=0.8)
        check('the scene recalled: still No amp', shown() == no_amp, shown())
    finally: stop_copy()
    start_copy()
    try:
        i = ids()
        check('the copy started again: still No amp on the second guitar and the second bass', shown() == no_amp, shown())
        lr.cmd(a='scene', n=0, wait=0.8)
        check('...and after the scene is recalled', shown() == no_amp, shown())
        amp(i['Yash guitar'], True)
        check('Yash\'s second guitar is given its amp again', shown()['Yash guitar'] is True)
        lr.cmd(a='scene', n=0, wait=0.8)
        check('...and the scene, saved with No amp, takes it away again when recalled', shown() == no_amp, shown())
        check('no copy of the band file was kept for any of this (it never had the rooms\' attributes)', backups() == [], backups())
    finally: stop_copy()

    print('-- the same band as an older Live Room wrote it (stageRoom, no ampX)')
    old = re.sub(r'(<LiveRoom )', r'\1stageRoom="woodroom-b" ', saved, count=1)
    old = re.sub(r'(<Band )', r'\1stageRoom="woodroom-b" ', old)
    check('(the file with stageRoom on the band and on its scene)', old.count('stageRoom') == 2, old.count('stageRoom'))
    for f in backups(): os.remove(lr.DATA + '/' + f)
    open(SESSION, 'w', encoding='utf-8').write(old)
    start_copy()
    try:
        check('at load No amp stays on the second guitar and the second bass (the old rule is gone)', shown() == no_amp, shown())
        lr.cmd(a='scene', n=0, wait=0.8)
        check('...and when its scene is recalled', shown() == no_amp, shown())
        i = ids(); amp(i['John'], False); amp(i['John'], True)   # (a change, so the band is written)
        run('do engine save')
        check('the file is kept once as session.xml.before-stage-tabs, as it was, before it is first written',
              backups() == ['session.xml.before-stage-tabs'] and open(lr.DATA + '/session.xml.before-stage-tabs', encoding='utf-8').read() == old, backups())
        check('...and the band file is written without stageRoom', 'stageRoom' not in open(SESSION, encoding='utf-8').read())
    finally: stop_copy()

    print('\n%d checks, %d failed' % (count[0], len(failures)))
    for f in failures: print('  FAIL', f)
    sys.exit(1 if failures else 0)
