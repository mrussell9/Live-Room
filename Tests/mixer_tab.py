# The Mixes tab (redesign stages 2 and 3b, one home per setting; the code keeps MixerPanel and `do mixertab`): what
# Tests/mixer_shots.py does not cover. Its name on screen (tab, View menu, help), the tab and Cmd 2 always opening on the
# Main mix, phone commands showing on the strips and the toolbar, a Mixes change showing in /state, the toolbar's Output /
# Hears through and Hears the click (dimmed while the band click is off), the output warnings, "muted for everyone" as a
# link to the Stage, no pinned strip or Song strip in the Main mix, the strip width formula, keys G and I gone,
# pan (drag, Shift, the centre, double-click, Option-click, scroll, typing, Option-Left / Right, off on one output, the
# one-time line), M (mute in this mix, key M, its menu over a channel muted for everyone, both mutes), the state notes,
# the meter before the fader in a player's mix, Lim and "Too loud: lower Mix level" with the dot on the mix button,
# "Muted in your mix" on the Stage marker,
# removing players while the tab shows them, typing and Escape, More me, Copy mix and the Song send across a restart.
# Silent test copy, its own data folder (Tests/lr.py); never the real app. Drives the panel through `do mixertab ...`
# (Source/Studio/StudioTest.cpp).
#   python3 Tests/mixer_tab.py
import json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-tab'
failures = []

def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok: failures.append(what)

def start_copy():
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False)
    time.sleep(3)

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    # (written whole, then renamed into place: the driver polls for run.txt and must never read it half-written)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        # (the driver rewrites done.txt on every idle tick, so it only means "finished" once it has taken run.txt)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def dump():
    f = DRIVE + '/mixer.json'
    if os.path.exists(f): os.remove(f)
    run('do mixertab dump ' + f)
    return json.load(open(f))

def state():
    time.sleep(0.3)   # (the copy rebuilds /state ten times a second)
    return lr.get('/state')

def member(o): return next((m for m in state()['members'] if m['id'] == o), None)
def rig(i): return next(r for m in state()['members'] for r in m['rig'] if r['id'] == i)
def sends(o): return {x['id']: x['db'] for x in member(o)['mix']['sends']}
def strip(d, i): return next(s for s in d['strips'] if s['id'] == i)
def width_wanted(d):
    """the strip width the spec gives for what this dump shows: clamp (floor (A / n), 64, 160)"""
    shown = [s for s in d['strips'] + d['summaries'] if s['visible']]
    groups = len(d['heads'])
    A = d['viewWidth'] - d['groupGap'] * groups   # (the 4 px gutter after each group)
    return max(64, min(160, A // len(shown))), len(shown), A
def alive(pid):
    out = subprocess.run(['ps', '-p', str(pid), '-o', 'stat='], capture_output=True, text=True).stdout.strip()
    return out != '' and not out.startswith('Z')   # (a stopped copy that has not been reaped yet is not alive)
def near(a, b, t=0.06): return a is not None and b is not None and abs(a - b) < t

def pid_of_copy():
    return int(open(lr.WORK + '/pid').read())

lr.made_up_band()
start_copy()
pid = pid_of_copy()
try:
    run('do mixertab mix 0', 'wait 500')
    d = dump()
    people = [b for b in d['mixButtons'] if b['id'] != 0]
    original = {m['id'] for m in state()['members']}   # (the band's own players are never removed: the drummer is needed to restart)
    check('the band has at least two players (%d)' % len(people), len(people) >= 2)
    A, B = people[0]['id'], people[1]['id']
    ids = [s['id'] for s in d['strips'] if s['id'] > 0]
    chan = ids[0]

    # --- its name: "Mixes" on the tab, in the View menu (Cmd 2) and in Record take's help; "Song mixer" keeps its name
    run('do mixertab windowdump %s/window.json' % DRIVE)
    win = json.load(open(DRIVE + '/window.json'))
    view = win['menus']['View']; everything = [i for items in win['menus'].values() for i in items]
    print('      tabs:', [(t['text'], t['tooltip']) for t in win['tabs']], ' View:', view[:4])
    check('the tab reads "Mixes", shown, its tooltip names the Main mix and Cmd-2', [t['text'] for t in win['tabs']] == ['Stage', 'Mixes', 'Studio'] and win['tabs'][1]['on']
          and win['tabs'][1]['tooltip'] == "The Main mix, and each player's own mix (Cmd-2)")
    check('View > Mixes, with its key (%s)' % view[1], view[1].startswith('Mixes |') and '2' in view[1])
    check('no menu item says "Mixer"; "Song mixer" stays (%s)' % [i for i in everything if 'ixer' in i], not any('Mixer' in i for i in everything) and any(i.startswith('Song mixer') for i in everything))
    check('View has no Send overview or strip width (the Studio\'s Inspector, key I, is allowed) (%s)' % view, not any(i.split(' | ')[0] in ('Send overview', 'Wide', 'Narrow', 'Strip width') for i in view))

    # --- the beginner-advocate's pass (2026-12-08): own channels read "own", the playback group is headed "Song", nothing cut
    run('do mixertab mix %d' % A, 'wait 400')
    dm = dump()
    mine = [s for s in dm['strips'] if s['visible'] and s['tag'] == 'own']
    check('in a player\'s mix their own channels\' player line is "own" (or "standby own" / "standby"), never their name (%s)' % sorted({s['plateLine'] for s in mine}),
          mine and all(s['plateLine'] in ('own', 'standby own', 'standby') for s in mine))
    check('...no player line cut (%s)' % [s['plateLine'] for s in dm['strips'] if s['visible'] and s['plateLineCut']], not any(s['plateLineCut'] for s in dm['strips'] if s['visible']))
    check('...the playback group is headed "Song" (%s)' % [h['name'] for h in dm['heads']], [h['name'] for h in dm['heads'] if h['group'] == -3] == ['Song'])
    check('...no head cut (%s)' % [h['lines'] for h in dm['heads']], not any(h['cut'] for h in dm['heads']))
    check('...Hears through shows no cut word (%r of %r)' % (dm['outputShown'], dm['outputText']), not dm['outputCut'])
    run('do mixertab mix 0', 'wait 300')

    # --- Record take's song menu: captioned "Song" (owner's review, 2026-12-08: it was "Into"), and its New song field says what it is
    rb = win['recordBand']
    print('      Record take:', rb)
    check('Record take\'s song menu is captioned "Song", whole, left of the menu (%r, fits %s)' % (rb['caption'], rb['captionFits']),
          rb['caption'] == 'Song' and rb['captionFits'] and rb['captionRect']['x'] + rb['captionRect']['w'] <= rb['songRect']['x'])
    check('...its help says it is the song the take is recorded into (%r)' % rb['songHelp'], rb['songHelp'].startswith('Record take records into this song'))
    check('...no "Into" anywhere in it', 'Into' not in json.dumps(rb))
    run('do mixertab newsongfield open', 'wait 300', 'do mixertab windowdump %s/window.json' % DRIVE)
    rb = json.load(open(DRIVE + '/window.json'))['recordBand']
    check('New song...\'s field shows "New song\'s name" when empty and says Record take records into it (%r, %r)' % (rb.get('fieldHint'), rb.get('fieldTooltip')),
          rb.get('fieldHint') == "New song's name" and rb.get('fieldTooltip', '').startswith('Record take records into this song'))
    run('do mixertab newsongfield close', 'wait 300', 'do mixertab windowdump %s/window.json' % DRIVE)
    check('...Escape closes it, no song made', 'fieldHint' not in json.load(open(DRIVE + '/window.json'))['recordBand'])

    # --- the Main mix: no pinned strip, no Song strip, no letters, no sections; the toolbar's Output, no Hears the click
    check('the Main mix has no pinned strip (%s)' % d['pinned'], d['pinned'] == 'none' and 'master' not in d)
    check('...no Song strip shown (%s)' % [(s['name'], s['visible']) for s in d['strips'] if s['id'] == -2], not any(s['visible'] for s in d['strips'] if s['id'] == -2))
    check('...no strip has a letter or a section', all(s['letters'] == '' and s['sections'] == [] for s in d['strips']))
    check('...the toolbar reads Output, with the room\'s output (%r, %r)' % (d['outputCaption'], d['outputText']), d['outputCaption'] == 'Output' and d['outputText'] != '')
    check('...and has no Hears the click', 'clickTick' not in d and not run('do mixertab clicktick'))
    w, n, Aw = width_wanted(d)
    check('...every strip is the width the formula gives (%s for %d strips in %d px: %s)' % (w, n, Aw, sorted({s['rect']['w'] for s in d['strips'] if s['visible']})),
          d['stripWidth'] == w and all(s['rect']['w'] == w for s in d['strips'] + d['summaries'] if s['visible']))
    check('...G and I are not the tab\'s keys any more', not run('do mixertab key G') and not run('do mixertab key I'))
    was_muted = rig(chan)['muted']
    run('do mixertab select %d' % chan, 'do mixertab key M', 'wait 200')
    dk = dump()
    check('...M in the Main mix mutes nothing and says where the mute for everyone is (%r)' % dk['said'],
          rig(chan)['muted'] == was_muted and dk['said'] == "In the Main mix, M on the player's Stage marker mutes for everyone.")
    run('do mixertab select none')

    # --- the tab button and Cmd 2 always show the Main mix, even after a player's mix
    run('do mixertab mix %d' % A, 'wait 300', 'do tab stage', 'wait 200', 'do tab mixer', 'wait 300')
    check('the tab opens on the Main mix after a player\'s mix was shown (%s)' % dump()['mix'], dump()['mix'] == 0)
    run('do mixertab mix %d' % A, 'wait 300', 'do tab stage', 'wait 200', 'do stagetab windowkey command + 2', 'wait 300')
    check('...and so does Cmd 2 (%s)' % dump()['mix'], dump()['mix'] == 0)
    run('do mixertab mix %d' % A, 'wait 300', 'do mixertab windowkey command + 2', 'wait 300')
    check('...even from that player\'s mix on the Mixes tab (%s)' % dump()['mix'], dump()['mix'] == 0)

    # --- phone to Mac
    lr.cmd(a='volume', id=chan, db=-17)
    time.sleep(0.5)
    check('volume: the Main mix strip shows -17 within 0.5 s', near(strip(dump(), chan)['fader'], -17))
    lr.cmd(a='mute', id=chan, on=True)
    time.sleep(0.5)
    sc = strip(dump(), chan)
    check('mute: the Main mix strip says "Muted for / everyone ›" in its note, as a link, within 0.5 s; the plate keeps the player (%r, %s, %r)' % (sc['note'], sc['noteLink'], sc['sub']),
          sc['note'] == 'Muted for|everyone ›' and sc['noteLink'] and sc['quiet'] and 'muted' not in sc['sub'] and not sc['subLink'])
    check('...and its fader\'s help names the Stage marker\'s M (%r)' % sc['faderHelp'], 'muted for everyone' in sc['faderHelp'] and "marker on the Stage" in sc['faderHelp'])
    run('do mixertab mix %d' % A, 'wait 300')
    sc = strip(dump(), chan)
    check('...the same in a player\'s mix (%r, %s, %r)' % (sc['note'], sc['noteLink'], sc['sub']), sc['note'] == 'Muted for|everyone ›' and sc['noteLink'] and 'muted' not in sc['sub'])
    run('do mixertab mutedlink %d' % chan, 'wait 500')
    run('do mixertab windowdump %s/window.json' % DRIVE)
    tabs = json.load(open(DRIVE + '/window.json'))['tabs']
    f = DRIVE + '/stage.json'
    run('do stagetab dump ' + f)
    st = json.load(open(f))
    check('a click on the "Muted for everyone ›" note shows the Stage with that instrument selected (%s, %s)' % ([t['on'] for t in tabs], st['selected']), tabs[0]['on'] and st['selected'] == chan)
    check('...and changes nothing: it is still muted', rig(chan)['muted'])
    lr.cmd(a='mute', id=chan, on=False); lr.cmd(a='volume', id=chan, db=0)
    run('do mixertab mix 0', 'wait 300')
    sc = strip(dump(), chan)
    check('unmuted: no note, no link (%r, %r, %s)' % (sc['note'], sc['sub'], sc['subLink']), sc['note'] == '' and 'muted' not in sc['sub'] and not sc['subLink'])

    run('do mixertab mix %d' % A, 'wait 500')
    lr.cmd(a='send', owner=A, id=chan, db=-23)
    time.sleep(0.5)
    check('send: the strip in the player\'s mix shows -23', near(strip(dump(), chan)['fader'], -23))
    lr.cmd(a='mixLevel', owner=A, db=-8)
    time.sleep(0.5)
    mf = dump()['master']['fader']
    check('mixLevel: the pinned strip shows -8 within 0.5 s (%s)' % mf, near(mf, -8))
    d = dump()
    check('a player\'s pinned strip is the mix level only: no sections (%s)' % d['master']['sections'], d['pinned'] == 'mix' and d['master']['sections'] == [])
    was_click = member(A)['mix']['click']
    lr.cmd(a='mixClick', owner=A, on=not was_click)
    time.sleep(0.5)
    ct = dump()['clickTick']
    check('mixClick: Hears the click in the toolbar follows (on=%s, wanted %s)' % (ct['on'], not was_click), ct['on'] == (not was_click))
    lr.cmd(a='mixClick', owner=A, on=was_click)
    time.sleep(0.3)
    run('do mixertab clicktick', 'wait 300')
    check('Hears the click, ticked here, sets the mix\'s click (%s -> %s)' % (was_click, member(A)['mix']['click']), member(A)['mix']['click'] == (not was_click))
    run('do mixertab clicktick', 'wait 300')
    check('...and back', member(A)['mix']['click'] == was_click)
    band_click = lr.get('/state').get('click')
    ct = dump()['clickTick']
    print('      band click:', band_click, ' tick:', ct)
    check('with the band click off, Hears the click is dimmed, with no "(click is off: K)" after it (%r, %s)' % (ct['text'], ct['dimmed']), ct['dimmed'] and ct['text'] == 'Hears the click')
    check('...its help says how to turn the click on (%r)' % ct['help'], "press K to turn it on" in ct['help'])
    run('do mixertab windowkey K', 'wait 400')
    ct = dump()['clickTick']
    check('K turns the band click on: no longer dimmed (%r, %s)' % (ct['text'], ct['dimmed']), not ct['dimmed'] and ct['text'] == 'Hears the click')
    run('do mixertab windowkey K', 'wait 400')
    check('...K again: dimmed again', dump()['clickTick']['dimmed'])
    # a phone mix change must not touch another player's mix or the channel's Main mix level
    check('phone changes to A\'s mix left B\'s send and the Main mix level alone', near(sends(B)[chan], 0.0, 30) and near(rig(chan)['db'], 0.0))
    lr.cmd(a='mixLevel', owner=A, db=0)

    outs = [o['code'] for o in lr.get('/state')['outputs']]
    check('the test copy offers at least two outputs (%s)' % outs, len(outs) >= 2)
    o1 = outs[0]
    lr.cmd(a='mixOutput', owner=A, code=o1)
    time.sleep(0.5)
    d = dump()
    check('mixOutput: the toolbar\'s Hears through shows the new output (%r)' % d['outputText'],
          d['outputCaption'] == 'Hears through' and d['outputText'] != '' and d['outputText'] != 'No headphones chosen' and member(A)['mix']['output'] == o1)
    # one home for where a mix plays: the toolbar (and the warning when something is wrong); not the header sentence, not the Mix strip
    check('...and only there: not in the header\'s facts (%r), not under the Mix strip\'s name (%r)' % (d['facts'], d['master']['sub']),
          d['outputText'] not in d['facts'] and 'Output' not in d['facts'] and d['outputText'] not in d['master']['sub'] and 'Output' not in d['master']['sub'] and d['master']['sub'] == 'Level')

    # --- the warnings
    lr.cmd(a='mixOutput', owner=A, code=-1)
    time.sleep(0.5)
    d = dump()
    nameA = member(A)['name']
    check('output -1: the band warns "No headphones chosen: %s hears nothing" (%r)' % (nameA, d['warning']), d['warning'] == 'No headphones chosen: %s hears nothing' % nameA)
    check('...the toolbar reads "No headphones chosen", in orange (%r, %s)' % (d['outputText'], d['outputWarn']), d['outputText'] == 'No headphones chosen' and d['outputWarn'])
    run('do mixertab output %d' % o1, 'wait 300')
    d = dump()
    check('choosing an output in the toolbar sets the mix\'s output, and the toolbar no longer says no headphones (%s, %r, %r)' % (member(A)['mix']['output'], d['outputText'], d['warning']),
          member(A)['mix']['output'] == o1 and d['outputText'] != 'No headphones chosen' and 'hears nothing' not in d['warning'])
    run('do mixertab mix 0', 'wait 300')
    d = dump()
    main_text = d['outputText']
    run('do mixertab output off', 'wait 300')
    d = dump()
    check('the Main mix\'s Output off: "Off", orange, the band says the room hears nothing (%r, %r)' % (d['outputText'], d['warning']), d['outputText'] == 'Off' and d['outputWarn'] and d['warning'] == 'Off: the room hears nothing')
    run('do mixertab output %d' % outs[-1], 'wait 300')
    d = dump()
    check('the Main mix header\'s facts begin "What the room hears" and do not name the output (%r, output %r)' % (d['facts'], d['outputText']),
          d['facts'].startswith('What the room hears') and d['outputText'] not in d['facts'] and 'Output' not in d['facts'])
    check('...and an output chosen there shows (%r)' % dump()['outputText'], dump()['outputText'] not in ('Off', ''))
    lr.cmd(a='mixOutput', owner=A, code=-1)
    run('do mixertab mix %d' % A, 'wait 300')
    lr.cmd(a='mixOutput', owner=A, code=o1)
    lr.cmd(a='mixOutput', owner=B, code=o1)
    time.sleep(0.5)
    d = dump()
    nameB = member(B)['name']
    run('do mixertab openoutput', 'wait 400')
    menu = dump()['outputMenu']
    run('do mixertab closemenu', 'wait 300')
    print('      output menu:', menu)
    check('the output menu says who plays where, and marks a single output "same sound in both ears" (%s)' % menu,
          any(nameB in i and ' | ' in i for i in menu) and '# One output: same sound in both ears' in menu)
    check('two mixes on one output: A\'s mix says it shares it (%r)' % d['warning'], d['warning'].startswith('Shares') and nameB in d['warning'])
    run('do mixertab mix %d' % B, 'wait 400')
    d = dump()
    check('and B\'s mix says so too (%r)' % d['warning'], d['warning'].startswith('Shares') and member(A)['name'] in d['warning'])
    lr.cmd(a='mixOutput', owner=B, code=outs[1])
    time.sleep(0.5)
    check('B moves to another output: the warning from B\'s mix clears of A', member(A)['name'] not in dump()['warning'])

    # --- Mac to phone
    run('do mixertab mix 0', 'do mixertab fader %d -14' % chan, 'wait 300')
    check('Mixes fader (Main mix) shows in /state (-14)', near(rig(chan)['db'], -14))
    run('do mixertab fader %d 0' % chan)
    run('do mixertab mix %d' % A, 'do mixertab fader mix -9', 'wait 300')
    check('Mixes pinned fader shows in /state as mix.db (-9)', near(member(A)['mix']['db'], -9))
    run('do mixertab fader mix 0')
    run('do mixertab fader %d -31' % chan, 'wait 300')
    check('Mixes send shows in /state (-31)', near(sends(A)[chan], -31))
    run('do mixertab fader %d 0' % chan)

    # --- a standby instrument's level: the Mixes tab is its one home, so its fader sets and keeps it (drawn dimmed),
    #     in the Main mix and in a player's mix, and it is what is heard when the instrument goes live
    sb_owner, sb = next(((m['id'], r['id']) for m in state()['members'] for r in m['rig'] if not r['live'] and not r['mic']), (None, None))
    if sb is None:
        lr.cmd(a='addMember', type='Guitar', wait=0.6)
        time.sleep(1.5)
        g = [m for m in state()['members'] if m['id'] not in original][-1]
        run('do stagetab add 1 to %d' % g['id'], 'wait 500')
        sb_owner, sb = next(((m['id'], r['id']) for m in state()['members'] for r in m['rig'] if not r['live'] and not r['mic']), (None, None))
    check('an instrument on standby to try (%s of %s)' % (sb, sb_owner), sb is not None)
    live_one = next(r['id'] for r in member(sb_owner)['rig'] if r['live'] and not r['mic'])
    run('do mixertab mix 0', 'wait 300', 'do mixertab fader %d -18' % sb, 'wait 300')
    st_ = strip(dump(), sb)
    check('Main mix: the standby strip\'s fader sets its level (-18: /state %s, strip %s), drawn dimmed (standby %s)' % (rig(sb)['db'], st_['fader'], st_['standby']),
          near(rig(sb)['db'], -18) and near(st_['fader'], -18) and st_['standby'] and not rig(sb)['live'])
    check('...its fader\'s help says the level is kept for when it goes live (%r)' % st_['faderHelp'], 'kept' in st_['faderHelp'] and 'goes live' in st_['faderHelp'])
    other = A if A != sb_owner else B
    run('do mixertab mix %d' % other, 'wait 300', 'do mixertab fader %d -27' % sb, 'wait 300')
    check('a player\'s mix: the standby strip\'s fader sets its send (-27: %s), dimmed' % sends(other).get(sb), near(sends(other).get(sb), -27) and strip(dump(), sb)['standby'])
    run('do mixertab select %d' % sb, 'do mixertab windowkey return', 'wait 300', 'type -29', 'editkey return', 'wait 300')
    check('...and a typed value on it is taken too (-29: %s)' % sends(other).get(sb), near(sends(other).get(sb), -29))
    lr.cmd(a='live', owner=sb_owner, id=sb, wait=0.6)
    run('do mixertab mix %d' % other, 'wait 300')
    st_ = strip(dump(), sb)
    check('made live (phone): the kept levels are the ones in use: Main mix %s, send %s, strip %s, not dimmed' % (rig(sb)['db'], sends(other).get(sb), st_['fader']),
          rig(sb)['live'] and near(rig(sb)['db'], -18) and near(sends(other).get(sb), -29) and near(st_['fader'], -29) and not st_['standby'])
    lr.cmd(a='live', owner=sb_owner, id=live_one, wait=0.6)
    run('do mixertab mix 0', 'do mixertab fader %d 0' % sb, 'do mixertab mix %d' % other, 'do mixertab fader %d 0' % sb, 'do mixertab mix 0', 'wait 300')
    check('...and back: the other instrument live again, the levels back at 0 (%s, %s)' % (rig(sb)['db'], sends(other).get(sb)), rig(live_one)['live'] and near(rig(sb)['db'], 0) and near(sends(other).get(sb), 0))

    # --- typing a value, then Escape
    run('do mixertab mix 0', 'do mixertab select %d' % chan, 'do mixertab fader %d -6' % chan, 'wait 200')
    before = rig(chan)['db']
    ok1 = run('do mixertab windowkey return', 'wait 300', 'type -40')
    ok2 = run('editkey escape')
    time.sleep(0.4)
    check('typing -40 then Escape leaves the level alone (%s -> %s)' % (before, rig(chan)['db']), ok1 and near(rig(chan)['db'], before))
    run('do mixertab fader %d 0' % chan)

    # --- More me there and back, the 6 dB cap
    run('do mixertab mix %d' % A, 'wait 300')
    own = [r['id'] for r in member(A)['rig']]
    base = sends(A); mm = dump()['moreMe']
    run('do mixertab moreme %.2f' % (mm + 4), 'wait 300')
    up = sends(A)
    check('More me +4 moves own sends by 4 and others by 0', all(near(up[i] - base[i], 4 if i in own else 0) for i in base))
    run('do mixertab moreme %.2f' % mm, 'wait 300')
    check('there and back restores every send', all(near(sends(A)[i], base[i]) for i in base))
    run('do mixertab moreme %.2f' % (mm + 20), 'wait 300')
    capped = sends(A)
    check('a change of 20 dB moves at most 6 (%s)' % [round(capped[i] - base[i], 2) for i in own], all(near(capped[i] - base[i], 6) for i in own))
    run('do mixertab moreme %.2f' % mm, 'wait 300')
    check('and back again', all(near(sends(A)[i], base[i]) for i in base))

    # --- Copy mix then Undo copy
    run('do mixertab fader %d -22' % chan, 'wait 200')
    snap = sends(A)
    run('do mixertab copy 0', 'wait 300')
    changed = sends(A)
    check('Copy from the Main mix changed something', any(not near(changed[i], snap[i]) for i in snap))
    run('do mixertab undocopy', 'wait 300')
    check('Undo copy restores every send', all(near(sends(A)[i], snap[i]) for i in snap))
    run('do mixertab fader %d 0' % chan)

    # ===== pan, mute in this mix, the meter before the fader, the limiter light (Design/04 1.4.1 to 1.4.5, 1.6; 2026-12-08) =====
    def edump():
        f = DRIVE + '/engine.json'
        if os.path.exists(f): os.remove(f)
        run('do engine dump ' + f)
        return json.load(open(f))
    def epan(i): return next(c for c in edump()['channels'] if c['id'] == i)['pan']
    def esend(o, i): return next(x for m in edump()['mixes'] if m['owner'] == o for x in m['sends'] if x['id'] == i)
    def elimit(o): return next(m for m in edump()['mixes'] if m['owner'] == o)['limiterDb']
    choices = [o['code'] for o in lr.get('/state')['outputs']]
    stereo = next(c for c in choices if c >= 1000); single = next((c for c in choices if c < 1000), None)
    lr.cmd(a='mixOutput', owner=A, code=stereo); lr.cmd(a='mixOutput', owner=B, code=stereo)
    run('do mixertab mix 0', 'do mixertab output %d' % stereo, 'do mixertab forgethint', 'do engine pan %d 0' % chan, 'wait 300')
    d = dump(); sc = strip(d, chan)
    shown = [s for s in d['strips'] if s['visible']]
    check('pan: every channel strip in the Main mix has a pan reading "Centre", none cut (%s)' % sorted({s['panShown'] for s in shown}),
          all(s['hasPan'] and s['panShown'] == 'Centre' and not s['panCut'] for s in shown))
    check('...one "Pan" caption, on the first strip only (%s)' % [s['id'] for s in shown if s['panCaption']], [s['panCaption'] for s in shown] == [True] + [False] * (len(shown) - 1))
    check('...no M in the Main mix (%s)' % sorted({s['letters'] for s in shown}), all(s['letters'] == '' for s in shown))
    check('...the Main mix meter reads after its fader (%s)' % sorted({s['meterSource'] for s in shown}), all(s['meterSource'] == 'level' and not s['meterFaderLine'] for s in shown))
    bar = sc['panRect']['w']
    run('do mixertab pandrag %d %d' % (chan, -(bar - 6) // 4), 'wait 300')
    p1 = epan(chan); d = dump(); sc = strip(d, chan)
    check('a drag a quarter of the bar\'s travel to the left pans the Main mix about L50 (%.2f, %r)' % (p1, sc['panShown']), near(p1, -0.5, 0.05) and sc['panShown'] == 'L%d' % round(-p1 * 100))
    check('...the Main mix pan only: no player\'s pan moved (%s)' % esend(A, chan)['pan'], esend(A, chan)['pan'] == 0)
    check('the first Main mix pan shows the one-time line in the band (%r)' % d['hint'], d['hint'].startswith('Pan in the Main mix also sets where') and d['hint'].endswith('takes play back.'))
    hints = os.path.join(lr.DATA, 'hints.xml')
    check('...and remembers it in the app\'s settings, not the band\'s session (%s, %s)' % (os.path.exists(hints), 'mainMixPan' in lr.session_text()),
          os.path.exists(hints) and 'mainMixPan' in open(hints).read() and 'mainMixPan' not in lr.session_text())
    check('...help over the bar: its name, the value and the actions (%r)' % sc['help'].get('pan'),
          sc['help'].get('pan', '').startswith('Pan, %s in the Main mix: Where it sits' % sc['name']) and sc['panShown'] + '.' in sc['help']['pan'] and 'Double-click: centre' in sc['help']['pan'])
    check('...help over the read-out (%r)' % sc['help'].get('panread'), sc['help'].get('panread') == 'Pan: %s · Click: type C, L 30 or R 30' % sc['panShown'])
    run('do mixertab mix %d' % A, 'wait 200', 'do mixertab mix 0', 'wait 200')
    check('...the line goes when the mix changes (%r)' % dump()['hint'], dump()['hint'] == '')
    run('do mixertab pandrag %d 10' % chan, 'wait 300')
    check('...and is not shown again (%r)' % dump()['hint'], dump()['hint'] == '')
    run('do mixertab pandouble %d' % chan, 'wait 200'); check('double-click: Centre (%.2f)' % epan(chan), epan(chan) == 0)
    run('do mixertab pandrag %d 2' % chan, 'wait 200'); check('a drag of 2 px from the centre rests on Centre (the detent: %.2f)' % epan(chan), epan(chan) == 0)
    run('do mixertab pandrag %d 40' % chan, 'wait 200'); fast = epan(chan)
    run('do mixertab pandouble %d' % chan, 'do mixertab pandrag %d 40 shift' % chan, 'wait 200'); fine = epan(chan)
    check('Shift-drag moves a quarter as far (%.2f against %.2f)' % (fine, fast), fast > 0.5 and near(fine, fast / 4, 0.03))
    run('do mixertab panalt %d' % chan, 'wait 200'); check('Option-click: Centre (%.2f)' % epan(chan), epan(chan) == 0)
    run('do mixertab panwheel %d 3' % chan, 'wait 200'); check('three notches up: R6 (%.2f)' % epan(chan), near(epan(chan), 0.06, 0.001))
    run('do mixertab panwheel %d -3' % chan, 'wait 200'); check('...three down: Centre (%.2f)' % epan(chan), near(epan(chan), 0, 0.001))
    for typed, want in (('L 30', -0.3), ('R30', 0.3), ('-50', -0.5), ('R', 1.0), ('L250', -1.0), ('Centre', 0.0), ('l 7', -0.07), ('C', 0.0)):
        run('do mixertab panread %d' % chan, 'wait 200')
        opened = strip(dump(), chan)['typing']
        run('type ' + typed, 'editkey return', 'wait 300')
        check('typing %r in the read-out: %.2f (the field opened on %r)' % (typed, epan(chan), opened), opened is not None and near(epan(chan), want, 0.001))
    run('do mixertab panread %d' % chan, 'wait 200', 'type left a bit', 'editkey return', 'wait 300')
    d = dump()
    check('typing something it cannot read: the field stays and the help line says what it takes (%r, %r)' % (strip(d, chan)['typing'], d['said']),
          strip(d, chan)['typing'] is not None and d['said'] == 'Type C, L 30 or R 30.' and epan(chan) == 0)
    run('editkey escape', 'wait 300')
    check('...Escape closes it, nothing changed', strip(dump(), chan)['typing'] is None and epan(chan) == 0)
    run('do mixertab select %d' % chan, 'do mixertab windowkey alt + cursor left', 'do mixertab windowkey alt + cursor left', 'do mixertab windowkey shift + alt + cursor right', 'wait 300')
    check('Option-Left twice, Shift-Option-Right: L9 (%.2f)' % epan(chan), near(epan(chan), -0.09, 0.001))
    run('do mixertab windowkey alt + return', 'wait 300')
    check('Option-Return opens the pan for typing (%r)' % strip(dump(), chan)['typing'], strip(dump(), chan)['typing'] == 'L9')
    run('editkey escape', 'wait 200', 'do mixertab pandouble %d' % chan)

    # pan off: the Main mix on one output
    if single is not None:
        run('do engine pan %d -0.4' % chan, 'do mixertab output %d' % single, 'wait 400')
        d = dump(); shown = [s for s in d['strips'] if s['visible']]
        check('one output: every pan reads "off" (%s), the reason once in the band (%r)' % (sorted({s['panShown'] for s in shown}), d['panOffLine']),
              all(s['panOff'] and s['panShown'] == 'off' for s in shown) and d['panOffLine'] == 'One output: pan is off · choose a pair in Output')
        check('...its help says why and that the value is kept (%r)' % strip(d, chan)['help'].get('pan'),
              strip(d, chan)['help'].get('pan', '').startswith('Pan (off): The Main mix plays from one output') and 'L40 is kept' in strip(d, chan)['help']['pan'])
        run('do mixertab pandrag %d 30' % chan, 'do mixertab panwheel %d 3' % chan, 'do mixertab pandouble %d' % chan, 'wait 300')
        check('...dragging, scrolling and double-clicking do nothing (%.2f)' % epan(chan), near(epan(chan), -0.4, 0.001))
        run('do mixertab panclick %d' % chan, 'wait 200')
        check('...a click puts the reason in the help line (%r)' % dump()['said'], dump()['said'].startswith('The Main mix plays from one output'))
        run('do mixertab panread %d' % chan, 'wait 200')
        check('...and the read-out does not open for typing', strip(dump(), chan)['typing'] is None)
        run('do mixertab output %d' % stereo, 'wait 400')
        sc = strip(dump(), chan)
        check('a pair again: the kept pan is back (%r, %s)' % (sc['panShown'], sc['panOff']), sc['panShown'] == 'L40' and not sc['panOff'] and dump()['panOffLine'] == '')
        run('do engine pan %d 0' % chan)

    # --- a player's mix: its own pans, M, the notes
    run('do mixertab mix %d' % A, 'wait 300')
    d = dump(); shown = [s for s in d['strips'] if s['visible']]
    song_s = strip(d, -2)
    check('in a player\'s mix every channel has a pan and an M (%s)' % sorted({(s['panShown'], s['letters']) for s in shown if s['id'] != -2}),
          all(s['hasPan'] and s['letters'] == 'M:off' for s in shown if s['id'] != -2))
    check('...the Song strip has neither (%s, %r)' % (song_s['hasPan'], song_s['letters']), not song_s['hasPan'] and song_s['letters'] == '')
    check('...the meters read before the fader, with the line at the fader\'s level (%s)' % sorted({s['meterSource'] for s in shown if s['id'] != -2}),
          all(s['meterSource'] == 'sendLevel' and s['meterFaderLine'] for s in shown if s['id'] != -2))
    run('do mixertab pandrag %d 30' % chan, 'wait 300')
    check('a pan in A\'s mix is A\'s own: the send\'s pan moved (%.2f), the Main mix and B\'s did not (%.2f, %.2f)' % (esend(A, chan)['pan'], epan(chan), esend(B, chan)['pan']),
          esend(A, chan)['pan'] > 0.3 and epan(chan) == 0 and esend(B, chan)['pan'] == 0)
    sc = strip(dump(), chan)
    check('...its help names A\'s mix (%r)' % sc['help'].get('pan'), sc['help'].get('pan', '').startswith('Pan, %s in %s\'s mix: Where %s hears it' % (sc['name'], nameA, nameA)))
    check('...no one-time line: that is for the Main mix (%r)' % dump()['hint'], dump()['hint'] == '')
    if single is not None:
        lr.cmd(a='mixOutput', owner=A, code=single, wait=0.4)
        d = dump()
        check('A\'s mix on one output: pans "off", the band says "... in Hears through" (%r)' % d['panOffLine'],
              strip(d, chan)['panShown'] == 'off' and d['panOffLine'] == 'One output: pan is off · choose a pair in Hears through')
        lr.cmd(a='mixOutput', owner=A, code=stereo, wait=0.4)
    run('do mixertab pandouble %d' % chan)

    other = next(s['id'] for s in shown if s['id'] > 0 and s['tag'] != 'own')
    run('do mixertab mute %d' % other, 'wait 300')
    d = dump(); so = strip(d, other)
    check('M mutes in this mix: lit, "Muted in / this mix" in blue, no link (%r, %r, %s, %s)' % (so['letters'], so['note'], so['noteColour'], so['noteLink']),
          so['letters'] == 'M:on' and so['note'] == 'Muted in|this mix' and so['noteColour'] == 'mute' and not so['noteLink'])
    check('...in A\'s mix only: muted there, not in B\'s, not for everyone (%s, %s, %s)' % (esend(A, other)['mutedHere'], esend(B, other)['mutedHere'], rig(other)['muted']),
          esend(A, other)['mutedHere'] and not esend(B, other)['mutedHere'] and not rig(other)['muted'])
    check('...its meter at 45%%, the name not dimmed (%s, quiet %s)' % (so['meterDim'], so['quiet']), so['meterDim'] and not so['quiet'])
    check('...help: M lit and the note (%r | %r)' % (so['help'].get('letter0'), so['help'].get('note')),
          so['help'].get('letter0', '').startswith("Muted in %s's mix: %s does not hear" % (nameA, nameA)) and so['help'].get('note', '').startswith("Muted in %s's mix: Only %s" % (nameA, nameA)))
    run('do mixertab select %d' % other, 'do mixertab windowkey M', 'wait 300')
    so = strip(dump(), other)
    check('key M: released again (%r, %r)' % (so['letters'], so['note']), so['letters'] == 'M:off' and so['note'] == '' and not esend(A, other)['mutedHere'])
    check('...help: M unlit (%r)' % so['help'].get('letter0'), so['help'].get('letter0', '').startswith("Mute in %s's mix: Takes" % nameA))

    lr.cmd(a='mute', id=other, on=True, wait=0.5)
    d = dump(); so = strip(d, other)
    check('muted for everyone: "Muted for / everyone ›", a link, M unlit (%r, %s, %r)' % (so['note'], so['noteLink'], so['letters']),
          so['note'] == 'Muted for|everyone ›' and so['noteLink'] and so['letters'] == 'M:off')
    check('...its help (%r | %r)' % (so['help'].get('note'), so['help'].get('letter0')),
          so['help'].get('note', '').startswith('Muted for everyone: Nobody hears') and so['help'].get('letter0', '').startswith('Muted for everyone: Nobody hears %s. · Click: unmute it on the Stage' % so['name']))
    opens = dump()['muteMenuOpens']
    run('do mixertab mute %d' % other, 'wait 300')
    d = dump()
    check('the unlit M opens its menu and mutes nothing (%s, %s)' % (d['muteMenuItems'], esend(A, other)['mutedHere']),
          d['muteMenuOpens'] == opens + 1 and d['muteMenuFor'] == other and d['muteMenuItems'] == ['Unmute for everyone (on the Stage)', "Also mute in %s's mix" % nameA] and not esend(A, other)['mutedHere'])
    run('do mixertab mutemenu %d 0' % other, 'wait 300')
    check('...Escape changes nothing', not esend(A, other)['mutedHere'] and rig(other)['muted'])
    run('do mixertab select %d' % other, 'do mixertab windowkey M', 'wait 300')
    check('...key M opens the same menu (%s)' % dump()['muteMenuOpens'], dump()['muteMenuOpens'] == opens + 2 and dump()['muteMenuFor'] == other and not esend(A, other)['mutedHere'])
    run('do mixertab mutemenu %d 2' % other, 'wait 300')
    d = dump(); so = strip(d, other)
    check('"Also mute in A\'s mix": both mutes, M lit, "Muted for all / + this mix" as a link (%r, %r, %s)' % (so['letters'], so['note'], so['noteLink']),
          esend(A, other)['mutedHere'] and so['letters'] == 'M:on' and so['note'] == 'Muted for all|+ this mix' and so['noteLink'] and not so['noteCut'])
    check('...M\'s help says releasing it alone will not bring it back (%r)' % so['help'].get('letter0'), 'releasing M here alone will not bring it back' in so['help'].get('letter0', ''))
    check('...the note\'s help (%r)' % so['help'].get('note'), so['help'].get('note', '') == "Muted for everyone, and in %s's mix: Unmute it on the Stage and release M here for %s to hear it. · Click: go to the Stage" % (nameA, nameA))
    run('do mixertab mute %d' % other, 'wait 300')
    check('a click on the lit M releases this mix\'s mute, no menu (%s, %s)' % (esend(A, other)['mutedHere'], dump()['muteMenuOpens']), not esend(A, other)['mutedHere'] and dump()['muteMenuOpens'] == opens + 2)
    run('do mixertab mute %d' % other, 'wait 300', 'do mixertab mutemenu %d 1' % other, 'wait 600')
    f = DRIVE + '/stage.json'; run('do stagetab dump ' + f); st = json.load(open(f))
    check('"Unmute for everyone (on the Stage)": the Stage with that instrument selected, nothing changed (%s, %s)' % (st['selected'], rig(other)['muted']), st['selected'] == other and rig(other)['muted'])
    run('do mixertab mix %d' % A, 'wait 300', 'do mixertab note %d' % other, 'wait 600')
    run('do stagetab dump ' + f); st = json.load(open(f))
    check('the "Muted for everyone ›" note leads to the Stage too (%s)' % st['selected'], st['selected'] == other)
    lr.cmd(a='mute', id=other, on=False, wait=0.3)
    run('do mixertab mix %d' % A, 'do mixertab select -2', 'do mixertab windowkey M', 'wait 200')
    check('key M on the Song strip: it has no M, and says to pull its fader down (%r)' % dump()['said'], dump()['said'].startswith('The Song has no M'))

    # "Muted in your mix" on the player's own Stage marker
    # (a warning has the row's one line first: give the instrument an input so nothing more urgent is said)
    own = next(s['id'] for s in shown if s['tag'] == 'own' and not s['standby'])
    lr.cmd(a='input', id=own, ch=0, wait=0.4)
    run('do mixertab mix %d' % A, 'do mixertab mute %d' % own, 'wait 400')
    run('do stagetab dump ' + f); st = json.load(open(f))
    row = next(r for m in st['markers'] for r in m['rows'] if r['id'] == own)
    check('a player\'s own instrument muted in their own mix: "Muted in your mix" on their marker, a link (%r, %s)' % (row['line'], row.get('lineLink')), row['line'] == 'Muted in your mix' and row.get('lineLink'))
    run('do stagetab warning %d' % own, 'wait 700')
    check('...a click on it opens their mix on the Mixes tab (%s)' % dump()['mix'], dump()['mix'] == A)
    run('do mixertab mute %d' % own, 'wait 400', 'do stagetab dump ' + f); st = json.load(open(f))
    row = next(r for m in st['markers'] for r in m['rows'] if r['id'] == own)
    check('...released: the line goes (%r)' % row['line'], row['line'] != 'Muted in your mix')
    run('do mixertab mix %d' % B, 'do mixertab mute %d' % own, 'wait 300', 'do stagetab dump ' + f); st = json.load(open(f))
    row = next(r for m in st['markers'] for r in m['rows'] if r['id'] == own)
    check('...muted in someone else\'s mix: not on its player\'s marker (%r)' % row['line'], row['line'] != 'Muted in your mix')
    run('do mixertab mix %d' % B, 'do mixertab mute %d' % own)
    lr.cmd(a='input', id=own, ch=-1, wait=0.3)

    # --- the meter before the fader, and the limiter: a plain player S playing a made-up tone (the copy's output is muted)
    before_ids = {m['id'] for m in state()['members']}
    lr.cmd(a='plainMember', wait=0.6)
    S = next(m['id'] for m in state()['members'] if m['id'] not in before_ids)
    lr.cmd(a='mixOutput', owner=A, code=stereo)
    def tone(level): lr.studio('signal', member=S, mode='sine', level=level, frequency=440, period=1, delay=0, wait=0.3)
    tone(0.1)
    run('do mixertab mix %d' % A, 'wait 300', 'do mixertab fader %d -60' % S, 'wait 800')
    ss = strip(dump(), S)
    check('A\'s mix with S\'s fader at the bottom: S\'s meter still moves (%.3f), at 45%%, with the fader line (%s, %s)' % (ss['meterLevel'], ss['meterDim'], ss['meterFaderLine']),
          ss['meterLevel'] > 0.02 and ss['meterDim'] and ss['meterFaderLine'])
    check('...its help says Yash does not hear it then (%r)' % ss['help'].get('meter'), ss['help'].get('meter', '').endswith('Turned down here, %s does not hear it.' % nameA) and 'is playing' in ss['help']['meter'])
    run('do mixertab fader %d 0' % S, 'wait 500')
    ss = strip(dump(), S)
    check('...the fader up: full strength, the white line help (%s, %r)' % (ss['meterDim'], ss['help'].get('meter')), not ss['meterDim'] and ss['help'].get('meter', '').endswith('The white line holds the last peak.'))
    lr.cmd(a='volume', id=S, db=-60, wait=0.8)
    ss = strip(dump(), S)
    check('...S turned right down in the Main mix still shows in A\'s mix (%.3f)' % ss['meterLevel'], ss['meterLevel'] > 0.02)
    run('do mixertab mix 0', 'wait 600')
    check('...and not in the Main mix, whose meter is after its fader (%.3f)' % strip(dump(), S)['meterLevel'], strip(dump(), S)['meterLevel'] < 0.005)
    lr.cmd(a='volume', id=S, db=0)

    run('do mixertab mix %d' % A, 'wait 300')
    m = dump()['master']
    check('A\'s pinned Mix strip: Lim dark, no words, with a quiet tone (%r, %r)' % (m['light'], m['note']), m['light'] == 'Lim:off' and m['note'] == '')
    check('...Lim\'s help leads with what lights it (%r)' % m['help'].get('light'), m['help'].get('light', '').startswith("Lim: Lights when %s's mix is too loud for its output" % nameA))
    # a little limiting: Lim an orange outline, no words (Design/04 1.6, the advocate's final pass)
    for level in (0.75, 0.85, 1.0, 1.1):
        tone(level); time.sleep(1.0)
        if 0.6 < elimit(A) < 2.5: break
    m = dump()['master']; lim = elimit(A)
    if 0.6 < lim < 2.5:
        check('a little limiting (%.1f dB): Lim an outline, no words (%r, %r)' % (lim, m['light'], m['note']), m['light'] == 'Lim:outline' and m['note'] == '')
    else:
        print('      (no level between 0.6 and 2.5 dB of limiting found: %.1f; the outline is not checked here)' % lim)
    tone(1.5); time.sleep(1.2)
    d = dump(); m = d['master']; lim = elimit(A)
    print('      A\'s limiter: %.2f dB' % lim)
    check('a tone too loud for A\'s mix: Lim lit and filled, "Too loud: / lower Mix level" in orange, whole (%r, %r, %s, cut %s; %.1f dB)' % (m['light'], m['note'], m['noteColour'], m['noteCut'], lim),
          m['light'] == 'Lim:lit' and m['note'] == 'Too loud:|lower Mix level' and m['noteColour'] == 'warn' and not m['noteCut'])
    check('...its help (%r)' % m['help'].get('note'), m['help'].get('note', '').startswith("Too loud: %s's mix is too loud for its output" % nameA))
    ba = next(b for b in d['mixButtons'] if b['id'] == A)
    check('...an orange ring on A\'s mix button, with its help (%s, %r)' % (ba['dot'], ba['help'][-45:]), ba['dot'] and ba['help'].endswith("%s's mix is too loud: lower its Mix level." % nameA))
    check('...and on nobody else\'s (%s)' % [b['name'] for b in d['mixButtons'] if b['dot']], [b['id'] for b in d['mixButtons'] if b['dot']] == [A] or all(b['id'] == A or elimit(b['id']) >= 3 for b in d['mixButtons'] if b['dot'] and b['id'] != 0))
    check('...the closed Mix dropdown has no ring while only the mix shown is too loud (%s)' % d['mixMenuRing'], not d['mixMenuRing'] or any(b['dot'] for b in d['mixButtons'] if b['id'] != A))
    run('do mixertab mix 0', 'wait 300')
    d = dump()
    check('...seen from the Main mix too (%s), and the closed Mix dropdown has its ring (%s)' % (next(b for b in d['mixButtons'] if b['id'] == A)['dot'], d['mixMenuRing']),
          next(b for b in d['mixButtons'] if b['id'] == A)['dot'] and d['mixMenuRing'])
    run('do mixertab openmixmenu any', 'wait 200', 'do mixertab closemenu', 'wait 200')
    items = dump()['mixMenuItems']
    check('...the Mix menu says it in words (%s)' % items, "%s's mix · too loud" % nameA in items)
    run('do mixertab mix %d' % A)
    tone(0.1); time.sleep(1.5)
    m = dump()['master']
    check('quiet again: the words stay up to 3 s, and Lim stays filled with them (%r, %r)' % (m['light'], m['note']), m['light'] == 'Lim:lit' and m['note'] == 'Too loud:|lower Mix level')
    time.sleep(2.5)
    d = dump()
    check('...then go, with the ring and the light (%r, %s, %r)' % (d['master']['note'], next(b for b in d['mixButtons'] if b['id'] == A)['dot'], d['master']['light']),
          d['master']['note'] == '' and not next(b for b in d['mixButtons'] if b['id'] == A)['dot'] and d['master']['light'] == 'Lim:off')
    lr.studio('signal', member=S, mode='off', wait=0.2)
    lr.cmd(a='removeMember', owner=S, save=False)
    time.sleep(1.0)
    run('do mixertab mix 0', 'wait 300')

    # --- removing players while the tab shows them
    for kind in ('Guitar', 'Keys', 'Vocals'): lr.cmd(a='addMember', type=kind, wait=0.4)
    time.sleep(2)
    d = dump()
    extra = [b['id'] for b in d['mixButtons'] if b['id'] not in original and b['id'] != 0 and b['enabled']]
    check('added players have mix buttons (%s)' % extra, len(extra) >= 2)
    X, Y = extra[0], extra[1]

    # the mix that is open belongs to a player who goes
    run('do mixertab mix %d' % X, 'wait 300')
    check('X\'s mix is open', dump()['mix'] == X)
    lr.cmd(a='removeMember', owner=X, save=False)
    time.sleep(1.0)
    d = dump()
    check('removing the player whose mix is open falls back to the Main mix (mix %s)' % d['mix'], d['mix'] == 0 and alive(pid))

    # removal while in a different player's mix, with a strip selected
    for kind in ('Guitar', 'Bass'): lr.cmd(a='addMember', type=kind, wait=0.4)
    time.sleep(2)
    d = dump()
    extra = [b['id'] for b in d['mixButtons'] if b['id'] not in original and b['id'] != 0 and b['enabled']]
    run('do mixertab mix %d' % A, 'do mixertab select %d' % chan, 'wait 300')
    for e in extra + [Y]: lr.cmd(a='removeMember', owner=e, save=False)
    time.sleep(1.0)
    d = dump()
    w, n, Aw = width_wanted(d)
    check('removing players while another player\'s mix shows: alive, A\'s mix still shown, strips re-widthed (%s, %s = %s)' % (d['mix'], d['stripWidth'], w),
          alive(pid) and d['mix'] == A and d['stripWidth'] == w)
    run('do mixertab mix 0', 'wait 200')

    # --- the Song send survives a saved player coming back (Engine::addSavedMember reads Send elements by number)
    lr.cmd(a='addMember', type='Keys', wait=0.4)
    time.sleep(2)
    Z = next((b['id'] for b in dump()['mixButtons'] if b['id'] not in original and b['id'] != 0 and b['enabled']), None)
    check('a player to save and bring back (%s)' % Z, Z is not None)
    if Z is not None:
        run('do mixertab mix %d' % Z, 'wait 300', 'do mixertab fader -2 -7', 'wait 300', 'do mixertab fader %d -13' % chan, 'wait 300')
        check('the Song strip is at -7 in the new player\'s mix', near(strip(dump(), -2)['fader'], -7))
        name = member(Z)['name']
        lr.cmd(a='removeMember', owner=Z, save=True)   # (a player in the room is not offered back: it is saved as they leave)
        time.sleep(1.0)
        uid = next((x['uid'] for x in state().get('saved', []) if x['name'] == name), None)
        check('the player is in the saved list', uid is not None)
        before_ids = {m['id'] for m in state()['members']}
        lr.cmd(a='addSaved', uid=uid)
        time.sleep(2.0)
        back = next((m['id'] for m in state()['members'] if m['id'] not in before_ids), None)
        check('the saved player is back (%s)' % back, back is not None and alive(pid))
        if back is not None:
            run('do mixertab mix %d' % back, 'wait 500')
            d = dump()
            song = strip(d, -2)['fader'] if any(s['id'] == -2 for s in d['strips']) else None
            check('their send to a channel is kept (-13: %s)' % sends(back).get(chan), near(sends(back).get(chan), -13))
            check('their Song send is kept when they come back (-7: %s)  [Engine::addSavedMember drops sends it cannot find a channel for]' % song, near(song, -7))
            lr.cmd(a='removeMember', owner=back, save=False)
            time.sleep(1.0)
            check('and removing them again: alive, Main mix shown', alive(pid) and dump()['mix'] == 0)

    # --- the Song send survives a restart
    run('do mixertab mix %d' % A, 'wait 300', 'do mixertab fader -2 -9', 'wait 300')
    check('the Song strip is at -9 before the restart', near(strip(dump(), -2)['fader'], -9))
    lr.cmd(a='mixLevel', owner=A, db=-5)
    for _ in range(40):   # (the copy autosaves a few seconds after a change; stopping it by signal does not save)
        time.sleep(0.5)
        if 'mixLevelDb="-5' in lr.session_text(): break
    check('the changes reached session.xml (autosave)', 'mixLevelDb="-5' in lr.session_text() and '<Send to="-2" db="-9' in lr.session_text())
    lr.stop()
    check('the copy stopped', not alive(pid))
    start_copy()
    pid = pid_of_copy()
    run('do mixertab mix %d' % A, 'wait 500')
    d = dump()
    song = strip(d, -2)['fader'] if any(s['id'] == -2 for s in d['strips']) else None
    check('after a restart the mix level is kept (-5: %s)' % dump()['master']['fader'], near(dump()['master']['fader'], -5))
    check('after a restart the Song send is kept (-9: %s)  [expected to fail: Engine::addSavedMember drops it]' % song, near(song, -9))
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
