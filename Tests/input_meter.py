# The input meter of a channel whose input pair comes straight to its volume stage, past the feed and any plugin (a
# stereo audio source, a kit module's own sound): GainProcessor::setMetersInput and readInputPeak.
#  1. On the stage itself, by the app's own `--test-mix`, with no audio device, no band and no sound (its INPUTMETER
#     lines): off it keeps nothing; on it shows the signal as it arrives, before mute, level and a recorded track's own
#     level; a reading takes it; and metering changes no sample.
#  2. In a silent test copy of a made-up band (Tests/fixtures/input_pair_band.xml; never the real app): Engine::rewire
#     switches the stage's meter on for an input pair wired past the feed and for nothing else, and off again when the
#     pair is unwired; the Input page then shows what comes in, with both Gain knobs named. Nothing is played: no
#     signal can be put into a pair from inside the copy (the Studio's made-up signal goes in at the feed), so the level
#     read from a real pair is not checked here.
# Every other instrument's input meter is its feed's, before the plugin: Tests/stage_tabs.py ("the input meter").
#   python3 Tests/input_meter.py
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)

out = lr.once(['--test-mix'])
lines = [l for l in out.splitlines() if l.startswith('INPUTMETER ')]
check('--test-mix reported the input meter of a pair that comes straight to the volume stage (%d lines)' % len(lines), len(lines) == 6, out[-600:])
for l in lines:
    check(l[len('INPUTMETER '):].rsplit(':', 1)[0], l.endswith(': ok'), l)
mixpan = [l for l in out.splitlines() if l.startswith('MIXPAN ')]
check('...and its %d pan and mute lines are all ok, as before' % len(mixpan), len(mixpan) == 27 and all(l.endswith(': ok') for l in mixpan), [l for l in mixpan if not l.endswith(': ok')])

print('== in a test copy: the pair that goes past the feed')
DRIVE = lr.WORK + '/drive-inputmeter'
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
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))
def do(line, wait=400): return run('do stagetab ' + line, 'wait %d' % wait)

lr.fixture_band(lr.REPO + '/Tests/fixtures/input_pair_band.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
pid = lr.start(wait_for_kit=False); time.sleep(3)
LOU, SOURCE = 1, 2
try:
    run('do tab stage', 'size 1440 900', 'wait 800')
    do('tab %d' % LOU, 500); do('section input', 500)
    d = dump()['input']
    check('Lou\'s guitar (Direct, through its feed): the volume stage does not meter its input, the page shows what comes in',
          d['stageMeter'] is False and d['trueInput'] and d['shows'] == 'input' and 'Gain 3' in d['gainWords'] and 'no gain of its own' in d['gainWords'], d)
    do('instrument %d' % SOURCE, 600)
    d = dump()['input']
    print('        the source comes in on %r' % d['field'])
    check('Lou\'s audio source on a pair of inputs: its volume stage meters what comes in',
          d['stageMeter'] is True and d['trueInput'] and d['shows'] == 'input' and d['caption'] == 'Loudest', d)
    check('...and the words name both knobs', 'Gain 1 and Gain 2' in d['gainWords'], d['gainWords'])
    check('...the level is a figure in dB, the Clip light out (%.1f dB)' % d['level'], -100.0 <= d['level'] <= 0.1 and not d['clipLight'], d)
    do('input choose No input', 600)
    d = dump()['input']
    check('No input chosen for it: the pair is unwired and the stage\'s meter is off again', d['field'] == 'No input' and d['stageMeter'] is False and not d['aimHere'], d)
    time.sleep(1.5)
    d = dump()['input']
    check('...and nothing is shown as coming in (%.1f dB)' % d['level'], d['level'] <= -99.9 and not d['clipped'], d)
finally:
    lr.stop()

left = lr.running_test_copies()
print('no test copy is left running', left)
print('%d failed' % len(fails) if fails else 'all good')
sys.exit(1 if fails else 0)
