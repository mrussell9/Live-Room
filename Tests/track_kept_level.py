# Studio: a wet track keeps the level and pan it was recorded with (docs/stage4-plan.md section 1.1, rules K1 to K4).
#
# A take is recorded before the player's Main mix level and pan. A wet track is given those two as its OWN level and
# pan when it is made, and plays at its own alone: nothing copies the player's level into a song afterwards.
#
#   K1  a wet track is made at its player's Main mix level and stored pan, and keeps them beside its own as
#       recordedDb and recordedPan;
#   K2  a dry track is made at 0 dB and the centre, with no recorded level;
#   K3  at the next take a wet track takes the player's level and pan again, for as long as its own level and pan
#       are still the ones it last took and it has no level or pan automation. Once the Studio has changed either,
#       its own setting wins. Recording armed tracks (an overdub) never moves the level of a track that already
#       holds a clip. Undoing the take puts the level back. A take put back after a crash takes them from the journal;
#   K4  the player's fader moved afterwards changes the live sound and not the track.
#   No migration: a song from before opens with its tracks' own stored level and pan and nothing more (no copy of the
#   file is made, no mark is written), and a take never moves such a track.
#
# One silent test copy with a band of its own: two plain players, nothing of the real band read (not its plugin list
# or its audio settings either; the copy opens whatever device the Mac offers, muted). A quiet made-up tone stands in
# for a player's input, and the songs are made here. Heard through the Studio's test capture of the Main mix.
#   python3 Tests/track_kept_level.py
import json, math, os, shutil, signal, struct, sys, time, wave, xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-kept-level'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
# (as Tests/mix_doubler.py: a plugin list that is not empty and the note that Audio Units have been looked for, so the
#  copy looks for no plugin on this Mac when it starts. The one entry is no plugin at all.)
NO_PLUGINS = '''<?xml version="1.0" encoding="UTF-8"?>

<KNOWNPLUGINS>
  <PLUGIN name="No plugin (Tests/track_kept_level.py)" format="VST3" category="Fx" manufacturer="Tests" version="1"
          file="/nowhere/track_kept_level.vst3" uniqueId="1" isInstrument="0" fileTime="0" infoUpdateTime="0" numInputs="2"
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

RATE = [48000]
PERIOD = 100      # the tone is a hundredth of the device's rate (480 Hz at 48 kHz)
TONE = 0.05
SILENT = 1e-5     # -100 dB
def db(x): return 20 * math.log10(abs(x) + 1e-12)
def near(a, b, t=1e-3): return a is not None and abs(a - b) <= t

def studio(): return lr.get('/state')['studio']
def tracks(): return studio()['tracks']
def track(i): return next((t for t in tracks() if t['id'] == i), None)
def named(name): return next((t for t in tracks() if t['name'] == name), None)
def of(who, source, inside=True):
    """a player's wet or dry track: the one in the band's folder, or the one outside it"""
    st = studio()
    return next((t for t in st['tracks'] if t['member'] == who and t['source'] == source and t['kind'] == 'audio'
                 and (st['bandFolder'] != 0 and t['parent'] == st['bandFolder']) == inside), None)
def kept(t):
    """(level, pan, level it took, pan it took) of a track as the song holds them; None where it took none"""
    return (round(t['gainDb'], 3), round(t['pan'], 3), t.get('recordedDb'), t.get('recordedPan'))
def is_kept(t, level, pan): return t is not None and near(t['gainDb'], level) and near(t['pan'], pan) and near(t.get('recordedDb'), level) and near(t.get('recordedPan'), pan)

def volume(who, level, pan=None):
    lr.cmd(a='volume', id=who, db=level)
    if pan is not None: engine('pan %d %s' % (who, pan))
    time.sleep(0.3)   # (several of the Studio's 50 ms ticks: anything that still followed the player would have by now)

def tone(who, on=True):
    """the made-up tone in place of a player's input, or silence in its place (never the interface's own input)"""
    lr.studio('signal', member=who, mode='sine' if on else 'silence', level=TONE, frequency=RATE[0] / PERIOD, period=1, delay=0, wait=0.3)

def rate_of(path):
    d = open(path, 'rb').read(); i = 12
    while i + 8 <= len(d):
        size = struct.unpack('<I', d[i+4:i+8])[0]
        if d[i:i+4] == b'fmt ': return struct.unpack('<HHI', d[i+8:i+16])[2]
        i += 8 + size + (size & 1)
    raise Exception('no rate in ' + path)

def sides(f):
    try: got = lr.readwav(f)
    except Exception: return None
    return got[0], got[1]

def size(x, at, length):
    seg = x[at:at + length]
    return math.sqrt(2 * sum(v * v for v in seg) / max(1, len(seg)))   # (a sine's peak from its mean square)

def heard_song():
    """plays the song from its start and gives the tone's size on each side of the Main mix, well inside the playing"""
    f = lr.WORK + '/kept-level.wav'
    if os.path.exists(f): os.remove(f)
    lr.studio('locate', pos=0); lr.studio('capture', seconds=4.0); lr.studio('play'); time.sleep(1.3)
    lr.studio('stop', wait=0.4); lr.studio('capture', file=f, wait=0.5)
    got = sides(f)
    if got is None: return (0.0, 0.0)
    return size(got[0], RATE[0] // 2, RATE[0] // 4), size(got[1], RATE[0] // 2, RATE[0] // 4)

def heard_live():
    """the Main mix as the band stands (nothing playing): the tone's size on each side"""
    f = lr.WORK + '/kept-level.wav'
    if os.path.exists(f): os.remove(f)
    lr.studio('capture', seconds=4.0, always=True); time.sleep(0.8); lr.studio('capture', file=f, wait=0.5)
    got = sides(f)
    if got is None: return (0.0, 0.0)
    n = len(got[0]); return size(got[0], n - RATE[0] // 3, RATE[0] // 4), size(got[1], n - RATE[0] // 3, RATE[0] // 4)

def at(level, pan, amount=None):
    """what a tone of size `amount` is on each side at this level and pan (Source/PanLaw.h)"""
    g = (TONE if amount is None else amount) * 10 ** (level / 20)
    return g * min(1, 1 - pan), g * min(1, 1 + pan)
def same(got, want, tol=0.1):
    """each side within `tol` dB of what is wanted (silent where silence is wanted)"""
    return all((g < SILENT) if w < SILENT else (g > SILENT and abs(db(g) - db(w)) < tol) for g, w in zip(got, want))
def show(pair): return 'left %.2f dB, right %.2f dB' % (db(pair[0]), db(pair[1]))

def band_take(seconds=1.5):
    before = len(studio()['bandTakes'])
    lr.studio('recordBand', wait=seconds)
    recording = studio()['recording']
    lr.studio('stop', wait=1.2)
    st = studio()
    return recording and not st['recording'] and len(st['bandTakes']) == before + 1

def start_copy():
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False)
    time.sleep(3)

own_folder(lr.DATA, EMPTY)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
start_copy()
try:
    for _ in range(2): lr.cmd(a='plainMember', wait=0.3)
    for _ in range(40):
        if len(lr.get('/state')['members']) >= 2: break
        time.sleep(0.25)
    d = dump()
    check('two plain players in a band of the check\'s own', len(d['channels']) == 2, [c['id'] for c in d['channels']])
    A, B = [c['id'] for c in d['channels']]              # A plays the tone; B is recorded beside A and plays nothing
    uid = {c['id']: c['uid'] for c in d['channels']}
    pair = next((c for c in d['outputChoices'] if c >= 1000), None)
    check('the device offers a pair of outputs for the Main mix (%s)' % pair, pair is not None, d['outputChoices'])
    engine('mainoutput %d' % pair)
    for who in (A, B): lr.cmd(a='input', id=who, ch=0, wait=0.2)   # (a take needs an input chosen; the made-up signal stands in for it)
    tone(A); tone(B, False)
    lr.studio('new', name='Kept %d' % (time.time() % 100000), wait=1.0)
    lr.studio('countIn', bars=0)
    lr.studio('capture', seconds=1.0, always=True); time.sleep(0.3); lr.studio('capture', file=lr.WORK + '/kept-rate.wav', wait=0.4)
    RATE[0] = rate_of(lr.WORK + '/kept-rate.wav')   # (the capture's file is written at the device's rate)
    tone(A)
    say('   (the device runs at %d Hz: the tone is %.0f Hz)' % (RATE[0], RATE[0] / PERIOD))
    lr.studio('resetCounters')

    # ---------------------------------------------------------------------------------------------------------
    say('--- K1, K2: a band take with A at -6 dB, half left, and B at -3 dB')
    volume(A, -6, -0.5); volume(B, -3, 0)
    live = heard_live()
    check('live, A is heard at -6 dB and half left (%s)' % show(live), same(live, at(-6, -0.5)))
    check('the band take was made', band_take(), studio().get('message'))
    names = sorted(t['name'] for t in tracks() if t['kind'] == 'audio' and t['name'] != 'Song master')
    wetA, dryA, wetB = of(uid[A], 'wet'), of(uid[A], 'dry'), of(uid[B], 'wet')
    check('A and B each have a wet and a dry track in the band\'s folder', None not in (wetA, dryA, wetB) and len(names) == 4, names)
    NA, NB = wetA['id'], wetB['id']
    check('A\'s wet track is made at A\'s level and pan, which it keeps as the ones it took: %s' % (kept(wetA),), is_kept(wetA, -6, -0.5))
    check('B\'s too: %s' % (kept(wetB),), is_kept(wetB, -3, 0))
    check('the dry track is at 0 dB and the centre, with no recorded level, muted: %s' % (kept(dryA),),
          near(dryA['gainDb'], 0) and near(dryA['pan'], 0) and 'recordedDb' not in dryA and 'recordedPan' not in dryA and dryA['mute'])
    check('each wet track has one clip of the take', len(wetA['clips']) == 1 and len(wetB['clips']) == 1)
    tone(A, False)
    first = heard_song()
    check('played back, the take is heard as it was in the room: -6 dB, half left (%s)' % show(first), same(first, at(-6, -0.5)))

    say('--- K4: the player\'s fader moved afterwards changes the live sound and not the track')
    volume(A, -20, 1); tone(A)
    live = heard_live()
    check('live, A is now at -20 dB on the right only (%s)' % show(live), same(live, at(-20, 1)))
    tone(A, False)
    check('the track still has -6 dB, half left: %s' % (kept(track(NA)),), is_kept(track(NA), -6, -0.5))
    again = heard_song()
    check('and plays back exactly as before (%s)' % show(again), same(again, first, 0.05) and same(again, at(-6, -0.5)))
    volume(A, 6, -1)
    again = heard_song()
    check('with A turned up and fully left too (%s)' % show(again), same(again, first, 0.05))

    # ---------------------------------------------------------------------------------------------------------
    say('--- K3: the next band take. A\'s track is untouched and follows; B\'s level was changed in the Studio and stays')
    lr.studio('set', track=wetB['id'], name='gainDb', value=-1.0, wait=0.3)
    check('B\'s track, moved to -1 dB in the Studio, no longer counts as untouched; A\'s does',
          not track(NB)['levelUntouched'] and track(NA)['levelUntouched'], (kept(track(NB)), kept(track(NA))))
    volume(A, -12, 0.25); volume(B, -9, 0.5); tone(A)
    check('the second band take was made', band_take(), studio().get('message'))
    tone(A, False)
    check('A\'s track took A\'s level and pan again: -12 dB, a quarter right: %s' % (kept(track(NA)),), is_kept(track(NA), -12, 0.25))
    b = track(NB)
    check('B\'s track kept the Studio\'s -1 dB and its pan, and what it took before (-3, centre): %s' % (kept(b),),
          near(b['gainDb'], -1) and near(b['pan'], 0) and near(b.get('recordedDb'), -3) and near(b.get('recordedPan'), 0))
    d2 = track(dryA['id'])
    check('the dry track is still at 0 dB, centre, with no recorded level', near(d2['gainDb'], 0) and near(d2['pan'], 0) and 'recordedDb' not in d2)
    check('A\'s track holds both takes', len(track(NA)['clips']) == 2)
    second = heard_song()
    check('played back, the new take is heard at -12 dB, a quarter right (%s)' % show(second), same(second, at(-12, 0.25)))

    lr.studio('undo', wait=0.5)
    check('one undo takes the take back, and the level with it: -6 dB, half left again: %s' % (kept(track(NA)),),
          is_kept(track(NA), -6, -0.5) and len(track(NA)['clips']) == 1 and len(studio()['bandTakes']) == 1)
    back = heard_song()
    check('and the first take plays as it did (%s)' % show(back), same(back, first, 0.05))
    lr.studio('redo', wait=0.5)
    check('redo: the take and its level are back: %s' % (kept(track(NA)),), is_kept(track(NA), -12, 0.25) and len(track(NA)['clips']) == 2)

    say('--- K3: only the pan changed in the Studio is enough; put back, the track follows again; automation never follows')
    lr.studio('set', track=wetA['id'], name='pan', value=0.0, wait=0.3)
    check('A\'s track with its pan moved to the centre is the Studio\'s', not track(NA)['levelUntouched'])
    volume(A, 0, -0.75); tone(A)
    check('the third band take was made', band_take(), studio().get('message'))
    tone(A, False)
    a = track(NA)
    check('it kept -12 dB and the centre, and what it took before: %s' % (kept(a),),
          near(a['gainDb'], -12) and near(a['pan'], 0) and near(a.get('recordedDb'), -12) and near(a.get('recordedPan'), 0.25))
    third = heard_song()
    check('played back at the Studio\'s setting, -12 dB at the centre (%s)' % show(third), same(third, at(-12, 0)))
    lr.studio('set', track=wetA['id'], name='pan', value=0.25, wait=0.3)
    check('with the pan put back where it was taken, the track counts as untouched again', track(NA)['levelUntouched'])
    lr.studio('automation', track=wetA['id'], parameter='gain', points=[[0, -12.0], [RATE[0], -12.0]], wait=0.3)
    check('with level automation on it, it does not', not track(NA)['levelUntouched'])
    lr.studio('undo', wait=0.4)
    check('(the automation undone: untouched again)', track(NA)['levelUntouched'])

    # ---------------------------------------------------------------------------------------------------------
    say('--- K3, recording armed tracks: the first take on an empty track takes the level; an overdub never moves it')
    volume(A, -4, 0)
    lr.studio('arm', member=A, on=True, wait=0.5)
    own = of(uid[A], 'wet', inside=False)
    check('arming A makes A\'s own tracks outside the band\'s folder, the wet one at A\'s level now (-4 dB, centre): %s' % ((kept(own),) if own else None),
          own is not None and is_kept(own, -4, 0))
    volume(A, -8, 0.5); tone(A)
    lr.studio('locate', pos=0); lr.studio('record', wait=1.3); lr.studio('stop', wait=1.2)
    own = of(uid[A], 'wet', inside=False)
    check('its first take (the track was empty and untouched) gives it A\'s level when the take began, -8 dB, half right: %s' % (kept(own),),
          is_kept(own, -8, 0.5) and len(own['clips']) == 1)
    volume(A, -2, -0.5)
    lr.studio('locate', pos=0); lr.studio('record', wait=2.0); lr.studio('stop', wait=1.2)
    own = of(uid[A], 'wet', inside=False)
    check('recorded over (an overdub), it is not moved, though nothing in the Studio changed it: %s' % (kept(own),),
          is_kept(own, -8, 0.5) and own['levelUntouched'] and len(own['clips']) >= 2)
    lr.studio('arm', member=A, on=False, wait=0.3)
    tone(A, False)
    check('the band\'s own track was not touched by any of that: %s' % (kept(track(NA)),), is_kept(track(NA), -12, 0.25))
    st = studio()
    say('   (late blocks %s, underruns %s, slowest block %s us, device xruns %s, so far)' % (st['lateBlocks'], st['underruns'], st['slowestBlockMicros'], st['deviceXruns']))

    # ---------------------------------------------------------------------------------------------------------
    say('--- a song from before: opened with its tracks\' own stored level and pan, and nothing more')
    lr.studio('save', wait=0.5)
    folder = lr.DATA + '/Projects/Old song'
    os.makedirs(folder + '/media')
    w = wave.open(folder + '/media/old-tone.wav', 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(RATE[0])
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * TONE * math.sin(2 * math.pi * i / PERIOD)))[:3] for i in range(RATE[0] * 3))); w.close()
    open(folder + '/project.xml', 'w', encoding='utf-8').write('''<?xml version="1.0" encoding="UTF-8"?>

<PROJECT name="Old song" sampleRate="%d.0" bpm="120.0" beatsPerBar="4" loopStart="0" loopEnd="0" loopOn="0" nextId="20">
  <TRACK id="1" name="Full Band Live Takes" kind="folder" colour="ff808080" member="" source="" gainDb="0.0" pan="0.0"
         mute="0" solo="0" armed="0" height="64" open="1"/>
  <TRACK id="2" name="Old wet" kind="audio" colour="ff4a90d9" member="%s" source="wet" gainDb="-4.0" pan="0.3"
         mute="0" solo="0" armed="0" height="64" parent="1">
    <CLIP id="4" name="old" start="0" length="%d" file="old-tone.wav" offset="0" gainDb="0.0" fadeIn="0" fadeOut="0" mute="0" take="5"/>
  </TRACK>
  <TRACK id="3" name="Old dry" kind="audio" colour="ff4a90d9" member="%s" source="dry" gainDb="-2.0" pan="-0.2"
         mute="1" solo="0" armed="0" height="64" parent="1"/>
</PROJECT>
''' % (RATE[0], uid[A], RATE[0] * 3, uid[A]))
    lr.studio('open', name='Old song', wait=1.5)
    st = studio()
    check('the old song opened, with its three tracks (and the Song master every song is given)',
          st['project'] == 'Old song' and len([t for t in st['tracks'] if not t['master']]) == 3, (st['project'], [t['name'] for t in st['tracks']]))
    ow, od = named('Old wet'), named('Old dry')
    check('its wet track has its own stored -4 dB and pan 0.3, and no recorded level: %s' % ((kept(ow),) if ow else None),
          ow is not None and near(ow['gainDb'], -4) and near(ow['pan'], 0.3) and 'recordedDb' not in ow and not ow['levelUntouched'])
    check('its dry track has its own stored -2 dB and pan -0.2: %s' % ((kept(od),) if od else None),
          od is not None and near(od['gainDb'], -2) and near(od['pan'], -0.2) and 'recordedDb' not in od)
    old = heard_song()
    check('it plays at its own level and pan alone, with A at -2 dB and half left in the room (%s)' % show(old), same(old, at(-4, 0.3)))
    volume(A, -30, 1)
    old2 = heard_song()
    check('and the same with A at -30 dB on the right (%s)' % show(old2), same(old2, old, 0.05))
    tone(A)
    check('a band take on the old song was made', band_take(), studio().get('message'))
    tone(A, False)
    ow, od = named('Old wet'), named('Old dry')
    check('the take went onto the old tracks and moved neither: wet %s, dry %s' % (kept(ow), kept(od)),
          len(ow['clips']) == 2 and near(ow['gainDb'], -4) and near(ow['pan'], 0.3) and 'recordedDb' not in ow and near(od['gainDb'], -2) and near(od['pan'], -0.2))
    lr.studio('save', wait=0.8)
    root = ET.parse(folder + '/project.xml').getroot()
    old_tracks = [t for t in root.findall('TRACK') if t.get('name') in ('Old wet', 'Old dry')]
    check('saved again, the file has no format mark and no recorded level on its old tracks',
          root.get('format') is None and len(old_tracks) == 2 and all(t.get('recordedDb') is None and t.get('recordedPan') is None for t in old_tracks), root.attrib)
    check('and no copy of the song as it was has been made beside it', not any('before-own-levels' in n for n in os.listdir(folder)), os.listdir(folder))

    # ---------------------------------------------------------------------------------------------------------
    say('--- a take cut short by a crash: put back, it gives its track the level the journal kept')
    song = 'Recover %d' % (time.time() % 100000)
    lr.studio('new', name=song, wait=1.0)
    volume(A, -9, 0.5); tone(A)
    check('a band take in a new song was made', band_take(), studio().get('message'))
    check('A\'s track is made at -9 dB, half right: %s' % (kept(of(uid[A], 'wet')),), is_kept(of(uid[A], 'wet'), -9, 0.5))
    lr.studio('save', wait=0.8)
    volume(A, -15, 0)
    lr.studio('recordBand', wait=2.5)
    check('the second take is being recorded', studio()['recording'])
    journal = lr.DATA + '/Projects/' + song + '/recording.xml'
    took = [t for t in ET.parse(journal).getroot().findall('Take') if t.get('member') == uid[A] and t.get('source') == 'wet'] if os.path.exists(journal) else []
    check('the journal has A\'s level and pan from the take\'s start on the wet take (-15 dB, centre), and none on the dry',
          len(took) == 1 and near(float(took[0].get('mainDb', 'nan')), -15) and near(float(took[0].get('mainPan', 'nan')), 0)
          and all(t.get('mainDb') is None for t in ET.parse(journal).getroot().findall('Take') if t.get('source') == 'dry'),
          open(journal).read() if os.path.exists(journal) else 'no journal')
    saved = ET.parse(lr.DATA + '/Projects/' + song + '/project.xml').getroot()
    on_disk = next((t for t in saved.findall('TRACK') if t.get('member') == uid[A] and t.get('source') == 'wet'), None)
    check('the song on disk still has the track at -9 dB (the level is taken only when the take is laid)', on_disk is not None and near(float(on_disk.get('gainDb')), -9))
    pid = int(open(lr.WORK + '/pid').read())
    os.kill(pid, signal.SIGKILL)                          # (this check's own copy, by its process id: the crash)
    try: os.waitpid(pid, 0)
    except ChildProcessError: pass
    time.sleep(1.0)
    start_copy()
    st = studio()
    check('the copy came back with the song open and the journal gone', st['project'] == song and not os.path.exists(journal), (st['project'], os.path.exists(journal)))
    a = next((t for t in st['tracks'] if t['member'] == uid[A] and t['source'] == 'wet'), None)
    check('the take was put back on A\'s track (two clips, two band takes)', a is not None and len(a['clips']) == 2 and len(st['bandTakes']) == 2,
          (a and len(a['clips']), len(st['bandTakes'])))
    check('and the track took the journal\'s -15 dB, centre: %s' % ((kept(a),) if a else None), a is not None and is_kept(a, -15, 0))
finally:
    lr.stop()

say()
say('ALL PASS %d' % count[0] if not failures else '%d of %d FAILED:\n  ' % (len(failures), count[0]) + '\n  '.join(failures))
sys.exit(1 if failures else 0)
