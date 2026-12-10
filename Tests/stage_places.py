# Places in the room (the photoreal Stage's phase 2, engine part: docs/stage-photoreal-plan.md 1.3 to 1.8, Design/03-stage.md
# revision P, P5 and P6). Where each player stands is only a picture; nothing here makes or records sound.
#
#  1. The rules by table, with no window and no band (`--test-places`, Source/StagePlaces.h): seating by the order of preference
#     (bass takes Front right first), overflow to "not in the room" (Add never refused), a singer's fallback to any free place with a
#     microphone, automatic seating when a place comes free (earliest first), claims (earlier wins, unknown ids dropped), change of
#     kind, Stands at's moves, swaps and refusals, and the migration of old sessions by the side of the room each player stood on.
#  2. The engine, in a silent test copy started on an old session (Tests/fixtures/stage_old_session.xml): migration on load, the
#     one-time backup session.xml.before-stations (the old file byte for byte, never written again), station and stageRoom in
#     session.xml with the old x, y, ampX and ampSide carried unchanged, /state's station and notInRoom, overflow, seating when a place
#     comes free with its "now stands at" notice, change of kind, Stands at with swap, refusal and undo (also Cmd Z on the Stage), a
#     scene recall not moving players (an old scene's newcomer seated by the order), saved players (members.xml), a restart, and a
#     session saved for another room seated again.
#     Also (architect's review): the built-in table of places held against art/stage/room.json; the backup that cannot be made
#     (session.xml is then left alone, also at quit); saved players from before places, seated once and by the order.
#  3. Player settings' Stands at (its rows, choosing one, the "Every guitar and bass place is taken..." line) and the Add player
#     sheet's place line, read through `do stagetab ...`.
#  4. The real band's own session, as Tests/lr.py copies it (fresh_band; the real folder is only read): migrated with everyone at a
#     place of their kind, nobody twice, the backup made. What it gives is printed for the owner to see.
#
#  5. The live room's eight places by table (StagePlaces' eightPlaces, not in use yet: the app still seats by the room above):
#     the table held against art/stage/study.json, who each place takes, the orders, the band of eight, swaps, refusals, and a
#     band from before places seated by the orders.
#
# Silent test copy, its own data folder (Tests/lr.py); never the real app, never port 8750.
#   python3 Tests/stage_places.py              (everything)
#   python3 Tests/stage_places.py tables       (parts 1 and 5 only: no window, no band)
import json, os, shutil, subprocess, sys, time
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

HERE = os.path.dirname(os.path.abspath(__file__))
OLD = HERE + '/fixtures/stage_old_session.xml'
DRIVE = lr.WORK + '/drive-places'
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)

# ---------------------------------------------------------------------------------------------------------------------------
# 1. the rules by table
def P(key, kind, bass=False, station='', wish='', old=False, x=0.5):
    return dict(key=key, kind=kind, bass=bass, station=station, wish=wish, old=old, x=x)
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
four = [D('drums'), G('guitar'), B('bass'), V('singer')]
seated_four = {'drums': 'd1', 'guitar': 's3', 'bass': 's4', 'singer': 'v1'}

# (name, players, steps, expected: per step (result, {key: station}) with only the keys that matter)
CASES = [
    ('a four-piece takes the first places by the order', four, [SEAT], [('seated', seated_four)]),
    ('a bass takes Front right first, even added before the guitarist', [B('bass'), G('guitar')], [SEAT], [('seated', {'bass': 's4', 'guitar': 's3'})]),
    ('a second bass goes beside the drums', [B('b1'), B('b2'), B('b3')], [SEAT], [('seated', {'b1': 's4', 'b2': 's6', 'b3': 's2'})]),
    ('six guitarists fill every guitar and bass place in order', guitars(6), [SEAT],
     [('seated', {'g1': 's3', 'g2': 's4', 'g3': 's1', 'g4': 's2', 'g5': 's5', 'g6': 's6'})]),
    ('the seventh guitarist is not in the room (added, never refused)', guitars(7), [SEAT], [('seated', {'g7': '', 'g6': 's6'})]),
    ('the third drummer is not in the room', [D('d1'), D('d2'), D('d3')], [SEAT], [('seated', {'d1': 'd1', 'd2': 'd2', 'd3': ''})]),
    ('the third keyboard player is not in the room', [K('k1'), K('k2'), K('k3')], [SEAT], [('seated', {'k1': 'k1', 'k2': 'k2', 'k3': ''})]),
    ('four singers take the singer places, the fifth Front middle', [V('v%d' % i) for i in range(1, 6)], [SEAT],
     [('seated', {'v1': 'v1', 'v2': 'v2', 'v3': 'v3', 'v4': 'v4', 'v5': 's5'})]),
    ('a singer falls back through keys and drums when guitar places are full', guitars(6) + [V('v%d' % i) for i in range(1, 10)], [SEAT],
     [('seated', {'v5': 'k2', 'v6': 'k1', 'v7': 'd2', 'v8': 'd1', 'v9': ''})]),
    ('a singer falls back to the free guitar places in its own order', [V('v%d' % i) for i in range(1, 9)], [SEAT],
     [('seated', {'v5': 's5', 'v6': 's1', 'v7': 's2', 'v8': 's6'})]),
    ('a place that comes free seats the player who was not in the room', guitars(7), [SEAT, REMOVE('g2')],
     [('seated', {'g7': ''}), ('seated', {'g7': 's4', 'g1': 's3', 'g3': 's1'})]),
    ('the earliest added who is not in the room is seated first', guitars(8), [SEAT, REMOVE('g1')],
     [('seated', {'g7': '', 'g8': ''}), ('seated', {'g7': 's3', 'g8': ''})]),
    ('nobody moves when someone leaves', four, [SEAT, REMOVE('guitar')], [('seated', seated_four), ('seated', {'drums': 'd1', 'bass': 's4', 'singer': 'v1'})]),
    ('a newcomer never takes a place someone holds', four, [SEAT, ADD(G('new'))], [('seated', seated_four), ('seated', dict(seated_four, new='s1'))]),
    ('two claims on one place: the earlier keeps it', [G('a', station='s3'), G('b', station='s3')], [SEAT], [('seated', {'a': 's3', 'b': 's4'})]),
    ('an unknown place is dropped and the order used', [G('a', station='zz')], [SEAT], [('seated', {'a': 's3'})]),
    ('a place of the wrong kind is dropped (a change of kind)', [G('a', station='v1'), D('b', station='s3')], [SEAT], [('seated', {'a': 's3', 'b': 'd1'})]),
    ('a singer keeps a guitar place (every place has a mic)', [V('a', station='s5')], [SEAT], [('seated', {'a': 's5'})]),
    ('a singer who takes a guitar keeps a guitar place', [G('a', station='s5')], [SEAT], [('seated', {'a': 's5'})]),
    ('a wish that is free is taken', [G('a', wish='s6')], [SEAT], [('seated', {'a': 's6'})]),
    ('a wish that is taken gives the order', [G('a', station='s6'), G('b', wish='s6')], [SEAT], [('seated', {'a': 's6', 'b': 's3'})]),
    ('a wish of the wrong kind gives the order', [K('a', wish='s6')], [SEAT], [('seated', {'a': 'k1'})]),
    # Stands at (P6)
    ('a move to a taken place of the kind swaps', four, [SEAT, MOVE('guitar', 's4')], [('seated', seated_four), ('ok', {'guitar': 's4', 'bass': 's3'})]),
    ('a move to a free place moves', four, [SEAT, MOVE('guitar', 's6')], [('seated', seated_four), ('ok', {'guitar': 's6', 'bass': 's4'})]),
    ('a move to the place one stands at does nothing', four, [SEAT, MOVE('guitar', 's3')], [('seated', seated_four), ('same', seated_four)]),
    ('a move to another kind of place is refused', four, [SEAT, MOVE('guitar', 'd1')], [('seated', seated_four), ('wrongKind', seated_four)]),
    ('a drummer cannot go to a guitar place', four, [SEAT, MOVE('drums', 's6')], [('seated', seated_four), ('wrongKind', seated_four)]),
    ('a singer cannot swap with a guitarist (no guitarist at a singer place)', four, [SEAT, MOVE('singer', 's3')],
     [('seated', seated_four), ('otherCannotSwap', seated_four)]),
    ('a singer can take a free guitar place', four, [SEAT, MOVE('singer', 's1')], [('seated', seated_four), ('ok', dict(seated_four, singer='s1'))]),
    ('a guitarist can swap with a singer at a guitar place', [G('g'), V('s', station='s5')], [SEAT, MOVE('g', 's5')],
     [('seated', {'g': 's3', 's': 's5'}), ('ok', {'g': 's5', 's': 's3'})]),
    ('an unknown place is refused', four, [SEAT, MOVE('guitar', 'x9')], [('seated', seated_four), ('unknownPlace', seated_four)]),
    ('a drummer moves to the second kit', four, [SEAT, MOVE('drums', 'd2')], [('seated', seated_four), ('ok', dict(seated_four, drums='d2'))]),
    ('a singer not in the room cannot take a taken guitar place (the menu offers only free ones)', guitars(6) + [V('v%d' % i) for i in range(1, 11)], [SEAT, MOVE('v10', 's3')],
     [('seated', {'v10': '', 'g1': 's3'}), ('otherCannotSwap', {'v10': '', 'g1': 's3'})]),
    ('a singer not in the room cannot take a taken drum place', guitars(6) + [V('v%d' % i) for i in range(1, 11)], [SEAT, MOVE('v10', 'd1')],
     [('seated', {'v10': '', 'v8': 'd1'}), ('otherCannotSwap', {'v10': '', 'v8': 'd1'})]),
    ('a singer not in the room may swap onto a singer place', guitars(6) + [V('v%d' % i) for i in range(1, 11)], [SEAT, MOVE('v10', 'v1')],
     [('seated', {'v10': ''}), ('ok', {'v10': 'v1', 'v1': ''})]),
    ('a singer at a singer place cannot swap with a singer at a guitar place', [V('a'), V('b', station='s5')], [SEAT, MOVE('a', 's5')],
     [('seated', {'a': 'v1', 'b': 's5'}), ('otherCannotSwap', {'a': 'v1', 'b': 's5'})]),
    ('a player not in the room takes a taken place: the other is then not in the room', guitars(7), [SEAT, MOVE('g7', 's3')],
     [('seated', {'g7': ''}), ('ok', {'g7': 's3', 'g1': ''})]),
    # migration of old sessions: by the side of the room they stood on (x below 0.40 left, above 0.60 right), else the middle
    ('old: a four-piece keeps its sides', [D('d', old=True, x=0.5), G('g', old=True, x=0.2), B('b', old=True, x=0.82), V('v', old=True, x=0.52)], [SEAT],
     [('seated', {'d': 'd1', 'g': 's3', 'b': 's4', 'v': 'v1'})]),
    ('old: a guitarist on the right takes Front right', [G('g', old=True, x=0.7)], [SEAT], [('seated', {'g': 's4'})]),
    ('old: a bassist on the left takes the Left wall', [B('b', old=True, x=0.18)], [SEAT], [('seated', {'b': 's1'})]),
    ('old: a guitarist in the middle takes Front middle', [G('g', old=True, x=0.5)], [SEAT], [('seated', {'g': 's5'})]),
    ('old: keys on the left and right', [K('l', old=True, x=0.3), K('r', old=True, x=0.72)], [SEAT], [('seated', {'l': 'k2', 'r': 'k1'})]),
    ('old: singers left, middle, right (the booth is never taken by side)', [V('l', old=True, x=0.3), V('m', old=True, x=0.5), V('r', old=True, x=0.8)], [SEAT],
     [('seated', {'l': 'v3', 'm': 'v1', 'r': 'v2'})]),
    ('old: a drummer on the right takes the riser', [D('d', old=True, x=0.8)], [SEAT], [('seated', {'d': 'd1'})]),
    # (drummers are not seated by side: a band's only drummer goes on the riser wherever they stood; architect's review)
    ('old: a drummer on the left takes the riser too (never the second kit beside an empty riser)', [D('d', old=True, x=0.2)], [SEAT], [('seated', {'d': 'd1'})]),
    ('old: two drummers take the riser and the second kit in the band\'s order', [D('a', old=True, x=0.3), D('b', old=True, x=0.5)], [SEAT],
     [('seated', {'a': 'd1', 'b': 'd2'})]),
    ('old: a third guitarist on the left goes to the middle', [G('a', old=True, x=0.1), G('b', old=True, x=0.2), G('c', old=True, x=0.15)], [SEAT],
     [('seated', {'a': 's3', 'b': 's1', 'c': 's5'})]),
    ('old: with the middle full too, the order', [G('a', old=True, x=0.1), G('b', old=True, x=0.2), G('c', old=True, x=0.15), G('d', old=True, x=0.12)], [SEAT],
     [('seated', {'a': 's3', 'b': 's1', 'c': 's5', 'd': 's4'})]),
    ('old: seven guitarists, left to right; earlier players first, the seventh not in the room', [G('g%d' % i, old=True, x=0.1 * i) for i in range(1, 8)], [SEAT],
     [('seated', {'g1': 's3', 'g2': 's1', 'g3': 's5', 'g4': 's4', 'g5': 's2', 'g6': 's6', 'g7': ''})]),
    ('old: a place already saved is kept, the old player fits around it', [G('new', station='s3'), G('old', old=True, x=0.2)], [SEAT],
     [('seated', {'new': 's3', 'old': 's1'})]),
    ('old: a position out of range is a side, never a failure', [G('a', old=True, x=-5.0), G('b', old=True, x=9.0)], [SEAT], [('seated', {'a': 's3', 'b': 's4'})]),
]

def plan_against_room(plan):
    """The table of places is copied by hand into Source/StagePlaces.cpp until stage.json exists: it must still be what
    art/stage/room.json says (ids, names, kinds, orders of preference), and each place's side must follow from where its
    spots stand (their mean x, the spare second stand left out: below -0.6 m left, above 0.6 m right, else the middle; the booth is apart)."""
    room = json.load(open(os.path.dirname(HERE) + '/art/stage/room.json'))
    check('the answer carries the built-in table of places', isinstance(plan, dict) and 'stations' in plan)
    if not isinstance(plan, dict): return
    check('the built-in table is for the room in art/stage/room.json', room['id'] == 'woodroom-a', room['id'])
    built = [(p['id'], p['name'], p['kind']) for p in plan['stations']]
    drawn = [(p['id'], p['name'], p['kind']) for p in room['stations']]
    check('the built-in places are room.json\'s: ids, names and kinds', built == drawn, (built, drawn))
    check('the built-in orders of preference are room.json\'s', plan['prefer'] == room['prefer'], (plan['prefer'], room['prefer']))
    def side(place):
        if place['id'] == 'v4': return 2
        # (the second guitar stand is a spare, set beside the first on the side away from the amp: it does not say
        # where the player stands, and at Front middle it would pull the place to the left; stage-artist, 25e3499)
        xs = [spot['pos'][0] for spot in place['spots'] if not spot['id'].endswith('.standB')]
        x = sum(xs) / len(xs)
        return -1 if x < -0.6 else 1 if x > 0.6 else 0
    sides = {p['id']: p['side'] for p in plan['stations']}
    check('each place\'s side follows from where its spots stand in room.json', sides == {p['id']: side(p) for p in room['stations']},
          (sides, {p['id']: side(p) for p in room['stations']}))
    ids = [p['id'] for p in room['stations']]
    check('a singer\'s fallback order names every place that is not a singer place, once',
          sorted(plan['singerFallback']) == sorted(i for i in ids if not i.startswith('v')), plan['singerFallback'])

def table_tests():
    print('-- the rules by table (--test-places)')
    cases = [dict(name=n, players=p, steps=s) for n, p, s, _ in CASES]
    src, out = lr.WORK + '/places-in.json', lr.WORK + '/places-out.json'
    json.dump(dict(cases=cases), open(src, 'w'))
    if os.path.exists(out): os.remove(out)
    said = run_tables(src, out)
    check('the table runner ran', 'PLACES done' in said and os.path.exists(out), said[-300:])
    if not os.path.exists(out): return
    answers = json.load(open(out))
    check('the room is woodroom-a', answers['room'] == 'woodroom-a', answers['room'])
    plan_against_room(answers.get('plan'))
    against(CASES, answers)

def against(cases, answers):
    for (name, players, steps, expected), answer in zip(cases, answers['cases']):
        got = answer['steps']
        ok = len(got) == len(expected)
        for (result, want), step in zip(expected, got):
            ok = ok and step['result'] == result and all(step['stations'].get(k) == v for k, v in want.items())
            # nobody twice, and everyone at a place of their kind (or a singer anywhere)
            held = [v for v in step['stations'].values() if v]
            ok = ok and len(held) == len(set(held))
        check(name, ok, json.dumps(got))

# ---------------------------------------------------------------------------------------------------------------------------
# 5. the eight places by table
FLOOR = ['l2', 'l1', 'l3', 'r3', 'r1', 'r4', 'r2']
eight = [G('Yash'), B('John'), V('Ana'), D('Mason'), V('Ben'), K('Priya'), G('Lee'), G('Zoe')]
seated_eight = {'Yash': 'l2', 'John': 'l1', 'Ana': 'l3', 'Mason': 'd1', 'Ben': 'r3', 'Priya': 'r1', 'Lee': 'r2', 'Zoe': 'r4'}
EIGHT = [
    ('the band of eight lands as in the approved picture', eight, [SEAT], [('seated', seated_eight)]),
    ('the band\'s own three: Front left, Back left, the riser', [G('Yash'), B('John'), D('Mason')], [SEAT], [('seated', {'Yash': 'l2', 'John': 'l1', 'Mason': 'd1'})]),
    ('...and the same from before places, whatever side they stood on', [G('Yash', old=True, x=0.35), B('John', old=True, x=0.81), D('Mason', old=True, x=0.5)], [SEAT],
     [('seated', {'Yash': 'l2', 'John': 'l1', 'Mason': 'd1'})]),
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
]

def eight_tests():
    print('-- the eight places by table (--test-places, room "eight")')
    src, out = lr.WORK + '/places8-in.json', lr.WORK + '/places8-out.json'
    json.dump(dict(room='eight', cases=[dict(name=n, players=p, steps=s) for n, p, s, _ in EIGHT]), open(src, 'w'))
    if os.path.exists(out): os.remove(out)
    said = run_tables(src, out)
    check('the table runner ran for the eight places', 'PLACES done' in said and os.path.exists(out), said[-300:])
    if not os.path.exists(out): return
    answers = json.load(open(out)); plan = answers['plan']
    study = json.load(open(os.path.dirname(HERE) + '/art/stage/study.json'))
    check('it is another room than the one in use', answers['room'] == 'woodroom-b', answers['room'])
    check('the places are study.json\'s: ids, the art\'s own ids and names', {(p['id'], p['art'], p['name']) for p in plan['stations']} == {(p['place'], p['id'], p['name']) for p in study['stations']},
          ([(p['id'], p['name']) for p in plan['stations']], [(p['place'], p['name']) for p in study['stations']]))
    takes = {p['place']: ['drum'] if p['takes'] == 'drummer' else ['stringed', 'keys', 'vocal'] for p in study['stations']}
    check('the riser takes a drummer only, every floor place anyone else', {p['id']: p['takes'] for p in plan['stations']} == takes, plan['stations'])
    orders = plan['prefer']
    check('every order but the drummer\'s names every floor place once', all(sorted(orders[k]) == sorted(FLOOR) for k in ('keys', 'guitar', 'bass', 'vocals')) and orders['drums'] == ['d1'], orders)
    sides = {p['place']: sum(q['pos'][0] for q in p['spots']) / len(p['spots']) for p in study['stations']}
    check('each place\'s side follows from where its spots stand', {p['id']: p['side'] for p in plan['stations']} == {k: -1 if x < -0.6 else 1 if x > 0.6 else 0 for k, x in sides.items()}, sides)
    against(EIGHT, answers)

def run_tables(src, out):
    runner = os.environ.get('LIVEROOM_SCENE_RUNNER')      # (a small program with the same arguments instead of the app; Tests/stage_scene.py)
    if runner: return subprocess.run([runner, '--test-places', src, out], capture_output=True, text=True).stdout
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
        want = {'Mason': 'd1', 'Yash': 's3', 'John': 's4', 'Ana': 'k1', 'Lee': 'v1', 'Sam': 's2'}
        check('an old session is seated by the side each player stood on', stations(d) == want, stations(d))
        check('the room is woodroom-a', d['room'] == 'woodroom-a')
        people = state_people()
        check('/state has station and notInRoom for each player', all('station' in p and 'notInRoom' in p for p in people.values())
              and people['Yash']['station'] == 's3' and people['Yash']['notInRoom'] is False, {n: (p.get('station'), p.get('notInRoom')) for n, p in people.items()})
        check('/state keeps the instruments as they were (no station on a microphone row)', all('station' not in r for p in people.values() for r in p['rig']))

        # the backup and the new file
        backup = lr.DATA + '/session.xml.before-stations'
        for _ in range(40):
            if os.path.exists(backup) and 'stageRoom' in open(lr.DATA + '/session.xml').read(): break
            time.sleep(0.5)
        check('the old session.xml is kept as session.xml.before-stations, byte for byte', os.path.exists(backup) and open(backup, 'rb').read() == original)
        check('...and nothing is left under the name the copy is first written under', not os.path.exists(backup + '.part'))
        root, ms = session_members()
        check('session.xml is written with stageRoom="woodroom-a"', root.get('stageRoom') == 'woodroom-a', root.get('stageRoom'))
        check('each player is written with their station', {n: m.get('station') for n, m in ms.items() if m.get('owner') == '0'} == want,
              {n: m.get('station') for n, m in ms.items()})
        check('an instrument has no station attribute', ms['Yash mic'].get('station') is None)
        old_root = ET.fromstring(original.decode('utf-8').split('?>', 1)[1])
        old_ms = {m.get('name'): m for m in old_root.findall('Member')}
        carried = {n: [(a, old_ms[n].get(a), ms[n].get(a)) for a in ('x', 'y', 'ampX', 'ampSide') if abs(float(ms[n].get(a)) - float(old_ms[n].get(a))) > 1e-6] for n in old_ms}
        carried = {n: v for n, v in carried.items() if v}
        # (a player's own x and y: an instrument's is laid out beside its player by the old room's drawing, as in the old build)
        check('each player\'s old x and y are carried unchanged', not any(a in ('x', 'y') for n, v in carried.items() if old_ms[n].get('owner') == '0' for a, _, _ in v), carried)
        carried = {n: [c for c in v if c[0] in ('ampX', 'ampSide')] for n, v in carried.items()}
        # (ampX and ampSide are the old room's own: updateBackline, unchanged, clears them on a guitar with no amp plugin, as the old build does)
        check('ampX and ampSide change only as the old build would (no amp plugin here: cleared)', all(a in ('ampX', 'ampSide') and new in ('-1.0', '-1', '0') for v in carried.values() for a, _, new in v), carried)
        backup_time = os.path.getmtime(backup)

        # overflow: guitarists added from a phone are never refused
        for i in range(5):
            lr.cmd(a='addMember', type='Guitar', wait=0.3)
        d = places()
        guitarists = [p for p in d['players'] if p['kind'] == 'stringed']
        check('Add is never refused: 8 guitar and bass players in the band', len(guitarists) == 8, len(guitarists))
        out = [p for p in d['players'] if p['notInRoom']]
        check('two are not in the room (six guitar and bass places)', len(out) == 2 and all(p['station'] == '' for p in out), [p['name'] for p in out])
        held = [p['station'] for p in d['players'] if p['station']]
        check('nobody stands at a place twice', len(held) == len(set(held)))
        check('/state says notInRoom for them', all(state_people()[p['name']]['notInRoom'] is True for p in out))
        first_out, second_out = out[0], out[1]

        # a place comes free: the earliest who is not in the room takes it, and the engine says so
        lr.cmd(a='removeMember', owner=by_name(d)['Sam']['id'], wait=0.5)
        d = places()
        check('when Sam leaves, the first player not in the room takes Right wall', by_name(d)[first_out['name']]['station'] == 's2', stations(d))
        check('...the second stays not in the room', by_name(d)[second_out['name']]['notInRoom'])
        check('...and the engine says "%s now stands at Right wall."' % first_out['name'], d['notice'] == first_out['name'] + ' now stands at Right wall.', d['notice'])
        check('...nobody else moved', all(stations(d)[n] == want[n] for n in ('Mason', 'Yash', 'John', 'Ana', 'Lee')))

        # Stands at: swap, refusal, undo
        yash, john, lee, mason = (by_name(d)[n]['id'] for n in ('Yash', 'John', 'Lee', 'Mason'))
        run('do engine station %d s4' % yash)
        d = places()
        check('Stands at: Yash to Front right swaps with John', d['lastMove'] == 'ok' and stations(d)['Yash'] == 's4' and stations(d)['John'] == 's3', stations(d))
        check('...undo is offered as "Undo move Yash"', d['canUndo'] and d['undoName'] == 'Undo move Yash', d['undoName'])
        check('.../state follows', state_people()['Yash']['station'] == 's4')
        run('do engine undomove')
        d = places()
        check('undo puts both back', d['lastMove'] == 'undone' and stations(d)['Yash'] == 's3' and stations(d)['John'] == 's4', stations(d))
        check('...and nothing more to undo', not d['canUndo'])
        run('do engine station %d d1' % yash)
        d = places()
        check('Yash to the Drum riser is refused (wrong kind), nothing moves', d['lastMove'] == 'wrongKind' and stations(d)['Yash'] == 's3' and stations(d)['Mason'] == 'd1')
        run('do engine station %d s3' % lee)
        d = places()
        check('Lee (a singer) to Front left is refused: Yash could not stand at a singer place', d['lastMove'] == 'otherCannotSwap' and stations(d)['Lee'] == 'v1')
        run('do engine station %d k2' % lee)
        d = places()
        check('Lee (a singer) may take the free Left keys (it has a mic)', d['lastMove'] == 'ok' and stations(d)['Lee'] == 'k2', stations(d))
        run('do engine undomove')
        check('...undone', stations(places())['Lee'] == 'v1')

        # a player not in the room takes a taken place; the other is then not in the room
        second = by_name(places())[second_out['name']]['id']
        run('do engine station %d s3' % second)
        d = places()
        check('a player not in the room takes Front left: Yash is then not in the room', stations(d)[second_out['name']] == 's3' and by_name(d)['Yash']['notInRoom'], stations(d))
        run('do engine undomove')
        d = places()
        check('...undone: Yash back at Front left, the other not in the room again', stations(d)['Yash'] == 's3' and by_name(d)[second_out['name']]['notInRoom'], stations(d))

        # moving does not change anything a phone sees but the station
        before = lr.get('/state')
        run('do engine station %d s4' % yash)
        after = lr.get('/state')
        strip = lambda st: [{k: v for k, v in p.items() if k not in ('station', 'notInRoom')} for p in st['members']]
        no_levels = lambda people: [{**p, 'rig': [{k: v for k, v in r.items() if k != 'level'} for r in p['rig']], 'mix': {k: v for k, v in p['mix'].items() if k != 'level'}} for p in people]
        check('a move changes nothing on /state except station and notInRoom', no_levels(strip(before)) == no_levels(strip(after)))

        # Cmd Z on the Stage undoes it
        run('do stagetab windowkey command + Z')
        check('Cmd Z on the Stage undoes the move', stations(places())['Yash'] == 's3')

        # a change of kind: a singer who takes a guitar moves to a guitar place (free: none, since all six are taken; free one first)
        lr.cmd(a='removeMember', owner=by_name(places())[second_out['name']]['id'], wait=0.4)
        lr.cmd(a='removeMember', owner=by_name(places())[first_out['name']]['id'], wait=0.4)   # (Right wall free again)
        lr.cmd(a='attach', owner=lee, type='Guitar', wait=0.5)
        d = places()
        check('Lee takes a guitar: now a guitar and bass player, at the free Right wall', by_name(d)['Lee']['kind'] == 'stringed' and stations(d)['Lee'] == 's2', stations(d))
        check('...the engine says "Lee now stands at Right wall."', d['notice'] == 'Lee now stands at Right wall.', d['notice'])
        lr.cmd(a='detach', id=[r['id'] for r in state_people()['Lee']['rig'] if r['type'] == 'Guitar'][0], wait=0.4)
        d = places()
        check('Lee gives the guitar back: a singer may stay at the guitar place', by_name(d)['Lee']['kind'] == 'vocal' and stations(d)['Lee'] == 's2', stations(d))

        # scenes: a recall does not move players
        run('do engine station %d v1' % lee)   # (back to a singer place)
        lr.cmd(a='scene', n=-1, wait=0.4)      # the band as it is now, as scene 2 (scene 1 is the fixture's old one)
        run('do engine station %d s4' % yash)  # Yash and John swap after the scene was saved
        d0 = stations(places())
        lr.cmd(a='scene', n=1, wait=1.0)
        d = places()
        check('recalling a scene saved before a swap does not move anyone', stations(d) == d0, (stations(d), d0))
        lr.cmd(a='scene', n=0, wait=1.0)        # the fixture's old scene: Mason, Yash, and Kim (a bass, new to the room)
        d = places()
        check('an old scene: Mason and Yash keep their places (its old x is ignored)', stations(d).get('Mason') == 'd1' and stations(d).get('Yash') == 's4', stations(d))
        check('...Kim, whom it brings in, is seated by the order (John has gone: Front right taken by Yash, so Beside the drums)',
              stations(d).get('Kim') == 's6', stations(d))
        check('...the others the scene does not hold have gone', set(stations(d)) == {'Mason', 'Yash', 'Kim'}, stations(d))
        lr.cmd(a='scene', n=1, wait=1.5)        # back to the saved band: those it brings back take the scene's place if free
        d = places()
        check('recalling the full scene: Yash keeps Front right; John, whose scene place that was, is seated by the order (Right wall)',
              stations(d).get('Yash') == 's4' and stations(d).get('John') == 's2', stations(d))
        check('...the others it brings back take their scene places, which are free', stations(d).get('Ana') == 'k1' and stations(d).get('Lee') == 'v1', stations(d))
        check('...Kim, not in that scene, has gone', 'Kim' not in stations(d), stations(d))

        # saved players: their place is a wish
        ana = by_name(d)['Ana']['id']
        lr.cmd(a='saveMember', owner=ana, wait=0.3)
        lib = ET.parse(lr.DATA + '/members.xml').getroot()
        saved_ana = [s for s in lib.findall('SavedMember') if s.get('name') == 'Ana'][0]
        check('members.xml keeps a saved player\'s station', saved_ana.find('Member').get('station') == 'k1')
        lr.cmd(a='removeMember', owner=ana, wait=0.3)
        lr.cmd(a='addMember', type='Keys', wait=0.3)   # someone else takes Right keys meanwhile
        lr.cmd(a='addSaved', uid=saved_ana.get('uid'), wait=0.5)
        d = places()
        check('Ana comes back while Right keys is taken: Left keys by the order', stations(d).get('Ana') == 'k2', stations(d))

        # a restart keeps every place; the backup is not written again
        d0 = stations(places())
        before = os.path.getmtime(lr.DATA + '/session.xml')
        lr.cmd(a='renameMember', owner=mason, name='Mason', wait=0.1); lr.cmd(a='volume', id=mason, db=-3.0, wait=0.1)
        wait_saved(before)
        root = ET.parse(lr.DATA + '/session.xml').getroot()
        scene = [sc for sc in root.findall('Scene') if sc.get('name') != 'Old three']
        check('a scene saved now carries station on its players', bool(scene) and all(m.get('station') is not None for m in scene[0].find('Band').findall('Member') if m.get('owner') == '0'))
        lr.stop(); time.sleep(1.0)
        start_copy()
        d = places()
        check('after a restart everyone stands where they stood', stations(d) == d0, (stations(d), d0))
        check('the backup was made once and never written again', os.path.getmtime(backup) == backup_time and open(backup, 'rb').read() == original)
        lr.stop(); time.sleep(1.0)

        # a session saved for another room: everyone seated again (by side), no second backup
        text = open(lr.DATA + '/session.xml', encoding='utf-8').read().replace('stageRoom="woodroom-a"', 'stageRoom="another-room"', 1)
        open(lr.DATA + '/session.xml', 'w', encoding='utf-8').write(text)
        start_copy()
        d = places()
        check('a session for another room is seated again, nobody twice, everyone placed', all(p['station'] for p in d['players'])
              and len({p['station'] for p in d['players']}) == len(d['players']), stations(d))
        check('...and the backup is still the first one', open(backup, 'rb').read() == original)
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
        check('the band is seated all the same', stations(d).get('Yash') == 's3', stations(d))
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
        check('...session.xml is then written with its places', 'stageRoom="woodroom-a"' in open(lr.DATA + '/session.xml').read())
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
    """A saved player is seated once, when all of them is here. Putting their plugin back reaches Engine::touch() while
    only part of them has been added: seated then, a player saved before places would be seated by the side they stood on
    instead of taking the order, and a singer whose guitar has not arrived yet would get a singer place and then be moved."""
    print('-- saved players from before places (members.xml), each with a plugin to put back')
    lr.fixture_band(OLD)
    shutil.copy(HERE + '/fixtures/stage_old_members.xml', lr.DATA + '/members.xml')
    start_copy()
    try:
        d0 = stations(places())   # Mason d1, Yash s3, John s4, Ana k1, Lee v1, Sam s2
        lr.cmd(a='addSaved', uid='fixture-rae', wait=1.0)
        d = places()
        check('Rae (saved before places, stood on the right) takes the order: Left wall, not a place by side', stations(d).get('Rae') == 's1', stations(d))
        check('...nobody else moved', all(stations(d)[n] == v for n, v in d0.items()), stations(d))
        lr.cmd(a='removeMember', owner=by_name(d)['Rae']['id'], wait=0.5)
        lr.cmd(a='addSaved', uid='fixture-kit', wait=1.0)
        d = places()
        check('Kit (a singer with a guitar) comes back as a guitar and bass player at Left wall', by_name(d).get('Kit', {}).get('kind') == 'stringed' and stations(d).get('Kit') == 's1', stations(d))
        check('...seated once: the engine does not say Kit "now stands at" anywhere', 'Kit now stands at' not in d['notice'], d['notice'])
        check('...nobody else moved', all(stations(d)[n] == v for n, v in d0.items()), stations(d))
    finally:
        lr.stop(); time.sleep(1.0)

def stage_tests():
    print('-- Player settings > Stands at, and the Add player sheet\'s line')
    lr.fixture_band(OLD)
    start_copy()
    try:
        d = places()
        yash, lee = by_name(d)['Yash']['id'], by_name(d)['Lee']['id']
        run('do stagetab select %d' % yash)
        s = stage_dump()
        ins = s.get('inspector', {})
        check('Player settings shows Stands at: Front left', ins.get('standsAt') == 'Front left', ins.get('standsAt'))
        check('...with its help line', ins.get('standsAtHelp', '').startswith('Where Yash stands in the room. Only the picture: nothing about the sound changes.'), ins.get('standsAtHelp'))
        check('...no note while Yash is in the room', ins.get('note') == '')
        check('...Stands at sits under the name and above the instrument list', ins['standsAtRect']['y'] < ins['rowsTop']['y'], (ins.get('standsAtRect'), ins.get('rowsTop')))
        run('do stagetab standsat %d' % yash)
        rows = [r.split('|') for r in stage_dump()['places']]
        texts = [(r[0], r[1], r[2], r[3]) for r in rows if r[4] == '0' and r[5] == '0']
        check('the menu is titled "Guitar and bass places"', rows[0][0] == 'Guitar and bass places' and rows[0][4] == '1', rows[0])
        check('...one row per guitar and bass place in the order, Front left ticked',
              [t[0] for t in texts] == ['Front left', 'Front right', 'Left wall', 'Right wall', 'Front middle', 'Beside the drums'] and texts[0][3] == '1', texts)
        check('...taken places read "John · swap", free ones "free"', texts[1][1] == 'John · swap' and texts[4][1] == 'free' and texts[3][1] == 'Sam · swap', texts)
        run('do stagetab standsat %d' % lee)
        rows = [r.split('|') for r in stage_dump()['places']]
        check('a singer\'s menu: Singer places, then "Free places with a mic" listing only free ones',
              rows[0][0] == 'Singer places' and any(r[0] == 'Free places with a mic' and r[4] == '1' for r in rows)
              and not any(r[0] in ('Front left', 'Front right', 'Drum riser', 'Right keys') for r in rows), [r[0] for r in rows])
        check('...the free places are offered as "free"', all(r[1] == 'free' for r in rows if r[0] in ('Front middle', 'Left wall', 'Left keys', 'Second kit')))
        run('do stagetab standsat %d s4' % yash)
        s = stage_dump()
        check('choosing Front right moves Yash (a swap with John)', stations(places())['Yash'] == 's4' and s['inspector']['standsAt'] == 'Front right')
        check('...and says so, with the undo key', s['said'].startswith('Yash now stands at Front right.') and 'Cmd Z: undo' in s['said'], s['said'])
        f = DRIVE + '/window.json'
        run('do stagetab windowdump ' + f)
        undo = json.load(open(f))['undo']
        check('on the Stage, Edit > Undo reads "Undo move Yash", with help about moves, not the song',
              undo['name'] == 'Undo move Yash' and undo['active'] and 'song' not in undo['help'].lower() and 'place' in undo['help'], undo)
        run('do stagetab windowkey command + Z')
        check('Cmd Z puts Yash back at Front left', stations(places())['Yash'] == 's3')
        run('do stagetab windowdump ' + f)
        undo = json.load(open(f))['undo']
        check('...then Undo cannot be chosen on the Stage, and its help still names moves', not undo['active'] and 'song' not in undo['help'].lower(), undo)

        # a guitarist who is not in the room: the note, and the menu's last rows
        for i in range(5): lr.cmd(a='addMember', type='Guitar', wait=0.2)
        d = places()
        ben = [p for p in d['players'] if p['notInRoom']][0]
        lr.cmd(a='renameMember', owner=ben['id'], name='Ben', wait=0.3)
        run('do stagetab select %d' % ben['id'])
        ins = stage_dump()['inspector']
        check('Stands at reads "Not in the room"', ins['standsAt'] == 'Not in the room', ins['standsAt'])
        check('...with "Every guitar and bass place is taken. Ben still plays, hears and records as normal." under it',
              ins['note'] == 'Every guitar and bass place is taken. Ben still plays, hears and records as normal.', ins['note'])
        check('...the note sits between Stands at and the instruments', ins['noteRect'] and ins['standsAtRect']['y'] < ins['noteRect']['y'] < ins['rowsTop']['y'], (ins.get('noteRect'), ins.get('rowsTop')))
        run('do stagetab standsat %d' % ben['id'])
        rows = [r.split('|') for r in stage_dump()['places']]
        last = rows[-1]
        check('his menu ends with "Not in the room", ticked, not a choice', last[0] == 'Not in the room' and last[2] == '0' and last[3] == '1', last)
        swap = [r for r in rows if r[0] == 'Front left'][0]
        check('...a swap row names who would leave the room: "Yash will then be not in the room. Yash still plays and records as normal."',
              swap[6] == 'Yash will then be not in the room. Yash still plays and records as normal.' and swap[1] == 'Yash · swap', swap)
        check('...with nothing highlighted: "Nothing about the sound changes."', last[6] == 'Nothing about the sound changes.')

        # the Add player sheet's line (P5)
        run('do stagetab select none', 'do stagetab sheet on', 'do stagetab sheet tile 1')
        sh = stage_dump()['sheetState']
        check('Add player, a seventh guitarist: "Not in the room: every guitar and bass place is taken. Guitar 8 still plays, hears and records as normal."',
              sh['placeLine'].startswith('Not in the room: every guitar and bass place is taken.') and sh['placeLine'].endswith('still plays, hears and records as normal.'), sh['placeLine'])
        check('...the line sits in the right column, above the footer', sh['placeLineRect']['y'] + sh['placeLineRect']['h'] <= sh['cardRect']['y'] + sh['cardRect']['h'] - 52, (sh['placeLineRect'], sh['cardRect']))
        run('do stagetab sheet tile 4', 'do stagetab sheet name Ana')
        check('a keyboard player: "Stands at: Left keys"', stage_dump()['sheetState']['placeLine'] == 'Stands at: Left keys', stage_dump()['sheetState']['placeLine'])
        run('do stagetab sheet wish s6')
        check('opened from Beside the drums: "Beside the drums is for a guitarist or bassist, so Ana stands at Left keys."',
              stage_dump()['sheetState']['placeLine'] == 'Beside the drums is for a guitarist or bassist, so Ana stands at Left keys.', stage_dump()['sheetState']['placeLine'])
        run('do stagetab sheet tile 5', 'do stagetab sheet name Zoe', 'do stagetab sheet wish v4')
        check('a singer opened from the free Vocal booth: "Stands at: Vocal booth (the place you clicked)"',
              stage_dump()['sheetState']['placeLine'] == 'Stands at: Vocal booth (the place you clicked)', stage_dump()['sheetState']['placeLine'])
        run('do stagetab sheet add')
        time.sleep(0.5)
        check('...and Add puts Zoe there', stations(places()).get('Zoe') == 'v4', stations(places()))
        run('do stagetab sheet on', 'do stagetab sheet tile 5', 'do stagetab sheet wish none')
        check('the next singer: "Stands at: Front mic 3"', stage_dump()['sheetState']['placeLine'] == 'Stands at: Front mic 3', stage_dump()['sheetState']['placeLine'])
        run('do stagetab sheet off')
        if os.environ.get('PLACES_SHOTS'):   # pictures for a look (not checks): the Stands at menu, and Ben's settings
            run('do stagetab select %d' % ben['id'], 'shot ' + lr.WORK + '/places-ben.png', 'do stagetab standsat %d show' % ben['id'], 'wait 400',
                'shot ' + lr.WORK + '/places-ben-menu.png', 'do stagetab quiet')
            print('   pictures:', lr.WORK + '/places-ben.png', lr.WORK + '/places-ben-menu.png')
    finally:
        lr.stop(); time.sleep(1.0)

def real_band_test():
    print('-- the real band\'s session (lr.fresh_band copy; the real folder is only read)')
    lr.fresh_band()
    root = ET.parse(lr.DATA + '/session.xml').getroot()
    if root.get('stageRoom') is not None:
        print('   (the real session already has places: nothing to migrate; checked as loaded)')
    start_copy()
    try:
        d = places()
        for p in d['players']:
            print('   %-12s %-9s x=%.2f -> %s %s' % (p['name'], p['kind'], p['x'], p['station'] or '(not in the room)', p['place']))
        kinds = {'drum': 'd', 'keys': 'k', 'stringed': 's', 'vocal': 'dksv'}
        check('the real band: everyone at a place of their kind', all(p['station'] and p['station'][0] in kinds[p['kind']] for p in d['players']))
        held = [p['station'] for p in d['players'] if p['station']]
        check('the real band: nobody twice', len(held) == len(set(held)))
        for _ in range(40):
            if os.path.exists(lr.DATA + '/session.xml.before-stations') or root.get('stageRoom') is not None: break
            time.sleep(0.5)
        check('the real band\'s copy got its one-time backup', root.get('stageRoom') is not None or os.path.exists(lr.DATA + '/session.xml.before-stations'))
    finally:
        lr.stop(); time.sleep(1.0)

if __name__ == '__main__':
    table_tests()
    eight_tests()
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
