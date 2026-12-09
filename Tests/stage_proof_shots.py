# The photoreal Stage's proof step (docs/stage-photoreal-plan.md, section 5): a silent test copy with
# LIVEROOM_STAGE_ART pointing at a folder written by art/render_stage.py (and art/stage_composite.py), and an empty
# band, so the room shows only the rendered plate, shadows and gear. Takes pictures at 1240 x 760, 1440 x 900 and
# 1920 x 1080: as it opens, with the pointer over the guitar in spot A (hover outline) and after a click on a stand's
# foot in spot B (selection outline). Reports the composite time the copy measured and its memory.
#   python3 Tests/stage_proof_shots.py [proof folder]       default build-art/proof/full
# Pictures go to <proof folder>/app/. Silent test copy with its own data folder (Tests/lr.py); never the real app.
import json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

ART = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/build-art/proof/full')
OUT = ART + '/app'
DRIVE = lr.WORK + '/drive'
os.makedirs(OUT, exist_ok=True)
stage = json.load(open(ART + '/stage.json'))
probes = json.load(open(ART + '/report.json'))['probes']
MW, MH = stage['master']

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read()
            if text.strip() != 'ok': print('driver:', text.strip())
            return text.strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def dump():
    f = DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f)
    return json.load(open(f))

def to_window(room, p):
    """a master-pixel point to window coordinates, by RoomComponent::imageArea's rule (covers the room, bottom-anchored, 2:1)"""
    w, h = room['w'], room['h']
    height = max(h, w / 2.0)
    x0, y0 = room['x'] + (w - height * 2.0) / 2.0, room['y'] + h - height
    return x0 + p[0] * height * 2.0 / MW, y0 + p[1] * height / MH

# an empty band in its own data folder (the plugin list only, so nothing is scanned)
shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
if os.path.exists(lr.REAL + '/plugins.xml'): shutil.copy(lr.REAL + '/plugins.xml', lr.DATA + '/plugins.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ['LIVEROOM_STAGE_ART'] = ART
if os.path.exists(ART + '/app-timing.txt'): os.remove(ART + '/app-timing.txt')

pid = lr.start(wait_for_kit=False, args=('--size', '1240', '760'))
print('test copy', pid)
try:
    time.sleep(2)
    run('do tab stage', 'wait 800')
    for w, h in ((1240, 760), (1440, 900), (1920, 1080)):
        run('do stagetab windowsize %d %d' % (w, h), 'wait 800', 'do stagetab select none', 'wait 300')
        d = dump()
        room = d['room']
        print('%dx%d: room %s' % (w, h, room))
        # (a click and the pointer on bare floor, front centre: no selection or hover left from the size before; the
        # driver's moves go to the component under the point, so "move 5 5" would never tell the room the pointer left)
        ex, ey = to_window(room, (MW * 0.5, MH * 0.94))
        run('mouse window down %.1f %.1f' % (ex, ey), 'mouse window up %.1f %.1f' % (ex, ey), 'mouse window move %.1f %.1f' % (ex, ey), 'wait 300',
            'shot %s/proof-%d.png' % (OUT, w))
        bx, by, bw, bh = stage['layers']['A.stand']['strat']['box']
        gx, gy = to_window(room, (bx + bw * 0.5, by + bh * 0.62))   # the guitar's body
        run('mouse window move %.1f %.1f' % (gx, gy), 'wait 300', 'shot %s/proof-%d-hover.png' % (OUT, w))
        fx, fy = to_window(room, probes['B.stand/strat'])
        run('mouse window down %.1f %.1f' % (fx, fy), 'mouse window up %.1f %.1f' % (fx, fy), 'mouse window move %.1f %.1f' % (ex, ey), 'wait 300',
            'shot %s/proof-%d-click-foot.png' % (OUT, w))
        print('   hover at (%.0f, %.0f), click on the foot at (%.0f, %.0f)' % (gx, gy, fx, fy))
        shots = [open('%s/proof-%d%s.png' % (OUT, w, k), 'rb').read() for k in ('', '-hover', '-click-foot')]
        print('   ' + ('ok   ' if shots[0] != shots[1] != shots[2] != shots[0] else 'FAIL ') + 'the hover and the click each change the picture')
    rss = subprocess.run(['ps', '-o', 'rss=', '-p', str(pid)], capture_output=True, text=True).stdout.strip()
    print('memory (RSS): %.0f MB' % (int(rss) / 1024.0))
    print(open(ART + '/app-timing.txt').read())
finally:
    lr.stop()
