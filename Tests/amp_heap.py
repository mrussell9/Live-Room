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
import glob, json, os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import amp_models

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CORE = REPO + '/third_party/NeuralAmpModelerCore'
EIGEN = REPO + '/third_party/eigen'
WORK = os.environ.get('LIVEROOM_TEST_DIR', os.path.join(os.environ.get('TMPDIR', '/tmp'), 'liveroom-tests')) + '/amp-heap'
ALLOWED = {'WaveNet', 'LSTM', 'Linear', 'Sequential', 'SlimmableContainer'}
REFUSED = {'ConvNet'}
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)

def build():
    """the program with Core's sources, compiled as Live Room compiles them (single precision samples, the A2 fast path)"""
    out = WORK + '/heap'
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
