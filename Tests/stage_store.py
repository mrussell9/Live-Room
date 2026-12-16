# The storage area: which of the band's instruments stand there, and where (docs/rooms-plan.md section 11; rooms step E3).
#
# The rule is stage::store (Source/StagePlaces.h), pure: it is handed the band's guitars, basses, keyboards and kits in the
# band's order with whether each is on standby, and how many spots the room's catalogue has, and answers for each one a spot
# ("rack1", "wall1", "cases") or why it is not drawn. Only a picture; nothing here makes or records sound.
#
#  1. The rule by table, with no window and no band (`--test-places`, the same runner as the seating rules', its "store" list):
#     standby only, the order handed over (player by player, never where anyone stands), a player who is not in the room, the
#     rack's slots from the catalogue and what overflows, keyboards to wall spots, a kit as cases (one), a room with no storage,
#     and the rack's frame only with an instrument on it.
#
# Not here yet (rooms step U2, the ux-designer's): the pieces a made-up catalogue gives through the driver (the frame's and the
# stool's pictures, a missing picture leaving its slot empty), and Gear's line.
#
# One short run of the test copy's own command-line aid, no window, no band, no sound (Tests/lr.py; never the real app, never 8750).
#   python3 Tests/stage_store.py
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)

def O(player, instrument, what, standby=True): return dict(player=player, instrument=instrument, what=what, standby=standby)
def G(player, instrument, standby=True): return O(player, instrument, 'stringed', standby)
def K(player, instrument, standby=True): return O(player, instrument, 'keys', standby)
def D(player, instrument, standby=True): return O(player, instrument, 'kit', standby)
def S(rack=0, wall=0, cases=0): return dict(rack=rack, wall=wall, cases=cases)

SOLO, SMALL, BIG = S(5, 1, 1), S(7, 1, 1), S(9, 1, 1)   # (the slots the plan recommends; the rule takes whatever the catalogue has)

# (name, owned, space, [(instrument, spot, why)], rackShown)
CASES = [
    ('nothing owned: nothing stored, no rack', [], SMALL, [], False),
    ('everything live: nothing stored, no rack (an empty rack is gear nobody is using)',
     [G('yash', 'strat', False), K('ana', 'keys', False), D('mason', 'kit', False)], SMALL,
     [('strat', '', 'inUse'), ('keys', '', 'inUse'), ('kit', '', 'inUse')], False),
    ('one guitar on standby: slot 1, and the rack stands',
     [G('yash', 'strat', False), G('yash', 'acoustic')], SMALL, [('strat', '', 'inUse'), ('acoustic', 'rack1', 'shown')], True),
    ('a player with everything off: all of theirs are stored',
     [G('yash', 'strat'), G('yash', 'acoustic'), G('yash', 'bass')], SOLO,
     [('strat', 'rack1', 'shown'), ('acoustic', 'rack2', 'shown'), ('bass', 'rack3', 'shown')], True),
    ('the order is the order handed over: player by player as they were added, each player\'s own order within',
     [G('john', 'j-bass', False), G('john', 'j-guitar'), G('yash', 'y-strat', False), G('yash', 'y-acoustic'), G('yash', 'y-lespaul'), G('ben', 'b-bass')], SMALL,
     [('j-bass', '', 'inUse'), ('j-guitar', 'rack1', 'shown'), ('y-strat', '', 'inUse'), ('y-acoustic', 'rack2', 'shown'), ('y-lespaul', 'rack3', 'shown'), ('b-bass', 'rack4', 'shown')], True),
    ('an instrument in use takes no slot: the slots close up over it',
     [G('a', 'a1'), G('a', 'a2', False), G('a', 'a3')], SMALL, [('a1', 'rack1', 'shown'), ('a2', '', 'inUse'), ('a3', 'rack2', 'shown')], True),
    ('a player who is not in the room: the rule is told nothing of places, so their spare guitar is on the rack like anyone\'s',
     [G('seated', 's-live', False), G('seated', 's-spare'), G('notInRoom', 'n-live', False), G('notInRoom', 'n-spare')], BIG,
     [('s-live', '', 'inUse'), ('s-spare', 'rack1', 'shown'), ('n-live', '', 'inUse'), ('n-spare', 'rack2', 'shown')], True),
    ('the rack is full: the first in the order are drawn, the rest are not and say why',
     [G('a', 'a1'), G('a', 'a2'), G('b', 'b1'), G('b', 'b2'), G('c', 'c1'), G('c', 'c2'), G('d', 'd1')], SOLO,
     [('a1', 'rack1', 'shown'), ('a2', 'rack2', 'shown'), ('b1', 'rack3', 'shown'), ('b2', 'rack4', 'shown'), ('c1', 'rack5', 'shown'), ('c2', '', 'rackFull'), ('d1', '', 'rackFull')], True),
    ('the same band with seven slots: all seven drawn (the slots are the catalogue\'s, not a number in the program)',
     [G('a', 'a1'), G('a', 'a2'), G('b', 'b1'), G('b', 'b2'), G('c', 'c1'), G('c', 'c2'), G('d', 'd1')], SMALL,
     [('a1', 'rack1', 'shown'), ('a2', 'rack2', 'shown'), ('b1', 'rack3', 'shown'), ('b2', 'rack4', 'shown'), ('c1', 'rack5', 'shown'), ('c2', 'rack6', 'shown'), ('d1', 'rack7', 'shown')], True),
    ('four players with two guitars each on standby need 8: the eighth overflows a rack of 7',
     [G(p, p + str(i)) for p in 'abcd' for i in (1, 2)], SMALL,
     [(p + str(i), 'rack%d' % n, 'shown') for n, (p, i) in enumerate([(p, i) for p in 'abcd' for i in (1, 2)][:7], 1)] + [('d2', '', 'rackFull')], True),
    ('a keyboard goes to the wall, never to the rack; no rack stands for it',
     [K('ana', 'keys')], SMALL, [('keys', 'wall1', 'shown')], False),
    ('a second keyboard with one wall spot: not drawn, and it says the wall',
     [K('ana', 'keys1'), K('lee', 'keys2')], SMALL, [('keys1', 'wall1', 'shown'), ('keys2', '', 'wallFull')], False),
    ('two wall spots take two keyboards',
     [K('ana', 'keys1'), K('lee', 'keys2'), K('lee', 'keys3')], S(7, 2, 1), [('keys1', 'wall1', 'shown'), ('keys2', 'wall2', 'shown'), ('keys3', '', 'wallFull')], False),
    ('a kit on standby is its cases; a second kit finds them taken',
     [D('mason', 'kit1'), D('kim', 'kit2')], BIG, [('kit1', 'cases', 'shown'), ('kit2', '', 'casesTaken')], False),
    ('there is one cases spot whatever number the catalogue gives',
     [D('mason', 'kit1'), D('kim', 'kit2')], S(9, 1, 3), [('kit1', 'cases', 'shown'), ('kit2', '', 'casesTaken')], False),
    ('a kit in use leaves the cases for the next kit on standby',
     [D('mason', 'kit1', False), D('kim', 'kit2')], BIG, [('kit1', '', 'inUse'), ('kit2', 'cases', 'shown')], False),
    ('the three sorts do not take each other\'s spots: a drummer who plays guitar for a song, a singer with keys',
     [D('mason', 'kit'), G('mason', 'm-guitar', False), G('yash', 'strat', False), G('yash', 'acoustic'), K('ana', 'keys'), G('john', 'bass', False), G('john', 'fretless')], SMALL,
     [('kit', 'cases', 'shown'), ('m-guitar', '', 'inUse'), ('strat', '', 'inUse'), ('acoustic', 'rack1', 'shown'), ('keys', 'wall1', 'shown'), ('bass', '', 'inUse'), ('fretless', 'rack2', 'shown')], True),
    ('a room with no storage (the plain room, a catalogue from before storage): nothing drawn, and it says so, not "full"',
     [G('yash', 'strat', False), G('yash', 'acoustic'), K('ana', 'keys'), D('mason', 'kit')], S(),
     [('strat', '', 'inUse'), ('acoustic', '', 'noStorage'), ('keys', '', 'noStorage'), ('kit', '', 'noStorage')], False),
    ('a room with a rack and nothing else: the keyboard and the kit overflow, the guitar is drawn',
     [G('yash', 'acoustic'), K('ana', 'keys'), D('mason', 'kit')], S(5, 0, 0),
     [('acoustic', 'rack1', 'shown'), ('keys', '', 'wallFull'), ('kit', '', 'casesTaken')], True),
    ('a room with a wall spot and no rack: a guitar on standby says the rack, and no rack stands',
     [G('yash', 'acoustic'), K('ana', 'keys')], S(0, 1, 0), [('acoustic', '', 'rackFull'), ('keys', 'wall1', 'shown')], False),
    ('numbers below 0 are 0',
     [G('yash', 'acoustic'), K('ana', 'keys'), D('mason', 'kit')], S(-3, -1, -1),
     [('acoustic', '', 'noStorage'), ('keys', '', 'noStorage'), ('kit', '', 'noStorage')], False),
]

def main():
    print('-- the storage rule by table (--test-places, "store")')
    src, out = lr.WORK + '/store-in.json', lr.WORK + '/store-out.json'
    os.makedirs(lr.WORK, exist_ok=True)
    json.dump(dict(store=[dict(name=n, owned=o, space=s) for n, o, s, _, _ in CASES]), open(src, 'w'))
    if os.path.exists(out): os.remove(out)
    said = lr.once(['--test-places', src, out], timeout=60)
    check('the table runner ran', 'PLACES done' in said and os.path.exists(out), said[-300:])
    if not os.path.exists(out): return
    answers = json.load(open(out))
    got_all = answers.get('store', [])
    check('one answer for each case', len(got_all) == len(CASES), (len(got_all), len(CASES)))
    check('the seating cases may be left out of the file', answers.get('cases') == [], answers.get('cases'))
    for (name, owned, space, want, rack), got in zip(CASES, got_all):
        stored = [(s['instrument'], s['spot'], s['why']) for s in got['stored']]
        ok = stored == want and got['rackShown'] is rack
        # what must hold of any answer: one for each instrument in the order handed over, no spot twice, a spot exactly when shown
        spots = [s for _, s, _ in stored if s]
        ok = ok and [i for i, _, _ in stored] == [o['instrument'] for o in owned] and len(spots) == len(set(spots))
        ok = ok and all((why == 'shown') == bool(spot) for _, spot, why in stored)
        ok = ok and all(o['standby'] or why == 'inUse' for o, (_, _, why) in zip(owned, stored))
        check(name, ok, json.dumps(dict(stored=stored, rackShown=got['rackShown'])))

if __name__ == '__main__':
    try:
        main()
    finally:
        lr.stop()
    print('\n%s  %d checks, %d failed' % ('ALL OK' if not failures else 'FAILED', count[0], len(failures)))
    for f in failures: print('   FAIL ' + f)
    sys.exit(1 if failures else 0)
