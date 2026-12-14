# D8 (docs/nam-plan.md 5e section 14 "For the room" and section 16's addition): the first time the Doubler's detector
# meets a real guitar. A guided script for the owner, who works the keyboard (Enter, y, n) while the guitarist plays.
#
# One test copy on the band's interface, NOT muted, with one made-up player: a guitar on the interface's input 1
# (--input), through the built-in amp played as plainly as it can: a made-up amp sound of ONE TAP (what goes in comes out), Cab off,
# so the guitar is on the left, its second take on the right, and nothing else is in the way (--sound FILE: an amp sound
# of your own, once more). The buffer is 128 samples, the band's (--block 64 if the band has set 64), the Doubler on, heard on a pair of outputs (--outputs, default 1-2).
# For each step it reads doublerAttacks, doublerTurns and doublerDistanceMs from the test copy's /amps before and after,
# and prints the count beside the count that is expected.
#
# NOTHING IS RECORDED TO DISK BUT COUNTS AND YOUR NOTES (a log in the work folder). No audio is saved; the copy does not
# record a take. (The owner's rule: no band takes.)
#
#   python3 Tests/umc_guitar_doubler.py                       # the band's interface, input 1, outputs 1-2
#   python3 Tests/umc_guitar_doubler.py --input 2 --outputs 3-4 --block 64
#   python3 Tests/umc_guitar_doubler.py --dry-run             # the flow on the Mac's own output, muted, no input, no prompts
#
# Turn the monitor volume down before starting: the copy is not muted, and a made-up amp sound can be loud.
# Stop with Ctrl-C (it stops its own copy, by process id). It refuses to start while the installed Live Room or another
# test copy is running.
import argparse, os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models, umc_common as u

ap = argparse.ArgumentParser()
ap.add_argument('--input', type=int, default=1); ap.add_argument('--outputs', default='1-2')
ap.add_argument('--block', type=int, default=128); ap.add_argument('--rate', type=int, default=48000)
ap.add_argument('--device', default='umc'); ap.add_argument('--spread', type=float, default=6.0)
ap.add_argument('--sound', default='', help='an amp sound file of your own to hear it through, in place of the plain one-tap sound')
ap.add_argument('--dry-run', action='store_true')
args = ap.parse_args()
if args.dry_run: args.device, args.block = 'builtin', 512
MADE = lr.WORK + '/umc-guitar-made'
LOG = lr.WORK + '/umc-guitar-doubler-%s.log' % time.strftime('%Y%m%d-%H%M%S')
logfile = open(LOG, 'w')
def say(text=''): print(text); sys.stdout.flush(); logfile.write(text + '\n'); logfile.flush()
def ask(prompt):
    """a line from the keyboard (logged); in a dry run nothing is asked"""
    if args.dry_run: return ''
    logfile.write('> ' + prompt + '\n')
    try: text = input(prompt)
    except EOFError: text = 'q'
    logfile.write('< ' + text + '\n'); logfile.flush(); return text.strip()

# (key, title, what to play, expected attacks (low, high), what a miss means). The held chord and the bend are read ONE HOLD
# AT A TIME, exactly 1 each (docs/nam-plan.md 5e section 18): strings still, Enter, one strike, ten seconds with no hand on
# the strings, Enter, and only then the strings are stopped.
def hold(what, n): return [('held' if 'chord' in what else 'bend', '%s, hold %d of %d' % (what, i + 1, n), None, (1, 1), 'extra') for i in range(n)]
HOLD_TEXT = {'chord': 'Strings STILL (stop them now). Enter, then strike ONE chord and let it ring for ten seconds with NO hand on the strings. Enter. Only then stop the strings.',
             'bend': 'Strings STILL (stop them now). Enter, then strike ONE note, bend it up and hold it with vibrato for ten seconds, hands off the other strings. Enter. Only then stop the strings.'}
STEPS = [
    ('soft',   'Soft single notes',  'Twenty single notes, struck SOFTLY, one string at a time, left to ring into each other (do not damp the last one).', (17, 23), 'lost'),
    ('hard',   'Hard single notes',  'Twenty single notes, struck HARD, left to ring into each other.', (17, 23), 'lost'),
    ('strum1', 'Slow strums',        'Twenty strums of open chords, SLOW (about one a second), with no stop between: let each ring into the next.', (17, 23), 'lost'),
    ('strum2', 'Fast strums',        'Twenty strums of open chords, FAST (about three a second), no stop between.', (17, 23), 'lost'),
    ('muted',  'A muted riff',       'A palm-muted riff of sixteen notes at an EASY pace, under about ten notes a second (the detector waits 80 ms after each distance, by design: faster loses notes to that).', (14, 18), 'lost'),
] + hold('Held chord', 5) + hold('Bend', 3) + [
    ('hiss',   'Noisy pedal: hiss only', 'Turn the noisiest thing you own that goes before the interface (a drive or a compressor pedal) up, put it before the interface, and play NOTHING for ten seconds. Do not touch the strings.', (0, 0), 'extra'),
    ('noisy',  'Noisy pedal: a soft muted riff', 'With that pedal still on and turned up: a muted riff of sixteen notes at an easy pace (under about ten a second), played SOFTLY.', (14, 18), 'lost'),
]

def read(G):
    a = u.amps(G); return a['doublerAttacks'], a['doublerTurns'], a['doublerDistanceMs']

def main():
    u.refuse_unless_free(args.device != 'builtin')
    dev = u.find_device('umc' if args.device == 'umc' else 'builtin', None if args.device in ('umc', 'builtin') else args.device)
    if dev is None:
        sys.exit('Refused: no audio device found for "%s" (devices: %s). Plug the interface in, or name the device with --device.' % (args.device, ', '.join(d[0] for d in u.devices())))
    dev = dev + (args.device == 'builtin',)
    first, _, last = args.outputs.partition('-')
    pair = (int(first) - 1) // 2
    say('D8: one guitar on "%s" input %d, outputs %s, %d samples, the Doubler on at %.0f ms. %s%s' % (dev[0], args.input, args.outputs, args.block, args.spread, u.power_note(), '  DRY RUN (muted, no input)' if args.dry_run else ''))
    say('log (counts and notes only; no audio is saved): ' + LOG)
    made = amp_models.write_all(MADE)
    u.prepare(dev, args.rate, args.block)
    u.start_copy(muted=args.dry_run, stand_in=(args.device == 'builtin')); time.sleep(2)
    st = u.audio(); say('the device opened: %s samples at %s Hz' % (st.get('deviceBlock'), st.get('deviceRate')))
    if not st.get('deviceBlock'): sys.exit('the audio device did not open; stopped')
    G = u.add('Guitar'); u.choose(G, u.NAME); u.ready(G)
    if args.sound:
        said = u.add_file(args.sound)
    else:
        plain = amp_models.write_nam(MADE + '/one_tap.nam', amp_models.as_pedal(amp_models.one_tap(1.0), 'One tap (Tests/umc_guitar_doubler.py)', gear_type='amp'))
        said = u.add_file(plain)
    if not said['ok']: sys.exit('the amp would not take the sound file: %s %s' % (said.get('error'), said.get('detail')))
    a = u.amp_sound(G, said['id']); u.cab_sound(G, ''); u.doubler(G, True, args.spread)
    say('the amp plays "%s" with Cab off (%s)' % (said['name'], 'a plain one-tap sound' if not args.sound else 'your own file'))
    lr.studio('signal', member=G, mode='off', period=1, delay=0, wait=0.1)
    names = lr.get('/state').get('inputs') or []
    lr.cmd(a='input', id=G, ch=-1 if args.dry_run else args.input - 1, wait=0.3)
    if pair != 0 and not args.dry_run:
        lr.cmd(a='mixOutput', owner=G, code=1000 + pair, wait=0.3)
        mine = next((m for m in lr.get('/state')['members'] if any(r['id'] == G for r in m['rig'])), {})
        say('the guitarist\'s own mix plays on outputs %s (the Main mix stays on outputs 1-2): %s' % (args.outputs, (mine.get('mix') or {}).get('outputName', '(not set: check the output pair exists)')))
    a = u.ready(G)
    say('the amp: %s, Doubler %s, bad blocks %d' % (a['amp']['name'], 'on' if a['doubler'] else 'OFF', a['badBlocks']))
    if not a['doubler']: sys.exit('the Doubler did not switch on; stopped')

    say('\n---- Plug the guitar into input %d. Check you hear it (outputs %s). The count is read for every step; you do not type numbers.' % (args.input, args.outputs))
    say('---- For each step: Enter to start, play, Enter when done, then y or n (and a note after it if you like), e.g.  "n the strums were doubled late".\n')
    if not args.dry_run:
        ask('Press Enter when the guitar is plugged in, you hear it, and the monitor volume is where you want it. ')
        # a few seconds of playing to let the guitarist settle: not counted
        ask('Play freely for a few seconds so the guitarist is comfortable, then Enter. ')
    results = []
    for key, title, what, (lo, hi), kind in STEPS:
        what = what or HOLD_TEXT['chord' if key == 'held' else 'bend']
        say('== %s' % title); say('   %s' % what); say('   Expected: %s.' % ((('%d to %d attacks' % (lo, hi)) if lo != hi else 'exactly %d attack' % lo) if hi else 'no attacks at all'))
        ask('   Enter to start, then play. ')
        b = read(G)
        if args.dry_run: time.sleep(0.5)
        else: ask('   (playing...) Enter when you have finished. ')
        time.sleep(0.4); e = read(G); att, turns = e[0] - b[0], e[1] - b[1]
        verdict = 'ok' if lo <= att <= hi else ('lost' if att < lo else 'extra')
        say('   Counted: %d attacks (expected %d to %d), %d turns of the second take\'s distance, distance now %.2f ms -> %s' % (att, lo, hi, turns, e[2], verdict.upper()))
        heard = ask('   Did it sound right? (y/n, notes) ')
        results.append(dict(key=key, title=title, lo=lo, hi=hi, att=att, turns=turns, verdict=verdict, heard=heard))
        say('   noted: %s\n' % (heard or '(none)'))
    report(results, G)

def report(results, G):
    say('\n==== D8 verdict table')
    say('%-34s %8s %10s %7s  %s' % ('step', 'counted', 'expected', 'count', 'ear'))
    for r in results:
        ear = r['heard'][:1].lower() if r['heard'] else '-'
        say('%-34s %8d %10s %7s  %s' % (r['title'], r['att'], (('%d-%d' % (r['lo'], r['hi'])) if r['lo'] != r['hi'] else str(r['lo'])) if r['hi'] else '0', r['verdict'].upper(), r['heard'] or '(no answer)'))
    by = {}
    for r in results: by[r['key']] = r if r['key'] not in by or r['verdict'] != 'ok' and by[r['key']]['verdict'] == 'ok' else by[r['key']]
    lost_clean = [k for k in ('soft', 'hard', 'strum1', 'strum2', 'muted') if by[k]['verdict'] == 'lost']
    holds = [r for r in results if r['key'] in ('held', 'bend')]; extras = [r for r in holds if r['att'] >= 2]; zeros = [r for r in holds if r['att'] == 0]
    extra_held = ['%d of %d holds counted an extra' % (len(extras), len(holds))] if len(extras) >= 2 else []
    hiss = [k for k in ('hiss', 'noisy') if by[k]['verdict'] != 'ok']
    if len(extras) == 1: say('\nOne hold counted an extra distance (%s): one alone moves nothing (one fade of 3 ms); look again if the ear hears a held note move.' % extras[0]['title'])
    if zeros: say('\n%d hold(s) counted 0: a strike out of quiet that was lost (look at the input level first): %s.' % (len(zeros), ', '.join(r['title'] for r in zeros)))
    say('\n==== Which way to move the detector (docs/nam-plan.md 5e sections 14 and 16; nothing stored moves)')
    if args.dry_run: say('DRY RUN: no guitar was played; the counts above are for nothing and say nothing about the detector.'); return
    say('Nothing of the detector is moved in the room: these go to the architect, and the ear decides whether (a step the ear said yes to moves nothing by its count alone).')
    n = 0
    if lost_clean and extra_held:
        n += 1; say('%d. Both: hits lost (%s) AND extra attacks inside held notes (%s). Plain compromise: the ratio is a trade between the two (strums lost -> down towards 1.5; held notes counted -> up towards 2.0); it is now 1.7. Move it only if one of the two is the worse for the ear; otherwise leave it and tell the architect.' % (', '.join(lost_clean), ', '.join(extra_held)))
    elif lost_clean:
        n += 1; say('%d. Hits lost on a clean guitar (%s): move the ratio DOWN, from 1.7 towards 1.5 (the test\'s held chords give their first attack that is not there at 1.4). Then play a bass too: at 41.2 Hz it may flutter.' % (n, ', '.join(lost_clean)))
    elif extra_held:
        n += 1; say('%d. New distances counted inside held notes (%s): move the ratio UP, from 1.7 towards 2.0 (the test\'s softly struck strings are then found later: 24 of 49 within 2 ms in place of 37).' % (n, ', '.join(extra_held)))
    if hiss:
        n += 1; say('%d. Hits lost or distances counted in the rests under hiss (%s): move apartMs to 1/16 s (three apart at 48 kHz).' % (n, ', '.join(hiss)))
    if not n: say('Every count was where it should be: leave the detector as it is.')
    ears = [r for r in results if r['heard'][:1].lower() == 'n']
    if ears: say('The ear said no to: %s. The notes are in the log. A step that counted right and sounded wrong is not a detector question: tell the architect.' % ', '.join(r['title'] for r in ears))
    say('\nAll counts and notes are in %s. Nothing was recorded; the guitar\'s sound was not saved.' % LOG)

try: main()
except KeyboardInterrupt: say('stopped by the keyboard')
finally:
    lr.stop(); time.sleep(1)
    left = lr.running_test_copies()
    if left: say('WARNING: a test copy is left running: %s' % left)
