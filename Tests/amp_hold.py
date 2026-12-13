# Neural Amp Modeler, built in: the hold of a playing board's switches and knobs (docs/nam-plan.md 5d 15, "The hold",
# P4a item 6). Builds Tests/amp_hold.cpp with Source/Amp.cpp as the test build compiles it, links them with Core's and
# JUCE's objects from build-drums (which is only read: nothing is built in it), and runs it. Two threads: one inside
# processBlock without a pause, one changing the board a thousand times. Before each change the playing board has a
# pedal at Level 10; the rule is that until the dip begins its level never falls under 0.9 of what it was (a switch
# or knob of the new board heard on the old one would take the whole 12 dB off).
#
# That the test finds the defect: on the amp as it was before the review's change (4f7f545, with --amp) the level
# fell before the dip in 287 changes of 300. A slow pedal stands before the watched one and the changing thread is
# kept awake before each change, for that reason: without the two, the same amp passed 1000 changes of 1000.
#
# No test copy is started, no device is opened, nothing makes a sound. It keeps one core busy for a minute or two.
# build-drums must have been configured and built once: its compile and link lines are read from it, and its objects
# of Core and JUCE are used as they are. This is not a sanitizer build, on purpose: the sanitizer sees nothing here
# (every value is an atomic), and slows the audio thread until the moment that matters is never met.
#
#   python3 Tests/amp_hold.py [--changes 1000] [--amp <Amp.cpp>]
#
# --amp: another copy of Amp.cpp in place of Source/Amp.cpp (to see that the test finds the defect in the amp as it was
# before the change: `git show c12f89a:Source/Amp.cpp > /some/where/Amp.cpp`). Then the run is expected to fail.
import os, re, shlex, shutil, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import amp_models

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = ROOT + '/build-drums'
WORK = os.path.join(tempfile.gettempdir(), 'liveroom-tests', 'amp-hold')

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

def ninja_command(target):
    out = subprocess.run(['ninja', '-C', BUILD, '-t', 'commands', target], capture_output=True, text=True).stdout.strip().splitlines()
    return out[-1] if out else ''

def build(amp_source):
    """the program, in WORK; build-drums is read and not written"""
    compile_line = ninja_command('CMakeFiles/LiveRoom.dir/Source/Amp.cpp.o')
    app = next((l.split(':')[0][len('build '):].replace('$ ', ' ') for l in open(BUILD + '/build.ninja') if l.startswith('build LiveRoom_artefacts') and 'MacOS/Live$ Room:' in l), '')
    link_line = ninja_command(app)
    if not compile_line or not link_line: return None, 'build-drums has not been configured', ''
    if '-fsanitize' in compile_line: return None, 'build-drums is a sanitizer build: this test is for a plain one', ''
    words = shlex.split(compile_line.split(' && ')[-1])
    objects, warnings = [], ''
    for source in (amp_source, ROOT + '/Tests/amp_hold.cpp'):
        obj = WORK + '/' + os.path.basename(source) + '.o'; w = list(words)
        w[w.index('-o') + 1] = obj; w[w.index('-c') + 1] = source
        if '-MF' in w: w[w.index('-MF') + 1] = obj + '.d'
        if '-MT' in w: w[w.index('-MT') + 1] = obj
        w += ['-I', ROOT + '/Source']      # (for a copy of Amp.cpp that stands somewhere else)
        done = subprocess.run(w, cwd=BUILD, capture_output=True, text=True)
        if done.returncode != 0: return None, source + ':\n' + done.stderr[-3000:], ''
        warnings += done.stderr
        objects.append(obj)
    first = link_line.split(' && ')[0]
    words = shlex.split(first if ' -o ' in first else next(p for p in link_line.split(' && ') if ' -o ' in p))
    program = WORK + '/amp_hold'
    kept = [w for w in words if not re.match(r'CMakeFiles/LiveRoom\.dir/Source/', w)]
    missing = [w for w in kept if w.endswith('.o') and not os.path.exists(BUILD + '/' + w)]
    if missing: return None, 'build-drums has not been built: %d objects are not there (%s ...)' % (len(missing), missing[0]), ''
    kept[kept.index('-o') + 1] = program
    done = subprocess.run(kept + objects, cwd=BUILD, capture_output=True, text=True)
    if done.returncode != 0: return None, 'link:\n' + done.stderr[-3000:], ''
    return program, '', warnings

def main():
    changes = sys.argv[sys.argv.index('--changes') + 1] if '--changes' in sys.argv else '1000'
    amp_source = os.path.abspath(sys.argv[sys.argv.index('--amp') + 1]) if '--amp' in sys.argv else ROOT + '/Source/Amp.cpp'
    shutil.rmtree(WORK, ignore_errors=True); os.makedirs(WORK + '/run'); os.makedirs(WORK + '/data')
    made = WORK + '/run/made'; amp_models.write_all(made); amp_models.write_pedals(made + '/pedals')
    program, problem, warnings = build(amp_source)
    check('the program is built from %s and Tests/amp_hold.cpp as the test build compiles them' % os.path.relpath(amp_source, ROOT), program is not None, problem)
    if program is None: return
    mine = [l for l in warnings.splitlines() if 'warning:' in l and ('/Source/Amp.cpp' in l or '/Source/Amp.h' in l or 'amp_hold.cpp' in l)]
    check('Amp.cpp, Amp.h and amp_hold.cpp compile with no warning', not mine, '\n'.join(mine[:8]))

    say('\n== Two threads: one inside processBlock, one changing the board %s times' % changes)
    env = dict(os.environ); env['LIVEROOM_DATA_DIR'] = WORK + '/data'   # (its own folder; nothing of the band's is read)
    done = subprocess.run([program, made, changes], capture_output=True, text=True, timeout=3600, env=env)
    line = next((l for l in done.stdout.splitlines() if l.startswith('HOLD changes')), '')
    say('        ' + (line or done.stdout[-400:] + done.stderr[-400:]))
    words = line.split(); got = {words[i]: words[i + 1] for i in range(1, len(words) - 1, 2)} if line else {}
    check('it ran to its end: %s changes counted, every board settled, every sample a number, no bad block' % changes,
          done.returncode == 0 and got.get('changes') == changes and got.get('unsettled') == '0' and got.get('notNumbers') == '0' and got.get('badBlocks') == '0', (done.returncode, line))
    if not got: return
    check('before each change the playing board was 12 dB up (a pedal at Level 10)', float(got['steady']) > 3.9 * float(got['atRest']) > 0, 'at rest %s, at Level 10 %s' % (got['atRest'], got['steady']))
    check('in no change did the playing board\'s level fall before the dip began (never under 0.9 of steady)', got['leaked'] == '0' and float(got['lowest']) >= 0.9,
          'it fell in %s of %s; the lowest level before a dip, against steady: %s' % (got['leaked'], got['changes'], got['lowest']))
    say('        (%s blocks played; %s dips, %s boards taken, %s handed back unplayed; %s changes not counted because the board was not yet at +12 dB)'
        % (got['blocks'], got['dips'], got['boards'], got['passedBy'], got['notSteady']))

main()
say('\n%s' % ('ALL PASS' if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)
