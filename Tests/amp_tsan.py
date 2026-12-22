# Neural Amp Modeler, built in, under the thread sanitizer (docs/nam-plan.md 5d 11, docs/realtime-rules.md): builds
# Tests/amp_tsan.cpp with Source/Amp.cpp and Source/AmpTest.cpp as the sanitizer build compiles them, links them with
# Core's and JUCE's objects from build-tsan/build-drums (which is only read: nothing is built in it), and runs it twice:
#
#   threads   a thread inside processBlock without a pause while another changes boards, knobs, amp sounds, settings
#             and the saved pedals (the message thread against the audio thread, and both against the loader)
#   offline   amp::runOfflineTests, all that Tests/amp_engine.py drives (the processing thread against the loader and
#             JUCE's convolution thread)
#
# The rule is: the sanitizer reports nothing. No test copy is started, no device is opened, nothing makes a sound.
# The sanitizer build must have been configured and built once (cmake --build build-tsan/build-drums): its compile and
# link lines are read from it, and its objects of Core and JUCE are used as they are.
#
#   python3 Tests/amp_tsan.py [--threads-only] [--seconds 40]
import os, re, shlex, shutil, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import amp_models

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.environ.get('LIVEROOM_TSAN_BUILD') or ROOT + '/build-tsan/build-drums'   # (named build-drums inside, as the app's asset step requires; docs/realtime-rules.md 3.13)
WORK = os.path.join(tempfile.gettempdir(), 'liveroom-tests', 'amp-tsan')

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

def ninja_command(target):
    out = subprocess.run(['ninja', '-C', BUILD, '-t', 'commands', target], capture_output=True, text=True).stdout.strip().splitlines()
    return out[-1] if out else ''

def build():
    """the program, in WORK; build-tsan/build-drums is read and not written"""
    compile_line = ninja_command('CMakeFiles/LiveRoom.dir/Source/Amp.cpp.o')
    app = next((l.split(':')[0][len('build '):].replace('$ ', ' ') for l in open(BUILD + '/build.ninja') if l.startswith('build LiveRoom_artefacts') and 'MacOS/Live$ Room:' in l), '')
    link_line = ninja_command(app)
    if '-fsanitize=thread' not in compile_line or not link_line: return None, 'build-tsan/build-drums is not a thread-sanitizer build that has been configured'
    # JUCE's modules are Objective-C++ (.mm), which take CMAKE_OBJCXX_FLAGS and not CMAKE_CXX_FLAGS: without the flag there
    # JUCE's atomics and thread joins are invisible to the sanitizer and it reports races that are not (2026-12-21)
    if '-fsanitize=thread' not in ninja_command('CMakeFiles/LiveRoom.dir/third_party/JUCE/modules/juce_core/juce_core.mm.o'):
        return None, "build-tsan/build-drums leaves JUCE uninstrumented: juce_core.mm.o's compile line has no -fsanitize=thread (set CMAKE_OBJCXX_FLAGS and CMAKE_OBJC_FLAGS too; docs/realtime-rules.md section 7)"
    words = shlex.split(compile_line.split(' && ')[-1])
    objects = []
    for source in ('Source/Amp.cpp', 'Source/AmpTest.cpp', 'Tests/amp_tsan.cpp'):
        obj = WORK + '/' + os.path.basename(source) + '.o'; w = list(words)
        w[w.index('-o') + 1] = obj; w[w.index('-c') + 1] = ROOT + '/' + source
        if '-MF' in w: w[w.index('-MF') + 1] = obj + '.d'
        if '-MT' in w: w[w.index('-MT') + 1] = obj
        done = subprocess.run(w, cwd=BUILD, capture_output=True, text=True)
        if done.returncode != 0: return None, source + ':\n' + done.stderr[-3000:]
        objects.append(obj)
    words = shlex.split(link_line.split(' && ')[0] if ' -o ' in link_line.split(' && ')[0] else next(p for p in link_line.split(' && ') if ' -o ' in p))
    program = WORK + '/amp_tsan'
    kept = [w for w in words if not re.match(r'CMakeFiles/LiveRoom\.dir/Source/', w)]
    missing = [w for w in kept if w.endswith('.o') and not os.path.exists(BUILD + '/' + w)]
    if missing: return None, 'build-tsan/build-drums has not been built: %d objects are not there (%s ...)' % (len(missing), missing[0])
    kept[kept.index('-o') + 1] = program
    done = subprocess.run(kept + objects, cwd=BUILD, capture_output=True, text=True)
    if done.returncode != 0: return None, 'link:\n' + done.stderr[-3000:]
    return program, ''

def reports(text):
    return [b for b in re.split(r'(?m)^={18}$', text) if 'WARNING: ThreadSanitizer' in b]

def warnings(text):
    m = re.search(r'ThreadSanitizer: reported (\d+) warnings', text)
    return int(m.group(1)) if m else 0

def run(program, *words, timeout=3600):
    env = dict(os.environ); env['TSAN_OPTIONS'] = 'halt_on_error=0 report_signal_unsafe=0 abort_on_error=0'   # (abort_on_error=0: macOS aborts at exit after a report; a pass is told by the "reported N warnings" line)
    env['LIVEROOM_DATA_DIR'] = WORK + '/data'   # (its own folder; nothing of the band's is read)
    done = subprocess.run([program] + list(words), capture_output=True, text=True, timeout=timeout, env=env)
    return done.returncode, done.stdout, done.stderr

def main():
    seconds = sys.argv[sys.argv.index('--seconds') + 1] if '--seconds' in sys.argv else '40'
    shutil.rmtree(WORK, ignore_errors=True); os.makedirs(WORK + '/run'); os.makedirs(WORK + '/data')
    made = WORK + '/run/made'; amp_models.write_all(made); amp_models.write_pedals(made + '/pedals')
    program, problem = build()
    check('the program is built from Source/Amp.cpp, Source/AmpTest.cpp and Tests/amp_tsan.cpp as the sanitizer build compiles them', program is not None, problem)
    if program is None: return

    say('\n== 1. Two threads: one inside processBlock, one changing boards, knobs, amp sounds, settings and the saved pedals (%s s)' % seconds)
    code, out, err = run(program, 'threads', made, seconds)
    line = next((l for l in out.splitlines() if l.startswith('THREADS')), '')
    say('        ' + line)
    found = reports(err)
    check('it ran to its end: every board settled, every sample a number', code in (0, 66) and 'unsettled 0' in line and 'notNumbers 0' in line, (code, line, err[-600:] if not line else ''))
    check('the thread sanitizer reports nothing', not found and not warnings(err), '%d reports; the first:\n%s' % (len(found), found[0][:6000]) if found else '')

    if '--threads-only' in sys.argv: return
    say('\n== 2. amp::runOfflineTests (what Tests/amp_engine.py drives), under the sanitizer: slow')
    code, out, err = run(program, 'offline', made, WORK + '/run/report.json')
    found = reports(err)
    check('it ran to its end', 'AMP done' in out, (code, out[-300:], err[-600:] if 'AMP done' not in out else ''))
    check('the thread sanitizer reports nothing', not found and not warnings(err), '%d reports; the first:\n%s' % (len(found), found[0][:6000]) if found else '')

main()
say('\n%s' % ('ALL PASS' if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)
