# The window's own menu bar (Windows: the Mac's menus are in the system's bar, outside the window): each menu dropped
# down in turn and a picture taken of the window with it open (StudioTest's "menubar"), plus the Stage and the Studio
# with no players, to be looked at: a script cannot say a word is cut. What it does check: every menu opens and its
# picture is written. On the Mac there is no menu bar in the window, and it says so and stops.
# Silent test copy with an empty made-up band (own_band), nothing played, nothing opened to the network.
#   python3 Tests/menu_bar_shots.py [folder for pictures]
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
from lr import *

SHOTS = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/w2-windows').replace('\\', '/')
assert ' ' not in SHOTS, 'the test aid reads a picture path up to its first space: %s' % SHOTS
os.makedirs(SHOTS, exist_ok=True)
os.environ['LIVEROOM_STUDIO_TEST'] = SHOTS
MENUS = ['File', 'Edit', 'View', 'Track', 'Transport', 'Window', 'Help']
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def run(script, timeout=20):
    done = SHOTS + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(SHOTS + '/run.tmp', 'w').write(script); os.replace(SHOTS + '/run.tmp', SHOTS + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(SHOTS + '/run.txt') and os.path.exists(done): return open(done).read().strip()
    return 'no answer'

if not lr.WIN:
    print('  the Mac has no menu bar in the window: nothing to picture'); sys.exit(0)

own_band(); start(wait_for_kit=False, args=('--size', '1240', '760'))
try:
    said = run('do tab stage\nwait 800\nshot %s/stage-empty.png\n' % SHOTS)
    check('the Stage with no players: a picture', said == 'ok' and os.path.exists(SHOTS + '/stage-empty.png'), said)
    said = run('do tab studio\nwait 800\nshot %s/studio-empty.png\ndo tab stage\nwait 500\n' % SHOTS)
    check('the Studio with no players: a picture', said == 'ok' and os.path.exists(SHOTS + '/studio-empty.png'), said)
    for i, name in enumerate(MENUS):
        f = '%s/menu-%d-%s.png' % (SHOTS, i, name.lower())
        if os.path.exists(f): os.remove(f)
        said = run('menubar %d %s\nwait 300\n' % (i, f))
        check('%s opens and is pictured' % name, said == 'ok' and os.path.exists(f), said)
finally:
    stop()
left = running_test_copies()
check('no test copy left running', not left, left)
print('pictures in %s' % SHOTS)
print('FAILED: %s' % fails if fails else 'all passed')
sys.exit(1 if fails else 0)
