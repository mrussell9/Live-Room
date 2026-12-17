# The Stage as player tabs (Design/10-player-tabs.md; docs/stage-tabs-plan.md step a): the tab row, a player's chips
# and four pages, the Main mix tab, and that each control lands where it says. A silent test copy (Tests/lr.py,
# LIVEROOM_STAGE=tabs) of a made-up band shaped like the mock-up (Tests/fixtures/stage_tabs_band.xml); never the real
# app. Drives the Stage through `do stagetab ...` (StageTabs::test) and reads the band back from the copy's /state.
#   python3 Tests/stage_tabs.py
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

lr.STAGE = 'tabs'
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

    print('== the tab row')
    d = dump()
    ids = [t['id'] for t in d['tabs']]
    check('MAIN MIX first, one tab per player in the band\'s order, + ADD PLAYER last', ids == ['main', MIKE, SAM, YASH, ANA, 'addButton'], ids)
    check('the Stage opens on the Main mix, its Mix page', d['tab'] == 'main' and d['section'] == 'mix' and d['mixer'], (d['tab'], d['section'], d['mixer']))
    check('...the Main mix has two pages, Mix and Output', [s['name'] for s in d['sections']] == ['mix', 'output'], d['sections'])
    check('...no chips on the Main mix', d['instruments'] == [], d['instruments'])
    ana = next(t for t in d['tabs'] if t['id'] == ANA)
    check('Ana\'s tab says what to fix (no headphones chosen)', ana['warning'] != '', ana)
    check('no tab is cut by the next at 1440', all(a['rect']['x'] + a['rect']['w'] <= b['rect']['x'] for a, b in zip(d['tabs'], d['tabs'][1:])), [t['rect'] for t in d['tabs']])

    print('== a player\'s tab')
    do('tab %d' % MIKE, 500)
    d = dump()
    check('Mike\'s tab: his player, on Input', d['tab'] == MIKE and d['player'] == MIKE and d['section'] == 'input', (d['tab'], d['section']))
    check('...four pages: Input, Plugins, Mix, Output', [s['name'] for s in d['sections']] == ['input', 'plugins', 'mix', 'output'], [s['name'] for s in d['sections']])
    chips = d['instruments']
    check('...one chip per instrument: Electric and Acoustic', [c['id'] for c in chips] == [MIKE, ACOUSTIC], [(c['id'], c['name']) for c in chips])
    check('...the live one chosen, the acoustic on standby', chips[0]['selected'] and chips[0]['live'] and chips[1]['standby'] and not chips[1]['selected'], chips)
    check('...Input shows where the electric comes in', d['input']['visible'] and d['input']['field'] != '' and d['sections'][0]['sub'] == d['input']['field'], (d['input'], d['sections'][0]))
    do('tab %d' % ANA, 400)
    chips = dump()['instruments']
    check('Ana\'s chips: keys and her microphone', [c['id'] for c in chips] == [ANA, MIC], chips)

    print('== every page')
    do('tab %d' % MIKE, 400)
    for page in ('input', 'plugins', 'mix', 'output'):
        do('section ' + page, 400)
        d = dump()
        shown = {'input': d['input']['visible'], 'plugins': d['plugins'], 'mix': d['mixer'], 'output': d['output']['visible']}
        check('%s: shown, and only it' % page, d['section'] == page and shown[page] and sum(shown.values()) == 1, shown)
    for key, page in (('i', 'input'), ('p', 'plugins'), ('x', 'mix'), ('o', 'output')):
        do('key ' + key, 300)
        check('key %s opens %s' % (key.upper(), page), dump()['section'] == page)
    do('key 2', 300)
    check('key 2: the second player\'s tab (Sam), on the page last shown', dump()['tab'] == SAM and dump()['section'] == 'output', (dump()['tab'], dump()['section']))
    do('key 0', 300)
    check('key 0: the Main mix', dump()['tab'] == 'main')
    do('key 1', 300); do('key p', 300)
    d = dump()
    check('Plugins: the electric\'s built-in amp, the plugin place shows it', d['screen']['shown'] == MIKE and 'Neural Amp Modeler' in d['pluginHead'], (d['screen'].get('shown'), d['pluginHead']))

    print('== a chip is only a selection (the beginner-advocate\'s MUST 4)')
    do('instrument %d' % ACOUSTIC, 500)
    d = dump(); r = rigs()
    check('the acoustic chosen: selected, and still on standby (the electric is still live)', d['instrument'] == ACOUSTIC and not r[ACOUSTIC]['live'] and r[MIKE]['live'], (d['instrument'], r[ACOUSTIC]['live'], r[MIKE]['live']))
    check('...one bar under the page row says so, with Make live', d['standbyBar'] == 'Acoustic is on standby: Mike is heard on Electric.', d['standbyBar'])
    do('section mix', 300)
    check('...on every page', dump()['standbyBar'] != '')
    do('live %d' % ACOUSTIC, 600)
    r = rigs(); d = dump()
    check('Make live: the acoustic is live, the electric on standby, the bar gone', r[ACOUSTIC]['live'] and not r[MIKE]['live'] and d['standbyBar'] == '', (r[ACOUSTIC]['live'], r[MIKE]['live'], d['standbyBar']))
    do('live %d' % MIKE, 600); do('instrument %d' % MIKE, 300)
    check('...and back', rigs()[MIKE]['live'])
    do('chipmenu %d' % ACOUSTIC, 200)
    check('a chip\'s right-click menu: rename, make live, remove', dump()['menu'].split('|') == ['Rename...', 'Make live', 'Remove Acoustic...'], dump()['menu'])

    print('== the controls land where they say')
    do('section input', 300)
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
        check('...the Input page and the line under INPUT say it', d['input']['field'] == wanted and d['sections'][0]['sub'] == wanted, (d['input']['field'], d['sections'][0]['sub']))
        do('input choose Input %d' % (before[MIKE]['input'] + 1), 400)

    do('section mix', 400)
    sam_before = send(SAM, YASH)['db']
    out = do('mixer fader %d -7' % YASH, 500)
    check('a fader on Mike\'s Mix page: Yash in Mike\'s mix is -7 dB', abs(send(MIKE, YASH)['db'] + 7) < 0.06, send(MIKE, YASH))
    check('...Sam\'s mix did not change', abs(send(SAM, YASH)['db'] - sam_before) < 0.06, send(SAM, YASH))
    check('...and the Main mix did not either', abs(rigs()[YASH]['db']) < 0.06, rigs()[YASH]['db'])

    do('knob page -4.5', 400)
    check('In the Main mix (page row) on Mike\'s tab: the electric\'s Main mix level is -4.5', abs(rigs()[MIKE]['db'] + 4.5) < 0.06 and abs(rigs()[ACOUSTIC]['db']) < 0.06, (rigs()[MIKE]['db'], rigs()[ACOUSTIC]['db']))
    do('knob page 0', 300)

    do('switch mute', 400)
    r = rigs()
    check('Mute for everyone: the electric is muted, nothing else', r[MIKE]['muted'] and not r[ACOUSTIC]['muted'], (r[MIKE]['muted'], r[ACOUSTIC]['muted']))
    check('...and it is the instrument\'s, not a mix\'s', not send(MIKE, MIKE)['mutedHere'])
    do('key m', 400)
    check('key M takes it back (one meaning on every page: mute for everyone)', not rigs()[MIKE]['muted'])
    do('section output', 300); do('key m', 400)
    check('...the same on Output', rigs()[MIKE]['muted'])
    do('key m', 300)

    print('== output')
    do('section output', 400)
    d = dump(); rows = d['output']['rows']
    check('Output lists Off first, then the outputs, the chosen one marked', rows and rows[0]['code'] == -1 and sum(1 for r in rows if r['chosen']) == 1, rows)
    other = next((r for r in rows if r['code'] >= 1000 and not r['chosen'] and r['available']), None)
    if other is None:
        check('another pair to choose (the copy\'s audio device has one)', False, rows)
    else:
        do('output choose %d' % other['code'], 500)
        check('a row chosen: Mike\'s mix plays from %s' % other['text'], person(MIKE)['mix']['output'] == other['code'], person(MIKE)['mix'])
        do('output choose 1001', 400)
    do('knob output -6', 400)
    check('Mix level on Mike\'s Output: his mix is -6 dB, Sam\'s is not', abs(person(MIKE)['mix']['db'] + 6) < 0.06 and abs(person(SAM)['mix']['db']) < 0.06, (person(MIKE)['mix']['db'], person(SAM)['mix']['db']))
    do('knob output 0', 300)
    do('tab %d' % ANA, 300); do('section output', 400)
    d = dump()
    check('Ana\'s Output says no headphones are chosen (a warning on its page)', d['sections'][3]['warning'] and d['sections'][3]['sub'] == 'No headphones', d['sections'][3])

    print('== the Main mix')
    do('tab main', 300); do('section output', 400)
    d = dump()
    check('Main mix Output: the speakers\' list and the Output master', d['output']['visible'] and d['output']['rows'][0]['code'] == -1, d['output'])
    do('knob output -3', 400)
    check('Output master -3: the knob, the page row and the Main mix agree', abs(dump()['output']['knob'] + 3) < 0.06 and abs(dump()['pageRowLevel'] + 3) < 0.06, (dump()['output']['knob'], dump()['pageRowLevel']))
    do('knob output 0', 300)
    do('section mix', 300)
    run('do mixertab mix %d' % SAM, 'wait 400')
    d = dump()
    check('a mix asked for by the window (Cmd 2, a phone, "No headphones"): that player\'s tab, Mix', d['tab'] == SAM and d['section'] == 'mix', (d['tab'], d['section']))

    print('== adding')
    do('attachmenu %d' % MIKE, 200)
    check('the + chip offers a microphone, a source and the instruments', 'Microphone' in dump()['menu'] and 'Acoustic guitar' in dump()['menu'], dump()['menu'])
    do('addinstrument %d keys' % MIKE, 600)
    d = dump()
    keys = [c for c in d['instruments'] if c['name'].startswith('Keys')]
    check('an instrument added on Mike\'s tab: its chip is there and chosen, on Input', d['tab'] == MIKE and keys and keys[0]['selected'] and d['section'] == 'input', ([(c['name'], c['selected']) for c in d['instruments']], d['section']))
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

    print('== 1240 wide')
    run('size 1240 760', 'wait 600')
    d = dump()
    check('at 1240 the tab row still holds every tab', len(d['tabs']) == 6 and d['tabs'][-1]['rect']['x'] + d['tabs'][-1]['rect']['w'] <= 1240, [t['rect'] for t in d['tabs']])
finally:
    lr.stop()

left = lr.running_test_copies()
print('no test copy is left running', left)
print('%d failed' % len(fails) if fails else 'all good')
sys.exit(1 if fails else 0)
