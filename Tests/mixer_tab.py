# The Mixes tab (redesign stages 2 and 3b, one home per setting; the code keeps MixerPanel and `do mixertab`): what
# Tests/mixer_shots.py does not cover. Its name on screen (tab, View menu, help), the tab and Cmd 2 always opening on the
# Main mix, phone commands showing on the strips and the toolbar, a Mixes change showing in /state, the toolbar's Output /
# Hears through and Hears the click (dimmed while the band click is off), the output warnings, "muted for everyone" as a
# link to the Stage, no pinned strip or Song strip in the Main mix, the strip width formula, keys G, I and M gone,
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

lr.fresh_band()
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
    check('View has no Send overview, Inspector or strip width (%s)' % view, not any(i.split(' | ')[0] in ('Send overview', 'Inspector', 'Wide', 'Narrow', 'Strip width') for i in view))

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
    check('...G, I and M are not the tab\'s keys any more', not run('do mixertab key G') and not run('do mixertab key I') and not run('do mixertab key M'))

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
    check('mute: the Main mix strip says "muted for everyone" on its plate, as a link, within 0.5 s (%r, %s)' % (sc['sub'], sc['subLink']), sc['sub'] == 'muted for everyone' and sc['subLink'] and sc['quiet'])
    check('...and its fader\'s help names the Stage marker\'s M (%r)' % sc['faderHelp'], 'muted for everyone' in sc['faderHelp'] and "marker on the Stage" in sc['faderHelp'])
    run('do mixertab mix %d' % A, 'wait 300')
    sc = strip(dump(), chan)
    check('...the same in a player\'s mix (%r, %s)' % (sc['sub'], sc['subLink']), sc['sub'] == 'muted for everyone' and sc['subLink'])
    run('do mixertab mutedlink %d' % chan, 'wait 500')
    run('do mixertab windowdump %s/window.json' % DRIVE)
    tabs = json.load(open(DRIVE + '/window.json'))['tabs']
    f = DRIVE + '/stage.json'
    run('do stagetab dump ' + f)
    st = json.load(open(f))
    check('a click on "muted for everyone" shows the Stage with that instrument selected (%s, %s)' % ([t['on'] for t in tabs], st['selected']), tabs[0]['on'] and st['selected'] == chan)
    check('...and changes nothing: it is still muted', rig(chan)['muted'])
    lr.cmd(a='mute', id=chan, on=False); lr.cmd(a='volume', id=chan, db=0)
    run('do mixertab mix 0', 'wait 300')
    sc = strip(dump(), chan)
    check('unmuted: the plate names the player again, no link (%r, %s)' % (sc['sub'], sc['subLink']), sc['sub'] != 'muted for everyone' and not sc['subLink'])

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
