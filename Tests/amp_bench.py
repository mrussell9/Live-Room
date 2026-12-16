# Phase 0 of docs/nam-plan.md: what Neural Amp Modeler models cost on this Mac at 48 kHz, in blocks of 64 and 512
# samples, one, three and six at once. No audio device, no window, no sound, no test copy of Live Room: a small
# program (Tests/amp_bench.cpp) built here from NeuralAmpModelerCore and Eigen in third_party/, run on models whose
# weights are random numbers (Tests/amp_models.py).
#
#     python3 Tests/amp_bench.py            # every shape, flat out and paced; about three minutes
#     python3 Tests/amp_bench.py --quick    # two seconds a measurement, no paced runs
#     python3 Tests/amp_bench.py --paced    # only the paced runs, which have the scheduling of an audio thread
#     python3 Tests/amp_bench.py --asan     # the same program under the address sanitizer (Eigen's alignment), quick
#
# The numbers are of the Mac as it is while this runs: say what else was running when you write them down.
#
# On Windows (docs/windows-port-plan.md 2.5 and 6.2, step W3) the same, with the compiler Live Room is built with
# there (clang-cl, found by Tests/win_tools.py) and the options the app's own Release build gives Core, so the
# program costs what the app's amp costs. Two things are other there:
#   - heap calls are not counted yet (step W5): the heap column says -1, "not counted", and that is not a problem
#   - it is built for a processor with AVX2 (/arch:AVX2), as the whole app is there since the owner's decision of
#     2026-12-15 (the plan's 2.5.1). `--plain` builds the same program without, into files of its own beside the
#     others, for the comparison only: nothing a friend gets is built that way. `--asan` is not offered
#     python Tests/amp_bench.py --plain     # as the first line, built without /arch:AVX2
import json, os, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import amp_models

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CORE = REPO + '/third_party/NeuralAmpModelerCore'
EIGEN = REPO + '/third_party/eigen'
WIN = sys.platform == 'win32'   # (every Windows form below is behind this; the Mac's lines are as they were)
if WIN:
    import win_tools
    WORK = os.environ.get('LIVEROOM_TEST_DIR', os.path.join(tempfile.gettempdir(), 'liveroom-tests')) + '/amp-bench'
else:
    WORK = os.environ.get('LIVEROOM_TEST_DIR', os.path.join(os.environ.get('TMPDIR', '/tmp'), 'liveroom-tests')) + '/amp-bench'

def build_windows(name, flags, sources):
    """Windows: the same sources through clang-cl with the app's own Release options (win_tools.APP_RELEASE, which
    name AVX2; without it for `--plain`) and `flags`"""
    release = [o for o in win_tools.APP_RELEASE if o != win_tools.APP_ARCH or '--plain' not in sys.argv]
    out = WORK + '/' + name + '.exe'
    newest = max(os.path.getmtime(s) for s in sources)
    if os.path.exists(out) and os.path.getmtime(out) > newest: return out
    objects, jobs = [], []
    os.makedirs(WORK + '/obj-' + name, exist_ok=True)
    for s in sources:
        o = WORK + '/obj-' + name + '/' + os.path.basename(s) + '.obj'; objects.append(o)
        jobs.append(subprocess.Popen([win_tools.clang_cl()] + release + ['/DNAM_SAMPLE_FLOAT', '/DNAM_ENABLE_A2_FAST', '/I' + CORE, '/I' + CORE + '/NAM',
                                      '-imsvc', CORE + '/Dependencies/nlohmann', '-imsvc', EIGEN, '/w', '/c', s, '/Fo' + o] + flags))
    for j in jobs:
        if j.wait() != 0: sys.exit('the benchmark did not compile')
    subprocess.check_call([win_tools.clang_cl(), '/nologo', '/MT'] + objects + ['/Fe' + out])
    return out

def build(name, flags):
    """the benchmark with NAM's sources, compiled as Live Room compiles them (single precision samples, the A2 fast path)"""
    out = WORK + '/' + name
    sources = [REPO + '/Tests/amp_bench.cpp'] + sorted(CORE + '/NAM/' + f for f in os.listdir(CORE + '/NAM') if f.endswith('.cpp')) \
            + sorted(CORE + '/NAM/wavenet/' + f for f in os.listdir(CORE + '/NAM/wavenet') if f.endswith('.cpp'))
    if WIN: return build_windows(name, flags, sources)
    newest = max(os.path.getmtime(s) for s in sources)
    if os.path.exists(out) and os.path.getmtime(out) > newest: return out
    objects = []
    os.makedirs(WORK + '/obj-' + name, exist_ok=True)
    jobs = []
    for s in sources:
        o = WORK + '/obj-' + name + '/' + os.path.basename(s) + '.o'; objects.append(o)
        jobs.append(subprocess.Popen(['clang++', '-std=c++20', '-mmacosx-version-min=12.0', '-DNDEBUG', '-DNAM_SAMPLE_FLOAT', '-DNAM_ENABLE_A2_FAST',
                                      '-I', CORE, '-I', CORE + '/NAM', '-isystem', CORE + '/Dependencies/nlohmann', '-isystem', EIGEN, '-w', '-c', s, '-o', o] + flags))
    for j in jobs:
        if j.wait() != 0: sys.exit('the benchmark did not compile')
    subprocess.check_call(['clang++'] + objects + ['-o', out] + [f for f in flags if f.startswith('-fsanitize')])
    return out

def run(binary, files, quick):
    out = subprocess.run([binary] + (['--quick'] if quick else ['--paced'] if '--paced' in sys.argv else []) + files, capture_output=True, text=True)
    rows = [json.loads(l) for l in out.stdout.splitlines() if l.startswith('{')]
    if out.returncode != 0 or out.stderr.strip(): print(out.stderr[-3000:])
    return rows, out.returncode

def table(rows, title):
    print('\n' + title)
    print('%-18s %-6s %2s %4s %-5s %9s %9s %9s %9s %7s %7s %5s' % ('model', 'size', 'n', 'blk', 'how', 'mean us', 'median', 'p99', 'worst', 'median %', 'worst %', 'heap'))
    for r in rows:
        if 'error' in r: print(r['file'], 'ERROR', r['error']); continue
        print('%-18s %-6s %2d %4d %-5s %9.1f %9.1f %9.1f %9.1f %7.2f %7.1f %5d' % (r['file'], r['size'], r['instances'], r['block'], 'paced' if r['paced'] else 'flat',
              r['meanMicros'], r['medianMicros'], r['p99Micros'], r['worstOfAllMicros'], r['medianPercent'], 100.0 * r['worstOfAllMicros'] / r['blockMicros'], r['heapCalls']))

if __name__ == '__main__':
    os.makedirs(WORK, exist_ok=True)
    made = amp_models.write_all(WORK + '/models')
    files = [made[k] for k in ('a2', 'a1_standard', 'a1_lite', 'a1_feather', 'a1_nano')]
    quick = '--quick' in sys.argv
    if WIN and '--asan' in sys.argv: sys.exit('--asan is not offered on Windows yet (one address-sanitizer build is step W5\'s)')
    if '--asan' in sys.argv:
        rows, code = run(build('bench-asan', ['-O1', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']), files, True)
        table(rows, 'Under the address and undefined-behaviour sanitizers (times mean nothing here)')
        print('\nsanitizers: %s' % ('clean' if code == 0 and all(r.get('finite') for r in rows) else 'SOMETHING REPORTED, see above'))
        sys.exit(code)
    all_rows = {}
    builds = (('bench-O3', ['-O3']), ('bench-Ofast', ['-O3', '-ffast-math']))
    if WIN:   # (the app's Release options are in build_windows: /O2, which this compiler reads as the Mac's -O3, and /arch:AVX2
              #  unless --plain. Each way has files of its own, named for it: a program built one way is never taken for the other)
        way = '-plain' if '--plain' in sys.argv else '-avx2'
        builds = (('bench-O3' + way, []), ('bench-Ofast' + way, ['/clang:-ffast-math']))
    for name, flags in builds:
        rows, code = run(build(name, flags), files, quick)
        all_rows[name] = rows
        table(rows, name + ': 48 kHz; a block is every instance once, on one thread; % is of the block\'s own time. Mean, median and p99 are of the quietest of the repetitions; worst is the longest block of all of them')
    for r in all_rows[builds[0][0]]:
        if 'error' not in r and r['instances'] == 1 and r['block'] == 64 and not r['paced']:
            print('%-18s %-6s %-40s load %.1f ms, size and warm up %.1f ms, any rate: %d, made for %d Hz, finite %d, peak %.3f' % (
                r['file'], r['size'], r['kind'][-40:], r['loadMs'], r['resetMs'], r['supportsAnyRate'], r['expectedRate'], r['finite'], r['peak']))
    results = WORK + ('/results-plain.json' if WIN and '--plain' in sys.argv else '/results.json')
    json.dump(all_rows, open(results, 'w'), indent=1)
    if WIN:   # (-1 in the heap column: not counted on Windows yet, which is not a heap call; anything else there is)
        bad = [r for rows in all_rows.values() for r in rows if 'error' in r or not r['finite'] or r['heapCalls'] != -1]
        print('\n%s (built %s; results in %s)' % ('every model ran, finite; HEAP CALLS NOT COUNTED on Windows yet (step W5)' if not bad else 'PROBLEMS: %d rows' % len(bad),
              'PLAIN, without /arch:AVX2: not what the app is' if '--plain' in sys.argv else 'with /arch:AVX2, as the app is', results))
        sys.exit(1 if bad else 0)
    bad = [r for rows in all_rows.values() for r in rows if 'error' in r or not r['finite'] or r['heapCalls']]
    print('\n%s (results in %s)' % ('every model ran, finite, with no heap call while processing' if not bad else 'PROBLEMS: %d rows' % len(bad), WORK + '/results.json'))
