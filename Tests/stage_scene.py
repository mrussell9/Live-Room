#!/usr/bin/env python3
# The live room's pure parts by table (docs/stage-photoreal-plan.md 9.4, 9.5, 9.7; Design/03-stage.md R3, R5, R6):
#   Source/StageCamera   a point of the room to the screen and back, the safe area, the lens that keeps a rig whole
#   Source/StageScene    the band on the spots, what a view must keep, what is under the pointer, the strip's order
#   Source/StageLabels   the names and values over a pedal in its close-up, and how they give way to the printed words
# `--test-stage-scene` answers with what the functions said; every expectation is worked out here, by its own arithmetic.
# No window, no band, no sound. The room is made here from art/stage/study.json's places with plain boxes for the gear (the
# export's shapes do not exist yet); the pedals' words are Tests/fixtures/stage_pedal_words.json.
#
#   python3 Tests/stage_scene.py                    (a test copy, through Tests/lr.py; needs the app to have `--test-stage-scene`,
#                                                    which waits for CMakeLists.txt to be free: 2026-12-10)
#   LIVEROOM_SCENE_RUNNER=<program> ...             (a small program with the same two arguments instead of the app)
import json, math, os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

HERE = os.path.dirname(os.path.abspath(__file__))
STUDY = json.load(open(os.path.dirname(HERE) + '/art/stage/study.json'))
PLACE = {s['id']: s['place'] for s in STUDY['stations']}            # the art's id -> the app's
# the room area at each window size of R3's table, and shapes from 4:3 to 21:9
SIZES = [(860, 442), (940, 442), (940, 542), (1140, 682), (1620, 862), (2260, 1222), (1240, 442), (1440, 682), (800, 600), (1600, 1000), (1680, 720)]
TOP, BOTTOM, SIDE = 44, 36, 16
failures, count, questions, checks = [], [0], [], []

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,)))
    if not ok: failures.append(what)
def ask(question, then):
    """one case for the app, and what to do with its answer"""
    questions.append(question); checks.append(then)

# ------------------------------------------------------------------------------------------------ the test's own geometry
def add(a, b): return [a[i] + b[i] for i in range(3)]
def sub(a, b): return [a[i] - b[i] for i in range(3)]
def mul(a, k): return [v * k for v in a]
def dot(a, b): return sum(a[i] * b[i] for i in range(3))
def unit(a): return mul(a, 1 / math.sqrt(dot(a, a)))
def turn(p, deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2]]

def screen(view, size, p, lens=None):
    """where a point of the room is in the room area, worked out with angles rather than with the app's axes: turn the
    room until the camera looks along +y, tip it until it looks level, divide by the distance"""
    d = turn(sub(p, view['pos']), -view['heading'])
    a = math.radians(-view['pitch'])
    y, z = d[1] * math.cos(a) - d[2] * math.sin(a), d[1] * math.sin(a) + d[2] * math.cos(a)
    if y < 0.05: return None
    k = (size[0] / 2) * (lens or view['lens']) / 18.0 / y
    middle = (size[0] / 2, TOP + (size[1] - TOP - BOTTOM) / 2)          # the middle of the safe area
    return [middle[0] + d[0] * k, middle[1] - z * k, y]

def close(a, b, by=1e-6): return a is not None and b is not None and all(abs(x - y) <= by for x, y in zip(a, b))
def corners(b): return [[b[3 * ((i >> 0) & 1)], b[1 + 3 * ((i >> 1) & 1)], b[2 + 3 * ((i >> 2) & 1)]] for i in range(8)]

# ------------------------------------------------------------------------------------------------ the room
def box(at, size, part='', tilt=0): return dict(type='box', at=at, size=size, part=part, tilt=tilt)
PEDALS = ['wah', 'comp', 'od1', 'od2', 'chorus', 'delay', 'reverb']
def board(name, total=0.86, n=7):
    pedals, shapes, x, w = [], [], -total / 2 + 0.02, (total - 0.04 - 0.014 * (n - 1)) / n
    for p in PEDALS[:n]:
        pedals.append(dict(id=p, x0=x, x1=x + w)); shapes.append(box([x + w / 2, -0.01, 0.065], [w, 0.12, 0.045], p, -7)); x += w + 0.014
    shapes.append(box([0, 0, 0.034], [total, 0.16, 0.02]))
    return dict(id=name, kind='board', keep=[-total / 2, -0.08, 0, total / 2, 0.08, 0.1], deck=[-total / 2, -0.08, 0.02, total / 2, 0.08, 0.07], pedals=pedals, shapes=shapes)
def gear(name, kind, w, d, h): return dict(id=name, kind=kind, keep=[-w / 2, -d / 2, 0, w / 2, d / 2, h], shapes=[box([0, 0, h / 2], [w, d, h])])
AMPS = dict(toneking_cream=(0.6, 0.28, 0.5), nolly_crunch_lead=(0.76, 0.36, 1.2), darkglass_8x10_b7k=(0.66, 0.42, 1.35))
ITEMS = [gear('drums_blue', 'kit', 1.9, 1.7, 1.3), gear('strat', 'stand', 0.42, 0.4, 1.1), gear('acoustic', 'stand', 0.45, 0.4, 1.08), gear('pjbass', 'stand', 0.42, 0.4, 1.25),
         gear('keys', 'keys', 1.3, 0.4, 0.95), dict(id='mic', kind='mic', keep=[-0.15, -0.15, 0, 0.15, 0.15, 1.6], shapes=[dict(type='capsule', **{'from': [0, 0, 0], 'to': [0, 0, 1.55]}, radius=0.09)]),
         board('board_toneking'), board('board_nolly', 0.62, 6), board('board_darkglass_b7k', 0.8, 7)] + [gear(k, 'amp', *v) for k, v in AMPS.items()]

def room_file():
    """the layout Room::read takes, and so what the export is asked for"""
    spots, patches, tags = [], [], {}
    for s in STUDY['stations']:
        st = PLACE[s['id']]
        for q in s['spots']:
            spots.append(dict(id=st + '.' + q['kind'], station=st, kind=q['kind'], pos=q['pos'], yaw=q['yaw'], house='drums_blue' if q['kind'] == 'kit' else ''))
            if q['kind'] == 'stand':                 # (art/pedals.py board_pose: in front of the stand, to its right)
                o = dict(dict(forward=0.55, side=0.12), **STUDY['boards'].get(s['id'], {})); a = math.radians(q['yaw'])
                spots.append(dict(id=st + '.board', station=st, kind='board', yaw=q['yaw'] + 180, house='',
                                  pos=[q['pos'][0] + math.sin(a) * o['forward'] + math.cos(a) * o['side'], q['pos'][1] - math.cos(a) * o['forward'] + math.sin(a) * o['side'], 0]))
        xs, ys = [q['pos'][0] for q in s['spots']], [q['pos'][1] for q in s['spots']]
        grow, z = (0.9, 0.2) if st == 'd1' else (0.25, 0.0)
        patches.append(dict(station=st, z=z, edge=[[min(xs) - grow, min(ys) - grow], [max(xs) + grow, min(ys) - grow], [max(xs) + grow, max(ys) + grow], [min(xs) - grow, max(ys) + grow]]))
        tags[st] = [sum(xs) / len(xs), sum(ys) / len(ys), z]
    return dict(id='woodroom-b', spots=spots, items=ITEMS, patches=patches, tags=tags)
ROOM = room_file()
SPOT = {s['id']: s for s in ROOM['spots']}
HOME = dict(pos=STUDY['views']['home_a']['pos'], heading=0, pitch=STUDY['views']['home_a']['pitch'], lens=STUDY['views']['home_a']['lens'])
def in_room(spot, p): return add(turn(p, SPOT[spot]['yaw']), SPOT[spot]['pos'])

# ------------------------------------------------------------------------------------------------ 1. the camera
VIEWS = [HOME, dict(pos=[-1.25, 1.95, 1.5], heading=39, pitch=-15, lens=24), dict(pos=[0, 8.1, 1.7], heading=180, pitch=-24, lens=22), dict(pos=[-2.3, 2.9, 0.6], heading=-124, pitch=-80, lens=35)]
def camera_tests():
    for n, view in enumerate(VIEWS):
        for size in SIZES:
            points = [[0.3, 4, 0.2], [-2.6, 3.4, 1.0], [2.5, 6, 0.1], [-2.2, 3.1, 0.07], [0, 0.1, 1.5], [0, 8.4, 0.3]]
            want = [screen(view, size, p) for p in points]
            def then(a, want=want, what='view %d at %d x %d: points land where they should, and those behind it nowhere' % (n, *size)):
                check(what, all((g is None and w is None) or close(g, w) for g, w in zip(a['points'], want)), (a['points'], want))
            ask(dict(do='fit', view=view, size=size, points=points), then)
            at = [[0, 0], [size[0], size[1]], [size[0] / 2, size[1] / 2], [size[0] * 0.2, size[1] * 0.9]]
            def back(a, at=at, view=view, size=size, what='view %d at %d x %d: the ray through a point comes back to it' % (n, *size)):
                ok = all(close(screen(view, size, add(r['from'], mul(r['along'], far)))[:2], p, 1e-5) and abs(dot(r['along'], r['along']) - 1) < 1e-9
                         for r, p in zip(a['rays'], at) for far in (0.5, 7.0))
                check(what, ok, a['rays'])
            ask(dict(do='rays', view=view, size=size, at=at), back)

def fit_tests():
    def inside(view, size, keep, lens):
        """how far the furthest corner is from the middle of the safe area: 1 is its edge"""
        half = (size[0] / 2 - SIDE, (size[1] - TOP - BOTTOM) / 2); middle = (size[0] / 2, TOP + half[1]); worst = 0
        for b in keep:
            for c in corners(b):
                s = screen(view, size, c, lens)
                if s is None: return None
                worst = max(worst, abs(s[0] - middle[0]) / half[0], abs(s[1] - middle[1]) / half[1])
        return worst
    view = dict(pos=[0, 0, 1.5], heading=0, pitch=-20, lens=24)
    rig = [[-1.2, 3.2, 0, 0.9, 4.4, 1.2]]
    for size in SIZES:
        def then(a, size=size):
            lens, worst = a['eye']['lens'], inside(view, size, rig, a['eye']['lens'])
            own = inside(view, size, rig, 24)
            ok = a['eye']['whole'] and worst <= 1 + 1e-9 and (abs(lens - 24) < 1e-9 if own <= 1 else lens < 24 and abs(worst - 1) < 1e-9)
            check('a rig is whole in the safe area at %d x %d, and the lens no wider than it takes (%.1f mm)' % (*size, lens), ok, (a, worst, own))
        ask(dict(do='fit', view=view, size=size, keep=rig), then)
    ask(dict(do='fit', view=view, size=[1140, 682], keep=[]), lambda a: check('with nothing to keep the view has its own lens', a['eye']['lens'] == 24 and a['eye']['whole']))
    ask(dict(do='fit', view=view, size=[1140, 682], keep=[[-9, 1.0, 0, 9, 4, 3]]),
        lambda a: check('what cannot fit at the widest lens: that lens, and it says so', a['eye']['lens'] == 14 and not a['eye']['whole'], a))
    ask(dict(do='fit', view=view, size=[1140, 682], keep=[[-0.2, -2, 0, 0.2, -1, 1]]), lambda a: check('something behind the camera is never called whole', not a['eye']['whole'], a))
    ask(dict(do='fit', view=dict(view, lens=12), size=[1140, 682], keep=rig), lambda a: check('a view wider than the widest lens on purpose keeps its own', a['eye']['lens'] == 12 and a['eye']['whole'], a))

# ------------------------------------------------------------------------------------------------ 2. the band on the spots
def G(i, item, amp='', live=False): return dict(id=i, type='strings', item=item, amp=amp, live=live)
MIC = lambda i, live=False: dict(id=i, type='mic', item='mic', live=live)
def who(i, station, kind, *gear): return dict(id=i, station=station, kind=kind, gear=list(gear))
EIGHT = [who(1, 'l2', 'stringed', G(11, 'strat', 'toneking_cream', True), G(12, 'acoustic'), MIC(13)), who(2, 'l1', 'stringed', G(21, 'pjbass', 'darkglass_8x10_b7k', True)),
         who(3, 'l3', 'vocal', MIC(31)), who(4, 'd1', 'drum', dict(id=41, type='kit', item='drums_blue', live=True), MIC(42)), who(5, 'r3', 'vocal', MIC(51)),
         who(6, 'r1', 'keys', dict(id=61, type='keys', item='keys', live=True), G(62, 'strat', 'toneking_cream')), who(7, 'r4', 'stringed', G(71, 'acoustic', '', True)),
         who(8, 'r2', 'stringed', G(81, 'lespaul', 'nolly_crunch_lead', True))]
def on_spots(a): return {p['spot']: (p['item'], p['owner'], p['member']) for p in a['pieces']}
def scene_tests():
    want = {'l2.stand': ('strat', 1, 11), 'l2.amp': ('toneking_cream', 1, 11), 'l2.board': ('board_toneking', 1, 11), 'l2.mic': ('mic', 1, 13),
            'l1.stand': ('pjbass', 2, 21), 'l1.amp': ('darkglass_8x10_b7k', 2, 21), 'l1.board': ('board_darkglass_b7k', 2, 21), 'l3.mic': ('mic', 3, 31), 'd1.kit': ('drums_blue', 4, 41),
            'r3.mic': ('mic', 5, 51), 'r1.keys': ('keys', 6, 61), 'r4.stand': ('acoustic', 7, 71), 'r2.stand': ('strat', 8, 81), 'r2.amp': ('nolly_crunch_lead', 8, 81), 'r2.board': ('board_nolly', 8, 81)}
    def eight(a, want=want):
        check('the band of eight: every piece, no more (a keyboard player\'s guitar and a kit\'s mic with no spot are not drawn)', on_spots(a) == want, on_spots(a))
        check('a model the art lacks is another of its kind, and says so', [p['wanted'] for p in a['pieces'] if p['spot'] == 'r2.stand'] == ['lespaul'], a['pieces'])
    ask(dict(do='scene', band=EIGHT), eight)
    ask(dict(do='scene', band=[]), lambda a: check('an empty room has the house kit and nothing else', on_spots(a) == {'d1.kit': ('drums_blue', 0, 0)}, on_spots(a)))
    ask(dict(do='scene', band=[who(9, '', 'stringed', G(91, 'strat', 'toneking_cream', True))]), lambda a: check('a player not in the room is not drawn', len(a['pieces']) == 1, a['pieces']))
    two = lambda *live: [who(1, 'l2', 'stringed', G(11, 'strat', 'toneking_cream', 11 in live), G(12, 'pjbass', 'darkglass_8x10_b7k', 12 in live), G(13, 'acoustic', '', 13 in live))]
    for live, stand, amp in (((11,), 'strat', 'toneking_cream'), ((12,), 'pjbass', 'darkglass_8x10_b7k'), ((13,), 'acoustic', None), ((), 'strat', 'toneking_cream')):
        ask(dict(do='scene', band=two(*live)), lambda a, stand=stand, amp=amp, live=live: check(
            'one stand, live %s: %s on it, amp %s' % (live or 'none', stand, amp or 'none (bare floor)'),
            on_spots(a)['l2.stand'][0] == stand and on_spots(a).get('l2.amp', (None,))[0] == amp and ('l2.board' in on_spots(a)) == (amp is not None), on_spots(a)))
    # a place with two stands (the study's have one)
    b = dict(SPOT['l2.stand'], id='l2.standB', pos=add(SPOT['l2.stand']['pos'], [-0.5, 0.3, 0]))
    both = dict(ROOM, spots=ROOM['spots'] + [b]); items = lambda a: [on_spots(a).get(k, (None,))[0] for k in ('l2.stand', 'l2.standB')]
    for live, want in (((11,), ['strat', 'pjbass']), ((12,), ['strat', 'pjbass']), ((13,), ['strat', 'acoustic'])):
        ask(dict(do='scene', room=both, band=two(*live)), lambda a, want=want, live=live: check('two stands, three instruments, %d live: the live one is on one of them' % live, items(a) == want, on_spots(a)))
    one = who(1, 'l2', 'stringed', G(11, 'strat', 'toneking_cream', True))
    ask(dict(do='scene', room=both, band=[one]), lambda a: check('one instrument: the second stand is bare and the view does not keep it', items(a) == ['strat', None] and len(a['keep'][0]) == 3, a))
    ask(dict(do='scene', room=both, band=two(11)), lambda a: check('two or more: the view keeps both stands', len(a['keep'][0]) == 4, a))
    # what a view keeps
    def boxes(a): return [tuple(round(v, 6) for v in b) for b in a['keep'][0]]
    kept = {}
    def keep(name, band, then=None):
        def got(a):
            kept[name] = boxes(a)
            if then: then(kept)
        ask(dict(do='scene', band=[band]), got)
    keep('cream', who(1, 'l2', 'stringed', G(11, 'strat', 'toneking_cream', True)), lambda k: check('a guitarist\'s view keeps three things: stand, amp, board', len(k['cream']) == 3, k))
    keep('other', who(1, 'l2', 'stringed', G(11, 'pjbass', 'darkglass_8x10_b7k', True)), lambda k: check('another plugin and instrument change nothing that is kept (the camera stays)', k['cream'] == k['other'], k))
    keep('noamp', who(1, 'l2', 'stringed', G(11, 'acoustic', '', True)), lambda k: check('nor does having no amp', k['cream'] == k['noamp'], k))
    keep('mic', who(1, 'l2', 'stringed', G(11, 'strat', 'toneking_cream', True), MIC(13)), lambda k: check('a microphone is kept only if there is one', len(k['mic']) == 4 and set(k['cream']) < set(k['mic']), k))
    keep('keys', who(1, 'r1', 'keys', dict(id=61, type='keys', item='keys')), lambda k: check('a keyboard player\'s view keeps the keyboard', len(k['keys']) == 1, k))
    def covers(a):
        ok = True
        for spot, kind in (('l2.stand', 'stand'), ('l2.amp', 'amp'), ('l2.board', 'board')):
            for item in [i for i in ITEMS if i['kind'] == kind]:
                for c in corners(item['keep']):
                    p = in_room(spot, c); ok = ok and any(all(b[i] - 1e-9 <= p[i] <= b[3 + i] + 1e-9 for i in range(3)) for b in a['keep'][0])
        check('the kept boxes hold every item those spots can have', ok)
    ask(dict(do='scene', band=[EIGHT[0]]), covers)
    for size in ((1440, 682), (1240, 442)):
        ask(dict(do='strip', view=HOME, size=size), lambda a, size=size: check('the strip\'s order from the whole room at %d x %d is R1\'s' % size, a['order'] == 'l2 l1 l3 d1 r3 r1 r4 r2', a['order']))

# ------------------------------------------------------------------------------------------------ 3. pointing
def shape_tests():
    down = lambda x, y: [[x, y, 5], [0, 0, -1]]
    cases = [('a box from above, and past its edge', box([1, 2, 0.5], [1, 2, 1]), [down(1.4, 2.9), down(1.6, 2), down(1, 3.1)], [4.0, None, None]),
             ('a box tilted 30 degrees: its top where the slope is', box([0, 0, 0], [1, 2, 0.2], tilt=30), [down(0, 0), down(0, 0.5), down(0, 0.95)], [5 - 0.1 / math.cos(math.radians(30)), 5 - 0.1 / math.cos(math.radians(30)) - 0.5 * math.tan(math.radians(30)), None]),
             ('a capsule from above and from the side', dict(type='capsule', radius=0.1, **{'from': [0, 0, 0], 'to': [0, 0, 1]}), [down(0, 0), [[2, 0, 0.5], [-1, 0, 0]], [[2, 0, 1.05], [-1, 0, 0]], [[2, 0.11, 0.5], [-1, 0, 0]]],
              [3.9, 1.9, 2 - math.sqrt(0.01 - 0.0025), None]),
             ('a cylinder has flat ends', dict(type='cylinder', radius=0.1, **{'from': [0, 0, 0], 'to': [0, 0, 1]}), [down(0.09, 0), [[2, 0, 1.05], [-1, 0, 0]], [[2, 0, 0.5], [-1, 0, 0]]], [4.0, None, 1.9]),
             ('a ray starting inside meets at once; one going away never', box([0, 0, 0], [1, 1, 1]), [[[0, 0, 0], [0, 1, 0]], [[0, 2, 0], [0, 1, 0]]], [0.0, None])]
    for name, shape, rays, want in cases:
        ask(dict(do='shape', shape=shape, rays=rays), lambda a, name=name, want=want: check(name, all((g is None and w is None) or (g is not None and w is not None and abs(g - w) < 1e-9) for g, w in zip(a['met'], want)), (a, want)))
    ask(dict(do='shape', shape=dict(type='cone'), rays=[]), lambda a: check('a shape of a kind not known is refused', 'cone' in a['error'], a))

def pick_tests():
    size = (1440, 682)
    spots = {'l2': 'l2.stand', 'l3': 'l3.mic', 'd1': 'd1.kit', 'r1': 'r1.keys', 'r2': 'r2.stand'}      # (each guitar stands in front of its amp from here)
    points = [screen(HOME, size, in_room(s, [0, 0, 0.4]))[:2] for s in spots.values()]
    def room_hits(a):
        check('in the whole room, pointing at gear meets it', [h and h['spot'] for h in a['hits'][:-1]] == list(spots.values()), [h and h['spot'] for h in a['hits']])
        check('...and the empty ceiling is nothing', a['hits'][-1] is None, a['hits'][-1])
    ask(dict(do='pick', band=EIGHT, view=HOME, size=size, at=points + [[720, 5]]), room_hits)
    # two things on one line of sight: the nearer
    line = [who(1, 'l3', 'vocal', MIC(1)), who(2, 'l2', 'stringed', G(3, 'strat', 'toneking_cream', True))]
    eye = [SPOT['l3.mic']['pos'][0] + 1.0, 2.5, 1.0]; target = add(SPOT['l3.mic']['pos'], [0, 0, 1.0]); d = sub(target, eye)
    side = dict(pos=eye, heading=math.degrees(math.atan2(-d[0], d[1])), pitch=0, lens=24)
    ask(dict(do='pick', band=line, view=side, size=size, at=[screen(side, size, target)[:2]]), lambda a, d=d: check('a microphone in front is met before what is behind it, as far away as it is',
        a['hits'][0]['spot'] == 'l3.mic' and abs(a['hits'][0]['distance'] - (math.sqrt(dot(d, d)) - 0.09)) < 1e-6, a['hits']))
    # a player's place: the whole board is pedals
    me = who(1, 'l2', 'stringed', G(11, 'strat', 'toneking_cream', True))
    mid = in_room('l2.board', [0, 0, 0.07]); stand = SPOT['l2.stand']['pos']
    for size in ((860, 442), (1140, 682), (1620, 862)):
        pos = add(mid, [1.5, -1.9, 1.43]); d = sub(add(stand, [-0.3, 0.2, 0.45]), pos)
        view = dict(pos=pos, heading=math.degrees(math.atan2(-d[0], d[1])), pitch=math.degrees(math.atan2(d[2], math.hypot(d[0], d[1]))), lens=24)
        def then(a, view=view, size=size):
            lens = a['eye']['lens']; tall = [max(c[1] for c in q['corners']) - min(c[1] for c in q['corners']) for q in a['areas']]
            check('at %d x %d: seven click areas in signal order, each at least 20 pt tall' % size, [q['pedal'] for q in a['areas']] == PEDALS and min(tall) >= 20 - 1e-6, (tall, a['areas']))
            check('...they share the board with no gap between', all(close(a['areas'][i]['corners'][1], a['areas'][i + 1]['corners'][0], 25) and abs(a['areas'][i]['corners'][1][0] - a['areas'][i + 1]['corners'][0][0]) < 1e-6 for i in range(6)), a['areas'])
            deck = [screen(view, size, in_room('l2.board', [x / 100 * 0.42, y, 0.07]), lens)[:2] for x in range(-99, 100, 6) for y in (-0.07, 0.0, 0.07)]
            def every(b, deck=deck):
                parts = [h and h['part'] for h in b['hits']]
                check('...and pointing anywhere on the board is a pedal, all seven of them', None not in parts and '' not in parts and [p for i, p in enumerate(parts[1::3]) if i == 0 or p != parts[1::3][i - 1]] == PEDALS, parts)
            late.append((dict(do='pick', band=[me], station='l2', view=view, size=size, fitFor=me, at=deck), every))
        ask(dict(do='pick', band=[me], station='l2', view=view, size=size, fitFor=me, at=[]), then)
    # the floor
    floor = [(st, [(p['edge'][0][0] + p['edge'][2][0]) / 2, (p['edge'][0][1] + p['edge'][2][1]) / 2, p['z']]) for p in ROOM['patches'] for st in [p['station']] if st in ('l2', 'd1', 'r2', 'l3')]
    at = [screen(HOME, (1440, 682), p)[:2] for _, p in floor] + [[720, 10]]
    ask(dict(do='rays', view=HOME, size=[1440, 682], at=at), lambda a: check('a ray to a place\'s floor names the place; one over the horizon none', [r['place'] for r in a['rays']] == [st for st, _ in floor] + [''], [r['place'] for r in a['rays']]))
late = []

# ------------------------------------------------------------------------------------------------ 4. the labels of the close-up
FULL = {'COMP': 'Squeeze', 'FBK': 'Feedback', '/lo': 'Low cut', '/hi': 'High cut', '/shelf': 'Bright', 'LO MIDS': 'Low mids', 'HI MIDS': 'High mids', 'MODE': 'Stereo mode'}
LONGEST = {'Time': '3000.00 ms', 'Time L': '1100.0 ms', 'Time R': '1100.0 ms', 'Low cut': '800 Hz', 'High cut': '16.0 kHz', 'Pre delay': '200.0 ms', 'Sensitivity': '+54.0 dB', 'Range': '1.70 kHz', 'Attack': '1000.00 ms', 'Rate': '3.85 Hz'}
CRYPTIC = ('COMP', 'FBK', 'MODE')
def pedal_case(p, size, cap):
    """one pedal of the fixture as the close-up shows it, flat: its controls and printed words in points of the room area"""
    if cap is None: cap = dict(nolly=2.4, toneking=2.35 if 'double' in p else 2.5, darkglass=2.3)[p['style']]          # (as the art prints them)
    w, h = size; W, D = p['size']; s = min(5.5, (h - BOTTOM - 10 - TOP - 24) / D); X = lambda x: w / 2 + x * s; Y = lambda y: TOP + 24 + y * s
    dbl, st = 'double' in p, p['style']
    def word(t, x, y, c=cap, align='middle'):
        n = (8 if t[:1] == '/' else len(t) * c * 0.98) * 1.0; x0 = x - n / 2 if align == 'middle' else x - n if align == 'right' else x
        return [X(x0), Y(y - c / 2), n * s, c * s]
    ours = lambda t: len(t) * 6.6
    controls, others = [], []
    def control(word_, box_, at, reach, place, value, **k):
        full = k.pop('full', None) or FULL.get(word_, word_.capitalize() if not word_.startswith('TIME ') else word_.title().replace('Time l', 'Time L'))
        controls.append(dict(dict(id=full, place=place, at=[X(at[0]), Y(at[1])], reach=reach * s, print=box_, capital=cap * s if box_ and word_[:1] != '/' else 0, cryptic=word_[:1] == '/' or word_ in CRYPTIC,
                                  nameWidth=ours(full), valueWidth=ours(value) if value else 0), **k))
    rows = sorted({k[1] for k in p['knobs']}); reach = dict(nolly=8.8, toneking=7.5, darkglass=8.6)[st]
    for x, y, n in p['knobs']:
        top = y == rows[0]; off = dict(nolly=-13.0 if top else -12.6 if dbl else 13.0, toneking=13.9, darkglass=12.2)[st]
        full = FULL.get(n, n.capitalize() if not n.startswith('TIME ') else 'Time ' + n[-1])
        control(n, word(n, x, y + off), (x, y), reach, 'upper' if top else 'beside' if sum(k[1] == y for k in p['knobs']) == 1 else 'lower', LONGEST.get(full, '100 %'), full=full)
    for x, y, up, down, left, right in p['toggles']:
        g = 8.4 if st == 'nolly' and dbl else 7.8; at = (x, y)
        if left and right:
            control(up, word(up, x, y - g), at, 3, 'onWord', left.capitalize(), chosen=word(left, x - 6.2, y, align='right')); others.append(word(right, x + 6.2, y, align='left'))
        elif up == '/shelf': control(up, word(up, x, y - g), at, 3, 'upper', 'Off')
        elif up and down: control('SYNC' if up == 'NOTE' else 'SPEED', None, at, 3, 'onWord', up.capitalize(), chosen=word(up, x, y - g)); others.append(word(down, x, y + 7.8))
        elif p['preamp'] and down: control(down, word(down, x, y + 7.8), at, 3, 'lower', '1.5 kHz', full=FULL[down] + ' at')
        elif p['preamp']: control(up, word(up, x, y - g), at, 3, 'right', 'Neutral')
        elif up or down: control(up or down, word(up or down, x, y - g if up else y + 7.8), at, 3, 'upper', 'Band tempo' if up == 'SYNC' else 'Off')
        else: control(left or right, word(left or right, x - 6.2 if left else x + 6.2, y, align='right' if left else 'left'), at, 3, 'upper', 'Band tempo' if left == 'SYNC' else 'Single')
    foot = p.get('foot') or dict(nolly=97.0, toneking=94.5, darkglass=84.0)[st]; span = dict(nolly=43.5, toneking=54.0, darkglass=47.0)[st]
    if dbl:
        control(p['double'][0], word(p['double'][0], -span, foot - 11.5), (-span, foot), 7.5, 'foot', 'On', full='Left footswitch')
        tap = 'TAP' in p['double'][1]
        control(p['double'][1], word(p['double'][1], span, foot - 11.5) if p['double'][1] else None, (span, foot), 7.5, 'lower' if tap else 'foot', '' if tap else 'Preamp on', full='Tap tempo' if tap else 'Right footswitch', known=not tap)
    else: control('', None, (0, foot), 7.5, 'foot', 'On', full='Footswitch')
    c = dict(nolly=5.2 if dbl else 5.6, toneking=4.6 if dbl else 4.4, darkglass=4.6 if dbl else 4.0)[st]; others.append(word(p['name'], 0, p.get('title') or dict(nolly=76.5, toneking=76.0, darkglass=69.0)[st], c))
    others = [o for o in others if o]
    return dict(do='labels', safe=[SIDE, TOP - 2, w - 2 * SIDE, h - TOP - BOTTOM + 2], farEdge=Y(0), controls=[dict(q, print=q['print'] or None) for q in controls], others=others, taken=[[8, 8, 330, 26], [w - 142, 8, 134, 26]])

def label_tests():
    over = lambda a, b, by=1.0: min(a[0] + a[2], b[0] + b[2]) - max(a[0], b[0]) > by and min(a[1] + a[3], b[1] + b[3]) - max(a[1], b[1]) > by
    holds = lambda a, b: b[0] >= a[0] - 1 and b[1] >= a[1] - 1 and b[0] + b[2] <= a[0] + a[2] + 1 and b[1] + b[3] <= a[1] + a[3] + 1
    def faults(case, a, skip=None):
        """everything a label at rest must not do, looked for without the app's own rules"""
        out = []; by_id = {c['id']: c for c in case['controls']}
        prints = [(c['id'], c[k]) for c in case['controls'] for k in ('print', 'chosen') if c.get(k)] + [('', o) for o in case['others']]
        for i, l in enumerate(a['shown']):
            if l['id'] == skip: continue
            for m in a['shown'][i + 1:]:
                if m['id'] != skip and over(l['box'], m['box']): out.append('%s on %s' % (l['id'], m['id']))
            for o, box_ in prints:
                if over(l['box'], box_) and not (l['covers'] and holds(l['box'], box_)): out.append('%s cuts a printed word of %s' % (l['id'], o or 'the pedal'))
            for c in case['controls']:
                x, y = c['at']; b = l['box']; far = math.hypot(x - min(max(x, b[0]), b[0] + b[2]), y - min(max(y, b[1]), b[1] + b[3]))
                if far < c['reach'] - 1: out.append('%s on the control %s' % (l['id'], c['id']))
            if any(over(l['box'], t) for t in case['taken']): out.append(l['id'] + ' on the heading')
        return out
    pedals = json.load(open(HERE + '/fixtures/stage_pedal_words.json'))['pedals']; table = {}
    # the capitals as the art prints them; as small as the plugins' own, where the names become ours; and too large, where the
    # printed words crowd everything and ours have to give way
    for cap in (None, 1.95, 3.0):
        for p in pedals:
            for size in ((860, 442), (940, 542), (1140, 682), (1620, 862)):
                case = pedal_case(p, size, cap); name = '%s %s' % (p['plugin'], p['id'])
                def then(a, case=case, name=name, size=size, cap=cap):
                    bad = faults(case, a); small = min(c['capital'] for c in case['controls'] if c['capital']) < 7
                    named = {l['id'] for l in a['shown'] if l['what'] == 'name'}
                    need = {c['id'] for c in case['controls'] if c['place'] != 'foot' and c['print'] and (small or c['cryptic'] or not c.get('known', True))}
                    table.setdefault((cap, size), []).append((name, a['leftOut'], bad, a['ownNames'] == small and need - named <= set(a['leftOut']) and named <= need))
                ask(case, then)
                for n, c in enumerate(case['controls']):
                    if c['place'] == 'foot': continue
                    def at(a, c=c, case=case, name=name, size=size):
                        last = a['shown'][-1]; want = 'both' if c['valueWidth'] and c.get('known', True) else 'name'
                        ok = last['id'] == c['id'] and last['what'] == want and last['box'][2] >= c['nameWidth'] and not faults(case, a, skip=c['id']) and not any(over(last['box'], l['box']) for l in a['shown'][:-1])
                        ok = ok and last['box'][0] >= SIDE - 1e-6 and last['box'][0] + last['box'][2] <= size[0] - SIDE + 1e-6
                        pointed.append((ok, name, c['id'], size, last))
                    ask(dict(case, pointed=n), at)
    pointed = []
    def summary(_):
        for (cap, size), rows in table.items():
            check('%d pedals, capitals %s, at %d x %d: nothing at rest touches anything' % (len(rows), 'as the art prints them' if cap is None else '%.2f mm' % cap, *size), len(rows) == len(pedals) and not any(r[2] for r in rows), [(r[0], r[2]) for r in rows if r[2]])
            check('...our names stand exactly where the print cannot be read, is cryptic or has no working control', all(r[3] for r in rows), [(r[0], r[1]) for r in rows if not r[3]])
            print('      left out until pointed at: ' + ('; '.join('%s %s' % (r[0], ', '.join(r[1])) for r in rows if r[1]) or 'nothing'))
        bad = [p[1:] for p in pointed if not p[0]]
        check('pointing at any control shows its full name and value, whole, with nothing else under it (%d controls)' % len(pointed), pointed and not bad, bad[:6])
    ask(dict(do='labels', safe=[0, 0, 100, 100], farEdge=50, controls=[]), summary)
    # (small cases, by hand)
    one = dict(id='Drive', place='lower', at=[200, 200], reach=20, print=[180, 225, 40, 10], capital=10, nameWidth=30, valueWidth=30)
    base = dict(do='labels', safe=[0, 0, 400, 400], farEdge=150, taken=[], others=[])
    ask(dict(base, controls=[one]), lambda a: check('a name that can be read: only the value, under it', [(l['what'], l['box']) for l in a['shown']] == [('value', [180, 238, 40, 18])], a))
    ask(dict(base, controls=[dict(one, capital=6.9)]), lambda a: check('a capital under 7 pt: our name on the print, the value under it', [(l['what'], l['covers']) for l in a['shown']] == [('name', True), ('value', False)] and a['ownNames'], a))
    ask(dict(base, controls=[one], others=[[170, 236, 60, 60]]), lambda a: check('a printed word where the value belongs: the value goes beside the name', len(a['shown']) == 1 and a['shown'][0]['box'][0] >= 220, a))
    ask(dict(base, controls=[one], others=[[0, 150, 400, 30], [0, 236, 400, 60], [221, 180, 100, 60], [60, 180, 119, 60]]), lambda a: check('no clear place at all: left out, and named as left out', a['shown'] == [] and a['leftOut'] == ['Drive'], a))
    ask(dict(base, controls=[dict(one, known=False)]), lambda a: check('a control the plugin does not give: its name on the print, no value', [(l['what'], l['covers']) for l in a['shown']] == [('name', True)], a))

# ------------------------------------------------------------------------------------------------
def answers(questions_):
    src, out = lr.WORK + '/scene-in.json', lr.WORK + '/scene-out.json'
    json.dump(dict(room=ROOM, cases=questions_), open(src, 'w'))
    if os.path.exists(out): os.remove(out)
    runner = os.environ.get('LIVEROOM_SCENE_RUNNER')
    said = subprocess.run([runner, '--test-stage-scene', src, out], capture_output=True, text=True).stdout if runner else lr.once(['--test-stage-scene', src, out], timeout=60)
    if 'SCENE done' not in said or not os.path.exists(out):
        check('the table runner ran', False, said[-300:]); return None
    d = json.load(open(out)); check('the room file is read', d['roomError'] == '', d['roomError'])
    return d['answers']

if __name__ == '__main__':
    for t in (camera_tests, fit_tests, scene_tests, shape_tests, pick_tests, label_tests): t()
    got = answers(questions)
    if got: 
        check('every case is answered', len(got) == len(questions))
        for a, then in zip(got, checks): then(a)
    if late:
        got = answers([q for q, _ in late])
        for a, (_, then) in zip(got or [], late): then(a)
    print('\n%d checks, %d failed' % (count[0], len(failures)))
    sys.exit(1 if failures else 0)
