# The Studio's inspector (step V7 of docs/stage4-plan.md; Design/05-studio.md section 9): readings about the chosen track.
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (Mason, Yash, John, Ana...; nothing
# of the real band's session is read, only its plugin list and audio device, as lr.fixture_band does). A made-up tone
# stands in for Yash's and John's inputs; one band take is recorded with Yash at -3 dB and a little left, John at -60 dB
# (the bottom of the fader: the song keeps -144 dB, its floor, as the level his wet track took). Then, with the inspector
# open and a clip chosen on each track in turn:
#   - Yash's wet track: plate, take, the ways it was kept (wet playing, dry muted), where it comes from (Yash, input,
#     sound), in the song (level, pan, effects, plays into, a send to a bus), "Recorded at Yash's Main mix level, -3.0 dB",
#     colour, the clip;
#   - John's wet track: "Recorded at John's Main mix level, off" and nothing anywhere reading "-144";
#   - Yash's dry track: no "Recorded at" row (a dry track took no level);
#   - nothing chosen: the empty state;
#   - no button the view has not given a link for (Song mixer, Effects, Open on the Stage come from the view);
#   - Hear dry / Hear wet and "doubled" are not drawn (steps M4 and M3 are not built).
# Pictures at 1440 x 900 and 1240 x 660 go to Design/build/stage4/ to be looked at.
#   python3 Tests/studio_inspector.py
import json, os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = lr.REPO + '/Design/build/stage4'
DRIVE = lr.WORK + '/drive-inspector'
os.makedirs(SHOTS, exist_ok=True)
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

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

def view():
    f = DRIVE + '/view.json'
    if os.path.exists(f): os.remove(f)
    run('dump ' + f); return json.load(open(f))
def inspector():
    v = view().get('frame') or {}   # (the frame describes itself: step V1)
    return v.get('inspectorShell') or {}, v

def studio(): return lr.get('/state')['studio']
def tracks(): return studio()['tracks']
def members(): return lr.get('/state')['members']

def dB(number): return number + '\u00a0dB'   # (the inspector keeps a number and its unit on one line)
def words(ins):
    """every line the inspector shows, as text"""
    return [(l['section'], l['left'], l['right']) for l in ins.get('lines', []) if l.get('shown')]
def has(ins, text): return any(text in (l + ' ' + r) for _, l, r in words(ins))
def choose(clip):
    run('do select %d' % clip, 'wait 300')
    return inspector()

lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml')
import shutil
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    band = {m['name']: m['id'] for m in members()}
    check('the made-up band is in the copy (Yash, John)', 'Yash' in band and 'John' in band, sorted(band))
    YASH, JOHN = band['Yash'], band['John']

    # a song, and one band take of Yash and John playing a made-up tone
    lr.studio('new', name='Inspector %d' % (time.time() % 100000), wait=1.0)
    lr.studio('countIn', bars=0)
    for who in (YASH, JOHN):
        lr.cmd(a='input', id=who, ch=0, wait=0.2)
        lr.studio('signal', member=who, mode='sine', level=0.05, frequency=440, period=1, delay=0, wait=0.2)
    lr.cmd(a='volume', id=YASH, db=-3, wait=0.2)
    run('do engine pan %d -0.3' % YASH)
    lr.cmd(a='volume', id=JOHN, db=-60, wait=0.3)
    before = len(studio()['bandTakes'])
    lr.studio('recordBand', wait=1.5)
    lr.studio('stop', wait=1.2)
    check('one band take was recorded', len(studio()['bandTakes']) == before + 1, studio().get('message'))

    f = DRIVE + '/engine.json'
    run('do engine dump ' + f)
    uid = {c['id']: c['uid'] for c in json.load(open(f))['channels']}
    def track_of(who, source):
        return next((t for t in tracks() if t['kind'] == 'audio' and t['source'] == source and t['member'] == uid.get(who)), None)
    yw, yd, jw = track_of(YASH, 'wet'), track_of(YASH, 'dry'), track_of(JOHN, 'wet')
    check('Yash has a wet and a dry track, John a wet one, each with a clip',
          all(t is not None and t['clips'] for t in (yw, yd, jw)), [(t['name'], t['source']) for t in tracks()])
    check('Yash\'s wet track took -3 dB, John\'s the floor (%s, %s)' % (yw.get('recordedDb'), jw.get('recordedDb')),
          abs(yw.get('recordedDb', 0) + 3) < 0.01 and jw.get('recordedDb', 0) < -100)

    # a bus with a share of Yash's wet track
    lr.studio('addBus', name='Room verb', wait=0.4)
    bus = next(t for t in tracks() if t['name'] == 'Room verb')
    lr.studio('send', track=yw['id'], bus=bus['id'], db=-12, on=True, wait=0.4)

    # --- the inspector, nothing chosen
    run('do tab studio', 'wait 600', 'do deselect', 'do panel inspector on', 'wait 500')
    ins, v = inspector()
    check('the view shows the inspector (V1\'s panel)', v.get('inspectorOpen') and ins.get('visible'), {k: v.get(k) for k in ('inspectorOpen', 'inspector', 'inspectorBody')})
    check('nothing chosen: its empty state', ins.get('empty') is True and ins.get('track') == 0, ins.get('track'))
    run('shot %s/inspector-empty-1440.png' % SHOTS)

    # --- Yash's wet track
    ins = choose(yw['clips'][0]['id'])[0]
    say('   Yash wet: %s' % words(ins))
    check('a clip of Yash\'s wet track: the inspector shows that track', ins.get('track') == yw['id'], ins.get('track'))
    check('its plate: the name and what it is ("as heard")', has(ins, yw['name']) and has(ins, 'as heard'))
    check('the take: the ways it was kept, wet playing and dry muted',
          any(s == 'take' and l == 'Wet' and 'playing' in r for s, l, r in words(ins)) and any(s == 'take' and l == 'Dry' and 'muted' in r for s, l, r in words(ins)))
    check('where it comes from: Yash, an input, a sound',
          any(l == 'Player' and 'Yash' in r for _, l, r in words(ins)) and any(l == 'Input' for _, l, r in words(ins)) and any(l == 'Sound' for _, l, r in words(ins)))
    check('in the song: its level and pan, -3.0 dB and a little left',
          any(l == 'Level' and dB('-3.0') in r for _, l, r in words(ins)) and any(l == 'Pan' and r.startswith('L') for _, l, r in words(ins)), words(ins))
    check('in the song: plays into, and the send to Room verb at -12.0 dB',
          any(l == 'Plays into' for _, l, r in words(ins)) and any(l == 'Sends' and 'Room verb' in r and dB('-12.0') in r for _, l, r in words(ins)))
    check('"Recorded at Yash\'s Main mix level, -3.0 dB"', has(ins, "Recorded at Yash's Main mix level, " + dB('-3.0')))
    check('its colour and the clip (start, length, gain, fades)',
          any(s == 'colour' for s, _, _ in words(ins)) and any(l == 'Where' for _, l, r in words(ins)) and any(l == 'Fades' for _, l, r in words(ins)))
    check('no Hear dry / Hear wet and no "doubled" (M4 and M3 are not built)',
          not any('Hear' in b for b in ins.get('buttons', [])) and not has(ins, 'doubled'), ins.get('buttons'))
    check('the clip\'s own buttons: Split at playhead, Remove fades', {'Split at playhead', 'Remove fades'} <= set(ins.get('buttons', [])), ins.get('buttons'))
    say('   (links the view gives: %s)' % [b for b in ins.get('buttons', []) if b in ('Song mixer', 'Effects', 'Open on the Stage')])
    run('shot %s/inspector-1440.png' % SHOTS)

    # --- John's wet track: the floor reads "off"
    ins = choose(jw['clips'][0]['id'])[0]
    say('   John wet: %s' % words(ins))
    check('John\'s wet track: "Recorded at John\'s Main mix level, off"', has(ins, "Recorded at John's Main mix level, off"))
    check('nothing reads -144 (the song\'s floor)', not any('144' in l + r for _, l, r in words(ins)))
    check('its level reads off', any(l == 'Level' and r.startswith('off') for _, l, r in words(ins)), words(ins))
    run('shot %s/inspector-floor-1440.png' % SHOTS)

    # --- Yash's dry track: no recorded level
    ins = choose(yd['clips'][0]['id'])[0]
    check('Yash\'s dry track: no "Recorded at" row, and it says "plain"', not has(ins, 'Recorded at') and has(ins, 'plain'), words(ins))

    # --- the smallest window the Studio is made for
    run('size 1240 660', 'wait 600')
    ins = choose(yw['clips'][0]['id'])[0]
    check('at 1240 x 660 the inspector still shows Yash\'s wet track', ins.get('track') == yw['id'] and has(ins, 'Recorded at'))
    run('shot %s/inspector-1240.png' % SHOTS)
finally:
    lr.stop()

say('%d checks, %d failed' % (count[0], len(failures)))
for f in failures: say('  FAIL ' + f)
sys.exit(1 if failures else 0)
