# Which listed audio devices are the band's interface, and which one a first run opens by itself
# (docs/first-run-plan.md 2.2, E1 and E2; owner's approval of 2026-12-23): Engine::listDevices and
# Engine::firstRunDevice, asked through `--test-devices` on MADE-UP lists, so no device is ever opened or chosen
# (a test that chose one could change the interface the band is playing through).
#
#  1. A row is an audio interface, or the computer's own speakers and microphone (which the system lists as two
#     devices: one row). Nothing else is a row: a device that only plays or only listens, a meeting or streaming
#     program's device, wireless headphones, a screen. (The full panel, under More, still chooses those.)
#  2. An interface: it does input and output by one name, its name does not say otherwise (needs::isInterface) and
#     the system calls it a box on a cable, or does not say.
#  3. A first run opens the only interface listed; with none, or two, nothing is picked (it does what it did).
#  4. Interfaces stand first; the row in use is marked.
#  5. What this Mac lists now is read (only read: the report says no device was opened) and put through the same
#     rule, for the figures. May Live Room hear the inputs (platform::microphoneAccess) is said as one of its four
#     words: for a copy started from a terminal that is the terminal's answer, not the installed app's.
#
#  7. A device only just connected is not opened (Engine::DeviceAges; docs/realtime-rules.md 3.16): on a made-up
#     run of lists, what is there at launch is settled, a name that appears is not until it has been listed 6 s, and
#     one that goes and comes back is new again. (Engine::useDevice refuses such a row, and Audio settings draws it
#     as not ready: read, not run, like everything that opens a device.)
#  6. Audio settings in a silent test copy with no players: its picture with the plain list, and with More open (the
#     full panel under it), into Design/build/first-run/. Nothing is clicked in it. The pictures are for looking at.
#
# NOT checked here, and not checkable in a test copy: Engine::useDevice and the first run's own opening (they open a
# device), the Mac's question about the microphone, and the "Open Microphone settings" page. By hand: G10.
#   python3 Tests/first_device.py
import json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

count, failures = [0], []
def check(name, ok, detail=''):
    count[0] += 1
    print(('  ok   ' if ok else '  FAIL ') + name + ((' : ' + str(detail)) if detail != '' and not ok else ''))
    if not ok: failures.append(name)

def dev(name, kind, input=True, output=True): return {'name': name, 'input': input, 'output': output, 'kind': kind}

MAC = [dev('MacBook Air Speakers', 'builtIn', input=False), dev('MacBook Air Microphone', 'builtIn', output=False)]
PROGRAMS = [dev('NoMachine Audio Adapter', 'software'), dev('Steam Streaming Microphone', 'software'), dev('ZoomAudioDevice', 'software')]
UMC = dev('UMC1820', 'wired')

CASES = [
    {'name': 'one interface', 'devices': MAC + PROGRAMS + [UMC], 'inputInUse': 'UMC1820', 'outputInUse': 'UMC1820'},
    {'name': 'no interface', 'devices': MAC + PROGRAMS, 'inputInUse': 'MacBook Air Microphone', 'outputInUse': 'MacBook Air Speakers'},
    {'name': 'two interfaces', 'devices': MAC + [UMC, dev('Scarlett 2i2 USB', 'wired')]},
    {'name': 'kind not said', 'devices': [dev('UMC1820', 'unknown'), dev('MacBook Pro Speakers', 'unknown', input=False), dev('LG HDMI', 'unknown'), dev('AirPods Pro', 'unknown')]},
    {'name': 'one direction only', 'devices': MAC + [dev('USB Microphone', 'wired', output=False), dev('USB DAC', 'wired', input=False), dev('LG UltraFine Display Audio', 'screen', input=False)]},
    {'name': 'wireless and screens', 'devices': MAC + [dev('Soundcore Life', 'wireless'), dev('Studio Display', 'screen'), UMC]},
    {'name': 'a Mac with no microphone', 'devices': [dev('Mac mini Speakers', 'builtIn', input=False)], 'outputInUse': 'Mac mini Speakers'},
    {'name': 'nothing listed', 'devices': []},
]

def told(at, *names): return {'at': at, 'listed': list(names)}
def asked(at, name): return {'at': at, 'ask': name}
AGES = [
    [told(0, 'Mac', 'Old'), asked(0, 'Old'),                                        # there at launch: settled
     told(1000, 'Mac', 'Old', 'UMC1820'), asked(1000, 'UMC1820'), asked(6900, 'UMC1820'),   # plugged in at 1 s: not yet, nor at 6.9 s
     told(7000, 'Mac', 'Old', 'UMC1820'), asked(7000, 'UMC1820'),                   # listed 6 s: may be opened
     told(8000, 'Mac', 'Old'), told(9000, 'Mac', 'Old', 'UMC1820'),                 # unplugged, and back
     asked(9500, 'UMC1820'), asked(15000, 'UMC1820'), asked(15000, 'Never listed'), asked(15000, 'Old')],
    [asked(0, 'Anything')],                                                         # before the engine has been told any list (a first run's own pick)
]
AGES_WANTED = [[True, False, False, True, False, True, False, True], [True]]

def ask():
    work = lr.WORK + '/first-device'
    os.makedirs(work, exist_ok=True)
    data = work + '/data'
    lr.own_band(data, session=None)
    cases, report = work + '/cases.json', work + '/report.json'
    json.dump({'cases': CASES, 'ages': AGES}, open(cases, 'w', encoding='utf-8'))
    if os.path.exists(report): os.remove(report)
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=data)
    env.pop('LIVEROOM_STUDIO_TEST', None)
    assert os.path.exists(lr.APP), 'build it first: cmake --build build-drums'
    lr.refuse_if_another_copy()
    p = subprocess.Popen([lr.APP, '--test-devices', cases, report], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    try: said = p.communicate(timeout=60)[0]
    except subprocess.TimeoutExpired:
        lr._halt(p.pid); raise
    return said, (json.load(open(report, encoding='utf-8')) if os.path.exists(report) else {}), data

DRIVE = lr.WORK + '/drive-firstdevice'
PICTURES = lr.REPO + '/Design/build/first-run'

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

def pictures():
    """Audio settings, as a silent copy with nobody in the band shows it: the plain list, then with More open"""
    lr.own_band()
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.makedirs(PICTURES, exist_ok=True)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    made = {}
    lr.start(wait_for_kit=False); time.sleep(3)
    try:
        def playing(): st = lr.get('/state'); return (st.get('inputs'), [o['code'] for o in st.get('outputs', [])])   # (the channels of the device that plays)
        before = playing()
        for name, how in (('audio-settings.png', 'do tab audio'), ('audio-settings-more.png', 'do tab audio more')):
            file = PICTURES + '/' + name
            if os.path.exists(file): os.remove(file)
            run('do tab stage', 'size 1440 900', 'wait 300', how, 'wait 1500', 'shotdialog ' + file, 'wait 300')
            made[name] = os.path.getsize(file) if os.path.exists(file) else 0
        after = playing()
    finally:
        lr.stop()
    return made, before, after

if __name__ == '__main__':
    said, r, data = ask()
    check('the copy asked and wrote its report', 'DEVICES done' in said and bool(r), said.strip()[-300:])
    check('...and wrote no audio.xml (nothing was chosen)', not os.path.exists(data + '/audio.xml'))
    by = {c['name']: c for c in r.get('cases', [])}
    def rows(case): return by.get(case, {}).get('rows', [])
    def names(case): return [x['name'] for x in rows(case)]
    def row(case, name): return next((x for x in rows(case) if x['name'] == name), {})
    def first(case): return by.get(case, {}).get('first')

    c = 'one interface'
    check('one interface among the Mac\'s own sound and three programs\' devices: a first run opens it', first(c) == 'UMC1820', first(c))
    check('...it stands first in the list, marked as an interface and as in use', names(c)[:1] == ['UMC1820'] and row(c, 'UMC1820').get('isInterface') is True and row(c, 'UMC1820').get('inUse') is True, rows(c)[:1])
    check('...no program\'s device is in the list, whatever its name: the interface and the Mac\'s own row are', names(c) == ['UMC1820', 'MacBook Air Speakers'], names(c))
    own = row(c, 'MacBook Air Speakers')
    check('...the Mac\'s speakers and microphone are one row, opened as the two devices they are', own.get('ownSound') is True and own.get('outputName') == 'MacBook Air Speakers' and own.get('inputName') == 'MacBook Air Microphone'
          and 'MacBook Air Microphone' not in names(c) and own.get('isInterface') is False and own.get('inUse') is False, own)

    c = 'no interface'
    check('no interface: a first run picks nothing (it opens what it did before)', first(c) == '', first(c))
    check('...and the Mac\'s own row, the only one, is in use', row(c, 'MacBook Air Speakers').get('inUse') is True and names(c) == ['MacBook Air Speakers'], rows(c))

    c = 'two interfaces'
    check('two interfaces: a first run picks neither', first(c) == '' and [x['name'] for x in rows(c) if x['isInterface']] == ['UMC1820', 'Scarlett 2i2 USB'], (first(c), rows(c)))
    check('...both stand before the Mac\'s own row', names(c) == ['UMC1820', 'Scarlett 2i2 USB', 'MacBook Air Speakers'], names(c))

    c = 'kind not said'
    check('where the system does not say what a device is, its name decides: UMC1820 yes; HDMI, AirPods and lone speakers no', first(c) == 'UMC1820' and names(c) == ['UMC1820'], (first(c), rows(c)))

    c = 'one direction only'
    check('a USB microphone, a USB player and a screen (one direction each) are no rows and never a first run\'s pick', names(c) == ['MacBook Air Speakers'] and first(c) == '', (names(c), first(c)))

    c = 'wireless and screens'
    check('wireless headphones and a screen with a microphone are no rows; the interface beside them is picked', first(c) == 'UMC1820' and names(c) == ['UMC1820', 'MacBook Air Speakers'], (first(c), rows(c)))

    c = 'a Mac with no microphone'
    own = row(c, 'Mac mini Speakers')
    check('a Mac with speakers and no microphone: one row, no input device, in use', own.get('ownSound') is True and own.get('inputName') == '' and own.get('inUse') is True and first(c) == '', own)

    c = 'nothing listed'
    check('nothing listed: no rows, nothing picked', rows(c) == [] and first(c) == '', by.get(c))

    check('a device only just connected may not be opened: settled at launch, not for 6 s after it appears, new again when it comes back', r.get('ages') == AGES_WANTED, r.get('ages'))

    # what this Mac lists now: read, never opened
    seen, real = r.get('seen', []), r.get('rows', [])
    check('this Mac\'s own list was read (%d devices) and no device was opened for it' % len(seen), len(seen) > 0 and r.get('opened') is False, r.get('opened'))
    kinds = {d['name']: d['kind'] for d in seen}
    if sys.platform == 'darwin':
        own = [d['name'] for d in seen if d['kind'] == 'builtIn']
        check('the system says what each is: at least one device is the Mac\'s own, or a box on a cable', bool(own) or 'wired' in kinds.values(), kinds)
        check('no device that the system calls a program\'s, wireless or a screen is in the plain list',
              not any(kinds.get(x['name']) in ('software', 'wireless', 'screen') for x in real) and not any(x['isInterface'] and kinds.get(x['name']) == 'builtIn' for x in real), real)
    picked = r.get('first')
    check('what a first run would open here is the only interface listed, or nothing', picked == ([x['name'] for x in real if x['isInterface']] + [''])[0] if len([x for x in real if x['isInterface']]) == 1 else picked == '', picked)

    print('\nthis Mac now: ' + '; '.join('%s (%s%s%s)' % (d['name'], d['kind'], ', in' if d['input'] else '', ', out' if d['output'] else '') for d in seen))
    print('the plain list: ' + ('; '.join(x['name'] + (' [interface]' if x['isInterface'] else ' [own sound]' if x['ownSound'] else '') for x in real) or 'empty'))
    print('a first run would open: ' + (picked or 'what it did before (the Mac\'s default device)'))

    made, before, after = pictures()
    check('Audio settings was drawn with the plain list, and with More open (taller: the full panel under it)', made.get('audio-settings.png', 0) > 2000 and made.get('audio-settings-more.png', 0) > made.get('audio-settings.png', 0), made)
    check('...and opening it changed nothing about the device that plays (its inputs and outputs as before)', before == after and bool(before[1]), (before, after))
    check('no test copy is left running', lr.running_test_copies() == [], lr.running_test_copies())
    print('pictures: %s (%s)' % (PICTURES, ', '.join(made)))

    print('\n%d checks, %d failed' % (count[0], len(failures)))
    for f in failures: print('  FAILED: ' + f)
    sys.exit(1 if failures else 0)
