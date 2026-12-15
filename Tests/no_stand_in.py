# The band's interface or nothing. With the chosen interface away, Live Room must not open the computer's own
# microphone and speakers in its place (a live microphone beside its speakers feeds back), and must go on
# remembering the interface, its buffer size and its MIDI inputs, whatever is saved meanwhile.
# Here the "interface" is a device name that does not exist. A real unplug while running is not covered.
# Run: python3 Tests/no_stand_in.py
import lr, os, re, subprocess, sys, time
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)

AUDIO = '''<?xml version="1.0" encoding="UTF-8"?>

<DEVICESETUP deviceType="CoreAudio" audioOutputDeviceName="No Such Interface" audioInputDeviceName="No Such Interface"
             audioDeviceRate="48000.0" audioDeviceBufferSize="128">
  <MIDIINPUT name="No Such Kit" identifier="12345"/>
</DEVICESETUP>
'''

def launch(stand_in):
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=lr.DATA, LIVEROOM_REMOTE_PAGE=REPO + '/Assets/remote.html')
    if stand_in: env['LIVEROOM_TEST_STAND_IN'] = '1'
    log = open(lr.WORK + '/app.log', 'w')
    lr.refuse_if_another_copy()
    p = subprocess.Popen([APP], env=env, stdout=log, stderr=log)
    open(lr.WORK + '/pid', 'w').write(str(p.pid))
    for _ in range(80):
        time.sleep(0.5)
        out = subprocess.run(['lsof', '-nP', '-iTCP', '-sTCP:LISTEN', '-a', '-p', str(p.pid)], capture_output=True, text=True).stdout
        m = re.search(r'127\.0\.0\.1:(\d+) \(LISTEN\)', out)
        if m and int(m.group(1)) != 8750:
            lr.BASE = 'http://127.0.0.1:%d' % int(m.group(1)); return
    raise Exception('the test copy would not start')

def saved(): return open(lr.DATA + '/audio.xml').read()
def remembered(text): return 'audioOutputDeviceName="No Such Interface"' in text and 'audioInputDeviceName="No Such Interface"' in text \
                             and 'audioDeviceBufferSize="128"' in text and 'No Such Kit' in text

made_up_band()
open(lr.DATA + '/audio.xml', 'w').write(AUDIO)
try:
    print('the interface is away when the app starts')
    launch(False); time.sleep(6)   # (three rounds of the two-second look for the interface)
    s = get('/state')
    check('no inputs are open', s['inputs'] == [], s['inputs'])
    check('no outputs are open', s['outputs'] == [], s['outputs'])
    cmd(a='click', on=True, wait=0.5); cmd(a='click', on=False, wait=3.0)   # something to save
    s = get('/state')
    check('still none after the band saved and the look went round again', s['inputs'] == [] and s['outputs'] == [], (s['inputs'], s['outputs']))
    check('the band is all there', len(s['members']) >= 1, len(s['members']))
    stop(); time.sleep(0.5)
    check('the interface, its buffer and its MIDI inputs are still the ones saved', remembered(saved()), saved())

    print('started again, still away')
    launch(False); time.sleep(5)
    s = get('/state')
    check('no device again', s['inputs'] == [] and s['outputs'] == [], (s['inputs'], s['outputs']))
    stop(); time.sleep(0.5)
    check('and still remembered', remembered(saved()), saved())

    print('a test copy that asks for a stand-in gets one (the other checks need sound)')
    launch(True); time.sleep(5)
    s = get('/state')
    check('a device is open', s['outputs'] != [], s['outputs'])
    stop(); time.sleep(0.5)
    check('the interface is still the one remembered', remembered(saved()), saved())
finally:
    stop()
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
