# Studio: a take remembers it was doubled (docs/stage4-plan.md 1.4, step M3), and no effect is turned on or off
# during a take (the architect's review R2 of M2).
#
#   Marked       At the start and at the stop of a take (and whenever the journal is written) the Studio asks
#                Engine::isDoubled for each player. On at any of them: the wet clip laid for that player carries
#                `doubled`. Dry clips never do; a player who was not doubled is not marked. The journal of a take
#                in progress says it too (recording.xml, the wet Take's `doubled`), and the saved song has
#                doubled="1" on that clip alone.
#   The pan      A track is doubled while a clip heard on it is: its pan is then not used (the Main mix hears it at
#                the centre), the stored pan is kept, and it is heard again once a take that was not doubled is the
#                one chosen; choosing the doubled take again takes it away again.
#   Bypass       Turning a track's effect on or off is refused while a take is recorded, and works outside one.
#
# Here the test copy's own switch stands in for the amp's Doubler (`do engine doubled <id> on`, Engine::doubledForTest);
# the amp's own switch is plugin-host's part (Tests/amp_band.py). Not tried here: a doubled take put back after a crash
# (the journal is read back by the same code as its level, which Tests/studio_take.py tries).
#
# One silent test copy with a band of its own: two plain players (A plays a made-up tone in place of its input; B is
# chosen an input and plays silence). Nothing of the real band is read. What is heard is the Studio's test capture of
# the Main mix, with both players' live sound muted there.
#   python3 Tests/studio_doubled.py
import json, math, os, shutil, sys, time, xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-studio-doubled'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
NO_PLUGINS = '''<?xml version="1.0" encoding="UTF-8"?>

<KNOWNPLUGINS>
  <PLUGIN name="No plugin (Tests/studio_doubled.py)" format="VST3" category="Fx" manufacturer="Tests" version="1"
          file="/nowhere/studio_doubled.vst3" uniqueId="1" isInstrument="0" fileTime="0" infoUpdateTime="0" numInputs="2"
          numOutputs="2" isShell="0" hasARAExtension="0" uid="1"/>
</KNOWNPLUGINS>
'''
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def own_folder(path, session):
    shutil.rmtree(path, ignore_errors=True); os.makedirs(path)
    open(path + '/plugins.xml', 'w', encoding='utf-8').write(NO_PLUGINS)
    open(path + '/audio-units-scanned', 'w', encoding='utf-8').write('Audio Units have been looked for.')
    open(path + '/session.xml', 'w', encoding='utf-8').write(session)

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
def engine(*words): return run(*['do engine ' + w for w in words])
def dump():
    f = DRIVE + '/engine.json'
    if os.path.exists(f): os.remove(f)
    run('do engine dump ' + f); return json.load(open(f))

PERIOD = 100
TONE = 0.05
def db(x): return 20 * math.log10(abs(x) + 1e-12)
def near(a, b, t=1e-3): return a is not None and abs(a - b) <= t

def state():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def by_id(st, i): return next((t for t in st['tracks'] if t['id'] == i), None)
def band_track(st, who, source):
    return next((t for t in st['tracks'] if t['member'] == who and t['source'] == source and t['kind'] == 'audio'
                 and st['bandFolder'] != 0 and t['parent'] == st['bandFolder']), None)

def band_take(seconds, middle=None):
    """a band take of about this long; `middle` is called half way through"""
    lr.studio('recordBand', wait=0.2)
    st = state()
    if not st['recording']: return st, False
    if middle is None: time.sleep(seconds)
    else: time.sleep(seconds / 2); middle(); time.sleep(seconds / 2)
    lr.studio('stop', wait=1.2)
    return state(), True

def heard(name):
    """the Main mix while the song plays from 0.25 s to 1.75 s: the tone's size on each side over that stretch"""
    f = lr.WORK + '/doubled-' + name + '.wav'
    lr.studio('locate', pos=RATE[0] // 4); lr.studio('capture', seconds=4.0)
    lr.studio('play'); time.sleep(1.5); lr.studio('stop', wait=0.4)
    lr.studio('capture', file=f, wait=0.6)
    left, right = lr.readwav(f)[:2]
    a, b = len(left) // 4, 3 * len(left) // 4   # (the middle half: no start or stop ramp in it)
    rms = lambda x: math.sqrt(2 * sum(v * v for v in x[a:b]) / max(1, b - a))
    return rms(left), rms(right)
def show(pair): return 'left %.2f dB, right %.2f dB' % (db(pair[0]), db(pair[1]))

RATE = [48000]

own_folder(lr.DATA, EMPTY)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False)
time.sleep(3)
try:
    for _ in range(2): lr.cmd(a='plainMember', wait=0.3)
    for _ in range(40):
        if len(lr.get('/state')['members']) >= 2: break
        time.sleep(0.25)
    d = dump()
    check('two plain players in a band of the check\'s own', len(d['channels']) == 2, [c['id'] for c in d['channels']])
    A, B = [c['id'] for c in d['channels']]
    uid = {c['id']: c['uid'] for c in d['channels']}
    pair = next((c for c in d['outputChoices'] if c >= 1000), None)
    check('the device offers a pair of outputs for the Main mix (%s)' % pair, pair is not None, d['outputChoices'])
    engine('mainoutput %d' % pair)
    for who in (A, B): lr.cmd(a='input', id=who, ch=0, wait=0.2)
    for who in (A, B): lr.cmd(a='mute', id=who, on=True, wait=0.1)   # (their live sound out of the Main mix: only the song is heard)
    lr.cmd(a='volume', id=A, db=-6, wait=0.2)
    engine('pan %d -0.6' % A)
    song = 'Doubled %d' % (time.time() % 100000)
    lr.studio('new', name=song, wait=1.0)
    lr.studio('countIn', bars=0)
    st = state()
    lr.studio('capture', seconds=1.0, always=True); time.sleep(0.3); lr.studio('capture', file=lr.WORK + '/doubled-rate.wav', wait=0.4)
    RATE[0] = st.get('deviceRate') or 48000
    R = int(RATE[0])
    lr.studio('signal', member=A, mode='sine', level=TONE, frequency=R / PERIOD, period=1, delay=0, wait=0.3)
    lr.studio('signal', member=B, mode='silence', wait=0.3)

    # ---------------------------------------------------------------------------------------------------------
    say('--- take 1: A doubled from the start')
    engine('doubled %d on' % A)
    journal = []
    def look_at_journal():
        s = lr.get('/state')['studio']
        try: journal.append(ET.parse(s['folder'] + '/recording.xml').getroot())
        except Exception as e: journal.append(e)
    st, ok = band_take(2.0, middle=look_at_journal)
    check('the band take was recorded', ok and len(st['bandTakes']) == 1, st['notice'])
    wetA, dryA, wetB = band_track(st, uid[A], 'wet'), band_track(st, uid[A], 'dry'), band_track(st, uid[B], 'wet')
    check('A and B have their tracks in the band\'s folder', None not in (wetA, dryA, wetB))
    j = journal[0] if journal else None
    if isinstance(j, ET.Element):
        takes = {(t.get('member'), t.get('source')): t for t in j.findall('Take')}
        check('the journal of the take in progress marks A\'s wet take doubled and nothing else',
              takes.get((uid[A], 'wet')) is not None and takes[(uid[A], 'wet')].get('doubled') == '1'
              and all(t.get('doubled') is None for k, t in takes.items() if k != (uid[A], 'wet')), {k: t.get('doubled') for k, t in takes.items()})
    else:
        check('the journal of the take in progress could be read', False, j)
    check('A\'s wet clip is marked doubled; A\'s dry clip and B\'s wet clip are not',
          [c['doubled'] for c in wetA['clips']] == [True] and [c['doubled'] for c in dryA['clips']] == [False] and [c['doubled'] for c in wetB['clips']] == [False],
          ([c['doubled'] for c in wetA['clips']], [c['doubled'] for c in dryA['clips']], [c['doubled'] for c in wetB['clips']]))
    check('A\'s wet track is doubled, the others are not', wetA['doubled'] and not dryA['doubled'] and not wetB['doubled'])
    check('A\'s wet track keeps its stored pan, -0.6, and level, -6 dB (%s, %s)' % (wetA['pan'], wetA['gainDb']), near(wetA['pan'], -0.6) and near(wetA['gainDb'], -6))
    h1 = heard('take1')
    want = TONE * 10 ** (-6 / 20)
    check('played back, A\'s doubled take is heard at the centre at its level: both sides equal (%s; -6 dB of the tone is %.2f dB)' % (show(h1), db(want)),
          abs(db(h1[0]) - db(h1[1])) < 0.1 and abs(db(h1[0]) - db(want)) < 0.5)

    # ---------------------------------------------------------------------------------------------------------
    say('--- take 2: not doubled')
    engine('doubled %d off' % A)
    st, ok = band_take(2.0)
    wetA = by_id(st, wetA['id'])
    check('the second band take was recorded and is the one chosen', ok and len(st['bandTakes']) == 2 and st['bandTakes'][1]['chosen'])
    check('its clip on A\'s wet track is not marked; the first still is', [c['doubled'] for c in wetA['clips']] == [True, False], [c['doubled'] for c in wetA['clips']])
    check('A\'s wet track is no longer doubled (the doubled take is not heard), its pan still -0.6', not wetA['doubled'] and near(wetA['pan'], -0.6))
    h2 = heard('take2')
    check('played back, the pan is heard again: the left louder than the right by more than 3 dB (%s)' % show(h2), db(h2[0]) - db(h2[1]) > 3)

    say('--- take 1 chosen again')
    lr.studio('chooseBandTake', take=st['bandTakes'][0]['id'], wait=0.4)
    st = state()
    check('A\'s wet track is doubled again', by_id(st, wetA['id'])['doubled'])
    h3 = heard('take1again')
    check('and heard at the centre again (%s)' % show(h3), abs(db(h3[0]) - db(h3[1])) < 0.1)
    lr.studio('undo', wait=0.4)
    st = state()
    check('undone: take 2 is chosen and the track is not doubled', st['bandTakes'][1]['chosen'] and not by_id(st, wetA['id'])['doubled'])

    # ---------------------------------------------------------------------------------------------------------
    say('--- take 3: the Doubler switched on half way through; an effect\'s on/off refused during the take')
    lr.studio('addEffect', track=wetB['id'], plugin='No plugin', wait=0.5)
    st = state()
    fx = by_id(st, wetB['id'])['effects']
    check('B\'s wet track has an effect to turn off (on now)', len(fx) == 1 and not fx[0]['bypass'], fx)
    def middle():
        engine('doubled %d on' % A)
        lr.studio('bypassEffect', effect=fx[0]['id'], on=True, wait=0.3)
        s = state()
        middle.bypass = by_id(s, wetB['id'])['effects'][0]['bypass']
        middle.recording = s['recording']
    st, ok = band_take(2.0, middle=middle)
    check('during the take, turning the effect off was refused (still on, while recording: %s)' % middle.recording, middle.recording and middle.bypass is False)
    wetA = by_id(st, wetA['id'])
    check('the third take\'s clip on A\'s wet track is marked (switched on during it)', ok and [c['doubled'] for c in wetA['clips']] == [True, False, True],
          [c['doubled'] for c in wetA['clips']])
    engine('doubled %d off' % A)
    lr.studio('bypassEffect', effect=fx[0]['id'], on=True, wait=0.4)
    st = state()
    check('after the take the effect turns off', by_id(st, wetB['id'])['effects'][0]['bypass'])

    say('--- the saved song')
    lr.studio('save', wait=1.0)
    root = ET.parse(st['folder'] + '/project.xml').getroot()
    marks = [(t.get('id'), c.get('doubled')) for t in root.findall('TRACK') for c in t.findall('CLIP')]
    want_marks = [(str(wetA['id']), '1') if i in (0, 2) else (str(wetA['id']), None) for i in range(3)]
    check('doubled="1" is written on A\'s first and third wet clips and on no other clip',
          [m for m in marks if m[0] == str(wetA['id'])] == want_marks and all(m[1] is None for m in marks if m[0] != str(wetA['id'])), marks)
finally:
    lr.stop()

say()
say('ALL PASS %d' % count[0] if not failures else '%d of %d FAILED:\n  ' % (len(failures), count[0]) + '\n  '.join(failures))
sys.exit(1 if failures else 0)
