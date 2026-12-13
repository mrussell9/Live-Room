# The Studio tab at 1240 x 760 with a real song in it (the type is one point larger everywhere, owner's review 2026-12-08): several
# tracks (audio, in a folder, a bus), clips with names, a marker, a band take, the mixer pane, the settings sheet. A picture of each
# goes to the folder given (default: Design/build/studio-fit), to be looked at: a script cannot say a word is cut. What it does check:
# the tracks and clips are there, and the app answers and shows the Studio with them. Silent test copy with the made-up band of
# Tests/fixtures/stage_old_session.xml, nothing is played.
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

# the made-up band (nothing of the real band's session is read): it has no kit to wait for, and every player is muted
fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml'); start(wait_for_kit=False, args=('--size', '1240', '760'))
for m in get('/state')['members']:
    for r in m['rig']: cmd(a='mute', id=r['id'], on=True)
studio('new', name='Fit %d' % (time.time() % 100000), wait=1.0)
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
    # the ruler (QA 2026-12-08: a marker name ran into a bar number, "name5..."): no two of its words overlap
    def ruler_words():
        f = SHOTS + '/ruler.json'
        if os.path.exists(f): os.remove(f)
        run('rulertext %s\n' % f)
        for _ in range(30):
            if os.path.exists(f): return json.load(open(f))
            time.sleep(0.1)
        return []
    def overlap(a, b): return a['x'] < b['x'] + b['w'] and b['x'] < a['x'] + a['w'] and a['y'] < b['y'] + b['h'] and b['y'] < a['y'] + a['h']
    for zoom in ('fit', 'in', 'out'):
        if zoom == 'in': run('do zoom 400\nwait 400\n')
        if zoom == 'out': run('do zoom 30\nwait 400\n')
        words = ruler_words()
        hits = [(a['text'], b['text']) for i, a in enumerate(words) for b in words[i + 1:] if overlap(a, b)]
        print('    ruler (%s): %s' % (zoom, [(w['text'], w['x'], w['w']) for w in words][:14]))
        check('the ruler (%s): bar numbers and marker names are drawn and none overlaps another' % zoom, words and any(w['text'] in ('Verse one', 'A long marker name here') for w in words) and not hits, hits)
    run('do fit\nwait 400\n')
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
