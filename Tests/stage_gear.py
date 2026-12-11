# The equipment room (Design/03-stage.md revision T): Gear and Sound, the sidebar and what it changes, adding a player.
# A silent test copy of the band with its own data folder (Tests/lr.py); never the real app. Nothing is recorded: "during a
# take" is the Stage's own pretence (pick unrecorded on). The plugin's own view is a placeholder here (it has a test of its
# own). No sound is played: "ready to play" is checked only as far as what is asked for before sound comes in.
#   python3 Tests/stage_gear.py [picture folder]      the pictures name plugins: keep them out of git
import json, os, re, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/build-art/handoff/gear'
DRIVE = lr.WORK + '/drive-stagegear'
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
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))
def do(line, wait=500): return run('do stagetab ' + line, 'wait %d' % wait)
def shot(name): run('shot %s/%s.png' % (SHOTS, name))
def state(): time.sleep(0.3); return lr.get('/state')
def rigs(): return {r['id']: r for m in state()['members'] for r in m['rig']}
def settle(seconds=90):
    for _ in range(seconds * 2):
        if all(not r.get('loading') for r in rigs().values()): return True
        time.sleep(0.5)
    return False
def screen(): return dump()['screen']
def gear(): return screen()['gear']
def items(g): return {i['key']: i for i in g['items']}
def news():   # the whole room's outlined pieces, once its picture has them
    for _ in range(12):
        n = sorted((p['spot'], p['item'], p['member']) for p in dump()['roomView']['pieces'] if p['news'])
        if n: return n
        time.sleep(0.1)
    return []
def roomful(): return {(p['spot'], p['item'], p['member']) for p in dump()['roomView']['pieces'] if p['member'] and not p['house']}
def pieces(s): return {p['spot']: (p['item'], p['member']) for p in s['room']['pieces']}

os.makedirs(SHOTS, exist_ok=True)
lr.fresh_band()
session = open(lr.DATA + '/session.xml').read()   # (the amp in the one colour that has a picture so far, so that the room has something new to outline)
open(lr.DATA + '/session.xml', 'w').write(re.sub('toneKingColour="\\d"', 'toneKingColour="3"', session))
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ['LIVEROOM_PLUGIN_PLACEHOLDER'] = '1'
NEW_ROOM = lr.REPO + '/build-art/still-catalogue'   # (the room the owner chose, where its pictures have been made: no picture of the older one is taken)
if os.path.exists(NEW_ROOM + '/stage.json'): os.environ.setdefault('LIVEROOM_STAGE_ART', NEW_ROOM)
pid = lr.start(wait_for_kit=False); time.sleep(3)
try:
    settle()
    run('do tab stage', 'size 1440 900', 'wait 600')
    band = state()['members']; who = {m['name']: m for m in band}
    Y = who['Yash']['id']
    electric = next(r['id'] for r in who['Yash']['rig'] if r['live'] and r['type'] != 'Vocals')
    acoustic = next(r['id'] for r in who['Yash']['rig'] if r['label'] == 'Acoustic')
    drums = next(r['id'] for m in band for r in m['rig'] if r.get('type') == 'Drums')
    was = rigs()[electric]['plugin']

    print('== Gear and Sound')
    do('select %d' % electric, 900); s = screen(); g = s['gear']
    check('a click on a player opens their gear', s['view'] == 'gear' and s['arrived'] and g['page'] == 'player' and g['shown'] == electric, (s['view'], g['page'], g['shown']))
    check('...no plugin is open there', s['plugin']['member'] == 0, s['plugin'])
    check('...their instrument stands in the middle, with its amp', pieces(s).get('eq.stand', ('', 0))[1] == electric and pieces(s).get('eq.amp', ('', 0))[1] == electric, pieces(s))
    keys = [i['key'] for i in g['items']]
    check('...Headphones directly under Input', keys.index('headphones') == keys.index('input') + 1, keys)
    check('...the level stands in the header', 'level' in s['items'])
    check('...the header fits', s['overflow'] == 0)
    shot('01-gear')
    do('screen room click eq.amp', 900); s = screen()
    check('a click on the amp opens the plugin', s['view'] == 'sound' and s['plugin']['member'] == electric, (s['view'], s['plugin']['member']))
    check('...with the level and the preset in the header', 'level' in s['items'] and 'preset' in s['items'], list(s['items']))
    check('...and no sidebar: the plugin has the whole width', s['body']['w'] == 1440, s['body'])
    shot('02-sound')
    do('screen thin %d' % next(m['id'] for m in band if any(r['id'] == drums for r in m['rig'])), 700)
    check('another player in the strip: still Sound', screen()['view'] == 'sound' and screen()['shown'] == drums)
    do('screen press gear', 600); check('Gear in the header goes back to the gear', screen()['view'] == 'gear')
    shot('03-drums-gear')
    do('select none', 900); check('the whole room again', not screen()['open'])
    do('activate %d' % electric, 900); check('a double-click goes straight to Sound', screen()['view'] == 'sound')
    do('screen press back', 900); do('select %d' % electric, 900)
    check('...and the next click is Gear again', screen()['view'] == 'gear')

    print('== scenery')
    do('screen room point background'); h = screen()['room']['help']
    check('the background says it is scenery, and what to do', h == "Just scenery. Choose Yash's gear on the right.", h)
    do('screen room click background'); check('...and a click on it does nothing', screen()['view'] == 'gear' and gear()['shown'] == electric)
    others = [p for p in screen()['room']['pieces'] if p['member'] != electric]
    print('        others at the front: %s' % others)

    print('== choosing a plugin')
    do('screen gear press choose'); g = gear(); listed = [i for i in g['items'] if i['key'].startswith('plugin ')]
    check('Change... opens the list, the one in use marked', g['page'] == 'plugins' and [i['text'] for i in listed if i['on']] == [was], (g['page'], [(i['text'], i['on']) for i in listed]))
    shot('04-plugin-list')
    do('screen gear search zzzz'); check('nothing found is said', 'No plugin by that name.' in gear()['text'])
    do('screen gear search'); other = next((i['text'] for i in listed if not i['on']), None)
    if other:
        do('screen gear press plugin ' + other, 900); settle()
        check('a click puts the other plugin in, with no question', rigs()[electric]['plugin'] == other, rigs()[electric]['plugin'])
        check('...and the list stays open', gear()['page'] == 'plugins'); shot('05-changed')
        do('screen gear back'); k = items(gear())
        do('screen gear press choose'); row = next(i for i in gear()['items'] if i['key'] == 'plugin ' + was)
        check('the one it had says its settings are kept', 'settings kept' in json.dumps(row) + gear()['text'], row); do('screen gear back')
        check('the Sound card offers the one before', k.get('put back', {}).get('text') == 'Put %s back' % was, k.get('put back'))
        do('select none', 2500)
        do('select %d' % electric, 900); there = roomful()
        do('screen gear press put back', 900); settle()
        check('...and it comes back, with no question', rigs()[electric]['plugin'] == was, rigs()[electric]['plugin'])
        do('select none', 700); n = news(); shot('05b-outlined-in-the-room'); new = sorted(roomful() - there)
        check('back in the whole room: what is new there is outlined, and only that', new and n == new, (n, new))
        time.sleep(1.8); check('...once: the outline has gone', not news(), news())
        do('select %d' % electric, 900); do('select none', 700)
        check('...and a look at the gear without a change outlines nothing', not news(), news())
        do('select %d' % electric, 900)
    else:
        print('        only one plugin for a guitar on this Mac: changing not checked')

    print('== how it looks')
    do('screen gear back'); looks = [i for i in gear()['items'] if i['key'].startswith('look ')]
    if len(looks) > 1:
        new = next(i['key'] for i in looks if not i['on']); sound = rigs()[electric]['plugin']
        do('screen gear press ' + new); g = gear()
        check('a picture chosen: it is the one in use, the sound is the same', items(g)[new]['on'] and rigs()[electric]['plugin'] == sound and 'Only the picture changed. The sound is the same.' in g['text'], g['text'][-300:])
        shot('05c-how-it-looks'); run('do engine undomove', 'wait 500')
        check('...undone with the moves in the room', not items(gear())[new]['on'])
    else: check('a guitar has more than one picture to choose', False, [i['key'] for i in gear()['items']])

    print('== while recording')
    do('screen gear back'); do('pick unrecorded on', 700); g = gear(); k = items(g)
    grey = [n for n in ('choose', 'input', 'stands at', 'remove') if k[n]['enabled']]
    check('during a take the gear cannot be changed', not grey and 'Recording. Press Stop to change gear.' in g['text'], grey)
    check('...headphones and the plugin can be opened', k['headphones']['enabled'] and k['open']['enabled'])
    shot('06-recording'); do('pick unrecorded off', 600)

    print('== adding a player')
    before = len(state()['members'])
    do('select none', 900); do('adding', 900); s = screen(); g = s['gear']
    check('Add player asks what they play, with nobody\'s gear at the front', s['view'] == 'adding' and g['page'] == 'add' and not s['room']['pieces'], (s['view'], g['page'], s['room']['pieces']))
    check('...and nobody is added yet', len(state()['members']) == before); shot('07-what-do-they-play')
    do('key escape', 900); check('Escape: nobody added, the whole room', not screen()['open'] and len(state()['members']) == before)
    do('adding', 900); do('screen gear press kind Bass', 900); s = screen(); g = s['gear']; k = items(g)
    check('a click adds them at once', len(state()['members']) == before + 1 and g['settingUp'] and s['view'] == 'gear', (len(state()['members']), before, g['settingUp']))
    check('...a plugin is asked for, none is chosen for them', 'lacks a plugin' in k and rigs()[g['shown']].get('plugin') in (None, '', 'none'), (list(k), rigs()[g['shown']].get('plugin')))
    check('...an input is asked for', 'lacks an input' in k, list(k))
    check('...the button says Finish later', k['finish']['text'] == 'Finish later', k['finish'])
    check('...Name comes first', g['name'] is not None); shot('08-added')
    do('screen gear name Sam'); check('the name is theirs', any(m['name'] == 'Sam' for m in state()['members']))
    do('screen gear press lacks a plugin'); check('the bar\'s "a plugin" opens the list', gear()['page'] == 'plugins'); do('screen gear back')
    new = gear()['shown']
    # an amp is started on input 1 by the engine: not for somebody new while another player is plugged into that one
    taken = next(r['id'] for m in band for r in m['rig'] if r['id'] == electric); was_input = rigs()[taken]['input']
    lr.cmd(a='input', id=taken, ch=0, wait=0.4)
    do('screen gear press choose'); amp = next((i['text'] for i in gear()['items'] if i['key'].startswith('plugin ')), None)
    if amp:
        do('screen gear press plugin ' + amp, 900); settle(); do('screen gear back')
        check('an amp chosen for somebody new does not put them on the input another player is on', rigs()[new]['plugin'] == amp and rigs()[new]['input'] == -1 and 'lacks an input' in items(gear()), (rigs()[new]['plugin'], rigs()[new]['input']))
        shot('11-added-with-a-plugin')
    lr.cmd(a='input', id=taken, ch=was_input, wait=0.4)
    run('size 1240 660', 'wait 600'); g = gear(); b = items(g)['headphones']['box']
    check('the smallest window shows the headphones, or scrolls to them', g['height'] >= g['room'], (b, g['height'], g['room'])); shot('09-smallest')
    check('...its header fits', screen()['overflow'] == 0); run('size 1440 900', 'wait 500')
    do('screen gear press finish', 900); check('Finish later: the whole room, and Sam stays', not screen()['open'] and any(m['name'] == 'Sam' for m in state()['members']))
    if os.environ.get('LIVEROOM_STAGE_ART'): time.sleep(2); shot('10-whole-room')
    do('remove %d' % new, 600); do('answer 1', 900)
    check('Sam is removed again', len(state()['members']) == before, len(state()['members']))
finally:
    lr.stop()
print('%d failed' % len(fails)); sys.exit(1 if fails else 0)
