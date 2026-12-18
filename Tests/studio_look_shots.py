# Pictures of the Studio for its look (owner, 2026-12-17: "redo the studio to be in the same new style as the stage";
# Design/10-player-tabs.md section 3, Source/StageLook.h). Checks nothing: the pictures are to be looked at.
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's is read)
# and a made-up song: audio tracks with clips of made-up tones, a MIDI track, a bus with a send, a marker. With the tests'
# own plugin cache (python3 Tests/lr.py scan-plugins) a track has Apple's AUDelay for the effect panel; without it that
# picture shows the panel with no effect. At 1440 x 900 and 1240 x 760: the arrange, a track chosen with the inspector,
# the Song mixer, the Editor, the browser, the Effects tab, the Studio's settings sheet, an empty song.
#   python3 Tests/studio_look_shots.py [picture folder]   (default Design/build/studio-look)
import json, math, os, shutil, struct, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/studio-look'
DRIVE = lr.WORK + '/drive-look'
os.makedirs(SHOTS, exist_ok=True)
SR = 48000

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
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('dump ' + f); return json.load(open(f))
def state(): return lr.get('/state')['studio']
def track(name): return next(t for t in state()['tracks'] if t['name'] == name)
def shot(name): run('wait 400', 'shot %s/%s.png' % (SHOTS, name)); print('shot', name); sys.stdout.flush()

def tone(path, freq, beats, level=0.5):
    """a made-up phrase: notes that start loud and die away, one per beat at 120 BPM"""
    w = wave.open(path, 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
    beat = SR // 2; frames = []
    for b in range(beats):
        f = freq * (1.0 + 0.25 * ((b * 3) % 4))
        a = level * (0.4 + 0.6 * ((b % 4) == 0))
        for i in range(beat):
            frames.append(struct.pack('<h', int(32767 * a * math.exp(-i / (beat * 0.25)) * math.sin(2 * math.pi * f * i / SR))))
    w.writeframes(b''.join(frames)); w.close()

real = lr.real_plugins_cached()
lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml', real_plugins=real)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    band = {m['name']: m['id'] for m in lr.get('/state')['members']}
    files = {}
    for name, f, beats in (('gtr', 196.0, 32), ('bass', 55.0, 32), ('drm', 90.0, 16), ('vox', 330.0, 12)):
        files[name] = lr.WORK + '/look-%s.wav' % name; tone(files[name], f, beats)

    lr.studio('new', name='Look song', wait=1.0)
    run('do tab studio', 'size 1440 900', 'wait 800')
    lr.studio('addTrack', name='Drums', kind='audio', source='wet', member=band['Mason'], wait=0.3)
    lr.studio('addTrack', name='Bass', kind='audio', source='wet', member=band['John'], wait=0.3)
    lr.studio('addTrack', name='Guitar', kind='audio', source='wet', member=band['Yash'], wait=0.3)
    lr.studio('addTrack', name='Vocal', kind='audio', source='wet', member=band['Lee'], wait=0.3)
    lr.studio('addTrack', name='Keys', kind='midi', member=band['Ana'], wait=0.3)
    lr.studio('addClip', track=track('Drums')['id'], file=files['drm'], start=0, length=SR * 8, offset=0, wait=0.5)
    lr.studio('addClip', track=track('Drums')['id'], file=files['drm'], start=SR * 8, length=SR * 8, offset=0, wait=0.5)
    lr.studio('addClip', track=track('Bass')['id'], file=files['bass'], start=0, length=SR * 16, offset=0, wait=0.5)
    lr.studio('addClip', track=track('Guitar')['id'], file=files['gtr'], start=SR * 4, length=SR * 12, offset=0, wait=0.5)
    lr.studio('addClip', track=track('Vocal')['id'], file=files['vox'], start=SR * 8, length=SR * 6, offset=0, wait=0.5)
    lr.studio('addMidiClip', track=track('Keys')['id'], start=0, length=SR * 8,
              notes=[{'t': i * SR // 2, 'len': SR // 3, 'note': 60 + (i * 5) % 12, 'vel': 70 + (i * 13) % 50} for i in range(16)], wait=0.5)
    lr.studio('addBus', name='Room verb', wait=0.4)
    bus = next(t for t in state()['tracks'] if t['name'] == 'Room verb')
    lr.studio('send', track=track('Vocal')['id'], bus=bus['id'], db=-12, on=True, wait=0.4)
    if real: lr.studio('addEffect', track=track('Guitar')['id'], plugin='AUDelay', wait=1.0)
    run('do marker %d Chorus' % (SR * 8), 'wait 200')

    for w, h in ((1440, 900), (1240, 760)):
        s = '%d' % w
        run('size %d %d' % (w, h), 'do zone close', 'do panel inspector off', 'do panel browser off', 'do deselect', 'do fit', 'wait 600')
        shot('01-arrange-' + s)
        clip = track('Guitar')['clips'][0]['id']
        run('do select %d' % clip, 'do panel inspector on', 'wait 600')
        shot('02-inspector-' + s)
        run('do panel inspector off', 'do zone mixer', 'wait 600')
        shot('03-mixer-' + s)
        midi = track('Keys')['clips'][0]['id']
        run('do piano %d' % midi, 'wait 600', 'key cmd + a', 'wait 300')
        shot('04-editor-' + s)
        run('do deselect', 'do zone close', 'do panel browser on', 'wait 600')
        shot('05-browser-' + s)
        run('do panel browser off', 'do zone effects', 'wait 400')
        fx = (track('Guitar').get('effects') or [])
        if fx: run('do effects open %d %d' % (track('Guitar')['id'], fx[0]['id']), 'wait 1200')
        shot('06-effects-' + s)
        run('do zone close', 'do settings', 'wait 600')
        shot('07-settings-' + s)
        run('do close', 'do export', 'wait 600')
        shot('08-export-' + s)
        run('do close', 'wait 300')

    lr.studio('new', name='Empty song', wait=1.0)
    run('do tab studio', 'size 1440 900', 'wait 800'); shot('09-empty-1440')
    run('size 1240 760', 'wait 600'); shot('09-empty-1240')
    # the Stage at the same sizes, so the top bar can be compared (it must not change between the tabs)
    run('do tab stage', 'size 1440 900', 'wait 800'); shot('10-stage-1440')
    run('size 1240 760', 'wait 600'); shot('10-stage-1240')
finally:
    lr.stop()
print('pictures in', SHOTS)
