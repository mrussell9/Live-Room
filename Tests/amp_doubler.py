# Neural Amp Modeler's Doubler alone (docs/nam-plan.md 5e, 9.1): amp::Doubler, Source/AmpDoubler.h, in a small program
# of its own (Tests/amp_doubler.cpp) built here with clang++, as Tests/amp_transpose.py builds its own. No test copy of
# Live Room, no audio device, NO SOUND: nothing is played. The program makes its signals (sines, noise, plucked strings,
# strummed chords and a muted riff by Karplus-Strong, some of them through a made-up amp and cab so that they are as
# wide as an amp's sound is), runs them through the doubler in pieces of 64, of 32 and of every length from 1 to 64,
# and prints what it measured. This file holds what the figures must be.
#
#   - off is untouched: the second take is the played sound bit for bit, from the first piece and again 30 ms after
#     switching off, and the doubler is not active; Spread 0 is the same
#   - the tap: between 9 and 30 ms behind at every Spread and at each time the owner is to hear (12, 18, 25 ms), for
#     ten minutes; never faster than 2 % of real time
#   - pitch: on sines at 110, 330 and 988 Hz never more than 10 cents off, and none on average
#   - level: the second take as loud as the played one within 0.1 dB; how large a sample of it can be; what the cubic
#     does to the top
#   - no click: on, off and Spread thrown end to end at 200 places
#   - bad and awkward input: every sample out a number, none a denormal
#   - no heap call; the same bits however the samples are cut into pieces; clear() is a fresh start
#   - other rates: the times are times, and the tap stays inside the ring
#   - what a piece of 64 costs, on and off
#
# Two of the plan's figures are not met as written and are not checked as written; the lines say so where they are
# printed ("NOT the plan's ..."), and the checks beside them are what the method can promise.
#
# It also writes .wav files for the owner's ears into build-art/doubler-listen/ (not in git; another folder with
# --listen-to <folder>, none with --no-listen). They are made-up strings through a made-up amp, not a guitar and not
# the band's: this test reads no recording at all.
#
#   python3 Tests/amp_doubler.py [--no-listen] [--listen-to <folder>]
import json, os, re, subprocess, sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.environ.get('LIVEROOM_TEST_DIR', os.path.join(os.environ.get('TMPDIR', '/tmp'), 'liveroom-tests')) + '/amp-doubler'
LISTEN = REPO + '/build-art/doubler-listen'
CENTRE, DRIFT, NEAREST, FARTHEST = 18.0, 2.5, 9.0, 30.0          # the plan's starting values, in ms (5e section 2)
CUTS_PRINT = 'a5b78c0c6f70cc8f'      # the run of `sameBitsHoweverCut` as it came out when this was written (2026-12-12)
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def told(what, detail=''):
    print('  --    ' + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()

def build():
    out = WORK + '/doubler'
    sources = [REPO + '/Tests/amp_doubler.cpp', REPO + '/Source/AmpDoubler.h']
    done = subprocess.run(['clang++', '-std=c++20', '-mmacosx-version-min=12.0', '-O3', '-DNDEBUG', '-Wall', '-Wextra', '-Wshadow', '-Wconversion', '-Wno-sign-conversion',
                           '-I', REPO + '/Source', sources[0], '-o', out], capture_output=True, text=True)
    if done.returncode != 0: sys.exit('the program did not compile\n' + done.stderr[-3000:])
    check('the program compiles with no warning', done.stderr.strip() == '', done.stderr[-600:])
    # the header alone, as Amp.cpp will take it: nothing of JUCE, nothing but the three standard headers it names
    alone = subprocess.run(['clang++', '-std=c++20', '-mmacosx-version-min=12.0', '-fsyntax-only', '-Wall', '-Wextra', '-Wshadow', '-Wconversion', '-Wno-pragma-once-outside-header', '-x', 'c++', sources[1]], capture_output=True, text=True)
    check('Source/AmpDoubler.h compiles alone with no warning', alone.returncode == 0 and alone.stderr.strip() == '', alone.stderr[-600:])
    text = open(sources[1]).read()
    code = re.sub(r'//[^\n]*', '', re.sub(r'/\*.*?\*/', '', text, flags=re.S))        # (without its comments)
    check('it names no JUCE, asks for no memory and takes no lock', 'juce' not in code.lower() and not re.search(r'\bnew\b|malloc|std::vector|std::unique_ptr|std::string|std::function|mutex|atomic|printf', code)
          and sorted(re.findall(r'#include <(\w+)>', code)) == ['cmath', 'cstdint', 'cstring'])
    check('the played sound is taken as const', 'void process (const float* played, float* second, int n) noexcept' in text)
    return out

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
        check('pieces of %s: never switched on, the second take is the played sound bit for bit, and the doubler is not active' % r['cut'], r['neverOnSame'] == 1 and r['neverOnActive'] == 0)
        check('pieces of %s: switched on and off, the same bits before, the same bits again from 30 ms after off to the sample, not active at the end' % r['cut'],
              r['sameBeforeOn'] == 1 and r['sameFrom30msAfterOff'] == 1 and r['activeAtEnd'] == 0 and r['differsWhileOn'] == 1 and r['heap'] == 0)
    for r in of('spreadZero'):
        check('pieces of %s: on with Spread 0 is the played sound bit for bit, and not active' % r['cut'], r['same'] == 1 and r['active'] == 0)

    print('\nThe tap (how far behind the second take plays), ten minutes each')
    for r in of('tap'):
        line = 'least %.2f ms, most %.2f, average %.2f' % (r['leastMs'], r['mostMs'], r['averageMs'])
        check('%d ms behind, Spread %d: between %g and %g ms, within %g of where it stands, never held at a bound' % (r['centre'], r['spread'], NEAREST, FARTHEST, DRIFT),
              NEAREST <= r['leastMs'] and r['mostMs'] <= FARTHEST and r['leastMs'] >= r['centre'] - DRIFT - 0.001 and r['mostMs'] <= r['centre'] + DRIFT + 0.001
              and abs(r['averageMs'] - r['centre']) < 0.01 and r['mostMs'] - r['leastMs'] > 2 * DRIFT - 0.05 and r['held'] == 0, line)
    s = of('speed')[0]
    check('its speed is never more than 2 % of real time', s['worstShareOfRealTime'] <= 0.02, 'at most %.3f %% (%.2f cents), sample by sample for two minutes' % (100 * s['worstShareOfRealTime'], s['cents']))
    for r in of('bounds'):
        check('asked to stand %g ms behind: it stays between %g and %g ms' % (r['asked'], NEAREST, FARTHEST), NEAREST <= r['leastMs'] and r['mostMs'] <= FARTHEST and r['held'] == 0, '%.2f to %.2f ms' % (r['leastMs'], r['mostMs']))

    print('\nPitch (a sine in; the second take every 100 ms for a minute)')
    for r in of('pitch'):
        check('%d Hz: never more than 10 cents off' % r['hz'], r['worst'] <= 10.0 and r['windows'] == 600, 'flattest %.2f, sharpest +%.2f cents' % (r['flattest'], r['sharpest']))
        # (over one minute the tap ends up to 5 ms from where it began: 5 ms in 60 s is 0.14 cents. Over the drift's
        #  whole turn, 100 s, it is back where it began)
        check('%d Hz: none on average' % r['hz'], abs(r['overAMinute']) <= 0.15 and abs(r['overTheDriftsTurn']) <= 0.005,
              '%+.2f cents over a minute, %+.4f over the drift\'s whole turn (100 s); level %+.3f dB' % (r['overAMinute'], r['overTheDriftsTurn'], r['levelDb']))

    print('\nLevel (ten seconds each; the second take against the played sound)')
    wide_as_an_amp = ('strummed chords through the made-up amp', 'noise through the made-up cab')
    for r in of('level'):
        over = r['largest'] / r['largestIn']
        if r['spread'] == 10.0:
            if r['what'] in wide_as_an_amp or r['what'] == 'plucked strings':
                check('%s: the second take is as loud as the played one within 0.1 dB' % r['what'], abs(r['secondDb']) <= 0.1, '%+.3f dB' % r['secondDb'])
            else:
                check('%s: the second take is no louder, and within 1 dB' % r['what'], -1.0 <= r['secondDb'] <= 0.02, '%+.3f dB (the cubic dulls the very top: see below)' % r['secondDb'])
        else:
            # (the law is linear, 5e section 6: between the ends the right side carries both takes and is up to 3 dB quieter)
            check('%s, Spread %g: the right side is no louder than the played sound, and no more than 3.2 dB quieter' % (r['what'], r['spread']), -3.2 <= r['secondDb'] <= 0.02, '%+.2f dB' % r['secondDb'])
        if r['what'] in wide_as_an_amp:
            check('%s, Spread %g: no sample of the right beyond 1.05 times the input\'s largest' % (r['what'], r['spread']), over <= 1.05, '%.3f times' % over)
        else:
            # NOT the plan's 1.05. A 4-point cubic between samples can overshoot sound that reaches the top of the band
            # (its four weights add up to 1, but their sizes add up to as much as 1.25): bare plucked strings, white
            # noise, a square. Sound through a cab does not reach there.
            check('%s, Spread %g: no sample of the right beyond 1.25 times the input\'s largest (NOT the plan\'s 1.05: the cubic overshoots sound this bright)' % (r['what'], r['spread']), over <= 1.25, '%.3f times' % over)
    print('  The top of the second take (a sine at each pitch, 20 s):')
    for r in of('top'):
        limit = { 1000: 0.01, 2000: 0.01, 4000: 0.02, 6000: 0.06, 8000: 0.15, 10000: 0.35, 15000: 1.3 }[r['hz']]
        check('%5d Hz: no more than %.2f dB down, never above the played sound' % (r['hz'], limit), -limit <= r['levelDb'] <= 0.001 and r['largest'] <= 0.5001,
              '%+.3f dB; in 5 ms pieces from %+.2f to %+.2f as the tap moves' % (r['levelDb'], r['leastDb'], r['mostDb']))

    print('\nNo click (on, off and Spread thrown end to end at 200 places)')
    for r in of('click'):
        check('%s, pieces of %s: the largest step is never more than 1.1 times the steady sound\'s' % (r['what'], r['cut']), r['ratio'] <= 1.1 and r['changes'] == 200 and r['heap'] == 0, '%.3f times (%d changes)' % (r['ratio'], r['changes']))

    print('\nBad and awkward input (ten seconds each, pieces of 1 to 64)')
    for r in of('numbers'):
        how = 'switched and turned throughout' if r['switched'] else 'on'
        extra = ''
        if r['notNumbersIn']: extra = '%d infinities and not-a-numbers went in' % r['notNumbersIn'] + ('; %d of them while it was off, where the second take is the played sound as it is' % r['copiedWhileOff'] if r['copiedWhileOff'] else '')
        if r['denormalsIn']: extra = '%d denormals went in' % r['denormalsIn']
        check('%s, %s: every sample the doubler makes is a number, none a denormal, none beyond 1.25 times the input\'s largest' % (r['what'], how),
              r['notFinite'] == 0 and r['denormal'] == 0 and r['held'] == 0 and r['heap'] == 0 and r['largest'] <= 1.25 * r['largestIn'] + 1e-30, extra)

    print('\nThe same bits however the samples are cut')
    c = of('cuts')[0]
    check('pieces of 64, of 32, of 1 to 64 and of 1, through %d changes of the switch and Spread: one print' % c['changes'], len({ c['print64'], c['print32'], c['print1to64'], c['print1'] }) == 1 and c['heap'] == 0, c['print64'])
    check('the print is the one this test was written with', c['print64'] == CUTS_PRINT, '%s (was %s)' % (c['print64'], CUTS_PRINT))
    check('the same on a second run: a fixed start', of('again')[0]['same'] == 1)
    check('clear() in the middle: the switch stays on, and what follows is what a new doubler gives', of('clear')[0]['activeAfter'] == 1 and of('clear')[0]['sameAsFresh'] == 1)

    print('\nOther rates')
    for r in of('rate'):
        inside = NEAREST <= r['leastMs'] and r['mostMs'] <= FARTHEST and r['mostSamples'] < r['ring'] - 4 and r['held'] == 0 and r['notFinite'] == 0 and abs(r['levelDb']) < 0.01
        if r['rate'] <= 192000:
            check('%d Hz, %d ms behind: the times are the same times, inside the ring' % (r['rate'], r['centre']), inside and abs(r['mostMs'] - (r['centre'] + DRIFT)) < 0.02,
                  '%.2f to %.2f ms; at most %.0f samples back of %d' % (r['leastMs'], r['mostMs'], r['mostSamples'], r['ring']))
        else:
            check('%d Hz, %d ms behind: the times are held at what the ring allows, between %g and %g ms' % (r['rate'], r['centre'], NEAREST, FARTHEST), inside,
                  '%.2f to %.2f ms; at most %.0f samples back of %d' % (r['leastMs'], r['mostMs'], r['mostSamples'], r['ring']))
    for r in of('ramp'):
        check('%d Hz: on is fully there after 30 ms' % r['rate'], abs(r['ms'] - 30.0) <= 0.05, '%.3f ms' % r['ms'])

    print('\nWhat it costs (a piece of 64; the average is the quickest of 25 runs of ten seconds, the worst is the slowest piece when each piece is given its quickest of seven)')
    for r in of('cost'):
        if r['on']:
            check('on: under 1 microsecond on average and at worst', r['averageMicros'] < 1.0 and r['worstMicros'] < 1.0, 'average %.3f, worst %.3f microseconds (the clock\'s tick is %.3f)' % (r['averageMicros'], r['worstMicros'], r['tickMicros']))
        else:
            check('off: no more than the copy into the ring (0.015 microseconds)', r['averageMicros'] <= 0.015 and r['worstMicros'] <= 0.1,
                  'average %.4f microseconds; a plain copy into a ring and across here: %.4f; the worst piece %.3f (the clock cannot tell less than %.3f)' % (r['averageMicros'], r['plainCopyMicros'], r['worstMicros'], r['tickMicros']))
        if r['on']: told('the object', '%d bytes, all of it inside the object at every rate' % r['bytes'])

    print('\nThe heap')
    h = of('heap')[0]
    check('no heap call in any run on the thread that processes', h['heapCalls'] == 0 and h['aNewAndDeleteCounts'] > 0, '%d runs, %.0f minutes of sound; (a new and a delete on that thread are counted: %d)' % (h['runs'], h['samples'] / 48000 / 60, h['aNewAndDeleteCounts']))

    if listen_to is not None:
        print('\nFor the owner\'s ears (nothing is played): %s' % listen_to)
        os.makedirs(listen_to, exist_ok=True)
        made = subprocess.run([program, 'listen', listen_to], capture_output=True, text=True)
        files = [json.loads(l) for l in made.stdout.splitlines() if l.startswith('{')]
        check('the files were written', made.returncode == 0 and len(files) == 36 and not any('error' in f for f in files) and all(os.path.getsize(f['file']) > 100000 for f in files if 'file' in f), '%d files' % len(files))
        check('none of them reaches full scale', all(f.get('largest', 9) < 0.99 for f in files), 'the largest sample in any: %.2f' % max(f.get('largest', 9) for f in files))
        for f in files:
            if 'file' in f: told(os.path.basename(f['file']), '%.1f s, left %.1f dB, right %.1f dB' % (f['seconds'], f['leftDb'], f['rightDb']))

    print('\n' + ('ALL PASS' if not fails else 'FAILED: %d' % len(fails)))
    sys.exit(1 if fails else 0)

if __name__ == '__main__':
    main()
