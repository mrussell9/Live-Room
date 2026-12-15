# What the live room draws of each player: everything they have live, together (the owner's word of 2026-12-11), and
# nothing on standby. Yash sings and plays two guitars: his microphone stands beside the live guitar and its amp; switching
# guitars from his phone leaves the microphone. A drummer given a microphone shows both on the riser. The same rule from
# Gear (chooseLive) and from the phone, and no mix level changes when the live instrument does.
# A silent test copy with its own data folder (Tests/lr.py); never the real app. Nothing is recorded.
#   python3 Tests/stage_live_instruments.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/build-art/handoff/live-instruments'
DRIVE = lr.WORK + '/drive-liveinstruments'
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
def drawn(player):   # the live room's pieces of one player: {spot kind: instrument id}
    for _ in range(30):
        v = dump()['roomView']
        if not v.get('busy'): break
        time.sleep(0.2)
    return {p['spot'].split('.')[-1]: p['member'] for p in v['pieces'] if p['owner'] == player and p['member'] and not p['house']}
def gear(): return dump()['screen']['gear']
def eqroom():   # the equipment room, once its picture is made
    for _ in range(40):
        r = dump()['screen']['room']
        if not r.get('busy') and r.get('drawn') is not None: return r
        time.sleep(0.25)
    return r
def items(g): return {i['key']: i for i in g['items']}
def levels(): return {r['id']: (r['db'], r['muted']) for r in rigs().values()}

os.makedirs(SHOTS, exist_ok=True)
lr.made_up_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ['LIVEROOM_PLUGIN_PLACEHOLDER'] = '1'
NEW_ROOM = lr.REPO + '/build-art/still-catalogue'
if os.path.exists(NEW_ROOM + '/stage.json'): os.environ.setdefault('LIVEROOM_STAGE_ART', NEW_ROOM)
pid = lr.start(wait_for_kit=False); time.sleep(3)
try:
    run('do tab stage', 'size 1440 900', 'wait 900')
    band = state()['members']; who = {m['name']: m for m in band}
    Y = who['Yash']['id']; M = next(m['id'] for m in band if any(r.get('type') == 'Drums' for r in m['rig']))
    guitars = [r['id'] for r in who['Yash']['rig'] if r['type'] != 'Vocals']
    live = next(g for g in guitars if rigs()[g]['live']); other = next(g for g in guitars if g != live)

    print('== Yash: his microphone and his live guitar, together')
    d = drawn(Y)
    check('his microphone is drawn', d.get('mic') == Y, d)
    check('his live guitar is on the stand, with its amp', d.get('stand') == live and d.get('amp') == live, d)
    check('his other guitar, on standby, is not drawn', other not in d.values(), d)
    shot('01-yash-mic-and-guitar')

    print('== switching guitars from his phone leaves the microphone')
    before = levels()
    lr.cmd(a='live', owner=Y, id=other, wait=1.5)
    check('the other guitar is live now, and the first on standby', rigs()[other]['live'] and not rigs()[live]['live'])
    d = drawn(Y)
    check('the microphone is still drawn', d.get('mic') == Y, d)
    check('the other guitar is on the stand, with its amp; the first is not drawn', d.get('stand') == other and live not in d.values(), d)
    after = levels()
    check('no level changed', all(before[i][0] == after[i][0] for i in before), (before, after))
    shot('02-yash-switched')

    print('== the same rule from Gear: a click on the standby guitar makes it live')
    do('select %d' % other, 900)
    do('screen gear press instrument %d' % live, 900)   # (Gear's row; the room's piece calls the same StagePanel::chooseInstrument)
    check('chosen in Gear, it is live and chosen', rigs()[live]['live'] and not rigs()[other]['live'] and dump()['screen']['shown'] == live, dump()['screen']['shown'])
    check('the phone sees the same live instrument', next(r for r in next(m for m in state()['members'] if m['id'] == Y)['rig'] if r['id'] == live)['live'])
    do('select 0', 900)

    print('== the beginner-advocate\'s U2: what a switch says, the standby row, Close, Direct')
    do('select %d' % live, 1200)
    g = gear(); k = items(g)
    check('a standby row says "standby" under its name, and Make live at the right', 'standby' in g['text'] and 'Make live' in g['text'], g['text'][:600])
    r = eqroom(); fadedIds = {p['member'] for p in r['pieces'] if any(d.startswith(p['spot'] + ' ') and d.endswith(' faded') for d in r['drawn'].split(', '))}
    check('the equipment room: the standby instrument drawn faded, the live one not', other in fadedIds and live not in fadedIds, r['drawn'])
    check('...and the chosen one outlined', r['outlined'] != '' and all(p['member'] == live for p in r['pieces'] if p['spot'] in r['outlined'].split(', ')), (r['outlined'], r['pieces']))
    shot('04-standby-row')
    do('screen gear press instrument %d' % other, 900); g = gear(); k = items(g)
    said = 'Yash now plays the %s. The %s is on standby.' % (rigs()[other]['label'].lower(), rigs()[live]['label'].lower())
    check('a switch is said in the sidebar: %r' % said, said in g['text'] and k.get('switch back', {}).get('text') == 'Back to the %s' % rigs()[live]['label'].lower(), (g['text'][-700:], k.get('switch back')))
    r = eqroom(); fadedIds = {p['member'] for p in r['pieces'] if any(d.startswith(p['spot'] + ' ') and d.endswith(' faded') for d in r['drawn'].split(', '))}
    check('after the switch the other is faded, and the newly chosen one outlined', live in fadedIds and other not in fadedIds and r['outlined'] != ''
          and all(p['member'] == other for p in r['pieces'] if p['spot'] in r['outlined'].split(', ')), (r['drawn'], r['outlined']))
    shot('05-switch-notice')
    do('screen gear press switch back', 900); g = gear()
    back = 'Yash now plays the %s. The %s is on standby.' % (rigs()[live]['label'].lower(), rigs()[other]['label'].lower())
    check('...its link switches back, which is a switch too, said the other way round', rigs()[live]['live'] and not rigs()[other]['live'] and back in g['text'], g['text'][-500:])
    do('screen gear press open', 1200); s = dump()['screen']; k = items(s['gear'])
    check('...and the notice goes with the next action', 'now plays' not in s['gear']['text'], s['gear']['text'][-400:])
    check('beside the plugin, the sidebar\'s button reads Close', s['view'] == 'sound' and k['open']['text'].startswith('Close '), (s['view'], k.get('open')))
    shot('06-close-button')
    do('screen gear press open', 900)
    check('...and does what the back button does: the gear', dump()['screen']['view'] == 'gear')
    do('add 1 to %d' % Y, 1500)
    plain = max(r['id'] for r in next(m for m in state()['members'] if m['id'] == Y)['rig'])
    lr.cmd(a='input', id=plain, ch=0, wait=0.5)
    do('select %d' % plain, 1200); g = gear()
    check('an instrument with an input and no plugin: Direct, with its grey line on the Sound card', 'Direct' in g['text'] and 'As it comes in, no amp or effects' in g['text'], g['text'][-900:])
    shot('07-direct-sound-card')
    do('screen gear press choose', 900); g = gear(); k = items(g)
    check('...and in the plugin list, with the same line', 'As it comes in, no amp or effects' in g['text'] or any('Direct' in i.get('text', '') for i in g['items']), [i['text'] for i in g['items']][:8])
    shot('08-direct-plugin-list')
    do('screen gear back', 600); do('remove %d now' % plain, 900); do('select 0', 900)

    print('== a drummer with a microphone')
    do('add 4 to %d' % M, 1500)
    band = state()['members']; drummer = next(m for m in band if m['id'] == M)
    mic = next(r['id'] for r in drummer['rig'] if r['type'] == 'Vocals' and r['id'] != M)
    do('select 0', 900)
    d = drawn(M)
    check('the kit and the microphone are both on the riser', d.get('kit') == M and d.get('mic') == mic, d)
    shot('03-drummer-with-mic')
    do('remove %d now' % mic, 900)

    print('== a guitarist at a front middle place: the name tag stands at their gear (QA\'s six players, 2026-12-11)')
    do('select 0', 600); added = []
    for n in range(5):
        lr.cmd(a='addMember', type='Guitar', wait=0.6)
        st = {p['id']: p for p in state()['members']}
        added = [m for m in st.values() if m['id'] not in (Y, M) and m['name'] not in ('John',)]
        if any(m.get('station') in ('l3', 'r3') for m in st.values() if any(r.get('type') == 'Guitar' for r in m['rig'])): break
    time.sleep(2.5)
    v = dump()['roomView']; front = [t for t in v['tags'] if t['place'] in ('l3', 'r3')]
    check('a guitarist stands at a front middle place', bool(front), [(t['text'], t['place']) for t in v['tags']])
    for t in front:
        gear = [p['rect'] for p in v['pieces'] if p['owner'] == t['owner'] and not p['house'] and not p['spot'].endswith('.lead') and 'rect' in p]
        cy = t['rect']['y'] + t['rect']['h'] / 2
        bottom = max(r['y'] + r['h'] for r in gear) if gear else None
        check('%s\'s tag at %s stands at their gear, not on the floor below it (tag centre %.0f, gear bottom %s)' % (t['text'], t['place'], cy, bottom and round(bottom)),
              bottom is not None and cy <= bottom + 2, (t['rect'], gear))
        amp = next((p for p in v['pieces'] if p['owner'] == t['owner'] and p['spot'].endswith('.amp') and 'rect' in p), None)
        if amp:
            r = amp['rect']; run('do stagetab room point %d %d' % (r['x'] + r['w'] * 0.25, r['y'] + r['h'] * 0.3), 'wait 300'); rv = dump()['roomView']
            check('pointing at their amp: the help line reads %r / %r, a sentence each' % (rv['helpName'], rv['help'][:60]),
                  rv['helpName'] == t['text'] + "'s amp." and rv['help'].startswith('For their electric, the live one.'), (rv['helpName'], rv['help']))
    shot('09-front-middle-tag')
finally:
    lr.stop()
print('%d failed' % len(fails)); sys.exit(1 if fails else 0)
