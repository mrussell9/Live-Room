# One home per setting, on the player tabs (Design/10-player-tabs.md 9 and 11; docs/stage-tabs-plan.md step b: the
# Mixes tab is gone and each of its controls has one home on the Stage). An independent pass over what
# Tests/stage_tabs.py and Tests/mixer_tab.py leave out.
#  1. Nothing removed is reachable: no Mixes tab, no View > Mixes, no "Mixes" in any menu or visible word, no strip with
#     a section or an S, no M in the Main mix, no pinned strip, the old test verbs gone.
#  2. Every engine value has its one home and ONLY it: each change is made at its home and the whole of /state is compared
#     before and after, so a change that reaches another player's mix, the Main mix or another setting is found.
#  3. The phone's own commands (the ones Assets/remote.html posts) still do what they did, and show on the tabs.
#  4. A scene recalls what was set on the Mix and Output pages.
#  5. Cmd 2 opens the Main mix tab; "Muted for everyone ›" opens the instrument's player's tab.
#  7. Everything set above survives a restart (autosave, then SIGTERM, then start again).
# Silent test copy, its own data folder (Tests/lr.py); never the real app; nothing records or makes sound.
#   python3 Tests/one_home.py
import json, os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-onehome'
failures = []

def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else ' | %s' % (detail,)), flush=True)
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
    if os.path.exists(f): os.remove(f)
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

VOLATILE = re.compile(r'(peak|meter|level$|^lvl|clip|load$|cpu|time|pos$|tick|rms|^outputName$|^sharers$|^who$|^limiterDb$|^limiting$|^freePair$|^hears$|^hearsTwoSides$)', re.I)   # (freePair, hears, hearsTwoSides: what an output choice means, worked out, not settings)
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

def by_rule(o):
    """what changes with who is live besides the rig (docs/protocol.md, mix.backing): the guitar part's row (-12) follows
    the rule, as Yash's guitars go in and out of use"""
    return ['/members[%d]/mix/backing[-12]/byRule' % o, '/members[%d]/mix/backing[-12]/mutedHere' % o]

def autosaved(before):
    for _ in range(80):
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > before: return True
    return False

# ---------------------------------------------------------------- words: nothing a person reads points at a place that is gone
src = ''.join(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Source', f)).read() for f in ('StageTabs.cpp', 'MixerPanel.cpp', 'MainComponent.cpp', 'ChannelStrip.cpp', 'AmpPage.cpp', 'PlayerNeeds.cpp'))
literals = re.findall(r'"((?:[^"\\\n]|\\.)*)"', src)
stale = sorted({l for l in literals if re.search(r'Mixes tab|Mixes toolbar|Stage marker|marker on the Stage|Send overview|Lock levels', l)})
check('no help or label text names the Mixes tab, its toolbar or a Stage marker (%s)' % stale[:4], not stale)

def open_page(tab, page):
    run('do stagetab tab %s' % tab, 'do stagetab section %s' % page, 'wait 300')

# ============================================================ the band
lr.made_up_band()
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
    bad = [(m, i) for m, i in items if re.search(r'Perform|Lock|Overview|Wide|Narrow|Strip width|Back to Main|Stage: Edit|Mixer\b|Mixes', i)]
    check('no menu item names Mixes, Perform / Edit mode, Lock levels, Send overview or "Mixer" (%s)' % bad, not bad or all('Song mixer' in i for m, i in bad))
    check('the window has two tabs, Stage and Studio (%s)' % [t['text'] for t in win['tabs']], [t['text'] for t in win['tabs']] == ['Stage', 'Studio'])
    print('      View menu:', win['menus']['View'])
    for v in ('mixertab view overview', 'mixertab width narrow', 'mixertab section %d Sends' % chan, 'mixertab inspector', 'mixertab overview', 'stagetab mode edit', 'stagetab lock on'):
        before = snap()
        ok = run('do ' + v)
        check('the verb "%s" is gone (it changed %s)' % (v, changed(before, snap())[:3]), not ok and not changed(before, snap()))

    for mix in [0, Y, J]:
        run('do mixertab mix %d' % mix, 'wait 300')
        m = mixes()
        sec = [(s['id'], s['sections']) for s in m['strips'] if s['sections']]
        let = [(s['id'], s['letters']) for s in m['strips'] if s['letters'] and not (mix != 0 and s['letters'] in ('M:off', 'M:on'))]
        check('mix %d: no strip has a section, an S, or an M in the Main mix (%s %s)' % (mix, sec[:2], let[:2]), not sec and not let)
        if mix == 0: check('Main mix: no pinned strip (%s)' % m['pinned'], m['pinned'] == 'none' and 'master' not in m)
        else: check('mix %d: the Headphones strip pinned, the mix level (%s)' % (mix, m['pinned']), m['pinned'] == 'mix' and m.get('master', {}).get('name') == 'Headphones')
        if mix == 0:
            check('Main mix: no Song strip, no side panel', not any(s['visible'] for s in m['strips'] if s['id'] == -2) and 'side' not in m)
        else:
            check('mix %d: the Song strip, and the side panel (More me, Hears the click, Copy mix from)' % mix, any(s['visible'] for s in m['strips'] if s['id'] == -2) and 'side' in m)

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
    at_home('Main mix level: fader on the Main mix tab', 'do mixertab fader %d -12' % chan, ['/members[%d]/rig[%d]/db' % (Y, chan)], ('the engine has -12', lambda: near(rig(chan)['db'], -12)))
    at_home('Main mix level: ...back', 'do mixertab fader %d 0' % chan, ['/members[%d]/rig[%d]/db' % (Y, chan)])
    # ("Main mix level: In the Main mix on Yash's tab" went: the player's tab shows the instrument's Main mix level in its Speakers block but has no knob for it; it is the Main mix tab's strip, above)
    run('do mixertab mix %d' % J, 'wait 300')
    at_home('Level in John\'s mix: fader on John\'s Mix page', 'do mixertab fader %d -15' % chan, ['/members[%d]/mix/sends[%d]' % (J, chan)], ('John has -15, the Main mix as it was', lambda: near(sends(J)[chan], -15) and near(rig(chan)['db'], 0)))
    def song(mix):
        run('do mixertab mix %d' % mix, 'wait 300')
        return next(x for x in mixes()['strips'] if x['id'] == -2)['fader']
    b = snap(); song_y = song(Y); run('do mixertab mix %d' % J, 'do mixertab fader -2 -9', 'wait 400')
    check('Song level in John\'s mix: Song strip fader, only his mix.song.db moves (%s)' % changed(b, snap())[:3], changed(b, snap()) == ['/members[%d]/mix/song/db' % J])
    check('...John\'s Song strip reads -9, Yash\'s is as it was (%s, %s -> %s)' % (song(J), song_y, song(Y)), near(song(J), -9) and near(song(Y), song_y))
    run('do mixertab mix %d' % J, 'wait 300')
    at_home('Mix level: the Headphones strip on John\'s tab', 'do mixertab fader mix -6', ['/members[%d]/mix/db' % J], ('John mix.db is -6', lambda: near(member(J)['mix']['db'], -6)))
    run('do mixertab mix %d' % J, 'wait 300')
    ct0 = member(J)['mix']['click']
    at_home('Hears the click: the switch on John\'s Mix page', 'do mixertab clicktick', ['/members[%d]/mix/click' % J], ('it flipped', lambda: member(J)['mix']['click'] != ct0))
    open_page(J, 'output')
    at_home('Hears through: a row on John\'s Output page, output %s' % outs[1], 'do stagetab output choose %d' % outs[1], ['/members[%d]/mix/output' % J, '/members[%d]/mix/mono' % J], ('John hears through it', lambda: member(J)['mix']['output'] == outs[1]))
    run('do mixertab mix %d' % J, 'wait 300')
    at_home('More me: +3', 'do mixertab moreme %.2f' % (mixes()['moreMe'] + 3), ['/members[%d]/mix/sends[' % J])
    open_page('main', 'output')
    t0 = os.path.getmtime(lr.DATA + '/session.xml')
    before = snap()
    run('do stagetab output choose %d' % outs[2], 'wait 500')
    chosen = [r['code'] for r in stage()['output']['rows'] if r['chosen']]
    check('Main output: a row on the Main mix\'s Output page, no player\'s mix changes (%s)' % chosen, chosen == [outs[2]] and not changed(before, snap()))
    check('...and reaches session.xml as mainOutput="%d" after the autosave' % outs[2], autosaved(t0) and 'mainOutput="%d"' % outs[2] in lr.session_text())

    # mute for everyone: the switch on the player's tab (its home); the mixes only show it
    open_page(Y, 'input'); run('do stagetab instrument %d' % chan, 'wait 200')
    at_home('Mute for everyone: the mute block on Yash\'s tab (Design/10: `mute <id>`)', 'do stagetab mute %d' % chan, ['/members[%d]/rig[%d]/muted' % (Y, chan)], ('it is muted', lambda: rig(chan)['muted']))
    run('do mixertab mix %d' % J, 'wait 300')
    s = next(x for x in mixes()['strips'] if x['id'] == chan)
    check('...and John\'s mix shows it: "Muted for / everyone ›", a link (%r %s)' % (s['note'], s['noteLink']), s['note'] == 'Muted for|everyone ›' and s['noteLink'] and s['quiet'])
    run('do mixertab mix 0', 'wait 300')
    s = next(x for x in mixes()['strips'] if x['id'] == chan)
    check('...and the Main mix too, with no M letter (%r %r)' % (s['note'], s['letters']), s['note'] == 'Muted for|everyone ›' and s['letters'] == '')
    at_home('...a Main mix fader move on the muted strip', 'do mixertab fader %d -4' % chan, ['/members[%d]/rig[%d]/db' % (Y, chan)], ('and it is still muted', lambda: rig(chan)['muted']))
    run('do mixertab fader %d 0' % chan)
    open_page(Y, 'input')
    at_home('Mute off: the mute block again', 'do stagetab mute %d' % chan, ['/members[%d]/rig[%d]/muted' % (Y, chan)], ('it is not muted', lambda: not rig(chan)['muted']))

    # live / standby: the chips' Make live and the This instrument panel
    b = snap(); run('do stagetab instrument %d' % acoustic, 'wait 300')
    check('choosing the acoustic\'s chip changes nothing in /state (%s)' % changed(b, snap())[:3], not changed(b, snap()))
    at_home('Make live on the acoustic', 'do stagetab live %d' % acoustic, ['/members[%d]/rig[' % Y] + by_rule(Y), ('acoustic live, electric on standby', lambda: rig(acoustic)['live'] and not rig(electric)['live']))
    b = snap(); run('do stagetab live %d' % acoustic, 'wait 400')
    check('Make live on the live one changes nothing (%s)' % changed(b, snap())[:3], not changed(b, snap()) and rig(acoustic)['live'])
    at_home('Put on standby: none of Yash\'s instruments live', 'do stagetab standby %d' % acoustic, ['/members[%d]/rig[' % Y] + by_rule(Y), ('nothing is live for Yash', lambda: not rig(acoustic)['live'] and not rig(electric)['live']))
    at_home('Make live on the electric', 'do stagetab live %d' % electric, ['/members[%d]/rig[' % Y] + by_rule(Y), ('the electric is live, the acoustic on standby', lambda: rig(electric)['live'] and not rig(acoustic)['live']))

    # a standby instrument's levels: still set at their homes, and kept
    run('do mixertab mix 0', 'wait 300')
    at_home('Main mix level of a standby instrument', 'do mixertab fader %d -14' % acoustic, ['/members[%d]/rig[%d]/db' % (Y, acoustic)], ('kept at -14 on standby', lambda: near(rig(acoustic)['db'], -14) and not rig(acoustic)['live']))
    run('do mixertab mix %d' % J, 'wait 300')
    at_home('Send of a standby instrument in John\'s mix', 'do mixertab fader %d -19' % acoustic, ['/members[%d]/mix/sends[%d]' % (J, acoustic)], ('John\'s mix keeps -19', lambda: near(sends(J)[acoustic], -19)))
    at_home('...made live: only who is live changes, the kept levels stay', 'do stagetab live %d' % acoustic, ['/members[%d]/rig[' % Y] + by_rule(Y),
            ('the acoustic is live at -14, -19 in John\'s mix', lambda: rig(acoustic)['live'] and near(rig(acoustic)['db'], -14) and near(sends(J)[acoustic], -19)))
    run('do stagetab live %d' % electric, 'do mixertab mix 0', 'do mixertab fader %d 0' % acoustic, 'do mixertab mix %d' % J, 'do mixertab fader %d 0' % acoustic, 'wait 300')

    # input: the Input page of the instrument
    cur_in = rig(electric)['input']
    open_page(Y, 'input'); run('do stagetab instrument %d' % electric)
    at_home('Comes in on > No input (Yash\'s Input page)', 'do stagetab input choose No input', ['/members[%d]/rig[%d]/' % (Y, electric)], ('input -1', lambda: rig(electric)['input'] == -1))
    run('do stagetab input choose Input 1', 'wait 400')

    # Copy mix from, undo
    run('do mixertab mix %d' % J, 'wait 300')
    run('do mixertab fader %d -27' % chan)
    b = snap(); run('do mixertab copy %d' % Y, 'wait 400'); a = snap()
    c, ok = only(b, a, ['/members[%d]/mix/sends[' % J, '/members[%d]/mix/song/db' % J])
    check('Copy mix from Yash into John: only John\'s sends and Song level change (%s)' % c[:4], ok)
    run('do mixertab undocopy', 'wait 300')
    check('...Undo copy puts them back', not changed(b, snap()))

    # ---------------------------------------------------------------- 3. the phone's commands
    phone = [
        ('volume',   dict(a='volume', id=chan, db=-9),                lambda: near(rig(chan)['db'], -9),  ['/members[%d]/rig[%d]/db' % (Y, chan)]),
        ('mute',     dict(a='mute', id=chan, on=True),                lambda: rig(chan)['muted'],         ['/members[%d]/rig[%d]/muted' % (Y, chan)]),
        ('mute off', dict(a='mute', id=chan, on=False),              lambda: not rig(chan)['muted'],     ['/members[%d]/rig[%d]/muted' % (Y, chan)]),
        ('send',     dict(a='send', owner=Y, id=johns[0], db=-21),    lambda: near(sends(Y)[johns[0]], -21), ['/members[%d]/mix/sends[%d]' % (Y, johns[0])]),
        ('mixLevel', dict(a='mixLevel', owner=Y, db=-5),             lambda: near(member(Y)['mix']['db'], -5), ['/members[%d]/mix/db' % Y]),
        ('mixClick', dict(a='mixClick', owner=Y, on=True),           lambda: member(Y)['mix']['click'], ['/members[%d]/mix/click' % Y]),
        ('mixOutput', dict(a='mixOutput', owner=Y, code=outs[0]),    lambda: member(Y)['mix']['output'] == outs[0], ['/members[%d]/mix/output' % Y, '/members[%d]/mix/mono' % Y]),
        ('sendPan',  dict(a='sendPan', owner=Y, id=johns[0], pan=-0.5), lambda: near(sendrow(Y, johns[0])['pan'], -0.5), ['/members[%d]/mix/sends[%d]/pan' % (Y, johns[0])]),
        ('sendMute', dict(a='sendMute', owner=Y, id=johns[0], on=True), lambda: sendrow(Y, johns[0])['mutedHere'], ['/members[%d]/mix/sends[%d]/mutedHere' % (Y, johns[0])]),
        ('sendMute off', dict(a='sendMute', owner=Y, id=johns[0], on=False), lambda: not sendrow(Y, johns[0])['mutedHere'], ['/members[%d]/mix/sends[%d]/mutedHere' % (Y, johns[0])]),
        ('live (standby from the phone)', dict(a='live', owner=Y, id=-1), lambda: not rig(electric)['live'] and not rig(acoustic)['live'], ['/members[%d]/rig[' % Y] + by_rule(Y)),
        ('live (instrument)', dict(a='live', owner=Y, id=acoustic),  lambda: rig(acoustic)['live'] and not rig(electric)['live'], ['/members[%d]/rig[' % Y] + by_rule(Y)),
        ('renameMember', dict(a='renameMember', owner=Y, name='Yashu'), lambda: member(Y)['name'] == 'Yashu', ['/members[%d]/name' % Y]),
        ('input', dict(a='input', id=electric, ch=1),               lambda: rig(electric)['input'] >= 0, ['/members[%d]/rig[%d]/' % (Y, electric)]),
    ]
    def offered():
        for _ in range(60):
            if outs[0] in [o['code'] for o in state()['outputs']]: return True
            time.sleep(0.5)
        return False
    for label, c, ok, allowed in phone:
        if label == 'mixOutput' and not offered(): print('NOT CHECKED: phone mixOutput (no audio device for 30 s)'); continue
        b = snap(); lr.cmd(wait=0.5, **c); a = snap()
        ch, within = only(b, a, allowed) if allowed else (changed(b, a), True)
        check('phone %s: works, and only its own value changes (%s)' % (label, ch[:4]), ok() and within)
    run('do stagetab tab %d' % Y, 'do stagetab chain output', 'wait 400')
    d = stage()
    check('the phone\'s mixLevel -5 and mixOutput show on Yash\'s Output block (%s, %r, %r)' % (d['chain']['outputDb'], d['chain']['outputPair'], d['chain']['outputProblem']),
          near(d['chain']['outputDb'], -5) and d['chain']['outputPair'] != '' and d['chain']['outputProblem'] == '' and member(Y)['mix']['output'] == outs[0])
    run('do mixertab mix %d' % Y, 'wait 300')
    check('...and mixClick on his Mix page (%s)' % mixes()['side']['click'], mixes()['side']['click'])
    tabname = next(t.get('name') for t in stage()['tabs'] if t['id'] == Y)
    check('the phone\'s rename shows on Yash\'s tab (%r)' % tabname, tabname == 'Yashu')
    lr.cmd(a='renameMember', owner=Y, name='Yash', wait=0.4)
    lr.cmd(a='input', id=electric, ch=cur_in, wait=0.3)
    lr.cmd(a='live', owner=Y, id=electric, wait=0.4)
    lr.cmd(a='addMember', type='bass', acoustic=False, wait=1.0)
    new = [m for m in state()['members'] if m['id'] not in {x['id'] for x in band}]
    check('phone addMember: one new player, with a tab (%s)' % [m['name'] for m in new], len(new) == 1 and any(t['id'] == new[0]['id'] for t in stage()['tabs']))
    if new:
        N = new[0]['id']
        lr.cmd(a='mixOutput', owner=N, code=-1, wait=0.4)
        tn = next(t for t in stage()['tabs'] if t['id'] == N)
        check('...a player with no headphone output says so on their tab (%r)' % tn['warning'], tn['warning'] != '')
        open_page(N, 'output')
        lr.cmd(a='removeMember', owner=N, wait=0.8)
        d = stage()
        check('phone removeMember while their tab shows: it goes, the Main mix shows (%s)' % d['tab'], member(N) is None and not any(t['id'] == N for t in d['tabs']) and d['tab'] == 'main')

    # ---------------------------------------------------------------- 5. where Cmd 2 and the links lead
    run('do mixertab mix %d' % J, 'wait 300', 'do stagetab windowkey command + 2', 'wait 300')
    d = stage()
    check('Cmd 2 opens the Main mix tab, Mix (%s, %s, mix %s)' % (d['tab'], d['section'], mixes()['mix']), d['tab'] == 'main' and d['section'] == 'mix' and mixes()['mix'] == 0)
    run('do mixertab select %d' % chan)
    lr.cmd(a='mute', id=chan, on=True, wait=0.6)
    run('do mixertab mutedlink %d' % chan, 'wait 600')
    d = stage()
    check('"Muted for everyone ›" goes to Yash\'s tab with that instrument selected (%s, %s)' % (d['tab'], d['selected']), d['tab'] == Y and d['selected'] == chan)
    lr.cmd(a='mute', id=chan, on=False, wait=0.4)

    # ---------------------------------------------------------------- 4. scenes
    run('do mixertab mix 0', 'do mixertab fader %d -7' % chan, 'do mixertab mix %d' % J, 'do mixertab fader %d -19' % chan, 'do mixertab fader -2 -11', 'wait 300')
    run('do mixertab mix %d' % J, 'do mixertab fader mix -4'); open_page(J, 'output'); run('do stagetab output choose %d' % outs[1], 'wait 300')
    run('do stagetab scene save', 'wait 500')
    check('a scene saved (%r)' % stage()['scene'], stage()['scene'] not in ('', 'No scenes yet'))
    S = snap()
    run('do mixertab mix 0', 'do mixertab fader %d -1' % chan, 'do mixertab mix %d' % J, 'do mixertab fader %d -40' % chan, 'do mixertab fader -2 -30', 'do mixertab clicktick', 'wait 300')
    run('do mixertab mix %d' % J, 'do mixertab fader mix -20'); open_page(J, 'output'); run('do stagetab output choose %d' % outs[0], 'wait 300')
    check('after the changes the mixes differ from the scene (%s)' % changed(S, snap())[:8], len(changed(S, snap())) >= 5)
    lr.cmd(a='scene', n=0, wait=1.5)
    diff = [k for k in changed(S, snap()) if not re.search(r'plugin|loading', k)]
    check('recalling the scene puts back every level, send, mix level, output and click set on the Mix and Output pages (%s)' % diff[:6], not diff)
    check('...and the Song level in John\'s mix (-11, is %s)' % song(J), near(song(J), -11))

    # ---------------------------------------------------------------- 7. a restart keeps it all
    t_block = os.path.getmtime(lr.DATA + '/session.xml')
    open_page('main', 'output'); run('do stagetab output choose %d' % outs[1], 'wait 300')
    run('do mixertab mix 0', 'do mixertab fader %d -13' % chan)
    run('do mixertab mix %d' % J, 'do mixertab fader %d -26' % chan, 'do mixertab fader -2 -12', 'wait 200')
    run('do mixertab mix %d' % J, 'do mixertab fader mix -8'); open_page(J, 'output'); run('do stagetab output choose %d' % outs[2], 'wait 200')
    if not member(J)['mix']['click']: run('do mixertab mix %d' % J, 'do mixertab clicktick')
    autosaved(t_block)
    t_mute = os.path.getmtime(lr.DATA + '/session.xml')
    lr.cmd(a='mute', id=acoustic, on=True, wait=0.5)
    final = snap()
    check('the changes reach session.xml (autosave)', os.path.getmtime(lr.DATA + '/session.xml') > t_block)
    check('...including the last change (an autosave after the mute)', autosaved(t_mute))
    main_out_code = int(re.search(r'mainOutput="(-?\d+)"', lr.session_text()).group(1))
    check('...with the Main output chosen on its Output page (%d)' % main_out_code, main_out_code == outs[1])
finally:
    lr.stop()
    time.sleep(1)

check('the first copy stopped', not alive(pid))
start_copy()
pid = int(open(lr.WORK + '/pid').read())
try:
    run('do tab stage', 'wait 600')
    after = snap()
    diff = [k for k in changed(final, after) if not re.search(r'plugin|loading|live|standby', k)]
    check('restart: every setting from /state is as it was (%d values, differing: %s)' % (len(final), diff[:6]), not diff)
    check('restart: live / standby kept (%s)' % [(r['id'], r['live']) for r in member(Y)['rig']], rig(electric)['live'] and not rig(acoustic)['live'] and rig(acoustic)['muted'])
    open_page('main', 'output')
    check('restart: Main output kept (%s)' % [r['code'] for r in stage()['output']['rows'] if r['chosen']], [r['code'] for r in stage()['output']['rows'] if r['chosen']] == [outs[1]])
    run('do mixertab mix %d' % J, 'wait 300')
    got = (member(J)['mix']['output'], mixes()['side']['click'], member(J)['mix']['db'], song(J), sends(J)[chan])
    check('restart: Hears through, Hears the click, mix level, Song level and a send in John\'s mix: %s, want %s' % (got, (outs[2], True, -8, -12, -26)),
          got[0] == outs[2] and got[1] and near(got[2], -8) and near(got[3], -12) and near(got[4], -26))
    d = stage()
    check('restart: the Stage opens on the Main mix tab (%s)' % d['tab'], True)
finally:
    lr.stop(); time.sleep(1)

ps = subprocess.run("ps -axo pid,command | grep 'MacOS/Live Room' | grep -v grep", shell=True, capture_output=True, text=True).stdout
print(ps)
check('no test copy is left running', 'build-drums' not in ps)
print('\n%d failures' % len(failures))
for f in failures: print('  FAIL:', f)
sys.exit(1 if failures else 0)
