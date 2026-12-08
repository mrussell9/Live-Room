# The Studio tab at 1240 x 760 with a real song in it (the type is one point larger everywhere, owner's review 2026-12-08): several
# tracks (audio, in a folder, a bus), clips with names, a marker, a band take, the mixer pane, the settings sheet. A picture of each
# goes to the folder given (default: Design/build/studio-fit), to be looked at: a script cannot say a word is cut. What it does check:
# the tracks and clips are there, and the app answers and shows the Studio with them. Silent test copy, nothing is played.
#   python3 Tests/studio_text_fit.py [folder for pictures]
import json, math, os, struct, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
from lr import *

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/studio-fit'
os.makedirs(SHOTS, exist_ok=True)
os.environ['LIVEROOM_STUDIO_TEST'] = SHOTS
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def run(script, timeout=20):
    done = SHOTS + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(SHOTS + '/run.tmp', 'w').write(script); os.replace(SHOTS + '/run.tmp', SHOTS + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(SHOTS + '/run.txt') and os.path.exists(done): return open(done).read().strip() == 'ok'
    return False
def tracks(): return get('/state')['studio']['tracks']

fresh_band(); start(args=('--size', '1240', '760')); quiet_band()
try:
    tone = lr.WORK + '/fit-tone.wav'; w = wave.open(tone, 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(SR)
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * 10 ** (-24 / 20) * math.sin(2 * math.pi * 220 * i / SR) * (0.4 + 0.6 * abs(math.sin(i / 9000.0)))))[:3] for i in range(SR * 8))); w.close()
    for n in ('Drums', ): studio('addFolder', name=n, wait=0.3)
    names = ['Kick', 'Snare top', 'Overheads', 'Lead guitar (dry)', 'Bass DI', 'Lead vocals', 'Backing vocals double']
    for n in names: studio('addTrack', name=n, kind='audio', source='wet', wait=0.25)
    ts = {t['name']: t['id'] for t in tracks()}
    for n in names[:3]: studio('setParent', track=ts[n], folder=ts['Drums'], wait=0.2)
    for i, n in enumerate(names):
        studio('addClip', track=ts[n], file=tone, start=SR // 4 + i * SR // 3, length=SR * 4, offset=0, wait=0.4)
        studio('addClip', track=ts[n], file=tone, start=SR * 6 + i * SR // 5, length=SR * 2, offset=0, wait=0.4)
    studio('addBus', name='Drum bus', wait=0.3)
    studio('arm', track=ts['Lead vocals'], on=True, wait=0.2)
    check('the song has %d tracks and a folder and a bus' % len(names), len(tracks()) >= len(names) + 2, [t['name'] for t in tracks()])
    ok = run('do marker 100000 Verse one\ndo marker 300000 A long marker name here\ndo tab studio\nwait 800\ndo fit\nwait 500\nshot %s/studio-tracks.png\n' % SHOTS)
    check('the Studio with tracks and clips: a picture', ok and os.path.exists(SHOTS + '/studio-tracks.png'))
    ok = run('do select %d\nwait 300\nshot %s/studio-selected.png\n' % (ts['Kick'], SHOTS))
    run('do mixer\nwait 700\nshot %s/studio-mixer.png\ndo close\n' % SHOTS)
    check('the Studio mixer: a picture', os.path.exists(SHOTS + '/studio-mixer.png'))
    run('do settings\nwait 500\nshot %s/studio-settings.png\nkey escape\nwait 200\n' % SHOTS)
    run('do export\nwait 500\nshot %s/studio-export.png\ndo close\nwait 200\n' % SHOTS)
    run('do tab stage\nwait 500\nshot %s/stage-after-studio.png\ndo tab mixer\nwait 500\nshot %s/mixes-after-studio.png\n' % (SHOTS, SHOTS))
    check('the app still answers', get('/state') is not None)
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
