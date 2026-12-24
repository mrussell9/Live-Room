# The Stage as player tabs (Design/10-player-tabs.md, Revision E2 and F; docs/stage-tabs-plan.md step a): the tab row, the
# Band tab's cards, a player's chips, their chain down the left and the window at its right (INPUT, AMP, an effect,
# OUTPUT), adding, switching, moving and removing an instrument's effects from the Stage (the test copy's own effects,
# Source/TestEffect.h) and what is dim while a take is recorded, the Main mix tab, and that each control lands where it says. Since step c1 also what the old Stage's
# tests checked that still means something (Tests/stage_tab.py, stage_edges.py, stage_gear.py, stage_screen.py, folded
# in): mute for everyone from the phone, live and standby, names, the tab's right-click menu, warnings and the "left out"
# sign, the plugin place's states (its own window, missing, will not load), the phone adding and removing players while
# a tab is open, and what survives a restart. A silent test copy (Tests/lr.py,
# the only Stage since step c1) of a made-up band shaped like the mock-up (Tests/fixtures/stage_tabs_band.xml); never the real
# app. Drives the Stage through `do stagetab ...` (StageTabs::test) and reads the band back from the copy's /state.
#   python3 Tests/stage_tabs.py
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-stagetabs'
fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text)
            return text
    raise Exception('the driver did not finish: %r' % (lines,))
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))
def window():
    f = DRIVE + '/window.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab windowdump ' + f); return json.load(open(f))
def do(line, wait=300): return run('do stagetab ' + line, 'wait %d' % wait)
def state(): time.sleep(0.3); return lr.get('/state')
def rigs(): return {r['id']: r for m in state()['members'] for r in m['rig']}
def person(pid): return next(m for m in state()['members'] if m['id'] == pid)
def send(owner, channel): return next(s for s in person(owner)['mix']['sends'] if s['id'] == channel)

lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_tabs_band.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ['LIVEROOM_PLUGIN_PLACEHOLDER'] = '1'
pid = lr.start(wait_for_kit=False); time.sleep(3)
MIKE, ACOUSTIC, SAM, YASH, ANA, MIC = 1, 2, 3, 4, 5, 6
try:
    run('do tab stage', 'size 1440 900', 'wait 800')
    print('        the band: %s' % {m['name']: [(r['id'], r['label'], r['live']) for r in m['rig']] for m in state()['members']})
    # Where the device that plays has one pair of outputs only (the Mac's own speakers), a player with no headphones
    # chosen hears the Main mix with everyone, and nothing about headphones is orange (needs::ears; owner, 2026-12-23,
    # docs/first-run-plan.md 4.3). The copy opens whatever this Mac offers, so which case this run sees is read.
    ONE_PAIR = len([o for o in state()['outputs'] if o['code'] < 1000]) in (1, 2)
    print('        the device that plays has %s' % ('one pair of outputs: no headphones chosen is no warning' if ONE_PAIR else 'outputs to choose from: no headphones chosen is a warning'))

    print('== the tab row')
    d = dump()
    ids = [t['id'] for t in d['tabs']]
    check('BAND first, then MAIN MIX, one tab per player in the band\'s order, + ADD PLAYER last', ids == ['band', 'main', MIKE, SAM, YASH, ANA, 'addButton'], ids)
    check('the Stage opens on the Band: a card per player', d['tab'] == 'band' and d['band']['visible'] and [c['id'] for c in d['band']['cards']] == [MIKE, SAM, YASH, ANA], (d['tab'], d['band']))
    check('...the cards stand in one row, none cut, inside the window', all(a['rect']['x'] + a['rect']['w'] <= b['rect']['x'] for a, b in zip(d['band']['cards'], d['band']['cards'][1:]))
          and d['band']['cards'][-1]['rect']['x'] + d['band']['cards'][-1]['rect']['w'] <= 1440 and all(c['rect']['y'] + c['rect']['h'] <= 900 - 28 for c in d['band']['cards']), [c['rect'] for c in d['band']['cards']])
    ana_status = next(c for c in d['band']['cards'] if c['id'] == ANA)['status']
    if ONE_PAIR: check('...Ana\'s card does not say No headphones on a device with one pair (%r)' % ana_status, 'eadphones' not in ana_status and ana_status != 'Hears nothing', d['band']['cards'])
    else: check('...Ana\'s card says No headphones', ana_status == 'No headphones', d['band']['cards'])
    check('...counters for the players and what to fix', d['band']['counters'] and d['band']['counters'][0]['count'] == 4, d['band']['counters'])

    print('== the Band\'s cards change the engine')
    do('card %d mute' % MIKE, 400)
    r = rigs()
    check('Mute on Mike\'s card: his live electric is muted for everyone, the standby acoustic not', r[MIKE]['muted'] and not r[ACOUSTIC]['muted'], (r[MIKE]['muted'], r[ACOUSTIC]['muted']))
    check('...the card says Muted', next(c for c in dump()['band']['cards'] if c['id'] == MIKE)['allMuted'])
    do('card %d mute' % MIKE, 400)
    check('...and again: unmuted', not rigs()[MIKE]['muted'])
    do('card %d level -8' % SAM, 400)
    check('the headphone fader on Sam\'s card: his mix is -8 dB, Mike\'s is not', abs(person(SAM)['mix']['db'] + 8) < 0.06 and abs(person(MIKE)['mix']['db']) < 0.06, (person(SAM)['mix']['db'], person(MIKE)['mix']['db']))
    do('card %d level 0' % SAM, 300)
    y0 = send(SAM, YASH)['db']; s0 = send(SAM, SAM)['db']
    do('card %d moreme 4' % SAM, 400)
    check('More me +4 on Sam\'s card: his own bass up against the rest of his mix (%.1f -> %.1f, Yash %.1f -> %.1f)' % (s0, send(SAM, SAM)['db'], y0, send(SAM, YASH)['db']),
          send(SAM, SAM)['db'] - send(SAM, YASH)['db'] > s0 - y0 + 3.9, (send(SAM, SAM), send(SAM, YASH)))
    do('card %d moreme 0' % SAM, 300)
    c0 = person(MIKE)['mix'].get('click')
    do('card %d click' % MIKE, 400)
    check('the click button on Mike\'s card: whether he hears the click flips', person(MIKE)['mix'].get('click') == (not c0), (c0, person(MIKE)['mix']))
    do('card %d click' % MIKE, 300)
    do('card %d name' % SAM, 400)
    check('a click on Sam\'s name: his tab', dump()['tab'] == SAM)
    do('tab main', 300)
    check('the Main mix has two pages, Mix and Speakers output', [s['name'] for s in dump()['sections']] == ['mix', 'output'], dump()['sections'])
    check('...no chips on the Main mix', d['instruments'] == [], d['instruments'])
    ana = next(t for t in d['tabs'] if t['id'] == ANA)
    check('Ana\'s tab says what to fix (%s)' % ('no plugin: on one pair of outputs, not her headphones' if ONE_PAIR else 'no headphones chosen'), ana['warning'] != '' and not (ONE_PAIR and ('eadphones' in ana['warning'] or ana['warning'] == 'Hears nothing')), ana)
    check('no tab is cut by the next at 1440', all(a['rect']['x'] + a['rect']['w'] <= b['rect']['x'] for a, b in zip(d['tabs'], d['tabs'][1:])), [t['rect'] for t in d['tabs']])

    print('== a player\'s tab')
    do('tab %d' % MIKE, 500)
    d = dump()
    check('Mike\'s tab: his player, his chain, the AMP block chosen', d['tab'] == MIKE and d['player'] == MIKE and d['section'] == 'plugins' and d['chain']['visible'] and d['panel'] == 'amp', (d['tab'], d['section'], d['panel']))
    check('...no row of pages on a player\'s tab', d['sections'] == [], d['sections'])
    c = d['chain']
    check('...the chain says: input 1, Neural Amp Modeler, the Main mix level, his headphones on 3-4 (%s)' % c, c['inputNumber'] == '1' and 'Neural Amp Modeler' in c['amp'] and c['outputPair'] == '3-4' and c['outputLabel'] == "Mike's output", c)
    chips = d['instruments']
    check('...one chip per instrument: Electric and Acoustic', [c['id'] for c in chips] == [MIKE, ACOUSTIC], [(c['id'], c['name']) for c in chips])
    check('...the live one chosen, the acoustic on standby', chips[0]['selected'] and chips[0]['live'] and chips[1]['standby'] and not chips[1]['selected'], chips)
    check('...the acoustic\'s chip has Use this, the electric\'s none', chips[1]['pill'] and not chips[0]['pill'], chips)
    check('...the electric\'s chip says LIVE (a state, beside the standby one), the acoustic\'s not', chips[0]['liveTag'] and not chips[1]['liveTag'], chips)
    do('tab %d' % ANA, 400)
    chips = dump()['instruments']
    check('Ana\'s chips: keys and her microphone', [c['id'] for c in chips] == [ANA, MIC], chips)

    print('== every block')
    do('tab %d' % MIKE, 400)
    for block, panel in (('input', 'input'), ('amp', 'amp'), ('output', 'output')):
        do('chain ' + block, 400)
        d = dump()
        shown = {'input': d['input']['visible'], 'amp': d['amp']['visible'], 'output': d['headphones']['visible']}
        check('a click on the %s block: its panel, and only it' % block.upper(), d['panel'] == panel and shown[panel] and sum(shown.values()) == 1, shown)
    check('...the OUTPUT panel: sockets, and Mike\'s mix in small under them', d['headphones']['sockets'] > 0 and d['mixerCompact'] and d['headphones']['mix']['y'] > d['headphones']['strip']['y'], d['headphones'])
    do('chain speakers', 400)
    check('a click on SPEAKERS OUTPUT: the Main mix tab', dump()['tab'] == 'main')
    do('tab %d' % MIKE, 400)
    for key, page in (('i', 'input'), ('p', 'plugins'), ('x', 'output'), ('o', 'output')):
        do('key ' + key, 300)
        check('key %s opens %s' % (key.upper(), page), dump()['section'] == page)
    do('key 2', 300)
    check('key 2: the second player\'s tab (Sam), on the block last shown', dump()['tab'] == SAM and dump()['section'] == 'output', (dump()['tab'], dump()['section']))
    do('key 0', 300)
    check('key 0: the Main mix', dump()['tab'] == 'main')
    do('key b', 300)
    check('key B: the Band', dump()['tab'] == 'band')
    do('key 1', 300); do('key p', 300)
    d = dump()
    check('Plugins: the electric\'s built-in amp, the plugin place shows it', d['screen']['shown'] == MIKE and 'Neural Amp Modeler' in d['pluginHead'], (d['screen'].get('shown'), d['pluginHead']))

    print('== Revision F: the chain down the left, the window at the right')
    do('tab %d' % MIKE, 300); do('chain amp', 600)
    d = dump(); c = d['chain']; win = d['window']
    order = [c[k]['y'] for k in ('inputBox', 'ampBox', 'speakersBox', 'outputBox')]
    check('the chain is a column at the left (%d wide), top to bottom: input, amp, speakers, %s' % (c['rect']['w'], "Mike's output"),
          c['rect']['w'] == 236 and order == sorted(order) and all(c[k]['x'] < c['rect']['x'] + 236 for k in ('inputBox', 'ampBox', 'outputBox')), (c['rect'], order))
    check('...the window fills the rest of the width and the height, right of the column', win['x'] == c['rect']['x'] + c['rect']['w'] and win['x'] + win['w'] >= 1440 - 24 - 1
          and win['h'] >= c['rect']['h'] - 1, (c['rect'], win))
    check('...the chosen block (AMP) joins the window like a tab', c['join'] == '%d %d' % (c['ampBox']['y'] - c['rect']['y'], c['ampBox']['y'] - c['rect']['y'] + c['ampBox']['h']), (c['join'], c['ampBox']))
    well = d['pluginWell']
    check('the amp plugin gets %d of 900 high (at least 60 %%), %d of 1440 wide' % (well['h'], well['w']), well['h'] >= 540 and well['w'] >= 1000, well)
    do('chain input', 400)
    d = dump(); sockets = d['input'].get('sockets', [])
    print('        the input sockets: %s' % [(s['channel'] + 1, s['who'], s['mine']) for s in sockets])
    check('the INPUT window has the interface\'s input sockets, each named by what is on it, the electric\'s marked',
          sockets == [] or any(s['mine'] and 'Electric' in s['who'] for s in sockets), sockets)
    if len(sockets) >= 2:
        other = next(s for s in sockets if not s['mine'])
        before = rigs()[MIKE]['input']
        do('insocket %d' % other['channel'], 500)
        check('a click on input socket %d: the electric comes in there' % (other['channel'] + 1), rigs()[MIKE]['input'] == other['channel'], rigs()[MIKE]['input'])
        do('insocket %d' % before, 400)
        check('...and back', rigs()[MIKE]['input'] == before)

    print('== an instrument\'s effects, from the Stage')
    PLAIN, LATE, LATE_HARD = 'Test effect', 'Late test effect', 'Late test effect, no bypass'
    def fx(i=MIKE): return rigs()[i].get('effects', [])
    def settle(i=MIKE):
        for _ in range(40):
            if not any(e['loading'] for e in fx(i)): return
            time.sleep(0.15)
    do('chain amp', 300)
    check('Mike\'s electric has no effects yet; + shows', fx() == [] and dump()['chain']['add'] is not None, fx())
    do('fx menu', 300)
    offered = dump()['menu'].split('|')
    check('+ offers the effect plugins (the test copy\'s own among them)', all(n in offered for n in (PLAIN, LATE, LATE_HARD)), offered)
    do('chain add', 400)
    d = dump()
    check('+ clicked: the effects are chosen in the window at the right (no menu), + joined to it', d['panel'] == 'chooser' and d['chooser']['visible']
          and d['chain']['join'] == '%d %d' % (d['chain']['add']['y'] - d['chain']['rect']['y'], d['chain']['add']['y'] - d['chain']['rect']['y'] + d['chain']['add']['h']), (d['panel'], d['chain']['join']))
    do('fx key escape', 300)
    check('...Escape: the AMP again', dump()['panel'] == 'amp', dump()['panel'])
    do('fx choose ' + PLAIN, 800); settle()
    d = dump(); e = fx()
    check('...a tile chosen: the chooser went at once and the effect\'s window said it was loading', d['chooser']['afterPick'] == 'loading', d['chooser'])
    check('an effect chosen from +: the engine has it after the amp, on', [(x['name'], x['on']) for x in e] == [(PLAIN, True)], e)
    check('...it is in the column and chosen, its window open at the right', d['panel'] == 'effect' and d['chain']['effects'][0]['chosen'] and d['effectPanel']['id'] == e[0]['id'], (d['panel'], d['chain'].get('effects'), d['effectPanel']))
    check('...the effect\'s window joins its row', d['chain']['join'] == '%d %d' % (d['chain']['effects'][0]['rect']['y'] - d['chain']['rect']['y'], d['chain']['effects'][0]['rect']['y'] - d['chain']['rect']['y'] + d['chain']['effects'][0]['rect']['h']), d['chain']['join'])
    check('...and its place was given the effect', d['effectPanel']['told'] == e[0]['id'], d['effectPanel'])
    do('fx switch', 400)
    check('On clicked: the effect is off in the engine, and the row says so', not fx()[0]['on'] and not dump()['chain']['effects'][0]['on'], fx())
    do('fx switch', 400)
    check('...and on again', fx()[0]['on'], fx())
    do('fx choose ' + LATE, 800); settle()
    e = fx(); d = dump()
    check('a second one goes after the first, and is shown', [x['name'] for x in e] == [PLAIN, LATE] and d['effectPanel']['id'] == e[1]['id'], (e, d['effectPanel'].get('id')))
    first, second = e[0]['id'], e[1]['id']
    do('fx drag 1 0', 600)
    check('the second dragged above the first in the column: the engine\'s order follows', [x['id'] for x in fx()] == [second, first], fx())
    do('chain menu 0', 300)
    check('an effect\'s right-click menu: open, off, move, remove', dump()['menu'].split('|') == ['Open', 'Turn off', 'Move up (dim)', 'Move down', 'Remove'], dump()['menu'])
    do('chain fx 1', 400)
    check('a click on an effect\'s row: its window', dump()['effectPanel']['id'] == first and dump()['panel'] == 'effect', dump()['effectPanel'])
    do('chain amp', 300); do('chain fx 0', 300)

    print('== while a take is recorded')
    do('pretend on', 400)
    d = dump()
    check('+ is dim, and Remove and Change... in the effect\'s window', d['chain']['addDim'] and not d['effectPanel']['removeEnabled'] and not d['effectPanel']['changeEnabled'], (d['chain']['addDim'], d['effectPanel']))
    check('...Remove says why', 'not while recording' in d['effectPanel']['removeTip'].lower(), d['effectPanel']['removeTip'])
    out = do('fx choose ' + PLAIN, 300)
    check('...+ adds nothing', out != 'ok' and len(fx()) == 2, (out, fx()))
    out = do('fx drag 0 1', 400)
    check('...a drag moves nothing', [x['id'] for x in fx()] == [second, first], fx())
    do('chain menu 0', 300)
    check('...the menu\'s Move and Remove are dim, Turn off is not', dump()['menu'].split('|') == ['Open', 'Turn off', 'Move up (dim)', 'Move down (dim)', 'Remove (dim)'], dump()['menu'])
    do('fx switch', 400)
    check('...On still works during a take', not next(x for x in fx() if x['id'] == second)['on'], fx())
    do('fx switch', 300)
    do('pretend off', 300)
    do('fx choose ' + LATE_HARD, 800); settle()
    hard = fx()[-1]['id']
    lr.cmd(a='pretendTake', on=True, wait=0.3)
    out = do('fx switch', 500)
    d = dump()
    check('an effect that delays the sound and cannot pass it by itself: On is refused during a take, and the line says why',
          next(x for x in fx() if x['id'] == hard)['on'] and 'Not while recording' in d['said'], (fx(), d['said']))
    lr.cmd(a='pretendTake', on=False, wait=0.3)

    print('== removing, and at most four')
    do('fx choose ' + PLAIN, 800); settle()
    d = dump()
    check('four effects: + is gone', len(fx()) == 4 and d['chain']['add'] is None, (len(fx()), d['chain'].get('add')))
    shown = d['effectPanel']['id']
    do('fx remove', 600)
    d = dump()
    check('Remove: out of the engine, and the one before it is shown', shown not in [x['id'] for x in fx()] and len(fx()) == 3 and d['effectPanel'].get('id') == hard, (fx(), d['effectPanel'].get('id')))
    for _ in range(3): do('fx remove', 500)
    d = dump()
    check('...the rest removed: no effects, the AMP shown again', fx() == [] and d['panel'] == 'amp', (fx(), d['panel']))

    print('== the input meter: what comes in, before the plugin')
    # The engine meters an instrument's input before its plugin (studio::MemberFeed::readInputPeak -> Member::inputLevel),
    # and the Input page shows that. A made-up signal stands in for the socket (the Studio's test aid, inside the copy,
    # which is muted: nothing is heard).
    do('chain input', 400)
    d = dump()['input']
    check('the dump has the engine\'s figure for what comes in, the sound after the plugin, and the Clip light',
          all(isinstance(d.get(k), (int, float)) and not isinstance(d.get(k), bool) for k in ('level', 'after', 'bar', 'loudest')) and isinstance(d.get('clipped'), bool), d)
    check('the electric plays through a plugin and its bar is what comes in: AIM, the interface drawing with GAIN (on an interface; none for the Mac\'s own microphone)',
          d['trueInput'] and d['shows'] == 'input' and d['aimHere'] and d['card'] == d.get('onInterface', True), d)
    lr.studio('signal', member=MIKE, mode='silence', wait=2.0)
    do('input clip', 200)
    d = dump()['input']
    check('nothing coming in: the meter is at its floor (%.1f dB), the bar empty, the Clip light out' % d['level'], d['level'] <= -99.9 and d['bar'] < 0.01 and not d['clipped'] and not d['clipLight'], d)
    lr.studio('signal', member=MIKE, mode='sine', level=0.25, frequency=440, wait=1.0)   # 0.25 is -12.04 dB
    d = dump()['input']
    check('a tone of -12 dB coming in: the meter reads %.2f dB, the bar stands there (%.3f), no Clip' % (d['level'], d['bar']),
          abs(d['level'] + 12.04) < 0.2 and abs(d['bar'] - (1 - 12.04 / 40)) < 0.01 and not d['clipped'] and not d['clipLight'], d)
    do('chain mute', 2000)
    d = dump()['input']
    check('muted for everyone: the sound after the plugin is gone (%.1f dB); what comes in still reads %.2f dB' % (d['after'], d['level']),
          rigs()[MIKE]['muted'] and d['after'] <= -99.9 and abs(d['level'] + 12.04) < 0.2, d)
    do('chain mute', 400)
    lr.studio('signal', member=MIKE, mode='sine', level=1.0, frequency=440, wait=0.8)
    d = dump()['input']
    check('full scale coming in (%.2f dB): the Clip light' % d['level'], d['clipped'] and d['clipLight'] and d['level'] > -0.1, d)
    lr.studio('signal', member=MIKE, mode='silence', wait=2.0)
    d = dump()['input']
    check('...stays lit when the sound has gone', d['clipped'] and d['clipLight'] and d['level'] <= -99.9, d)
    do('input clip', 300)
    d = dump()['input']
    check('...until the light is clicked', not d['clipped'] and not d['clipLight'], d)
    lr.studio('signal', member=MIKE, mode='off', wait=0.3)
    check('...and the electric is not left muted', not rigs()[MIKE]['muted'])
    do('tab %d' % ANA, 400); do('chain input', 400)
    d = dump()['input']
    check('Ana\'s keys are played over MIDI: nothing comes in to meter, the bar is the sound after the plugin',
          not d['trueInput'] and d['shows'] == 'afterPlugin' and not d['aimHere'] and not d['card'] and d['level'] <= -99.9, d)
    do('tab %d' % MIKE, 400); do('chain amp', 400)

    print('== a chip is only a selection (the beginner-advocate\'s MUST 4)')
    do('instrument %d' % ACOUSTIC, 500)
    d = dump(); r = rigs()
    check('the acoustic chosen: selected, and still on standby (the electric is still live)', d['instrument'] == ACOUSTIC and not r[ACOUSTIC]['live'] and r[MIKE]['live'], (d['instrument'], r[ACOUSTIC]['live'], r[MIKE]['live']))
    do('pill %d' % ACOUSTIC, 600)
    r = rigs(); d = dump()
    check('Use this on the acoustic\'s chip: the acoustic is live, the electric on standby, Use this now on the electric', r[ACOUSTIC]['live'] and not r[MIKE]['live'] and {c['id']: c['pill'] for c in d['instruments']} == {MIKE: True, ACOUSTIC: False}, (r[ACOUSTIC]['live'], r[MIKE]['live'], d['instruments']))
    do('live %d' % MIKE, 600); do('instrument %d' % MIKE, 300)
    check('...and back', rigs()[MIKE]['live'])
    do('chipmenu %d' % ACOUSTIC, 200)
    check('a chip\'s right-click menu: rename, make live, remove', dump()['menu'].split('|') == ['Rename...', 'Make live', 'Remove Acoustic...'], dump()['menu'])

    print('== the controls land where they say')
    do('chain input', 300)
    run('do stagetab input menu x', 'wait 200')
    menu = dump()['menu'].split('|')
    items = [i for i in menu if (i.startswith('Input ') and '+' not in i) or i == 'No input']   # (a copy on a Mac with one input: No input is the other choice)
    print('        the input menu: %s' % menu)
    before = rigs()
    wanted = next((i for i in items if i.startswith('Input ') and i != 'Input %d' % (before[MIKE]['input'] + 1)), None) or next((i for i in items if i == 'No input'), None)
    if wanted is None:
        check('the input menu offers another input (the copy\'s audio device has one)', False, items)
    else:
        do('input choose ' + wanted, 500)
        r = rigs()
        check('Comes in on -> %s: the electric\'s input changed (%d -> %d), the acoustic\'s did not' % (wanted, before[MIKE]['input'], r[MIKE]['input']),
              r[MIKE]['input'] != before[MIKE]['input'] and r[ACOUSTIC]['input'] == before[ACOUSTIC]['input'], (r[MIKE]['input'], r[ACOUSTIC]['input']))
        d = dump()
        check('...the INPUT panel says it, and the block its number', d['input']['field'].endswith(wanted.split(' ')[-1]) and d['chain']['inputNumber'] == wanted.split(' ')[-1] if wanted != 'No input' else d['chain']['inputNumber'] == '', (d['input']['field'], d['chain']['inputNumber']))
        do('input choose Input %d' % (before[MIKE]['input'] + 1), 400)

    do('chain output', 400)
    sam_before = send(SAM, YASH)['db']
    out = do('mixer fader %d -7' % YASH, 500)
    check('a fader in Mike\'s OUTPUT panel: Yash in Mike\'s mix is -7 dB', abs(send(MIKE, YASH)['db'] + 7) < 0.06, send(MIKE, YASH))
    check('...Sam\'s mix did not change', abs(send(SAM, YASH)['db'] - sam_before) < 0.06, send(SAM, YASH))
    check('...and the Main mix did not either', abs(rigs()[YASH]['db']) < 0.06, rigs()[YASH]['db'])

    do('chain mute', 400)
    r = rigs()
    check('the mute node: the electric is muted for everyone, nothing else', r[MIKE]['muted'] and not r[ACOUSTIC]['muted'], (r[MIKE]['muted'], r[ACOUSTIC]['muted']))
    check('...and it is the instrument\'s, not a mix\'s', not send(MIKE, MIKE)['mutedHere'])
    do('key m', 400)
    check('key M takes it back (one meaning on every page: mute for everyone)', not rigs()[MIKE]['muted'])
    do('chain output', 300); do('key m', 400)
    check('...the same with the OUTPUT panel open', rigs()[MIKE]['muted'])
    do('key m', 300)

    print('== output')
    do('chain output', 400)
    d = dump(); plates = d['headphones']['plates']
    print('        the sockets: %s' % plates)
    check('the OUTPUT panel lists the outputs as sockets and pairs', len(plates) >= 1 and d['headphones']['sockets'] >= 2, d['headphones'])
    do('socket -1', 500)
    # (on a device with one pair of outputs a player with no outputs hears the Main mix, and the block says so, not Off:
    #  needs::hearsMainMix, Design/11-first-run.md "As built". The made-up sockets above do not change what the device has.)
    unset = 'Main mix' if len([o for o in state()['outputs'] if o['code'] < 1000]) <= 2 else 'Off'
    check('Off: Mike\'s mix has no outputs of its own, the block says %s' % unset, person(MIKE)['mix']['output'] == -1 and dump()['chain']['outputProblem'] == unset, (person(MIKE)['mix'], dump()['chain']))
    other = next((p for p in plates if p['code'] >= 0 and p['code'] != 1001), None)
    do('socket %d' % other['code'], 500)
    check('a socket chosen: Mike\'s mix plays from it (%d)' % other['code'], person(MIKE)['mix']['output'] == other['code'], person(MIKE)['mix'])
    check('...and the OUTPUT block says it', dump()['chain']['outputPair'] != '3-4', dump()['chain'])
    do('output choose 1001', 400)
    check('...back to 3-4', person(MIKE)['mix']['output'] == 1001, person(MIKE)['mix'])
    do('tab %d' % ANA, 300)
    d = dump()
    check('Ana\'s OUTPUT block says %s' % unset, d['chain']['outputProblem'] == unset, d['chain'])

    print('== AMP | DI')
    do('tab %d' % SAM, 300); do('chain amp', 400)
    d = dump()
    check('Sam\'s bass: AMP | DI shows, AMP lit', d['amp']['switch'] and not d['amp']['di'], d['amp'])
    do('di %d on' % SAM, 800)
    d = dump(); r = rigs()
    check('DI: no plugin, the chain says DI', not r[SAM].get('plugin') and d['chain']['amp'] == 'DI' and d['amp']['di'], (r[SAM].get('plugin'), d['chain']['amp']))
    do('di %d off' % SAM, 1500)
    d = dump(); r = rigs()
    check('AMP again: Neural Amp Modeler is back', 'Neural Amp Modeler' in str(r[SAM].get('plugin')) and 'Neural Amp Modeler' in d['chain']['amp'], (r[SAM].get('plugin'), d['chain']['amp']))
    do('tab %d' % YASH, 300); do('chain amp', 400)
    check('Yash\'s drums (MIDI): no AMP | DI, the chain says ?', not dump()['amp']['switch'] and dump()['chain']['amp'] == '?', dump()['amp'])

    print('== the Main mix')
    do('tab main', 300); do('section output', 400)
    d = dump()
    check('Main mix Speakers output: the speakers\' list and the Output master', d['output']['visible'] and d['output']['rows'][0]['code'] == -1, d['output'])
    do('knob output -3', 400)
    check('Output master -3: the knob, the page row and the Main mix agree', abs(dump()['output']['knob'] + 3) < 0.06 and abs(dump()['pageRowLevel'] + 3) < 0.06, (dump()['output']['knob'], dump()['pageRowLevel']))
    do('knob output 0', 300)
    do('section mix', 300)
    run('do mixertab mix %d' % SAM, 'wait 400')
    d = dump()
    check('a mix asked for by the window (Cmd 2, a phone, "No headphones"): that player\'s tab, OUTPUT', d['tab'] == SAM and d['panel'] == 'output', (d['tab'], d['panel']))

    print('== adding')
    do('attachmenu %d' % MIKE, 200)
    check('the + chip offers a microphone, a source and the instruments', 'Microphone' in dump()['menu'] and 'Acoustic guitar' in dump()['menu'], dump()['menu'])
    do('addinstrument %d keys' % MIKE, 600)
    d = dump()
    keys = [c for c in d['instruments'] if c['name'].startswith('Keys')]
    check('an instrument added on Mike\'s tab: its chip is there and chosen, on INPUT', d['tab'] == MIKE and keys and keys[0]['selected'] and d['section'] == 'input', ([(c['name'], c['selected']) for c in d['instruments']], d['section']))
    check('...it came in on standby (adding never changes what is heard)', keys and keys[0]['standby'], keys)
    do('remove %d now' % keys[0]['id'], 500)
    check('...removed again', all(not c['name'].startswith('Keys') for c in dump()['instruments']))
    do('tab add', 400)
    d = dump()
    check('+ ADD PLAYER: the temporary tab, What do they play?', d['tab'] == 'add' and d['tabs'][-2]['id'] == 'add', [t['id'] for t in d['tabs']])
    do('add bass', 800)
    d = dump(); band = state()['members']
    check('a tile chosen: a new player with a bass, their tab open on Input', len(band) == 5 and d['tab'] == band[-1]['id'] and d['section'] == 'input', (len(band), d['tab'], d['section']))
    do('remove %d now' % band[-1]['id'], 600)
    check('...removed again: the Main mix shows', len(state()['members']) == 4 and dump()['tab'] == 'main', (len(state()['members']), dump()['tab']))
    do('tab band', 400)
    check('the Band: four cards again', len(dump()['band']['cards']) == 4, dump()['band']['cards'])

    print('== mute and live from the phone (one meaning everywhere)')
    do('tab %d' % SAM, 400)
    lr.cmd(a='mute', id=SAM, on=True, wait=0.5)
    d = dump()
    check('the phone mutes Sam\'s bass: his chain\'s mute node says so', rigs()[SAM]['muted'] and d['chain']['muted'], (rigs()[SAM]['muted'], d['chain']['muted']))
    do('mute %d' % SAM, 400)
    check('...and the Stage takes it back', not rigs()[SAM]['muted'] and not dump()['chain']['muted'])
    do('tab %d' % MIKE, 400)
    lr.cmd(a='live', owner=MIKE, id=ACOUSTIC, wait=0.6)
    chips = {c['id']: c for c in dump()['instruments']}
    check('the phone makes the acoustic live: its chip is live, the electric\'s on standby', chips[ACOUSTIC]['live'] and chips[MIKE]['standby'], chips)
    do('standby %d' % ACOUSTIC, 500)
    r = rigs()
    check('Standby on the live acoustic: nothing of Mike\'s is live now', not r[ACOUSTIC]['live'] and not r[MIKE]['live'], (r[ACOUSTIC]['live'], r[MIKE]['live']))
    do('live %d' % MIKE, 500); do('instrument %d' % MIKE, 300)
    check('...and the electric is live again', rigs()[MIKE]['live'])

    print('== names, and the right-click menus')
    lr.cmd(a='renameMember', owner=SAM, name='Samuel', wait=0.6)
    d = dump()
    tab = next(t for t in d['tabs'] if t['id'] == SAM)
    check('the phone renames Sam: his tab says SAMUEL', tab.get('name', '').lower() == 'samuel', tab)
    lr.cmd(a='renameMember', owner=SAM, name='Sam', wait=0.6)
    do('chipmenu %d' % MIKE, 200)
    check('the live chip\'s menu: rename, put on standby, remove', dump()['menu'].split('|') == ['Rename...', 'Put on standby', 'Remove Mike from the band...'], dump()['menu'])

    print('== warnings and the sign')
    d = dump()
    warned = {t['id']: t['warning'] for t in d['tabs'] if isinstance(t['id'], int)}
    # (hearing nothing comes first, beginner-advocate 2026-12-17: Ana's headphones are Off, Yash's outputs 7-8 are on an
    # interface only; both also have no plugin)
    if ONE_PAIR: check('Yash\'s tab and Ana\'s say what to fix, hearing nothing first (Ana, on one pair of outputs: not her headphones)', warned.get(YASH) in ('Hears nothing', 'No plugin chosen') and warned.get(ANA, '') != '' and 'eadphones' not in warned.get(ANA, ''), warned)
    else: check('Yash\'s tab and Ana\'s say what to fix, hearing nothing first (Ana: No headphones chosen)', warned.get(YASH) in ('Hears nothing', 'No plugin chosen') and warned.get(ANA) == 'No headphones chosen', warned)
    do('tab %d' % YASH, 400)
    d = dump()
    check('...on Yash\'s tab the chain says it: no plugin', d['chain']['amp'] == '?', d['chain'])
    w = window()
    n = w.get('needs', {})
    print('        the sign: %r; the list: %s' % (n.get('sign'), n.get('list')))
    check('the sign over Record take says how many are left out, and the list says who and why', n.get('sign', '').endswith('not recorded') and any("Yash's drums will not be recorded" in t for t in n.get('list', [])), (n.get('sign'), n.get('list')))

    print('== the plugin place')
    do('tab %d' % MIKE, 300); do('chain amp', 500)
    s0 = dump()['screen']
    check('the electric\'s plugin is shown in its place', s0['state'] == 'plugin', s0['state'])
    do('screen press window', 1500)
    s0 = dump()['screen']
    check('Own window: the place says where it is, with Bring it to the front and Show it here', s0['state'] == 'ownWindow' and [s0.get('message', {}).get('first'), s0.get('message', {}).get('second')] == ['Bring it to the front', 'Show it here'], s0.get('message'))
    do('tab %d' % SAM, 400); do('tab %d' % MIKE, 400)
    check('...going to another tab and back leaves it there', dump()['screen']['state'] == 'ownWindow')
    do('screen press second', 900)
    check('...Show it here brings it back', dump()['screen']['state'] == 'plugin', dump()['screen']['state'])

    print('== the phone adds and removes players while a tab is open')
    do('tab %d' % MIKE, 400)
    n0 = len(state()['members'])
    lr.cmd(a='addMember', type='bass', acoustic=False, wait=1.0)
    d = dump(); band = state()['members']
    check('the phone adds a player: a tab for them, Mike\'s tab stays open (%d -> %d)' % (n0, len(band)), len(band) == n0 + 1 and d['tab'] == MIKE and band[-1]['id'] in [t['id'] for t in d['tabs']], (len(band), d['tab']))
    new = band[-1]['id']
    lr.cmd(a='removeMember', owner=new, wait=1.0)
    d = dump()
    check('...and removes them: their tab goes, Mike\'s stays open', d['tab'] == MIKE and new not in [t['id'] for t in d['tabs']], (d['tab'], [t['id'] for t in d['tabs']]))
    lr.cmd(a='addMember', type='keys', acoustic=False, wait=1.0)
    new = state()['members'][-1]['id']
    do('tab %d' % new, 400)
    lr.cmd(a='removeMember', owner=new, wait=1.0)
    d = dump()
    check('the phone removes the player shown: the Main mix, and the line says who went (%r)' % d['said'], d['tab'] == 'main' and d['said'].endswith('is not in the band now.'), (d['tab'], d['said']))

    print('== a restart keeps names, instruments, inputs and plugins')
    before = {m['id']: (m['name'], [(r['id'], r['label'], r.get('input'), r.get('plugin'), r['live']) for r in m['rig']]) for m in state()['members']}
    run('do engine save', 'wait 600')   # (written now: a copy stopped a moment after a change may not have saved it yet)
    lr.stop(); time.sleep(1)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    pid = lr.start(wait_for_kit=False); time.sleep(3)
    run('do tab stage', 'size 1440 900', 'wait 800')
    after = {m['id']: (m['name'], [(r['id'], r['label'], r.get('input'), r.get('plugin'), r['live']) for r in m['rig']]) for m in state()['members']}
    check('the band after a restart is the band before it', after == before, (before, after))
    d = dump()
    check('...the Stage opens on the Band with a tab per player', d['tab'] == 'band' and [t['id'] for t in d['tabs']] == ['band', 'main', MIKE, SAM, YASH, ANA, 'addButton'], [t['id'] for t in d['tabs']])

    print('== a plugin chosen from the list (owner, 2026-12-17: the list closes, "Loading" shows in the plugin\'s window)')
    do('tab %d' % SAM, 400); do('di %d on' % SAM, 600); do('chain amp', 500)
    do('list', 500)
    d = dump()
    check('Change... shows the plugin list in the plugin\'s place', d['screen']['list'], d['screen'].get('view'))
    r = do('screen gear press plugin Neural Amp Modeler', 600)   # (the list's row, clicked)
    d = dump()
    check('...choosing one closes the list at once', not d['screen']['list'] and d['screen']['view'] == 'sound', (r, d['screen'].get('view'), d['screen'].get('list')))
    check('...and the plugin\'s window shows it (loading, then the plugin)', d['screen']['state'] in ('loading', 'plugin', 'elsewhere', 'noWindow'), d['screen'].get('state'))
    check('...Sam\'s bass plays through it', (rigs()[SAM].get('plugin') or '').startswith('Neural Amp Modeler'), rigs()[SAM].get('plugin'))
    do('list', 500)
    do('screen gear press plugin Neural Amp Modeler', 600)   # (the one in use, chosen again)
    d = dump()
    check('...choosing the plugin already in use closes the list too', not d['screen']['list'] and d['screen']['view'] == 'sound', (d['screen'].get('view'), d['screen'].get('list')))
    do('di %d off' % SAM, 600)   # (as the band was: the checks after this one read Sam's amp)

    print('== 1240 wide')
    run('size 1240 760', 'wait 600')
    d = dump()
    check('at 1240 the tab row still holds every tab', len(d['tabs']) == 7 and d['tabs'][-1]['rect']['x'] + d['tabs'][-1]['rect']['w'] <= 1240, [t['rect'] for t in d['tabs']])
    do('tab %d' % MIKE, 400); do('chain amp', 500)
    d = dump()
    check('at 1240 the column is 220 wide and its blocks fit above the footer', d['chain']['rect']['w'] == 220 and d['chain']['outputBox']['y'] + d['chain']['outputBox']['h'] <= 760 - 28, d['chain'])
    check('...the amp plugin gets %d of 760 high' % d['pluginWell']['h'], d['pluginWell']['h'] >= 430, d['pluginWell'])
    do('tab band', 400)
    d = dump()
    check('...and the Band\'s four cards fit', d['band']['cards'][-1]['rect']['x'] + d['band']['cards'][-1]['rect']['w'] <= 1240 and all(c['rect']['y'] + c['rect']['h'] <= 760 - 28 for c in d['band']['cards']), [c['rect'] for c in d['band']['cards']])
finally:
    lr.stop()

print('== a plugin that is missing, and one that will not load')
import xml.etree.ElementTree as ET
f = lr.DATA + '/session.xml'; tree = ET.parse(f)
broken = lr.WORK + '/failed/Broken Amp.vst3'; shutil.rmtree(lr.WORK + '/failed', ignore_errors=True); os.makedirs(broken)
for m in tree.getroot().findall('Member'):
    p = m.find('PLUGIN')
    if p is None: continue
    if int(m.get('id')) == MIKE: p.set('file', lr.WORK + '/failed/Gone Amp.vst3'); p.set('format', 'VST3'); p.set('name', 'Gone Amp')
    if int(m.get('id')) == SAM:  p.set('file', broken); p.set('format', 'VST3'); p.set('name', 'Broken Amp')
tree.write(f, encoding='UTF-8', xml_declaration=True)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
pid = lr.start(wait_for_kit=False); time.sleep(4)
try:
    run('do tab stage', 'size 1440 900', 'wait 600')
    do('tab %d' % MIKE, 400); do('chain amp', 800)
    s0 = dump()['screen']; print('        %s: %s' % (s0['state'], s0.get('message')))
    check('missing: the place says whose sound is silent, and offers another', s0['state'] == 'missing' and s0.get('message', {}).get('title') == "Mike's electric is silent." and s0['message'].get('first') == 'Choose another...', s0.get('message'))
    d = dump()
    check('...and Mike\'s tab carries a warning', next(t for t in d['tabs'] if t['id'] == MIKE)['warning'] != '', d['tabs'])
    do('tab %d' % SAM, 400); do('chain amp', 800)
    s0 = dump()['screen']; print('        %s: %s' % (s0['state'], s0.get('message')))
    check('will not load: Load it again, or another', s0['state'] in ('failed', 'missing') and s0.get('message', {}).get('title') == "Sam's bass is silent.", s0.get('message'))
    if s0['state'] == 'failed':
        do('screen press first', 2500)
        check('...Load it again tries, and says the same when it fails again', dump()['screen']['state'] == 'failed')
finally:
    lr.stop()

left = lr.running_test_copies()
print('no test copy is left running', left)
print('%d failed' % len(fails) if fails else 'all good')
sys.exit(1 if fails else 0)
