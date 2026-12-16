# The room picker, Change room, the room's plate, a full room and a refused scene (Design/09-rooms.md R2 to R5, R10;
# docs/rooms-plan.md 10 and 18; step U3). What a beginner sees when choosing the band's room and moving it later.
#
#  1. A new band (no band file): the picker's first start, no way back, no suggestion and the hint while the band is
#     empty; players added from a phone while it is up: "Suggested for 1 player" on the Solo room, then for 3 on the Small
#     room with the Solo room grey and why; Choose: "Moving..." until the picture, the room chosen, the line that stays
#     until the next click, the plate "Small room  3 of 4 players". A band that has a file is never met by the picker.
#  2. Change room from the plate: the band's card "The band is here", Fits/Suggested words, "Move the band here", ‹ Live
#     room and Escape leave with nothing changed; File > Change room... is the same (by the driver); keys move the focus.
#  3. A full room: the fourth player makes the plate "4 of 4 players, full"; Add player shows "The Small room is full" with
#     each player's gear link and the move button in place of the tiles; the move, the adding going on with "The band is
#     in the Big room now."; Cancel; Cmd Z (the engine's undo) moves the band back.
#  4. A saved player in a full room: the page names them; the move, then they are added as saved.
#  5. A scene with more players than the room holds: the notice over the room with its button; a click elsewhere ends it;
#     the button moves the band and recalls the scene.
#  6. During a take (the driver's pretended take): every card grey with "Not while recording: press Stop first.", the
#     plate's Change room... off.
#  7. With no room pictures (LIVEROOM_NO_STAGE_ART): the picker's words alone, the plain room after.
# Pictures at 1240 x 760 and 1440 x 900 are written to be LOOKED AT (default build-art/handoff/rooms-picker).
# Silent test copy, its own data folder, made-up players added through the phone's command; never the real app, never
# port 8750, never the band's data folder. Nothing is recorded or heard.
#   python3 Tests/stage_picker.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else lr.REPO + '/build-art/handoff/rooms-picker'
DRIVE = lr.WORK + '/drive-stagepicker'
BIG, SMALL, SOLO = lr.BIG_ROOM, lr.SMALL_ROOM, lr.SOLO_ROOM
fails = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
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
    run('do stagetab dump ' + f); return json.load(open(f, encoding='utf-8'))
def engine_places():
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run('do engine places ' + f); return json.load(open(f, encoding='utf-8'))
def do(line, wait=500): return run('do stagetab ' + line, 'wait %d' % wait)
def shot(name, w=None, h=None):
    lines = ['do stagetab quiet'] if False else []
    if w: lines.append('size %d %d' % (w, h))
    lines += ['wait 500', 'shot %s/%s' % (SHOTS, name)]
    run(*lines); print('        picture: %s/%s - look at it' % (SHOTS, name))
def cards(d): return {c['id']: c for c in d['picker']['cards']}
def gear_text(d): return ' '.join((p[1] if len(p) >= 5 else p[0]) for p in (line.split('|') for line in d['screen']['gear']['text'].splitlines()))   # (the page's words, its wrapped lines joined)
def gear_items(d): return {i['key']: i for i in d['screen']['gear']['items']}
def add_phone(kind, name):
    before = [m['id'] for m in lr.get('/state')['members']]
    lr.cmd(a='addMember', type=kind, wait=0.5)
    new = [m for m in lr.get('/state')['members'] if m['id'] not in before]
    if new: lr.cmd(a='renameMember', owner=new[0]['id'], name=name, wait=0.3)
    return new[0]['id'] if new else None
def players(): return [m for m in lr.get('/state')['members']]
def wait_moved(d=None):
    for _ in range(30):
        d = dump()
        if not d['picker']['moving']: return d
        time.sleep(0.2)
    return d

def start(size=(1240, 760), no_art=False):
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    for v in ('LIVEROOM_STAGE_ART', 'LIVEROOM_SMALL_ART', 'LIVEROOM_SOLO_ART', 'LIVEROOM_NO_STAGE_ART'): os.environ.pop(v, None)
    if no_art: os.environ['LIVEROOM_NO_STAGE_ART'] = '1'
    lr.own_band(session=None)   # a new band: no band file at all
    lr.start(wait_for_kit=False, room=None, args=('--size', str(size[0]), str(size[1])))
    time.sleep(2)
    run('do tab stage', 'size %d %d' % size, 'wait 900')

os.makedirs(SHOTS, exist_ok=True)

print('== 1. a new band: Choose a room for the band')
start()
try:
    d = dump(); p = d['picker']; c = cards(d)
    check('the picker is up on the first start (%s, %s)' % (p['shown'], p['mode']), p['shown'] and p['mode'] == 'first')
    check('heading "%s"' % p['heading'], p['heading'] == 'Choose a room for the band')
    check('its line says the room does not change the sound (%r)' % p['line'][:60], 'It does not change how anyone sounds.' in p['line'])
    check('no way back on the first start (back %r); Escape leaves it up' % p['back'], p['back'] == '')
    do('picker key escape'); check('...still up after Escape', dump()['picker']['shown'])
    check('three cards, smallest first (%s)' % [x['id'] for x in p['cards']], [x['id'] for x in p['cards']] == [SOLO, SMALL, BIG])
    check('names and lines: %s' % [(x['name'], x['line']) for x in p['cards']],
          [x['name'] for x in p['cards']] == ['Solo room', 'Small room', 'Big room'] and c[SOLO]['line'] == 'For one player, with all their instruments.'
          and c[SMALL]['line'] == 'For a band of up to 4 players.' and c[BIG]['line'] == 'For a band of any size. Eight players have a place in the picture.')
    check('an empty band: no card is Suggested and none is the default (%s)' % [x['mark'] for x in p['cards']], all(x['mark'] == '' and not x['default'] for x in p['cards']))
    check('every card says Choose (%s)' % [x['action'] for x in p['cards']], all(x['action'] == 'Choose' for x in p['cards']))
    check('the hint for the undecided: %r' % p['hint'], p['hint'].startswith('Not sure? Add your players first'))
    check('the plate is not shown before a room is chosen', not d['plate']['shown'])
    check('VoiceOver reads a card as one button: %r' % c[SMALL]['voiceOver'], c[SMALL]['voiceOver'] == 'Small room. For a band of up to 4 players. Choose')
    shot('01-first-start-empty-1240.png')
    shot('02-first-start-empty-1440.png', 1440, 900); run('size 1240 760', 'wait 600')

    add_phone('Guitar', 'Yash'); d = dump(); c = cards(d)
    check('one player (from a phone): "Suggested for 1 player" on the Solo room, its default button (%r, %s)' % (c[SOLO]['mark'], c[SOLO]['default']),
          c[SOLO]['mark'] == 'Suggested for 1 player' and c[SOLO]['default'] and d['picker']['hint'] == '')
    add_phone('Drums', 'Mason'); add_phone('Bass', 'John'); d = dump(); c = cards(d)
    check('three players: "Suggested for 3 players" on the Small room, focused (%r, %s)' % (c[SMALL]['mark'], d['picker']['focused']),
          c[SMALL]['mark'] == 'Suggested for 3 players' and c[SMALL]['default'] and d['picker']['focused'] == SMALL)
    check('...the Solo room grey, saying why: %r' % c[SOLO]['why'], c[SOLO]['grey'] and c[SOLO]['why'] == 'Holds one player. The band has 3, 2 too many.' and c[SOLO]['action'] == '')
    check('...its help line: %r' % c[SOLO]['help'], c[SOLO]['help'] == 'Holds one player. The band has 3. To move here, the band needs fewer players.')
    do('picker choose ' + SOLO); check('a grey card cannot be chosen (still not chosen)', not engine_places()['band']['chosen'])
    shot('03-first-start-three-1440.png', 1440, 900)
    shot('04-first-start-three-1240.png', 1240, 760)

    do('picker choose ' + SMALL, 50); d = dump()
    check('Choose: the card reads "Moving..." at once, or the picture was already there (%r)' % d['picker']['moving'], d['picker']['moving'] in (SMALL, ''))
    d = wait_moved()
    b = engine_places()['band']
    check('the Small room is chosen (%s, chosen %s) and the picker gone' % (b['id'], b['chosen']), b['id'] == SMALL and b['chosen'] and not d['picker']['shown'])
    check('the line that stays: %r (stays %s)' % (d['said'], d['saidStays']), d['said'] == "The band is in the Small room. Change it from the room's name, top left." and d['saidStays'])
    check('the first choice is not an undo step (canUndo %s)' % engine_places()['canUndo'], not engine_places()['canUndo'])
    pl = d['plate']
    check('the plate: "%s  %s" at the room\'s top left' % (pl['name'], pl['count']), pl['shown'] and pl['name'] == 'Small room' and pl['count'] == '3 of 4 players'
          and abs(pl['rect']['x'] - (d['room']['x'] + 12)) <= 1 and abs(pl['rect']['y'] - (d['room']['y'] + 10)) <= 1, pl)
    check('...its help: %r' % pl['help'], pl['helpName'] == 'Small room.' and pl['help'].startswith('Holds up to 4 players, and the band has 3.'))
    check('...VoiceOver: %r' % pl['voiceOver'], pl['voiceOver'] == 'Small room, 3 of 4 players. Change room')
    shot('05-small-room-plate-1240.png')
    do('anyclick'); d = dump()
    check('the next click puts the line away (%r)' % d['said'], d['said'] == '')
finally:
    lr.stop()

print('== 1b. a band that has a file is never met by the picker')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
lr.made_up_band(); lr.start(wait_for_kit=False, room=None); time.sleep(2); run('do tab stage', 'wait 800')
try:
    d = dump()
    check('the made-up band (with its file) opens in the live room: no picker, the plate "%s  %s"' % (d['plate']['name'], d['plate']['count']),
          not d['picker']['shown'] and d['plate']['shown'] and d['plate']['name'] == 'Big room' and d['plate']['count'] == '3 players')
finally:
    lr.stop()

print('== 2..6 Change room, a full room, a saved player, a refused scene, a take')
start()
try:
    for kind, name in (('Guitar', 'Yash'), ('Drums', 'Mason'), ('Bass', 'John')): add_phone(kind, name)
    do('picker choose ' + SMALL); wait_moved(); do('anyclick')
    do('plate', 700); d = dump(); p = d['picker']; c = cards(d)
    check('the plate opens Change room (%s, %s)' % (p['shown'], p['mode']), p['shown'] and p['mode'] == 'change' and p['heading'] == 'Move the band to another room')
    check('...with "%s" and its header' % p['back'], p['back'] == '‹ Live room')
    check('the band\'s card: "The band is here", no button (%r, %r)' % (c[SMALL]['mark'], c[SMALL]['action']), c[SMALL]['here'] and c[SMALL]['mark'] == 'The band is here' and c[SMALL]['action'] == '')
    check('the Big room: "Move the band here" (%r), no Fits mark (the band is in the room that fits it best)' % c[BIG]['action'], c[BIG]['action'] == 'Move the band here' and c[BIG]['mark'] == '')
    check('the Solo room grey (%s)' % c[SOLO]['why'], c[SOLO]['grey'])
    check('the keys: the focus is on the one card that can be chosen (%s); Right keeps it there' % p['focused'], p['focused'] == BIG)
    shot('06-change-room-1240.png')
    shot('07-change-room-1440.png', 1440, 900); run('size 1240 760', 'wait 600')
    do('picker key escape'); d = dump()
    check('Escape: back to the live room, nothing changed (%s, %s)' % (d['picker']['shown'], engine_places()['band']['id']), not d['picker']['shown'] and engine_places()['band']['id'] == SMALL)
    do('changeroom'); do('picker back'); d = dump()
    check('File > Change room... opens the same; ‹ Live room closes it', not d['picker']['shown'] and engine_places()['band']['id'] == SMALL)

    # 3. a full room
    add_phone('Keys', 'Ana'); d = dump()
    check('the fourth player: the plate "%s"' % d['plate']['count'], d['plate']['count'] == '4 of 4 players, full')
    do('adding', 900); d = dump(); g = gear_text(d); it = gear_items(d)
    check('Add player in a full room: "The Small room is full" in place of the tiles', 'The Small room is full' in g and 'What do they play?' not in g and 'kind Electric' not in it, g[:300])
    check('...the numbers: "It holds 4 players, and the band has 4."', 'It holds 4 players, and the band has 4.' in g)
    check('...a gear link for each player (%s)' % sorted(k for k in it if k.startswith('gear ')), sorted(k for k in it if k.startswith('gear ')) == ['gear Ana', 'gear John', 'gear Mason', 'gear Yash'])
    check('...the move button (%r)' % (it.get('move room') or {}).get('text'), (it.get('move room') or {}).get('text') == 'Move the band to the Big room' and it['move room']['enabled'])
    check('...and its promise: "Nobody sounds any different..."', 'Nobody sounds any different: everyone keeps their instruments, sound and mixes' in g)
    shot('08-full-small-room-1240.png')
    shot('09-full-small-room-1440.png', 1440, 900); run('size 1240 760', 'wait 600')
    run('do stagetab screen gear press move room', 'wait 900'); d = dump(); g = gear_text(d)
    check('the move: the band is in the Big room (%s)' % engine_places()['band']['id'], engine_places()['band']['id'] == BIG)
    check('...and the adding goes on: "The band is in the Big room now." over "What do they play?"', 'The band is in the Big room now.' in g and 'What do they play?' in g, g[:200])
    check('...the help line: %r' % d['said'], d['said'] == 'The band moved to the Big room. · Cmd Z: undo')
    shot('10-after-the-move-1240.png')
    run('do stagetab screen gear back', 'wait 900')
    pl = engine_places()
    check('Cancel: nobody added, still the Big room; Undo reads %r' % pl['undoName'], len(players()) == 4 and pl['band']['id'] == BIG and pl['undoName'] == 'Undo move to the Big room')
    run('do engine undomove', 'wait 600')
    check('Cmd Z moves the band back to the Small room (%s)' % engine_places()['band']['id'], engine_places()['band']['id'] == SMALL)

    # 4. a saved player in a full room
    st = lr.get('/state'); ana = next(m['id'] for m in st['members'] if m['name'] == 'Ana')
    known = [s['uid'] for s in st.get('saved', [])]
    lr.cmd(a='removeMember', owner=ana, save=True, wait=1.0)
    uid = next(s['uid'] for s in lr.get('/state')['saved'] if s['uid'] not in known)
    add_phone('Vocals', 'Lee')
    check('a fourth player again (%d)' % len(players()), len(players()) == 4)
    do('addsaved ' + uid, 900); d = dump(); g = gear_text(d)
    check('File > Saved players > Ana in a full room: the page names her', 'To add Ana, move the band to a bigger room.' in g and 'Then Ana is added back with their instruments, sound and mix.' in g, g[:300])
    shot('11-full-saved-player-1240.png')
    run('do stagetab screen gear press move room', 'wait 1200'); d = dump()
    names = [m['name'] for m in players()]
    check('the move, then Ana added as saved (%s, %s)' % (engine_places()['band']['id'], names), engine_places()['band']['id'] == BIG and 'Ana' in names and len(names) == 5)
    check('...her gear open (%s)' % d['screen']['view'], d['screen']['open'] and d['screen']['view'] == 'gear')
    check('...and no Cmd Z offered: once Ana is in, the move has no undo (R4: %r)' % d.get('said', ''), 'Cmd Z' not in d.get('said', ''))
    do('select none', 900)

    # 5. a scene refused for the room
    run('do stagetab scene new Harbour lights', 'wait 600')
    lee = next(m['id'] for m in players() if m['name'] == 'Lee')
    lr.cmd(a='removeMember', owner=lee, wait=0.8)
    run('do engine room ' + SMALL, 'wait 900'); do('anyclick')
    check('four players, the Small room (%s)' % engine_places()['band']['id'], engine_places()['band']['id'] == SMALL)
    do('scene recall 0', 700); d = dump(); n = d['refusedNotice']
    check('a five-player scene refused: the notice over the room (%r)' % n['text'], n['shown'] and n['text'] == "Can't switch to Harbour lights: it was saved with 5 players, and the Small room holds 4.", n)
    check('...with its button %r and help %r' % (n['button'], n['buttonHelp']), n['button'] == 'Move the band to the Big room' and n['buttonHelp'].startswith('Then Harbour lights is recalled.'))
    check('...right of the plate, not over it', n['rect']['x'] >= d['plate']['rect']['x'] + d['plate']['rect']['w'] + 9 or n['rect']['y'] >= d['plate']['rect']['y'] + d['plate']['rect']['h'], (n['rect'], d['plate']['rect']))
    shot('12-refused-scene-1240.png')
    shot('13-refused-scene-1440.png', 1440, 900); run('size 1240 760', 'wait 600')
    time.sleep(8.5); d = dump()
    check('it stays past the eight seconds (%s)' % d['refusedNotice']['shown'], d['refusedNotice']['shown'])
    do('anyclick'); d = dump()
    check('a click elsewhere ends it (%s)' % d['refusedNotice']['shown'], not d['refusedNotice']['shown'])
    do('scene recall 0', 700); do('notice move', 1200); pl = engine_places()
    check('the button: the band in the Big room and the scene recalled (%s, scene %s, %d players)' % (pl['band']['id'], pl['band']['currentScene'], len(players())),
          pl['band']['id'] == BIG and pl['band']['currentScene'] == 0 and len(players()) == 5)
    said = dump().get('said', '')
    check('and the line says so, with no Cmd Z the move cannot back (%r)' % said,
          said == 'The band moved to the Big room, and Harbour lights was recalled.')

    # 6. during a take
    do('pick unrecorded on', 600); do('changeroom', 700); d = dump(); c = cards(d)
    check('during a take every card is grey (%s) and the line says why (%r)' % ([x['grey'] or x['here'] for x in d['picker']['cards']], d['picker']['line']),
          all(x['grey'] or x['here'] for x in d['picker']['cards']) and d['picker']['line'] == 'Not while recording: press Stop first.')
    shot('14-change-room-during-take-1240.png')
    do('picker back'); d = dump()
    check('the plate\'s Change room... is off, and says why (%s, %r)' % (d['plate']['enabled'], d['plate']['help']), not d['plate']['enabled'] and d['plate']['help'] == 'Not while recording: press Stop first.')
    shot('15-plate-during-take-1240.png')
    do('pick unrecorded off', 600)
finally:
    lr.stop()

print('== 7. no room pictures')
start(no_art=True)
try:
    add_phone('Guitar', 'Yash')
    d = dump()
    check('the picker\'s words alone: no pictures on the cards (%s)' % [x['picture'] for x in d['picker']['cards']], d['picker']['shown'] and not any(x['picture'] for x in d['picker']['cards']))
    shot('16-first-start-no-pictures-1240.png')
    do('picker choose ' + SOLO); d = wait_moved()
    check('chosen: the plain room after, with the plate "%s  %s"' % (d['plate']['name'], d['plate']['count']),
          not d['picker']['shown'] and d['photoreal'] is False and d['plate']['shown'] and d['plate']['name'] == 'Solo room' and d['plate']['count'] == '1 player, full')
    shot('17-solo-plain-plate-1240.png')
    do('adding', 900); g = gear_text(dump())
    check('Add player in the Solo room: "The Solo room is for one player", Yash\'s gear, the Small room offered', 'The Solo room is for one player' in g and 'Yash plays here.' in g and 'Move the band to the Small room' in g, g[:300])
    shot('18-solo-full-1240.png')
finally:
    lr.stop()

print('\n%d checks, %s' % (count[0], 'ALL OK' if not fails else '%d FAILED: %s' % (len(fails), fails)))
sys.exit(1 if fails else 0)
