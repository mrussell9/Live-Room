# A player's screen (Design/03-stage.md revision S): the header, the thin strip, what stands in the plugin's place when
# there is none to show, the warning line, the sign and its list. A silent test copy of the band with its own data folder
# (Tests/lr.py), with a keyboard player added who has nothing chosen; never the real app. Nothing is recorded: "during a
# take" is the Stage's own pretence (pick unrecorded on). The plugin's own view is not written yet: a placeholder stands
# there (Source/PluginPlace.h) and keeps the calls it is given, which are checked here. The second copy has a plugin whose
# file is missing, one that is there and will not load, and nine players.
#   python3 Tests/stage_screen.py [picture folder]     pictures of every state go there: they show makers' names, keep them out of git
import json, os, shutil, sys, time
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/build-art/handoff/player-screen'
DRIVE = lr.WORK + '/drive-stagescreen'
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
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))
def read(verb):
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab %s %s' % (verb, f)); return json.load(open(f))
def dump(): return read('dump')
def needs(): return read('windowdump')['needs']
def do(line, wait=400): return run('do stagetab ' + line, 'wait %d' % wait)
def shot(name): run('shot %s/%s.png' % (SHOTS, name))
def state(): time.sleep(0.3); return lr.get('/state')
def rigs(): return {r['id']: r for m in state()['members'] for r in m['rig']}
def settle(seconds=90):
    for _ in range(seconds * 2):
        if all(not r.get('loading') for r in rigs().values()): return True
        time.sleep(0.5)
    return False
def fits(what, s):
    """nothing in the header lies on anything else, in the order it stands"""
    items = sorted([(b['x'], b['x'] + b['w'], n) for n, b in s['items'].items()] + [(t['area']['x'], t['area']['x'] + t['area']['w'], t['name']) for t in s['tabs']])
    over = [(a, b) for a, b in zip(items, items[1:]) if a[1] > b[0]]
    check('%s: the header fits (%d wide)' % (what, s['bounds']['w']), s['overflow'] == 0 and not over and items[-1][1] <= s['bounds']['w'], (s['overflow'], over))

os.makedirs(SHOTS, exist_ok=True)
lr.fresh_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ['LIVEROOM_PLUGIN_PLACEHOLDER'] = '1'   # (the real plugin views have a test of their own)
pid = lr.start(wait_for_kit=False); time.sleep(3)
try:
    settle()
    run('do tab stage', 'size 1440 900', 'wait 600')
    band = state()['members']
    who = {m['name']: m for m in band}
    print('        the band: %s' % {m['name']: [(r['id'], r['label'], r.get('plugin'), r['live']) for r in m['rig']] for m in band})
    Y, M = who['Yash']['id'], next(m['id'] for m in band if any(r.get('type') == 'Drums' for r in m['rig']))
    electric = next(r['id'] for r in who['Yash']['rig'] if r['live'] and r['type'] != 'Vocals'); acoustic = next(r['id'] for r in who['Yash']['rig'] if r['label'] == 'Acoustic')

    print('== the whole room')
    d = dump()
    check('the app opens on the whole room: no screen, no thin strip', d['screens'] and not d['screen']['open'] and not d['screen']['visible'] and d['thin'] is None and d['selected'] == 0)
    check('its help line says what a click does', d['idleHelp'] == 'Click a player to open their sound', d['idleHelp'])
    shot('01-whole-room')

    print('== in')
    do('select %d' % electric, 900)
    d = dump(); s = d['screen']
    check('a player selected: their screen is open and has arrived', s['open'] and s['arrived'] and s['shown'] == electric, s)
    check('...over the room, 40 above the bottom of the Stage, the header 32 high', s['bounds']['h'] - s['body']['h'] == 32 and s['bounds']['w'] == 1440 and s['body']['h'] == 900 - 162, (s['bounds'], s['body']))
    check('...Player settings is closed at first', not s['settings'] and not d['inspectorShown'])
    check('...the plugin is named, with its preset and its own window', s['sound'] == rigs()[electric]['plugin'] and s['state'] == 'plugin' and s['presetShown'] and s['window'] != '', (s['sound'], s['state'], s['presetShown'], s['window']))
    check('...one tab per instrument, the shown one with its M', [t['id'] for t in s['tabs']] == [r['id'] for r in who['Yash']['rig']] and [t['muteShown'] for t in s['tabs']] == [t['shown'] for t in s['tabs']], s['tabs'])
    p = s['plugin']
    check('the plugin\'s place was told: not at rest, whose, at rest', p['calls'] == 'member %d; rest' % electric and p['live'] and p['atRest'], p)
    fits('Yash at 1440', s)
    thin = d['thin']
    check('the thin strip has everybody, names whole, M at least 9 from the name', thin is not None and len(thin) == len(band) and not any(t['nameCut'] for t in thin) and all(t['muteGap'] >= 9 for t in thin), thin)
    check('...Yash is the one selected in it', [t['name'] for t in thin if t['selected']] == ['Yash'])
    check('the help line says how to go back', d['idleHelp'].startswith('Click Whole room, top left'), d['idleHelp'])
    shot('02-yash')

    print('== the header does what it says')
    level = rigs()[electric]['db'] if 'db' in rigs()[electric] else None
    do('screen level -7.5')
    check('the level is the instrument\'s in the Main mix (%s -> %s)' % (level, rigs()[electric].get('db')), abs(rigs()[electric].get('db', 99) + 7.5) < 0.06, rigs()[electric])
    do('screen press mute %d' % electric)
    check('M mutes it for everyone', rigs()[electric].get('muted') is True, rigs()[electric])
    do('screen press tab %d' % acoustic, 700)
    d = dump(); s = d['screen']
    check('another tab shows that instrument and does not make it live', s['shown'] == acoustic and not rigs()[acoustic]['live'] and rigs()[electric]['live'])
    check('...the muted one keeps its M in sight', next(t['muteShown'] for t in s['tabs'] if t['id'] == electric))
    n = needs()
    check('...on standby: said in grey, with Make live', n['note'] == "Yash's acoustic is on standby: nobody hears it." and n['noteAction'] == 'Make live', n)
    fits('Yash\'s acoustic', s); shot('03-standby')
    run('do stagetab fix note', 'wait 600')
    check('...Make live makes it live, and the screen stays', rigs()[acoustic]['live'] and dump()['screen']['shown'] == acoustic and needs()['note'] == '', needs())
    do('screen press tab %d' % electric); run('do stagetab fix note', 'wait 500'); do('screen press mute %d' % electric)
    check('...and back', rigs()[electric]['live'] and not rigs()[electric]['muted'])
    do('screen press settings', 500)
    d = dump(); s = d['screen']
    check('Player settings opens beside the plugin, under the header, 300 wide', d['inspectorShown'] and s['body']['w'] == 1140 and d['inspector']['rect']['w'] == 300, (s['body'], d['inspectorShown']))
    titles = [x['title'] for x in d['inspector']['sections']]
    check('...with no Sound in it: that is in the header', 'Sound' not in titles and 'Input' in titles, titles)
    shot('04-settings')
    do('screen thin %d' % M, 700)
    d = dump(); s = d['screen']
    check('the thin strip goes to another player, at once, Player settings as it was', s['arrived'] and d['selected'] == s['shown'] and d['inspectorShown'], s)
    check('...the drummer\'s help line says where the band is recorded', 'Record take, top right' in d['idleHelp'], d['idleHelp'])
    check('...player to player, the plugin\'s place stays at rest', s['plugin']['calls'].split('; ')[-1] == 'member %d' % s['shown'] and s['plugin']['calls'].count('slide') == 0, s['plugin']['calls'])
    shot('05-drums-settings'); do('close')
    check('the x of Player settings closes it and leaves the player open', dump()['screen']['open'] and not dump()['inspectorShown'])
    run('size 1240 660', 'wait 600')
    for m in band:
        do('select %d' % next(r['id'] for r in m['rig'] if r['live']), 500); fits('%s at 1240' % m['name'], dump()['screen'])
    shot('06-smallest'); run('size 1440 900', 'wait 400')

    print('== its own window')
    do('select %d' % electric, 600); do('screen press window', 1500)
    s = dump()['screen']
    check('Own window: the body says where it is', s['state'] == 'ownWindow' and s['message']['title'].endswith('is open in its own window.') and [s['message']['first'], s['message']['second']] == ['Bring it to the front', 'Show it here'], s.get('message'))
    shot('07-own-window')
    do('select %d' % M, 600); do('select %d' % electric, 600)
    check('...going away and coming back leaves it there', dump()['screen']['state'] == 'ownWindow')
    do('screen press second', 900)
    check('...Show it here brings it back', dump()['screen']['state'] == 'plugin', dump()['screen']['state'])

    do('screen elsewhere on')
    s = dump()['screen']
    check('a copy that cannot show plugins here offers the plugin\'s own window', s['state'] == 'elsewhere' and s['message']['first'] == 'Open its window', s.get('message'))
    shot('15-elsewhere'); do('screen press first', 1500)
    check('...and it opens', dump()['screen']['state'] == 'ownWindow'); do('screen press second', 600); do('screen elsewhere off')

    print('== the scenes panel')
    do('popover on', 600); d = dump()
    check('over a plugin it is a window of its own', d['popover'] and d['popoverOwnWindow'], (d['popover'], d['popoverOwnWindow']))
    do('popover off', 400); do('select none', 900); do('popover on', 600); d = dump()
    check('...in the whole room it is inside the window, as before', d['popover'] and not d['popoverOwnWindow'], (d['popover'], d['popoverOwnWindow']))
    do('popover off', 400); do('select %d' % electric, 900)

    print('== a question over the plugin')
    do('remove %d' % electric, 500)
    check('asked about removing: the plugin is covered, not live', dump()['screen']['plugin']['covers'] == 'question' and not dump()['screen']['plugin']['live'], dump()['screen']['plugin'])
    do('answer 0', 500)
    check('...and back after Cancel', dump()['screen']['plugin']['covers'] == '' and dump()['screen']['plugin']['live'] and electric in rigs(), dump()['screen']['plugin'])

    print('== somebody with nothing chosen')
    do('add 3', 900)
    d = dump(); s = d['screen']; K = s['shown']; keys = rigs()[K]
    check('Add player ends on the new player\'s screen', s['open'] and s['state'] == 'plain', (K, s['state']))
    check('...keys with nothing to sound through say so', s['title'] == 'Keys make no sound yet.' and s['text'] == 'Choose a keyboard plugin to play through.', (s['title'], s['text']))
    rows = {r['caption']: r for r in s['rows']}
    check('...the lines', [r['caption'] for r in s['rows']] == ['Input', 'Sound coming in', 'Headphones', 'Record take'] and not rows['Input']['warns'] and rows['Record take']['text'] == 'Will not be recorded', s['rows'])
    check('...Player settings is open by itself', d['inspectorShown'])
    n = needs()
    check('the line says it, with the fix', n['line'] == "Keys will not be recorded: no plugin chosen." and n['action'] == 'Choose a plugin', n)
    check('...the sign counts whoever a take would lose, left of Record take', n['sign'].endswith('left out') and n['signRight'] <= n['recordX'], n)
    check('...nothing of the line is cut', not n['cut'])
    fits('the new player', s); shot('08-no-plugin')
    do('select none', 900)
    d = dump(); n = needs()
    check('in the whole room the line and the sign stay', n['line'] != '' and n['sign'] != '' and not d['screen']['visible'], n)
    check('...and the strip says why under the name', any('No plugin chosen' == r['line'] for m in d['markers'] for r in m['rows']), [r['line'] for m in d['markers'] for r in m['rows']])
    shot('09-room-left-out')
    print('        the list: %s' % n['list'])
    i = next(k for k, t in enumerate(n['list']) if 'no input chosen' in t) if any('no input chosen' in t for t in n['list']) else None
    if i is not None:
        run('do stagetab fix %d' % i, 'wait 900')
        d = dump()
        check('a fix opens that player, at the one place that mends it', d['screen']['open'] and d['inspectorShown'] and d['inspector']['openedRow'] == 'Source', (d['screen']['open'], d['inspectorShown']))
        do('select none', 700)

    print('== while a take is recorded (pretended)')
    do('select %d' % K, 700); do('pick unrecorded on', 600)
    n = needs()
    check('the line says what to do after Stop, without a link', n['line'].startswith("Keys are not being recorded: no plugin chosen. Press Stop, then choose a plugin.") and n['action'] == '', n)
    check('...the sign is in the top strip, left of the clock, which is whole', n['signRight'] <= n['clockX'] and n['signY'] < 36 and n['clockWhole'], n)
    shot('10-take'); run('size 1240 660', 'wait 500'); shot('11-take-smallest')
    n = needs(); check('...at 1240 too', n['signRight'] <= n['clockX'] and n['clockWhole'] and not n['cut'], n)
    run('size 1440 900', 'wait 300'); do('pick unrecorded off', 400)

    print('== keys')
    check('Escape goes back to the whole room', run('do stagetab key escape', 'wait 700') and not dump()['screen']['visible'])
    do('select %d' % electric, 700); do('select none', 900)
    c = dump()['screen']['plugin']['calls'].split('; ')[-4:]
    check('in and out, the plugin\'s place is told in order', c == ['member %d' % electric, 'rest', 'slide', 'member 0'], c)
    do('select %d' % electric, 600); do('sheet on', 900)
    d = dump()
    check('Add player: the screen goes away first, then the sheet', d['sheet'] and not d['screen']['visible'] and d['sheetState']['input'] in ('', 'Choose an input'), d.get('sheetState'))
    shot('12-add-player'); do('sheet off', 400)

    print('== on the other tabs')
    run('do tab mixer', 'wait 600'); shot('13-mixes'); run('do tab studio', 'wait 900'); shot('14-studio'); run('do tab stage', 'wait 500')
    check('after the Mixes and Studio tabs the Stage is as it was: the whole room', dump()['selected'] == 0)
    time.sleep(1.5)
finally:
    lr.stop()

print('== a plugin that is missing, one that will not load, and nine players')
f = lr.DATA + '/session.xml'; tree = ET.parse(f)
broken = lr.WORK + '/failed/Broken Drums.vst3'; shutil.rmtree(lr.WORK + '/failed', ignore_errors=True); os.makedirs(broken)
for m in tree.getroot().findall('Member'):
    if int(m.get('id')) == electric: m.find('PLUGIN').set('file', lr.WORK + '/failed/Gone Amp.vst3')
    if int(m.get('id')) == M: m.find('PLUGIN').set('file', broken)
tree.write(f, encoding='UTF-8', xml_declaration=True)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
lr.start(wait_for_kit=False); time.sleep(3)
try:
    settle(); run('do tab stage', 'size 1440 900', 'wait 600')
    do('select %d' % electric, 800)
    d = dump(); s = d['screen']; print('        %s' % s.get('message'))
    check('missing: whose sound is silent, what is missing, and one way on', s['state'] == 'missing' and s['message']['title'] == "Yash's electric is silent." and s['message']['first'] == 'Choose another...', s.get('message'))
    check('...the plugin\'s place is not shown', s['sound'] != '' and s['state'] != 'plugin'); shot('16-missing')
    do('select %d' % M, 800)
    s = dump()['screen']; print('        %s' % s.get('message'))
    check('failed: Load it again, or another', s['state'] == 'failed' and s['message']['title'] == "Mason's drums are silent." and [s['message']['first'], s['message']['second']] == ['Load it again', 'Choose another...'], s.get('message'))
    shot('17-failed'); do('screen press first', 2500)
    check('...Load it again tries, and says the same when it fails again', settle() and dump()['screen']['state'] == 'failed')
    n = needs(); print('        %s' % n['list'])
    check('the line and the list say both, and what is kept only where that is known', any("Yash's electric" in t for t in n['list']) and any("Mason's drums" in t for t in n['list']) and not any('still kept' in t and 'electric' in t for t in n['list']), n['list'])
    lr.cmd(a='midiInput', id=M, device='*', wait=0.4)   # (every MIDI device: a test copy listens to no real one)
    do('pick unrecorded on', 600); n = needs(); print('        in a take: %s' % n['list'])
    s = dump()['screen']
    check('...in a take the screen says Press Stop first, with no button', 'Press Stop, then load it again.' in s['message']['text'] and s['message']['first'] == '', s['message'])
    check('..."still kept" is said of the drums, not of the guitar', any('kept' in t for t in n['list'] if 'drums' in t) and not any('kept' in t for t in n['list'] if 'electric' in t), n['list'])
    shot('18-failed-in-a-take'); do('pick unrecorded off')
    while len(state()['members']) < 9: do('add 1', 500)
    for size in ('1440 900', '1240 660'):
        run('size ' + size, 'wait 600')
        d = dump(); thin = d['thin']
        check('nine players at %s: the strip has them all in sight, M on each, at least 9 from the name' % size, len(thin) == 9 and all(t['area']['x'] + t['area']['w'] <= int(size.split()[0]) for t in thin) and all(t['muteGap'] >= 9 for t in thin), [(t['name'], t['nameCut'], t['muteGap'], t['area']) for t in thin])
        print('        names cut: %s' % [t['name'] for t in thin if t['nameCut']])
        fits('the ninth player at %s' % size, d['screen']); shot('19-nine-' + size.split()[0])
finally:
    lr.stop()
left = lr.running_test_copies()
check('no test copy is left running', not left, left)
print('\n%d failed%s' % (len(fails), ''.join('\n  ' + f for f in fails)))
sys.exit(1 if fails else 0)
