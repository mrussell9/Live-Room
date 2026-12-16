# The rooms' pictures in a test copy's window, to be looked at (docs/windows-port-plan.md 2.3.1 point 7; step W6): the
# made-up band of eight on the built-in amp (Tests/stage_reference.py's), the live room and one player's equipment room,
# at a window of 1440 x 900 and maximised. Each as the system shows the window (`windowshot`: on Windows the picture
# Direct2D presented, so a picture filtered on its way to the screen shows) and as JUCE's software drawing gives it
# (`shot`). Only this copy's window is pictured, never the screen. A script cannot say a room looks right: it checks
# that each picture was written and that the room was the photoreal one, and the pictures are looked at.
#   python Tests/stage_room_shots.py [folder for pictures]      (default Design/build/w6-windows)
# Silent test copy with its own data folder (Tests/lr.py); never the real app.
import functools, json, os, shutil, sys, time
print = functools.partial(print, flush=True)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import stage_leads as L
from stage_reference import made_up_eight

SHOTS = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/w6-windows').replace('\\', '/')
assert ' ' not in SHOTS, 'the test aid reads a picture path up to its first space: %s' % SHOTS
os.makedirs(SHOTS, exist_ok=True)
check = L.check

def dump():
    f = L.DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    L.run('do stagetab dump ' + f)
    return json.load(open(f))

def settled(timeout=30.0):
    end = time.time() + timeout
    while True:
        d = dump(); rv = d.get('roomView', {})
        if (not rv.get('busy') and rv.get('frame', {}).get('current')) or time.time() > end: return d
        time.sleep(0.2)

def pictures(name):
    for verb, kind in (('windowshot', 'window'), ('shot', 'software')):
        f = '%s/%s-%s.png' % (SHOTS, name, kind)
        if os.path.exists(f): os.remove(f)
        ok = L.run('%s %s' % (verb, f), timeout=30)
        check('%s: the picture as %s' % (name, kind), ok and os.path.exists(f))

shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
lr.plugins_into(lr.DATA)
shutil.rmtree(L.DRIVE, ignore_errors=True); os.makedirs(L.DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = L.DRIVE
for k in ('LIVEROOM_NO_STAGE_ART', 'LIVEROOM_STAGE_ART'): os.environ.pop(k, None)
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    L.run('do tab stage', 'wait 600')
    first = made_up_eight()
    L.run('do stagetab select none', 'do stagetab quiet', 'wait 1500')
    d = settled()
    check('the Stage is the photoreal room', bool(d.get('photoreal')))
    print('   room %s, picture %s' % (d.get('room'), {k: d['roomView'].get('frame', {}).get(k) for k in ('w', 'h', 'ms', 'baseMs')}))
    pictures('live-1440x900')
    L.run('do stagetab select %d' % first, 'wait 2500')
    pictures('equipment-1440x900')
    L.run('do stagetab select none', 'wait 800', 'maximise', 'wait 2500')
    d = settled()
    print('   maximised: room %s, picture %s' % (d.get('room'), {k: d['roomView'].get('frame', {}).get(k) for k in ('w', 'h', 'ms', 'baseMs')}))
    pictures('live-maximised')
    L.run('do stagetab select %d' % first, 'wait 2500')
    pictures('equipment-maximised')
finally:
    lr.stop()
print('%d checks, %d failed' % (L.count[0], len(L.failures)))
sys.exit(1 if L.failures else 0)
