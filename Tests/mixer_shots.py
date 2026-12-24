# Pictures of the mixes on the player tabs (Design/10-player-tabs.md 4.5, 4.6 and 5; docs/stage-tabs-plan.md step b:
# the Mixes tab is gone), for comparing with Design/mockups/img/player-tabs-01, 02, 05, 06 and 10; checks that the strips
# drive the engine, and the strip width formula (clamp (floor (A / n), 64, 160)) for 3, 11, 17 and 18 strips at 1440
# and 1240. The Mix pages are the embedded mixer (`do mixertab ...`), the Output pages the Stage's (`do stagetab ...`).
# Silent test copy with its own data folder (Tests/lr.py); never the real app.
#   python3 Tests/mixer_shots.py            the made-up band (Tests/fixtures/made_up_band.xml) at 1440, then the width
#                                           sweep at 1440 and 1240, then an empty band
# Pictures go to Design/build/stage-tabs/ (mixes-*.png).
import json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

OUT = lr.REPO + '/Design/build/stage-tabs'
DRIVE = lr.WORK + '/drive-mixshots'
os.makedirs(OUT, exist_ok=True)

def start_copy(args=()):
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    pid = lr.start(wait_for_kit=False, args=args)
    time.sleep(3)
    return pid

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read()
            if text.strip() != 'ok': print('driver:', text.strip())
            return text.strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def dump():
    f = DRIVE + '/mixer.json'
    if os.path.exists(f): os.remove(f)
    run('do mixertab dump ' + f)
    return json.load(open(f))

def sdump():
    f = DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f)
    return json.load(open(f))

def shot(name):
    run('do mixertab select none', 'wait 600', 'shot %s/%s' % (OUT, name))
    print('picture', OUT + '/' + name); sys.stdout.flush()

failures = []
def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what); sys.stdout.flush()
    if not ok: failures.append(what)

def gutters(d, shown):
    """the 4 px gutters of a mix: one after each group's head in the Main mix; in a player's mix (the compact headphones panel, no
    heads) one after each player who has strips shown, and one after the playback strip"""
    if d['heads']: return len(d['heads'])
    members = lr.get('/state')['members']
    return sum(1 for m in members if m['rig']) + (1 if any(s['id'] == -2 for s in shown) else 0)

def width_wanted(d):
    shown = [s for s in d['strips'] + d['summaries'] if s['visible']]
    A = d['viewWidth'] - d['groupGap'] * gutters(d, shown)
    return max(64, min(160, A // len(shown))), len(shown), A

def width_check(d, label, n_wanted=None):
    w, n, A = width_wanted(d)
    shown = [s for s in d['strips'] + d['summaries'] if s['visible']]
    widths = sorted({s['rect']['w'] for s in shown})
    print('      %s: %d strips in %d px -> %d (shown %s, scrolls %s)' % (label, n, A, w, widths, d['scrolls']))
    if n_wanted is not None:
        check('%s: %d strips shown (%d)' % (label, n_wanted, n), n == n_wanted)
    check('%s: every strip is %d px, as the formula gives (%s)' % (label, w, widths), d['stripWidth'] == w and widths == [w])
    check('%s: scrolls only below 64 px a strip (%s)' % (label, d['scrolls']), d['scrolls'] == (n * 64 > A))
    cut = [(s['name'], s['rect']['w']) for s in shown if s['nameCut']]
    check('%s: no channel name is cut short on its plate (%s)' % (label, cut), not cut)
    plates = {(s['plateRect']['y'], s['plateRect']['h']) for s in shown}
    check('%s: every plate the same height, so the faders line up (%s)' % (label, plates), len(plates) == 1)
    cutl = [(s['name'], s['plateLine']) for s in shown if s['plateLineCut']]
    check('%s: no plate\'s player line is cut short (%s)' % (label, cutl), not cutl)
    own = [s for s in shown if s['tag'] == 'own']
    check('%s: on the player\'s own channels the line reads "own" (or "standby own", or "standby") (%s)' % (label, sorted({s['plateLine'] for s in own})),
          all(s['plateLine'] in ('own', 'standby own', 'standby') for s in own))
    heads = d['heads']
    check('%s: no group head is cut (%s)' % (label, [h['lines'] for h in heads if h['cut']]), not any(h['cut'] for h in heads))
    check('%s: the playback group is headed "Song" (%s)' % (label, [h['name'] for h in heads if h['group'] == -3]), all(h['name'] == 'Song' for h in heads if h['group'] == -3))
    gaps = [b['rect']['x'] - (a['rect']['x'] + a['rect']['w']) for a, b in zip(heads, heads[1:])]
    check('%s: a %d px gutter between one group and the next (%s)' % (label, d['groupGap'], sorted(set(gaps))), all(g == d['groupGap'] for g in gaps))

def states_check(d, label):
    shown = [s for s in d['strips'] + d['summaries'] if s['visible']]
    cut = [(s['name'], s['note'], s['rect']['w']) for s in shown if s['noteCut']]
    check('%s: no state note is cut (%s; notes %s)' % (label, cut, sorted({s['note'] for s in shown if s['note']})), not cut)
    pc = [(s['name'], s['panShown']) for s in shown if s['panCut']]
    check('%s: no pan read-out is cut (%s)' % (label, pc), not pc)
    faders = {s['faderRect']['y'] for s in shown if s.get('faderRect')}
    check('%s: the faders are in line on every strip (%s)' % (label, faders), len(faders) == 1)

def set_states(owner, ids):
    a, b, c = ids[0], ids[1], ids[2]
    run('do mixertab mix %d' % owner, 'wait 200', 'do mixertab mute %d' % a, 'wait 200')
    lr.cmd(a='mute', id=b, on=True); lr.cmd(a='mute', id=c, on=True, wait=0.4)
    run('do mixertab mute %d' % c, 'wait 200', 'do mixertab mutemenu %d 2' % c, 'wait 200', 'do engine sendpan %d %d -0.3' % (owner, a), 'do engine sendpan %d %d 1' % (owner, ids[3]), 'wait 400')

def clear_states(owner, ids):
    for i in ids[:4]:
        lr.cmd(a='mute', id=i, on=False)
        run('do engine sendmute %d %d off' % (owner, i), 'do engine sendpan %d %d 0' % (owner, i))

def rig_of(i):
    time.sleep(0.3)
    return next(r for m in lr.get('/state')['members'] for r in m['rig'] if r['id'] == i)

def sends_of(o):
    time.sleep(0.3)
    me = next(m for m in lr.get('/state')['members'] if m['id'] == o)
    return {x['id']: x['db'] for x in me['mix']['sends']}

def width_sweep(width, height, pictures):
    """3, 11, 17 and 18 strips in a player's mix at this window size; pictures named by strip count"""
    lr.made_up_band()
    start_copy(args=('--size', str(width), str(height)))
    try:
        run('do tab stage', 'do mixertab mix 0', 'wait 500')
        d = dump()
        groups = [h['group'] for h in d['heads']]
        A0 = lr.get('/state')['members'][0]['id']
        for g in groups: run('do mixertab fold %d on' % g)
        run('wait 300')
        width_check(dump(), '%d, Main mix, every group folded' % width, 3)
        for g in groups: run('do mixertab fold %d off' % g)
        run('do mixertab mix %d' % A0, 'wait 400')
        width_check(dump(), '%d, a player\'s mix of the band' % width)
        added = []
        def grow(to):
            while len([s for s in dump()['strips'] if s['visible']]) < to:
                if len(lr.get('/state')['members']) < 8:
                    before = {m['id'] for m in lr.get('/state')['members']}
                    lr.cmd(a='addMember', type='Guitar', wait=0.5)
                    added.extend(m['id'] for m in lr.get('/state')['members'] if m['id'] not in before)
                else:
                    run('do stagetab addinstrument %d keys' % (added[-1] if added else A0), 'wait 400')
                run('do mixertab mix %d' % A0, 'wait 300')
        for n in (11, 17, 18):
            grow(n)
            run('do mixertab mix %d' % A0, 'wait 400')
            d = dump()
            width_check(d, '%d, a player\'s mix of %d players' % (width, len(lr.get('/state')['members'])), n)
            last = sdump()['tabs'][-1]['rect']
            check('%d, %d players: the tab row holds every tab inside the window (+ Add player ends at %d)' % (width, len(lr.get('/state')['members']), last['x'] + last['w']),
                  last['x'] + last['w'] <= width)
            if n in pictures:
                shot(pictures[n])
            if n == 17:
                ids = [s['id'] for s in d['strips'] if s['visible'] and s['id'] > 0]
                set_states(A0, ids)
                shot('mixes-pan-mute-%d.png' % width)
                states_check(dump(), '%d, %d strips, every mute state and pan' % (width, n))
                clear_states(A0, ids)
    finally:
        lr.stop()

# --- the made-up band, 1440 x 900
lr.made_up_band()
start_copy(args=('--size', '1440', '900'))
try:
    run('do tab stage', 'do mixertab mix 0', 'wait 600')
    shot('mixes-main-mix.png')
    d = dump(); sd = sdump()
    check('the Main mix tab, Mix page', d['mix'] == 0 and sd['tab'] == 'main' and sd['section'] == 'mix')
    check('the Main mix: no pinned strip, no Song strip, no side panel', d['pinned'] == 'none' and not any(s['visible'] for s in d['strips'] if s['id'] == -2) and 'side' not in d)
    width_check(d, '1440, Main mix of the band')
    ids = [s['id'] for s in d['strips'] if s['visible']]
    some = ids[0]
    run('do mixertab fader %d -12' % some, 'wait 300')
    check('a Main mix fader sets the channel level (-12)', abs(rig_of(some)['db'] + 12) < 0.05)
    run('do mixertab fader %d 0' % some, 'wait 200')

    run('do stagetab section output', 'wait 400'); shot('mixes-main-output.png')
    sd = sdump()
    check('the Main mix\'s Output page: the rows and the Output master', sd['output']['visible'] and sd['output']['rows'][0]['code'] == -1 and sd['output']['knobEnabled'])

    lr.cmd(a='addMember', type='Keys', wait=0.6)
    owner = lr.get('/state')['members'][0]['id']
    run('do mixertab mix %d' % owner, 'wait 600'); shot('mixes-player-mix.png')
    d2 = dump(); sd = sdump()
    check('the player\'s tab, its headphones panel with the mix (%s, %s)' % (sd['tab'], sd['headphones']['visible']), d2['mix'] == owner and sd['tab'] == owner and sd['headphones']['visible'])
    check('...the side panel: More me, Hears the click, Copy mix from (%s)' % d2.get('side'), 'side' in d2 and d2['side']['copy'] == 'Copy mix from...')
    width_check(d2, '1440, a player\'s mix with Keys added')
    run('do mixertab fader %d -20' % some, 'wait 300')
    check('a fader on a player\'s Mix page sets the send (-20)', abs(sends_of(owner)[some] + 20) < 0.05)
    check('...and leaves the channel level alone (%s)' % rig_of(some)['db'], abs(rig_of(some)['db']) < 0.05)
    lr.cmd(a='send', owner=owner, id=some, db=-7)
    time.sleep(0.5)
    check('a phone send shows on the strip within 0.5 s', abs(next(s for s in dump()['strips'] if s['id'] == some)['fader'] + 7) < 0.05)
    run('do mixertab fader -2 -9', 'wait 300')
    song = next(s for s in dump()['strips'] if s['id'] == -2)
    check('the Song strip in a player\'s mix, with a fader (%s)' % song['fader'], song['visible'] and abs(song['fader'] + 9) < 0.05)
    fr = next(s for s in dump()['strips'] if s['id'] == some)['faderRect']
    run('do mixertab hover %d %d' % (fr['x'] + fr['w'] // 2, fr['y'] + fr['h'] // 3), 'wait 500', 'shot %s/mixes-help-hover.png' % OUT, 'do mixertab unhover')

    lr.cmd(a='mute', id=some, on=True, wait=0.5)
    run('do mixertab mix 0', 'wait 400'); shot('mixes-muted-link.png')
    sc = next(s for s in dump()['strips'] if s['id'] == some)
    check('muted: the Main mix note reads "Muted for / everyone ›" as a link (%r, %s)' % (sc['note'], sc['noteLink']), sc['note'] == 'Muted for|everyone ›' and sc['noteLink'])
    lr.cmd(a='mute', id=some, on=False, wait=0.3)

    own = [r['id'] for m in lr.get('/state')['members'] if m['id'] == owner for r in m['rig']]
    run('do mixertab mix %d' % owner, 'wait 300')
    before = sends_of(owner); mm = dump()['moreMe']
    run('do mixertab moreme %.2f' % (mm + 3), 'wait 300'); shot('mixes-more-me.png')
    after = sends_of(owner)
    check('More me +3 moves each own send by 3, and no one else\'s', all(abs(after[i] - before[i] - 3) < 0.05 for i in own) and all(abs(after[i] - before[i]) < 0.05 for i in before if i not in own))
    check('...the side panel\'s knob shows it (%s)' % dump()['side']['moreMe'], abs(dump()['side']['moreMe'] - (mm + 3)) < 0.06)
    run('do mixertab moreme %.2f' % mm, 'wait 300')
    check('More me there and back restores every send', all(abs(sends_of(owner)[i] - before[i]) < 0.05 for i in before))
    before = sends_of(owner)
    run('do mixertab copy 0', 'wait 300')
    # (the headphones panel has no Copy mix from... or Undo copy button, Design/10 E3: copying is Advanced's; the undo itself is checked below)
    run('do mixertab undocopy', 'wait 300')
    check('Undo copy restores every send', all(abs(sends_of(owner)[i] - before[i]) < 0.05 for i in before))

    ids4 = [x['id'] for x in dump()['strips'] if x['visible'] and x['id'] > 0]
    set_states(owner, ids4)
    shot('mixes-pan-mute-1440.png')
    states_check(dump(), '1440, every mute state and pan')
    clear_states(owner, ids4)

    outs = [o['code'] for o in lr.get('/state')['outputs']]
    lr.cmd(a='mixOutput', owner=owner, code=outs[0], wait=0.4)
    run('do stagetab tab %d' % owner, 'do stagetab chain output', 'wait 500'); shot('mixes-player-output.png')
    sd = sdump()
    check('the player\'s Output block of the chain: the headphones panel open, their output named, no problem (%r, %r)' % (sd['chain']['outputPair'], sd['chain']['outputProblem']),
          sd['headphones']['visible'] and sd['chain']['outputPair'] != '' and sd['chain']['outputProblem'] == '' and sd['headphones']['sockets'] >= 1)
    lr.cmd(a='mixOutput', owner=owner, code=-1, wait=0.4)
    run('wait 300'); shot('mixes-no-headphones.png')
    sd = sdump()
    # (on a device with one pair of outputs, the Mac's own speakers, a player with no headphones chosen hears the Main mix
    #  and the tab has no warning about it: needs::ears, owner 2026-12-23. The block reads Main mix there, else Off.)
    one_pair = len([o for o in lr.get('/state')['outputs'] if o['code'] < 1000]) in (1, 2)
    tab_warning = next(t for t in sd['tabs'] if t['id'] == owner)['warning']
    check('no headphones: the Output block reads %s (%r, %r), and the tab %s (%r)' % ('Main mix' if one_pair else 'Off', sd['chain']['outputPair'], sd['chain']['outputProblem'], 'does not warn of it, on one pair of outputs' if one_pair else 'says so', tab_warning),
          sd['chain']['outputPair'] == '' and sd['chain']['outputProblem'] == ('Main mix' if one_pair else 'Off') and (('eadphones' not in tab_warning and tab_warning != 'Hears nothing') if one_pair else tab_warning != ''))
    run('do mixertab mix %d' % owner, 'do mixertab fold %d on' % owner, 'wait 400'); shot('mixes-folded.png')
    run('do mixertab fold %d off' % owner)
finally:
    lr.stop()

# --- the strip width at 1440 and 1240: 3, 11, 17 and 18 strips
width_sweep(1440, 900, {11: 'mixes-11-strips-1440.png', 18: 'mixes-18-strips-1440.png'})
width_sweep(1240, 760, {11: 'mixes-11-strips-1240.png', 17: 'mixes-17-strips-1240.png'})

# --- no players: the empty state
lr.own_band()
start_copy(args=('--size', '1440', '900'))
try:
    run('do tab stage', 'do mixertab mix 0', 'wait 600'); shot('mixes-empty.png')
    d = dump()
    check('the empty state shows with no players', d['empty'] and len(d['strips']) == 0)
finally:
    lr.stop()

for _ in range(20):
    out = subprocess.run(['ps', '-axo', 'pid,command'], capture_output=True, text=True).stdout
    left = [l for l in out.splitlines() if l.strip().split(' ', 1)[-1].startswith(lr.APP)]
    if not left: break
    time.sleep(0.5)
check('no test copy is left running %r' % left, not left)
print('failures:', len(failures))
for f in failures: print('  -', f)
sys.exit(1 if failures else 0)
