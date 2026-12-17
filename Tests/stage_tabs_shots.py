# Pictures of the Stage as player tabs (Design/10-player-tabs.md, Revision E2 and F), to compare with Design/mockups/img/simple-*.png
# and chainleft-*.png. Effects are the test copy's own (Source/TestEffect.h: "Test effect", "Late test effect"), added
# through the Stage's + as a person would; their windows are JUCE's list of parameters (they have no window of their own).
# A silent test copy (Tests/lr.py) of the made-up band of Tests/fixtures/stage_tabs_band.xml; never
# the real app. Mike's electric plays through the built-in Neural Amp Modeler (the fixture's), so no third-party plugin
# is needed. Pictures at 1440 x 900, and the Band and Mike's tab (its amp's Amp, Cab and Pedals pages) at 1240 x 760; six players at both sizes.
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
    # effects: two on Mike's electric, one on Sam's bass (DI)
    do('tab %d' % MIKE); do('block amp', 800)
    do('fx choose Test effect', 1500); do('fx choose Late test effect', 1500)
    do('di %d on' % SAM, 800); do('tab %d' % SAM); do('block amp', 800); do('fx choose Test effect', 1500)
    do('tab band', 800); shot('01-band')
    do('tab main'); do('section mix', 800); shot('02-main-mix')
    do('section output', 800); shot('03-main-speakers-output')
    do('tab %d' % MIKE); do('block amp', 3000); window_shot('04-mike-amp')
    # the built-in amp's Cab and Pedals pages on the Stage's charcoal (the owner, 2026-12-17), then back to its Amp page
    do('amppage %d page cab' % MIKE, 1200); window_shot('04b-mike-amp-cab')
    do('amppage %d page pedals' % MIKE, 1200); window_shot('04c-mike-amp-pedals')
    do('amppage %d page amp' % MIKE, 800)
    do('chain fx 0', 2500); window_shot('20-mike-effect')
    run('wait 300', 'do stagetab fx menushot %s/21-effect-chooser.png' % SHOTS, 'wait 300'); print('picture', SHOTS + '/21-effect-chooser.png')
    do('block amp', 1500)
    do('block input', 1200); shot('05-mike-input')
    do('block output', 1000); shot('06-mike-output')
    do('instrument %d' % ACOUSTIC, 1000); do('block amp', 1000); shot('07-mike-acoustic-standby')
    do('instrument %d' % MIKE)
    do('tab %d' % SAM); do('block amp', 1200); shot('08-sam-di')
    do('chain fx 0', 2500); window_shot('22-sam-di-effect')
    do('block input', 1000); shot('09-sam-input')
    do('tab %d' % YASH); do('block amp', 1500); shot('10-yash-no-plugin')
    do('tab %d' % ANA); do('block output', 1000); shot('11-ana-no-headphones')
    do('tab band', 800); shot('12-band-sam-di')
    do('tab %d' % SAM); do('chain fx 0', 600); do('fx remove', 800)
    do('di %d off' % SAM, 800)
    do('tab add', 800); shot('13-add-player')
    run('size 1240 760', 'wait 1200')
    do('tab band', 800); shot('14-band-1240x760')
    do('tab %d' % MIKE); do('block amp', 2500); window_shot('15-mike-amp-1240x760')
    do('amppage %d page cab' % MIKE, 1200); window_shot('15b-mike-amp-cab-1240x760')
    do('amppage %d page pedals' % MIKE, 1200); window_shot('15c-mike-amp-pedals-1240x760')
    do('amppage %d page amp' % MIKE, 800)
    do('block output', 1000); shot('16-mike-output-1240x760')
    do('block input', 1000); shot('17-mike-input-1240x760')
    # six players: two more, made up (removed again after)
    run('size 1440 900', 'wait 1000')
    do('add bass', 1200); do('add keys', 1200)
    do('tab band', 1000); shot('18-band-6')
    run('size 1240 760', 'wait 1200'); do('tab band', 800); shot('19-band-6-1240x760')
finally:
    lr.stop()
print('no test copy is left running', lr.running_test_copies())
