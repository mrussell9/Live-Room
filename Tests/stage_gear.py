# The equipment room (Design/03-stage.md revision T): Gear and Sound, the sidebar and what it changes, adding a player.
# A silent test copy of the band with its own data folder (Tests/lr.py); never the real app. Nothing is recorded: "during a
# take" is the Stage's own pretence (pick unrecorded on). The plugin's own view is a placeholder here (it has a test of its
# own). No sound is played: "ready to play" is checked only as far as what is asked for before sound comes in.
#   python3 Tests/stage_gear.py [picture folder]      the pictures name plugins: keep them out of git
import json, os, re, shutil, sys, time, xml.etree.ElementTree as ET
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
def needs():
    f = DRIVE + '/needs.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab windowdump ' + f); return json.load(open(f))['needs']
def gear(): return screen()['gear']
def items(g): return {i['key']: i for i in g['items']}
def news():   # the live room's outlined pieces, once its picture has them
    for _ in range(12):
        n = sorted((p['spot'], p['item'], p['member']) for p in dump()['roomView']['pieces'] if p['news'])
        if n: return n
        time.sleep(0.1)
    return []
def roomful(): return {(p['spot'], p['item'], p['member']) for p in dump()['roomView']['pieces'] if p['member'] and not p['house']}
def pieces(s): return {p['spot']: (p['item'], p['member']) for p in s['room']['pieces']}
def middle(): return 'eq2' if any(p['spot'].startswith('eq2.') for p in screen()['room']['pieces']) else 'eq'   # (the three places of U, 85f0d14; the older room's one)
def amp_of(member):   # the spot of that instrument's amp in the equipment room as it is drawn now
    return next((p['spot'] for p in screen()['room']['pieces'] if p['spot'].endswith('.amp') and p['member'] == member), 'eq.amp')

os.makedirs(SHOTS, exist_ok=True)
lr.plugin_band()   # (plugins with presets and controls, and others to change to, as the real band had)
session = open(lr.DATA + '/session.xml').read()   # (the amp in the one colour that has a picture so far, so that the room has something new to outline)
open(lr.DATA + '/session.xml', 'w').write(re.sub('toneKingColour="\\d"', 'toneKingColour="3"', session))
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
tree = ET.parse(lr.DATA + '/session.xml')   # (John's headphones on an output no device here has, as after the interface has gone)
john = next(m for m in tree.getroot().findall('Member') if m.get('name') == 'John'); john.set('mixOutput', '1020'); tree.getroot().set('outputCodes', '1')
tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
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

    print('== the cards')
    J = who['John']['id']; mk = {m['name']: m for m in dump()['markers']}; device = state().get('device') or ''
    check('Gear and Sound stand on every card, and no name is cut', all(m['gearLink'] and m['nameWidth'] <= m['nameRoom'] for m in mk.values()), [(m['name'], m['gearLink'], m['nameWidth'], m['nameRoom']) for m in mk.values()])
    check('...Sound says what it opens, in plain words', mk['Yash']['soundLinkHelp'].startswith("Yash's amp and effects: "), mk['Yash']['soundLinkHelp'])
    check('John\'s outputs are not on this device: his card says so', mk['John']['hearsNothing'] == 'Outputs 41-42 not connected' and 'has no outputs 41-42' in mk['John']['hearsHelp'], (mk['John']['hearsNothing'], mk['John']['hearsHelp']))
    shot('00-cards')
    do('select %d' % J, 900); g = gear(); k = items(g); n = needs(); print('        %s  [%s]' % (n['line'], n['action']))
    check('...his gear says it too, in orange', k['headphones']['text'] == 'Outputs 41-42 not connected' and k['headphones']['warn'], k['headphones'])
    said = [t for t in n['list'] if t.startswith('John hears nothing: ')]
    check('...and the line what to do, with the choice as its link', len(said) == 1 and 'has no outputs 41-42. Connect the ' in said[0] and said[0].endswith(', or [choose other headphones]'), n['list'])
    check('...what he chose is kept', next(m for m in state()['members'] if m['id'] == J)['mix']['output'] == 1020)
    shot('00b-no-such-outputs'); there = state()['outputs'][-1]['code']; lr.cmd(a='mixOutput', owner=J, code=there, wait=0.6)
    check('...chosen again, nothing is said', not [t for t in needs()['list'] if t.startswith('John hears')] and not items(gear())['headphones']['warn'], needs()['list'])
    do('select none', 900)

    print('== Gear and Sound')
    do('select %d' % electric, 900); s = screen(); g = s['gear']
    check('a click on a player opens their gear', s['view'] == 'gear' and s['arrived'] and g['page'] == 'player' and g['shown'] == electric, (s['view'], g['page'], g['shown']))
    check('...no plugin is open there', s['plugin']['member'] == 0, s['plugin'])
    check('...their instrument stands in the middle, with its amp', pieces(s).get(middle() + '.stand', ('', 0))[1] == electric and pieces(s).get(middle() + '.amp', ('', 0))[1] == electric, pieces(s))
    keys = [i['key'] for i in g['items']]
    check('...Headphones directly under Input', keys.index('headphones') == keys.index('input') + 1, keys)
    check('...the level stands in the header', 'level' in s['items'])
    check('...the header fits', s['overflow'] == 0)
    shot('01-gear')
    do('screen room click ' + amp_of(electric), 900); s = screen()
    check('a click on the amp opens the plugin', s['view'] == 'sound' and s['plugin']['member'] == electric, (s['view'], s['plugin']['member']))
    check('...with the level in the header, and no Gear / Sound switch, tabs or menus there (the owner, 2026-12-11)', 'level' in s['items'] and not {'gear', 'soundview', 'sound', 'preset'} & set(s['items']) and not s['tabs'], (list(s['items']), s['tabs']))
    check('...the back button says where it goes: Yash\'s gear', s['back'] == "Yash's gear", s.get('back'))
    check('...and the sidebar stays beside the plugin', s['body']['w'] == 1440 - 320 and s['gearShown'], (s['body'], s.get('gearShown')))
    shot('02-sound')
    do('screen thin %d' % next(m['id'] for m in band if any(r['id'] == drums for r in m['rig'])), 700)
    check('another player in the strip: still Sound', screen()['view'] == 'sound' and screen()['shown'] == drums)
    do('screen press back', 600); check('the back button goes one level up, to the gear', screen()['view'] == 'gear' and screen()['open'])
    shot('03-drums-gear')
    if any(p['spot'][:4] in ('eq1.', 'eq2.', 'eq3.') for p in screen()['room']['pieces']) or os.environ.get('LIVEROOM_EQUIPMENT_ART'):   # (the three places)
        # a kit takes the centre, so a drummer's microphone stands on the left, never in front of the kit (the coordinator, 2026-12-12)
        D = next(m['id'] for m in band if any(r['id'] == drums for r in m['rig']))
        do('add 4 to %d' % D, 1500)
        mic = next(r['id'] for m in state()['members'] if m['id'] == D for r in m['rig'] if r['type'] == 'Vocals' and r['id'] != D)
        do('select %d' % drums, 900); pc = pieces(screen())
        check('a drummer with a microphone: nothing stands at the centre place, in front of the kit', not any(k.startswith('eq2.') for k in pc), pc)
        check('...the microphone stands on the left (eq1)', pc.get('eq1.mic', ('', 0))[1] == mic and 'eq3.mic' not in pc, pc)
        shot('03b-drummer-with-mic-gear')
        do('remove %d now' % mic, 900); do('select %d' % drums, 900)
    do('select none', 900); check('the live room again', not screen()['open'])
    do('activate %d' % electric, 900); check('a double-click goes straight to Sound', screen()['view'] == 'sound')
    check('...and its back button goes to the gear, which is beside it (U2)', screen()['back'] == "Yash's gear", screen()['back'])
    do('screen press back', 900); check('...and does', screen()['view'] == 'gear' and screen()['open']); do('select none', 900); do('select %d' % electric, 900); do('screen room click ' + amp_of(electric), 900); check('...a click on the amp in Gear: the plugin, its back button says Yash\'s gear', screen()['view'] == 'sound' and screen()['back'] == "Yash's gear", screen()['back']); do('key escape', 700); check('Escape from the plugin opened in Gear: Gear', screen()['view'] == 'gear' and screen()['open'], screen()['view'])
    do('key escape', 900); check('...and Escape again: the live room', not screen()['open'])
    do('activate %d' % electric, 900)
    do('screen press back', 900); do('screen press back', 900); do('select %d' % electric, 900)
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
        g = gear(); check('...and the list stays open', g['page'] == 'plugins'); shot('05-changed')
        check('...and says what changed, with the way back and what it brings back, all in sight', 'The sound changed: %s.' % other in g['text'] and items(g).get('put back', {}).get('text') == 'Put %s back' % was and 'with the settings it had' in g['text'], g['text'][:400])
        do('screen gear back'); g = gear(); k = items(g); shot('05a-changed-on-the-card')
        check('the Sound card says the same', 'The sound changed: %s.' % other in g['text'] and 'with the settings it had' in g['text'], g['text'][-900:])
        do('screen gear press choose'); row = next(i for i in gear()['items'] if i['key'] == 'plugin ' + was)
        check('the one it had says its settings are kept', 'settings kept' in json.dumps(row) + gear()['text'], row); do('screen gear back')
        check('the Sound card offers the one before', k.get('put back', {}).get('text') == 'Put %s back' % was, k.get('put back'))
        do('select none', 2500)
        do('select %d' % electric, 900); there = roomful()
        do('screen gear press put back', 900); settle()
        check('...and it comes back, with no question', rigs()[electric]['plugin'] == was, rigs()[electric]['plugin'])
        do('select none', 700); n = news(); shot('05b-outlined-in-the-room'); new = sorted(roomful() - there)
        check('back in the live room: what is new there is outlined, and only that', new and n == new, (n, new))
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
        if other:
            do('screen gear press ' + new); check('...said again', 'Only the picture changed.' in gear()['text'])
            do('screen gear press put back', 900); settle(); time.sleep(0.5); g = gear()
            check('the plugin changed after it: the sound is no longer said to be the same', 'Only the picture changed.' not in g['text'] and 'The sound changed: ' in g['text'], g['text'][-700:])
            do('screen gear press put back', 900); settle()
            do('screen gear press ' + next(i['key'] for i in gear()['items'] if i['key'].startswith('look ') and not i['on'])); said = 'Only the picture changed.' in gear()['text']
            lr.cmd(a='plugin', id=electric, name=other, wait=0.5); settle(); time.sleep(0.5)
            check('...nor when a phone changed it', said and 'Only the picture changed.' not in gear()['text'], said)
            do('screen gear press put back', 900); settle()
    print('== an instrument the live room has no place for')
    do('select %d' % acoustic, 900); g = gear(); check('a guitar on standby: why it is not there, and nothing about playing', 'Not shown in the live room: it is on standby. Only what is live is shown there.' in g['text'] and 'plays and records' not in g['text'], g['text'][-900:])
    first = who['Yash']['rig'][0]['id']; do('select %d' % first, 600); a = gear()['remove']; do('select %d' % next(r['id'] for r in who['Yash']['rig'] if r['id'] != first and r['id'] != electric), 600); b = gear()['remove']; print('        %s / %s' % (a, b))
    check('Remove in a row\'s menu says what goes: the first instrument takes the player along', a == 'Remove Yash...' and b.startswith('Remove ') and 'Yash' not in b, (a, b)); do('select %d' % electric, 600)
    print('== a preset over an edited one')
    do('activate %d' % electric, 900); do('screen preset 0', 2000); one = screen()['preset']; before = lr.get('/values?id=%d' % electric)['v']
    do('screen press back', 700); check('a preset as it comes: its name, and nothing to put back once it is in place of another', one and not screen()['presetEdited'], one)
    lr.cmd(a='param', id=electric, i=12, v=0.37 if before[12] > 0.5 else 0.81, wait=0.5); time.sleep(2.5); edited = lr.get('/values?id=%d' % electric)['v']
    if edited[12] == before[12] or not screen()['presetEdited']: check('a control was turned, and the preset is edited', False, (before[12], edited[12], screen()['preset']))
    do('screen preset 1', 2000); two = screen()['preset']; g = gear(); k = items(g); shot('05d-edited-kept')
    check('a preset chosen over an edited one: the edited one can be put back, by its name', two != one and k.get('edited back', {}).get('text') == 'Put my edited %s back' % one, (one, two, k.get('edited back')))
    do('screen gear press edited back', 2500); now = lr.get('/values?id=%d' % electric)['v']
    check('...and it comes back as it was', screen()['preset'] == one and screen()['presetEdited'] and now[12] == edited[12], (screen()['preset'], screen()['presetEdited'], edited[12], now[12]))
    check('...with nothing more to put back', 'edited back' not in items(gear()), items(gear()).get('edited back'))
    if len(looks) < 2: check('a guitar has more than one picture to choose', False, [i['key'] for i in gear()['items']])

    print('== while recording')
    do('screen gear back'); do('pick unrecorded on', 700); g = gear(); k = items(g)
    grey = [n for n in ('choose', 'input', 'remove') if k[n]['enabled']]
    check('during a take the gear cannot be changed', not grey and 'Recording. Press Stop to change gear.' in g['text'], grey)
    check('...headphones and the plugin can be opened', k['headphones']['enabled'] and k['open']['enabled'])
    shot('06-recording'); do('pick unrecorded off', 600)

    print('== presets during a take (the coordinator\'s rule: an amp\'s may change, a drum kit\'s may not)')
    lr.cmd(a='pretendTake', on=True, wait=0.3); do('select %d' % electric, 600); do('activate %d' % electric, 900); was = screen()['preset']
    check('during a take the amp\'s preset can be chosen', items(gear()).get('preset', {}).get('enabled'), items(gear()).get('preset'))
    do('screen preset 1' if was == one else 'screen preset 0', 2000); check('...and is loaded', screen()['preset'] != was, (was, screen()['preset']))
    v = lr.get('/values?id=%d' % electric)['v']; lr.cmd(a='param', id=electric, i=12, v=0.37 if v[12] > 0.5 else 0.81, wait=0.5); time.sleep(2.5); turned = screen()['preset']
    do('screen preset 0' if turned != one else 'screen preset 1', 2000); do('screen press back', 700); k = items(gear())
    check('...an edited one chosen over during a take can be put back', k.get('edited back', {}).get('enabled'), k.get('edited back'))
    do('screen gear press edited back', 2500); check('...and comes back during the take', screen()['preset'] == turned and screen()['presetEdited'], (turned, screen()['preset'], screen()['presetEdited']))
    do('select %d' % drums, 600); do('activate %d' % drums, 1500); k = items(gear())
    if 'preset' in k: check('...the drum kit\'s preset cannot (its samples would load)', not k['preset']['enabled'], k['preset'])
    else: print('NOT CHECKED: the drum kit\'s preset during a take (no preset row for the drums here: %s)' % sorted(k))
    lr.cmd(a='pretendTake', on=False, wait=0.3); do('select %d' % electric, 600)

    print('== adding a player')
    before = len(state()['members'])
    do('select none', 900); do('adding', 900); s = screen(); g = s['gear']
    check('Add player asks what they play, with nobody\'s gear at the front', s['view'] == 'adding' and g['page'] == 'add' and not s['room']['pieces'], (s['view'], g['page'], s['room']['pieces']))
    check('...and nobody is added yet', len(state()['members']) == before); shot('07-what-do-they-play')
    do('key escape', 900); check('Escape: nobody added, the live room', not screen()['open'] and len(state()['members']) == before)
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
    check('the smallest window: Input and Headphones in sight for somebody new', b['y'] + b['h'] <= g['room'], (b, g['height'], g['room'])); shot('09-smallest')
    check('...its header fits', screen()['overflow'] == 0); run('size 1440 900', 'wait 500')
    do('screen gear press finish', 900); check('Finish later: the live room, and Sam stays', not screen()['open'] and any(m['name'] == 'Sam' for m in state()['members']))
    if os.environ.get('LIVEROOM_STAGE_ART'): time.sleep(2); shot('10-whole-room')
    run('size 1240 660', 'wait 500')
    do('select %d' % electric, 900); g = gear(); k = items(g); check('the smallest window, a player with three instruments: Input and Headphones in sight, not scrolled', all(k[n]['box']['y'] >= 0 and k[n]['box']['y'] + k[n]['box']['h'] <= g['room'] for n in ('input', 'headphones')), (k['input']['box'], k['headphones']['box'], g['room'])); shot('09b-smallest-three')
    run('size 1440 900', 'wait 500')
    do('remove %d' % new, 600); do('answer 1', 900)
    check('Sam is removed again', len(state()['members']) == before, len(state()['members']))
finally:
    lr.stop()
print('%d failed' % len(fails)); sys.exit(1 if fails else 0)
