# Neural Amp Modeler's Doubler alone (docs/nam-plan.md 5e, 9.1): amp::Doubler, Source/AmpDoubler.h, in a small program
# of its own (Tests/amp_doubler.cpp) built here with clang++, as Tests/amp_transpose.py builds its own. No test copy of
# Live Room, no audio device, NO SOUND: nothing is played. The program makes its signals (sines, noise, plucked strings,
# strummed chords and a muted riff by Karplus-Strong), runs them through the doubler in pieces of 64, of 32 and of
# every length from 1 to 64, and prints what it measured. This file holds what the figures must be.
#
# The doubler takes two sounds: `played`, the amp's finished sound, which it copies a little behind, and `heard`, the
# player's sound before anything has driven it, in which it looks for struck notes. Here `played` is the made-up
# playing through a made-up amp and `heard` the same playing bare.
#
#   - off is untouched: the second take is the played sound bit for bit, from the first piece and again 30 ms after
#     switching off, the doubler is not active and `heard` is not read
#   - the copy is the played take: between changes of distance every sample is the played take's own, a whole number
#     of samples earlier, bit for bit; so no louder, no duller and exactly in tune
#   - the distance: at Spread 5, 6, 11.5 and 20 ms for ten minutes of playing, each draw between Spread and Spread
#     plus 10 ms and spread over all of that; never nearer than 5 ms or further than 30, whatever is asked
#   - the attacks: every hit of the muted riff, the strums and the plucks, found within 2 ms; nothing found in steady
#     tones, held chords and steady noise; never two within the wait of 80 ms
#   - harder made-up playing (5e section 14, step D1d), TOLD and not checked, so that the detector's constants stay
#     free to move when a real guitar has been played through it: a second kind of made-up string that keeps its top
#     (a muted riff, strums 12 and 3 ms a string, single notes over ringing ones, held chords), bare and through a
#     made-up pickup, as it comes and at a tenth, with hiss at 0.0003 and 0.001 under it; the level at which soft
#     playing is lost; noise in narrow bands. CHECKED: a low note with one sharp edge in each turn of its wave, from
#     41.2 Hz up, takes no more than one new distance after its first
#   - no attack is split: the fade to the new distance has ended before the attack's own copy comes out
#   - no click: through every change of distance, with on, off and Spread thrown end to end at 200 places; what a
#     change adds above 6 and 10 kHz
#   - Spread turned with nothing struck: a new distance within the wait, by one fade
#   - bad and awkward input in `played` and in `heard`: every sample out a number, none a denormal
#   - no heap call; the same bits however the samples are cut into pieces; clear() is a fresh start
#   - other rates: the times are times, whole samples at each, and the distance stays inside the ring
#   - what a piece of 64 costs, on and off, as so many times a plain copy of the piece into a ring timed in the same
#     run (a figure in microseconds is twice as high on a Mac in Low Power Mode; so many times the copy is not)
#
# Where a figure of the plan cannot hold as it is written the line says so ("NOT the plan's ...") and the check beside
# it is what the method can promise. Lines that begin with -- are told, not checked.
#
# It also writes .wav files for the owner's ears (5e step D2b) into build-art/doubler-listen-2/ (not in git; another
# folder with --listen-to <folder>, none with --no-listen): ours at Spread 5, 6, 11.5 and 20 ms, each with the right
# side as loud as the left and 1.3 dB louder. `python3 Tests/ndsp_doubler.py "<plugin>" listen` then puts Neural
# DSP's beside them. They are made-up strings through a made-up amp, not a guitar and not the band's: this test reads
# no recording at all.
#
#   python3 Tests/amp_doubler.py [--no-listen] [--listen-to <folder>]
import json, math, os, re, subprocess, sys, tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WIN = sys.platform == 'win32'   # (Windows: docs/windows-port-plan.md 6.2, step W3; every Windows form below is behind this, the Mac's lines are as they were)
if WIN:
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import win_tools
    WORK = os.environ.get('LIVEROOM_TEST_DIR', os.path.join(tempfile.gettempdir(), 'liveroom-tests')) + '/amp-doubler'
else:
    WORK = os.environ.get('LIVEROOM_TEST_DIR', os.path.join(os.environ.get('TMPDIR', '/tmp'), 'liveroom-tests')) + '/amp-doubler'
LISTEN = REPO + '/build-art/doubler-listen-2'
NEAREST, FARTHEST, DRAWN, FADE, FIND, WAIT = 5.0, 30.0, 10.0, 3.0, 2.0, 80.0          # the plan's figures, in ms (5e section 2)
CUTS_PRINT = '24540edfe21e2dbc'      # the run of `sameBitsHoweverCut` as it came out when the detector last changed (2026-12-13, step D1d:
                                     # the difference taken twice, two samples apart; bec11cd9ecad050e with the first detector, 2026-12-12)
# (Windows, docs/windows-port-plan.md 2.5.1: the program is built for a processor with AVX2, as the whole app is there, and the print is then
#  the Mac's own, the line above: seen four times, clang 19.1.5, a Ryzen 5 3600X, 2026-12-15. With AVX2 the compiler makes a multiply and
#  an add one instruction, rounded once, as the Mac's always has. Built plain, as it was for a few hours of step W3, the same run gave
#  61ef22e3beacb446: that build is no longer made, and its print is held against nothing.)
# WINDOWS (step W5, 2026-12-16; the owner's Ryzen 5 3600X, clang 19.1.5, /arch:AVX2): the off path costs 15 to 20 ns a piece, and what it
# is held against, a plain copy of 64 floats, was timed at 6.7, 17.5, 12.3 and 18.8 ns in four full runs (the quickest of 25 runs of
# ten seconds each: the tiny reference is what moves, by 2.8 times from run to run, not the off path, whose averages were 15.3, 18.8,
# 19.2 and 20.0 ns). So "twice the plain copy" failed in the one run where the copy came out fastest (2.28 times; in the others
# 1.07, 1.56 and 1.06; the same 2.28 also in step W3's run) and for no reason in the amp. Windows' bar is also met by an average
# under 30 ns, 1.5 times the widest seen (0.02 microseconds, 1.5e-5 of the block's 1333): the off path is not to cost more than
# a few copies of a piece. The Mac's bar is as it was.
OFF_ABSOLUTE = 0.03
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def told(what, detail=''):
    print('  --    ' + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()

def build():
    out = WORK + '/doubler'
    sources = [REPO + '/Tests/amp_doubler.cpp', REPO + '/Source/AmpDoubler.h']
    if WIN:
        # (the same compiler and the Mac's own options, through clang++.exe; Microsoft's runtime linked in, and its
        #  word about fopen, which is no warning of ours, switched off)
        out += '.exe'
        clang = [win_tools.clangxx(), '-std=c++20', '-D_CRT_SECURE_NO_WARNINGS', '-fms-runtime-lib=static'] + win_tools.APP_ARCH_CLANGXX   # (for AVX2, as the app is: the plan's 2.5.1)
    else:
        clang = ['clang++', '-std=c++20', '-mmacosx-version-min=12.0']
    done = subprocess.run(clang + ['-O3', '-DNDEBUG', '-Wall', '-Wextra', '-Wshadow', '-Wconversion', '-Wno-sign-conversion',
                           '-I', REPO + '/Source', sources[0], '-o', out], capture_output=True, text=True)
    if done.returncode != 0: sys.exit('the program did not compile\n' + done.stderr[-3000:])
    check('the program compiles with no warning', done.stderr.strip() == '', done.stderr[-600:])
    # the header alone, as Amp.cpp will take it: nothing of JUCE, nothing but the three standard headers it names
    alone = subprocess.run(clang + ['-fsyntax-only', '-Wall', '-Wextra', '-Wshadow', '-Wconversion', '-Wno-pragma-once-outside-header', '-x', 'c++', sources[1]], capture_output=True, text=True)
    check('Source/AmpDoubler.h compiles alone with no warning', alone.returncode == 0 and alone.stderr.strip() == '', alone.stderr[-600:])
    text = open(sources[1]).read()
    code = re.sub(r'//[^\n]*', '', re.sub(r'/\*.*?\*/', '', text, flags=re.S))        # (without its comments)
    check('it names no JUCE, asks for no memory and takes no lock', 'juce' not in code.lower() and not re.search(r'\bnew\b|malloc|std::vector|std::unique_ptr|std::string|std::function|mutex|atomic|printf', code)
          and sorted(re.findall(r'#include <(\w+)>', code)) == ['cmath', 'cstdint', 'cstring'])
    check('the played sound and the sound it listens to are taken as const', 'void process (const float* played, const float* heard, float* second, int n) noexcept' in text)
    check('its only loops are over the samples of the piece (no search)', not re.search(r'\bwhile\b(?!\s*\(i < n\))', code) and len(re.findall(r'\bfor\b', code)) == 2, 'loops: %d for, %d while' % (len(re.findall(r'\bfor\b', code)), len(re.findall(r'\bwhile\b', code))))
    return out

def fastest_a_fade_can_move(hz):
    """A fade of 3 ms between two taps of a sine, as many times the sine's own largest step: the two taps can stand
    anywhere against each other, and the fade's own slope (1/144 a sample at 48 kHz) is added to theirs."""
    w, s = 2 * math.pi * hz / 48000.0, 1.0 / (FADE * 48.0)
    return max(math.hypot(w + s * math.sin(p), s * (1 - math.cos(p))) for p in [k * math.pi / 1800 for k in range(3600)]) / w

def harder(of):
    """5e section 14, step D1d: told, but for the low notes with a sharp edge"""
    print('\n  Harder made-up playing, told and not checked (a second kind of made-up string, which begins with no burst of noise and keeps its top;'
          '\n  dull, middling, bright; "+n": taken where nothing was struck)')
    rows = of('second')
    whats = list(dict.fromkeys(r['what'] for r in rows))
    for pickup in (0, 1):
        for level, hiss in dict.fromkeys((r['level'], r['hiss']) for r in rows):
            parts = []
            for what in whats:
                these = [r for r in rows if r['pickup'] == pickup and r['level'] == level and r['hiss'] == hiss and r['what'] == what]
                extra = sum(r['extra'] for r in these)
                if what.startswith('seven chords'):
                    parts.append('%s: %s taken after each chord\'s own first' % (what, ', '.join(str(r['extra']) for r in these)))
                else:
                    parts.append('%s: %s of %d%s' % (what, ', '.join(str(r['found']) for r in these), these[0]['hits'], ' (+%d)' % extra if extra else ''))
            largest = max(r['largest'] for r in rows if r['pickup'] == pickup and r['level'] == level and r['hiss'] == hiss)
            told('%s, %s, %s (the largest sample %.3f)' % ('through a made-up pickup' if pickup else 'bare', 'as it comes' if level == 1 else 'at a tenth of the level',
                                                           'hiss at %g under it' % hiss if hiss else 'no hiss', largest), '; '.join(parts))
    for what in dict.fromkeys(r['what'] for r in of('lost')):
        these = [r for r in of('lost') if r['what'] == what]
        told('how quiet, %s' % what, '; '.join('%d of %d with the largest sample %.4f (%.0f dB under full scale)' % (r['found'], r['hits'], r['largest'], -20 * math.log10(max(1e-12, r['largest']))) for r in these))
    for what in dict.fromkeys(r['what'] for r in of('edge')):
        low = [r for r in of('edge') if r['what'] == what and r['hz'] < 41.0]; rest = [r for r in of('edge') if r['what'] == what and r['hz'] >= 41.0]
        check('%s, a low note of 41.2 Hz and up (20 s each): no more than one new distance after its first' % what, len(rest) == 7 and all(r['after'] <= 1 for r in rest),
              ', '.join('%g Hz: %d' % (r['hz'], r['after']) for r in rest))
        told('%s lower than any guitar goes (a five-string bass\'s lowest string is 30.9 Hz)' % what, ', '.join('%g Hz: %d in 20 s' % (r['hz'], r['after']) for r in low))
    d = of('dead')[0]
    told('a chord held 8 s whose six strings then end dead, each in one sample (no hand does that; a gate or a dropout before the amp could)',
         '%d taken where the strings end, after the chord\'s own first: an end that sharp is a step, and a step is what a struck note begins with' % d['atTheEnds'])
    told('noise in a narrow band, new distances after the first in 10 s', '; '.join('%g Hz wide round %g Hz: %d' % (r['width'], r['centre'], r['after']) for r in of('band')))

def main():
    args = sys.argv[1:]
    listen_to = None if '--no-listen' in args else (args[args.index('--listen-to') + 1] if '--listen-to' in args else LISTEN)
    os.makedirs(WORK, exist_ok=True)
    print('The Doubler alone (docs/nam-plan.md 5e 9.1). Nothing is played.')
    program = build()
    done = subprocess.run([program, 'measure'], capture_output=True, text=True)
    rows = [json.loads(l) for l in done.stdout.splitlines() if l.startswith('{')]
    check('the measurements ran to their end', done.returncode == 0 and rows and rows[-1]['test'] == 'done', done.stderr[-400:])
    of = lambda kind: [r for r in rows if r['test'] == kind]

    print('\nOff is untouched')
    check('a new doubler, prepared and told nothing, is off: the same bits, not active', of('new')[0]['same'] == 1 and of('new')[0]['active'] == 0)
    for r in of('off'):
        check('pieces of %s: never switched on, the second take is the played sound bit for bit, the doubler is not active, and what it is given to listen to (not-a-numbers, infinities, 3e38) changes nothing' % r['cut'],
              r['neverOnSame'] == 1 and r['neverOnActive'] == 0 and r['neverOnAttacks'] == 0)
        check('pieces of %s: switched on and off, the same bits before, the same bits again from 30 ms after off to the sample, not active at the end' % r['cut'],
              r['sameBeforeOn'] == 1 and r['sameFrom30msAfterOff'] == 1 and r['activeAtEnd'] == 0 and r['differsWhileOn'] == 1 and r['heap'] == 0)

    print('\nThe copy is the played take (ten seconds of each sound while the made-up riff is what it listens to; every sample where one tap plays alone)')
    kinds = []
    for r in of('copy'):
        if r['what'] not in kinds: kinds.append(r['what'])
    for what in kinds:
        these = [r for r in of('copy') if r['what'] == what]
        check('%s, at Spread 5, 6, 11.5 and 20: every sample of the second take is the played take\'s own, a whole number of samples earlier, bit for bit' % what,
              len(these) == 4 and all(r['wrong'] == 0 and r['checked'] > 0.95 * r['samples'] and r['changes'] >= 60 and r['heap'] == 0 for r in these),
              '%d samples compared, %d other; %d changes of distance in each run' % (sum(r['checked'] for r in these), sum(r['wrong'] for r in these), these[0]['changes']))
        check('   so: no sample larger than the input\'s largest, and between changes the level 0.000 dB' + (' and the pitch 0.00 cents' if these[0]['sine'] else ''),
              all(r['largest'] <= r['largestIn'] and abs(r['betweenDb']) < 0.00005 and abs(r['cents']) < 0.005 for r in these),
              'largest %.6f of %.6f; %+.4f dB%s; the fades between distances counted in too: %+.3f dB' % (max(r['largest'] for r in these), these[0]['largestIn'], max(these, key=lambda r: abs(r['betweenDb']))['betweenDb'],
                 '; %+.4f cents over %.0f ms at one distance' % (max(these, key=lambda r: abs(r['cents']))['cents'], min(r['longestMs'] for r in these)) if these[0]['sine'] else '', min(r['overallDb'] for r in these)))

    print('\nThe distance (ten minutes of the made-up playing at each Spread: the riff, the chords and the plucks, 22 times over)')
    for r in of('distance'):
        shares = [100.0 * n / max(1, r['draws']) for n in r['fifths']]
        check('Spread %g ms: every distance between %g and %g ms, each draw between Spread and Spread plus %g ms' % (r['spread'], NEAREST, FARTHEST, DRAWN),
              r['draws'] >= 1000 and r['outside'] == 0 and r['leastMs'] >= max(NEAREST, r['spread']) - 0.011 and r['mostMs'] <= min(FARTHEST, r['spread'] + DRAWN) + 0.011 and r['turns'] == 0 and r['heap'] == 0,
              '%d draws in %.1f minutes, %.2f to %.2f ms' % (r['draws'], r['minutes'], r['leastMs'], r['mostMs']))
        check('   and the draws are spread over all of it: each fifth of the 10 ms gets its share (20 %) within 3', all(abs(s - 20.0) <= 3.0 for s in shares) and r['mostDrawnMs'] - r['leastDrawnMs'] > 9.9,
              ', '.join('%.1f %%' % s for s in shares))
    for r in of('bounds'):
        check('asked for a Spread of %s: taken as %g ms, and the distance stays between %g and %g ms' % (r['asked'], r['spread'], r['spread'], r['spread'] + DRAWN),
              r['outside'] == 0 and r['draws'] > 100 and NEAREST <= r['leastMs'] and r['mostMs'] <= FARTHEST and r['spread'] in (5.0, 20.0), '%.2f to %.2f ms' % (r['leastMs'], r['mostMs']))

    print('\nThe attacks (what it listens to is the bare made-up playing; a hit is found if a new distance begins within 2 ms of it)')
    gaps = []
    for r in of('attacks'):
        gaps.append(r['leastGapMs'])
        line = '%d of %d found, %d within 2 ms; on average %.2f ms after the hit, at worst %.2f; %d taken that are no hit' % (r['found'], r['hits'], r['within2ms'], r['averageMs'], r['worstMs'], r['extra'])
        how = (', ' + r['how']) if r['how'] else ''
        if 'softly' in r['how']:
            # (not the plan's: the made-up strings all begin with a full burst of noise, which flatters any detector)
            told('%s%s' % (r['what'], how), line)
        elif r['what'] == 'the strummed chords':
            check('%s%s: at least 15 of 16 found, and nothing taken that is no strum' % (r['what'], how), r['found'] >= 15 and r['extra'] == 0, line + '; ms after each strum began: ' + ' '.join('%.2f' % t for t in r['times']))
        else:
            check('%s%s: every hit found within 2 ms, and nothing taken that is no hit' % (r['what'], how), r['found'] == r['hits'] == r['within2ms'] and r['extra'] == 0 and r['worstMs'] <= FIND, line)
    for r in of('nothing'):
        if r['what'].startswith('silence') or 'far under' in r['what']:
            check('%s for %d s: nothing taken at all' % (r['what'], r['seconds']), r['first'] == -1 and r['after'] == 0, r['after'])
        else:
            allowed = 1 if r['what'] == 'steady noise' else 0
            check('%s for %d s: its beginning is an attack, and after it %s' % (r['what'], r['seconds'], 'no more than one is taken' if allowed else 'nothing is taken'), 0 <= r['first'] < 64 and r['after'] <= allowed, '%d taken after the first' % r['after'])
    for r in of('distance'): gaps.append(r['leastGapMs'])
    harder(of)
    check('never two new distances within the wait of %g ms, in any of these runs' % WAIT, min(gaps) >= WAIT, 'the nearest two: %.2f ms apart' % min(gaps))

    print('\nNo attack is split (Spread 5: the nearest the copy can stand)')
    for r in of('split'):
        line = '%d attacks; the fade had ended at least %.2f ms before the attack\'s copy came out; the nearest distance drawn %.2f ms' % (r['attacks'], r['leastMarginMs'], r['nearestMs'])
        if r['what'] == 'the strummed chords':
            # (a strum that begins on a quiet string may be found at a later string: its first string is then heard at the old distance. 5e section 2, accepted)
            told('%s: %d of %d strums split, %d found later than 2 ms' % (r['what'], r['split'], r['attacks'], r['foundLaterThan2ms']), line)
        else:
            check('%s: for every attack the fade (%.0f ms) has ended before that attack\'s own copy comes out at the nearer of the two distances' % (r['what'], r['fadeMs']),
                  r['split'] == 0 and r['attacks'] == r['hits'] and r['leastMarginMs'] >= 0 and r['foundLaterThan2ms'] == 0, line)

    print('\nNo click: through every change of distance the playing makes')
    for r in of('changes'):
        check('%s, Spread %g: the largest step is never more than 1.1 times the played sound\'s' % (r['what'], r['spread']), r['ratio'] <= 1.1 and r['changes'] >= 5 and r['heap'] == 0, '%.3f times, %d changes' % (r['ratio'], r['changes']))
    print('  What a change adds at the top: the 3 ms of the fade against the 3 ms before it, beside the same two stretches had the old distance played on')
    for band in ('top6', 'top10'):
        hz = band[3:]
        for what in dict.fromkeys(r['what'] for r in of('changes')):
            these = [r[band] for r in of('changes') if r['what'] == what]
            counted = [t for t in these if t['count']]
            quiet = sum(t['quiet'] for t in these)
            if counted:
                check('%s, above %s kHz: a change is no more than 3 dB over what the sound does by itself, on average and at worst' % (what, hz),
                      all(t['change'] <= t['none'] + 3.0 and t['changeWorst'] <= t['noneWorst'] + 3.0 for t in counted),
                      'at Spread 5, 6, 11.5, 20: ' + '; '.join('%+.1f (worst %+.1f) against %+.1f (%+.1f)' % (t['change'], t['changeWorst'], t['none'], t['noneWorst']) if t['count'] else 'none to compare' for t in these)
                      + ('; %d changes fell where there is next to nothing up there (60 dB or more under the sound\'s loudest), not compared' % quiet if quiet else ''))
            else:
                told('%s, above %s kHz: nothing to compare with' % (what, hz), 'at all %d changes the top is 60 dB or more under the sound\'s loudest there (%.0f dB at the nearest)' % (quiet, max(t['quietWorstUnderTheLoudest'] for t in these)))

    print('\nNo click: on, off and Spread thrown end to end, at places chosen by a fixed seed')
    for r in of('click'):
        if r['hz'] > 0:
            # NOT the plan's 1.1 on a bare low tone. A 3 ms fade between two taps of a tone that stand half a turn apart
            # moves faster than the tone itself moves, whatever the fade's shape: by arithmetic up to the figure given.
            # It is not a click: what it leaves above 6 kHz is told beside it. Playing has no such bare low tone.
            limit = fastest_a_fade_can_move(r['hz']) + 2.0 / (30.0 * 48.0) / (2 * math.pi * r['hz'] / 48000.0)
            check('%s, pieces of %s: the largest step is no more than a 3 ms fade between two taps of that tone can make (%.2f times; NOT the plan\'s 1.1 below about 500 Hz)' % (r['what'], r['cut'], limit),
                  r['ratio'] <= limit and r['changes'] == 200 and r['heap'] == 0, '%.3f times; above 6 kHz the loudest 3 ms of it is %.0f dB under the tone' % (r['ratio'], -r['topDb']))
        else:
            check('%s, pieces of %s: the largest step is never more than 1.1 times the played sound\'s' % (r['what'], r['cut']), r['ratio'] <= 1.1 and r['changes'] >= 100 and r['distances'] >= 50 and r['heap'] == 0,
                  '%.3f times (%d changes of the switch and Spread, %d new distances)' % (r['ratio'], r['changes'], r['distances']))

    print('\nSpread turned with nothing struck')
    t = of('turn')[0]; e = t['events']
    check('a steady tone, Spread 6: its beginning is the one attack', len(e) == 4 and e[0]['attack'] == 1 and e[0]['at'] <= 2 and 6.0 <= e[0]['ms'] <= 16.0, e[0] if e else '')
    if len(e) == 4:
        check('Spread turned to 15: a new distance at once (the wait was over), between 15 and 25 ms, by one fade of 3 ms and no attack',
              e[1]['at'] == 96000 and e[1]['attack'] == 0 and 15.0 <= e[1]['ms'] <= 25.0 and t['fadingSamplesAfterTheFirstTurn'] == t['fadeSamples'] - 1, '%.2f ms; two taps for %d samples' % (e[1]['ms'], t['fadingSamplesAfterTheFirstTurn']))
        check('turned to 5 and, 10 ms later, to 20: the first at once, the second when the wait of 80 ms is over and not before',
              e[2]['at'] == 192000 and 5.0 <= e[2]['ms'] <= 15.0 and 0 <= e[3]['at'] - 192000 - t['waitSamples'] <= 1 and 20.0 <= e[3]['ms'] <= 30.0 and e[2]['attack'] == e[3]['attack'] == 0,
              '%.2f ms, then %.2f ms %.2f ms after the first' % (e[2]['ms'], e[3]['ms'], (e[3]['at'] - 192000) / 48.0))
    t = of('turning')[0]
    check('the knob turned from one end to the other and back over four seconds under ringing strings: a new distance each %g ms and no oftener, all inside the bounds, no step larger than 1.1 times the played sound\'s' % WAIT,
          t['turns'] >= 45 and t['attacks'] == 0 and t['leastGapMs'] >= WAIT and NEAREST <= t['leastMs'] and t['mostMs'] <= FARTHEST and t['ratio'] <= 1.1 and t['heap'] == 0,
          '%d new distances, %.2f to %.2f ms, the nearest two %.2f ms apart; largest step %.3f times' % (t['turns'], t['leastMs'], t['mostMs'], t['leastGapMs'], t['ratio']))

    print('\nBad and awkward input (ten seconds each, pieces of 1 to 64; in what is played, in what is listened to, and in both)')
    for what in dict.fromkeys(r['what'] for r in of('numbers')):
        these = [r for r in of('numbers') if r['what'] == what]
        ok = len(these) == 6 and all(r['notFinite'] == 0 and r['denormal'] == 0 and r['heap'] == 0 and r['largest'] <= (r['largestIn'] if r['switched'] else r['largestTaken']) + 1e-30
                                      and (r['distances'] == 0 or (NEAREST <= r['leastMs'] and r['mostMs'] <= FARTHEST)) for r in these)
        extra = []
        if any(r['badIn'] for r in these): extra.append('%d infinities and not-a-numbers went in' % max(r['badIn'] for r in these))
        if any(r['denormalsIn'] for r in these): extra.append('%d denormals went in' % max(r['denormalsIn'] for r in these))
        if any(r['copiedWhileOff'] for r in these): extra.append('%d samples while it was off are the played sound as it is, which is the rule there' % max(r['copiedWhileOff'] for r in these))
        if any(r['largestIn'] > 1e19 for r in these): extra.append('the largest sample out while on: %.3g' % max(r['largest'] for r in these if not r['switched']))
        check('%s, on and switched and turned throughout: every sample the doubler makes is a number, none a denormal, none larger than the largest it took in' % what, ok, '; '.join(extra))

    print('\nThe same bits however the samples are cut')
    c = of('cuts')[0]
    check('28 s of the made-up playing through %d changes of the switch and Spread, in pieces of 64, of 32, of 1 to 64 and of 1: one print, and as many new distances in each' % c['changes'],
          len({ c['print64'], c['print32'], c['print1to64'], c['print1'] }) == 1 and len(set(c['distances'])) == 1 and c['distances'][0] > 50 and c['heap'] == 0, '%s; %d new distances' % (c['print64'], c['distances'][0]))
    check('the print is the one this test was written with', c['print64'] == CUTS_PRINT, '%s (was %s)' % (c['print64'], CUTS_PRINT))
    check('the same on a second run: the draw has a fixed start', of('again')[0]['same'] == 1)
    k = of('clear')[0]
    check('clear() in the middle: the switch stays on, the distance is Spread plus 5 ms again, and what follows is what a new doubler gives, draw for draw',
          k['activeAfter'] == 1 and k['sameAsFresh'] == 1 and k['sameDistancesAsFresh'] == 1 and k['distancesBefore'] > 10 and abs(k['distanceAfterClearMs'] - 16.5) < 0.011, '%.2f ms after clear, at Spread 11.5' % k['distanceAfterClearMs'])

    print('\nOther rates (muted notes eight a second, made at each rate)')
    for r in of('rate'):
        tick = r['sampleMs']
        common = r['found'] == r['hits'] and r['wrong'] == 0 and r['notFinite'] == 0 and r['mostSamples'] <= r['ring'] - 2 and abs(r['fadeMs'] - FADE) <= tick and abs(r['waitMs'] - WAIT) <= tick \
                 and abs(r['nearestMs'] - NEAREST) <= tick and r['leastMs'] >= NEAREST - tick and r['fadeMs'] + FIND <= r['nearestMs'] + tick
        line = '%.2f to %.2f ms; the fade %.3f ms, the wait %.2f; at most %d samples back of %d; every hit found, at worst %.2f ms late; %d samples compared, %d other' % (
               r['leastMs'], r['mostMs'], r['fadeMs'], r['waitMs'], r['mostSamples'], r['ring'], r['worstLateMs'], r['checked'], r['wrong'])
        if r['rate'] <= 192000:
            check('%d Hz, Spread %g: the times are the same times, whole samples, inside the ring, and the copy the same bits' % (r['rate'], r['spread']),
                  common and r['leastMs'] >= r['spread'] - tick and r['mostMs'] <= r['spread'] + DRAWN + tick and abs(r['farthestMs'] - FARTHEST) <= tick, line)
        else:
            check('%d Hz, Spread %g: the furthest distance is held at what the ring allows (%.1f ms), never nearer than %g ms' % (r['rate'], r['spread'], r['farthestMs'], NEAREST),
                  common and r['mostMs'] <= r['farthestMs'] + tick and r['farthestMs'] < FARTHEST, line)
    for r in of('ramp'):
        check('%d Hz: on is fully there after 30 ms' % r['rate'], abs(r['ms'] - 30.0) <= 0.05, '%.3f ms' % r['ms'])

    print('\nWhat it costs (a piece of 64; the average is the quickest of 25 runs of ten seconds, the worst is the slowest piece when each piece is given its quickest of seven;'
          '\n  the bars are so many times a plain copy of the piece into a ring and across, timed in the same run: a Mac in Low Power Mode doubles every figure in microseconds alike)')
    for r in of('cost'):
        copy, tick = r['plainCopyMicros'], r['tickMicros']
        if r['on']:
            check('on: no more than 150 times the plain copy on average, and at worst that and two ticks of the clock', copy > 0 and r['averageMicros'] <= 150 * copy and r['worstMicros'] <= 150 * copy + 2 * tick and r['distances'] >= 10,
                  '%.0f times on average, %.0f at worst: average %.3f, worst %.3f microseconds, the plain copy %.4f (the clock\'s tick is %.3f); %d new distances in the ten seconds'
                  % (r['averageMicros'] / copy, r['worstMicros'] / copy, r['averageMicros'], r['worstMicros'], copy, tick, r['distances']))
        else:
            check('off: no more than twice the plain copy on average%s, and no piece over three ticks of the clock or four times the copy' % (' (or, on Windows, under %.0f nanoseconds)' % (OFF_ABSOLUTE * 1000) if WIN else ''),
                  copy > 0 and (r['averageMicros'] <= 2.0 * copy or (WIN and r['averageMicros'] < OFF_ABSOLUTE)) and r['worstMicros'] <= max(3 * tick, 4 * copy) + 1e-9,
                  '%.2f times: average %.4f microseconds, the plain copy %.4f; the worst piece %.3f (the clock cannot tell less than %.3f)' % (r['averageMicros'] / copy, r['averageMicros'], copy, r['worstMicros'], tick))
        if r['on']: told('the object', '%d bytes, all of it inside the object at every rate' % r['bytes'])

    print('\nThe heap')
    h = of('heap')[0]
    check('no heap call in any run on the thread that processes', h['heapCalls'] == 0 and h['aNewAndDeleteCounts'] > 0, '%d runs, %.0f minutes of sound; (a new and a delete on that thread are counted: %d)' % (h['runs'], h['samples'] / 48000 / 60, h['aNewAndDeleteCounts']))

    if listen_to is not None:
        print('\nFor the owner\'s ears (nothing is played): %s' % listen_to)
        os.makedirs(listen_to + '/added_into_one_output', exist_ok=True)
        made = subprocess.run([program, 'listen', listen_to], capture_output=True, text=True)
        files = [json.loads(l) for l in made.stdout.splitlines() if l.startswith('{')]
        check('the files were written', made.returncode == 0 and len(files) == 54 and not any('error' in f for f in files) and all(os.path.getsize(f['file']) > 100000 for f in files if 'file' in f), '%d files' % len(files))
        check('none of them reaches full scale', all(f.get('largest', 9) < 0.99 for f in files), 'the largest sample in any: %.2f' % max(f.get('largest', 9) for f in files))
        ours = [f for f in files if '__ours__right_as_loud' in f.get('file', '') and 'added_into' not in f['file']]
        up = [f for f in files if '__ours__right_1.3dB_up' in f.get('file', '') and 'added_into' not in f['file']]
        check('in ours the right side is as loud as the left within 0.1 dB, and in the other set 1.3 dB louder', len(ours) == 12 and len(up) == 12 and all(abs(f['rightDb'] - f['leftDb']) < 0.1 for f in ours) and all(abs(f['rightDb'] - f['leftDb'] - 1.3) < 0.1 for f in up),
              'right against left: %+.2f to %+.2f dB, and %+.2f to %+.2f dB' % (min(f['rightDb'] - f['leftDb'] for f in ours), max(f['rightDb'] - f['leftDb'] for f in ours), min(f['rightDb'] - f['leftDb'] for f in up), max(f['rightDb'] - f['leftDb'] for f in up)))
        for f in files:
            if 'file' in f: told(f['file'][len(listen_to) + 1:], '%.1f s, left %.1f dB, right %.1f dB%s' % (f['seconds'], f['leftDb'], f['rightDb'], ', %d distances' % f['distances'] if f['distances'] else ''))

    print('\n' + ('ALL PASS' if not fails else 'FAILED: %d' % len(fails)))
    sys.exit(1 if fails else 0)

if __name__ == '__main__':
    main()
