# Pictures of the Stage as player tabs (Design/10-player-tabs.md), to compare with Design/mockups/img/player-tabs-*.png.
# A silent test copy (Tests/lr.py) of the made-up band of Tests/fixtures/stage_tabs_band.xml; never
# the real app. Mike's electric plays through the built-in Neural Amp Modeler (the fixture's), so no third-party plugin
# is needed. Pictures at 1440 x 900, and one at 1240 x 760.
#   python3 Tests/stage_tabs_shots.py [picture folder]      (default Design/build/stage-tabs)
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/stage-tabs'
DRIVE = lr.WORK + '/drive-stagetabs-shots'
def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text)
            return text
    raise Exception('the driver did not finish: %r' % (lines,))
def do(line, wait=500): return run('do stagetab ' + line, 'wait %d' % wait)
def shot(name):
    run('wait 400', 'shot %s/%s.png' % (SHOTS, name))
    print('picture', SHOTS + '/' + name + '.png'); sys.stdout.flush()

def window_shot(name):
    # the whole window as the system draws it, the plugin's own view included (the JUCE snapshot draws it black);
    # the JUCE snapshot if the system's picture cannot be had
    f = '%s/%s.png' % (SHOTS, name)
    if os.path.exists(f): os.remove(f)
    run('wait 400', 'do stagetab screen plugin windowshot ' + f, 'wait 300')
    if not (os.path.exists(f) and os.path.getsize(f) > 0): print('   (no system picture: the JUCE snapshot)'); return shot(name)
    print('picture', f, '(the system\'s)'); sys.stdout.flush()

os.makedirs(SHOTS, exist_ok=True)
lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_tabs_band.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
pid = lr.start(wait_for_kit=False); time.sleep(4)
MIKE, ACOUSTIC, SAM, YASH, ANA, MIC = 1, 2, 3, 4, 5, 6
try:
    run('do tab stage', 'size 1440 900', 'wait 1200')
    do('tab main'); do('section mix', 800); shot('01-main-mix')
    do('section output', 800); shot('02-main-output')
    do('tab %d' % MIKE); do('section input', 1500); shot('03-input')
    do('section plugins', 3000); window_shot('04-plugins')
    do('section mix', 800); shot('05-mix')
    do('section output', 800); shot('06-output')
    do('section input'); do('instrument %d' % ACOUSTIC, 1000); shot('07-second-instrument')
    do('instrument %d' % MIKE)
    do('tab %d' % YASH); do('section input', 1000); shot('08-drums-input')
    do('tab %d' % ANA); do('section output', 800); shot('09-no-headphones')
    do('tab add', 800); shot('10-add-player')
    do('tab %d' % MIKE); do('section input')
    run('size 1240 760', 'wait 1200'); shot('11-size-1240x760')
finally:
    lr.stop()
print('no test copy is left running', lr.running_test_copies())
