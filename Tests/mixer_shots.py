# Pictures of the Mixes tab (redesign stage 3b, one home per setting) for comparing with Design/mockups/mixer.html, checks
# that the strips drive the engine, and the strip width formula (clamp (floor (A / n), 64, 160)) for 3, 11, 17 and 18
# strips at 1440 and 1240. Silent test copy with its own data folder (Tests/lr.py); never the real app.
#   python3 Tests/mixer_shots.py            the made-up band (Tests/fixtures/made_up_band.xml: three players) at 1440, then at 1240, then an empty band
# Pictures go to Design/build/stage3b/ (mixes-*.png).
import json, os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

OUT = lr.REPO + '/Design/build/stage3b'
DRIVE = lr.WORK + '/drive'
os.makedirs(OUT, exist_ok=True)

def start_copy(wait_for_band=True, args=()):
    """starts the copy with the test driver on; returns once it answers (a band with no drummer too: lr.start never waits for one)"""
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    pid = lr.start(wait_for_kit=False, args=args)
    if not wait_for_band: time.sleep(2)
    return pid

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    # (written whole, then renamed into place: the driver polls for run.txt and must never read it half-written)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        # (the driver rewrites done.txt on every idle tick, so it only means "finished" once it has taken run.txt)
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

failures = []
def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok: failures.append(what)

def players(state): return [m for m in state['members']]

def width_wanted(d):
    """the strip width the spec gives for what this dump shows, and n and A"""
    shown = [s for s in d['strips'] + d['summaries'] if s['visible']]
    A = d['viewWidth'] - d['groupGap'] * len(d['heads'])   # (the 4 px gutter after each group; the pinned strip's gutter is outside the view)
    return max(64, min(160, A // len(shown))), len(shown), A

def width_check(d, label, n_wanted=None):
    w, n, A = width_wanted(d)
    widths = sorted({s['rect']['w'] for s in d['strips'] + d['summaries'] if s['visible']})
    compact = {s['compact'] for s in d['strips'] + d['summaries'] if s['visible']}
    print('      %s: %d strips in %d px -> %d (shown %s, scrolls %s, compact %s)' % (label, n, A, w, widths, d['scrolls'], compact))
    if n_wanted is not None:
        check('%s: %d strips shown (%d)' % (label, n_wanted, n), n == n_wanted)
    check('%s: every strip is %d px, as the formula gives (%s)' % (label, w, widths), d['stripWidth'] == w and widths == [w])
    check('%s: scrolls only below 64 px a strip (%s)' % (label, d['scrolls']), d['scrolls'] == (n * 64 > A))
    check('%s: ticks only (compact) at 80 px and less, full scales above (%s)' % (label, compact), compact == {w <= 80})
    shown = [s for s in d['strips'] + d['summaries'] if s['visible']]
    cut = [(s['name'], s['rect']['w']) for s in shown if s['nameCut']]
    check('%s: no channel name is cut short on its plate (%s; drawn as %s)' % (label, cut, sorted({s['nameAs'] for s in shown})[:6]), not cut)
    plates = {(s['plateRect']['y'], s['plateRect']['h']) for s in shown}
    check('%s: every plate the same height, %d name line(s), so the faders line up (%s)' % (label, d['nameLines'], plates), len(plates) == 1 and all(s['nameLines'] == d['nameLines'] for s in shown))
    # one unit per player: a head over exactly its strips, tinted in their colour (the Room's grey), and a 4 px gutter between groups
    heads = d['heads']
    check('%s: every player\'s head is tinted in their colour, the Room\'s is not (%s)' % (label, [(h['name'], h['tinted']) for h in heads]),
          all(h['tinted'] == (h['group'] != -3) for h in heads))
    # the player line (beginner-advocate 2026-12-08): never cut; "own" alone on their own channels, "standby" and "own" whole
    lines = [(s['name'], s['plateLine'], s['rect']['w']) for s in shown]
    cutl = [l for l, s in zip(lines, shown) if s['plateLineCut']]
    check('%s: no plate\'s player line is cut short (%s; e.g. %s)' % (label, cutl, sorted({l[1] for l in lines})[:8]), not cutl)
    own = [s for s in shown if s['tag'] == 'own']
    check('%s: on the player\'s own channels the line reads "own" (or "standby own", or "standby"), never their name (%s)' % (label, sorted({s['plateLine'] for s in own})),
          all(s['plateLine'] in ('own', 'standby own', 'standby') for s in own))
    sb = [s for s in shown if s['standby']]
    check('%s: a standby channel always shows the whole word "standby" (%s)' % (label, sorted({s['plateLine'] for s in sb})), all('standby' in s['plateLine'].split(' · ')[-1].split(' ') for s in sb))
    # the group heads: never cut, never two alike, all one height; a short form has the whole name on hover
    hl = [(h['name'], h['lines'], h['shortened']) for h in heads]
    check('%s: no group head is cut (%s)' % (label, [x for x, h in zip(hl, heads) if h['cut']]), not any(h['cut'] for h in heads))
    alike = [(a['name'], b['name'], a['lines']) for i, a in enumerate(heads) for b in heads[i + 1:] if a['lines'] == b['lines'] and a['name'] != b['name']]
    check('%s: no two players\' group heads read alike (%s)' % (label, alike), not alike)
    check('%s: every head one height (%s)' % (label, sorted({h['rect']['h'] for h in heads})), len({h['rect']['h'] for h in heads}) == 1)
    check('%s: a shortened head has the whole name on hover (%s)' % (label, [(h['lines'], h['help']) for h in heads if h['shortened']]), all(h['help'] == h['name'] for h in heads))
    check('%s: the playback group is headed "Song" (%s)' % (label, [h['name'] for h in heads if h['group'] == -3]), all(h['name'] == 'Song' for h in heads if h['group'] == -3))
    print('      heads:', hl)
    gaps = [b['rect']['x'] - (a['rect']['x'] + a['rect']['w']) for a, b in zip(heads, heads[1:])]
    check('%s: a %d px gutter between one group and the next (%s)' % (label, d['groupGap'], sorted(set(gaps))), all(g == d['groupGap'] for g in gaps) and d['groupGap'] >= 4)

def crop(src, dst, rect, window_width):
    """a close-up of part of a picture of the window (window coordinates; the picture may be at twice the size)"""
    w = int(subprocess.run(['sips', '-g', 'pixelWidth', src], capture_output=True, text=True).stdout.split()[-1])
    k = w / window_width
    subprocess.run(['sips', '-c', str(int(rect['h'] * k)), str(int(rect['w'] * k)), '--cropOffset', str(int(rect['y'] * k)), str(int(rect['x'] * k)), src, '--out', dst],
                   capture_output=True)

def states_check(d, label, width):
    """the rows above the fader (Design/04 1.4): every note, pan read-out and the pinned strip's words whole, at this strip width"""
    shown = [s for s in d['strips'] + d['summaries'] if s['visible']]
    cut = [(s['name'], s['note'], s['rect']['w']) for s in shown if s['noteCut']] + ([('Mix', d['master']['note'])] if 'master' in d and d['master']['noteCut'] else [])
    check('%s: no state note is cut (%s; notes %s)' % (label, cut, sorted({s['note'] for s in shown if s['note']})), not cut)
    pc = [(s['name'], s['panShown']) for s in shown if s['panCut']]
    check('%s: no pan read-out is cut, "Pan" caption included (%s; %s)' % (label, pc, sorted({s['panShown'] for s in shown if s['hasPan']})), not pc)
    tops = {(s['noteRect']['y'], s['panRect']['y'] if s['panRect'] else None) for s in shown if s['hasPan']}
    faders = {s['faderRect']['y'] for s in shown if s.get('faderRect')} | ({d['master']['faderRect']['y']} if 'master' in d else set())
    check('%s: the note and pan rows and the faders are in line on every strip (%s, faders %s)' % (label, tops, faders), len(tops) <= 1 and len(faders) == 1)
    both = [s for s in shown if s['noteLong'] == 'Muted for all|+ this mix']
    if both:
        # (the long form only at 80 px or more with 3 px clear each side, else "Muted: all"; never cut: checked above)
        check('%s: both mutes read "Muted: all / + this mix" below 80 px, either form at 80 or more, at %d px (%s)' % (label, width, [s['note'] for s in both]),
              all(s['note'] == 'Muted: all|+ this mix' if width < 80 else s['note'] in ('Muted for all|+ this mix', 'Muted: all|+ this mix') for s in both))
        print('      %s: both mutes at %d px read %s' % (label, width, sorted({s['note'] for s in both})))

def set_states(owner, ids, own=None):
    """in a player's mix: muted in this mix, muted for everyone, both, and two pans (L30, R100); M lit where it should be"""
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
    time.sleep(0.3)   # (the copy rebuilds /state ten times a second)
    me = next(m for m in lr.get('/state')['members'] if m['id'] == o)
    return {x['id']: x['db'] for x in me['mix']['sends']}

def width_sweep(width, height, pictures):
    """3, 11, 17 and 18 strips at this window size; pictures named by strip count"""
    lr.made_up_band()
    start_copy(args=('--size', str(width), str(height)))
    try:
        time.sleep(3)
        run('do mixertab mix 0', 'wait 500')
        d = dump()
        groups = [h['group'] for h in d['heads']]
        A0 = d['mixButtons'][1]['id']
        for g in groups: run('do mixertab fold %d on' % g)
        run('wait 300')
        width_check(dump(), '%d, Main mix, every group folded' % width, 3)
        for g in groups: run('do mixertab fold %d off' % g)
        run('do mixertab mix %d' % A0, 'wait 400')
        d = dump()
        width_check(d, '%d, a player\'s mix of the band' % width)
        base = len([s for s in d['strips'] if s['visible']])
        added = []
        def grow(to):
            while len([s for s in dump()['strips'] if s['visible']]) < to:
                players = len(lr.get('/state')['members'])
                if players < 8:
                    before = {m['id'] for m in lr.get('/state')['members']}
                    lr.cmd(a='addMember', type='Guitar', wait=0.5)
                    added.extend(m['id'] for m in lr.get('/state')['members'] if m['id'] not in before)
                else:
                    run('do stagetab add 4 to %d' % (added[-1] if added else A0), 'wait 400')
                run('do mixertab mix %d' % A0, 'wait 300')
        for n in (11, 17, 18):
            grow(n)
            run('do mixertab mix %d' % A0, 'do mixertab select none', 'wait 400')
            d = dump()
            width_check(d, '%d, a player\'s mix of %d players' % (width, len(lr.get('/state')['members'])), n)
            check('%d, %d strips: Record take keeps its "Song" caption (narrow %s; mix menu %s, click compact %s)' % (width, n, d['recordNarrow'], d['mixAsMenu'], d.get('clickTick', {}).get('compact')), not d['recordNarrow'])
            if n in pictures:
                run('shot %s/%s' % (OUT, pictures[n]))
            if n == 17:
                ids = [s['id'] for s in d['strips'] if s['visible'] and s['id'] > 0]
                set_states(A0, ids)
                run('do mixertab select none', 'wait 500', 'shot %s/mixes-pan-mute-%d-players-%d.png' % (OUT, len(lr.get('/state')['members']), width))
                states_check(dump(), '%d, %d strips, every mute state and pan' % (width, n), d['stripWidth'])
                run('do mixertab mix 0', 'do engine pan %d -0.3' % ids[0], 'wait 400')
                states_check(dump(), '%d, %d strips, the Main mix' % (width, n), dump()['stripWidth'])
                run('do engine pan %d 0' % ids[0])
                clear_states(A0, ids)
                run('do mixertab mix %d' % A0, 'wait 300')
            if n == 17 and width == 1240:
                # where a marker's "No headphones chosen" leads, with eight players: Hears through's menu open
                who = added[-1]
                lr.cmd(a='mixOutput', owner=who, code=-1, wait=0.3)
                run('do tab stage', 'wait 300', 'do stagetab hearsline %d' % who, 'wait 900', 'shot %s/mixes-output-menu-1240.png' % OUT)
                d = dump()
                check('1240: the Stage\'s "No headphones chosen" opens that player\'s mix with Hears through\'s menu opened (%s, open %s, opened %s, %r)' % (d['mix'], d['outputMenuOpen'], d['outputMenuOpens'], d['outputText']),
                      d['mix'] == who and (d['outputMenuOpen'] or d['outputMenuOpens'] > 0) and d['outputText'] == 'No headphones chosen')
                tb = [dict(name='output', **d['outputRect'])] + ([dict(name='click', **d['clickTick']['rect'])] if 'clickTick' in d else []) + [dict(name=b['name'], **b['rect']) for b in d['mixButtons'] if b['visible']] + ([dict(name='mix menu', **d['mixMenuRect'])] if d['mixAsMenu'] else [])
                def overlap(a, b): return a['x'] < b['x'] + b['w'] and b['x'] < a['x'] + a['w'] and a['y'] < b['y'] + b['h'] and b['y'] < a['y'] + a['h']
                print('      1240 toolbar:', [(t['name'], t['x'], t['w']) for t in tb])
                check('1240, eight players: the toolbar\'s mix buttons, output menu and Hears the click do not overlap', not any(overlap(a, b) for i, a in enumerate(tb) for b in tb[i + 1:]))
                # (Record take gives up its "Song" caption first, for the mix buttons; once they are one menu it takes it back)
                # ("Song" is the last caption to go, beginner-advocate 2026-12-08: the mix buttons become the menu and Hears the click its icon first)
                check('1240, eight players: Record take keeps "Song"; the mix buttons became the menu first (narrow %s, menu %s)' % (d['recordNarrow'], d['mixAsMenu']), not d['recordNarrow'] and d['mixAsMenu'])
                run('do mixertab windowdump %s/window.json' % DRIVE)
                rb = json.load(open(DRIVE + '/window.json'))['recordBand']
                check('...its caption reads "Song", whole (%r, fits %s, narrow %s)' % (rb['caption'], rb['captionFits'], rb['narrow']), rb['caption'] == 'Song' and rb['captionFits'] and not rb['narrow'])
                if d['mixAsMenu']:
                    run('do mixertab closemenu', 'wait 300', 'shot %s/mixes-8-players-1240-labels.png' % OUT)
                check('...the output menu shows its whole text when there is room (%r, %d px)' % (d['outputText'], d['outputRect']['w']), not d['mixAsMenu'] or d['outputWhole'])
                print('      1240 mix buttons:', [(b['name'], b['rect']['w'], b['visible'], b['cut']) for b in d['mixButtons']], ' as a menu:', d['mixAsMenu'], d['mixMenuText'])
                check('1240, eight players: no mix name is cut short: the buttons each show their whole name, or they are one menu "Mix: %s" (%s)' % (d['mixMenuText'], d['mixAsMenu']),
                      not any(b['cut'] for b in d['mixButtons']) and (d['mixAsMenu'] == (not any(b['visible'] for b in d['mixButtons']))))
                check('...no "(click is off: K)" after Hears the click (%r)' % d.get('clickTick', {}).get('text'), d.get('clickTick', {}).get('text') == 'Hears the click')
                check('...Hears the click is its words, or (given way) its tick and a metronome with its name in the help line (compact %s, help %r)' % (d['clickTick'].get('compact'), d['clickTick']['help'][:40]),
                      d['clickTick']['help'].startswith('Whether '))
                check('...Hears through shows no cut word (%r shown of %r, cut %s)' % (d['outputShown'], d['outputText'], d['outputCut']), not d['outputCut'])
                if d['mixAsMenu']:
                    run('do mixertab closemenu', 'wait 300', 'do mixertab openmixmenu', 'wait 700', 'shot %s/mixes-mix-menu-1240.png' % OUT)
                    d = dump()
                    names = [lr_name for lr_name in d['mixMenuItems']]
                    want = ['Main mix'] + ["%s's mix" % m['name'] for m in lr.get('/state')['members']]
                    print('      the mix menu:', names)
                    check('...the menu lists the Main mix and every player\'s mix, the one shown ticked (%s)' % names,
                          [n.replace(' (shown)', '').replace(' (disabled)', '') for n in names] == want and sum(' (shown)' in n for n in names) == 1 and d['mixMenuText'] in names[[' (shown)' in n for n in names].index(True)])
                    check('...the menu button reads the mix shown, whole (%r, %s)' % (d['mixMenuText'], d['mixMenuRect']), d['mixMenuText'] == "%s's mix" % next(m['name'] for m in lr.get('/state')['members'] if m['id'] == who))
                check('...and Hears the click ends inside the window (%s)' % (d.get('clickTick', {}).get('rect')), 'clickTick' in d and d['clickTick']['rect']['x'] + d['clickTick']['rect']['w'] <= width)
                run('do mixertab closemenu', 'wait 300')
                # names too long for a one-strip head even on two lines: a short form, distinct, the whole name on hover
                was = {m['id']: m['name'] for m in lr.get('/state')['members']}
                one = [h['group'] for h in d['heads'] if h['group'] in added and h['rect']['w'] < 80][:4]
                for i, (g, name) in enumerate(zip(one, ('Guitarist Extraordinaire 2', 'Guitarist Extraordinaire 3', 'Christopherson', 'Rhythm Guitarist'))):
                    lr.cmd(a='renameMember', owner=g, name=name, wait=0.3)
                run('do mixertab mix %d' % A0, 'do mixertab select none', 'wait 600', 'shot %s/mixes-8-players-1240-long-names.png' % OUT)
                d = dump()
                width_check(d, '1240, eight players with long names')
                print('      long names:', [(h['name'], h['lines'], h['help']) for h in d['heads'] if h['group'] in one])
                check('1240, long names on one-strip groups: each head a short form or two lines, distinct, whole on hover (%s)' % [h['lines'] for h in d['heads'] if h['group'] in one],
                      len(one) == 0 or (all(h['shortened'] or '|' in h['lines'] or h['lines'] == h['name'] for h in d['heads'] if h['group'] in one)
                                         and len({h['lines'] for h in d['heads'] if h['group'] in one}) == len(one)))
                for g in one: lr.cmd(a='renameMember', owner=g, name=was[g], wait=0.2)
    finally:
        lr.stop()

# --- a band of three players, 1440 x 900
lr.made_up_band()
start_copy(args=('--size', '1440', '900'))
try:
    time.sleep(3)   # (plugins settle)
    run('do mixertab mix 0', 'do mixertab select none', 'wait 600', 'shot %s/mixes-main-3-players.png' % OUT)
    d = dump()
    check('the Main mix is shown', d['mix'] == 0 and d['mixName'] == 'Main mix')
    run('do mixertab windowdump %s/window.json' % DRIVE)
    tabs = [t['text'] for t in json.load(open(DRIVE + '/window.json'))['tabs']]
    check('the tab in the picture reads "Mixes" (%s)' % tabs, tabs == ['Stage', 'Mixes', 'Studio'])
    check('at least three players have mix buttons', len(d['mixButtons']) >= 4)
    check('three players at 1440: Record take keeps "Song" and its full song menu (%s)' % d['recordNarrow'], not d['recordNarrow'])
    rb = json.load(open(DRIVE + '/window.json'))['recordBand']
    check('...its caption reads "Song", not "Into", and fits (%r, %s); its help says what it is (%r)' % (rb['caption'], rb['captionFits'], rb['songHelp']),
          rb['caption'] == 'Song' and rb['captionFits'] and rb['songHelp'].startswith('Record take records into this song'))
    check('the Main mix: no pinned strip, no Song strip, toolbar Output and no Hears the click',
          d['pinned'] == 'none' and not any(s['visible'] for s in d['strips'] if s['id'] == -2) and d['outputCaption'] == 'Output' and 'clickTick' not in d)
    width_check(d, '1440, Main mix of three players')
    check('...capped at 160 px with plain background to the right (%s)' % d['stripWidth'], d['stripWidth'] == 160)
    ids = [s['id'] for s in d['strips'] if s['visible']]
    some = ids[0]

    # the Main mix fader is the channel's level for everyone
    run('do mixertab fader %d -12' % some, 'wait 300')
    check('Main mix fader sets the channel level (db -12)', abs(rig_of(some)['db'] - (-12)) < 0.05)
    run('do mixertab fader %d 0' % some, 'wait 200')

    # a fourth player, then a player's mix: the same fader is that player's send
    lr.cmd(a='addMember', type='Keys', wait=0.6)
    owner = d['mixButtons'][1]['id']
    run('do mixertab mix %d' % owner, 'do mixertab select none', 'wait 600', 'shot %s/mixes-player-4-players.png' % OUT)
    d2 = dump()
    check('the player mix is shown, with the pinned strip and Hears through (%s, %r)' % (d2['pinned'], d2['outputCaption']), d2['mix'] == owner and d2['pinned'] == 'mix' and d2['outputCaption'] == 'Hears through')
    width_check(d2, '1440, a player\'s mix of four players')
    # the player's colour runs from the top of each strip down to its plate: the space above the fader is headroom, not a gap
    tops = [(s['rect']['y'], s['washRect'] and s['washRect']['y'], s['faderRect']['y']) for s in d2['strips'] if s['visible']]
    check('the wash starts at the top of every strip, above the fader (strip y, wash y, fader y: %s)' % tops[:3],
          all(w is not None and w == y and w < f for y, w, f in tops))
    check('three players and Keys at 1440: mix buttons, not a menu, no name cut (%s)' % [(b['name'], b['cut']) for b in d2['mixButtons']],
          not d2['mixAsMenu'] and not any(b['cut'] for b in d2['mixButtons']))
    check('the pinned strip\'s plate does not name the output (%r, toolbar %r); nor do the header\'s facts (%r)' % (d2['master']['sub'], d2['outputText'], d2['facts']),
          d2['master']['sub'] == 'Level' and d2['outputText'] not in d2['master']['sub'] and d2['outputText'] not in d2['facts'])
    run('do mixertab fader %d -20' % some, 'wait 300')
    check('player-mix fader sets the send (-20)', abs(sends_of(owner)[some] - (-20)) < 0.05)
    check('and leaves the channel level alone (%s)' % rig_of(some)['db'], abs(rig_of(some)['db']) < 0.05)
    lr.cmd(a='send', owner=owner, id=some, db=-7)
    time.sleep(0.5)
    check('a phone send shows on the strip within 0.5 s', abs(next(s for s in dump()['strips'] if s['id'] == some)['fader'] - (-7)) < 0.05)
    run('do mixertab fader -2 -9', 'wait 300')
    song = next(s for s in dump()['strips'] if s['id'] == -2)
    check('the Song strip in a player mix is shown, with a fader (%s)' % song['fader'], song['visible'] and song['fader'] is not None and abs(song['fader'] - (-9)) < 0.05)

    # the help line follows the pointer (the driver says where the pointer rests)
    fr = next(s for s in dump()['strips'] if s['id'] == some)['faderRect']
    run('do mixertab hover %d %d' % (fr['x'] + fr['w'] // 2, fr['y'] + fr['h'] // 3), 'wait 500', 'shot %s/mixes-help-hover.png' % OUT, 'do mixertab unhover')

    # a muted channel: the plate says so in every mix, as a link to the Stage
    lr.cmd(a='mute', id=some, on=True, wait=0.5)
    run('do mixertab mix 0', 'wait 400', 'shot %s/mixes-muted-link.png' % OUT)
    sc = next(s for s in dump()['strips'] if s['id'] == some)
    check('muted: the Main mix note reads "Muted for / everyone ›" as a link; the plate keeps the player (%r, %s, %r)' % (sc['note'], sc['noteLink'], sc['sub']),
          sc['note'] == 'Muted for|everyone ›' and sc['noteLink'] and 'muted' not in sc['sub'] and not sc['subLink'])
    lr.cmd(a='mute', id=some, on=False, wait=0.3)

    # More me: only the owner's own sends move, all by the same amount; at most 6 dB a change; there and back restores
    own = [r['id'] for m in lr.get('/state')['members'] if m['id'] == owner for r in m['rig']]
    run('do mixertab mix %d' % owner, 'wait 300')
    before = sends_of(owner); mm = dump()['moreMe']
    run('do mixertab moreme %.2f' % (mm + 3), 'wait 300', 'shot %s/mixes-more-me.png' % OUT)
    after = sends_of(owner)
    check('More me +3 moves each own send by 3', all(abs(after[i] - before[i] - 3) < 0.05 for i in own))
    check('and no one else\'s', all(abs(after[i] - before[i]) < 0.05 for i in before if i not in own))
    run('do mixertab moreme %.2f' % mm, 'wait 300')
    check('More me there and back restores every send', all(abs(sends_of(owner)[i] - before[i]) < 0.05 for i in before))

    # Copy mix from the Main mix, then Undo copy
    before = sends_of(owner)
    run('do mixertab copy 0', 'wait 300')
    rigdb = {r['id']: r['db'] for m in lr.get('/state')['members'] for r in m['rig']}
    copied = sends_of(owner)
    check('Copy from the Main mix makes each send the channel\'s Main mix level', all(abs(copied[i] - rigdb[i]) < 0.05 for i in copied if i in rigdb))
    run('do mixertab undocopy', 'wait 300')
    check('Undo copy restores every send', all(abs(sends_of(owner)[i] - before[i]) < 0.05 for i in before))
    check('Cmd Z is taken on the Mixes tab (it says where undo is)', run('do mixertab key cmd + z'))

    # pan, the two mutes and the limiter (Design/04 1.4.1 to 1.6): a picture of each, at the wide width
    ids4 = [x['id'] for x in dump()['strips'] if x['visible'] and x['id'] > 0]
    set_states(owner, ids4)
    before_ids = {m['id'] for m in lr.get('/state')['members']}
    lr.cmd(a='plainMember', wait=0.6)
    S = next(m['id'] for m in lr.get('/state')['members'] if m['id'] not in before_ids)
    was_output = next(m for m in lr.get('/state')['members'] if m['id'] == owner)['mix']['output']
    lr.cmd(a='mixOutput', owner=owner, code=next(o['code'] for o in lr.get('/state')['outputs'] if o['code'] >= 1000))   # (a mix that plays somewhere: its limiter works)
    lr.studio('signal', member=S, mode='sine', level=1.5, frequency=440, period=1, delay=0, wait=0.3)
    run('do mixertab mix %d' % owner, 'do mixertab fader %d 0' % S, 'do mixertab fader mix 0', 'wait 300', 'do mixertab select none', 'wait 1500', 'shot %s/mixes-pan-mute-1440.png' % OUT)
    d = dump()
    run('do engine dump %s/engine-lim.json' % DRIVE)
    e = json.load(open(DRIVE + '/engine-lim.json'))
    print('      the shown mix: %s, its Mix level %s' % (owner, d['master']['fader']))
    print('      limiters with S loud: %s; S in the shown mix: %s' % ([(m['owner'], round(m['limiterDb'], 1)) for m in e['mixes']],
          [x for m in e['mixes'] if m['owner'] == owner for x in m['sends'] if x['id'] == S]))
    states_check(d, '1440, a player\'s mix, every mute state, two pans, too loud', d['stripWidth'])
    check('1440: the pinned strip reads "Too loud: / lower Mix level" over a lit Lim (%r, %r)' % (d['master']['note'], d['master']['light']),
          d['master']['note'] == 'Too loud:|lower Mix level' and d['master']['light'] == 'Lim:lit')
    check('...and the mix button has its ring (%s)' % [b['name'] for b in d['mixButtons'] if b['dot']], any(b['id'] == owner and b['dot'] for b in d['mixButtons']))
    top = min(x['noteRect']['y'] for x in d['strips'] if x['visible']) - 8
    first = [x for x in d['strips'] if x['visible']]
    crop(OUT + '/mixes-pan-mute-1440.png', OUT + '/mixes-mute-states-closeup.png',
         dict(x=0, y=top, w=first[4]['rect']['x'] + first[4]['rect']['w'], h=first[0]['faderRect']['y'] + 60 - top), 1440)
    crop(OUT + '/mixes-pan-mute-1440.png', OUT + '/mixes-too-loud-closeup.png',
         dict(x=d['master']['rect']['x'] - 8, y=top, w=d['master']['rect']['w'] + 8, h=first[0]['faderRect']['y'] + 60 - top), 1440)
    # the fader takes the height: no empty band above the notes at 1440 (the advocate's final pass)
    sr = first[0]
    gap = sr['noteRect']['y'] - min(x['rect']['y'] for x in d['strips'] if x['visible'])
    print('      1440: the note row starts %d px below the strip top; the fader is %d px long' % (gap, sr['faderRect']['h']))
    check('1440: the fader takes the height: longer than the old 500 px cap, and no empty band of more than 30 px above the notes (%d px, fader %d)' % (gap, sr['faderRect']['h']),
          sr['faderRect']['h'] > 500 and gap <= 30)

    # Lim lit without the words: an orange outline (the advocate's final pass); the top bar's Lim follows the same rule
    for level in (0.75, 0.85, 1.0, 1.1):
        lr.studio('signal', member=S, mode='sine', level=level, frequency=440, period=1, delay=0, wait=0.3)
        time.sleep(4.0)
        run('do engine dump %s/engine-lim.json' % DRIVE)
        lim = next(m for m in json.load(open(DRIVE + '/engine-lim.json'))['mixes'] if m['owner'] == owner)['limiterDb']
        if 0.6 < lim < 2.5: break
    run('wait 300', 'shot %s/mixes-lim-outline-1440.png' % OUT)
    d = dump()
    print('      a little limiting: %.1f dB; Lim %r, words %r' % (lim, d['master']['light'], d['master']['note']))
    if 0.6 < lim < 2.5:
        check('1440: a little limiting: Lim an outline, no words, no ring (%r, %r)' % (d['master']['light'], d['master']['note']),
              d['master']['light'] == 'Lim:outline' and d['master']['note'] == '' and not any(b['id'] == owner and b['dot'] for b in d['mixButtons']))
    crop(OUT + '/mixes-lim-outline-1440.png', OUT + '/mixes-lim-outline-closeup.png',
         dict(x=d['master']['rect']['x'] - 8, y=top, w=d['master']['rect']['w'] + 8, h=first[0]['faderRect']['y'] + 60 - top), 1440)
    crop(OUT + '/mixes-lim-outline-1440.png', OUT + '/topbar-lim-closeup.png', dict(x=880, y=0, w=560, h=36), 1440)
    lr.studio('signal', member=S, mode='off', wait=0.2)

    # the meter before the fader: three channels playing, one at the bottom, one muted in this mix, one at -20
    more = []
    for _ in range(2):
        known = {m['id'] for m in lr.get('/state')['members']}
        lr.cmd(a='plainMember', wait=0.6)
        more.append(next(m['id'] for m in lr.get('/state')['members'] if m['id'] not in known))
    trio = [S] + more
    for t in trio:
        lr.studio('signal', member=t, mode='sine', level=0.25, frequency=440, period=1, delay=0, wait=0.2)
    run('do mixertab mix %d' % owner, 'wait 300', 'do mixertab fader %d -60' % trio[0], 'do mixertab fader %d 0' % trio[1], 'do mixertab mute %d' % trio[1],
        'do mixertab fader %d -20' % trio[2], 'do mixertab select none', 'wait 1200', 'shot %s/mixes-prefader-1440.png' % OUT)
    d = dump()
    tri = [next(x for x in d['strips'] if x['id'] == t) for t in trio]
    print('      before the fader: %s' % [(x['name'], round(x['meterLevel'], 3), x['meterDim'], x['note']) for x in tri])
    check('the three playing channels all move their meters, before the fader (%s)' % [round(x['meterLevel'], 3) for x in tri], all(x['meterLevel'] > 0.02 for x in tri))
    check('...at the bottom: dimmed; muted here: dimmed with its note; at -20: full strength (%s)' % [(x['meterDim'], x['note']) for x in tri],
          tri[0]['meterDim'] and tri[1]['meterDim'] and tri[1]['note'] == 'Muted in|this mix' and not tri[2]['meterDim'])
    x0 = min(x['rect']['x'] for x in tri); x1 = max(x['rect']['x'] + x['rect']['w'] for x in tri)
    crop(OUT + '/mixes-prefader-1440.png', OUT + '/mixes-prefader-closeup.png', dict(x=x0, y=top, w=x1 - x0, h=tri[0]['faderRect']['y'] + tri[0]['faderRect']['h'] + 30 - top), 1440)
    for t in trio:
        lr.studio('signal', member=t, mode='off', wait=0.1)
    run('do mixertab mute %d' % trio[1])
    for t in more:
        lr.cmd(a='removeMember', owner=t, save=False, wait=0.4)

    # the unlit M's menu over a channel muted for everyone (a popup is not in a window picture: its items from the dump)
    lr.cmd(a='mute', id=ids4[1], on=True, wait=0.4)
    run('do mixertab mix %d' % owner, 'wait 200', 'do engine sendmute %d %d off' % (owner, ids4[1]), 'wait 200', 'do mixertab mute %d' % ids4[1], 'wait 300', 'shot %s/mixes-m-menu-1440.png' % OUT)
    d = dump()
    print('      the M menu: %s' % d['muteMenuItems'])
    check('the unlit M over a channel muted for everyone opens its two items (%s)' % d['muteMenuItems'],
          d['muteMenuItems'] == ['Unmute for everyone (on the Stage)', "Also mute in %s's mix" % next(b['name'] for b in d['mixButtons'] if b['id'] == owner)])
    run('do mixertab mutemenu %d 0' % ids4[1])
    lr.cmd(a='mute', id=ids4[1], on=False, wait=0.3)

    # pan "off": the mix on one output, the reason once in the band
    single = next((o['code'] for o in lr.get('/state')['outputs'] if o['code'] < 1000), None)
    if single is not None:
        lr.cmd(a='mixOutput', owner=owner, code=single, wait=0.5)
        run('do mixertab mix %d' % owner, 'do mixertab select none', 'wait 500', 'shot %s/mixes-pan-off-1440.png' % OUT)
        d = dump()
        check('one output: pans "off", the band says why (%r)' % d['panOffLine'], d['panOffLine'] == 'One output: pan is off · choose a pair in Hears through'
              and all(x['panShown'] == 'off' for x in d['strips'] if x['visible'] and x['hasPan']))
    lr.cmd(a='mixOutput', owner=owner, code=was_output, wait=0.3)

    # the one-time line on the first Main mix pan
    run('do mixertab mix 0', 'do mixertab forgethint', 'wait 200', 'do mixertab pandrag %d -20' % ids4[0], 'wait 300', 'do mixertab select none', 'wait 200', 'shot %s/mixes-first-pan-1440.png' % OUT)
    d = dump()
    check('the first Main mix pan: the one-time line in the band (%r)' % d['hint'], d['hint'].startswith('Pan in the Main mix also sets where'))
    run('do mixertab pandouble %d' % ids4[0])

    # "Muted in your mix" on the player's own Stage marker
    run('do mixertab mix %d' % owner, 'wait 300')
    own_id = next((x['id'] for x in dump()['strips'] if x['visible'] and x['tag'] == 'own' and not x['standby']), None)
    if own_id is not None:
        was_here = next(x for x in dump()['strips'] if x['id'] == own_id)['letters'] == 'M:on'
        lr.cmd(a='input', id=own_id, ch=0, wait=0.4)
        run('do engine sendmute %d %d on' % (owner, own_id), 'wait 300', 'do tab stage', 'wait 800', 'shot %s/stage-muted-in-your-mix-1440.png' % OUT)
        f = DRIVE + '/stage.json'; run('do stagetab dump ' + f); st = json.load(open(f))
        row = next(r for m in st['markers'] for r in m['rows'] if r['id'] == own_id)
        check('"Muted in your mix" on the player\'s Stage marker (%r)' % row['line'], row['line'] == 'Muted in your mix')
        run('do tab mixer', 'wait 300', 'do engine sendmute %d %d %s' % (owner, own_id, 'on' if was_here else 'off'))
        lr.cmd(a='input', id=own_id, ch=-1, wait=0.3)
    lr.cmd(a='removeMember', owner=S, save=False, wait=0.5)
    lr.cmd(a='mixOutput', owner=owner, code=was_output)
    run('do mixertab mix 0', 'do engine pan %d -0.3' % ids4[0], 'do engine pan %d 1' % ids4[1], 'do mixertab select none', 'wait 500', 'shot %s/mixes-main-pan-1440.png' % OUT)
    states_check(dump(), '1440, the Main mix with pans and a mute for everyone', dump()['stripWidth'])
    run('do engine pan %d 0' % ids4[0], 'do engine pan %d 0' % ids4[1])
    clear_states(owner, ids4)
    run('do mixertab mix %d' % owner, 'wait 300')
    run('do mixertab mix 0', 'wait 200')
    check('More me is off in the Main mix', dump()['moreMe'] is None)

    # the keyboard: Left/Right choose a channel, Up/Down nudge it, Return types; M is not a key here any more
    lr.cmd(a='scene', n=-1); lr.cmd(a='scene', n=-1); lr.cmd(a='scene', n=0)   # (a setlist, so the arrows would step it if they could)
    run('do mixertab select none', 'wait 300')
    scene = dump()['scene']
    check('Right is taken by the window on the Mixes tab', run('do mixertab windowkey cursor right'))
    check('Right selects the first channel', dump()['selected'] == ids[0])
    run('do mixertab windowkey cursor right', 'do mixertab windowkey cursor right', 'do mixertab windowkey cursor left')
    d = dump()
    check('Right, Right, Left selects the second channel', d['selected'] == ids[1])
    check('the arrows did not step the setlist (%s, %s)' % (scene, d['scene']), d['scene'] == scene)
    for _ in range(12): run('do mixertab windowkey cursor right')
    d = dump()
    shown = [x['id'] for x in d['strips'] if x['visible']]   # (the Keys player added above is in the band now)
    check('in the Main mix Right stops before the hidden Song strip, on the last shown channel (%s, %s)' % (d['selected'], shown[-1:]), d['selected'] != -2 and d['selected'] == shown[-1])
    run('do mixertab select %d' % ids[1])
    start_db = rig_of(ids[1])['db']
    run('do mixertab windowkey cursor up', 'do mixertab windowkey cursor up', 'do mixertab windowkey shift + cursor down')
    check('Up, Up, Shift-Down nudges +0.9 dB', abs(rig_of(ids[1])['db'] - start_db - 0.9) < 0.05)
    run('do mixertab fader %d %.1f' % (ids[1], start_db))
    was = rig_of(ids[1])['muted']
    run('do mixertab windowkey M', 'wait 200')
    check('M does not mute on the Mixes tab (its one home is the Stage marker)', rig_of(ids[1])['muted'] == was)
    run('do mixertab mix %d' % owner, 'wait 200')
    run('do mixertab windowkey return', 'wait 300', 'shot %s/mixes-typing.png' % OUT)
    run('do mixertab mix 0', 'wait 200')

    # folding a group into one summary strip, the same width as the others, no M
    run('do mixertab fold %d on' % owner, 'wait 400', 'shot %s/mixes-folded.png' % OUT)
    d = dump()
    summary = next((x for x in d['summaries'] if x['group'] == owner), None)
    check('a folded group has one summary strip', summary is not None and not any(s['id'] in own for s in d['strips']))
    check('it says how many channels (%s)' % (summary and summary['sub']), summary is not None and summary['sub'] == '%d ch' % len(own))
    check('it is the width of the other strips, with a meter, no fader and no M (%s)' % str(summary and (summary['rect']['w'], summary['letters'])),
          summary is not None and summary['rect']['w'] == d['stripWidth'] and summary['meter'] and summary['fader'] is None and summary['letters'] == '')
    check('the folded group\'s head is marked folded', any(h['group'] == owner and h['folded'] for h in d['heads']))
    width_check(d, '1440, Main mix with a group folded')
    run('do mixertab fold %d off' % owner, 'wait 300')
    check('unfolded again: no summaries and every channel back', not dump()['summaries'])
    for extra in sys.argv[1:]:
        run(*extra.split(';'))
finally:
    lr.stop()

# --- the strip width at 1440 and 1240: 3, 11, 17 and 18 strips
width_sweep(1440, 900, {11: 'mixes-4-players-1440.png', 17: 'mixes-17-strips-1440.png'})
width_sweep(1240, 760, {17: 'mixes-8-players-1240.png', 18: 'mixes-18-strips-1240-scrolls.png'})

# --- an output that is not on the device, at 1240 with eight players: Hears through never cuts a word
#     ("Outputs 81-82" alone, in orange, when the whole does not fit; the band's warning carries "(unavailable)" whole)
lr.made_up_band()
session = lr.session_text()
session = re.sub(r'(<Member\b[^>]*?)\smixOutput="[^"]*"', r'\1', session, count=1)
session = re.sub(r'<Member\b', '<Member mixOutput="1040"', session, count=1)
lr.write_session(session)
start_copy(args=('--size', '1240', '760'))
try:
    time.sleep(3)
    first = lr.get('/state')['members'][0]['id']
    while len(lr.get('/state')['members']) < 8: lr.cmd(a='addMember', type='Guitar', wait=0.5)
    run('do mixertab mix %d' % first, 'do mixertab select none', 'wait 600', 'shot %s/mixes-unavailable-1240.png' % OUT)
    d = dump()
    print('      a missing output:', repr(d['outputText']), '| shown', repr(d['outputShown']), '| warning', repr(d['warning']), '| width', d['outputRect']['w'])
    check('a missing output at 1240, eight players: Hears through shows its whole text or the output alone, in orange, no word cut (%r, %r, cut %s, warn %s)' % (d['outputText'], d['outputShown'], d['outputCut'], d['outputWarn']),
          '(unavailable)' in d['outputText'] and not d['outputCut'] and d['outputWarn'] and d['outputShown'] in (d['outputText'], d['outputText'].replace(' (unavailable)', '')))
    check('...and the header band\'s warning carries "(unavailable)" whole (%r)' % d['warning'], d['warning'].endswith('(unavailable)'))
    width_check(d, '1240, eight players, a missing output')
finally:
    lr.stop()

# --- no players: the empty state
lr.made_up_band()
session = lr.session_text()
session = re.sub(r'<Member\b.*?</Member>\s*', '', session, flags=re.S)
session = re.sub(r'<Member\b[^>]*/>\s*', '', session)
lr.write_session(session)
start_copy(wait_for_band=False)
try:
    time.sleep(2)
    run('do mixertab mix 0', 'wait 600', 'shot %s/mixes-empty.png' % OUT)
    d = dump()
    check('the empty state shows with no players', d['empty'] and len(d['strips']) == 0)
    check('...the toolbar\'s Output still works there (%r)' % d['outputText'], d['outputCaption'] == 'Output' and d['outputText'] != '')
finally:
    lr.stop()

for _ in range(20):
    out = subprocess.run(['ps', '-axo', 'pid,command'], capture_output=True, text=True).stdout
    left = [l for l in out.splitlines() if l.strip().split(' ', 1)[-1].startswith(lr.APP)]   # (the copy's own command line, not a shell that names it)
    if not left: break
    time.sleep(0.5)
check('no test copy is left running %r' % left, not left)
print('failures:', len(failures))
sys.exit(1 if failures else 0)
