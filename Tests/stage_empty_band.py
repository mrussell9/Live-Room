# The Stage with nobody in the band (the owner, 2026-12-22): the Band tab says so in the middle of the page, with Add
# player under it; it goes when someone joins and comes back when the last one leaves. A silent test copy of an empty
# band (lr.own_band), never the real app. Pictures go to Design/build/stage-empty/ to be looked at.
#   python3 Tests/stage_empty_band.py
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = lr.REPO + '/Design/build/stage-empty'
DRIVE = lr.WORK + '/drive-stage-empty'
fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def run(*lines):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(300):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done): return open(done).read().strip()
    raise Exception('the driver did not finish: %r' % (lines,))
def do(line, wait=600): return run('do stagetab ' + line, 'wait %d' % wait)
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))
def empty(d): return d['tab'] == 'band' and d['band']['empty'] and d['band']['addPlayer'] is not None

os.makedirs(SHOTS, exist_ok=True)
lr.own_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    for w, h in ((1440, 900), (1240, 760)):
        run('do tab stage', 'size %d %d' % (w, h), 'wait 900', 'shot %s/empty-%dx%d.png' % (SHOTS, w, h))
    d = dump()
    check('nobody in the band: the Band tab shows the message and Add player', empty(d), d['band'])
    check('...pressing it opens Add player', do('bandadd') == 'ok' and dump()['tab'] == 'add', dump()['tab'])
    run('do tab stage', 'wait 300'); do('tab band')
    lr.cmd(a='addMember', type='guitar', acoustic=False, wait=1.0)
    do('tab band'); d = dump()
    check('someone joins: their card, and no message', len(d['band']['cards']) == 1 and not d['band']['empty'] and d['band']['addPlayer'] is None, d['band'])
    who = lr.get('/state')['members'][0]['id']
    do('tab %d' % who)
    lr.cmd(a='removeMember', owner=who, wait=1.0)
    d = dump()
    check('the last one leaves, from their own tab: the message is back', empty(d) and not d['band']['cards'], (d['tab'], d['band']))
finally:
    lr.stop()
print('%d failed' % len(fails) if fails else 'ALL PASS')
sys.exit(1 if fails else 0)
