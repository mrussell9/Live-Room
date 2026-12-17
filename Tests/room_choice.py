# The band's room (docs/rooms-plan.md sections 4, 6, 7 and 18; Design/09-rooms.md): which of the three rooms the band is in,
# how many players it holds, moving between them. The room is only a picture and a limit on the number of players: nothing
# here makes or records sound, and what a move must leave alone (levels, sends, pans, mutes, slots, mixes, graph nodes) is
# compared before and after.
#
#  1. The file: a band saved with woodroom-b, with no stageRoom, with woodroom-a and with an id this build does not know each
#     opens in the Big room, with the backups there have always been and no others; a band that never changes room is written
#     with the attribute it had; small-a and solo-a come back after a quit, places and all.
#  2. A new band (no session.xml): the Big room's rules and "not chosen" until a room is chosen; roomNotChosen in the file only
#     then; the first choice is not an undo step; lr.start's `room` answers the picker beforehand; a file that cannot be read.
#  3. The limit: a player refused at 1 and at 4 with nothing made (Members, graph nodes, connections and slots unchanged) by
#     every road (the engine's door, the phone, the Stage's driver, a saved player), an instrument, a microphone and an audio
#     source attached in a full Solo room, nobody refused in the Big room at 9.
#  4. Moves: a bigger room keeps every level, send, pan, mute, slot, mix and node (/state and the engine's dump compared,
#     places apart); a smaller one refused with both numbers; refused during a take; undo; who would have no place; the
#     suggested room; a drummer arriving in the Small room takes the kit's place and the engine says who moved.
#  5. Scenes: one with more players than the room holds refused whole, at any time, with what the Stage's button needs; during
#     a take the take's reason comes first; recalled after the move; a scene from another room recalled without its places.
#  6. Spares: a singer with a live electric and spares on standby (an acoustic, three electrics, two keyboards, a kit) is a
#     guitar player with a place in each of the three rooms, not a drummer left "Not in the room" by the kit in its cases
#     (2026-12-16); the kit made live makes them a drummer while it is (not in the room with the riser taken, at the riser
#     when it is free); with everything off their first instrument decides; a drummer who makes a guitar live keeps the kit's place.
#
# Silent test copy, its own data folder and made-up bands (Tests/lr.py own_band); never the real app, never port 8750.
#   python3 Tests/room_choice.py
import json, os, re, shutil, sys, time
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-room-choice'
BIG, SMALL, SOLO = lr.BIG_ROOM, lr.SMALL_ROOM, lr.SOLO_ROOM
SESSION = lr.DATA + '/session.xml'
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)

def start_copy(room=BIG):
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False, room=room)
    time.sleep(2.5)

def stop_copy():
    lr.stop(); time.sleep(1.0)

def run(*lines, timeout=30, quiet=False):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok' and not quiet: print('   driver:', text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def dumped(word, name):
    f = DRIVE + '/' + name
    if os.path.exists(f): os.remove(f)
    run('do engine %s %s' % (word, f))
    return json.load(open(f))

def places(): return dumped('places', 'places.json')
def roomfit(room): return dumped('roomfit ' + room, 'fit.json')
def scenefit(n): return dumped('scenefit %d' % n, 'scenefit.json')
def move(room): run('do engine room ' + room); return places()['lastMove']
def by_name(d): return {p['name']: p for p in d['players']}
def stations(d): return {p['name']: p['station'] for p in d['players']}
def band(d=None): return (d or places())['band']

def add(kind, name):
    """a new player from a phone, named; their id (None: nobody was added)"""
    before = [p['id'] for p in places()['players']]
    lr.cmd(a='addMember', type=kind, wait=0.4)
    new = [p for p in places()['players'] if p['id'] not in before]
    if not new: return None
    lr.cmd(a='renameMember', owner=new[0]['id'], name=name, wait=0.2)
    return new[0]['id']

def what_sounds():
    """everything a move must leave alone: what the phones see (places apart), and the engine's own account of every level,
    pan, mute, send, slot and mix with the gains last handed to the audio thread; meters left out (they move by themselves)"""
    people = [{k: v for k, v in p.items() if k not in ('station', 'notInRoom')} for p in lr.get('/state')['members']]
    people = [{**p, 'rig': [{k: v for k, v in r.items() if k != 'level'} for r in p['rig']], 'mix': {k: v for k, v in p['mix'].items() if k != 'level'}} for p in people]
    e = dumped('dump', 'engine.json')
    e = {**{k: v for k, v in e.items() if k != 'limiterDb'},
         'channels': [{k: v for k, v in c.items() if k not in ('level', 'sendLevel')} for c in e['channels']],
         'mixes': [{k: v for k, v in m.items() if k not in ('level', 'limiterDb')} for m in e['mixes']]}
    return dict(people=people, engine=e, made=places()['made'])

def differences(a, b):
    return [k for k in a if a[k] != b[k]]

def save():
    """the band's file written now (Engine::save, as the timed save a few seconds after a change): a check that reads the
    file, or stops the copy, right after a change must not depend on when the timer next comes round"""
    run('do engine save')
    return os.path.exists(SESSION)

def root_of(): return ET.parse(SESSION).getroot()
def backups(): return sorted(f for f in os.listdir(lr.DATA) if f.startswith('session.xml.'))
def set_room_in_file(room):
    text = open(SESSION, encoding='utf-8').read()
    text, n = re.subn(r'(<LiveRoom [^>]*?stageRoom=")[^"]*"', lambda m: m.group(1) + room + '"', text, count=1)
    assert n == 1, 'no stageRoom on the root'
    open(SESSION, 'w', encoding='utf-8').write(text)

# ---------------------------------------------------------------------------------------------------------------------------
def files_test():
    print('-- the file: which room a saved band opens in')
    lr.own_band()   # (EMPTY: a band file with no stageRoom, as one from before places)
    start_copy()
    try:
        d = places()
        check('a band file with no stageRoom opens in the Big room, and is not asked anything (the room counts as chosen)',
              d['room'] == BIG and band(d)['chosen'] and band(d)['name'] == 'Big room' and band(d)['holds'] == 0, band(d))
        mason, yash, john = add('Drums', 'Mason'), add('Guitar', 'Yash'), add('Bass', 'John')
        check('three players stand as the Big room\'s orders put them', stations(places()) == {'Mason': 'd1', 'Yash': 'l2', 'John': 'l1'}, stations(places()))
        run('do engine station %d r3' % yash)   # (somewhere the orders would not put him, to see a file's places kept or dropped)
        check('...and Yash is moved to Front middle right', stations(places())['Yash'] == 'r3')
        check('it is saved', save())
        check('...with today\'s backup for a band from before places, and no other', backups() == ['session.xml.before-stations'], backups())
        root = root_of()
        check('...as stageRoom="woodroom-b", with no roomNotChosen', root.get('stageRoom') == BIG and root.get('roomNotChosen') is None, root.attrib)
    finally: stop_copy()

    for f in backups(): os.remove(lr.DATA + '/' + f)
    start_copy()
    try:
        d = places()
        check('a band saved with woodroom-b opens in the Big room, everyone where they stood', d['room'] == BIG and band(d)['chosen'] and stations(d) == {'Mason': 'd1', 'Yash': 'r3', 'John': 'l1'}, stations(d))
        lr.cmd(a='volume', id=by_name(d)['Mason']['id'], db=-3.0, wait=0.1)
        check('...a change is saved', save())
        root = root_of()
        check('...a band that never changes room is written with the attribute it had (woodroom-b), and no roomNotChosen', root.get('stageRoom') == BIG and root.get('roomNotChosen') is None, root.attrib)
        check('...and no backup is made', backups() == [], backups())
    finally: stop_copy()
    check('...nor at quit', backups() == [], backups())

    for older, what in (('woodroom-a', 'the older room, woodroom-a'), ('hall-z', 'a room this build does not know (a later build\'s)')):
        for f in backups(): os.remove(lr.DATA + '/' + f)
        set_room_in_file(older)
        as_it_was = open(SESSION, 'rb').read()
        start_copy()
        try:
            d = places()
            check('a band saved for %s opens in the Big room, not asked anything' % what, d['room'] == BIG and band(d)['chosen'], band(d))
            check('...its places dropped and everyone seated again by the orders (Yash back at Front left)', stations(d) == {'Mason': 'd1', 'Yash': 'l2', 'John': 'l1'}, stations(d))
            save()
            check('...the file it came from kept as session.xml.before-woodroom-b, byte for byte, and no other backup',
                  backups() == ['session.xml.before-woodroom-b'] and open(lr.DATA + '/session.xml.before-woodroom-b', 'rb').read() == as_it_was, backups())
            check('...and written back as woodroom-b', root_of().get('stageRoom') == BIG, root_of().get('stageRoom'))
            run('do engine station %d r3' % by_name(d)['Yash']['id'])
            save()
        finally: stop_copy()

    # the two new rooms come back after a quit
    for f in backups(): os.remove(lr.DATA + '/' + f)
    start_copy()
    try:
        check('the band moves to the Small room', move(SMALL) == 'ok' and places()['room'] == SMALL)
        d = places()
        check('...seated by its orders: drums Back middle, guitar Front right, bass Front left', stations(d) == {'Mason': 'sm1', 'Yash': 'sm3', 'John': 'sm2'}, stations(d))
        run('do engine station %d sm4' % by_name(d)['Yash']['id'])
        check('...Yash moved to Front middle, and saved', stations(places())['Yash'] == 'sm4' and save())
    finally: stop_copy()
    root = root_of()
    check('session.xml says stageRoom="small-a", each player at a place of that room',
          root.get('stageRoom') == SMALL and {m.get('name'): m.get('station') for m in root.findall('Member')} == {'Mason': 'sm1', 'Yash': 'sm4', 'John': 'sm2'}, root.get('stageRoom'))
    start_copy()
    try:
        d = places()
        check('after a quit the band is in the Small room, everyone where they stood', d['room'] == SMALL and band(d)['chosen'] and band(d)['holds'] == 4 and stations(d) == {'Mason': 'sm1', 'Yash': 'sm4', 'John': 'sm2'}, (d['room'], stations(d)))
        check('...and nothing was copied aside for it (a change of room is asked for: no backup)', backups() == [], backups())
        for name in ('Mason', 'John'): lr.cmd(a='removeMember', owner=by_name(d)[name]['id'], wait=0.4)
        check('with one player left the band moves to the Solo room', move(SOLO) == 'ok' and stations(places()) == {'Yash': 'solo'}, stations(places()))
        save()
    finally: stop_copy()
    start_copy()
    try:
        d = places()
        check('after a quit the band is in the Solo room, Yash at its one place', d['room'] == SOLO and band(d)['holds'] == 1 and stations(d) == {'Yash': 'solo'} and root_of().get('stageRoom') == SOLO, (d['room'], stations(d)))
        check('...and still no backup', backups() == [], backups())
    finally: stop_copy()

def new_band_test():
    print('-- a new band: no session.xml, and no room chosen yet')
    lr.own_band(session=None)
    start_copy(room=None)
    try:
        d = places()
        check('a new band has no room chosen, and is under the Big room\'s rules meanwhile', band(d)['chosen'] is False and d['room'] == BIG and band(d)['holds'] == 0 and not band(d)['full'], band(d))
        check('...with no room suggested while it has no players', band(d)['suggested'] == '', band(d)['suggested'])
        for i, kind in enumerate(('Drums', 'Guitar', 'Bass', 'Keys', 'Vocals')): add(kind, 'P%d' % (i + 1))
        d = places()
        check('five players added from a phone meanwhile: none refused', band(d)['players'] == 5 and len(d['players']) == 5, band(d))
        check('...the Big room is suggested for five', band(d)['suggested'] == BIG, band(d)['suggested'])
        fits = {room: roomfit(room) for room in (SOLO, SMALL, BIG)}
        check('...the Solo and Small rooms cannot be chosen (5 players; they hold 1 and 4), the Big room can (ok, not "same": nothing is chosen yet)',
              [(fits[r]['answer'], fits[r]['players'], fits[r]['most']) for r in (SOLO, SMALL, BIG)] == [('tooManyPlayers', 5, 1), ('tooManyPlayers', 5, 4), ('ok', 5, 0)], fits)
        check('a new band has no file until it is saved', not os.path.exists(SESSION) or root_of().get('roomNotChosen') == '1')
        check('a new band saved before its room is chosen', save())
        root = root_of()
        check('...is written with roomNotChosen="1" (and stageRoom="woodroom-b", which an older build reads)', root.get('roomNotChosen') == '1' and root.get('stageRoom') == BIG, root.attrib)
    finally: stop_copy()
    start_copy(room=None)
    try:
        d = places()
        check('after a quit the room is still not chosen, and the five players are there', band(d)['chosen'] is False and band(d)['players'] == 5, band(d))
        check('choosing the Small room is refused (too many players), and nothing is chosen', move(SMALL) == 'tooManyPlayers' and band()['chosen'] is False)
        run('do engine station %d r3' % by_name(d)['P2']['id'])   # (a place set while the picker is up)
        lr.cmd(a='pretendTake', on=True, wait=0.2)
        check('during a take a first choice is refused like any move ("recording")', move(BIG) == 'recording' and band()['chosen'] is False)
        lr.cmd(a='pretendTake', on=False, wait=0.2)
        check('choosing the Big room is a choice', move(BIG) == 'ok' and band()['chosen'] is True and places()['room'] == BIG)
        check('...the Big room\'s rules were the band\'s already: a place set meanwhile is kept (P2 at Front middle right)', stations(places())['P2'] == 'r3', stations(places()))
        check('...and the choice is not a step of its own to undo: there was no room to go back to', places()['undoName'] != 'Undo move to the Big room' and not places()['roomUndoBlocked'], places()['undoName'])
        check('...choosing it again is "same"', move(BIG) == 'same')
        check('...saved', save())
        check('...without roomNotChosen', root_of().get('roomNotChosen') is None and root_of().get('stageRoom') == BIG, root_of().attrib)
    finally: stop_copy()

    # the helper: a check that starts with nothing says which room it wants, and is not met by the picker
    lr.own_band(session=None)
    start_copy()   # (lr.start's default: the Big room)
    try:
        d = places()
        check('lr.start on an empty data folder: the band is in the Big room, chosen (no picker for a check that starts with nothing)', band(d)['chosen'] is True and d['room'] == BIG, band(d))
    finally: stop_copy()
    lr.own_band(session=None)
    start_copy(room=SMALL)
    try:
        d = places()
        check('lr.start(room=small-a) on an empty data folder: the Small room, chosen', band(d)['chosen'] is True and d['room'] == SMALL and band(d)['holds'] == 4, band(d))
    finally: stop_copy()

    # a band file that cannot be read starts empty, and is a new band
    lr.own_band(session='<?xml version="1.0" encoding="UTF-8"?>\n\n<LiveRoom masterDb="0.0" stageRoom="small-a"><Member id="1" na')
    start_copy(room=None)
    try:
        d = places()
        check('a session.xml that cannot be read: the band starts empty, with no room chosen', d['players'] == [] and band(d)['chosen'] is False and d['room'] == BIG, band(d))
    finally: stop_copy()

def limit_test():
    print('-- the limit: how many players a room holds')
    lr.own_band()
    start_copy()
    try:
        check('an empty band: no room suggested', band()['suggested'] == '')
        yash = add('Guitar', 'Yash')
        sam = add('Vocals', 'Sam')
        lr.cmd(a='saveMember', owner=sam, wait=0.4)
        saved = [s for s in ET.parse(lr.DATA + '/members.xml').getroot().findall('SavedMember') if s.get('name') == 'Sam']
        check('Sam is saved for later (members.xml)', len(saved) == 1)
        uid = saved[0].get('uid')
        lr.cmd(a='removeMember', owner=sam, wait=0.4)
        check('one player: the Solo room is suggested', band()['suggested'] == SOLO and band()['players'] == 1, band())
        check('the band moves to the Solo room', move(SOLO) == 'ok')
        b = band()
        check('the Solo room holds 1 player, is full with one, and the bigger room to offer is the Small room',
              (b['id'], b['name'], b['holds'], b['players'], b['full'], b['bigger']) == (SOLO, 'Solo room', 1, 1, True, SMALL), b)
        check('...Yash stands at its one place, Middle', by_name(places())['Yash']['station'] == 'solo' and by_name(places())['Yash']['place'] == 'Middle', by_name(places())['Yash'])

        made = places()['made']
        run('do engine addplayer 2')
        d = places()
        check('a second player is refused by the engine (Engine::addPlayer answers nobody)', d['lastMove'] == 'refused', d['lastMove'])
        check('...and nothing was made: the same Members, graph nodes, connections and slots', d['made'] == made, (d['made'], made))
        lr.cmd(a='addMember', type='Drums', wait=0.4)
        check('a phone\'s addMember does nothing in a full room', places()['made'] == made and len(lr.get('/state')['members']) == 1, places()['made'])
        refused = not run('do stagetab add 1', quiet=True)
        check('the Stage\'s driver is refused too', refused and places()['made'] == made)

        lr.cmd(a='attach', owner=yash, type='Keys', wait=0.4)
        lr.cmd(a='attach', owner=yash, type='Vocals', wait=0.4)
        lr.cmd(a='attach', owner=yash, type='source', wait=0.4)
        d = places()
        check('in the full Solo room the one player is given a keyboard, a microphone and an audio source: never refused by the room',
              d['made']['members'] == made['members'] + 3 and band(d)['players'] == 1 and band(d)['full'], d['made'])
        made = d['made']
        run('do engine addsaved ' + uid)
        d = places()
        check('a saved player is refused in a full room, and nothing of theirs is made', d['lastMove'] == 'refused' and d['made'] == made, (d['lastMove'], d['made']))
        lr.cmd(a='addSaved', uid=uid, wait=0.4)
        check('...from a phone too', places()['made'] == made)

        check('the band moves to the Small room (bigger: always allowed)', roomfit(SMALL)['answer'] == 'ok' and move(SMALL) == 'ok')
        b = band()
        check('the Small room holds 4, has room for more, and the bigger room to offer is the Big room', (b['id'], b['name'], b['holds'], b['full'], b['bigger']) == (SMALL, 'Small room', 4, False, BIG), b)
        run('do engine addsaved ' + uid)
        d = places()
        check('now Sam is added, as saved', d['lastMove'].startswith('added') and 'Sam' in by_name(d) and band(d)['players'] == 2, d['lastMove'])
        add('Bass', 'John'); add('Drums', 'Mason')
        b = band()
        check('with four players the Small room is full', b['players'] == 4 and b['full'] and b['bigger'] == BIG, b)
        made = places()['made']
        run('do engine addplayer 1')
        d = places()
        check('a fifth player is refused, and nothing was made', d['lastMove'] == 'refused' and d['made'] == made, (d['lastMove'], d['made']))
        lr.cmd(a='addMember', type='Guitar', wait=0.4)
        check('...from a phone too', places()['made'] == made and band()['players'] == 4)

        fit = roomfit(SOLO)
        check('the Solo room is refused for this band with both numbers: it holds 1, the band has 4', (fit['answer'], fit['players'], fit['most']) == ('tooManyPlayers', 4, 1), fit)
        check('...moving there changes nothing, and the engine removes nobody', move(SOLO) == 'tooManyPlayers' and places()['room'] == SMALL and places()['made'] == made)

        check('the band moves to the Big room', move(BIG) == 'ok')
        for i in range(5): add('Guitar', 'G%d' % (i + 1))
        d = places()
        b = band(d)
        check('the Big room has no limit: nine players, none refused, never full, no bigger room to offer',
              (b['players'], b['holds'], b['full'], b['bigger']) == (9, 0, False, ''), b)
        check('...the ninth is "Not in the room" as before (seven floor places, eight players who are not drummers)', len([p for p in d['players'] if p['notInRoom']]) == 1, stations(d))
        check('...and the Big room is the one suggested for nine', b['suggested'] == BIG, b['suggested'])
    finally: stop_copy()

def move_test():
    print('-- moving between rooms')
    lr.own_band()
    start_copy()
    try:
        mason = add('Drums', 'Mason')
        check('one player: the Solo room is suggested', band()['suggested'] == SOLO)
        yash, john = add('Guitar', 'Yash'), add('Bass', 'John')
        check('three players: the Small room is suggested', band()['suggested'] == SMALL)
        ana = add('Keys', 'Ana')
        check('four: still the Small room', band()['suggested'] == SMALL)
        lr.cmd(a='volume', id=yash, db=-7.5, wait=0.1); lr.cmd(a='mute', id=john, on=True, wait=0.1)
        lr.cmd(a='send', owner=mason, id=yash, db=-4.0, wait=0.1)
        run('do engine pan %d -0.5' % yash, 'do engine sendpan %d %d 0.4' % (ana, john), 'do engine sendmute %d %d on' % (john, ana))

        check('the band moves to the Small room', move(SMALL) == 'ok')
        d = places()
        check('...seated as the approved picture: drums Back middle, bass Front left, guitar Front right, keys Front middle', stations(d) == {'Mason': 'sm1', 'John': 'sm2', 'Yash': 'sm3', 'Ana': 'sm4'}, stations(d))
        check('...and nobody is said to "now stand" anywhere: everyone moved, on purpose', 'now stands at' not in d['notice'], d['notice'])
        run('do engine station %d sm2' % yash)   # (Yash and John change over: a place the orders would not give, for undo to bring back)
        in_small = stations(places())
        check('...Yash and John change over', in_small == {'Mason': 'sm1', 'John': 'sm3', 'Yash': 'sm2', 'Ana': 'sm4'}, in_small)

        before = what_sounds()
        check('the band moves to the Big room', move(BIG) == 'ok')
        after = what_sounds()
        check('a move to a bigger room changes nothing a phone sees but the places (every level, send, plugin, mix)', before['people'] == after['people'],
              [n for a, b in zip(before['people'], after['people']) if a != b for n in differences(a, b)])
        check('...nothing in the engine\'s own account: every level, pan, mute, send, slot and mix, and the gains handed to the audio thread', before['engine'] == after['engine'],
              differences(before['engine'], after['engine']))
        check('...and no Member, graph node, connection or slot was made or removed', before['made'] == after['made'], (before['made'], after['made']))
        d = places()
        check('...everyone seated by the Big room\'s orders (places are not carried from room to room)', stations(d) == {'Mason': 'd1', 'Yash': 'l2', 'John': 'l1', 'Ana': 'r1'}, stations(d))
        check('...with no "now stands at"', 'now stands at' not in d['notice'], d['notice'])
        check('...and it is one step to undo: "Undo move to the Big room"', d['canUndo'] and d['undoName'] == 'Undo move to the Big room', d['undoName'])
        check('/state\'s places follow', {p['name']: p['station'] for p in lr.get('/state')['members']} == stations(d))

        # not during a take
        lr.cmd(a='pretendTake', on=True, wait=0.2)
        check('during a take a move is refused ("recording"), and nothing changes', move(SMALL) == 'recording' and places()['room'] == BIG and stations(places()) == stations(d))
        check('...every room answers the same when asked (the band\'s own: "same")', [roomfit(r)['answer'] for r in (SOLO, SMALL, BIG)] == ['recording', 'recording', 'same'], [roomfit(r)['answer'] for r in (SOLO, SMALL, BIG)])
        check('...the move cannot be taken back during a take, and the engine says it is a room move that is waiting', not places()['canUndo'] and places()['roomUndoBlocked'])
        run('do engine undomove')
        check('...asking for it does nothing', places()['lastMove'] == 'nothing' and places()['room'] == BIG)
        lr.cmd(a='pretendTake', on=False, wait=0.2)
        d = places()
        check('after Stop the step is still there', d['canUndo'] and not d['roomUndoBlocked'] and d['undoName'] == 'Undo move to the Big room', d['undoName'])

        run('do engine undomove')
        d = places()
        check('undo: the band is back in the Small room, everyone where they stood there', d['lastMove'] == 'undone' and d['room'] == SMALL and stations(d) == in_small, stations(d))
        back = what_sounds()
        check('...and nothing else changed, there and back', before['people'] == back['people'] and before['engine'] == back['engine'] and before['made'] == back['made'],
              differences(before['engine'], back['engine']))

        # same, unknown
        check('a move to the band\'s own room is "same"', move(SMALL) == 'same' and roomfit(SMALL)['answer'] == 'same')
        check('a room this build does not have is "unknownRoom"', move('hall-z') == 'unknownRoom' and roomfit('hall-z')['answer'] == 'unknownRoom' and places()['room'] == SMALL)

        # a step that can no longer be taken back: the band has changed since
        check('the band moves to the Big room again', move(BIG) == 'ok' and places()['canUndo'])
        ben = add('Drums', 'Ben')
        d = places()
        check('...a player is added: the move can no longer be taken back (the band is not the one that moved), which the engine says apart from "nothing to undo"', not d['canUndo'] and d['roomUndoBlocked'], d['undoName'])
        check('...Ben, a second drummer, is not in the room: the riser is Mason\'s', by_name(d)['Ben']['notInRoom'])

        # who would have no place
        lr.cmd(a='removeMember', owner=ana, wait=0.4)   # Mason and Ben (drums), Yash, John: four players, two of them drummers
        fit = roomfit(SMALL)
        check('four players, two of them drummers: the Small room can be chosen, and names who would have no place there, with their kind',
              fit['answer'] == 'ok' and fit['players'] == 4 and fit['most'] == 4 and fit['notSeated'] == [{'name': 'Ben', 'kind': 'drum'}], fit)
        fit = roomfit(BIG)
        check('...asked of the band\'s own room: who has no place now', fit['answer'] == 'same' and fit['notSeated'] == [{'name': 'Ben', 'kind': 'drum'}], fit)
        check('...the Small room is the one suggested (no room seats two drummers: the smallest that holds four)', band()['suggested'] == SMALL, band()['suggested'])
        check('the move is made all the same', move(SMALL) == 'ok')
        d = places()
        check('...Ben is "Not in the room", the others seated', by_name(d)['Ben']['notInRoom'] and stations(d) == {'Mason': 'sm1', 'Yash': 'sm3', 'John': 'sm2', 'Ben': ''}, stations(d))

        # the Small room's kit place: a drummer first
        lr.cmd(a='removeMember', owner=mason, wait=0.5)
        d = places()
        check('when Mason leaves, Ben takes the kit\'s place, and the engine says so', stations(d)['Ben'] == 'sm1' and d['notice'] == 'Ben now stands at Back middle.', (stations(d), d['notice']))
        lr.cmd(a='removeMember', owner=ben, wait=0.5)
        run('do engine station %d sm1' % yash)
        check('with no drummer, Yash stands at the kit\'s place (it takes anyone)', places()['lastMove'] == 'ok' and stations(places()) == {'Yash': 'sm1', 'John': 'sm2'}, stations(places()))
        add('Drums', 'Dee')
        d = places()
        check('a drummer who arrives takes the kit\'s place, and Yash moves to his first free place, Front right', stations(d) == {'Yash': 'sm3', 'John': 'sm2', 'Dee': 'sm1'}, stations(d))
        check('...the engine says who moved: "Yash now stands at Front right."', d['notice'] == 'Yash now stands at Front right.', d['notice'])
        run('do engine station %d sm1' % yash)
        check('Yash cannot change over with the drummer (otherCannotSwap): a kit stands nowhere else', places()['lastMove'] == 'otherCannotSwap' and stations(places())['Yash'] == 'sm3')
    finally: stop_copy()

def spares_test():
    print('-- spare instruments on standby: their player still has a place')
    lr.own_band()
    start_copy()
    try:
        mason, john, yash = add('Drums', 'Mason'), add('Bass', 'John'), add('Vocals', 'Yash')
        def rig(owner): return next(m for m in lr.get('/state')['members'] if m['id'] == owner)['rig']
        def live(owner): return [r['id'] for r in rig(owner) if r['live'] and not r['mic']]
        def attach(owner, kind, **more):
            before = [r['id'] for r in rig(owner)]
            lr.cmd(a='attach', owner=owner, type=kind, wait=0.4, **more)
            return next(r['id'] for r in rig(owner) if r['id'] not in before)
        def him(d=None): return by_name(d or places())['Yash']

        electric = attach(yash, 'Guitar')
        home, others = him()['station'], {k: v for k, v in stations(places()).items() if k != 'Yash'}
        check('Yash sings and takes an electric: a guitar player with a place in the Big room', him()['kind'] == 'stringed' and home != '' and live(yash) == [electric], him())
        acoustic = attach(yash, 'Guitar', acoustic=True)
        more = [attach(yash, 'Guitar') for _ in range(3)]
        keys = [attach(yash, 'Keys') for _ in range(2)]
        kit = attach(yash, 'Drums')
        types = sorted(r['type'] for r in rig(yash))
        check('he is given spares: an acoustic, three more electrics, two keyboards and a kit, all on standby (the electric stays live)',
              types == ['Drums'] + ['Guitar'] * 5 + ['Keys'] * 2 + ['Vocals'] and live(yash) == [electric], (types, live(yash)))
        d = places()
        check('...he is still a guitar player at the same place: the kit in its cases does not make him a drummer with the riser Mason\'s',
              him(d)['kind'] == 'stringed' and him(d)['station'] == home and not him(d)['notInRoom'], him(d))
        check('...everyone has a place in the Big room', roomfit(BIG)['notSeated'] == [] and all(v for v in stations(d).values()), stations(d))
        check('...and nobody is told they moved', 'now stands at' not in d['notice'], d['notice'])

        # what he has live decides, with his first instrument
        lr.cmd(a='live', owner=yash, id=kit, wait=0.5)
        d = places()
        check('the kit made live: now a drummer, and "Not in the room" while Mason has the riser (a second drummer, as ever)',
              live(yash) == [kit] and him(d)['kind'] == 'drum' and him(d)['notInRoom'] and stations(d)['Mason'] == 'd1', (live(yash), him(d)))
        check('...Mason and John stay where they were', {k: v for k, v in stations(d).items() if k != 'Yash'} == others, stations(d))
        lr.cmd(a='live', owner=yash, id=keys[0], wait=0.5)
        d = places()
        check('a keyboard made live: a keys player, back in the room', him(d)['kind'] == 'keys' and not him(d)['notInRoom'], him(d))
        check('...and the engine says where: "Yash now stands at ..."', d['notice'] == 'Yash now stands at %s.' % him(d)['place'], d['notice'])
        at_keys = him(d)['station']
        lr.cmd(a='live', owner=yash, id=-1, wait=0.5)
        check('everything switched off, from the keyboard: his first instrument decides (the electric, not what was live last), and he stays',
              live(yash) == [] and him()['kind'] == 'stringed' and him()['station'] == at_keys, him())
        lr.cmd(a='live', owner=yash, id=electric, wait=0.5)
        check('the electric live again: a guitar player, at the place he has', live(yash) == [electric] and him()['kind'] == 'stringed' and him()['station'] == at_keys, him())

        # the Small room and the Solo room
        fit = roomfit(SMALL)
        check('the Small room would seat all three', fit['answer'] == 'ok' and fit['notSeated'] == [], fit)
        check('...and is the room suggested', band()['suggested'] == SMALL, band()['suggested'])
        check('the band moves to the Small room', move(SMALL) == 'ok')
        d = places()
        check('...Mason at the kit\'s place, John and Yash at places of their own', stations(d)['Mason'] == 'sm1' and him(d)['kind'] == 'stringed'
              and len(set(stations(d).values())) == 3 and all(v.startswith('sm') for v in stations(d).values()), stations(d))

        # a drummer's first instrument is the kit: a guitar made live does not take the kit's place from them (docs/rooms-plan.md 11.1)
        guitar = attach(mason, 'Guitar')
        lr.cmd(a='live', owner=mason, id=guitar, wait=0.5)
        d = places()
        check('Mason makes a guitar live: still a drummer at the kit\'s place', live(mason) == [guitar] and by_name(d)['Mason']['kind'] == 'drum' and stations(d)['Mason'] == 'sm1', by_name(d)['Mason'])
        check('...back in the Big room he has the riser', move(BIG) == 'ok' and stations(places())['Mason'] == 'd1' and not him()['notInRoom'], stations(places()))

        for gone in (mason, john): lr.cmd(a='removeMember', owner=gone, wait=0.5)

        # the riser free: a kit made live takes its player there, and the guitar brings them back to the floor
        floor = him()['station']
        lr.cmd(a='live', owner=yash, id=kit, wait=0.5)
        d = places()
        check('with no drummer in the Big room, Yash makes the kit live: a drummer at the riser', him(d)['kind'] == 'drum' and him(d)['station'] == 'd1', him(d))
        check('...and the engine says so', d['notice'] == 'Yash now stands at %s.' % him(d)['place'], d['notice'])
        lr.cmd(a='live', owner=yash, id=electric, wait=0.5)
        d = places()
        check('the electric live again: a guitar player at a floor place (%s, from %s before the kit)' % (him(d)['station'], floor),
              him(d)['kind'] == 'stringed' and him(d)['station'] not in ('', 'd1'), him(d))
        check('...and the engine says so', d['notice'] == 'Yash now stands at %s.' % him(d)['place'], d['notice'])
        fit = roomfit(SOLO)
        check('Yash alone, spares and all: the Solo room seats him', fit['answer'] == 'ok' and fit['notSeated'] == [] and band()['suggested'] == SOLO, fit)
        check('...and he stands at its one place', move(SOLO) == 'ok' and him()['station'] == 'solo' and him()['kind'] == 'stringed', him())
    finally: stop_copy()

def scene_test():
    print('-- scenes and the room')
    lr.own_band()
    start_copy()
    try:
        ids = {name: add(kind, name) for kind, name in (('Drums', 'Mason'), ('Guitar', 'Yash'), ('Bass', 'John'), ('Keys', 'Ana'), ('Vocals', 'Lee'))}
        lr.cmd(a='scene', n=-1, wait=0.5)   # Scene 1: five players, saved in the Big room
        lr.cmd(a='removeMember', owner=ids['Lee'], wait=0.4)
        check('four players move to the Small room', move(SMALL) == 'ok')
        lr.cmd(a='scene', n=-1, wait=0.5)   # Scene 2: four players, saved in the Small room
        check('the scene just saved is the current one', band()['currentScene'] == 1, band())

        fit = scenefit(0)
        check('Scene 1 has 5 players, the Small room holds 4: it does not fit, and the smallest room that holds it is the Big room',
              (fit['players'], fit['most'], fit['fits'], fit['room']) == (5, 4, False, BIG), fit)
        check('Scene 2 fits the room it was saved in', scenefit(1)['fits'] and scenefit(1)['room'] == SMALL and scenefit(1)['refused'] == '', scenefit(1))
        before = what_sounds(); seats = stations(places())
        lr.cmd(a='scene', n=0, wait=0.8)
        d = places()
        check('recalling Scene 1 is refused, with no take running: "Can\'t switch to Scene 1: it was saved with 5 players, and the Small room holds 4."',
              d['notice'] == "Can't switch to Scene 1: it was saved with 5 players, and the Small room holds 4.", d['notice'])
        check('...whole: the same four players at the same places, the room and the current scene as they were',
              stations(d) == seats and d['room'] == SMALL and band(d)['currentScene'] == 1 and what_sounds() == before, (stations(d), band(d)))
        check('...and the engine says what the Stage\'s button needs: which scene, both numbers, the room that holds it',
              d['roomRefusal'] == {'scene': 0, 'players': 5, 'most': 4, 'room': BIG}, d['roomRefusal'])

        lr.cmd(a='pretendTake', on=True, wait=0.2)
        lr.cmd(a='scene', n=0, wait=0.8)
        d = places()
        check('during a take the take\'s reason comes first ("This scene adds Lee. Press Stop first."), with nothing for the room\'s button',
              d['notice'] == 'This scene adds Lee. Press Stop first.' and d['roomRefusal']['scene'] == -1 and stations(d) == seats, (d['notice'], d['roomRefusal']))
        lr.cmd(a='pretendTake', on=False, wait=0.2)

        check('the band moves to the Big room', move(BIG) == 'ok')
        lr.cmd(a='scene', n=0, wait=1.0)
        d = places()
        check('then Scene 1 is recalled: five players, Lee back, seated by the Big room\'s order', len(d['players']) == 5 and stations(d).get('Lee') == 'l3' and band(d)['currentScene'] == 0, stations(d))
        check('...the room is still the Big room, and nothing is left of the refusal', d['room'] == BIG and d['roomRefusal']['scene'] == -1, d['roomRefusal'])

        # a scene saved in another room: recalled as any other, without its places; the room does not follow it
        lr.cmd(a='removeMember', owner=by_name(d)['John']['id'], wait=0.4)   # (Scene 2 brings John back; it has him at the Small room's Front left)
        lr.cmd(a='scene', n=1, wait=1.0)
        d = places()
        check('Scene 2, saved in the Small room, is recalled in the Big room: its four players, the room unchanged', sorted(stations(d)) == ['Ana', 'John', 'Mason', 'Yash'] and d['room'] == BIG, (stations(d), d['room']))
        check('...John, whom it brings in, takes the Big room\'s order (Back left), not the scene\'s place of another room; the others keep theirs',
              stations(d) == {'Mason': 'd1', 'Yash': 'l2', 'John': 'l1', 'Ana': 'r1'}, stations(d))
        save()
        root = root_of()
        check('in the file each scene keeps the room it was saved in (woodroom-b, small-a), and the band its own',
              [sc.find('Band').get('stageRoom') for sc in root.findall('Scene')] == [BIG, SMALL] and root.get('stageRoom') == BIG, [sc.find('Band').get('stageRoom') for sc in root.findall('Scene')])

        # the Solo room
        for name in ('Mason', 'John', 'Ana'): lr.cmd(a='removeMember', owner=by_name(places())[name]['id'], wait=0.4)
        check('Yash alone moves to the Solo room', move(SOLO) == 'ok' and stations(places()) == {'Yash': 'solo'})
        lr.cmd(a='scene', n=-1, wait=0.5)   # Scene 3: Yash alone
        lr.cmd(a='scene', n=1, wait=0.8)
        d = places()
        check('Scene 2 is refused in the Solo room: "Can\'t switch to Scene 2: it was saved with 4 players, and the Solo room holds one player."',
              d['notice'] == "Can't switch to Scene 2: it was saved with 4 players, and the Solo room holds one player." and len(d['players']) == 1, d['notice'])
        check('...the room that holds it is the Small room', d['roomRefusal'] == {'scene': 1, 'players': 4, 'most': 1, 'room': SMALL}, d['roomRefusal'])
        lr.cmd(a='scene', n=0, wait=0.8)
        d = places()
        check('Scene 1 is refused there too, and the room that holds its five players is the Big room', d['roomRefusal'] == {'scene': 0, 'players': 5, 'most': 1, 'room': BIG} and len(d['players']) == 1, d['roomRefusal'])
        lr.cmd(a='scene', n=2, wait=0.8)
        d = places()
        check('a scene that fits is recalled, and the refusal is forgotten', band(d)['currentScene'] == 2 and d['roomRefusal']['scene'] == -1 and d['room'] == SOLO, (band(d), d['roomRefusal']))

        # a refusal does not outlive what it was about
        lr.cmd(a='scene', n=1, wait=0.8)
        check('Scene 2 refused again', places()['roomRefusal']['scene'] == 1)
        run('do stagetab scene move 0 1')   # (Scene 1 and Scene 2 change places in the setlist)
        d = places()
        check('when the setlist is reordered the refusal is forgotten (it names a scene by its number)', d['roomRefusal']['scene'] == -1 and "Can't switch" not in d['notice'], (d['roomRefusal'], d['notice']))
        lr.cmd(a='scene', n=0, wait=0.8)   # (Scene 2 is now the first)
        check('Scene 2 refused once more, by its new number', places()['roomRefusal'] == {'scene': 0, 'players': 4, 'most': 1, 'room': SMALL}, places()['roomRefusal'])
        check('the band moves to the Small room', move(SMALL) == 'ok')
        d = places()
        check('...and the refusal is forgotten: its numbers were the Solo room\'s', d['roomRefusal']['scene'] == -1 and "Can't switch" not in d['notice'], (d['roomRefusal'], d['notice']))
        lr.cmd(a='scene', n=1, wait=0.8)   # (Scene 1, five players: refused in the Small room)
        check('Scene 1 refused in the Small room', places()['roomRefusal'] == {'scene': 1, 'players': 5, 'most': 4, 'room': BIG}, places()['roomRefusal'])
        run('do engine undomove')
        d = places()
        check('undoing the move forgets it too', d['lastMove'] == 'undone' and d['room'] == SOLO and d['roomRefusal']['scene'] == -1, (d['lastMove'], d['roomRefusal']))
        lr.cmd(a='scene', n=1, wait=0.8)
        check('Scene 1 refused in the Solo room', places()['roomRefusal']['scene'] == 1)
        run('do stagetab scene delete 2')
        check('deleting a scene forgets it', places()['roomRefusal']['scene'] == -1, places()['roomRefusal'])
    finally: stop_copy()

if __name__ == '__main__':
    files_test()
    new_band_test()
    limit_test()
    move_test()
    spares_test()
    scene_test()
    print('\n%d checks, %d failed' % (count[0], len(failures)))
    for f in failures: print('  FAIL', f)
    sys.exit(1 if failures else 0)
