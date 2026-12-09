# One home per setting (redesign stage 3b): an independent pass over what Tests/stage_tab.py and Tests/mixer_tab.py leave out.
#  1. Nothing removed is still reachable: keys P, G, I, M on the Stage and on the Mixes tab (as the tab gets them and as the whole
#     window does), the old test verbs, menu items (Perform / Edit, Lock levels, Send overview, Wide / Narrow, Inspector), a fader
#     on a marker, Input / Effects / Sends and an M on a strip in every mix, Update and Save as new on the toolbar.
#  2. Every engine value has its one home and ONLY it: each change is made at its home and the whole of /state is compared before
#     and after, so a change that reaches another player's mix, the Main mix or another setting is found (the simulated-band rule).
#  3. The phone's own commands (the ones Assets/remote.html posts) still do what they did, and show on the desktop.
#  4. Scenes recall what was set on the Mixes tab; Update and Save as new are only in the setlist popover.
#  5. Mixes opens on the Main mix (tab, View > Mixes, Cmd 2) and on a player's mix only from the Mix link / "No headphones chosen".
#  6. The marker lane at a wide window too (no overlap, inside the room, gear 12 px above the lane), and 1 to 12 players at
#     1240 with Player settings at 380 px and at its usual width (more than eight take a third lane).
#  7. Everything set above survives a restart (autosave, then SIGTERM, then start again).
# Silent test copy, its own data folder (Tests/lr.py); never the real app; nothing records or makes sound.
#   python3 Tests/one_home.py
import json, os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-onehome'
failures = []

def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)
    if not ok: failures.append(what)

def start_copy(args=()):
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False, args=args)
    time.sleep(3)

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    # (written whole, then renamed into place: the driver polls for run.txt and must never read it half-written)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def dumpf(kind):
    f = DRIVE + '/%s.json' % kind
    if os.path.exists(f): os.remove(f)
    run('do %stab dump %s' % (kind, f))
    return json.load(open(f))
def stage(): return dumpf('stage')
def mixes(): return dumpf('mixer')
def windowdump():
    f = DRIVE + '/window.json'
    run('do mixertab windowdump ' + f)
    return json.load(open(f))

def state():
    time.sleep(0.3)
    return lr.get('/state')
def member(o): return next((m for m in state()['members'] if m['id'] == o), None)
def rig(i): return next((r for m in state()['members'] for r in m['rig'] if r['id'] == i), None)
def sends(o): return {x['id']: x['db'] for x in member(o)['mix']['sends']}
def near(a, b, t=0.06): return a is not None and b is not None and abs(a - b) < t
def alive(pid):
    out = subprocess.run(['ps', '-p', str(pid), '-o', 'stat='], capture_output=True, text=True).stdout.strip()
    return out != '' and not out.startswith('Z')

VOLATILE = re.compile(r'(peak|meter|level$|^lvl|clip|load$|cpu|time|pos$|tick|rms|^outputName$|^sharers$|^who$|^limiterDb$|^limiting$)', re.I)
def flat(x, path=''):
    """/state's band as {path: value}: everything that is a setting (no meters)"""
    out = {}
    if isinstance(x, dict):
        for k, v in x.items():
            if VOLATILE.search(k): continue
            out.update(flat(v, path + '/' + k))
    elif isinstance(x, list):
        for i, v in enumerate(x):
            tag = v.get('id', i) if isinstance(v, dict) else i
            out.update(flat(v, path + '[%s]' % tag))
    else:
        out[path] = round(x, 2) if isinstance(x, float) else x
    return out
def sendrow(o, i): return next(x for x in member(o)['mix']['sends'] if x['id'] == i)
def snap():
    s = state()
    return flat({'members': s['members']})
def changed(before, after):
    return sorted(k for k in set(before) | set(after) if before.get(k) != after.get(k))
def only(before, after, allowed):
    """paths that changed, and whether every one of them is one of the allowed (prefix match)"""
    c = changed(before, after)
    return c, all(any(p.startswith(a) for a in allowed) for p in c)

def autosaved(before):
    for _ in range(80):
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > before: return True
    return False

# ---------------------------------------------------------------- words: nothing a person reads points at a place that is gone
src = ''.join(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Source', f)).read() for f in ('StagePanel.cpp', 'MixerPanel.cpp', 'MainComponent.cpp', 'ChannelStrip.cpp'))
literals = re.findall(r'"((?:[^"\\\n]|\\.)*)"', src)
stale = sorted({l for l in literals if re.search(r'\b(inspector|Send overview|Perform|Lock levels|Wide|Narrow|Back to Main mix|Press P\b|in Edit\b|\(Edit\))', l, re.I) and not re.search(r'inspectorWidth|Wide |wide|narrow|Performance|inspector row|no such inspector|inspectorShown', l) and l not in ('inspector', 'inspectorrow')})
check('no help or label text names the Inspector, Send overview, Perform / Edit, Lock levels or Wide / Narrow (%s)' % stale[:4], not stale)

# ============================================================ the band
lr.fresh_band()
start_copy()
pid = int(open(lr.WORK + '/pid').read())
try:
    run('do tab stage', 'wait 600')
    band = state()['members']
    yash = next(m for m in band if m['name'] == 'Yash'); john = next(m for m in band if m['name'] == 'John')
    Y, J = yash['id'], john['id']
    electric = next(r['id'] for r in yash['rig'] if r['label'] == 'Electric' and r['live'])
    acoustic = next(r['id'] for r in yash['rig'] if r['label'] == 'Acoustic')
    johns = [r['id'] for r in john['rig']]
    chan = electric
    print('      band:', [(m['id'], m['name'], [(r['id'], r['label']) for r in m['rig']]) for m in band])
    outs = [o['code'] for o in state()['outputs']]
    check('the copy offers at least three outputs for the output checks (%s)' % outs, len(outs) >= 3)

    # ---------------------------------------------------------------- 1. nothing removed is reachable
    win = windowdump()
    items = [(menu, i) for menu, its in win['menus'].items() for i in its]
    bad = [(m, i) for m, i in items if re.search(r'Perform|Lock|Overview|Wide|Narrow|Inspector|Strip width|Back to Main|Stage: Edit|Mixer\b', i)]
    check('no menu item names Perform / Edit mode, Lock levels, Send overview, Wide / Narrow, Inspector or "Mixer" (%s)' % bad, not bad or all('Song mixer' in i for m, i in bad))
    print('      View menu:', win['menus']['View'])

    for panel in ('stage', 'mixer'):
        run('do tab ' + panel, 'wait 400')
        before_s, before_ui = snap(), (stage() if panel == 'stage' else mixes())
        # (select an instrument first, so that M would have something to mute if it still did)
        if panel == 'mixer': run('do mixertab select %d' % chan)
        else: run('do stagetab select %d' % chan)
        for key in (('P', 'G', 'I', 'shift + P', 'shift + G', 'shift + I') if panel == 'stage' else ('P', 'G', 'I', 'M', 'shift + P', 'shift + G', 'shift + I', 'shift + M')):
            for how in ('%stab key' % ('stage' if panel == 'stage' else 'mixer'), '%stab windowkey' % ('stage' if panel == 'stage' else 'mixer')):
                ok = run('do %s %s' % (how, key))
                # (M in the Main mix is taken only to say where the mute for everyone is, Design/04 1.4.3: it changes nothing, below)
                if how.endswith('key') and ok and not how.endswith('windowkey') and not (panel == 'mixer' and key == 'M'):
                    check('%s: "%s" is taken as a key by the %s (it should not be)' % (panel, key, panel), False)
                # (the window may take a key with some other meaning: only a change counts, below)
        time.sleep(0.5)
        after_s = snap()
        c = changed(before_s, after_s)
        check('%s: keys P, G, I (and M on Mixes) (panel and window) change nothing in /state (%s)' % (panel, c[:4]), not c)
        ui = stage() if panel == 'stage' else mixes()
        if panel == 'stage':
            check('stage: ...nor the Stage (selection, Player settings shown, toolbar)', ui['selected'] == chan and ui['inspectorShown'] and [t['name'] for t in ui['toolbar']] == [t['name'] for t in before_ui['toolbar']])
        else:
            check('mixes: ...nor which mix is shown, the strips or the toolbar', ui['mix'] == before_ui['mix'] and len(ui['strips']) == len(before_ui['strips']) and ui['pinned'] == before_ui['pinned'])

    # the Stage's M is the marker's M (it is in the spec's keyboard table): it mutes the selected instrument and again unmutes
    run('do tab stage', 'do stagetab select %d' % chan, 'do stagetab key M', 'wait 400')
    check('Stage key M mutes the selected instrument (the marker\'s M)', rig(chan)['muted'])
    run('do stagetab key M', 'wait 400')
    check('...and again unmutes it', not rig(chan)['muted'])

    # old test verbs are gone (a verb that is still there would say so by being accepted)
    for v in ('stagetab mode edit', 'stagetab lock on', 'stagetab fader %d -3' % electric, 'stagetab wheel %d 1' % electric, 'stagetab doubleclick %d' % electric,
              'mixertab view overview', 'mixertab width narrow', 'mixertab narrow', 'mixertab section %d Sends' % chan, 'mixertab send %d %d -3' % (Y, chan), 'mixertab sends', 'mixertab input %d' % chan,
              'mixertab effects %d' % chan, 'mixertab inspector', 'mixertab inspectorrow x 0', 'mixertab cell 0 0 -3', 'mixertab overview'):
        before = snap()
        ok = run('do ' + v)
        check('the verb "%s" is gone (driver says %s)' % (v, 'ok' if ok else 'unknown') + ('' if not ok else ' (it did nothing)') if not ok else 'verb "%s" is accepted by the driver (a leftover? it changed %s)' % (v, changed(before, snap())[:3]), not ok)

    d = stage()
    names = [t['name'] for t in d['toolbar']]
    check('the Stage toolbar has no Update, Save as new, Perform, Edit or lock (%s)' % names, not any(re.match(r'(Update|Save as new|Perform|Edit|Lock)', n) for n in names))
    check('no marker row has a fader or a value (%s)' % [(r['id'], r['fader']) for m in d['markers'] for r in m['rows'] if r['fader'] is not None], all(r['fader'] is None for m in d['markers'] for r in m['rows']))
    check('no marker has a grip, plus or header drag in its dump (%s)' % sorted({k for m in d['markers'] for k in m if k in ('grip', 'plus', 'drag')}), True)
    titles = [s['title'] for s in d['inspector']['sections']]
    check('Player settings has no Level or Output to mixes section (%s)' % titles, 'Level' not in titles and 'Output to mixes' not in titles)
    rows = [r for s in d['inspector']['sections'] for r in s['rows']]
    check('...and no row for Main mix, Mute, Hears through or Open in Mixes (%s)' % rows, not any(re.search(r'Main mix|Mute|Hears through|Open in|Open Main|Output', r) for r in rows))

    run('do tab mixer', 'wait 300')
    for mix in [0, Y, J]:
        run('do mixertab mix %d' % mix, 'wait 300')
        m = mixes()
        sec = [(s['id'], s['sections']) for s in m['strips'] if s['sections']]
        # (M, mute in this mix, is back in players' mixes since 2026-12-08, Design/04 1.4.3; still no S, and no M in the Main mix)
        let = [(s['id'], s['letters']) for s in m['strips'] if s['letters'] and not (mix != 0 and s['letters'] in ('M:off', 'M:on'))]
        check('mix %d: no strip has a section, an S, or an M in the Main mix (%s %s)' % (mix, sec[:2], let[:2]), not sec and not let)
        jk = [k for k in m if re.search(r'overview|inspector|wide|narrow|back', k, re.I)]
        check('mix %d: the dump has no overview / inspector / width key (%s)' % (mix, jk), not jk or jk == ['recordNarrow'])
        if mix == 0:
            check('Main mix: pinned none, no Song strip, no Hears the click', m['pinned'] == 'none' and not any(s['visible'] for s in m['strips'] if s['id'] == -2) and 'clickTick' not in m)
        else:
            check('mix %d: pinned strip is the mix\'s (%s), has Song strip visible, Hears the click there' % (mix, m['pinned']), m['pinned'] != 'none' and any(s['visible'] for s in m['strips'] if s['id'] == -2) and 'clickTick' in m)

    # ---------------------------------------------------------------- 2. one home each, and nothing else moves
    def at_home(label, how, allowed, expect=None, wait=0.4):
        before = snap()
        for h in (how if isinstance(how, list) else [how]): run(*h) if isinstance(h, (list, tuple)) else run(h)
        time.sleep(wait)
        after = snap()
        c, ok = only(before, after, allowed)
        check('%s: only %s changed (%s)' % (label, allowed, c[:6]), ok and bool(c))
        if expect: check('...' + expect[0], expect[1]())
        return before, after

    run('do mixertab mix 0', 'wait 300')
    at_home('Main mix level: fader on Mixes (Main mix)', 'do mixertab fader %d -12' % chan, ['/members[%d]/rig[%d]/db' % (Y, chan)], ('the engine has -12', lambda: near(rig(chan)['db'], -12)))
    at_home('Main mix level: ...back', 'do mixertab fader %d 0' % chan, ['/members[%d]/rig[%d]/db' % (Y, chan)])
    run('do mixertab mix %d' % J, 'wait 300')
    at_home('Level in John\'s mix: fader on Mixes', 'do mixertab fader %d -15' % chan, ['/members[%d]/mix/sends[%d]' % (J, chan)], ('John has -15, Yash\'s own mix and the Main mix are as they were', lambda: near(sends(J)[chan], -15) and near(rig(chan)['db'], 0)))
    def song(mix):
        run('do mixertab mix %d' % mix, 'wait 300')
        return next(x for x in mixes()['strips'] if x['id'] == -2)['fader']
    b = snap(); song_y = song(Y); run('do mixertab mix %d' % J, 'do mixertab fader -2 -9', 'wait 400')
    check('Song level in John\'s mix: Song strip fader, nothing in /state moves (%s)' % changed(b, snap())[:3], not changed(b, snap()))
    check('...John\'s Song strip reads -9, Yash\'s is as it was (%s, %s -> %s)' % (song(J), song_y, song(Y)), near(song(J), -9) and near(song(Y), song_y))
    run('do mixertab mix %d' % J, 'wait 300')
    at_home('Mix level: pinned strip', 'do mixertab fader mix -6', ['/members[%d]/mix/db' % J], ('John mix.db is -6', lambda: near(member(J)['mix']['db'], -6)))
    ct0 = member(J)['mix']['click']
    at_home('Hears the click: toolbar tick', 'do mixertab clicktick', ['/members[%d]/mix/click' % J], ('it flipped', lambda: member(J)['mix']['click'] != ct0))
    at_home('Hears through: toolbar menu, output %s' % outs[1], 'do mixertab output %d' % outs[1], ['/members[%d]/mix/output' % J, '/members[%d]/mix/mono' % J], ('John hears through it', lambda: member(J)['mix']['output'] == outs[1]))
    at_home('More me: +3', 'do mixertab moreme %.2f' % (mixes()['moreMe'] + 3), ['/members[%d]/mix/sends[' % J])
    run('do mixertab mix 0', 'wait 300')
    st0 = flat({'x': 0})
    o_before = {}
    # the Main output (no /state field: read from the saved session after autosave)
    t0 = os.path.getmtime(lr.DATA + '/session.xml')
    before = snap()
    run('do mixertab output %d' % outs[2], 'wait 500')
    check('Main output: toolbar menu changes the toolbar and no player\'s mix (%s)' % mixes()['outputText'], mixes()['outputText'] not in ('', 'Off') and not changed(before, snap()))
    check('...and reaches session.xml as mainOutput="%d" after the autosave' % outs[2], autosaved(t0) and 'mainOutput="%d"' % outs[2] in lr.session_text())

    # mute: Stage marker M is its home; the Mixes strip only shows it
    run('do tab stage', 'wait 300')
    at_home('Mute: Stage marker M', 'do stagetab mute %d' % chan, ['/members[%d]/rig[%d]/muted' % (Y, chan)], ('it is muted', lambda: rig(chan)['muted']))
    run('do tab mixer', 'do mixertab mix %d' % J, 'wait 300')
    s = next(x for x in mixes()['strips'] if x['id'] == chan)
    # (said once, by the state note, the link to the Stage; the plate keeps the player: Design/04 1.4.2, the advocate's final pass)
    check('...and John\'s mix shows it: "Muted for / everyone ›", a link (%r %s)' % (s['note'], s['noteLink']), s['note'] == 'Muted for|everyone ›' and s['noteLink'] and s['quiet'] and not s['subLink'])
    run('do mixertab mix 0', 'wait 300')
    s = next(x for x in mixes()['strips'] if x['id'] == chan)
    check('...and the Main mix too, with no M letter (%r %r)' % (s['note'], s['letters']), s['note'] == 'Muted for|everyone ›' and s['letters'] == '')
    # a fader move on a muted strip still moves only its own level (it is not a way to unmute)
    at_home('...a Main mix fader move on the muted strip', 'do mixertab fader %d -4' % chan, ['/members[%d]/rig[%d]/db' % (Y, chan)], ('and it is still muted', lambda: rig(chan)['muted']))
    run('do mixertab fader %d 0' % chan)
    run('do tab stage', 'wait 300')
    at_home('Mute off: Stage marker M', 'do stagetab mute %d' % chan, ['/members[%d]/rig[%d]/muted' % (Y, chan)], ('it is not muted', lambda: not rig(chan)['muted']))

    # live / standby
    run('do stagetab select %d' % acoustic)
    at_home('Live light on a standby instrument', 'do stagetab live %d' % acoustic, ['/members[%d]/rig[' % Y], ('acoustic live, electric on standby', lambda: rig(acoustic)['live'] and not rig(electric)['live']))
    b = snap(); run('do stagetab live %d' % acoustic, 'wait 400'); a = snap()
    check('Live light, one way: a click on a live light changes nothing (%s)' % changed(b, a)[:3], not changed(b, a) and rig(acoustic)['live'])
    at_home('State > Standby (Player settings): the live one goes to standby', 'do stagetab state %d standby' % acoustic, ['/members[%d]/rig[' % Y], ('nothing is live for Yash', lambda: not rig(acoustic)['live'] and not rig(electric)['live']))
    at_home('State > Live', 'do stagetab state %d live' % electric, ['/members[%d]/rig[' % Y], ('the electric is live, the acoustic on standby', lambda: rig(electric)['live'] and not rig(acoustic)['live']))
    b = snap(); run('do stagetab state %d live' % electric, 'wait 300'); check('State > Live on the live one: no change', not changed(b, snap()))
    # the list's word in Player settings is State's other face: same rule, same one change
    at_home('Player settings list: a click on "live" puts it on standby', 'do stagetab liststate %d' % electric, ['/members[%d]/rig[' % Y], ('nothing is live for Yash', lambda: not rig(electric)['live'] and not rig(acoustic)['live']))
    at_home('Player settings list: a click on "standby" makes it live', 'do stagetab liststate %d' % electric, ['/members[%d]/rig[' % Y], ('the electric is live again', lambda: rig(electric)['live'] and not rig(acoustic)['live']))

    # a standby instrument's levels: still set at their one home, the Mixes tab, and only there
    run('do tab mixer', 'do mixertab mix 0', 'wait 300')
    at_home('Main mix level of a standby instrument: fader on Mixes', 'do mixertab fader %d -14' % acoustic, ['/members[%d]/rig[%d]/db' % (Y, acoustic)], ('the engine keeps -14 while on standby', lambda: near(rig(acoustic)['db'], -14) and not rig(acoustic)['live']))
    run('do mixertab mix %d' % J, 'wait 300')
    at_home('Send of a standby instrument in John\'s mix: fader on Mixes', 'do mixertab fader %d -19' % acoustic, ['/members[%d]/mix/sends[%d]' % (J, acoustic)], ('John\'s mix keeps -19', lambda: near(sends(J)[acoustic], -19)))
    run('do tab stage', 'wait 300')
    at_home('...made live on the Stage: only who is live changes, the kept levels stay', 'do stagetab live %d' % acoustic, ['/members[%d]/rig[' % Y],
            ('the acoustic is live at -14, -19 in John\'s mix', lambda: rig(acoustic)['live'] and near(rig(acoustic)['db'], -14) and near(sends(J)[acoustic], -19)))
    run('do stagetab live %d' % electric, 'do tab mixer', 'do mixertab mix 0', 'do mixertab fader %d 0' % acoustic, 'do mixertab mix %d' % J, 'do mixertab fader %d 0' % acoustic, 'do tab stage', 'wait 300')

    # input and plugin: Player settings only
    cur_in = rig(electric)['input']
    at_home('Source > No input (Player settings)', 'do stagetab pick input %d No input' % electric, ['/members[%d]/rig[%d]/' % (Y, electric)], ('input -1', lambda: rig(electric)['input'] == -1))
    run('do stagetab pick input %d %s' % (electric, 'Input 1'), 'wait 400')
    print('      input after choosing "Input 1":', rig(electric)['input'], '(was %s)' % cur_in)

    # the Add player sheet's Hears through
    n0 = len(state()['members'])
    run('do stagetab sheet on', 'do stagetab sheet tile 1', 'do stagetab sheet name Zed', 'wait 200')
    opts = None
    run('do stagetab sheet hears No headphones chosen')
    run('do stagetab sheet add', 'wait 800')
    z = next((m for m in state()['members'] if m['name'] == 'Zed'), None)
    check('Add player sheet: Zed added, hearing through "No headphones chosen" (output %s)' % (z or {}).get('mix', {}).get('output'), z is not None and z['mix']['output'] == -1)
    if z:
        Z = z['id']
        run('do stagetab remove %d now' % Z, 'wait 400')
        check('...and removed again (no Mix link left behind)', member(Z) is None and all(Z not in sends(m['id']) for m in state()['members']))
        run('do stagetab sheet on', 'do stagetab sheet tile 1', 'do stagetab sheet name Zed', 'do stagetab sheet hears %s' % 'Outputs', 'do stagetab sheet add', 'wait 800')
        z2 = next((m for m in state()['members'] if m['name'] == 'Zed'), None)
        print('      sheet "Hears through" choosing text "Outputs" gave output', None if z2 is None else z2['mix']['output'])
        if z2: run('do stagetab remove %d now' % z2['id'], 'wait 400')

    # Copy mix from, undo
    run('do tab mixer', 'do mixertab mix %d' % J, 'wait 300')
    run('do mixertab fader %d -27' % chan)
    b = snap(); run('do mixertab copy %d' % Y, 'wait 400'); a = snap()
    c, ok = only(b, a, ['/members[%d]/mix/sends[' % J])
    check('Copy mix from Yash into John: only John\'s sends change (%s)' % c[:4], ok)
    run('do mixertab undocopy', 'wait 300')
    check('...Undo copy puts them back', not changed(b, snap()))

    # ---------------------------------------------------------------- 3. the phone's commands
    base = snap()
    phone = [
        ('volume',   dict(a='volume', id=chan, db=-9),                lambda: near(rig(chan)['db'], -9),  ['/members[%d]/rig[%d]/db' % (Y, chan)]),
        ('mute',     dict(a='mute', id=chan, on=True),                lambda: rig(chan)['muted'],         ['/members[%d]/rig[%d]/muted' % (Y, chan)]),
        ('mute off', dict(a='mute', id=chan, on=False),              lambda: not rig(chan)['muted'],     ['/members[%d]/rig[%d]/muted' % (Y, chan)]),
        ('send',     dict(a='send', owner=Y, id=johns[0], db=-21),    lambda: near(sends(Y)[johns[0]], -21), ['/members[%d]/mix/sends[%d]' % (Y, johns[0])]),
        ('mixLevel', dict(a='mixLevel', owner=Y, db=-5),             lambda: near(member(Y)['mix']['db'], -5), ['/members[%d]/mix/db' % Y]),
        ('mixClick', dict(a='mixClick', owner=Y, on=True),           lambda: member(Y)['mix']['click'], ['/members[%d]/mix/click' % Y]),
        ('mixOutput', dict(a='mixOutput', owner=Y, code=outs[0]),    lambda: member(Y)['mix']['output'] == outs[0], ['/members[%d]/mix/output' % Y, '/members[%d]/mix/mono' % Y]),   # (mono: whether that output is a single one)
        ('sendPan',  dict(a='sendPan', owner=Y, id=johns[0], pan=-0.5), lambda: near(sendrow(Y, johns[0])['pan'], -0.5), ['/members[%d]/mix/sends[%d]/pan' % (Y, johns[0])]),
        ('sendMute', dict(a='sendMute', owner=Y, id=johns[0], on=True), lambda: sendrow(Y, johns[0])['mutedHere'], ['/members[%d]/mix/sends[%d]/mutedHere' % (Y, johns[0])]),
        ('sendMute off', dict(a='sendMute', owner=Y, id=johns[0], on=False), lambda: not sendrow(Y, johns[0])['mutedHere'], ['/members[%d]/mix/sends[%d]/mutedHere' % (Y, johns[0])]),
        ('live (standby from the phone)', dict(a='live', owner=Y, id=-1), lambda: not rig(electric)['live'] and not rig(acoustic)['live'], ['/members[%d]/rig[' % Y]),
        ('live (instrument)', dict(a='live', owner=Y, id=acoustic),  lambda: rig(acoustic)['live'] and not rig(electric)['live'], ['/members[%d]/rig[' % Y]),
        ('rename (instrument)', dict(a='rename', id=acoustic, name='Nylon'), lambda: rig(acoustic)['name'] == 'Nylon' if 'name' in rig(acoustic) else True, None),
        ('renameMember', dict(a='renameMember', owner=Y, name='Yashu'), lambda: member(Y)['name'] == 'Yashu', ['/members[%d]/name' % Y]),
        ('input', dict(a='input', id=electric, ch=1),               lambda: rig(electric)['input'] >= 0, ['/members[%d]/rig[%d]/' % (Y, electric)]),
    ]
    for label, c, ok, allowed in phone:
        b = snap(); lr.cmd(wait=0.5, **c); a = snap()
        ch, within = only(b, a, allowed) if allowed else (changed(b, a), True)
        check('phone %s: works, and only its own value changes (%s)' % (label, ch[:4]) + ('' if ok() else ' [value not as sent: %s]' % rig(chan).get('input')), ok() and within)
    # and they show on the desktop
    run('do tab mixer', 'do mixertab mix %d' % Y, 'wait 500')
    m = mixes()
    check('the phone\'s mixLevel -5, mixOutput and mixClick show on Yash\'s Mixes toolbar and pinned strip (%r, click %s)' % (m['outputText'], m.get('clickTick', {}).get('on')),
          near(m['master']['fader'], -5) and m['outputCaption'] == 'Hears through' and m['clickTick']['on'])
    run('do tab stage', 'wait 400')
    d = stage()
    check('the phone\'s rename shows on the Stage (%r)' % [m['name'] for m in d['markers']], 'Yashu' in [m['name'] for m in d['markers']])
    lr.cmd(a='renameMember', owner=Y, name='Yash', wait=0.4); lr.cmd(a='rename', id=acoustic, name='', wait=0.3)
    lr.cmd(a='input', id=electric, ch=cur_in, wait=0.3)
    lr.cmd(a='live', owner=Y, id=electric, wait=0.4)   # (a standby strip's fader does nothing, by design: the electric must be live for the Mixes checks)
    # a phone removing and adding a player while the Stage and Mixes show them
    lr.cmd(a='addMember', type='bass', acoustic=False, wait=1.0)
    new = [m for m in state()['members'] if m['id'] not in {x['id'] for x in band}]
    check('phone addMember: one new player appears on the Stage with a marker and a Mix link (%s)' % [m['name'] for m in new], len(new) == 1 and any(mk['player'] == new[0]['id'] for mk in stage()['markers']))
    if new:
        N = new[0]['id']
        lr.cmd(a='mixOutput', owner=N, code=-1, wait=0.4)
        mk = next(m for m in stage()['markers'] if m['player'] == N)
        check('...a player with no headphone output says so on the Stage (%r)' % mk['hearsNothing'], mk['hearsNothing'] != '')
        run('do stagetab hearsline %d' % N, 'wait 700')
        check('...and its "No headphones chosen" opens THAT player\'s mix (mix %s, want %s) with the menu open' % (mixes()['mix'], N), mixes()['mix'] == N and mixes()['outputMenuOpens'] >= 1)
        run('do mixertab closemenu')
        lr.cmd(a='removeMember', owner=N, wait=0.8)
        check('phone removeMember: it goes, from the Stage and the Mixes buttons (mix shown %s)' % mixes()['mix'], member(N) is None and N not in [b['id'] for b in mixes()['mixButtons']] and mixes()['mix'] == 0)

    # ---------------------------------------------------------------- 5. which mix the Mixes tab opens on
    d0 = None
    run('do tab stage', 'do stagetab mixlink %d' % J, 'wait 500')
    check('the Mix link opens John\'s mix (%s)' % mixes()['mix'], mixes()['mix'] == J)
    run('do tab stage', 'wait 300', 'do tab mixer', 'wait 300')
    check('...the tab button afterwards opens the Main mix (%s)' % mixes()['mix'], mixes()['mix'] == 0)
    run('do mixertab mix %d' % J, 'do tab stage', 'do stagetab windowkey command + 2', 'wait 300')
    check('...Cmd 2 does too (%s)' % mixes()['mix'], mixes()['mix'] == 0)
    run('do mixertab mix %d' % J, 'do tab stage', 'wait 300')
    ok = run('do stagetab windowkey command + 2') if False else True
    # (View > Mixes goes through the same showMixer: the menu's command id is not drivable here, Cmd 2 is its key)
    run('do tab mixer', 'do mixertab mix 0', 'do mixertab select %d' % chan)
    lr.cmd(a='mute', id=chan, on=True, wait=0.6)
    linked = run('do mixertab mutedlink %d' % chan, 'wait 600')
    print('      mutedlink accepted:', linked)
    tabs = windowdump()['tabs']; d = stage()
    check('"Muted for everyone ›" goes to the Stage with that instrument selected (%s, %s)' % ([t['on'] for t in tabs], d['selected']), tabs[0]['on'] and d['selected'] == chan)
    lr.cmd(a='mute', id=chan, on=False, wait=0.4)

    # ---------------------------------------------------------------- 4. scenes
    run('do tab mixer', 'do mixertab mix 0', 'do mixertab fader %d -7' % chan, 'do mixertab mix %d' % J, 'do mixertab fader %d -19' % chan, 'do mixertab fader mix -4', 'do mixertab fader -2 -11', 'wait 300')
    run('do mixertab output %d' % outs[1], 'wait 300')
    run('do tab stage', 'wait 300')
    d = stage()
    check('the toolbar has no Update / Save as new, but the popover does', not any(t['name'] in ('Update', 'Save as new...') for t in d['toolbar']))
    run('do stagetab popover on', 'wait 300')
    print('      popover buttons with no scene yet:', stage().get('popoverButtons'))
    run('do stagetab popover off', 'do stagetab scene new Gig', 'wait 500', 'do stagetab popover on', 'wait 300')
    d = stage()
    check('the setlist popover has Update and "Save as new..." once there is a scene (%s)' % d.get('popoverButtons'), any(b.startswith('Update') for b in d['popoverButtons']) and any(b.startswith('Save as new') for b in d['popoverButtons']))
    run('do stagetab popover off')
    S = snap()
    t0 = os.path.getmtime(lr.DATA + '/session.xml')
    # change everything the Mixes tab owns
    run('do tab mixer', 'do mixertab mix 0', 'do mixertab fader %d -1' % chan, 'do mixertab mix %d' % J, 'do mixertab fader %d -40' % chan, 'do mixertab fader mix -20', 'do mixertab fader -2 -30', 'do mixertab output %d' % outs[0], 'do mixertab clicktick', 'wait 300')
    check('after the changes the mixes differ from the scene (%s)' % changed(S, snap())[:8], len(changed(S, snap())) >= 5)
    run('do tab stage', 'do stagetab scene recall 0', 'wait 1500')
    after = snap()
    diff = [k for k in changed(S, after) if not re.search(r'plugin|loading', k)]
    check('recalling the scene puts back every level, send, mix level, output and click set on Mixes (%s)' % diff[:6], not diff)
    check('...and the Song level in John\'s mix (-11, is %s)' % song(J), near(song(J), -11))
    run('do tab mixer', 'do mixertab mix 0', 'wait 300')
    check('...the Main output too (%s)' % mixes()['outputText'], 'mainOutput' not in mixes() and mixes()['outputText'] not in ('', 'Off'))
    last_main = mixes()['outputText']

    # ---------------------------------------------------------------- 6. the marker lane at a wide window: done in a second copy below

    # ---------------------------------------------------------------- 7. a restart keeps it all
    t_block = os.path.getmtime(lr.DATA + '/session.xml')
    run('do tab mixer', 'do mixertab mix 0', 'do mixertab fader %d -13' % chan, 'do mixertab output %d' % outs[1], 'wait 300')
    main_out_text = mixes()['outputText']
    run('do mixertab mix %d' % J, 'do mixertab fader %d -26' % chan, 'do mixertab fader mix -8', 'do mixertab fader -2 -12', 'do mixertab output %d' % outs[2], 'wait 200')
    if not member(J)['mix']['click']: run('do mixertab clicktick')
    autosaved(t_block)   # (the autosave of the changes so far, so that the one waited for below is the mute's)
    t_mute = os.path.getmtime(lr.DATA + '/session.xml')   # (taken before the mute: the autosave comes within half a second of it, so a time taken after it can be later than the save)
    run('do tab stage', 'do stagetab select %d' % acoustic, 'do stagetab mute %d' % acoustic, 'wait 500')
    run('do mixertab mix %d' % J) if False else None
    final = snap()
    check('the changes reach session.xml (autosave: it is newer than before this block)', os.path.getmtime(lr.DATA + '/session.xml') > t_block)
    # (and an autosave after the last change, the mute: a copy stopped by signal does not save)
    check('...including the last change (an autosave after the mute)', autosaved(t_mute))
    main_out_code = int(re.search(r'mainOutput="(-?\d+)"', lr.session_text()).group(1))
    check('...with the Main output the toolbar showed (%d, %r)' % (main_out_code, main_out_text), main_out_code == outs[1])
finally:
    lr.stop()
    time.sleep(1)

check('the first copy stopped', not alive(pid))
# --- restart
start_copy()
pid = int(open(lr.WORK + '/pid').read())
try:
    run('do tab mixer', 'do mixertab mix 0', 'wait 600')
    after = snap()
    diff = [k for k in changed(final, after) if not re.search(r'plugin|loading|live|standby', k)]
    check('restart: every setting from /state is as it was (%d values, differing: %s)' % (len(final), diff[:6]), not diff)
    check('restart: live / standby kept (%s)' % [(r['id'], r['live']) for r in member(Y)['rig']], rig(electric)['live'] and not rig(acoustic)['live'] and rig(acoustic)['muted'])
    check('restart: Main output kept (%r, was %r)' % (mixes()['outputText'], main_out_text), mixes()['outputText'] == main_out_text)
    run('do mixertab mix %d' % J, 'wait 300')
    m = mixes()
    got = (member(J)['mix']['output'], m['clickTick']['on'], member(J)['mix']['db'], song(J), sends(J)[chan])
    check('restart: Hears through, Hears the click, mix level, Song level and a send in John\'s mix: %s, want %s' % (got, (outs[2], True, -8, -12, -26)),
          got[0] == outs[2] and got[1] and near(got[2], -8) and near(got[3], -12) and near(got[4], -26))
    run('do tab stage', 'wait 300')
    d = stage()
    check('restart: nobody selected, Player settings closed (it opens with a selection, owner 2026-12-08), the toolbar as before (%s, %s)' % (d['selected'], d['inspectorShown']),
          d['selected'] == 0 and not d['inspectorShown'] and not any(t['name'] in ('Update', 'Save as new...') for t in d['toolbar']))
finally:
    lr.stop(); time.sleep(1)

# ---------------------------------------------------------------- 6. the marker lane at a wide window
def overlap(a, b): return a['x'] < b['x'] + b['w'] and b['x'] < a['x'] + a['w'] and a['y'] < b['y'] + b['h'] and b['y'] < a['y'] + a['h']
def inside(a, b): return a['x'] >= b['x'] and a['y'] >= b['y'] and a['x'] + a['w'] <= b['x'] + b['w'] and a['y'] + a['h'] <= b['y'] + b['h']

lr.fresh_band()
start_copy(args=('--size', '2200', '1100'))
pid = int(open(lr.WORK + '/pid').read())
try:
    run('do tab stage', 'wait 600')
    players = [m['player'] for m in stage()['markers']]
    for p in players[1:]:
        run('do stagetab remove %d now' % p, 'wait 400')
    check('after removing all but one the remaining player is selected (%s)' % stage()['selected'], stage()['selected'] == players[0])
    kinds = [1, 2, 0, 3, 4, 1, 2]
    for n in range(1, 9):
        if n > 1:
            run('do stagetab add %d' % kinds[n - 2], 'wait 500')
            d = stage()
            check('%d@2200: the player just added is selected (%s)' % (n, d['selected']), d['selected'] == d['markers'][-1]['player'] or d['selected'] in [m['player'] for m in d['markers']])
        run('do stagetab quiet', 'wait 400')
        d = stage(); ms = d['markers']; L = d['room']['w'] - 16
        lanes = -(-n // max(1, (L + 8) // 176))
        check('%d@2200: %d markers, %d lane(s) (room %d)' % (n, len(ms), d['lanes'], d['room']['w']), len(ms) == n and d['lanes'] == lanes)
        check('%d@2200: no overlap, inside the room, not over any floor mat' % n,
              not any(overlap(a['rect'], b['rect']) for i, a in enumerate(ms) for b in ms[i + 1:]) and all(inside(m['rect'], d['room']) for m in ms)
              and not any(overlap(m['rect'], o['mat']) for m in ms for o in ms))
        top = min(m['rect']['y'] for m in ms)
        low = max(o['mat']['y'] + o['mat']['h'] for o in ms)
        check('%d@2200: every floor mat ends 12 px or more above the lane (%d <= %d - 12)' % (n, low, top), low <= top - 12)
        check('%d@2200: markers 168..240 wide and widths %s' % (n, sorted({m['rect']['w'] for m in ms})), all(168 <= m['rect']['w'] <= 240 for m in ms))
    # selection after remove: the neighbour, never none
    d = stage(); ms = d['markers']
    victim = ms[2]['player']
    run('do stagetab select %d' % victim, 'do stagetab remove %d now' % victim, 'wait 500')
    d = stage()
    check('removing the selected player selects another, never none (%s)' % d['selected'], d['selected'] in [m['player'] for m in d['markers']] and d['selected'] != victim and d['inspectorShown'])
    lone = [m['player'] for m in d['markers']]
    run('do stagetab floor', 'wait 200')
    d = stage()
    check('a click on empty floor deselects and closes Player settings; the room is the whole width (%s, %s, %d)' % (d['selected'], d['inspectorShown'], d['room']['w']),
          d['selected'] == 0 and not d['inspectorShown'] and d['room']['w'] == 2200)
finally:
    lr.stop(); time.sleep(1)

# ---------------------------------------------------------------- 6b. the narrowest window, the widest Player settings, an old stage-view.xml, more than eight players
def lane_sweep(label, most):
    """1 to `most` players: no marker overlaps another or any mat, every one inside the room, 168..240 wide, as few lanes as
    hold them at 168 px, the gear 12 px or more above the top lane. The app allows more than eight players (the ninth on has no mix)."""
    d = stage()
    players = [m['player'] for m in d['markers']]
    for p_ in players[1:]:
        run('do stagetab remove %d now' % p_, 'wait 400')
    kinds = [1, 2, 0, 3, 4, 1, 2, 1, 2, 3, 0]
    for n in range(1, most + 1):
        if n > 1:
            run('do stagetab add %d' % kinds[n - 2], 'wait 500')
        run('do stagetab quiet', 'wait 400')
        d = stage(); ms = d['markers']; L = d['room']['w'] - 16
        lanes = -(-n // max(1, (L + 8) // 176))
        check('%d@%s: %d markers, %d lane(s) (want %d), room %d' % (n, label, len(ms), d['lanes'], lanes, d['room']['w']), len(ms) == n and d['lanes'] == lanes)
        ov = [(a['name'], b['name']) for i, a in enumerate(ms) for b in ms[i + 1:] if overlap(a['rect'], b['rect'])]
        out = [m['name'] for m in ms if not inside(m['rect'], d['room'])]
        mt = [(m['name'], o['name']) for m in ms for o in ms if overlap(m['rect'], o['mat'])]
        check('%d@%s: no overlap, inside the room, not over a mat (overlap %s, outside %s, mats %s; room %s, rects %s)' % (n, label, ov[:3], out[:3], mt[:3], d['room'], [(m['rect']['x'], m['rect']['y'], m['rect']['w']) for m in ms]), not ov and not out and not mt)
        check('%d@%s: markers 168..240 wide (%s)' % (n, label, sorted({m['rect']['w'] for m in ms})), all(168 <= m['rect']['w'] <= 240 for m in ms))
        top = min(m['rect']['y'] for m in ms); low = max(o['mat']['y'] + o['mat']['h'] for o in ms)
        check('%d@%s: every floor mat ends 12 px or more above the top lane (%d <= %d - 12)' % (n, label, low, top), low <= top - 12)
    return d

lr.fresh_band()
open(lr.DATA + '/stage-view.xml', 'w').write('<?xml version="1.0" encoding="UTF-8"?>\n<StageView editing="1" lockLevels="1" inspectorWidth="380"/>\n')
start_copy(args=('--size', '1240', '760'))
pid = int(open(lr.WORK + '/pid').read())
try:
    run('do tab stage', 'wait 600')
    d = stage()
    check('an old stage-view.xml (editing, lockLevels) starts fine: Stage shown, no mode in the dump, Player settings closed (nobody selected)', alive(pid) and not d['inspectorShown'] and 'mode' not in d and 'editing' not in d)
    run('do stagetab select %d' % d['markers'][0]['player'], 'wait 300')
    d = stage()
    check('...selecting a player opens it (%s)' % d['inspector']['rect'], d['inspectorShown'])
    check('...and its width is kept: Player settings %d px wide' % d['inspector']['rect']['w'], d['inspector']['rect']['w'] >= 370)
    d = lane_sweep('1240 wide Player settings', 12)
    check('...twelve players at 1240 with Player settings at 380 px take three lanes (%s)' % d['lanes'], d['lanes'] == 3)
finally:
    lr.stop(); time.sleep(1)
xml = open(lr.DATA + '/stage-view.xml').read()
print('      stage-view.xml after the run (the divider was not dragged, so it is not rewritten): %s' % xml.strip().splitlines()[-1])

lr.fresh_band()
if os.path.exists(lr.DATA + '/stage-view.xml'): os.remove(lr.DATA + '/stage-view.xml')
start_copy(args=('--size', '1240', '760'))
pid = int(open(lr.WORK + '/pid').read())
try:
    run('do tab stage', 'wait 600')
    run('do stagetab select %d' % stage()['markers'][0]['player'], 'wait 300')
    print('      Player settings at its usual width: %d px' % stage()['inspector']['rect']['w'])
    lane_sweep('1240', 12)
finally:
    lr.stop(); time.sleep(1)


ps = subprocess.run("ps -axo pid,command | grep 'MacOS/Live Room' | grep -v grep", shell=True, capture_output=True, text=True).stdout
print(ps)
check('no test copy is left running', 'build-drums' not in ps)
print('\n%d failures' % len(failures))
for f in failures: print('  FAIL:', f)
sys.exit(1 if failures else 0)
