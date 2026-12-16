# Which kinds of amp sound play without touching the heap (docs/realtime-rules.md 2, rule 1, and 3.4): every kind
# NeuralAmpModelerCore reads, run through nam::DSP::process by a small program (Tests/amp_heap.cpp) built here from
# Core and Eigen in third_party/, with every malloc, realloc and free on the processing thread counted from the very
# first piece. No audio device, no window, no sound, no test copy of Live Room. The sounds are made by
# Tests/amp_models.py (random numbers), with Core's own example files beside them.
#
#   - every kind Source/Amp.cpp allows (`kindPlaysLive`) makes no heap call, in pieces of 64 and of 1 to 64 samples
#   - the kind it refuses ("ConvNet") does: if this ever stops being so, the refusal can be looked at again
#   - Amp.cpp's list and this check name the same kinds
#
# Run it when Core's pin moves, or before a kind is added to `kindPlaysLive`.
#
#   python3 Tests/amp_heap.py
#
# On Windows (docs/windows-port-plan.md 6.3, step W5; docs/realtime-rules.md 9.3) the same, with the compiler and the
# options the app's own Release build gives Core (clang-cl, /MT, /arch:AVX2: Tests/win_tools.py), so the Eigen it counts
# is the Eigen the app runs, asking for memory lined up to 32 bytes. The count is through the program's imports of the
# heap's three calls (Source/win/HeapCount.h: why that way, and what it does not see). Before any amp the program counts
# six controls of its own (new, malloc and free, realloc, _aligned_malloc and _aligned_free, std::vector, new of a
# 32-aligned type); a 0 for an amp means nothing unless each of them counted at least 1, so this checks them first.
#
#   python Tests/amp_heap.py --asan      Windows only, step W5: the same program built with clang-cl's address sanitizer
#                                        (-fsanitize=address, the static runtime, /MT as the app is), run over every file. It does
#                                        not count: the sanitizer's own allocator stands in front of the heap, so the count's
#                                        controls would read 0 and mean nothing there. It judges what it is for: the program
#                                        runs every kind in pieces of 64 and of 1 to 64 samples and the sanitizer reports nothing
#                                        (an out-of-bounds read or write, a use after free, a misaligned Eigen access)
import glob, json, os, re, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import amp_models
WIN = sys.platform == 'win32'   # (every Windows form below is behind this; the Mac's lines are as they were)
if WIN: import win_tools
ASAN = WIN and '--asan' in sys.argv   # (the address sanitizer's form, below)

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CORE = REPO + '/third_party/NeuralAmpModelerCore'
EIGEN = REPO + '/third_party/eigen'
WORK = os.environ.get('LIVEROOM_TEST_DIR', os.path.join(tempfile.gettempdir() if WIN else os.environ.get('TMPDIR', '/tmp'), 'liveroom-tests')) + '/amp-heap'
ALLOWED = {'WaveNet', 'LSTM', 'Linear', 'Sequential', 'SlimmableContainer'}
REFUSED = {'ConvNet'}
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)

def build_windows(sources):
    """Windows: the same sources through clang-cl with the app's Release options (win_tools.APP_RELEASE: /MT, /O2, /arch:AVX2).
    --asan: with the address sanitizer, in a work folder of its own"""
    extra = ['-fsanitize=address', '/Zi', '/D_DISABLE_VECTOR_ANNOTATION', '/D_DISABLE_STRING_ANNOTATION'] if ASAN else []   # (the MSVC STL's own annotations need stl_asan.lib, which these Build Tools do not hold)
    work = WORK + '-asan' if ASAN else WORK
    out = work + '/heap.exe'
    if os.path.exists(out) and os.path.getmtime(out) > max([os.path.getmtime(s) for s in sources] + [os.path.getmtime(REPO + '/Source/win/HeapCount.h')]): return out
    os.makedirs(work + '/obj', exist_ok=True)
    objects, jobs = [], []
    for s in sources:
        objects.append(work + '/obj/' + os.path.basename(s) + '.obj')
        jobs.append(subprocess.Popen([win_tools.clang_cl()] + win_tools.APP_RELEASE + ['/DNAM_SAMPLE_FLOAT', '/DNAM_ENABLE_A2_FAST', '/I' + CORE, '/I' + CORE + '/NAM',
                                      '-imsvc', CORE + '/Dependencies/nlohmann', '-imsvc', EIGEN, '/w', '/c', s, '/Fo' + objects[-1]] + extra))
    if any(j.wait() != 0 for j in jobs): sys.exit('the program did not compile')
    subprocess.check_call([win_tools.clang_cl(), '/nologo', '/MT'] + objects + ['/Fe' + out] + extra)
    return out

def build():
    """the program with Core's sources, compiled as Live Room compiles them (single precision samples, the A2 fast path)"""
    out = WORK + '/heap'
    if WIN:
        return build_windows([REPO + '/Tests/amp_heap.cpp'] + sorted(glob.glob(CORE + '/NAM/*.cpp')) + sorted(glob.glob(CORE + '/NAM/wavenet/*.cpp')))
    sources = [REPO + '/Tests/amp_heap.cpp'] + sorted(glob.glob(CORE + '/NAM/*.cpp')) + sorted(glob.glob(CORE + '/NAM/wavenet/*.cpp'))
    if os.path.exists(out) and os.path.getmtime(out) > max(os.path.getmtime(s) for s in sources): return out
    os.makedirs(WORK + '/obj', exist_ok=True)
    objects, jobs = [], []
    for s in sources:
        objects.append(WORK + '/obj/' + os.path.basename(s) + '.o')
        jobs.append(subprocess.Popen(['clang++', '-std=c++20', '-mmacosx-version-min=12.0', '-O3', '-DNDEBUG', '-DNAM_SAMPLE_FLOAT', '-DNAM_ENABLE_A2_FAST',
                                      '-I', CORE, '-I', CORE + '/NAM', '-isystem', CORE + '/Dependencies/nlohmann', '-isystem', EIGEN, '-w', '-c', s, '-o', objects[-1]]))
    if any(j.wait() != 0 for j in jobs): sys.exit('the program did not compile')
    subprocess.check_call(['clang++'] + objects + ['-o', out])
    return out

if __name__ == '__main__':
    os.makedirs(WORK, exist_ok=True)
    files = sorted(amp_models.write_kinds(WORK + '/models').values()) + sorted(glob.glob(CORE + '/example_models/*.nam'))
    out = subprocess.run([build()] + files, capture_output=True, text=True)
    rows = [json.loads(l) for l in out.stdout.splitlines() if l.startswith('{')]
    if ASAN:   # (what the sanitizer is for; `interception_win: unhandled instruction` lines are its own note about a function it cannot hook, not a finding)
        rows = [r for r in rows if 'control' not in r]
        said = [l for l in out.stderr.splitlines() if l.strip() and 'interception_win' not in l]
        check('the program ran every file under the address sanitizer', out.returncode == 0 and len(rows) >= len(files) and not any('error' in r for r in rows), '%d rows, exit %d' % (len(rows), out.returncode))
        check('the sanitizer reported nothing', not said, '\n'.join(said[:40]))
        check('every sample was a number', all(r.get('finite') for r in rows if 'error' not in r))
        print('\n' + ('ALL PASS' if not fails else 'FAILED: %d' % len(fails)))
        sys.exit(1 if fails else 0)
    if WIN:   # (the controls first: each way of asking for memory is seen by the count, or no 0 below is worth anything)
        controls = [r for r in rows if 'control' in r]; rows = [r for r in rows if 'control' not in r]
        for r in controls: check('the count sees %s' % r['control'], r['calls'] >= 1, '%d heap calls counted' % r['calls'])
        check('all six controls ran', len(controls) == 6, len(controls))
        if len(controls) != 6 or any(r['calls'] < 1 for r in controls): sys.exit('the count does not see every way of asking for memory: no amp is judged by it')
    check('the program ran every file', out.returncode == 0 and len(rows) >= len(files), out.stderr[-600:])
    seen = set()
    for r in rows:
        if 'error' in r: check('%s is read' % r['file'], False, r['error']); continue
        seen.add(r['kind'])
        what = '%-28s %-18s %-5s' % (r['file'], r['kind'], r['size'])
        detail = 'first piece %d, 6000 pieces %d; %.1f us a piece of 64' % (r['firstPiece'], r['heapCalls'], r['meanMicros'])
        if r['kind'] in REFUSED: check(what + ' touches the heap while it plays (why it is refused)', r['heapCalls'] > 0, detail)
        else: check(what + ' no heap call while it plays', r['kind'] in ALLOWED and r['heapCalls'] == 0 and r['finite'], detail)
    check('every kind was run', seen == ALLOWED | REFUSED, sorted(seen))
    registered = set()
    for s in glob.glob(CORE + '/NAM/*.cpp') + glob.glob(CORE + '/NAM/wavenet/*.cpp'):
        registered |= set(re.findall(r'ConfigParserHelper\s+\w+\s*\(\s*"(\w+)"', open(s).read()))
    check('these are all the kinds this Core reads', registered == ALLOWED | REFUSED, sorted(registered))
    amp = open(REPO + '/Source/Amp.cpp').read()
    body = amp[amp.index('bool kindPlaysLive'):]; body = body[:body.index('}')]
    check('Source/Amp.cpp allows exactly the kinds that passed', set(re.findall(r'name == "(\w+)"', body)) == ALLOWED, sorted(set(re.findall(r'name == "(\w+)"', body))))
    print('\n' + ('ALL PASS' if not fails else 'FAILED: %d' % len(fails)))
    sys.exit(1 if fails else 0)
