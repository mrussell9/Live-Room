# Amp looks for any plugin (docs/amp-looks-plan.md Phase 1, step 1b; Design/03-stage.md revision V): which amp and which
# pedalboard an instrument shows in the rooms, the player's own choice of them, and how that choice is kept. Only a
# picture; nothing here makes or records sound.
#
#  1. The rule by table, with no window and no band (`--test-looks`, Source/Looks.h, looks::rigFor): every row of the
#     plan's order (section 5) and of its table of boards (section 6), which words can be stored (looks::known), and
#     that the sixteen stacks the rule can name are the sixteen cut-outs in Assets/stage/equipment/cutouts.
#     The pedals on the floor (docs/room-pedals-plan.md sections 3, 8 and 12, and the owner's answers in its section 15):
#     the built-in amp's own pedals in order, each with its body and paint (looks::floorPedal: the Boost, the knobs, a
#     paint that is not known, a pedal with no look), six at most; any other plugin's picture-only pedals, each in a paint
#     of its own drawn by the instrument's uid (looks::pictureOnlyPedals, held against the same sums written here);
#     the paints (amp::paints()) against Assets/amp/page.json.
#  2. The engine, in a silent test copy with a made-up band: the default for the built-in amp, Direct and keys; what
#     Engine::setAmpLook and setAmpShown refuse; each part alone; the board's word kept but unused on the built-in amp;
#     three made-up pedals (Tests/amp_models.py) on its board: their bodies and paints in order, moved, repainted, taken off;
#     No amp; undo, in the order done and together with a picture step and a move ("Undo amp picture of Electric");
#     refused, and not undone, during a take; in the band's file only when chosen; not in a scene, and a scene recall
#     leaves it; with a saved player and back.
#  3. After a quit and a launch, on a band file with two made-up plugins that cannot be found (so no maker's plugin is
#     needed): the choice kept; a word this build does not know read as not chosen; any other plugin (plain 2 x 12,
#     three pedals as a picture only, each size, none); a look-alike by its plugin's name (followed, with the generic
#     amp behind it; a head chosen over it; hidden, and what it would follow said all the same).
#  4. Files from before amp looks (Tests/fixtures/stage_old_session.xml, stage_old_members.xml): loaded and written
#     back with none of the three attributes.
#
# Not here (steps 1c and 1e, and the qa-tester's 1g): the rooms asking the rule, the pickers, the phones.
#
# Silent test copy, its own data folder with a band of its own (Tests/lr.py own_band); never the real app, never port
# 8750, nothing of the real band's read.
#   python3 Tests/amp_looks.py              (everything)
#   python3 Tests/amp_looks.py tables       (part 1 only: no window, no band)
import json, os, shutil, subprocess, sys, time
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models

HERE = os.path.dirname(os.path.abspath(__file__))
OLD_SESSION = HERE + '/fixtures/stage_old_session.xml'
OLD_MEMBERS = HERE + '/fixtures/stage_old_members.xml'
DRIVE = lr.WORK + '/drive-amplooks'
NAME = 'Neural Amp Modeler'
ATTRS = ('ampHead', 'ampCab', 'ampBoard')
PAGE = json.load(open(lr.REPO + '/Assets/amp/page.json'))['board']
PAINTS = [p['id'] for p in PAGE['paints']]          # the twelve
BODIES = ['nam_pedal_%d' % k for k in range(1, 5)]
SEED = 'made-up-uid'                                # what the table's picture-only pedals are drawn by, unless a case says
HEADS = ['plain', 'bright', 'dark', 'bass']
CABS = ['1x12', '2x12', '4x12', '4x10']
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

# ---------------------------------------------------------------------------------------------------------------------------
# 1. the rule by table
def pedal(knobs, paint='slate'):
    """a pedal on the floor (looks::FloorPedal)"""
    return dict(body='nam_pedal_%d' % knobs, paint=paint)
# a made-up board of the built-in amp, as the floor shows it: the Boost, then pedals of every number of knobs in paints of
# their own (nine: more than the floor has spots for). A(pedals=n) is told its first n; R expects them
FLOOR = [pedal(2), pedal(3, 'olive'), pedal(1, 'pink'), pedal(4, 'black'), pedal(2, 'teal'), pedal(3, 'cream'), pedal(1, 'orange'), pedal(4, 'purple'), pedal(2, 'mustard')]

# The lot the picture-only pedals' paints are drawn by, as Source/Looks.cpp has it (Lot, pictureOnlyPedals): FNV-1a over
# the seed's UTF-8 bytes, then one step of SplitMix64 a draw. Written twice on purpose: a band's colours must stay.
M64 = (1 << 64) - 1
def lot(seed):
    h = 14695981039346656037
    for b in seed.encode('utf-8'): h = ((h ^ b) * 1099511628211) & M64
    return [h]
def below(state, n):
    state[0] = (state[0] + 0x9e3779b97f4a7c15) & M64; z = state[0]
    z = ((z ^ (z >> 30)) * 0xbf58476d1ce4e5b9) & M64; z = ((z ^ (z >> 27)) * 0x94d049bb133111eb) & M64
    return (z ^ (z >> 31)) % n
def picture(n, seed, paints=None):
    """the first n of the four picture-only pedals (two, three, four, one knob), each in its own paint"""
    every = []
    for p in (PAINTS if paints is None else paints):
        if p and p not in every: every.append(p)
    state, left, last, out = lot(seed), [], '', []
    for k in range(4):
        choices = [p for p in left if p != last]
        if not choices:
            left = list(every); choices = [p for p in left if p != last] or list(left)
        paint = choices[below(state, len(choices))] if choices else 'slate'
        if paint in left: left.remove(paint)
        last = paint
        if k < min(4, max(1, n)): out.append(pedal((2, 3, 4, 1)[k], paint))
    return out

def A(**k):
    """an instrument as the rule is told of it (looks::Asked): a guitar with a plugin that is none of ours, nothing chosen.
    pedals=n: the first n of FLOOR on its board"""
    a = dict(stringed=True, bass=False, hasPlugin=True, noAmp=False, head='', cab='', board='', own='', ownBoard='', builtIn=False, soundHead='', soundCab='', floor=[], seed=SEED)
    if 'pedals' in k: a['floor'] = FLOOR[:k.pop('pedals')]
    a.update(k); return a
def R(amp=(), board='', kind='', follows='', generic=None, pedals=None, seed=SEED):
    """what the rooms draw (looks::Rig). generic: the first item is one of ours, unless said. pedals, unless said: for a
    board "nam_board_<n>" the first n of FLOOR on the built-in amp, the picture-only n drawn by `seed` on any other plugin"""
    amp = list(amp)
    if pedals is None:
        n = int(board[len('nam_board_'):]) if board.startswith('nam_board_') else 0
        pedals = FLOOR[:n] if kind == 'real' else picture(n, seed) if kind == 'picture' and n else []
    return dict(amp=amp, board=board, boardIsPicture=kind == 'picture', generic=(bool(amp) and amp[0].startswith('nam_')) if generic is None else generic, follows=follows, boardKind=kind, pedals=list(pedals))
NOTHING = R()
BUILT = dict(builtIn=True, pedals=1)
TK = dict(own='toneking_cream', ownBoard='board_toneking')
DG = dict(bass=True, own='darkglass_2x10', ownBoard='board_darkglass_b7k')

RIGS = [
    # 1: nothing
    ('keys, drums or a microphone, plugin or not: nothing', A(stringed=False), NOTHING),
    ('...also with words stored on it', A(stringed=False, head='dark', cab='4x12', board='2'), NOTHING),
    ('a guitar on Direct: nothing', A(hasPlugin=False), NOTHING),
    ('...also with a look chosen (kept for when a plugin comes)', A(hasPlugin=False, head='dark', cab='4x12'), NOTHING),
    ('a bass on Direct: nothing', A(hasPlugin=False, bass=True), NOTHING),
    ('No amp, any other plugin: nothing, and nothing to follow', A(noAmp=True), NOTHING),
    ('No amp, with a look chosen: nothing', A(noAmp=True, head='dark', cab='4x12', board='2'), NOTHING),
    ('No amp, the built-in amp: nothing, but what it would follow is said', A(noAmp=True, **BUILT), R(follows='sound')),
    ('No amp, a look-alike: nothing, but what it would follow is said', A(noAmp=True, **TK), R(follows='plugin')),
    # 5: any other plugin
    ('any other plugin, a guitar: plain 2 x 12, three pedals as a picture only', A(), R(['nam_plain_2x12'], 'nam_board_3', 'picture')),
    ('any other plugin, a bass: bass 4 x 10', A(bass=True), R(['nam_bass_4x10'], 'nam_board_3', 'picture')),
    ('...its pedals in each size', A(board='1'), R(['nam_plain_2x12'], 'nam_board_1', 'picture')),
    ('...two', A(board='2'), R(['nam_plain_2x12'], 'nam_board_2', 'picture')),
    ('...three, chosen', A(board='3'), R(['nam_plain_2x12'], 'nam_board_3', 'picture')),
    ('...four', A(board='4'), R(['nam_plain_2x12'], 'nam_board_4', 'picture')),
    ('...none: no board, and it is still the picture-only kind (the row that brings it back)', A(board='none'), R(['nam_plain_2x12'], '', 'picture')),
    ('...a word that is no size: three', A(board='7'), R(['nam_plain_2x12'], 'nam_board_3', 'picture')),
    ('...nor is "04"', A(board='04'), R(['nam_plain_2x12'], 'nam_board_3', 'picture')),
    # 2: the player chose
    ('a head alone: the cab as it would be', A(head='dark'), R(['nam_dark_2x12'], 'nam_board_3', 'picture')),
    ('a cab alone: the head as it would be', A(cab='4x12'), R(['nam_plain_4x12'], 'nam_board_3', 'picture')),
    ('a cab alone on a bass: the bass head', A(bass=True, cab='4x12'), R(['nam_bass_4x12'], 'nam_board_3', 'picture')),
    ('a head alone on a bass: the 4 x 10', A(bass=True, head='bright'), R(['nam_bright_4x10'], 'nam_board_3', 'picture')),
    ('both chosen', A(head='bright', cab='1x12', board='2'), R(['nam_bright_1x12'], 'nam_board_2', 'picture')),
    # 4: the built-in amp
    ('the built-in amp with no amp sound and no cab: plain 2 x 12, its own board, following the sound', A(**BUILT), R(['nam_plain_2x12'], 'nam_board_1', 'real', 'sound')),
    ('...a bass too (plain 2 x 12, not the bass stack: the sound decides)', A(bass=True, **BUILT), R(['nam_plain_2x12'], 'nam_board_1', 'real', 'sound')),
    ('...the looks of its amp sound and its impulse response', A(builtIn=True, soundHead='dark', soundCab='4x12', pedals=3), R(['nam_dark_4x12'], 'nam_board_3', 'real', 'sound')),
    ('...the head alone known', A(builtIn=True, soundHead='bass', pedals=2), R(['nam_bass_2x12'], 'nam_board_2', 'real', 'sound')),
    ('...the cab alone known', A(builtIn=True, soundCab='4x10', pedals=4), R(['nam_plain_4x10'], 'nam_board_4', 'real', 'sound')),
    ('...an empty board: no board, the real kind', A(builtIn=True, pedals=0), R(['nam_plain_2x12'], '', 'real', 'sound')),
    ('...six pedals (when the amp holds reverb and delay too): all six, and the leads for six', A(builtIn=True, pedals=6), R(['nam_plain_2x12'], 'nam_board_6', 'real', 'sound')),
    ('...never more than six: the first six in order, and the leads for six', A(builtIn=True, pedals=9), R(['nam_plain_2x12'], 'nam_board_6', 'real', 'sound', pedals=FLOOR[:6])),
    ('...its pedals are its own, in its order, each with its body and paint', A(builtIn=True, floor=[pedal(3, 'olive'), pedal(2), pedal(1, 'pink'), pedal(4, 'black')]),
        R(['nam_plain_2x12'], 'nam_board_4', 'real', 'sound', pedals=[pedal(3, 'olive'), pedal(2), pedal(1, 'pink'), pedal(4, 'black')])),
    ('...moved about: the pedals in the new order, the leads the same (they go by the number)', A(builtIn=True, floor=[pedal(4, 'black'), pedal(1, 'pink'), pedal(2), pedal(3, 'olive')]),
        R(['nam_plain_2x12'], 'nam_board_4', 'real', 'sound', pedals=[pedal(4, 'black'), pedal(1, 'pink'), pedal(2), pedal(3, 'olive')])),
    ('...one repainted: that pedal alone changes', A(builtIn=True, floor=[pedal(3, 'teal'), pedal(2), pedal(1, 'pink'), pedal(4, 'black')]),
        R(['nam_plain_2x12'], 'nam_board_4', 'real', 'sound', pedals=[pedal(3, 'teal'), pedal(2), pedal(1, 'pink'), pedal(4, 'black')])),
    ('...the Boost taken off, others on: they start at spot 1', A(builtIn=True, floor=[pedal(3, 'olive'), pedal(1, 'pink')]), R(['nam_plain_2x12'], 'nam_board_2', 'real', 'sound', pedals=[pedal(3, 'olive'), pedal(1, 'pink')])),
    ('...two pedals alike lie side by side as they are (the player\'s own)', A(builtIn=True, floor=[pedal(2, 'pink'), pedal(2, 'pink')]), R(['nam_plain_2x12'], 'nam_board_2', 'real', 'sound', pedals=[pedal(2, 'pink'), pedal(2, 'pink')])),
    ('...its pedals are not drawn by lot: another uid, the same floor', A(builtIn=True, pedals=4, seed='another'), R(['nam_plain_2x12'], 'nam_board_4', 'real', 'sound')),
    ('...turned off with pedals on it: none on the floor', A(builtIn=True, pedals=4, board='none'), R(['nam_plain_2x12'], '', 'real', 'sound')),
    ('...hidden with pedals on it: none on the floor', A(builtIn=True, pedals=4, noAmp=True), R(follows='sound')),
    ('...a size chosen for another plugin is kept unused: the board shows what is on it', A(builtIn=True, pedals=3, board='1'), R(['nam_plain_2x12'], 'nam_board_3', 'real', 'sound')),
    ('...turned off', A(builtIn=True, pedals=3, board='none'), R(['nam_plain_2x12'], '', 'real', 'sound')),
    ('...a head chosen over the sound\'s: the cab still the sound\'s, the board still real', A(builtIn=True, soundHead='dark', soundCab='4x12', pedals=2, head='bright'), R(['nam_bright_4x12'], 'nam_board_2', 'real', 'sound')),
    ('...a cab chosen over the sound\'s', A(builtIn=True, soundHead='dark', soundCab='4x12', pedals=2, cab='1x12'), R(['nam_dark_1x12'], 'nam_board_2', 'real', 'sound')),
    ('...both chosen', A(builtIn=True, soundHead='dark', soundCab='4x12', pedals=2, head='plain', cab='2x12'), R(['nam_plain_2x12'], 'nam_board_2', 'real', 'sound')),
    # 3: a look-alike
    ('a look-alike, nothing chosen: it, the generic amp behind it, its own board', A(**TK), R(['toneking_cream', 'nam_plain_2x12'], 'board_toneking', 'own', 'plugin')),
    ('...on a bass: the bass stack behind it', A(**DG), R(['darkglass_2x10', 'nam_bass_4x10'], 'board_darkglass_b7k', 'own', 'plugin')),
    ('...its board turned off', A(board='none', **TK), R(['toneking_cream', 'nam_plain_2x12'], '', 'own', 'plugin')),
    ('...a size chosen for another plugin is kept unused', A(board='2', **TK), R(['toneking_cream', 'nam_plain_2x12'], 'board_toneking', 'own', 'plugin')),
    ('a head chosen over a look-alike: a generic amp and the picture-only board, never the look-alike\'s', A(head='dark', **TK), R(['nam_dark_2x12'], 'nam_board_3', 'picture', 'plugin')),
    ('...a cab chosen over one, on a bass', A(cab='4x12', **DG), R(['nam_bass_4x12'], 'nam_board_3', 'picture', 'plugin')),
    ('...with a size', A(head='dark', cab='4x12', board='1', **TK), R(['nam_dark_4x12'], 'nam_board_1', 'picture', 'plugin')),
    ('...with no pedals', A(head='dark', board='none', **TK), R(['nam_dark_2x12'], '', 'picture', 'plugin')),
    # the picture-only pedals: each instrument its own colours
    ('any other plugin, another instrument (its uid): its own paints', A(seed='another'), R(['nam_plain_2x12'], 'nam_board_3', 'picture', seed='another')),
    ('...four of them', A(seed='another', board='4'), R(['nam_plain_2x12'], 'nam_board_4', 'picture', seed='another')),
    ('...a board of the built-in amp that it is told of is not its own: still the picture-only set', A(pedals=4, board='2'), R(['nam_plain_2x12'], 'nam_board_2', 'picture')),
    ('...with two paints only: the two in turn', A(paints=['olive', 'pink'], board='4'), R(['nam_plain_2x12'], 'nam_board_4', 'picture', pedals=picture(4, SEED, ['olive', 'pink']))),
    ('...with no paints (no pictures of the Amp page in the app): Slate', A(paints=[], board='2'), R(['nam_plain_2x12'], 'nam_board_2', 'picture', pedals=[pedal(2), pedal(3)])),
    ('a look-alike has its own board picture: no pedals said', A(pedals=4, **TK), R(['toneking_cream', 'nam_plain_2x12'], 'board_toneking', 'own', 'plugin')),
]
# every head on every cab, chosen, on each of the three kinds of plugin
for h in HEADS:
    for c in CABS:
        RIGS.append(('chosen: %s on %s' % (h, c), A(head=h, cab=c), R(['nam_%s_%s' % (h, c)], 'nam_board_3', 'picture')))
        RIGS.append(('...on the built-in amp', A(head=h, cab=c, builtIn=True, soundHead='plain', soundCab='2x12', pedals=1), R(['nam_%s_%s' % (h, c)], 'nam_board_1', 'real', 'sound')))
        RIGS.append(('...over a look-alike', A(head=h, cab=c, **TK), R(['nam_%s_%s' % (h, c)], 'nam_board_3', 'picture', 'plugin')))

FLOORS = [   # one pedal of the built-in amp's board (looks::floorPedal), and what the floor shows for it
    ('the Boost: two knobs in Slate', dict(boost=True), pedal(2)),
    ('...whatever look it is given', dict(boost=True, look=dict(drive=True, tone=True, blend=True, paint='pink')), pedal(2)),
    ('Level alone: one knob', dict(look=dict(paint='olive')), pedal(1, 'olive')),
    ('Drive: two', dict(look=dict(drive=True, paint='olive')), pedal(2, 'olive')),
    ('Tone: two', dict(look=dict(tone=True, paint='olive')), pedal(2, 'olive')),
    ('Blend: two', dict(look=dict(blend=True, paint='olive')), pedal(2, 'olive')),
    ('Drive and Tone: three', dict(look=dict(drive=True, tone=True, paint='olive')), pedal(3, 'olive')),
    ('Drive and Blend: three', dict(look=dict(drive=True, blend=True, paint='olive')), pedal(3, 'olive')),
    ('Tone and Blend: three', dict(look=dict(tone=True, blend=True, paint='olive')), pedal(3, 'olive')),
    ('all of them: four', dict(look=dict(drive=True, tone=True, blend=True, paint='olive')), pedal(4, 'olive')),
    # (never other than the Pedals page draws it: AmpPage.cpp board::paintOf and Page::artOf)
    ('a paint the app does not know: Cream, as the Pedals page draws it', dict(look=dict(drive=True, paint='chartreuse')), pedal(2, 'cream')),
    ('...no paint at all: Cream', dict(look=dict(drive=True, paint='')), pedal(2, 'cream')),
    ('...a paint by its name and not its id: Cream', dict(look=dict(drive=True, paint='Olive')), pedal(2, 'cream')),
    ('...with a table that has no Cream: its first paint', dict(look=dict(drive=True, paint='chartreuse'), paints=['olive', 'pink']), pedal(2, 'olive')),
    ('...any paint, with no table of paints: Cream', dict(look=dict(drive=True, paint='olive'), paints=[]), pedal(2, 'cream')),
    ('a pedal whose file is not on this Mac, its settings holding Drive, Tone and Blend: those knobs, in Cream', dict(look=dict(drive=True, tone=True, blend=True, paint='')), pedal(4, 'cream')),
    ('...its settings holding Level alone: one knob in Cream', dict(look=dict(paint='')), pedal(1, 'cream')),
    ('nothing known of a pedal at all: one knob in Cream', dict(), pedal(1, 'cream')),
] + [('the paint %s is kept' % p, dict(look=dict(drive=True, tone=True, paint=p)), pedal(3, p)) for p in PAINTS]

SEEDS = [SEED, 'another', '', 'Zo\u00eb\'s bass', 'fixture-yash'] + ['%08x-%04x-4%03x-a%03x-%012x' % (i * 2654435761 % 2**32, i * 40503 % 2**16, i * 977 % 2**12, i * 613 % 2**12, i * 0x9e3779b97f4a % 2**48) for i in range(1, 200)]
PICTURES = [dict(n=n, seed=s) for s in SEEDS for n in (1, 2, 3, 4)]
PICTURES_ODD = [   # (what, the case, the paints it draws from)
    ('no pedals asked for: one', dict(n=0, seed=SEED), None), ('fewer than none: one', dict(n=-3, seed=SEED), None), ('seven asked for: four', dict(n=7, seed=SEED), None),
    ('two paints: never two neighbours alike', dict(n=4, seed=SEED, paints=['olive', 'pink']), ['olive', 'pink']),
    ('three paints: each once, then one that is not the neighbour\'s', dict(n=4, seed='another', paints=['olive', 'pink', 'teal']), ['olive', 'pink', 'teal']),
    ('one paint: it is what there is', dict(n=4, seed=SEED, paints=['olive']), ['olive']),
    ('no paints: Slate', dict(n=4, seed=SEED, paints=[]), []),
    ('a paint named twice and one with no name count once and not at all', dict(n=4, seed=SEED, paints=['olive', 'olive', '', 'pink', 'teal', 'black']), ['olive', 'olive', '', 'pink', 'teal', 'black']),
]

WORDS = [   # (head, cab, board), whether it can be stored
    (('', '', ''), True), (('dark', '', ''), True), (('', '4x12', ''), True), (('', '', 'none'), True), (('bass', '4x10', '4'), True),
    (('plain', '1x12', '1'), True), (('bright', '2x12', '2'), True), (('', '', '3'), True),
    (('purple', '', ''), False), (('', '3x12', ''), False), (('', '', '5'), False), (('', '', '0'), False), (('', '', 'None'), False),
    (('Dark', '', ''), False), (('4x12', '', ''), False), (('', 'dark', ''), False), (('dark', '4x12', 'three'), False), (('nam_dark_4x12', '', ''), False),
]

def once(args, timeout=120):
    """the copy run with a command-line aid that reports and quits by itself, in a data folder of its own that holds
    nothing of the real band's (lr.once copies the real plugin list; this does not)"""
    data = lr.WORK + '/once-own'
    lr.own_band(data)
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=data)
    env.pop('LIVEROOM_STUDIO_TEST', None)
    lr.refuse_if_another_copy()
    p = subprocess.Popen([lr.APP] + list(args), env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    try: return p.communicate(timeout=timeout)[0]
    except subprocess.TimeoutExpired:
        lr._halt(p.pid); raise

def tables():
    say('== 1. the rule by table (--test-looks)')
    os.makedirs(lr.WORK, exist_ok=True)
    cases, answers = lr.WORK + '/looks-cases.json', lr.WORK + '/looks-answers.json'
    if os.path.exists(answers): os.remove(answers)
    json.dump(dict(rigs=[a for _, a, _ in RIGS], words=[list(w) for w, _ in WORDS], floor=[c for _, c, _ in FLOORS],
                   picture=PICTURES + PICTURES + [c for _, c, _ in PICTURES_ODD]), open(cases, 'w'))
    out = once(['--test-looks', cases, answers])
    if 'LOOKS done' not in out or not os.path.exists(answers):
        check('--test-looks ran', False, out[-400:]); return
    got = json.load(open(answers))
    check('one answer for each case', len(got['rigs']) == len(RIGS) and len(got['known']) == len(WORDS) and len(got.get('floor', [])) == len(FLOORS)
          and len(got.get('picture', [])) == 2 * len(PICTURES) + len(PICTURES_ODD), (len(got['rigs']), len(RIGS), len(got.get('floor', [])), len(got.get('picture', []))))
    if failures: return
    for (name, _, want), have in zip(RIGS, got['rigs']):
        check(name, have == want, 'wanted %s, got %s' % (want, have))
    for (words, want), have in zip(WORDS, got['known']):
        check('%s be stored: head %r, cab %r, board %r' % ('can' if want else 'cannot', words[0], words[1], words[2]), have == want, have)
    check('the heads and cabs are the Amp page\'s looks, the boards none and one to four', got['heads'] == HEADS and got['cabs'] == CABS and got['boards'] == ['none', '1', '2', '3', '4'], (got['heads'], got['cabs'], got['boards']))
    stacks = ['nam_%s_%s' % (h, c) for h in HEADS for c in CABS]
    check('every item the rule can name: the sixteen stacks, the leads for one to six pedals and the four pedal bodies',
          got['items'] == stacks + ['nam_board_%d' % n for n in range(1, 7)] + BODIES and got['bodies'] == BODIES, got['items'])
    named = set(i for r in got['rigs'] for i in r['amp'] + [r['board']] + [p['body'] for p in r['pedals']] if i.startswith('nam_'))
    check('...and no case was given a generic item outside them', named <= set(got['items']), sorted(named - set(got['items'])))
    cut = lr.REPO + '/Assets/stage/equipment/cutouts/'
    missing = [s for s in stacks if not os.path.exists(cut + s + '.png')]
    check('each of the sixteen stacks has its cut-out in Assets/stage/equipment/cutouts (the names agree with the pictures)', not missing, missing)

    say('        the pedals on the floor')
    check('whenever pedals are said, the board is the leads for that many, and never more than six',
          all(not r['pedals'] or r['board'] == 'nam_board_%d' % len(r['pedals']) for r in got['rigs']) and max(len(r['pedals']) for r in got['rigs']) == 6)
    check('six spots, and no fewer than the built-in amp\'s board can hold', got['floorSpots'] == 6 and 1 <= got['ampHolds'] <= got['floorSpots'], (got['floorSpots'], got['ampHolds']))
    want = [dict(id=p['id'], name=p['name'], hex=p['hex'].upper(), ink=p['ink'].upper(), sheen=p['sheen']) for p in PAGE['paints']]
    have = [dict(p, hex=p['hex'].upper(), ink=p['ink'].upper(), sheen=round(p['sheen'], 4)) for p in got['paints']]
    check('amp::paints() is the Pedals page\'s table (Assets/amp/page.json): the twelve, with name, colour, ink and sheen', len(want) == 12 and have == want, have)
    check('the Boost on the floor is as the Pedals page has it: layout %s in %s' % (PAGE['boost']['layout'], PAGE['boost']['paint']), pedal(PAGE['boost']['layout'], PAGE['boost']['paint']) == got['floor'][0] and PAGE['boost']['paint'] in PAINTS, got['floor'][0])
    check('the table has Cream, which the Pedals page paints a pedal whose paint it does not know', 'cream' in PAINTS, PAINTS)
    for (name, _, want), have in zip(FLOORS, got['floor']):
        check(name, have == want, 'wanted %s, got %s' % (want, have))

    first, again, odd = got['picture'][:len(PICTURES)], got['picture'][len(PICTURES):2 * len(PICTURES)], got['picture'][2 * len(PICTURES):]
    wrong = [(c, have) for c, have in zip(PICTURES, first) if have != picture(c['n'], c['seed'])]
    check('picture-only pedals, %d made-up uids, one to four pedals: each is what the sums written here give' % len(SEEDS), not wrong, wrong[:2])
    check('...asked again: the same (a redraw changes nothing)', again == first)
    fours = {c['seed']: have for c, have in zip(PICTURES, first) if c['n'] == 4}
    check('...the bodies are the set: two, three, four and one knob', all([p['body'] for p in f] == ['nam_pedal_2', 'nam_pedal_3', 'nam_pedal_4', 'nam_pedal_1'] for f in fours.values()))
    check('...every paint is one of the twelve, and the four of one instrument all differ', all(len(set(p['paint'] for p in f)) == 4 and set(p['paint'] for p in f) <= set(PAINTS) for f in fours.values()))
    check('...one pedal more or fewer changes no other: fewer are the first of the four', all(have == fours[c['seed']][:c['n']] and len(have) == c['n'] for c, have in zip(PICTURES, first)))
    sets = set(tuple(p['paint'] for p in f) for f in fours.values())
    used = [set(f[k]['paint'] for f in fours.values()) for k in range(4)]
    check('...instruments differ: %d different sets among %d, and every paint turns up at every place' % (len(sets), len(fours)), len(sets) > len(fours) * 0.9 and all(u == set(PAINTS) for u in used), [sorted(set(PAINTS) - u) for u in used])
    for (name, c, paints), have in zip(PICTURES_ODD, odd):
        want = picture(c['n'], c['seed'], paints); colours = [p['paint'] for p in have]
        check(name, have == want and (paints is None or len(set(paints) - {''}) < 2 or all(a != b for a, b in zip(colours, colours[1:]))), 'wanted %s, got %s' % (want, have))

# ---------------------------------------------------------------------------------------------------------------------------
# 2 to 4. the engine, in a test copy
def start_when_free():
    """started three times here; somebody else's copy may be running in between: waited for, never stopped"""
    for _ in range(900):
        if not lr.running_test_copies(): break
        time.sleep(1)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    pid = lr.start(wait_for_kit=False); time.sleep(2); return pid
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
def places(*before):
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run(*['do engine ' + l for l in list(before) + ['places ' + f]]); return json.load(open(f))
def look(i, head='-', cab='-', board='-'):
    """Engine::setAmpLook; the dump after it, and that instrument's amp picture"""
    p = places('look %d %s %s %s' % (i, head or '-', cab or '-', board or '-')); return p, p['amps'][str(i)]
def shown(i, on):
    p = places('ampshown %d %s' % (i, 'on' if on else 'off')); return p, p['amps'][str(i)]
def amp_of(i, p=None): return (p or places())['amps'][str(i)]
def chosen(a): return (a['head'], a['cab'], a['board'])
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def settle(n=240):
    for _ in range(n):
        time.sleep(0.25)
        try:
            if all(not r.get('loading') for r in rigs().values()): return
        except Exception: pass
def add(kind):
    had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
    for _ in range(40):
        new = [i for i in rigs() if i not in had]
        if new: return new[0]
        time.sleep(0.25)
    raise Exception('no %s was added' % kind)
def choose(i, name):
    lr.cmd(a='plugin', id=i, name=name, wait=0.4)
    for _ in range(240):
        r = rigs()[i]
        if (r.get('plugin') or '') == name and not r.get('loading'): break
        time.sleep(0.25)
    return rigs()[i]
def session(): return ET.fromstring(open(lr.DATA + '/session.xml', encoding='utf-8').read())
def add_pedal(path, **look):
    """a saved pedal made of a made-up file (as Tests/phone_pedals.py does); what was said about it"""
    before = lr.get('/amps?id=0')['pedalAdds']; lr.cmd(a='pedalAdd', file=path, wait=0.1, **look)
    for _ in range(400):
        a = lr.get('/amps?id=0')
        if a['pedalAdds'] > before: return a['lastPedal']
        time.sleep(0.05)
    raise Exception('nothing was said about ' + path)
def board(i, *ids):
    """the built-in amp's board, left to right; what was answered, and the instrument's amp picture after it"""
    lr.cmd(a='board', id=i, ids=','.join(ids), wait=0.4); return lr.get('/amps?id=%d' % i)['lastBoard'], amp_of(i)
def saved():
    """the band's file as it is after a save made now"""
    t0 = time.time(); i = next(iter(rigs())); lr.cmd(a='volume', id=i, db=-3.0); lr.cmd(a='volume', id=i, db=0.0)
    for _ in range(80):
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > t0: break
    time.sleep(0.3); return session()
def member(root, i): return {int(m.get('id')): m for m in root.findall('Member')}[i]
def looks_in(e): return {a: e.get(a) for a in ATTRS if e.get(a) is not None}
def with_looks(root): return [(m.get('name'), looks_in(m)) for m in root.iter('Member') if looks_in(m)]
def made_up_plugin(m, name):
    """a plugin that cannot be found, as Tests/fixtures/stage_old_members.xml has them: the instrument has a plugin, which fails"""
    p = ET.SubElement(m, 'PLUGIN')
    for k, v in dict(name=name, format='VST3', category='Fx', manufacturer='Live Room tests', version='1.0', file='/nonexistent/%s.vst3' % name, uniqueId='0',
                     isInstrument='0', fileTime='0', infoUpdateTime='0', numInputs='2', numOutputs='2', isShell='0', hasARAExtension='0', uid='0').items(): p.set(k, v)

def engine():
    say('\n== 2. the engine: a made-up band, the built-in amp')
    lr.own_band(); start_when_free()
    G = add('Guitar'); r = choose(G, NAME); B = add('Bass'); K = add('Keys'); settle()
    check('the band: a guitar through the built-in amp, a bass on Direct, keys', r.get('plugin') == NAME and not r.get('error'), r)
    p = places(); g = amp_of(G, p)
    check('the built-in amp with no amp sound: plain 2 x 12, the one pedal its board starts with, following the sound',
          g['showsAmp'] and chosen(g) == ('', '', '') and g['rig'] == R(['nam_plain_2x12'], 'nam_board_1', 'real', 'sound'), g)
    check('the bass on Direct and the keys show no amp', not amp_of(B, p)['showsAmp'] and amp_of(B, p)['rig'] == NOTHING and not amp_of(K, p)['showsAmp'] and amp_of(K, p)['rig'] == NOTHING, (amp_of(B, p), amp_of(K, p)))
    check('nothing to undo yet', not p['canUndo'], p['undoName'])

    for words, why in ((('purple', '-', '-'), 'a head there is not'), (('-', '3x12', '-'), 'a cab there is not'), (('-', '-', '5'), 'five pedals'), (('-', '-', '-'), 'no change')):
        p, g = look(G, *words); check('refused: %s' % why, p['lastMove'] == 'refused' and chosen(g) == ('', '', '') and not p['canUndo'], (p['lastMove'], g))
    p, k = look(K, 'dark'); check('refused: keys have no amp picture', p['lastMove'] == 'refused' and chosen(k) == ('', '', ''), (p['lastMove'], k))
    p, k = shown(K, False); check('refused: keys have no amp to hide', p['lastMove'] == 'refused' and k['shown'], (p['lastMove'], k))
    p, g = shown(G, True); check('refused: the amp is shown already', p['lastMove'] == 'refused' and not p['canUndo'], p['lastMove'])

    p, g = look(G, 'dark')                      # step 1
    check('a head alone: dark on the 2 x 12, and Undo names the amp picture by the instrument',
          p['lastMove'] == 'changed' and chosen(g) == ('dark', '', '') and g['rig']['amp'] == ['nam_dark_2x12'] and p['canUndo'] and p['undoName'] == 'Undo amp picture of Electric', (p['lastMove'], g, p['undoName']))
    p, g = look(G, 'dark', '4x12')              # step 2
    check('the cab too', chosen(g) == ('dark', '4x12', '') and g['rig']['amp'] == ['nam_dark_4x12'] and g['rig']['boardKind'] == 'real', g)
    p, g = look(G, '-', '4x12')                 # step 3
    check('the head not chosen again: it follows, the cab stays', chosen(g) == ('', '4x12', '') and g['rig']['amp'] == ['nam_plain_4x12'], g)
    p, g = look(G, '-', '4x12', '2')            # step 4
    check('a number of pedals on the built-in amp is kept and not used: the board shows what is on it', chosen(g) == ('', '4x12', '2') and g['rig']['board'] == 'nam_board_1', g)
    p, g = look(G, '-', '4x12', 'none')         # step 5
    check('no pedals: the board is gone, the amp stays', chosen(g) == ('', '4x12', 'none') and g['rig']['board'] == '' and g['rig']['amp'] == ['nam_plain_4x12'] and g['rig']['boardKind'] == 'real', g)
    p, b = look(B, 'bass', '4x10')              # step 6
    check('a look on an instrument on Direct is kept for when a plugin comes, and shows nothing now', p['lastMove'] == 'changed' and chosen(b) == ('bass', '4x10', '') and b['rig'] == NOTHING, (p['lastMove'], b))
    p, g = shown(G, False)                      # step 7
    check('No amp: nothing stands there, the choice is kept, and what it would show and follow is still said',
          p['lastMove'] == 'changed' and not g['shown'] and not g['showsAmp'] and g['rig'] == R(follows='sound') and chosen(g) == ('', '4x12', 'none') and g['rigIfShown']['amp'] == ['nam_plain_4x12'], g)
    p, g = shown(G, False); check('refused: hidden already', p['lastMove'] == 'refused', p['lastMove'])
    p, g = look(G, 'bright', '4x12', 'none')    # step 8
    check('the look can be chosen while the amp is hidden', p['lastMove'] == 'changed' and g['rig']['amp'] == [] and g['rigIfShown']['amp'] == ['nam_bright_4x12'], g)
    was = p['pictures'][str(G)]; other = (was + 1) % 3
    p = places('picture %d %d' % (G, other))    # step 9
    check('a picture step after them', p['lastMove'] == 'changed' and p['undoName'].startswith('Undo picture of'), (p['lastMove'], p['undoName']))
    stood = {x['id']: x['station'] for x in p['players']}; free = [s for s in ('l1', 'l2', 'l3', 'r1', 'r2', 'r3', 'r4') if s not in stood.values()][0]
    p = places('station %d %s' % (G, free))     # step 10
    check('...and a move (Stands at)', p['lastMove'] == 'ok' and {x['id']: x['station'] for x in p['players']}[G] == free and p['undoName'].startswith('Undo move'), (p['lastMove'], p['undoName']))

    say('        undo, in the order done')
    p = places('undomove'); check('Undo: the move first, and Undo then names the picture', {x['id']: x['station'] for x in p['players']}[G] == stood[G] and p['undoName'].startswith('Undo picture of'), p['undoName'])
    p = places('undomove'); check('Undo: the picture, and Undo then names the amp picture', p['pictures'][str(G)] == was and p['undoName'] == 'Undo amp picture of Electric', (p['pictures'], p['undoName']))
    p = places('undomove'); g = amp_of(G, p); check('Undo: the head chosen while hidden', chosen(g) == ('', '4x12', 'none') and not g['shown'], g)
    p = places('undomove'); g = amp_of(G, p); check('Undo: the amp stands again, as it was', p['lastMove'] == 'undone' and g['shown'] and g['rig']['amp'] == ['nam_plain_4x12'] and g['rig']['board'] == '', g)
    check('...and Undo names the bass next', p['undoName'] == 'Undo amp picture of Bass', p['undoName'])
    p = places('undomove'); check('Undo: the bass has nothing chosen again', chosen(amp_of(B, p)) == ('', '', ''), amp_of(B, p))
    p = places('undomove'); g = amp_of(G, p); check('Undo: the pedals back (the number kept)', chosen(g) == ('', '4x12', '2') and g['rig']['board'] == 'nam_board_1', g)
    p = places('undomove', 'undomove', 'undomove'); g = amp_of(G, p)
    check('Undo three times more: the cab with its head, the head alone', chosen(g) == ('dark', '', '') and g['rig']['amp'] == ['nam_dark_2x12'] and p['canUndo'], g)
    p = places('undomove'); g = amp_of(G, p); check('Undo: nothing chosen, and nothing more to undo', chosen(g) == ('', '', '') and g['rig']['amp'] == ['nam_plain_2x12'] and not p['canUndo'], (g, p['canUndo']))

    say('        during a take (the engine told it is recording: a test copy\'s pretendTake)')
    p, g = look(G, 'dark', '4x12', '3'); check('a look before the take', chosen(g) == ('dark', '4x12', '3') and p['canUndo'], g)
    lr.cmd(a='pretendTake', on=True, wait=0.3)
    p, g = look(G, 'bright', '1x12'); check('a look: refused, and the last step cannot be undone now either', p['lastMove'] == 'refused' and chosen(g) == ('dark', '4x12', '3') and not p['canUndo'], (p['lastMove'], g, p['canUndo']))
    p, g = shown(G, False); check('No amp: refused', p['lastMove'] == 'refused' and g['shown'], (p['lastMove'], g))
    lr.cmd(a='pretendTake', on=False, wait=0.3)
    p = places(); check('after the take the step can be undone again', p['canUndo'] and p['undoName'] == 'Undo amp picture of Electric', p['undoName'])

    say('        the files')
    root = saved(); m = member(root, G)
    check('the band\'s file has the three words on the guitar', looks_in(m) == dict(ampHead='dark', ampCab='4x12', ampBoard='3'), looks_in(m))
    check('...and on nothing else: an instrument with nothing chosen is written as it always was', with_looks(root) == [(m.get('name'), looks_in(m))], with_looks(root))
    p, g = look(G, 'dark'); root = saved()
    check('a part not chosen has no attribute', looks_in(member(root, G)) == dict(ampHead='dark'), looks_in(member(root, G)))
    p, g = look(G, 'dark', '4x12', '3')
    lr.cmd(a='scene', n=-1, wait=0.8); root = saved()
    in_scene = [looks_in(m) for s in root.iter('Scene') for m in s.iter('Member')]
    check('a scene kept now holds the band and none of the three words', len(list(root.iter('Scene'))) == 1 and len(in_scene) == 3 and not any(in_scene), in_scene)
    p, g = look(G, 'bright', '1x12', 'none'); lr.cmd(a='scene', n=0, wait=1.0); settle(); g = amp_of(G)
    check('the scene recalled: the amp picture chosen since is left as it is', chosen(g) == ('bright', '1x12', 'none') and g['rig']['amp'] == ['nam_bright_1x12'], g)

    say('        the pedals on the floor: three made-up pedals on the built-in amp\'s board')
    made = amp_models.write_pedals(lr.WORK + '/looks-pedals-made')
    p, g = look(G, 'bright', '1x12')            # (the board shown again)
    check('the board shown again: the Boost alone, two knobs in Slate', g['rig']['board'] == 'nam_board_1' and g['rig']['pedals'] == [pedal(2)], g['rig'])
    three = add_pedal(made['drive_a'], name='Made up three', knobs='drive,tone', paint='olive', knobStyle='black', light='green')
    one = add_pedal(made['drive_b'], name='Made up one', paint='pink', knobStyle='cream', light='blue')
    four = add_pedal(made['late'], name='Made up four', knobs='drive,tone,blend', paint='chartreuse', knobStyle='metal', light='green')
    check('three pedals made of made-up files', all(x.get('ok') and x.get('id') for x in (three, one, four)), (three, one, four))
    T, O, F = three.get('id', ''), one.get('id', ''), four.get('id', '')
    said, g = board(G, 'boost', T, O, F)
    check('on the board after the Boost: four pedals in order, each with its knobs and paint, a paint that is not known in Cream as on the Pedals page',
          said.get('ok') and g['rig']['board'] == 'nam_board_4' and g['rig']['pedals'] == [pedal(2), pedal(3, 'olive'), pedal(1, 'pink'), pedal(4, 'cream')] and g['rig']['boardKind'] == 'real', (said, g['rig']))
    said, g = board(G, F, 'boost', O, T)
    check('moved about: the pedals in the new order, the leads the same', said.get('ok') and g['rig']['board'] == 'nam_board_4' and g['rig']['pedals'] == [pedal(4, 'cream'), pedal(2), pedal(1, 'pink'), pedal(3, 'olive')], (said, g['rig']))
    lr.cmd(a='pedalLook', pedal=T, paint='teal', knobs='drive,tone,blend', wait=0.4); g = amp_of(G)
    check('one repainted and given a knob on its Pedals page: the floor has it at the next asking', g['rig']['pedals'] == [pedal(4, 'cream'), pedal(2), pedal(1, 'pink'), pedal(4, 'teal')] and g['rig']['board'] == 'nam_board_4', g['rig'])
    p, g = look(G, 'bright', '1x12', 'none'); check('no pedals chosen: none on the floor', g['rig']['board'] == '' and g['rig']['pedals'] == [] and g['rig']['boardKind'] == 'real', g['rig'])
    p, g = look(G, 'bright', '1x12'); check('...and back', g['rig']['pedals'] == [pedal(4, 'cream'), pedal(2), pedal(1, 'pink'), pedal(4, 'teal')], g['rig'])
    p, g = shown(G, False); check('hidden: none, and what would come back is said', g['rig']['pedals'] == [] and g['rigIfShown']['pedals'] == [pedal(4, 'cream'), pedal(2), pedal(1, 'pink'), pedal(4, 'teal')], g)
    p, g = shown(G, True)
    said, g = board(G)
    check('everything taken off, the Boost too: no pedals and no leads', said.get('ok') and g['rig']['board'] == '' and g['rig']['pedals'] == [] and g['rig']['boardKind'] == 'real', (said, g['rig']))
    lr.cmd(a='pedalLook', pedal=O, knobs='drive,tone', wait=0.4)
    said, g = board(G, T, 'boost', O)
    check('three put back, the Boost in the middle (left so for the quit)', said.get('ok') and g['rig']['board'] == 'nam_board_3' and g['rig']['pedals'] == [pedal(4, 'teal'), pedal(2), pedal(3, 'pink')], (said, g['rig']))

    say('        a saved player')
    P = add('Guitar'); known = [x['uid'] for x in lr.get('/state')['saved']]
    p, g = look(G, 'bass', '4x10', '2'); had = set(rigs())
    lr.cmd(a='removeMember', owner=G, save=True, wait=1.0); new = [x['uid'] for x in lr.get('/state')['saved'] if x['uid'] not in known]
    kept = ET.fromstring(open(lr.DATA + '/members.xml', encoding='utf-8').read())
    check('saved and gone: members.xml has the three words', len(new) == 1 and G not in rigs() and [l for _, l in with_looks(kept)] == [dict(ampHead='bass', ampCab='4x10', ampBoard='2')], with_looks(kept))
    back = []
    if len(new) == 1:
        lr.cmd(a='addSaved', uid=new[0], wait=1.0); settle(); back = [i for i in rigs() if i not in had or i == G]
    g = amp_of(back[0]) if back else {}
    check('brought back: the amp picture with them', bool(back) and chosen(g) == ('bass', '4x10', '2') and g['rig']['amp'] == ['nam_bass_4x10'], g)
    G = back[0] if back else G
    p = places(); check('a player who has just arrived has nothing chosen', chosen(amp_of(P, p)) == ('', '', ''), amp_of(P, p))
    root = saved()
    check('before the quit: the file has the choice on the one guitar', [l for _, l in with_looks(root) if l] == [dict(ampHead='bass', ampCab='4x10', ampBoard='2')], with_looks(root))
    lr.stop(); time.sleep(1.0)

    # one of the guitar's pedals is no longer on this Mac: its file and its line in the band's list of pedals are gone
    index = lr.DATA + '/Pedals/index.xml'; listed = ET.parse(index); gone = [e for e in listed.getroot().findall('Pedal') if e.get('id') == O]
    for e in gone: listed.getroot().remove(e)
    listed.write(index, encoding='UTF-8', xml_declaration=True)
    had_file = os.path.exists(lr.DATA + '/Pedals/' + O + '.nam')
    if had_file: os.remove(lr.DATA + '/Pedals/' + O + '.nam')

    say('\n== 3. a quit and a launch, with two made-up plugins that cannot be found')
    tree = ET.parse(lr.DATA + '/session.xml'); root = tree.getroot()
    made_up_plugin(member(root, P), 'Some Other Amp'); member(root, P).set('ampHead', 'purple'); member(root, P).set('ampCab', '4x12'); member(root, P).set('ampBoard', '9')
    made_up_plugin(member(root, B), 'Darkglass Ultimate (made up)')
    member(root, K).set('ampHead', 'dark'); member(root, K).set('ampCab', '4x12')
    tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
    start_when_free(); settle()
    r = rigs(); p = places(); g = amp_of(G, p)
    check('the band is back, the two made-up plugins named and failed', (r[P].get('plugin'), r[B].get('plugin')) == ('Some Other Amp', 'Darkglass Ultimate (made up)') and bool(r[P].get('error')) and bool(r[B].get('error')), (r[P].get('plugin'), r[P].get('error'), r[B].get('plugin'), r[B].get('error')))
    check('the guitar\'s amp picture came through the quit and the launch', chosen(g) == ('bass', '4x10', '2') and g['rig']['amp'] == ['nam_bass_4x10'] and g['rig']['boardKind'] == 'real', g)
    check('the pedal that was taken from this Mac before the launch was one of the band\'s, with its file', len(gone) == 1 and had_file, (len(gone), had_file))
    check('...and its pedals lie as they did, through the player\'s leaving and return, the quit and the launch; the one that is not on this Mac with the knobs its settings hold, in Cream, as the Pedals page draws it',
          g['rig']['board'] == 'nam_board_3' and g['rig']['pedals'] == [pedal(4, 'teal'), pedal(2), pedal(3, 'cream')], g['rig'])
    UP, UB = member(session(), P).get('uid') or '', member(session(), B).get('uid') or ''   # (what their picture-only pedals are drawn by)
    check('the two instruments with made-up plugins have their uids in the band\'s file', len(UP) > 8 and len(UB) > 8 and UP != UB, (UP, UB))
    check('nothing to undo after a launch', not p['canUndo'], p['undoName'])
    o = amp_of(P, p)
    check('a word this build does not know is read as not chosen, each part by itself (the cab kept)', chosen(o) == ('', '4x12', ''), o)
    check('...and on keys all of them', chosen(amp_of(K, p)) == ('', '', '') and amp_of(K, p)['rig'] == NOTHING, amp_of(K, p))
    check('any other plugin, failed to load: the amp stands, three pedals as a picture only, each in a paint of its own drawn by the instrument\'s uid',
          o['showsAmp'] and o['rig'] == R(['nam_plain_4x12'], 'nam_board_3', 'picture', seed=UP) and len(set(x['paint'] for x in o['rig']['pedals'])) == 3, o)
    p, o = look(P); check('nothing chosen: plain 2 x 12', o['rig'] == R(['nam_plain_2x12'], 'nam_board_3', 'picture', seed=UP), o)
    for n in ('1', '2', '3', '4'):
        p, o = look(P, '-', '-', n); check('%s pedal%s' % (n, '' if n == '1' else 's'), o['rig'] == R(['nam_plain_2x12'], 'nam_board_' + n, 'picture', seed=UP), o)
    p, o = look(P, '-', '-', 'none'); check('no pedals', o['rig'] == R(['nam_plain_2x12'], '', 'picture'), o)
    p = places('undomove'); o = amp_of(P, p); check('Undo: four again', chosen(o) == ('', '', '4') and o['rig']['board'] == 'nam_board_4', o)
    p, o = shown(P, False); check('No amp hides the board with it', o['rig'] == NOTHING and o['rigIfShown'] == R(['nam_plain_2x12'], 'nam_board_4', 'picture', seed=UP), o)
    p, o = shown(P, True); check('...and both are back', o['rig'] == R(['nam_plain_2x12'], 'nam_board_4', 'picture', seed=UP), o)

    b = amp_of(B)
    check('a plugin named as one of the three, nothing chosen: its look-alike, the generic amp behind it, its own board',
          b['showsAmp'] and chosen(b) == ('', '', '') and b['rig'] == R(['darkglass_2x10', 'nam_bass_4x10'], 'board_darkglass_b7k', 'own', 'plugin'), b)
    p, b = look(B, 'dark'); check('a head chosen wins over the look-alike: a generic amp and the picture-only board, in the bass\'s own paints', b['rig'] == R(['nam_dark_4x10'], 'nam_board_3', 'picture', 'plugin', seed=UB), b)
    p, b = look(B); check('following again: the look-alike and its board', b['rig'] == R(['darkglass_2x10', 'nam_bass_4x10'], 'board_darkglass_b7k', 'own', 'plugin'), b)
    p, b = look(B, '-', '-', 'none'); check('its board turned off', b['rig'] == R(['darkglass_2x10', 'nam_bass_4x10'], '', 'own', 'plugin'), b)
    p, b = shown(B, False)
    check('hidden: nothing, and what it would follow and show is still said',
          b['rig'] == R(follows='plugin') and b['rigIfShown'] == R(['darkglass_2x10', 'nam_bass_4x10'], '', 'own', 'plugin'), b)
    root = saved()
    check('the file after a save: the words that were not known are gone, the others as chosen',
          looks_in(member(root, K)) == {} and looks_in(member(root, P)) == dict(ampBoard='4') and looks_in(member(root, B)) == dict(ampBoard='none') and looks_in(member(root, G)) == dict(ampHead='bass', ampCab='4x10', ampBoard='2'), with_looks(root))
    check('...and No amp is where it always was', member(root, B).get('amp') == '3' and member(root, P).get('amp') == '0', (member(root, B).get('amp'), member(root, P).get('amp')))
    lr.stop(); time.sleep(1.0)

    say('\n== 4. files from before amp looks')
    lr.own_band(session=open(OLD_SESSION, encoding='utf-8').read()); shutil.copy(OLD_MEMBERS, lr.DATA + '/members.xml')
    start_when_free(); settle()
    p = places(); stringed = [i for i, r in rigs().items() if r.get('type') in ('Guitar', 'Bass')]
    check('the old band loads with nothing chosen on any guitar or bass', len(stringed) >= 3 and all(chosen(amp_of(i, p)) == ('', '', '') for i in stringed), [amp_of(i, p) for i in stringed])
    root = saved()
    check('...and is written back with none of the three attributes, its scene included', len(list(root.iter('Member'))) >= 8 and with_looks(root) == [], with_looks(root))
    had = set(rigs()); lr.cmd(a='addSaved', uid='fixture-rae', wait=1.0); settle(); new = [i for i in rigs() if i not in had]
    back = amp_of(new[0]) if new else {}
    UR = (member(saved(), new[0]).get('uid') or '') if new else ''
    check('a player saved before amp looks comes back with nothing chosen, their made-up plugin\'s amp plain', len(new) == 1 and chosen(back) == ('', '', '') and back['rig'] == R(['nam_plain_2x12'], 'nam_board_3', 'picture', seed=UR), (UR, back))
    if new:
        lr.cmd(a='saveMember', owner=new[0], wait=1.0)
        kept = ET.fromstring(open(lr.DATA + '/members.xml', encoding='utf-8').read())
        check('...and saved again: members.xml has none of the three attributes', len(list(kept.iter('Member'))) >= 3 and with_looks(kept) == [], with_looks(kept))
    lr.stop()

if __name__ == '__main__':
    only_tables = len(sys.argv) > 1 and sys.argv[1] == 'tables'
    try:
        tables()
        if not only_tables: engine()
    finally:
        lr.stop()
    say('\n%d ok, %d failed' % (count[0] - len(failures), len(failures)))
    for f in failures: say('  FAILED: ' + f)
    sys.exit(1 if failures else 0)
