# P7 (docs/nam-plan.md 5d "The band's room", and 5e step D8): six made-up amp players and a drummer with Superior Drummer 3
# (installed plugin, default state) on the band's interface at 64 samples, ten minutes. Boards filled to the band's limit
# with made-up pedal files (Tests/amp_models.py), every Doubler on, Transpose on for some players, footswitches pressed, a
# scene that changes every board every few seconds, a file added every half minute. It reports late blocks, the slowest
# block, device overruns, the count against `amp::Library::bandRoom`, and says what bandRoom the figures support.
#
# Section 18 (5e): run at --room 30 first; if it passes with the slowest block under 60 %, once more at --room 36.
# Nothing is heard: the copy is muted (the test copy's output is cleared, as in every other test). No guitar is needed:
# each player is given a made-up signal in place of the interface's input. Nothing is recorded to disk but the figures
# (a log of counts in the work folder). Nothing of the real band's is read but the plugin list.
#
#   python3 Tests/umc_six_amps.py                       # the band's interface (the UMC1820), 64 samples, ten minutes
#   python3 Tests/umc_six_amps.py --dry-run             # 20 s on the Mac's own output at 512: proves the script runs
#   python3 Tests/umc_six_amps.py --device builtin --block 64      # a stand-in: ten minutes on the Mac's own output
#   other options: --minutes N  --block N  --rate N  --room N (the band's limit tried, default 30)  --device NAME
#                  --scene-every S  --press-every S  --file-every S  --no-drummer  --label TEXT
#
# It refuses to start on the interface while the installed Live Room (or anything but a test copy) is running, and
# whenever another test copy is running. Stop it with Ctrl-C (it stops its own copy, by process id).
import argparse, json, os, random, statistics, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models, umc_common as u
from umc_common import say

ap = argparse.ArgumentParser()
ap.add_argument('--dry-run', action='store_true'); ap.add_argument('--minutes', type=float, default=10.0)
ap.add_argument('--block', type=int, default=64); ap.add_argument('--rate', type=int, default=48000)
ap.add_argument('--room', type=float, default=30.0); ap.add_argument('--device', default='umc')
ap.add_argument('--scene-every', type=float, default=4.0); ap.add_argument('--press-every', type=float, default=1.5)
ap.add_argument('--file-every', type=float, default=30.0); ap.add_argument('--no-drummer', action='store_true')
ap.add_argument('--label', default='')
args = ap.parse_args()
if args.dry_run:
    args.device, args.block, args.minutes = 'builtin', 512, 20 / 60.0
    args.scene_every, args.press_every, args.file_every = 2.0, 0.7, 8.0
SECONDS = args.minutes * 60.0
ON_INTERFACE = args.device not in ('builtin',)
MADE = lr.WORK + '/umc-six-made'
LOG = lr.WORK + '/umc-six-amps-%s.log' % time.strftime('%Y%m%d-%H%M%S')
logfile = open(LOG, 'w')
def say(text=''): print(text); sys.stdout.flush(); logfile.write(text + '\n'); logfile.flush()

fails = []
def check(what, ok, detail=''):
    say(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else ''))
    if not ok: fails.append(what)

def main():
    u.refuse_unless_free(ON_INTERFACE)
    dev = u.find_device('umc' if args.device == 'umc' else 'builtin', None if args.device in ('umc', 'builtin') else args.device)
    if dev is None:
        sys.exit('Refused: no audio device found for "%s" (devices: %s). Plug the interface in, or name the device with --device.'
                 % (args.device, ', '.join(d[0] for d in u.devices())))
    dev = dev + (args.device == 'builtin',)
    say('P7: six amps%s on "%s" at %d samples, %d Hz, %.1f minutes, band limit %.0f. Muted. %s'
        % ('' if not args.no_drummer else ' (no drummer)', dev[0], args.block, args.rate, args.minutes, args.room, u.power_note()))
    if args.label: say('label: ' + args.label)
    made = amp_models.write_all(MADE); pmade = amp_models.write_pedals(MADE + '/pedals')
    u.prepare(dev, args.rate, args.block)
    u.start_copy(muted=True, stand_in=(args.device == 'builtin')); time.sleep(2)
    st = u.audio(); block, rate = st.get('deviceBlock', 0), st.get('deviceRate', 0)
    say('the device opened: %s samples at %s Hz; "%s" has %d input and %d output channels' % (block, rate, dev[0], dev[1], dev[2]))
    if not block or not rate: sys.exit('the audio device did not open; stopped (nothing was measured)')
    if block != args.block:
        say('NOTE: asked for %d samples, the device runs %d: everything below is at %d.' % (args.block, block, block))
    block_us = 1e6 * block / rate

    # ---- the band
    G = []
    for n in range(6):
        i = u.add('Guitar'); u.choose(i, u.NAME); u.ready(i); G.append(i)
    D = None
    def drummer_hits():
        f = lr.WORK + '/umc-midilog.txt'
        if os.path.exists(f): os.remove(f)
        lr.studio('midiLog', member=D, clear=True); time.sleep(3.0); lr.studio('midiLog', member=D, file=f, wait=0.5)
        return sum(1 for l in open(f) if len(l.split()) > 3 and int(l.split()[1]) & 0xf0 == 0x90) if os.path.exists(f) else 0
    if not args.no_drummer:
        D = u.add('Drums'); r = u.choose(D, u.SD); u.settle()
        lr.cmd(a='midiInput', id=D, device='A kit that is not here (Tests/umc_six_amps.py)', wait=0.5)   # (played by nothing but the notes below)
        lr.DRUMS = D
        kits = [x['name'] for x in lr.get('/params?id=%d' % D).get('presets', [])]
        kit = next((k for k in kits if 'Dry Yamaha Rock' in k), kits[0] if kits else None)
        if kit: lr.load_kit(kit)   # (a kit of Superior Drummer's own library, as the drum checks load; nothing of the band's settings)
        say('        the drummer plays the kit "%s" (%d kits offered)' % (kit, len(kits)))
        r = u.rigs()[D]; check('Superior Drummer 3 runs for the drummer, default state (%s channels out)' % r.get('outs'), r.get('plugin') == u.SD and not r.get('error'), (r.get('plugin'), r.get('error')))
    # made-up playing in place of the interface's inputs: impulses (struck "notes" for the Doubler) and a tone
    for n, i in enumerate(G):
        lr.cmd(a='input', id=i, ch=-1, wait=0.05)
        if n % 2 == 0: lr.studio('signal', member=i, mode='impulses', level=0.3, period=int(rate * 0.25) + 997 * n, delay=0, wait=0.1)
        else:          lr.studio('signal', member=i, mode='sine', level=0.1, frequency=240.0 + 20 * n, period=1, delay=0, wait=0.1)
    lr.studio('new', name='Room check %d' % (time.time() % 100000), wait=1.0)
    hits = []
    if D is not None:
        # (eight seconds of a groove, looped by the timeline for as long as the run lasts: a long list of notes was not played)
        rng = random.Random(7)
        for k in range(28): hits.append(dict(pos=rate // 2 + k * (rate // 4), note=(36, 42, 38, 42)[k % 4], vel=rng.randint(60, 120), len=2400))
        lr.studio('loop', **{'from': 0, 'to': rate * 8, 'on': True}); lr.studio('locate', pos=0); lr.studio('notes', member=D, delay=0, notes=hits); lr.studio('play', wait=2.0)
        check('the drummer is played (note-ons reached Superior Drummer in 3 s)', (n := drummer_hits()) >= 5, n)

    def measure(label, seconds):
        lr.studio('resetCounters', wait=0.3); x0 = u.audio().get('deviceXruns', 0); time.sleep(seconds); s = u.audio()
        mean = s.get('blockMicros', 0) / max(1, s.get('blocks', 1))
        say('        %-46s a block takes %6.1f us on average (%4.1f %% of its time), slowest %6d us (%4.1f %%); %d late, %d device overruns in %d s'
            % (label, mean, 100 * mean / block_us, s.get('slowestBlockMicros', 0), 100 * s.get('slowestBlockMicros', 0) / block_us, s.get('lateBlocks', 0), s.get('deviceXruns', 0) - x0, seconds))
        return mean
    quick = 5 if args.dry_run else 15
    base = measure('six guitars and the drummer, no amp, no board', quick)

    # ---- amps, cabs, Transpose on some, the Doubler on all six
    A2 = u.add_file(made['a2'])['id']; A2B = u.add_file(made['a2b'])['id']; CAB = u.add_file(made['cab'])['id']
    for n, i in enumerate(G):
        u.amp_sound(i, A2 if n % 2 == 0 else A2B); u.cab_sound(i, CAB)
        u.doubler(i, True, (5, 6, 8, 11.5, 15, 20)[n])
    for n, st_ in enumerate((-5, -2, -1, 7, -12, 12)): u.transpose(G[n], st_)   # (all six, as 5d section 15 point 3 asks)
    alone = measure('six amps, cabs, every Doubler on, Transpose on all six', quick)

    # ---- pedals: the limit tried, boards filled to it for three scenes
    lr.cmd(a='bandRoom', limit=1000, wait=0.2)
    pedals = []
    for key in sorted(k for k in pmade if k[:3] in ('a1_', 'a2_', 'lst', 'lin', 'cha')):
        x = u.add_pedal(pmade[key], name=key)
        if x['ok']: pedals.append((x['costPercent'], x['id'], key))
    pedals.sort(reverse=True)
    check('%d made-up pedal files are saved pedals (heaviest %.2f, lightest %.2f)' % (len(pedals), pedals[0][0], pedals[-1][0]), len(pedals) >= 10, [p[2] for p in pedals])
    lr.cmd(a='bandRoom', limit=args.room, wait=0.2)
    scene_used = []
    for k in range(3):
        for i in G: u.board(i, 'boost')
        for j in range(3):
            for n, i in enumerate(G):
                cur = [e['id'] for e in u.ready(i)['board'] if not e['boost']]; misses = 0
                for t in range(len(pedals)):
                    cand = pedals[(k * 5 + n * 2 + j * 3 + t) % len(pedals)][1]
                    if cand in cur: continue
                    said, _ = u.board(i, 'boost', *(cur + [cand]))
                    if said['ok']: break
                    misses += 1
                    if misses >= 4: break
        for i in G:   # every pedal's footswitch on, so every pedal plays
            a = u.ready(i)
            for e in a['board']:
                if e['boost']: continue
                p = next((q for q in u.params(i)['params'] if q['group'] == 'Pedals / ' + e['name'] and q['name'] == 'On'), None)
                if p: lr.cmd(a='param', id=i, i=p['i'], v=1.0, wait=0.05)
        time.sleep(0.5)
        used = u.ready(G[0])['room']['used']; scene_used.append(used)
        say('        scene %d: the band counts %.2f of %.0f; boards %s' % (k, used, args.room, [len([e for e in u.ready(i)['board'] if not e['boost']]) for i in G]))
        lr.cmd(a='scene', n=-1, wait=1.0)
    lr.cmd(a='scene', n=0, wait=1.5)
    full = measure('the same at the limit (scene 0), pedals on', quick)
    count0 = u.ready(G[0])['room']['used']
    per_point = (full - base) / block_us * 100.0 / max(0.01, count0)
    say('        the six amps with their Doubler, Transpose and pedals take %.1f us a block over the guitars alone: %.2f %% of the block for each point of the count of %.2f'
        % (full - base, per_point, count0))

    # ---- the run
    say('\nthe run: %.0f s; a scene every %.1f s, a footswitch every %.1f s, a file every %.0f s' % (SECONDS, args.scene_every, args.press_every, args.file_every))
    lr.studio('resetCounters', wait=0.3); x0 = u.audio().get('deviceXruns', 0)
    t0 = time.time(); next_scene = next_press = t0; next_file = t0 + args.file_every; next_log = t0 + 60; next_check = t0 + 20
    scene = presses = scenes = adds = not_playing = 0; rng = random.Random(3); worst_used = max(scene_used)
    try:
        while time.time() - t0 < SECONDS:
            now = time.time()
            if now >= next_scene:
                scene = (scene + 1) % 3; lr.cmd(a='scene', n=scene); scenes += 1; next_scene = now + args.scene_every
            elif now >= next_press:
                i = rng.choice(G); a = u.amps(i); es = [e for e in a['board'] if e['state'] == 'playing' and not e['boost']]
                if es:
                    e = rng.choice(es); p = next((q for q in u.params(i)['params'] if q['group'] == 'Pedals / ' + e['name'] and q['name'] == 'On'), None)
                    if p: lr.cmd(a='param', id=i, i=p['i'], v=0.0 if (e.get('on') or 0) >= 0.5 else 1.0); presses += 1
                next_press = now + args.press_every
            elif now >= next_file:
                x = u.add_pedal(pmade['measured'], name='Measured')
                if x['ok']: lr.cmd(a='pedalRemove', pedal=x['id'], wait=0.2); adds += 1
                next_file = now + args.file_every
            elif now >= next_check:
                for i in G:
                    a = u.amps(i); worst_used = max(worst_used, a['room']['used']); not_playing += sum(1 for e in a['board'] if e['state'] not in ('playing', 'loading'))
                next_check = now + 20
            else: time.sleep(0.05)
            if now >= next_log:
                s = u.audio(); say('  %4.0f s: %d late, slowest %d us (%.1f %%), %d overruns' % (now - t0, s.get('lateBlocks', 0), s.get('slowestBlockMicros', 0), 100 * s.get('slowestBlockMicros', 0) / block_us, s.get('deviceXruns', 0) - x0)); next_log = now + 60
    except KeyboardInterrupt:
        say('stopped by the keyboard at %.0f s' % (time.time() - t0))
    ran = time.time() - t0; s = u.audio(); late = s.get('lateBlocks', 0); slowest = s.get('slowestBlockMicros', 0); xr = s.get('deviceXruns', 0) - x0
    mean = s.get('blockMicros', 0) / max(1, s.get('blocks', 1)); bad = sum(u.amps(i)['badBlocks'] for i in G)

    # ---- the report
    say('\n== P7 report (%s)' % u.power_note())
    say('device "%s", %d samples at %d Hz (a block lasts %.0f us), %.0f s run, %d scene changes, %d footswitch presses, %d files added and removed' % (dev[0], block, rate, block_us, ran, scenes, presses, adds))
    say('late blocks: %d' % late); say('slowest block: %d us = %.1f %% of the block (the pass mark is under 70 %%)' % (slowest, 100 * slowest / block_us))
    say('device overruns: %d' % xr); say('average block: %.1f us (%.1f %%); bad blocks in the amps: %d; pedals not playing at the checks: %d' % (mean, 100 * mean / block_us, bad, not_playing))
    say('the band\'s count: %s at the limit %.0f (highest seen %.2f); the amps cost %.2f %% of the block for each point' % (['%.2f' % x for x in scene_used], args.room, worst_used, per_point))
    check('no late block', late == 0, late); check('no device overrun', xr == 0, xr); check('the slowest block is under 70 % of the block', slowest < 0.7 * block_us, '%.1f %%' % (100 * slowest / block_us))
    if D is not None: check('the drummer was still played at the end (note-ons in 3 s)', (n := drummer_hits()) >= 5, n)
    check('no bad block in any amp', bad == 0, bad); check('every pedal was playing whenever looked at', not_playing == 0, not_playing)
    passed = not fails and ran >= 0.95 * SECONDS
    say('')
    if args.dry_run: say('DRY RUN: it ran for %.0f s on the Mac\'s own output at %d samples. These figures say nothing about the band\'s interface.' % (ran, block))
    elif passed:
        by_count = 0.8 * worst_used
        by_cost = args.room * 1.5 / per_point if per_point > 1.5 else by_count
        say('What bandRoom the figures support: the run passed at a count of %.2f, so eight tenths of it is %.1f (5d section 15, point 5)%s.'
            % (worst_used, by_count, '' if per_point <= 1.5 else '; the count is not honest here (%.2f %% a point is over 1.5): in proportion it would come down to %.1f' % (per_point, by_cost)))
        say('The smaller of the two: bandRoom %.1f. %s' % (min(by_count, by_cost), 'That is under 21: the owner chooses between fewer pedals and amp sounds at Lite.' if min(by_count, by_cost) < 21 else 'It is not under 21.'))
        if args.room <= 30 and slowest < 0.6 * block_us: say('The slowest block is under 60 %%: section 18 says run once more at --room 36 (python3 Tests/umc_six_amps.py --room 36).')
        if worst_used < args.room - 3: say('NOTE: the boards could not reach the limit of %.0f (they reached %.2f): try again with --room set lower, or add heavier pedal files.' % (args.room, worst_used))
    else: say('The run did NOT pass (see the failed checks above) at a count of %.2f: it supports no bandRoom from this run. If the failure was late blocks or a slow block, try --room lower (the count falls) and run again.' % worst_used)
    if args.device == 'builtin' and not args.dry_run: say('NOTE: this was the Mac\'s own output (%s), not the band\'s interface. The interface\'s own driver and its timing are NOT measured: the band\'s room is still to be confirmed on the UMC1820.' % dev[0])
    say('log: ' + LOG)

try: main()
finally:
    lr.stop(); time.sleep(1)
    left = lr.running_test_copies()
    if left: say('WARNING: a test copy is left running: %s' % left)
sys.exit(1 if fails else 0)
