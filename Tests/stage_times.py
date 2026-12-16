# How long the live room takes in its window (docs/windows-port-plan.md 2.3.1 point 5, the times of the bars table):
# the made-up band of eight on the built-in amp (Tests/stage_reference.py's), at a window whose room is each size asked
# (and maximised), the frame's own figures for
#   - the first picture with nothing kept (the room back from rest: `ms` and, of that, the plate, `baseMs`),
#   - a change of band at the same size (one player added),
#   - the same band again (`room again`),
#   - the room's paint (`room paint 50`): the first paint of a new frame and the middle and worst of 50 repaints,
# each the middle of --runs tries in one copy (default 5). No sound, no window but the copy's own.
#   python Tests/stage_times.py [--runs N] [--rooms W1xH1,W2xH2,...] [--maximise]
# Silent test copy with its own data folder (Tests/lr.py); never the real app.
import functools, json, os, shutil, statistics, sys, time
print = functools.partial(print, flush=True)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import stage_leads as L
from stage_reference import made_up_eight

def option(name, default):
    if name not in sys.argv: return default
    i = sys.argv.index(name); v = sys.argv[i + 1]; del sys.argv[i:i + 2]; return v
RUNS = int(option('--runs', '5'))
ROOMS = [tuple(int(v) for v in r.split('x')) for r in option('--rooms', '1920x880,2880x1398').split(',')]
MAXIMISE = '--maximise' in sys.argv or len(sys.argv) == 1
check = L.check

def dump():
    f = L.DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    L.run('do stagetab dump ' + f)
    return json.load(open(f))

def frame_after(line, old_ms=None, timeout=30.0):
    """runs the line, waits for a new frame that is current; its figures"""
    before = dump().get('roomView', {}).get('frame', {})
    L.run(line)
    end = time.time() + timeout
    while time.time() < end:
        time.sleep(0.15)
        d = dump(); rv = d.get('roomView', {}); f = rv.get('frame', {})
        if not rv.get('busy') and f.get('current') and (f.get('ms'), f.get('baseMs')) != (before.get('ms'), before.get('baseMs')): return f, d
    return {}, dump()

def paint():
    pf = L.DRIVE + '/paint.json'
    if os.path.exists(pf): os.remove(pf)
    L.run('do stagetab room paint 50 ' + pf)
    for _ in range(300):
        if os.path.exists(pf): time.sleep(0.1); return json.load(open(pf))
        time.sleep(0.1)
    return None

def window_for(room, d, content):
    """the window's contents that give the room that size: what the window has around the room now, added"""
    r = d['room']
    return room[0] + (content[0] - r['w']), room[1] + (content[1] - r['h'])

def measure(name):
    rows = {'first': [], 'plate': [], 'change': [], 'again': [], 'firstPaint': [], 'paint': [], 'worstPaint': []}
    d = dump(); size = (d['roomView']['frame']['w'], d['roomView']['frame']['h'])
    for k in range(RUNS):
        # back from rest: the room lets go of all but its last frame, then the same band is asked for again
        L.run('do stagetab room rest', 'wait 600')
        f, _ = frame_after('do stagetab room again')
        rows['first'].append(f.get('ms', 0)); rows['plate'].append(f.get('baseMs', 0))
        f, _ = frame_after('do stagetab room again')
        rows['again'].append(f.get('ms', 0))
        # a change of band at the same size: the last player added leaves and a singer comes in (the band of eight
        # fills every place, so a ninth would not stand in the room): each is one composite of a band one player apart
        lr.cmd(a='removeMember', owner=L.members()[-1]['id'], wait=0.0)
        f, _ = frame_after('wait 10')
        rows['change'].append(f.get('ms', 0))
        lr.cmd(a='addMember', type='Vocals', wait=0.0)
        f, _ = frame_after('wait 10')
        rows['change'].append(f.get('ms', 0))
        p = paint()
        if p: rows['firstPaint'].append(p['firstMs']); rows['paint'].append(p['middleMs']); rows['worstPaint'].append(p['worstMs'])
    mid = {k: (statistics.median(v) if v else None) for k, v in rows.items()}
    print('-- %s: picture %d x %d; back from rest %.0f ms (plate %.0f ms); the same band again %.0f ms; one player added %.0f ms; paint: first of a new frame %.2f ms, middle %.2f ms, worst %.2f ms'
          % (name, size[0], size[1], mid['first'] or 0, mid['plate'] or 0, mid['again'] or 0, mid['change'] or 0, mid['firstPaint'] or 0, mid['paint'] or 0, max(rows['worstPaint'] or [0])))
    print('      each run: back from rest %s; plate %s; again %s; one added %s' % tuple(['/'.join('%.0f' % v for v in rows[k]) for k in ('first', 'plate', 'again', 'change')]))
    return size, mid

if __name__ == '__main__':
    shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
    lr.plugins_into(lr.DATA)
    shutil.rmtree(L.DRIVE, ignore_errors=True); os.makedirs(L.DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = L.DRIVE
    for k in ('LIVEROOM_NO_STAGE_ART', 'LIVEROOM_STAGE_ART'): os.environ.pop(k, None)
    lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
    try:
        time.sleep(2)
        L.run('do tab stage', 'wait 600')
        made_up_eight()
        L.run('do stagetab select none', 'do stagetab quiet', 'wait 2000')
        content = (1440, 900)
        for room in ROOMS:
            d = dump()
            content = window_for(room, d, content)
            L.run('size %d %d' % content, 'wait 2500')
            d = dump()
            print('   asked a room of %d x %d: the room is %d x %d' % (room[0], room[1], d['room']['w'], d['room']['h']))
            measure('room %d x %d' % room)
        if MAXIMISE:
            L.run('maximise', 'wait 2500')
            measure('maximised')
    finally:
        lr.stop()
