# Places in the room: the places of the three rooms (docs/rooms-plan.md sections 3 and 5: the Solo room's one, the Small room's
# four, the Big room's eight of docs/stage-photoreal-plan.md 8.1, Design/03-stage.md Q1, R1). Where each player stands is only a
# picture; nothing here makes or records sound.
#
#  1. The rules by table, with no window and no band (`--test-places`, Source/StagePlaces.h): the three built-in tables held
#     against the art's files (art/stage/solo2.json and small.json's `places`, art/stage/study.json's stations), no place id in
#     two rooms, every order naming every place that takes its kind, who each place takes, seating by the orders of preference,
#     overflow to "not in the room", automatic seating when a place comes free (earliest first), claims (earlier wins, unknown
#     ids dropped), change of kind, Stands at's moves, swaps and refusals. The Small room: four players who are not drummers all
#     seated, a drummer who arrives taking the kit's place from the player there (the one addition to seating, rooms-plan 5.3),
#     a guitarist who cannot change over with the drummer. That addition never fires in the Big room or the Solo room: 400
#     made-up bands in each are seated exactly as the rule without it seats them.
#  2. The engine, in a silent test copy started on an old session (Tests/fixtures/stage_old_session.xml): migration on load by the
#     orders, the one-time backup session.xml.before-stations (the old file byte for byte, never written again), station and
#     stageRoom in session.xml, the first room's x, y, ampX and ampSide read past and no longer written (in the band, in a scene
#     saved now and in a saved player; docs/cleanup-old-stage.md step 7), /state's station and notInRoom, overflow,
#     seating when a place comes free with its "now stands at" notice, change of kind, Stands at with swap, refusal and undo (also
#     Cmd Z on the Stage), a scene recall not moving players (an old scene's newcomer seated by the order), saved players
#     (members.xml), a restart, and a session saved for the older room (woodroom-a), seated again with a backup of its own,
#     session.xml.before-woodroom-b.
#     Also: the backup that cannot be made (session.xml is then left alone, also at quit); saved players from before places.
#  3. Stands at in a player's gear (its one list in strip order, choosing one, the "Every place is taken..." line) and where
#     a new player stands, read through `do stagetab ...`.
#  4. A band saved before places, the made-up three-player band (lr.made_up_band; the real band's folder is never read): migrated
#     with everyone at a place that takes them, nobody twice, the backup made. What it gives is printed for the owner to see.
#
# Silent test copy, its own data folder (Tests/lr.py); never the real app, never port 8750.
#   python3 Tests/stage_places.py              (everything)
#   python3 Tests/stage_places.py tables       (part 1 only: no window, no band)
import json, os, shutil, sys, time
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, sidebar

HERE = os.path.dirname(os.path.abspath(__file__))
OLD = HERE + '/fixtures/stage_old_session.xml'
FIRST_ROOM = ('x', 'y', 'ampX', 'ampSide')   # where a player and their amp stood in the first room: read past, never written
DRIVE = lr.WORK + '/drive-places'
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)

# ---------------------------------------------------------------------------------------------------------------------------
# 1. the rules by table
def P(key, kind, bass=False, station='', wish=''):
    return dict(key=key, kind=kind, bass=bass, station=station, wish=wish)
def G(key, **k): return P(key, 'stringed', **k)
def B(key, **k): return P(key, 'stringed', bass=True, **k)
def D(key, **k): return P(key, 'drum', **k)
def K(key, **k): return P(key, 'keys', **k)
def V(key, **k): return P(key, 'vocal', **k)
SEAT = {'do': 'seat'}
def MOVE(who, to): return {'do': 'move', 'who': who, 'to': to}
def REMOVE(who): return {'do': 'remove', 'who': who}
def ADD(p): return {'do': 'add', 'player': p}

guitars = lambda n: [G('g%d' % i) for i in range(1, n + 1)]
FLOOR = ['l2', 'l1', 'l3', 'r3', 'r1', 'r4', 'r2']       # (in the order of the band strip)
NAMES = ['Front left', 'Back left', 'Front middle left', 'Front middle right', 'Back right', 'Middle right', 'Front right']
eight = [G('Yash'), B('John'), V('Ana'), D('Mason'), V('Ben'), K('Priya'), G('Lee'), G('Zoe')]
seated_eight = {'Yash': 'l2', 'John': 'l1', 'Ana': 'l3', 'Mason': 'd1', 'Ben': 'r3', 'Priya': 'r1', 'Lee': 'r2', 'Zoe': 'r4'}
# (name, players, steps, expected: per step (result, {key: station}) with only the keys that matter)
CASES = [
    ('the band of eight lands as in the approved picture', eight, [SEAT], [('seated', seated_eight)]),
    ('the band\'s own three: Front left, Back left, the riser', [G('Yash'), B('John'), D('Mason')], [SEAT], [('seated', {'Yash': 'l2', 'John': 'l1', 'Mason': 'd1'})]),
    ('seven guitarists fill the floor in their order, the eighth is not in the room (never the riser)', guitars(8), [SEAT],
     [('seated', dict(zip(['g%d' % i for i in range(1, 9)], ['l2', 'r2', 'r4', 'r3', 'l3', 'r1', 'l1', ''])))]),
    ('seven bassists in theirs', [B('b%d' % i) for i in range(1, 8)], [SEAT], [('seated', dict(zip(['b%d' % i for i in range(1, 8)], ['l1', 'r4', 'r1', 'r2', 'l2', 'l3', 'r3'])))]),
    ('seven keyboard players in theirs', [K('k%d' % i) for i in range(1, 8)], [SEAT], [('seated', dict(zip(['k%d' % i for i in range(1, 8)], ['r1', 'l1', 'r4', 'r2', 'l2', 'r3', 'l3'])))]),
    ('seven singers in theirs, the eighth not on the riser though it is free', [V('v%d' % i) for i in range(1, 9)], [SEAT],
     [('seated', dict(zip(['v%d' % i for i in range(1, 9)], ['l3', 'r3', 'r4', 'r2', 'l2', 'r1', 'l1', ''])))]),
    ('a second drummer is not in the room though the floor is free', [D('a'), D('b')], [SEAT], [('seated', {'a': 'd1', 'b': ''})]),
    ('...and takes the riser when the first leaves', [D('a'), D('b')], [SEAT, REMOVE('a')], [('seated', {'b': ''}), ('seated', {'b': 'd1'})]),
    ('a player keeps their floor place when they change from guitar to keys or to singing', [K('a', station='l2'), V('b', station='r4')], [SEAT], [('seated', {'a': 'l2', 'b': 'r4'})]),
    ('a guitarist who becomes a drummer goes to the riser', [D('a', station='l2')], [SEAT], [('seated', {'a': 'd1'})]),
    ('a place of the older room is unknown here: seated by the order', [G('a', station='s3'), V('b', station='v1')], [SEAT], [('seated', {'a': 'l2', 'b': 'l3'})]),
    ('a wish is taken if free (Add player from a place)', [V('a', wish='r1')], [SEAT], [('seated', {'a': 'r1'})]),
    ('a drummer\'s wish for the floor, and a singer\'s for the riser, give the order', [D('a', wish='l2'), V('b', wish='d1')], [SEAT], [('seated', {'a': 'd1', 'b': 'l3'})]),
    ('a singer and a guitarist change over', eight, [SEAT, MOVE('Ana', 'l2')], [('seated', seated_eight), ('ok', dict(seated_eight, Ana='l2', Yash='l3'))]),
    ('a guitarist and a keyboard player change over', eight, [SEAT, MOVE('Yash', 'r1')], [('seated', seated_eight), ('ok', dict(seated_eight, Yash='r1', Priya='l2'))]),
    ('nobody but a drummer on the riser', eight, [SEAT, MOVE('Ana', 'd1')], [('seated', seated_eight), ('wrongKind', seated_eight)]),
    ('a drummer nowhere on the floor', eight, [SEAT, MOVE('Mason', 'l2')], [('seated', seated_eight), ('wrongKind', seated_eight)]),
    ('a player not in the room takes a place, and the other is then not in it', guitars(7) + [V('late')], [SEAT, MOVE('late', 'l2')],
     [('seated', {'late': ''}), ('ok', {'late': 'l2', 'g1': ''})]),
    ('earlier players first, and nobody twice', [V('a', station='l2'), G('b', station='l2')], [SEAT], [('seated', {'a': 'l2', 'b': 'r2'})]),
    ('seven floor players and a drummer fill the room; the next is not in it, and is added all the same', eight, [SEAT, ADD(G('late'))], [('seated', seated_eight), ('seated', dict(seated_eight, late=''))]),
    ('a place that comes free seats the player who was not in the room', guitars(8), [SEAT, REMOVE('g2')],
     [('seated', {'g8': ''}), ('seated', {'g8': 'r2', 'g1': 'l2', 'g3': 'r4'})]),
    ('the earliest added who is not in the room is seated first', guitars(9), [SEAT, REMOVE('g1')],
     [('seated', {'g8': '', 'g9': ''}), ('seated', {'g8': 'l2', 'g9': ''})]),
    ('nobody moves when someone leaves', eight, [SEAT, REMOVE('Yash')], [('seated', seated_eight), ('seated', {k: v for k, v in seated_eight.items() if k != 'Yash'})]),
    ('a newcomer never takes a place someone holds', [G('a'), B('b')], [SEAT, ADD(G('new'))], [('seated', {'a': 'l2', 'b': 'l1'}), ('seated', {'a': 'l2', 'b': 'l1', 'new': 'r2'})]),
    ('a wish that is taken gives the order', [G('a', station='r1'), G('b', wish='r1')], [SEAT], [('seated', {'a': 'r1', 'b': 'l2'})]),
    ('a move to a free place moves', [G('a'), B('b')], [SEAT, MOVE('a', 'r3')], [('seated', {'a': 'l2', 'b': 'l1'}), ('ok', {'a': 'r3', 'b': 'l1'})]),
    ('a move to the place one stands at does nothing', eight, [SEAT, MOVE('Yash', 'l2')], [('seated', seated_eight), ('same', seated_eight)]),
    ('an unknown place is refused', eight, [SEAT, MOVE('Yash', 's3')], [('seated', seated_eight), ('unknownPlace', seated_eight)]),
    ('a second drummer, not in the room, takes the riser: the first is then not in it', [D('a'), D('b')], [SEAT, MOVE('b', 'd1')], [('seated', {'b': ''}), ('ok', {'a': '', 'b': 'd1'})]),
    ('a singer who takes a guitar keeps their place', [G('a', station='l3')], [SEAT], [('seated', {'a': 'l3'})]),
]

# --- the Small room (small-a): sm1 is where a kit stands and takes anyone, a drummer first; sm2 to sm4 anyone but a drummer
SMALL = 'small-a'
four_piece = [D('Mason'), B('John'), G('Yash'), K('Ana')]
seated_four = {'Mason': 'sm1', 'John': 'sm2', 'Yash': 'sm3', 'Ana': 'sm4'}
no_drummer = [G('a'), G('b'), B('c'), V('d')]
SMALL_CASES = [
    ('Small room: the four-piece lands as in the approved picture (drums Back middle, bass Front left, guitar Front right, keys Front middle)', four_piece, [SEAT], [('seated', seated_four)]),
    ('Small room: the three-piece of the other approved picture (drums, guitar Front right, singer Front middle)', [D('m'), G('g'), V('v')], [SEAT], [('seated', {'m': 'sm1', 'g': 'sm3', 'v': 'sm4'})]),
    ('Small room: four players and no drummer are all seated, the last at the kit\'s place', no_drummer, [SEAT], [('seated', {'a': 'sm3', 'b': 'sm2', 'c': 'sm4', 'd': 'sm1'})]),
    ('Small room: four guitarists in their order', guitars(4), [SEAT], [('seated', {'g1': 'sm3', 'g2': 'sm2', 'g3': 'sm4', 'g4': 'sm1'})]),
    ('Small room: four bassists, four keyboard players, four singers in theirs', [B('b%d' % i) for i in range(1, 5)] , [SEAT], [('seated', {'b1': 'sm2', 'b2': 'sm3', 'b3': 'sm4', 'b4': 'sm1'})]),
    ('Small room: four keyboard players', [K('k%d' % i) for i in range(1, 5)], [SEAT], [('seated', {'k1': 'sm4', 'k2': 'sm2', 'k3': 'sm3', 'k4': 'sm1'})]),
    ('Small room: four singers', [V('v%d' % i) for i in range(1, 5)], [SEAT], [('seated', {'v1': 'sm4', 'v2': 'sm2', 'v3': 'sm3', 'v4': 'sm1'})]),
    ('Small room: a drummer who arrives takes the kit\'s place, and the player there moves to the free front place (rooms-plan 5.3)',
     no_drummer, [SEAT, REMOVE('c'), ADD(D('drummer'))],
     [('seated', {'d': 'sm1'}), ('seated', {'a': 'sm3', 'b': 'sm2', 'd': 'sm1'}), ('seated', {'a': 'sm3', 'b': 'sm2', 'd': 'sm4', 'drummer': 'sm1'})]),
    ('Small room: ...by their own order: a guitarist moved off the kit\'s place goes to Front right when it is free',
     [G('a', station='sm1'), V('b', station='sm4')], [SEAT, ADD(D('drummer'))], [('seated', {'a': 'sm1', 'b': 'sm4'}), ('seated', {'a': 'sm3', 'b': 'sm4', 'drummer': 'sm1'})]),
    ('Small room: a drummer who arrives while every place is held is not in the room, and nobody moves', no_drummer, [SEAT, ADD(D('drummer'))],
     [('seated', {'d': 'sm1'}), ('seated', {'a': 'sm3', 'b': 'sm2', 'c': 'sm4', 'd': 'sm1', 'drummer': ''})]),
    ('Small room: a second drummer is not in the room though a front place is free: the first has nowhere else to go', [D('m'), D('n'), G('g')], [SEAT],
     [('seated', {'m': 'sm1', 'n': '', 'g': 'sm3'})]),
    ('Small room: ...and takes the kit\'s place when the first leaves', [D('m'), D('n'), G('g')], [SEAT, REMOVE('m')], [('seated', {'n': ''}), ('seated', {'n': 'sm1', 'g': 'sm3'})]),
    ('Small room: a drummer first: with the band added drummer last, the drummer still has the kit\'s place', [G('g'), B('b'), K('k'), D('m')], [SEAT],
     [('seated', {'g': 'sm3', 'b': 'sm2', 'k': 'sm4', 'm': 'sm1'})]),
    ('Small room: a guitarist dropped on the drummer at the kit\'s place: the drummer cannot stand at a front place (otherCannotSwap)', four_piece, [SEAT, MOVE('Yash', 'sm1')],
     [('seated', seated_four), ('otherCannotSwap', seated_four)]),
    ('Small room: a drummer nowhere at the front', four_piece, [SEAT, MOVE('Mason', 'sm2')], [('seated', seated_four), ('wrongKind', seated_four)]),
    ('Small room: two front players change over', four_piece, [SEAT, MOVE('Yash', 'sm2')], [('seated', seated_four), ('ok', dict(seated_four, Yash='sm2', John='sm3'))]),
    ('Small room: with no drummer, the player at the kit\'s place and one at the front change over', no_drummer, [SEAT, MOVE('d', 'sm3')],
     [('seated', {'a': 'sm3', 'd': 'sm1'}), ('ok', {'a': 'sm1', 'b': 'sm2', 'c': 'sm4', 'd': 'sm3'})]),
    ('Small room: a singer moves to the free kit\'s place', [V('v')], [SEAT, MOVE('v', 'sm1')], [('seated', {'v': 'sm4'}), ('ok', {'v': 'sm1'})]),
    ('Small room: a guitarist who becomes a drummer goes to the kit\'s place', [D('a', station='sm3')], [SEAT], [('seated', {'a': 'sm1'})]),
    ('Small room: a singer at the kit\'s place who takes up the drums stays there', [D('a', station='sm1'), G('b', station='sm3')], [SEAT], [('seated', {'a': 'sm1', 'b': 'sm3'})]),
    ('Small room: a place of the Big room is unknown here: seated by the order', [G('a', station='l2'), D('m', station='d1')], [SEAT], [('seated', {'a': 'sm3', 'm': 'sm1'})]),
    ('Small room: a move to a place of the Big room is refused', four_piece, [SEAT, MOVE('Yash', 'l2')], [('seated', seated_four), ('unknownPlace', seated_four)]),
    ('Small room: a fifth player (only a file edited by hand holds one) is not in the room', four_piece + [V('late')], [SEAT], [('seated', dict(seated_four, late=''))]),
]
SOLO = 'solo-a'
SOLO_CASES = [
    ('Solo room: a drummer stands at its one place', [D('a')], [SEAT], [('seated', {'a': 'solo'})]),
    ('Solo room: so does a guitarist, a bassist, a keyboard player, a singer', [G('a')], [SEAT], [('seated', {'a': 'solo'})]),
    ('Solo room: a bassist', [B('a')], [SEAT], [('seated', {'a': 'solo'})]),
    ('Solo room: a keyboard player', [K('a')], [SEAT], [('seated', {'a': 'solo'})]),
    ('Solo room: a singer', [V('a')], [SEAT], [('seated', {'a': 'solo'})]),
    ('Solo room: a second player (only a file edited by hand holds one) is not in the room, and the first is not moved', [G('a'), D('b')], [SEAT], [('seated', {'a': 'solo', 'b': ''})]),
    ('Solo room: a place of the Small room is unknown here', [G('a', station='sm3')], [SEAT, MOVE('a', 'sm1')], [('seated', {'a': 'solo'}), ('unknownPlace', {'a': 'solo'})]),
]
# (room, name, players, steps, expected): the Big room's cases are the ones above, unchanged
ROOM_CASES = [('', ) + c for c in CASES] + [(SMALL, ) + c for c in SMALL_CASES] + [(SOLO, ) + c for c in SOLO_CASES]

# --- the one addition to seating (a newcomer taking a place from a player who has a free place elsewhere) never fires in the
#     Big room or the Solo room: made-up bands, seated here by the rule WITHOUT it (from the tables the copy reports), must come
#     out of the copy the same. In the Small room the same bands differ somewhere, or this would prove nothing.
ORDER_OF = {'drum': 'drums', 'keys': 'keys', 'vocal': 'vocals'}
def seat_without_addition(table, players):
    takes = {p['id']: p['takes'] for p in table['stations']}
    out, taken = {}, []
    for p in players:
        st = p['station']
        if st in takes and p['kind'] in takes[st] and st not in taken: taken.append(st); out[p['key']] = st
        else: out[p['key']] = ''
    for p in players:
        if out[p['key']]: continue
        order = table['prefer'][ORDER_OF.get(p['kind'], 'bass' if p['bass'] else 'guitar')]
        for st in ([p['wish']] if p['wish'] else []) + order:
            if st in takes and p['kind'] in takes[st] and st not in taken: taken.append(st); out[p['key']] = st; break
    return out

def made_up_bands(table, n, seed):
    import random
    r = random.Random(seed)
    ids = [p['id'] for p in table['stations']] + ['', '', 'nowhere']
    bands = []
    for i in range(n):
        size = r.randint(1, len(table['stations']) + 3)
        band = []
        for k in range(size):
            kind = r.choice(['drum', 'drum', 'stringed', 'stringed', 'stringed', 'keys', 'vocal', 'vocal'])
            band.append(P('p%d' % k, kind, bass=(kind == 'stringed' and r.random() < 0.4), station=r.choice(ids), wish=r.choice(ids) if r.random() < 0.2 else ''))
        bands.append(band)
    return bands

def table_tests():
    print('-- the rules by table (--test-places)')
    src, out = lr.WORK + '/places-in.json', lr.WORK + '/places-out.json'
    art = os.path.dirname(HERE) + '/art/stage/'
    cases = [dict(name=n, room=room, players=p, steps=s) for room, n, p, s, _ in ROOM_CASES]
    # (the made-up bands need the tables, which are the copy's to say: they are built from the art's files, which the tables
    #  are then held against, so a table that differs fails there first)
    small_art, solo_art = json.load(open(art + 'small.json'))['places'], json.load(open(art + 'solo2.json'))['places']
    study = json.load(open(art + 'study.json'))
    random_rooms = [('woodroom-b', [s['place'] for s in study['stations']]), (SMALL, [s['id'] for s in small_art['stations']]), (SOLO, [s['id'] for s in solo_art['stations']])]
    random_bands = {}
    for seed, (room, ids) in enumerate(random_rooms):
        random_bands[room] = made_up_bands(dict(stations=[dict(id=i) for i in ids]), 400, 20261216 + seed)
        cases += [dict(name='made-up %s %d' % (room, i), room=room, players=b, steps=[SEAT]) for i, b in enumerate(random_bands[room])]
    json.dump(dict(cases=cases), open(src, 'w'))
    if os.path.exists(out): os.remove(out)
    said = run_tables(src, out)
    check('the table runner ran', 'PLACES done' in said and os.path.exists(out), said[-300:])
    if not os.path.exists(out): return
    answers = json.load(open(out)); plan = answers['plan']
    rooms = {r['room']: r for r in answers['rooms']}

    # the three rooms
    check('three rooms, smallest first: solo-a, small-a, woodroom-b', [r['room'] for r in answers['rooms']] == ['solo-a', 'small-a', 'woodroom-b'], [r['room'] for r in answers['rooms']])
    check('they are called Solo room, Small room and Big room', [r['name'] for r in answers['rooms']] == ['Solo room', 'Small room', 'Big room'], [r['name'] for r in answers['rooms']])
    check('the Solo room holds 1 player, the Small room 4, the Big room has no limit (0)', [r['most'] for r in answers['rooms']] == [1, 4, 0], [r['most'] for r in answers['rooms']])
    every = [p['id'] for r in answers['rooms'] for p in r['stations']]
    check('no place id is in two rooms (13 places, 13 ids)', len(every) == 13 and len(set(every)) == 13, every)
    kind_of_order = dict(drums='drum', keys='keys', guitar='stringed', bass='stringed', vocals='vocal')
    for r in answers['rooms']:
        wrong = {k: order for k, order in r['prefer'].items() if sorted(order) != sorted(p['id'] for p in r['stations'] if kind_of_order[k] in p['takes'])}
        check('%s: each of the five orders names every place that takes its kind, once, and no other' % r['name'], set(r['prefer']) == set(kind_of_order) and not wrong, wrong)

    # the Big room: study.json's, as before there were three rooms
    big = rooms['woodroom-b']
    check('the room is woodroom-b', answers['room'] == 'woodroom-b', answers['room'])
    check('the Big room\'s table is the one reported as before ("plan")', plan['stations'] == big['stations'] and plan['prefer'] == big['prefer'])
    check('the places are study.json\'s: ids, the art\'s own ids and names', {(p['id'], p['art'], p['name']) for p in plan['stations']} == {(p['place'], p['id'], p['name']) for p in study['stations']},
          ([(p['id'], p['name']) for p in plan['stations']], [(p['place'], p['name']) for p in study['stations']]))
    takes = {p['place']: ['drum'] if p['takes'] == 'drummer' else ['stringed', 'keys', 'vocal'] for p in study['stations']}
    check('the riser takes a drummer only, every floor place anyone else', {p['id']: p['takes'] for p in plan['stations']} == takes, plan['stations'])
    orders = plan['prefer']
    check('every order but the drummer\'s names every floor place once', all(sorted(orders[k]) == sorted(FLOOR) for k in ('keys', 'guitar', 'bass', 'vocals')) and orders['drums'] == ['d1'], orders)
    check('the Big room\'s places in the band strip\'s order, unchanged', [p['id'] for p in plan['stations']] == ['l2', 'l1', 'l3', 'd1', 'r3', 'r1', 'r4', 'r2'], [p['id'] for p in plan['stations']])
    check('the Big room has no stools', not any(p['stool'] for p in plan['stations']), [p['stool'] for p in plan['stations']])

    # the two new rooms: the `places` block of the art's file for each (docs/rooms-plan.md 3.5)
    for room, places, file in ((SMALL, small_art, 'small.json'), (SOLO, solo_art, 'solo2.json')):
        t = rooms[room]; who = t['name']
        check('%s: its id, name and limit are %s\'s' % (who, file), (t['room'], t['name'], t['most']) == (places['room'], places['name'], places['most']), (t['room'], t['name'], t['most']))
        check('%s: its places are in the order of the band strip (%s)' % (who, ' '.join(places['strip'])), [p['id'] for p in t['stations']] == places['strip'], [p['id'] for p in t['stations']])
        check('%s: the places\' names' % who, {p['id']: p['name'] for p in t['stations']} == {p['id']: p['name'] for p in places['stations']}, {p['id']: p['name'] for p in t['stations']})
        check('%s: who each place takes' % who, {p['id']: sorted(p['takes']) for p in t['stations']} == {p['id']: sorted(p['takes']) for p in places['stations']}, {p['id']: p['takes'] for p in t['stations']})
        check('%s: the art\'s id of a place is its place id' % who, all(p['art'] == p['id'] for p in t['stations']))
        check('%s: the five orders of preference' % who, t['prefer'] == places['prefer'], t['prefer'])
        check('%s: a stool\'s spot at every place the art has one, and nowhere else' % who, {p['id']: p['stool'] for p in t['stations'] if p['stool']} == {k: v['spot'] for k, v in places['stools'].items()},
              {p['id']: p['stool'] for p in t['stations']})
        own = json.load(open(art + file))['stations']
        check('%s: the room file\'s own stations are these places' % who, sorted(s['id'] for s in own) == sorted(p['id'] for p in t['stations']), [s['id'] for s in own])
    small = rooms[SMALL]
    check('Small room: the kit\'s place takes anyone, a drummer first: the drummers\' order is it alone, every other order ends with it',
          small['prefer']['drums'] == ['sm1'] and all(small['prefer'][k][-1] == 'sm1' for k in ('guitar', 'bass', 'keys', 'vocals')), small['prefer'])
    check('Small room: only the kit\'s place takes a drummer', [p['id'] for p in small['stations'] if 'drum' in p['takes']] == ['sm1'])

    named = len(ROOM_CASES)
    against([c[1:] for c in ROOM_CASES], dict(cases=answers['cases'][:named]))
    check('every case was judged in the room it names', [c['room'] for c in answers['cases'][:named]] == [c[0] or 'woodroom-b' for c in ROOM_CASES])

    # the seating addition: never in the Big room or the Solo room
    got = {}
    for c in answers['cases'][named:]: got.setdefault(c['room'], []).append(c['steps'][0]['stations'])
    for room, _ in random_rooms:
        want = [seat_without_addition(rooms[room], band) for band in random_bands[room]]
        differ = [i for i, (w, g) in enumerate(zip(want, got.get(room, []))) if w != g]
        twice = [i for i, g in enumerate(got.get(room, [])) if len([v for v in g.values() if v]) != len({v for v in g.values() if v})]
        if room == SMALL:
            check('Small room: of 400 made-up bands, some are seated otherwise than without the addition (it fires there: %d)' % len(differ), len(got.get(room, [])) == 400 and len(differ) > 0)
            moved_for = [i for i in differ if not any(p['kind'] == 'drum' and got[room][i][p['key']] == 'sm1' and want[i][p['key']] == '' for p in random_bands[room][i])]
            check('...and only ever for a drummer who would not have been in the room and now has the kit\'s place', not moved_for, moved_for[:5])
            n_in = lambda seats: sum(1 for v in seats.values() if v)
            fewer = [i for i in differ if n_in(got[room][i]) < n_in(want[i]) or (len(random_bands[room][i]) <= 4 and n_in(got[room][i]) != n_in(want[i]) + 1)]
            check('...each time seating one player more than without it in a band the room holds (never fewer in a larger one, which only a file edited by hand is)', not fewer, fewer[:5])
        else:
            check('%s: 400 made-up bands are seated exactly as the rule without the addition seats them (it never fires there)' % rooms[room]['name'],
                  len(got.get(room, [])) == 400 and not differ, differ[:5])
        check('...nobody twice at a place', not twice, twice[:5])

def against(cases, answers):
    for (name, players, steps, expected), answer in zip(cases, answers['cases']):
        got = answer['steps']
        ok = len(got) == len(expected)
        for (result, want), step in zip(expected, got):
            ok = ok and step['result'] == result and all(step['stations'].get(k) == v for k, v in want.items())
            # nobody twice
            held = [v for v in step['stations'].values() if v]
            ok = ok and len(held) == len(set(held))
        check(name, ok, json.dumps(got))

def run_tables(src, out):
    return lr.once(['--test-places', src, out], timeout=60)

# ---------------------------------------------------------------------------------------------------------------------------
# 2 and 3. the engine and the Stage, in a test copy
def start_copy():
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False)
    time.sleep(2.5)

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def places():
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run('do engine places ' + f)
    return json.load(open(f))

def stage_dump():
    f = DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f)
    return json.load(open(f))

def by_name(d): return {p['name']: p for p in d['players']}
def stations(d): return {p['name']: p['station'] for p in d['players']}
def state_people(): return {p['name']: p for p in lr.get('/state')['members']}
def pid(name): return by_name(places())[name]['id']
def wait_saved(before):
    for _ in range(60):
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > before: return True
    return False
def session_members():
    root = ET.parse(lr.DATA + '/session.xml').getroot()
    return root, {m.get('name'): m for m in root.findall('Member')}

def engine_tests():
    print('-- the engine: an old session migrated in a test copy')
    lr.fixture_band(OLD)
    original = open(OLD, 'rb').read()
    start_copy()
    try:
        d = places()
        want = {'Mason': 'd1', 'Yash': 'l2', 'John': 'l1', 'Ana': 'r1', 'Lee': 'l3', 'Sam': 'r2'}
        check('an old session is seated by the orders of preference, not by where each stood', stations(d) == want, stations(d))
        check('the room is woodroom-b', d['room'] == 'woodroom-b')
        people = state_people()
        check('/state has station and notInRoom for each player', all('station' in p and 'notInRoom' in p for p in people.values())
              and people['Yash']['station'] == 'l2' and people['Yash']['notInRoom'] is False, {n: (p.get('station'), p.get('notInRoom')) for n, p in people.items()})
        check('/state keeps the instruments as they were (no station on a microphone row)', all('station' not in r for p in people.values() for r in p['rig']))

        # the backup and the new file
        backup = lr.DATA + '/session.xml.before-stations'
        for _ in range(40):
            if os.path.exists(backup) and 'stageRoom' in open(lr.DATA + '/session.xml').read(): break
            time.sleep(0.5)
        check('the old session.xml is kept as session.xml.before-stations, byte for byte', os.path.exists(backup) and open(backup, 'rb').read() == original)
        check('...and nothing is left under the name the copy is first written under', not os.path.exists(backup + '.part'))
        root, ms = session_members()
        check('session.xml is written with stageRoom="woodroom-b"', root.get('stageRoom') == 'woodroom-b', root.get('stageRoom'))
        check('each player is written with their station', {n: m.get('station') for n, m in ms.items() if m.get('owner') == '0'} == want,
              {n: m.get('station') for n, m in ms.items()})
        check('an instrument has no station attribute', ms['Yash mic'].get('station') is None)
        old_root = ET.fromstring(original.decode('utf-8').split('?>', 1)[1])
        old_ms = {m.get('name'): m for m in old_root.findall('Member')}
        # where a player and their amp stood in the first room (docs/cleanup-old-stage.md step 7): an old file has all four on
        # every member and still loads (everything above ran on one); this build writes none of them
        check('the old session.xml has x, y, ampX and ampSide on every member (it is a file from before places)',
              bool(old_ms) and all(m.get(a) is not None for m in old_ms.values() for a in FIRST_ROOM), {n: [a for a in FIRST_ROOM if m.get(a) is None] for n, m in old_ms.items()})
        check('...everyone in it is in the band, by name', set(ms) == set(old_ms), (sorted(ms), sorted(old_ms)))
        left = {n: [a for a in FIRST_ROOM if m.get(a) is not None] for n, m in ms.items()}
        check('x, y, ampX and ampSide are no longer written on any member', not any(left.values()), {n: v for n, v in left.items() if v})
        check('...the old scene in the file is kept as it was saved, attributes and all (a scene is rewritten only when saved again)',
              any(m.get('ampX') is not None for sc in root.findall('Scene') for m in sc.find('Band').findall('Member')))
        backup_time = os.path.getmtime(backup)

        # overflow: guitarists added from a phone are never refused
        for i in range(5):
            lr.cmd(a='addMember', type='Guitar', wait=0.3)
        d = places()
        guitarists = [p for p in d['players'] if p['kind'] == 'stringed']
        check('Add is never refused: 8 guitar and bass players in the band', len(guitarists) == 8, len(guitarists))
        out = [p for p in d['players'] if p['notInRoom']]
        check('three are not in the room (seven floor places, five of them taken before)', len(out) == 3 and all(p['station'] == '' for p in out), [p['name'] for p in out])
        held = [p['station'] for p in d['players'] if p['station']]
        check('nobody stands at a place twice', len(held) == len(set(held)))
        check('/state says notInRoom for them', all(state_people()[p['name']]['notInRoom'] is True for p in out))
        first_out, second_out, third_out = out

        # a place comes free: the earliest who is not in the room takes it, and the engine says so
        lr.cmd(a='removeMember', owner=by_name(d)['Sam']['id'], wait=0.5)
        d = places()
        check('when Sam leaves, the first player not in the room takes Front right', by_name(d)[first_out['name']]['station'] == 'r2', stations(d))
        check('...the other two stay not in the room', by_name(d)[second_out['name']]['notInRoom'] and by_name(d)[third_out['name']]['notInRoom'])
        check('...and the engine says "%s now stands at Front right."' % first_out['name'], d['notice'] == first_out['name'] + ' now stands at Front right.', d['notice'])
        check('...nobody else moved', all(stations(d)[n] == want[n] for n in ('Mason', 'Yash', 'John', 'Ana', 'Lee')))

        # Stands at: swap, refusal, undo
        yash, john, lee, mason = (by_name(d)[n]['id'] for n in ('Yash', 'John', 'Lee', 'Mason'))
        run('do engine station %d l1' % yash)
        d = places()
        check('Stands at: Yash to Back left swaps with John', d['lastMove'] == 'ok' and stations(d)['Yash'] == 'l1' and stations(d)['John'] == 'l2', stations(d))
        check('...undo is offered as "Undo move Yash"', d['canUndo'] and d['undoName'] == 'Undo move Yash', d['undoName'])
        check('.../state follows', state_people()['Yash']['station'] == 'l1')
        run('do engine undomove')
        d = places()
        check('undo puts both back', d['lastMove'] == 'undone' and stations(d)['Yash'] == 'l2' and stations(d)['John'] == 'l1', stations(d))
        check('...and nothing more to undo', not d['canUndo'])
        run('do engine station %d d1' % yash)
        d = places()
        check('Yash to the Drum riser is refused (only a drummer stands there), nothing moves', d['lastMove'] == 'wrongKind' and stations(d)['Yash'] == 'l2' and stations(d)['Mason'] == 'd1')
        run('do engine station %d l2' % mason)
        d = places()
        check('Mason to Front left is refused (the riser is the only place for a kit)', d['lastMove'] == 'wrongKind' and stations(d)['Yash'] == 'l2' and stations(d)['Mason'] == 'd1')
        run('do engine station %d l2' % lee)
        d = places()
        check('Lee (a singer) to Front left swaps with Yash: a floor place takes anyone but a drummer', d['lastMove'] == 'ok' and stations(d)['Lee'] == 'l2' and stations(d)['Yash'] == 'l3', stations(d))
        run('do engine undomove')
        check('...undone', stations(places())['Lee'] == 'l3')

        # a player not in the room takes a taken place; the other is then not in the room
        second = by_name(places())[second_out['name']]['id']
        run('do engine station %d l2' % second)
        d = places()
        check('a player not in the room takes Front left: Yash is then not in the room', stations(d)[second_out['name']] == 'l2' and by_name(d)['Yash']['notInRoom'], stations(d))
        run('do engine undomove')
        d = places()
        check('...undone: Yash back at Front left, the other not in the room again', stations(d)['Yash'] == 'l2' and by_name(d)[second_out['name']]['notInRoom'], stations(d))

        # moving does not change anything a phone sees but the station
        before = lr.get('/state')
        run('do engine station %d l1' % yash)
        after = lr.get('/state')
        strip = lambda st: [{k: v for k, v in p.items() if k not in ('station', 'notInRoom')} for p in st['members']]
        no_levels = lambda people: [{**p, 'rig': [{k: v for k, v in r.items() if k != 'level'} for r in p['rig']], 'mix': {k: v for k, v in p['mix'].items() if k != 'level'}} for p in people]
        check('a move changes nothing on /state except station and notInRoom', no_levels(strip(before)) == no_levels(strip(after)))

        # Cmd Z on the Stage undoes it
        run('do stagetab windowkey command + Z')
        check('Cmd Z on the Stage undoes the move', stations(places())['Yash'] == 'l2')

        # a change of kind: a singer who takes a guitar keeps their place; one who takes the drums leaves the floor
        for other in (second_out, third_out): lr.cmd(a='removeMember', owner=by_name(places())[other['name']]['id'], wait=0.4)
        lr.cmd(a='attach', owner=lee, type='Guitar', wait=0.5)
        d = places()
        check('Lee takes a guitar: now a guitar and bass player, at the same place', by_name(d)['Lee']['kind'] == 'stringed' and stations(d)['Lee'] == 'l3', stations(d))
        lr.cmd(a='detach', id=[r['id'] for r in state_people()['Lee']['rig'] if r['type'] == 'Guitar'][0], wait=0.4)
        d = places()
        check('Lee gives the guitar back: still there', by_name(d)['Lee']['kind'] == 'vocal' and stations(d)['Lee'] == 'l3', stations(d))
        lr.cmd(a='attach', owner=lee, type='Drums', wait=0.5)
        d = places()
        check('Lee takes a drum kit while Mason has the riser: a drummer, not in the room', by_name(d)['Lee']['kind'] == 'drum' and by_name(d)['Lee']['notInRoom'], stations(d))
        lr.cmd(a='detach', id=[r['id'] for r in state_people()['Lee']['rig'] if r['type'] == 'Drums'][0], wait=0.4)
        d = places()
        check('Lee gives the kit back: at the free Front middle left', by_name(d)['Lee']['kind'] == 'vocal' and stations(d)['Lee'] == 'l3', stations(d))
        check('...the engine says "Lee now stands at Front middle left."', d['notice'] == 'Lee now stands at Front middle left.', d['notice'])

        # scenes: a recall does not move players
        lr.cmd(a='scene', n=-1, wait=0.4)      # the band as it is now, as scene 2 (scene 1 is the fixture's old one)
        run('do engine station %d l1' % yash)  # Yash and John swap after the scene was saved
        d0 = stations(places())
        lr.cmd(a='scene', n=1, wait=1.0)
        d = places()
        check('recalling a scene saved before a swap does not move anyone', stations(d) == d0, (stations(d), d0))
        lr.cmd(a='scene', n=0, wait=1.0)        # the fixture's old scene: Mason, Yash, and Kim (a bass, new to the room)
        d = places()
        check('an old scene: Mason and Yash keep their places (its old x is ignored)', stations(d).get('Mason') == 'd1' and stations(d).get('Yash') == 'l1', stations(d))
        check('...Kim, whom it brings in, is seated by the order (a bassist: Back left is Yash\'s, so Middle right)',
              stations(d).get('Kim') == 'r4', stations(d))
        check('...the others the scene does not hold have gone', set(stations(d)) == {'Mason', 'Yash', 'Kim'}, stations(d))
        lr.cmd(a='scene', n=1, wait=1.5)        # back to the saved band: those it brings back take the scene's place if free
        d = places()
        check('recalling the full scene: Yash keeps Back left; John, whose scene place that was, takes the one place left, Front left',
              stations(d).get('Yash') == 'l1' and stations(d).get('John') == 'l2', stations(d))
        check('...the others it brings back take their scene places, which are free', stations(d).get('Ana') == 'r1' and stations(d).get('Lee') == 'l3', stations(d))
        check('...Kim, not in that scene, has gone', 'Kim' not in stations(d), stations(d))

        # saved players: their place is a wish
        lr.cmd(a='removeMember', owner=by_name(d)[first_out['name']]['id'], wait=0.4)   # (Front right free)
        ana = by_name(d)['Ana']['id']
        lr.cmd(a='saveMember', owner=ana, wait=0.3)
        lib = ET.parse(lr.DATA + '/members.xml').getroot()
        saved_ana = [s for s in lib.findall('SavedMember') if s.get('name') == 'Ana'][0]
        check('members.xml keeps a saved player\'s station', saved_ana.find('Member').get('station') == 'r1')
        check('...and a player saved now has no x, y, ampX or ampSide', not any(m.get(a) is not None for m in saved_ana.findall('Member') for a in FIRST_ROOM))
        lr.cmd(a='removeMember', owner=ana, wait=0.3)
        lr.cmd(a='addMember', type='Keys', wait=0.3)   # someone else takes Back right meanwhile
        lr.cmd(a='addSaved', uid=saved_ana.get('uid'), wait=0.5)
        d = places()
        check('Ana comes back while Back right is taken: Front right, the first free in the order', stations(d).get('Ana') == 'r2', stations(d))

        # a restart keeps every place; the backup is not written again
        d0 = stations(places())
        before = os.path.getmtime(lr.DATA + '/session.xml')
        lr.cmd(a='renameMember', owner=mason, name='Mason', wait=0.1); lr.cmd(a='volume', id=mason, db=-3.0, wait=0.1)
        wait_saved(before)
        root = ET.parse(lr.DATA + '/session.xml').getroot()
        scene = [sc for sc in root.findall('Scene') if sc.get('name') != 'Old three']
        check('a scene saved now carries station on its players', bool(scene) and all(m.get('station') is not None for m in scene[0].find('Band').findall('Member') if m.get('owner') == '0'))
        check('...and no x, y, ampX or ampSide', bool(scene) and not any(m.get(a) is not None for m in scene[0].find('Band').findall('Member') for a in FIRST_ROOM))
        lr.stop(); time.sleep(1.0)
        start_copy()
        d = places()
        check('after a restart everyone stands where they stood', stations(d) == d0, (stations(d), d0))
        check('the backup was made once and never written again', os.path.getmtime(backup) == backup_time and open(backup, 'rb').read() == original)
        lr.stop(); time.sleep(1.0)

        # a session saved for the older room: everyone seated again by the orders, and the file kept under a name of its own
        text = open(lr.DATA + '/session.xml', encoding='utf-8').read().replace('stageRoom="woodroom-b"', 'stageRoom="woodroom-a"', 1)
        open(lr.DATA + '/session.xml', 'w', encoding='utf-8').write(text)
        older = open(lr.DATA + '/session.xml', 'rb').read()
        start_copy()
        d = places()
        check('a session for the older room is seated again: nobody twice, everyone placed', all(p['station'] for p in d['players'])
              and len({p['station'] for p in d['players']}) == len(d['players']), stations(d))
        check('...by the orders: Yash and John back at Front left and Back left', stations(d).get('Yash') == 'l2' and stations(d).get('John') == 'l1', stations(d))
        second_backup = lr.DATA + '/session.xml.before-woodroom-b'
        for _ in range(40):
            if os.path.exists(second_backup) and 'stageRoom="woodroom-b"' in open(lr.DATA + '/session.xml').read(): break
            time.sleep(0.5)
        check('...the file it came from is kept as session.xml.before-woodroom-b, byte for byte', os.path.exists(second_backup) and open(second_backup, 'rb').read() == older)
        check('...and the first backup is untouched', open(backup, 'rb').read() == original)
    finally:
        lr.stop(); time.sleep(1.0)

def backup_refused_test():
    """No backup, no write: while session.xml.before-stations cannot be made, the old session.xml is not written over, not
    by the timed save and not by the save at quit; once it can be made, it is made whole and the session is written."""
    print('-- the one-time backup: while it cannot be made, session.xml is left alone')
    lr.fixture_band(OLD)
    original = open(OLD, 'rb').read()
    backup, part = lr.DATA + '/session.xml.before-stations', lr.DATA + '/session.xml.before-stations.part'
    os.makedirs(part); open(part + '/in-the-way', 'w').write('x')   # (the name the copy is first written under is taken by a folder)
    start_copy()
    try:
        d = places()
        check('the band is seated all the same', stations(d).get('Yash') == 'l2', stations(d))
        lr.cmd(a='volume', id=by_name(d)['Mason']['id'], db=-3.0, wait=0.1)
        time.sleep(8.0)   # (the timed save runs about every 3 s)
        check('with no backup possible, session.xml is not written (byte for byte the old file)', open(lr.DATA + '/session.xml', 'rb').read() == original)
        check('...and there is no backup that could pass for one', not os.path.exists(backup))
        check('...and the help line says so: "Changes to the band are not being saved: ..."',
              places()['notice'].startswith('Changes to the band are not being saved: Live Room could not keep a copy of the saved band first.'), places()['notice'])
        lr.stop(); time.sleep(1.0)
        check('...nor is it written at quit', open(lr.DATA + '/session.xml', 'rb').read() == original and not os.path.exists(backup))
        shutil.rmtree(part)
        start_copy()
        for _ in range(40):
            if os.path.exists(backup) and 'stageRoom' in open(lr.DATA + '/session.xml').read(): break
            time.sleep(0.5)
        check('once it can be made: the backup is the old file, byte for byte', os.path.exists(backup) and open(backup, 'rb').read() == original)
        check('...session.xml is then written with its places', 'stageRoom="woodroom-b"' in open(lr.DATA + '/session.xml').read())
        check('...and nothing is left under the copy\'s first name', not os.path.exists(part))
    finally:
        lr.stop(); time.sleep(1.0)

def unreadable_test():
    """A session.xml that cannot be read: the band starts empty, and the file is kept aside whole before anything writes
    (the save at quit would otherwise put an empty band over it)."""
    print('-- a session.xml that cannot be read is kept aside')
    lr.fixture_band(OLD)
    broken = open(OLD, 'rb').read()[:900]   # (cut off half way, as a full disk might leave it)
    open(lr.DATA + '/session.xml', 'wb').write(broken)
    start_copy()
    try:
        d = places()
        kept = [f for f in os.listdir(lr.DATA) if f.startswith('session.xml.unreadable-')]
        check('the band starts with no players', d['players'] == [], d['players'])
        check('the unreadable file is kept aside as session.xml.unreadable-<date>, byte for byte',
              len(kept) == 1 and open(lr.DATA + '/' + kept[0], 'rb').read() == broken, kept)
        check('...and nothing half-copied is left', not any(f.endswith('.part') for f in os.listdir(lr.DATA)))
        check('the help line says so and names the file', d['notice'].startswith('The saved band could not be read, so Live Room started with no players.')
              and kept and kept[0] in d['notice'], d['notice'])
        lr.stop(); time.sleep(1.0)
        check('after quitting, the kept file is still the old one', kept and open(lr.DATA + '/' + kept[0], 'rb').read() == broken)
    finally:
        lr.stop(); time.sleep(1.0)

def saved_player_test():
    """A saved player is seated once, when all of them is here: putting their plugin back reaches Engine::touch() while only
    part of them has been added, and whoever is seated then could be seated as the wrong kind and moved again."""
    print('-- saved players from before places (members.xml), each with a plugin to put back')
    lr.fixture_band(OLD)
    shutil.copy(HERE + '/fixtures/stage_old_members.xml', lr.DATA + '/members.xml')
    start_copy()
    try:
        d0 = stations(places())   # Mason d1, Yash l2, John l1, Ana r1, Lee l3, Sam r2
        lr.cmd(a='addSaved', uid='fixture-rae', wait=1.0)
        d = places()
        check('Rae (saved before places, stood on the right) takes the order: Middle right', stations(d).get('Rae') == 'r4', stations(d))
        check('...nobody else moved', all(stations(d)[n] == v for n, v in d0.items()), stations(d))
        lr.cmd(a='removeMember', owner=by_name(d)['Rae']['id'], wait=0.5)
        lr.cmd(a='addSaved', uid='fixture-kit', wait=1.0)
        d = places()
        check('Kit (a singer with a guitar) comes back as a guitar and bass player at Middle right', by_name(d).get('Kit', {}).get('kind') == 'stringed' and stations(d).get('Kit') == 'r4', stations(d))
        check('...seated once: the engine does not say Kit "now stands at" anywhere', 'Kit now stands at' not in d['notice'], d['notice'])
        check('...nobody else moved', all(stations(d)[n] == v for n, v in d0.items()), stations(d))
    finally:
        lr.stop(); time.sleep(1.0)

def stage_tests():
    print('-- Stands at, in their gear, and where a new player stands')
    lr.fixture_band(OLD)
    start_copy()
    try:
        d = places()
        yash, lee = by_name(d)['Yash']['id'], by_name(d)['Lee']['id']
        run('do stagetab select %d' % yash, 'wait 600', 'wait 200')   # (beside the player's screen: revision S)
        s = stage_dump()
        k = sidebar.items(s)
        check('their gear has no Stands at: a drag in the live room moves a player (the owner, 2026-12-11)', 'stands at' not in k, k.get('stands at'))
        check('...no note while Yash is in the room', 'Every place is taken' not in s['screen']['gear']['text'])
        run('do stagetab standsat %d' % yash)
        rows = [r.split('|') for r in stage_dump()['places']]
        check('the menu has no titles and one row per floor place, in the strip\'s order, Front left ticked',
              [r[0] for r in rows] == NAMES and all(r[4] == '0' and r[5] == '0' for r in rows) and [r[3] for r in rows] == ['1'] + ['0'] * 6, rows)
        check('...taken places read "John · swap", free ones "free", all can be chosen',
              [r[1] for r in rows] == ['', 'John · swap', 'Lee · swap', 'free', 'Ana · swap', 'free', 'Sam · swap'] and all(r[2] == '1' for r in rows), rows)
        run('do stagetab standsat %d' % lee)
        check('a singer\'s menu is the same list', [r.split('|')[0] for r in stage_dump()['places']] == NAMES, stage_dump()['places'])
        run('do stagetab standsat %d' % by_name(d)['Mason']['id'])
        check('a drummer\'s menu has one row, Drum riser', [r.split('|')[0] for r in stage_dump()['places']] == ['Drum riser'], stage_dump()['places'])
        run('do stagetab standsat %d l1' % yash)
        s = stage_dump()
        check('choosing Back left (the move a drop makes) moves Yash (a swap with John)', stations(places())['Yash'] == 'l1')
        check('...and says so, with the undo key', s['said'].startswith('Yash now stands at Back left.') and 'Cmd Z: undo' in s['said'], s['said'])
        f = DRIVE + '/window.json'
        run('do stagetab windowdump ' + f)
        undo = json.load(open(f))['undo']
        check('on the Stage, Edit > Undo reads "Undo move Yash", with help about the Stage, not the song',
              undo['name'] == 'Undo move Yash' and undo['active'] and 'song' not in undo['help'].lower() and 'place' in undo['help'] and 'picture' in undo['help'] and 'knob' not in undo['help'] and 'pedal' not in undo['help'], undo)
        run('do stagetab windowkey command + Z')
        check('Cmd Z puts Yash back at Front left', stations(places())['Yash'] == 'l2')
        run('do stagetab windowdump ' + f)
        undo = json.load(open(f))['undo']
        check('...then Undo cannot be chosen on the Stage, and its help still names moves', not undo['active'] and 'move' in undo['help'] and 'song' not in undo['help'].lower(), undo)

        # a guitarist who is not in the room: the note, and the menu's last rows
        for i in range(5): lr.cmd(a='addMember', type='Guitar', wait=0.2)
        d = places()
        ben = [p for p in d['players'] if p['notInRoom']][0]
        lr.cmd(a='renameMember', owner=ben['id'], name='Ben', wait=0.3)
        run('do stagetab select %d' % ben['id'], 'wait 600', 'wait 200')
        s = stage_dump(); k = sidebar.items(s)
        check('his gear says why he is not in the room: "Every place is taken. Ben still plays, hears and records as normal." under it',
              'Every place is taken. Ben still plays, hears and records as normal.' in s['screen']['gear']['text'])
        run('do stagetab standsat %d' % ben['id'])
        rows = [r.split('|') for r in stage_dump()['places']]
        last = rows[-1]
        check('his menu ends with "Not in the room", ticked, not a choice', last[0] == 'Not in the room' and last[2] == '0' and last[3] == '1', last)
        swap = [r for r in rows if r[0] == 'Front left'][0]
        check('...a swap row names who would leave the room: "Yash will then be not in the room. Yash still plays and records as normal."',
              swap[6] == 'Yash will then be not in the room. Yash still plays and records as normal.' and swap[1] == 'Yash · swap', swap)
        check('...with nothing highlighted: "Nothing about the sound changes."', last[6] == 'Nothing about the sound changes.')

        if os.environ.get('PLACES_SHOTS'):   # pictures for a look (not checks): the Stands at menu, and Ben's settings
            run('do stagetab select %d' % ben['id'], 'shot ' + lr.WORK + '/places-ben.png', 'do stagetab standsat %d show' % ben['id'], 'wait 400',
                'shot ' + lr.WORK + '/places-ben-menu.png', 'do stagetab quiet')
            print('   pictures:', lr.WORK + '/places-ben.png', lr.WORK + '/places-ben-menu.png')

        # a new player: where they stand is seen in the room, and said in their gear (T7)
        for p in places()['players']:      # those not in the room go, then Sam: Front right is the only free place
            if p['notInRoom'] and p['name'] != 'Ben': lr.cmd(a='removeMember', owner=p['id'], wait=0.3)
        lr.cmd(a='removeMember', owner=ben['id'], wait=0.3)
        lr.cmd(a='removeMember', owner=by_name(places())['Sam']['id'], wait=0.3)
        sidebar.add(run, 'Vocals', 'Zoe', place='r2')
        check('a singer added from the free Front right stands there', stations(places()).get('Zoe') == 'r2', stations(places()))
        sidebar.add(run, 'Keys', 'Max', finish=False)
        check('one more, with the floor full: their gear says so, and that they play as normal', 'Every place is taken. Max still plays, hears and records as normal.' in stage_dump()['screen']['gear']['text'])
        lr.cmd(a='removeMember', owner=by_name(places())['Max']['id'], wait=0.3)
        sidebar.add(run, 'Drums', 'Max')
        check('a second drummer is not in the room: the riser is taken', [p['notInRoom'] for p in places()['players'] if p['name'] == 'Max'] == [True])
        lr.cmd(a='removeMember', owner=by_name(places())['Max']['id'], wait=0.3)
        lr.cmd(a='removeMember', owner=by_name(places())['Mason']['id'], wait=0.3)
        sidebar.add(run, 'Drums', 'Max', place='l3')
        check('a drummer added from a floor place stands at the drum riser', stations(places()).get('Max') == 'd1', stations(places()))
    finally:
        lr.stop(); time.sleep(1.0)

def real_band_test():
    print('-- the made-up band (lr.made_up_band, Tests/fixtures/made_up_band.xml): saved before places, migrated as a real band would be')
    lr.made_up_band()
    root = ET.parse(lr.DATA + '/session.xml').getroot()
    saved_for = root.get('stageRoom')
    backup = None if saved_for == 'woodroom-b' else lr.DATA + ('/session.xml.before-stations' if saved_for is None else '/session.xml.before-woodroom-b')
    if backup is None: print('   (the real session is already for this room: nothing to migrate; checked as loaded)')
    start_copy()
    try:
        d = places()
        for p in d['players']:
            print('   %-12s %-9s -> %s %s' % (p['name'], p['kind'], p['station'] or '(not in the room)', p['place']))
        check('the made-up band: everyone at a place that takes them', all(not p['station'] or (p['station'] == 'd1') == (p['kind'] == 'drum') for p in d['players']))
        check('the made-up band: nobody left out while a place is free', len(d['players']) > 8 or all(p['station'] for p in d['players'] if p['kind'] != 'drum'))
        held = [p['station'] for p in d['players'] if p['station']]
        check('the made-up band: nobody twice', len(held) == len(set(held)))
        for _ in range(40):
            if backup is None or os.path.exists(backup): break
            time.sleep(0.5)
        check('the made-up band\'s copy got its one-time backup', backup is None or os.path.exists(backup), backup)
    finally:
        lr.stop(); time.sleep(1.0)

if __name__ == '__main__':
    table_tests()
    if sys.argv[1:] != ['tables']:
        engine_tests()
        backup_refused_test()
        saved_player_test()
        unreadable_test()
        stage_tests()
        real_band_test()
    print('\n%d checks, %d failed' % (count[0], len(failures)))
    for f in failures: print('  FAIL', f)
    sys.exit(1 if failures else 0)
