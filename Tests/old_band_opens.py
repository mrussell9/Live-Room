# A band file from before the player tabs opens (docs/stage-tabs-plan.md c2): rooms and places left the engine, and a
# file that still has them (stageRoom and roomNotChosen on the band and its scenes, station on its players, ampHead,
# ampCab and ampBoard on its guitars and basses) opens with its players, instruments, plugins, inputs and mixes, and is
# saved without those attributes. The file as it was is kept once, as session.xml.before-stage-tabs, before the first
# write over it; a later save does not touch that copy.
#
# The band is made up: Tests/fixtures/stage_tabs_band.xml with the old attributes put in by this test (nothing of the
# real band's is read). Silent test copy with its own data folder (Tests/lr.py); never the real app, never port 8750.
#   python3 Tests/old_band_opens.py
import json, os, shutil, sys, time
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-oldband'
SESSION = lr.DATA + '/session.xml'
BACKUP = lr.DATA + '/session.xml.before-stage-tabs'
OLD = ('stageRoom', 'roomNotChosen', 'station', 'ampHead', 'ampCab', 'ampBoard')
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
            return open(done).read().strip()
    raise Exception('the driver did not finish: %r' % (lines,))
def start():
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False); time.sleep(3)
def band():
    """what must survive: each player's name, their instruments (label, type, input, plugin, live), their mix"""
    time.sleep(0.4)
    s = lr.get('/state')
    out = {}
    for m in s['members']:
        out[m['name']] = {
            'rig': [(r['id'], r['label'], r.get('type'), r.get('input'), r.get('plugin'), r['live']) for r in m['rig']],
            'mix': (m['mix'].get('output'), round(m['mix'].get('db', 0), 2), sorted((x['id'], round(x['db'], 2), bool(x.get('mutedHere'))) for x in m['mix'].get('sends', []))),
        }
    return out
def old_words(path):
    """every old attribute still in a file, with the element it is on"""
    root = ET.parse(path).getroot()
    return [(e.tag, a) for e in root.iter() for a in OLD if a in e.attrib]

# the made-up band, with what an older Live Room wrote about rooms and places
lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_tabs_band.xml')
tree = ET.parse(SESSION); root = tree.getroot()
root.set('stageRoom', 'small-a')
places = {'Mike': 's1', 'Sam': 's2', 'Yash': 'd1', 'Ana': 'k1'}
for m in root.findall('Member'):
    if m.get('owner') == '0': m.set('station', places.get(m.get('name'), ''))
    if m.get('type') in ('1', '2'): m.set('ampHead', 'dark'); m.set('ampCab', '4x12'); m.set('ampBoard', '2')
    if m.get('name') == 'Mike' and m.get('owner') == '0': ET.SubElement(m, 'Send', {'to': '3', 'db': '-9.0'})   # (Sam in Mike's mix)
scene = ET.SubElement(root, 'Scene', {'name': 'Old room scene'})
inner = ET.SubElement(scene, 'Band', dict(root.attrib))
inner.set('stageRoom', 'small-a'); inner.set('roomNotChosen', '1')
for m in root.findall('Member'):
    copy = ET.SubElement(inner, 'Member', dict(m.attrib))
    for child in m: copy.append(child)
tree.write(SESSION, encoding='UTF-8', xml_declaration=True)
original = open(SESSION, 'rb').read()
check('the made-up old file has every old attribute in it', {a for _, a in old_words(SESSION)} == set(OLD), sorted({a for _, a in old_words(SESSION)}))

start()
try:
    before = band()
    print('        the band: %s' % {n: [(r[1], r[4], r[5]) for r in b['rig']] for n, b in before.items()})
    check('it opens with its four players', sorted(before) == ['Ana', 'Mike', 'Sam', 'Yash'], sorted(before))
    check('...Mike has his electric (live, the built-in amp, input 1) and his acoustic (input 2, standby)',
          [(r[1], r[3], r[4], r[5]) for r in before['Mike']['rig']] == [('Electric', 0, 'Neural Amp Modeler', True), ('Acoustic', 1, '', False)], before['Mike']['rig'])
    check('...Mike\'s mix has Sam at -9 dB, as the file says', any(x[0] == 3 and x[1] == -9.0 for x in before['Mike']['mix'][2]), before['Mike']['mix'])
    check('...the mixes play where the file says: Mike 3-4 (1001), Ana none', before['Mike']['mix'][0] == 1001 and before['Ana']['mix'][0] == -1, (before['Mike']['mix'][0], before['Ana']['mix'][0]))
    s = lr.get('/state')
    check('/state says nothing of rooms or places', 'room' not in s and not any(k in m for m in s['members'] for k in ('station', 'notInRoom')), [k for k in s if 'room' in k.lower()])
    # (the band may be written soon after opening: a plugin that finishes loading marks it changed. Whenever it is
    #  written, the file as it was must have been kept first)
    written = open(SESSION, 'rb').read() != original
    say = 'written already' if written else 'not written yet'
    check('opened (%s): if the band file has been written, the old one was kept first, as it was' % say,
          (not written and not os.path.exists(BACKUP)) or (written and os.path.exists(BACKUP) and open(BACKUP, 'rb').read() == original))

    # a change, so the band is written: a level in Mike's mix, through the phone's command
    lr.cmd(a='send', owner=1, id=3, db=-6.0, wait=0.4)
    run('do engine save', 'wait 600')
    check('a change saved: the old file is kept once as session.xml.before-stage-tabs, as it was', os.path.exists(BACKUP) and open(BACKUP, 'rb').read() == original)
    left = old_words(SESSION)
    check('...and the band file is written without stageRoom, roomNotChosen, station, ampHead, ampCab or ampBoard', left == [], left)
    check('...the scene is still in it', [e.get('name') for e in ET.parse(SESSION).getroot().findall('Scene')] == ['Old room scene'])
    after = band()
    check('Mike\'s mix has Sam at -6 dB', any(x[0] == 3 and x[1] == -6.0 for x in after['Mike']['mix'][2]), after['Mike']['mix'])
    lr.cmd(a='send', owner=1, id=3, db=-4.0, wait=0.4)
    run('do engine save', 'wait 600')
    check('a second save does not touch the copy', open(BACKUP, 'rb').read() == original)
    saved = band()
finally:
    lr.stop()

time.sleep(1)
start()
try:
    again = band()
    check('started again: the same players, instruments, plugins, inputs and mixes', again == saved, [n for n in saved if saved[n] != again.get(n)])
    lr.cmd(a='scene', n=0, wait=1.0)
    s = band()
    check('the old scene is recalled: its four players, nobody refused for a room', sorted(s) == ['Ana', 'Mike', 'Sam', 'Yash'], sorted(s))
finally:
    lr.stop()

left = lr.running_test_copies()
check('no test copy is left running', not left, left)
print('%d failed' % len(fails) if fails else 'all good')
sys.exit(1 if fails else 0)
