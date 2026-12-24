# What only the computer's own system can say (Source/Platform.h, part (2): platform::), asked once through
# `--test-platform` (Source/PlatformTest.cpp) and judged against answers got by another road. Step S2 of
# docs/windows-port-plan.md: these functions have one body for each system Live Room is built for, and this is the
# first thing a new one has to pass. No window, no band, no audio device, no sound.
#
#  1. SHA-256 (the room's password; the name of every amp sound, cab and pedal file): a made-up file of 3 MB and
#     a bit, held against Python's own; the standard's three examples and a million of the letter a, held against
#     the answers the standard prints. A library copied from one system to another stays valid only if these hold.
#  2. The computer's model: on a Mac what `sysctl -n hw.model` says; anywhere, said and not "unknown".
#  3. The memory figure: a plausible size, and it grows by about the 64 MB the check holds while it asks again.
#  4. Where the app's pictures are: the folder the build put them in (on a Mac the bundle's Resources), holding
#     every set the source has (Assets/amp as amp; the rooms' sets went with the old Stage, docs/stage-tabs-plan.md c1).
#  5. The measuring priority: made and ended, nested and again, without a fault. NOT checked: that the system then
#     runs the thread on its fast cores (a program cannot ask; Tests/amp_cost.py's figures are what would show it).
#  6. May Live Room hear the inputs: the system's answer (platform::systemMicrophoneAccess) is one of its four words,
#     and what the app goes by (platform::microphoneAccess) is "allowed" in a test copy unless a test names another.
#     NOT checked: the installed app's own answer (a copy started from a terminal is answered for the terminal), nor
#     the page platform::openMicrophoneSettings opens (it would put System Settings on the owner's screen).
#
# The copy runs with a data folder of its own that holds nothing of the real band's (lr.own_band: not its plugin
# list either, which lr.once would copy). Never the real app, never port 8750.
#   python3 Tests/platform_seam.py
import hashlib, json, os, random, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

count, failures = [0], []
def check(name, ok, detail=''):
    count[0] += 1
    print(('  ok   ' if ok else '  FAIL ') + name + ((' : ' + str(detail)) if detail != '' and not ok else ''))
    if not ok: failures.append(name)

KNOWN = {   # FIPS 180-4's examples (NIST's "SHA256.pdf" and the million-a example of its long messages)
    'sha256Empty':   'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855',
    'sha256Abc':     'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad',
    'sha256Longer':  '248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1',
    'sha256Million': 'cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0',
}

def ask(**more):
    """runs the copy once with --test-platform on a made-up file and returns (the file's bytes, what it printed, its report).
    more: environment variables for this run alone"""
    work = lr.WORK + '/platform-seam'
    os.makedirs(work, exist_ok=True)
    data = work + '/data'
    lr.own_band(data, session=None)
    made = random.Random(20261214).randbytes(3 * 1024 * 1024 + 17)   # (not a whole number of SHA-256's 64-byte pieces)
    block, report = work + '/bytes.bin', work + '/report.json'
    open(block, 'wb').write(made)
    if os.path.exists(report): os.remove(report)
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=data)
    env.pop('LIVEROOM_STUDIO_TEST', None); env.pop('LIVEROOM_TEST_MICROPHONE', None)
    env.update(more)
    assert os.path.exists(lr.APP), 'build it first: cmake --build build-drums'
    lr.refuse_if_another_copy()
    p = subprocess.Popen([lr.APP, '--test-platform', block, report], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    try: said = p.communicate(timeout=60)[0]
    except subprocess.TimeoutExpired:
        lr._halt(p.pid); raise
    return made, said, (json.load(open(report, encoding='utf-8')) if os.path.exists(report) else {})

if __name__ == '__main__':
    made, said, r = ask()
    check('the copy asked and wrote its report', 'PLATFORM done' in said and bool(r), said.strip()[-300:])

    check('SHA-256 of a made-up file of %d bytes is Python\'s own' % len(made), r.get('sha256File') == hashlib.sha256(made).hexdigest(), r.get('sha256File'))
    for name, answer in KNOWN.items():
        check('SHA-256, the standard\'s example: ' + name[6:].lower(), r.get(name) == answer, r.get(name))

    model = r.get('model', '')
    check('the computer\'s model is said', bool(model) and model != 'unknown', model)
    if sys.platform == 'darwin':
        own = subprocess.run(['sysctl', '-n', 'hw.model'], capture_output=True, text=True).stdout.strip()
        check('and is what the system itself says', model == own, '%r, the system %r' % (model, own))

    MB = 1024 * 1024
    footprint, holding, held = r.get('footprint', 0), r.get('footprintHolding', 0), r.get('held', 0)
    check('the memory figure is a plausible size (2 MB to 2 GB)', 2 * MB < footprint < 2048 * MB, footprint)
    check('holding 64 MB more, it says between 48 and 96 MB more', held == 64 * MB and 48 * MB < holding - footprint < 96 * MB, (holding - footprint) / MB)

    resources, program = r.get('resources', ''), r.get('program', '')
    check('the pictures\' folder is in the build, beside this program',
          os.path.isabs(resources) and os.path.realpath(resources).startswith(os.path.realpath(os.path.dirname(os.path.dirname(lr.APP)))), resources)
    if sys.platform == 'darwin':
        check('on a Mac: Contents/Resources of the bundle the program is in', os.path.realpath(resources) == os.path.realpath(os.path.dirname(os.path.dirname(program)) + '/Resources'), '%s, program %s' % (resources, program))
    wanted = [(a, b, c) for a, b, c in (('amp', 'Assets/amp', 'page.json'),)
              if os.path.isfile(lr.REPO + '/' + b + '/' + c)]
    sets = r.get('sets', '').split()
    check('it holds every picture set the source has (%s)' % ', '.join(a for a, _, _ in wanted), all(a in sets for a, _, _ in wanted), sets)
    check('and each set there has its list of pictures (page.json)', all(os.path.isfile(resources + '/' + a + '/' + c) for a, _, c in wanted))

    check('the measuring priority was made and ended, nested and again', r.get('priority') == 'made and ended', r.get('priority'))
    if sys.platform == 'win32':
        # (the thread's priority as Windows says it, 0 normal and 2 highest, and what Windows last accepted from the
        #  thread about throttling it, which Windows will not say back. Read before, in one, in one inside it, with
        #  the inner one gone, after both, in a second, after it. Source/win/PlatformWin.cpp)
        standing = r.get('priorityStanding', '').split('|')
        check('on Windows: while one lives the thread is at "highest" and Windows has accepted "never throttled", one inside another changes nothing, and after the last it is as it was',
              len(standing) == 7 and standing[1] == standing[2] == standing[3] == standing[5] == '2 never' and standing[0] == standing[4] == standing[6] == '0 system', standing)

    # (docs/first-run-plan.md B1. Asking never brings the system's question up. For a copy started from a terminal the
    #  Mac answers for the terminal, so which word the system's is says nothing of the installed app: only that it is
    #  one of them. What the app goes by is therefore "allowed" in a test copy, unless LIVEROOM_TEST_MICROPHONE names
    #  another word: asked a second time with "refused". Windows: a stub whose system answer is allowed.)
    mic, system = r.get('microphoneAccess'), r.get('microphoneAccessSystem')
    check('may Live Room hear the inputs: the system says one of allowed, refused, notAsked, unknown', system in ('allowed', 'refused', 'notAsked', 'unknown'), system)
    check('...a test copy goes by "allowed" whatever the system said of the terminal', mic == 'allowed', mic)
    if sys.platform == 'win32':
        check('on Windows: the system\'s answer is allowed (not asked of Windows yet)', system == 'allowed', system)
    _, said2, r2 = ask(LIVEROOM_TEST_MICROPHONE='refused')
    check('...and by "refused" when a test tells it so (LIVEROOM_TEST_MICROPHONE), the system\'s own word unchanged', r2.get('microphoneAccess') == 'refused' and r2.get('microphoneAccessSystem') == system, (r2.get('microphoneAccess'), r2.get('microphoneAccessSystem')))

    if failures: print('what the copy said:\n' + said)
    print('\nfigures: model %s, memory %.1f MB (%.1f MB more holding 64), pictures in %s (%s), microphone access as the system says it of this copy: %s' % (model, footprint / MB, (holding - footprint) / MB, resources, ' '.join(sets), system))
    print('%d checks, %d failed' % (count[0], len(failures)))
    for f in failures: print('  FAIL', f)
    sys.exit(1 if failures else 0)
