# What the two rooms' pictures cost together (Design/03-stage.md revision T9; docs/stage-photoreal-plan.md 10.3): the live
# room with a band of eight in it and the equipment room with one player's gear, at the picture a 1440 x 900 Retina
# window gives the room (2880 x 1398), at a MacBook Air's largest setting (1710 x 1112 points: 3420 x 1822, the same
# 201 points of the window's height not the room's) and at a 5K screen's (5120 x 2478). The budgets are 180 MB and
# 250 MB over the app without either room, at the highest point; the Air's largest setting has no budget of its own
# (the design names none), its figure is printed. Every size must be level after twenty more visits to each room.
# (The first was 150 MB until 2026-12-11: the two rooms on the real pictures peak at 159 MB, see plan 10.3.) Only one room's pictures are decoded at a time (Source/StageArt.h, TWO ROOMS): this measures
# what that leaves, with no window involved (`do engine rooms ...`, stage::measureRooms), in a fresh test copy per size
# so that one size's freed memory does not hide the next one's.
#   python3 Tests/stage_rooms.py [live catalogue] [equipment catalogue] [--runs N] [--made-up] [--size W H]
# --made-up: the made-up band of eight on the built-in amp (Tests/stage_reference.py's), needing no plugin of this
# computer's; the default on Windows, where the two real picture sets (Assets/stage) are the default catalogues too (the
# stand-ins need sips and links), and where the sizes are 1920 x 880 (a common PC's window: it must cost less than the
# 2880 row), the table's three and this desktop's own maximised window (docs/windows-port-plan.md 2.3.1, point 5).
# Windows also prints, per step, the private commit, its peak and the graphics card's memory (DXGI), and holds the
# level rule to the commit too. --size W H: that size alone.
# With no catalogues given it makes two STAND-INS from the earlier room's pictures (Assets/stage/catalogue): the app's
# eight places and the equipment room's spots laid over that room's spots, with the new safe frame (3840 x 1820) and a
# 75% plate. The pictures are the wrong ones, their sizes are the right ones: a stand-in's figures are of memory, not
# of how anything looks. Give the stage-artist's two folders when they exist.
# Silent test copy with its own data folder (Tests/lr.py); never the real app. One copy at a time: it waits for another.
import functools, json, os, shutil, statistics, subprocess, sys, time
print = functools.partial(print, flush=True)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import stage_leads as L
from stage_reference import made_up_eight

RUNS = 2
if '--runs' in sys.argv:
    i = sys.argv.index('--runs'); RUNS = int(sys.argv[i + 1]); del sys.argv[i:i + 2]
MADE_UP = lr.WIN or '--made-up' in sys.argv
if '--made-up' in sys.argv: sys.argv.remove('--made-up')
SIZES = [(2880, 1398, 180, 'a 1440 x 900 Retina window'), (3420, 1822, None, 'a MacBook Air at its largest setting (1710 x 1112)'),
         (5120, 2478, 250, 'a 5K screen')]
if lr.WIN:   # (the common PC first: it must cost less than the 2880 row; and this desktop's maximised window, 3440 x 1440 at 100 %)
    SIZES = [(1920, 880, None, 'a common PC (1920 x 1080 at 100%)')] + SIZES + [(3440, 1075, None, 'this desktop maximised (3440 x 1440 at 100%: a room of 3440 x 1075)')]
if '--size' in sys.argv:
    i = sys.argv.index('--size'); SIZES = [(int(sys.argv[i + 1]), int(sys.argv[i + 2]), None, 'the size asked')]; del sys.argv[i:i + 3]
OLD = lr.REPO + '/Assets/stage/catalogue'
OUT = L.DRIVE + '/rooms.json'
check = L.check

def standins():
    """two catalogues of the right sizes from the earlier room's pictures; returns their folders"""
    old = json.load(open(OLD + '/stage.json'))
    stations, prefer = L.app_table()
    live, eq = lr.WORK + '/standin-live', lr.WORK + '/standin-equipment'
    for d in (live, eq): shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    plate75 = lr.WORK + '/standin-plate@75.png'
    if not os.path.exists(plate75):
        subprocess.run(['sips', '-z', '2700', '4500', OLD + '/plate.png', '--out', plate75], capture_output=True, check=True)
    for d in (live, eq):
        os.symlink(OLD + '/plate.png', d + '/plate.png'); os.symlink(plate75, d + '/plate@75.png')
    plate = {'png': 'plate.png', 'smaller': [{'png': 'plate@75.png', 'scale': 0.75}]}
    safe = [1080, 914, 3840, 1820]
    stand_in = dict(old.get('standIn', {}))
    stand_in.update({'darkglass_2x10': ['darkglass_2x10_b7k'], 'darkglass_8x10': ['darkglass_8x10_b7k']})

    # the live room: each of the app's places over one of the earlier room's, one stand each
    over = {'l2': ['s3.amp', 's3.standA', 's3.mic'], 'l1': ['s1.amp', 's1.standA', 's1.mic'], 'l3': ['s5.amp', 's5.standA', 's5.mic'],
            'd1': ['d1.kit', 'd1.mic'], 'r3': ['s6.amp', 's6.standA', 's6.mic'], 'r1': ['s2.amp', 's2.standA', 's2.mic', 'k1.keys'],
            'r4': ['k2.keys', 'k2.mic'], 'r2': ['s4.amp', 's4.standA', 's4.mic']}
    old_spots = {s['id']: s for s in old['spots']}
    old_places = {s['id']: s for s in old['stations']}
    os.symlink(OLD + '/layers', live + '/layers')
    if os.path.isdir(OLD + '/floor'): os.symlink(OLD + '/floor', live + '/floor')
    doc = {'master': old['master'], 'safe': safe, 'plate': plate, 'prefer': prefer, 'standIn': stand_in, 'stations': [], 'spots': [], 'layers': {}}
    for sid, name, art in stations:
        was = old_places[over[sid][0].split('.')[0]]
        doc['stations'].append({'id': sid, 'name': name, 'art': art, 'tagAnchor': was['tagAnchor'], 'tagWidth': was.get('tagWidth', 120), 'floor': was.get('floor')})
        for spot in over[sid]:
            doc['spots'].append({'id': spot, 'station': sid, 'kind': old_spots[spot]['kind'], 'order': old_spots[spot]['order']})
            doc['layers'][spot] = old['layers'][spot]
    json.dump(doc, open(live + '/stage.json', 'w'))

    # the equipment room: its ten spots less the two the earlier room has nothing for (no board, no leads)
    front = {'eq.amp': 's3.amp', 'eq.stand': 's3.standA', 'eq.stand2': 's4.standA', 'eq.stand3': 's4.standB', 'eq.mic': 'v3.mic', 'eq.mic2': 's3.mic',
             'eq.kit': 'd1.kit', 'eq.keys': 'k1.keys'}
    os.makedirs(eq + '/layers')
    doc = {'master': old['master'], 'safe': safe, 'plate': plate, 'standIn': stand_in, 'stations': [{'id': 'eq', 'name': 'Equipment room'}], 'spots': [], 'layers': {}}
    for spot, was in front.items():
        os.symlink(OLD + '/layers/' + was, eq + '/layers/' + spot)
        doc['spots'].append({'id': spot, 'station': 'eq', 'kind': old_spots[was]['kind'], 'order': old_spots[was]['order']})
        doc['layers'][spot] = old['layers'][was]
    json.dump(doc, open(eq + '/stage.json', 'w'))
    return live, eq

def band():
    """eight players, the amp plugins loaded where this Mac has them; returns the player whose gear the equipment room shows"""
    first, _ = L.add('Guitar', 'Tone King')
    L.attach(first, 'Guitar', acoustic=True)
    lr.cmd(a='attach', owner=first, type='Vocals', wait=0.6)
    L.add('Bass', 'Darkglass'); L.add('Drums'); L.add('Keys'); L.add('Vocals'); L.add('Guitar', 'Nolly'); L.add('Vocals'); L.add('Guitar', acoustic=True)
    return first

def one(live, eq, w, h):
    for _ in range(240):   # (another check's copy is waited for, never stopped; and its data folder is not touched meanwhile)
        if not lr.running_test_copies(): break
        time.sleep(5)
    shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
    lr.plugins_into(lr.DATA, real=not MADE_UP)   # (the tests' own scan of this Mac's plugins; skipped without it)
    shutil.rmtree(L.DRIVE, ignore_errors=True); os.makedirs(L.DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = L.DRIVE
    os.environ['LIVEROOM_NO_STAGE_ART'] = '1'   # (the window's own room is the plain room, with no pictures: only the two measured here hold them)
    lr.start(wait_for_kit=False)
    try:
        time.sleep(2)
        player = made_up_eight() if MADE_UP else band()
        time.sleep(3)
        if os.path.exists(OUT): os.remove(OUT)
        if not L.run('do engine rooms %s %s %d %d %d %s' % (live, eq, w, h, player, OUT), timeout=240): return None
        return json.load(open(OUT))['steps']
    finally:
        lr.stop()
        os.environ.pop('LIVEROOM_NO_STAGE_ART', None)

if __name__ == '__main__':
    if len(sys.argv) >= 3: live, eq, what = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), 'the catalogues given'
    elif lr.WIN: live, eq, what = OLD, lr.REPO + '/Assets/stage/equipment', 'the two picture sets in Assets/stage'
    elif os.path.isdir(OLD + '/layers'): (live, eq), what = standins(), 'STAND-INS made of the earlier room\'s pictures'
    else:
        print('nothing to run on: no catalogues given, and the earlier room\'s pictures are gone'); sys.exit(0)
    print('-- %s; %d runs a size; %s' % (what, RUNS, 'the made-up band of eight on the built-in amp' if MADE_UP else 'the band with this Mac\'s amp plugins'))
    for w, h, budget, name in SIZES:
        runs = [r for r in (one(live, eq, w, h) for _ in range(RUNS)) if r]
        if not runs:
            check('%s: the two rooms were measured' % name, False); continue
        print('-- %s, the room\'s picture %d x %d' % (name, w, h))
        for n, steps in enumerate(runs):
            for s in steps:
                held = ''
                if 'pictureMB' in s:
                    held = '   (%s%d pieces, %d missing, %.0f ms, plate %.0f ms; picture %.1f, plate %.1f, decoded %.1f, at this size %.1f, outlines %.1f, masks %.1f MB)' \
                           % ('made %d x %d, ' % (s['w'], s['h']) if 'w' in s else '', s['pieces'], s['missing'], s['ms'], s['plateMs'], s['pictureMB'], s['plateMB'], s['decodedMB'], s['scaledMB'], s['outlineMB'], s['maskMB'])
                windows = ('   commit %+7.1f MB (peak %.0f), card %.0f MB' % (s['commitOverStartMB'], s['peakCommitMB'], s['cardMB'])) if 'commitMB' in s else ''
                print('   run %d  %-58s %+7.1f MB%s%s' % (n + 1, s['step'], s['overStartMB'], windows, held if n == 0 else ''))
        def middle(step): return statistics.median(next(s['overStartMB'] for s in steps if s['step'] == step) for steps in runs)
        in_use = max(middle(s) for s in ('the equipment room built, the live room resting', 'the live room built again, the equipment room resting',
                                         'after five more visits to each', 'after twenty-five more visits to each'))
        grew = middle('after twenty-five more visits to each') - middle('after five more visits to each')
        print('   middle of %d: one room at work and the other resting, at most %+.1f MB; both resting %+.1f MB; both closed %+.1f MB'
              % (len(runs), in_use, middle('both resting'), middle('both closed')))
        if budget is None: print('      %s: no budget of its own; %.0f MB over the app without the rooms' % (name, in_use))
        else: check('%s: both rooms within %d MB of the app without them (%.0f MB)' % (name, budget, in_use), in_use <= budget)
        check('%s: level by the fifth visit (twenty more visits to each room added %+.1f MB; 15 is allowed)' % (name, grew), grew <= 15)
        if 'commitMB' in runs[0][0]:   # (Windows: growth is judged on the commit too, which Windows cannot trim)
            def middle_commit(step): return statistics.median(next(s['commitOverStartMB'] for s in steps if s['step'] == step) for steps in runs)
            grew_commit = middle_commit('after twenty-five more visits to each') - middle_commit('after five more visits to each')
            peak = max(s['peakCommitMB'] for steps in runs for s in steps)
            print('      private commit: one room at work, at most %+.1f MB; both closed %+.1f MB; the highest commit of the copy %.0f MB'
                  % (max(middle_commit(s) for s in ('the equipment room built, the live room resting', 'the live room built again, the equipment room resting',
                                                    'after five more visits to each', 'after twenty-five more visits to each')), middle_commit('both closed'), peak))
            check('%s: the commit level by the fifth visit too (%+.1f MB; 15 is allowed)' % (name, grew_commit), grew_commit <= 15)
        check('%s: every picture the layouts asked for was there' % name, all(s.get('missing', 0) == 0 for steps in runs for s in steps))
    print('%d checks, %d failed' % (L.count[0], len(L.failures)))
    sys.exit(1 if L.failures else 0)
