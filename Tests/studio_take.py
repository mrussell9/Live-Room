# Studio: a take. What stays live while one is recorded, the one Record take that names its target, and Stop
# (docs/stage4-plan.md sections 1.2 and 1.3, step M2).
#
#   The one door   While a take is recorded, a track's level, pan, mute and solo can still be changed, through
#                  Arrange::setTrackMix and nothing else. They change what is HEARD (the Main mix, ramped: no step
#                  larger than the tone's own) and never what is recorded: the take's file is whole (no sample
#                  dropped, no late block, the tone unbroken from end to end). Arming, an effect, a song switch,
#                  undo and every other edit are refused. Each change is an undo step, a drag one step; the take is
#                  laid after them, and a wet track changed during its own take keeps the Studio's level (K3).
#   Record take    Studio::recordTarget says what the Studio's own Record take would record: the band with nothing
#                  armed, "1 track" / "2 tracks" with players armed (a dry copy is part of its wet track), and who
#                  of the band a band take would leave out. Studio::recordTake records exactly that. Record take
#                  anywhere else (here: the phone's bandRecord) is always the band, whatever is armed in the Studio.
#   R              A band take arms its tracks for the pass and they go out at Stop; a track armed by hand stays armed.
#   Stop           puts the playhead back where the take began: where the timeline started rolling for armed
#                  tracks, the start of the run-up with punch, the top for a band take.
#   Saving         Nothing saves by itself while a take is recorded. A save asked for in the middle of one writes a
#                  song the journal still recovers the take onto (the copy is killed and started again).
#
# One silent test copy with a band of its own: three plain players (one with no input chosen), nothing of the real
# band read (not its plugin list or its audio settings; the copy opens whatever device the Mac offers, muted). A
# quiet made-up tone stands in for a player's input, the backing track is a tone made here, and so are the songs.
# What is heard is read from the Studio's test capture of the Main mix.
#   python3 Tests/studio_take.py
import json, math, os, shutil, signal, struct, sys, time, wave, xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-studio-take'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
# (as Tests/track_kept_level.py: a plugin list that is not empty and the note that Audio Units have been looked for, so
#  the copy looks for no plugin on this Mac when it starts. The one entry is no plugin at all.)
NO_PLUGINS = '''<?xml version="1.0" encoding="UTF-8"?>

<KNOWNPLUGINS>
  <PLUGIN name="No plugin (Tests/studio_take.py)" format="VST3" category="Fx" manufacturer="Tests" version="1"
          file="/nowhere/studio_take.vst3" uniqueId="1" isInstrument="0" fileTime="0" infoUpdateTime="0" numInputs="2"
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
OWN_STEP = 2 * math.sin(math.pi / PERIOD)   # the largest step from one sample to the next of a tone of size 1
def db(x): return 20 * math.log10(abs(x) + 1e-12)
def near(a, b, t=1e-3): return a is not None and abs(a - b) <= t

def state():
    """the Studio's state once everything sent so far has been done (commands are done on the message thread after the
    answer is sent, and the state served is brought up to date ten times a second: two of those later)"""
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def by_id(st, i): return next((t for t in st['tracks'] if t['id'] == i), None)
def named(st, name): return next((t for t in st['tracks'] if t['name'] == name), None)
def of(st, who, source, inside):
    """a player's wet or dry track: the one in the band's folder, or the one outside it"""
    return next((t for t in st['tracks'] if t['member'] == who and t['source'] == source and t['kind'] == 'audio'
                 and (st['bandFolder'] != 0 and t['parent'] == st['bandFolder']) == inside), None)
def armed(st): return sorted(t['id'] for t in st['tracks'] if t['armed'])   # (by id: a player's own tracks and their tracks in the band's folder have the same names)
def target(st): return (st['recordTarget']['band'], st['recordTarget']['words'], list(st['recordTarget']['tracks']))

def door(track, name, value, same=False, wait=0.02):
    """a track's level, pan, mute or solo through the one door (Arrange::setTrackMix), as a header or a strip would"""
    lr.studio('trackMix', track=track, name=name, value=value, same=same, wait=wait)
def door_answer(track, name, value):
    door(track, name, value); return state()['trackMix']

def volume(who, level):
    lr.cmd(a='volume', id=who, db=level, wait=0.2)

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

def at(level, pan):
    """what the backing tone is on each side at this level and pan (Source/PanLaw.h)"""
    g = TONE * 10 ** (level / 20)
    return g * min(1, 1 - pan), g * min(1, 1 + pan)
def show(pair): return 'left %.2f dB, right %.2f dB' % (db(pair[0]), db(pair[1]))
def is_state(got, want, tol=0.25):
    return all((g < SILENT) if w < SILENT else (g > SILENT and abs(db(g) - db(w)) < tol) for g, w in zip(got, want))

def heard(f, states):
    """the Main mix as it was captured while the timeline rolled, one tone period at a time: which of the given
    states (left, right) each period is in, the states in the order they were held (a stretch of at least 30
    periods counts), how many periods were in none of them (on the way from one to the next), and the largest step
    from one sample to the next on either side"""
    try: left, right = lr.readwav(f)[:2]
    except Exception as e: return dict(order=[], moving=0, step=0.0, periods=0, error=str(e))
    labels = []
    for k in range(len(left) // PERIOD):
        a, b = left[k * PERIOD:(k + 1) * PERIOD], right[k * PERIOD:(k + 1) * PERIOD]
        got = (math.sqrt(2 * sum(v * v for v in a) / PERIOD), math.sqrt(2 * sum(v * v for v in b) / PERIOD))   # (a sine's peak from its mean square)
        labels.append(next((i for i, s in enumerate(states) if is_state(got, s)), None))
    order, at_k = [], 0
    while at_k < len(labels):
        end = at_k
        while end < len(labels) and labels[end] == labels[at_k]: end += 1
        if labels[at_k] is not None and end - at_k >= 30 and (not order or order[-1] != labels[at_k]): order.append(labels[at_k])
        at_k = end
    step = max(max(abs(x[i + 1] - x[i]) for i in range(len(x) - 1)) for x in (left, right)) if len(left) > 1 else 0.0
    return dict(order=order, moving=sum(1 for l in labels if l is None), step=step, periods=len(labels))

def take_file(st, clip):
    """a take's file read from the disk, over the stretch its clip plays: (frames the file holds, the tone's smallest
    and largest size over whole periods of that stretch, the largest step from one sample to the next in it)"""
    w = wave.open(st['folder'] + '/media/' + clip['file'], 'rb')
    channels, width, frames = w.getnchannels(), w.getsampwidth(), w.getnframes()
    raw = w.readframes(frames); w.close()
    frame = channels * width
    scale = float(1 << (8 * width - 1))
    first, last = clip['offset'] + PERIOD, min(frames, clip['offset'] + clip['length']) - PERIOD
    x = [int.from_bytes(raw[i * frame:i * frame + width], 'little', signed=True) / scale for i in range(first, last)]
    sizes = [math.sqrt(2 * sum(v * v for v in x[k:k + PERIOD]) / PERIOD) for k in range(0, len(x) - PERIOD + 1, PERIOD)]
    step = max(abs(x[i + 1] - x[i]) for i in range(len(x) - 1)) if len(x) > 1 else 0.0
    return frames, (min(sizes) if sizes else 0.0), (max(sizes) if sizes else 0.0), step

def whole(what, st, clip, seconds):
    """the checks that a take's file is whole: it holds all its clip plays, about as long as the take ran, the tone at
    its own size in every period and never broken (a sample lost anywhere would break it)"""
    frames, low, high, step = take_file(st, clip)
    check('%s: the file holds all its clip plays (%d frames, the clip %d after %d)' % (what, frames, clip['length'], clip['offset']),
          frames >= clip['offset'] + clip['length'] and clip['length'] > 0)
    check('%s: it is as long as the take ran (%.2f s recorded in a take of about %.2f s)' % (what, clip['length'] / RATE[0], seconds),
          abs(clip['length'] / RATE[0] - seconds) < 0.6)
    check('%s: the tone is there at its own size in every period, %.2f to %.2f dB (made at %.2f dB)' % (what, db(low), db(high), db(TONE)),
          abs(db(low) - db(TONE)) < 0.1 and abs(db(high) - db(TONE)) < 0.1)
    check('%s: and is never broken: its largest step is %.6f, the tone\'s own %.6f' % (what, step, TONE * OWN_STEP), step <= TONE * OWN_STEP * 1.02 + 2e-6)

def counters(what, st):
    check('%s: no sample dropped, no late block, no underrun (dropped %s, late blocks %s, underruns %s; slowest block %s us of a %s-sample block)'
          % (what, st['dropped'], st['lateBlocks'], st['underruns'], st['slowestBlockMicros'], st.get('deviceBlock')),
          st['dropped'] == 0 and st['lateBlocks'] == 0 and st['underruns'] == 0 and 'could not keep up' not in st['notice'])

def start_copy():
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False)
    time.sleep(3)

def changes(backing, other, level, pan, drag=False):
    """while a take is recorded: the backing track's level, then its pan, then muted and back, then silenced by
    another track's solo and back, each held for a moment. `drag`: the level is moved as a fader is, in three steps."""
    time.sleep(0.7)
    if drag:
        door(backing, 'gainDb', level - 3.0); door(backing, 'gainDb', level - 1.5, same=True); door(backing, 'gainDb', level, same=True)
    else:
        door(backing, 'gainDb', level)
    time.sleep(0.7); door(backing, 'pan', pan)
    time.sleep(0.7); door(backing, 'mute', True)
    time.sleep(0.7); door(backing, 'mute', False)
    time.sleep(0.7); door(other, 'solo', True)
    time.sleep(0.7); door(other, 'solo', False)
    time.sleep(0.7)

def refused(st0, backing, other, song, elsewhere, B):
    """during a take: everything but the one door is refused. `st0` is the state as the take began."""
    lr.studio('arm', member=B, on=True)
    lr.studio('addEffect', track=backing, plugin='No plugin')
    lr.studio('switchSong', name=elsewhere)
    lr.studio('undo')
    run('do newfolder', 'do tempo 90')                     # (two of the arrange view's own edits: Arrange::locked)
    st = state()
    check('   arming another player is refused', armed(st) == armed(st0) and len(st['tracks']) == len(st0['tracks']), armed(st))
    check('   an effect is refused', by_id(st, backing)['effects'] == [], by_id(st, backing)['effects'])
    check('   a song switch is refused', st['project'] == song and st['recording'], st['project'])
    check('   undo is refused, and says so', st['notice'] == 'Not while recording: press Stop first.' and st['undo'] == st0['undo']
          and [t['id'] for t in st['tracks']] == [t['id'] for t in st0['tracks']], (st['notice'], st['undo']))
    check('   a new folder and a new tempo (the arrange view\'s own edits) are refused',
          sum(1 for t in st['tracks'] if t['kind'] == 'folder') == sum(1 for t in st0['tracks'] if t['kind'] == 'folder') and near(st['bpm'], 120.0), st['bpm'])
    for name, value, where, why in (('armed', True, other, 'arming'), ('height', 90, other, 'a height'), ('name', 'x', other, 'a name'),
                                    ('gainDb', 'loud', backing, 'a level that is no number'), ('gainDb', -3.0, 999999, 'a track that is not there')):
        answer = door_answer(where, name, value)
        now = state()
        check('   the door itself lets nothing else through: %s' % why, answer == 0 and now['undo'] == st0['undo'] and armed(now) == armed(st0), (answer, now['undo']))

own_folder(lr.DATA, EMPTY)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
start_copy()
try:
    for _ in range(3): lr.cmd(a='plainMember', wait=0.3)
    for _ in range(40):
        if len(lr.get('/state')['members']) >= 3: break
        time.sleep(0.25)
    d = dump()
    check('three plain players in a band of the check\'s own', len(d['channels']) == 3, [c['id'] for c in d['channels']])
    A, B, C = [c['id'] for c in d['channels']]           # A plays the tone; B is recorded beside A and plays nothing; C has no input chosen
    uid = {c['id']: c['uid'] for c in d['channels']}
    pair = next((c for c in d['outputChoices'] if c >= 1000), None)
    check('the device offers a pair of outputs for the Main mix (%s)' % pair, pair is not None, d['outputChoices'])
    engine('mainoutput %d' % pair)
    for who in (A, B): lr.cmd(a='input', id=who, ch=0, wait=0.2)   # (a take needs an input chosen; the made-up signal stands in for it)
    for who in (A, B, C): lr.cmd(a='mute', id=who, on=True, wait=0.1)   # (out of the Main mix, so only the backing track is heard there; a take is taken before this)
    volume(A, -6); volume(B, -3)
    elsewhere = 'Elsewhere %d' % (time.time() % 100000)
    song = 'Take %d' % (time.time() % 100000)
    lr.studio('new', name=elsewhere, wait=1.0)
    lr.studio('addTrack', name='Kept', kind='audio', member=0, source='wet', wait=0.3)
    lr.studio('save', wait=0.8)
    lr.studio('newSong', name=song, wait=1.0)
    lr.studio('countIn', bars=0)
    tone(A); tone(B, False)
    lr.studio('capture', seconds=1.0, always=True); time.sleep(0.3); lr.studio('capture', file=lr.WORK + '/take-rate.wav', wait=0.4)
    R = RATE[0] = rate_of(lr.WORK + '/take-rate.wav')   # (the capture's file is written at the device's rate)
    tone(A)
    say('   (the device runs at %d Hz: the tone is %.0f Hz)' % (R, R / PERIOD))

    # the backing track: a tone made here, on a track of nobody's; and an empty track to solo
    backing_file = lr.WORK + '/take-backing.wav'
    w = wave.open(backing_file, 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(R)
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * TONE * math.sin(2 * math.pi * i / PERIOD)))[:3] for i in range(R * 40))); w.close()
    lr.studio('addTrack', name='Backing', kind='audio', member=0, source='wet', wait=0.3)
    lr.studio('addTrack', name='Other', kind='audio', member=0, source='wet', wait=0.3)
    st = state()
    backing, other = named(st, 'Backing')['id'], named(st, 'Other')['id']
    lr.studio('addClip', track=backing, file=backing_file, start=0, length=R * 40, offset=0, wait=0.5)
    st = state()
    check('the song has a backing track with a 40 s tone and an empty track beside it', st['project'] == song and len(by_id(st, backing)['clips']) == 1 and by_id(st, other)['clips'] == [],
          (st['project'], [t['name'] for t in st['tracks']]))
    slope = 1.0 / min(st['deviceBlock'], round(R * 0.005))   # (the steepest a ramp is: a level's over one block, a start or stop's over 5 ms)
    may_step = TONE * math.sqrt(OWN_STEP ** 2 + slope ** 2) * 1.05
    say('   (blocks of %d samples: a step in the Main mix may be %.6f, the tone\'s own being %.6f; an unramped change of level would be up to %.6f)'
        % (st['deviceBlock'], may_step, TONE * OWN_STEP, TONE * 0.75))

    # ---------------------------------------------------------------------------------------------------------
    say('--- what the Studio\'s Record take would record')
    check('nothing armed: the band, and C (no input chosen) would be left out: %s' % (target(st),),
          target(st) == (True, 'Band', []) and [(l['uid'], l['why']) for l in st['recordTarget']['leftOut']] == [(uid[C], 'No input chosen')]
          and "'s " in st['recordTarget']['leftOut'][0]['name'], st['recordTarget'])
    lr.studio('arm', member=A, on=True, wait=0.3); lr.studio('arm', member=B, on=True, wait=0.3)
    st = state()
    ownA, dryA, ownB = of(st, uid[A], 'wet', False), of(st, uid[A], 'dry', False), of(st, uid[B], 'wet', False)
    check('A and B armed (four tracks: each a wet one and its dry copy): "2 tracks", named by their wet tracks: %s' % (target(st),),
          None not in (ownA, dryA, ownB) and len(armed(st)) == 4 and target(st) == (False, '2 tracks', [ownA['name'], ownB['name']]), armed(st))
    check('C is still named as left out of a band take', [l['uid'] for l in st['recordTarget']['leftOut']] == [uid[C]])
    lr.studio('arm', member=B, on=False, wait=0.3)
    st = state()
    check('only A armed: "1 track": %s' % (target(st),), target(st) == (False, '1 track', [ownA['name']]) and len(armed(st)) == 2)
    OWN = ownA['id']

    # ---------------------------------------------------------------------------------------------------------
    say('--- a take of the armed track, from 1 s in, through the Studio\'s Record take; the backing track changed while it is recorded')
    f = lr.WORK + '/take-armed.wav'
    lr.studio('locate', pos=R); lr.studio('capture', seconds=40.0); lr.studio('resetCounters')
    st0 = state()
    lr.studio('recordTake'); began = time.time()
    st = state()
    check('Record take with A armed records A\'s track, not the band (says %s)' % (target(st),), st['recording'] and not st['recordingBand'] and target(st) == (False, '1 track', [ownA['name']]))
    refused(st, backing, other, song, elsewhere, B)
    changes(backing, other, -12.0, -0.5)
    lr.studio('stop', wait=1.2); ran = time.time() - began - 1.2
    lr.studio('capture', file=f, wait=0.6)
    st = state()
    check('Stop: the take is on A\'s track, and the playhead is back where the timeline started rolling, 1 s (at %s)' % st['position'],
          not st['recording'] and len(by_id(st, OWN)['clips']) == 1 and st['position'] == R, (st['recording'], st['position'], st['notice']))
    check('A\'s tracks, armed by hand, are still armed; nothing else is', armed(st) == armed(st0), armed(st))
    b = by_id(st, backing)
    check('the backing track is as it was left: -12 dB, half left, not muted', near(b['gainDb'], -12) and near(b['pan'], -0.5) and not b['mute'] and not by_id(st, other)['solo'], (b['gainDb'], b['pan'], b['mute']))
    states = [at(0, 0), at(-12, 0), at(-12, -0.5), (0.0, 0.0)]
    h = heard(f, states)
    check('the Main mix heard each change as it was made: 0 dB, -12 dB, half left, muted, back, silenced by a solo, back (%d periods, %d on the way)' % (h['periods'], h['moving']),
          h['order'] == [0, 1, 2, 3, 2, 3, 2] and h['moving'] < 400, h)
    check('and every change was ramped: the largest step is %.6f, no larger than the tone\'s own with a ramp\'s slope (%.6f)' % (h['step'], may_step), 0 < h['step'] <= may_step)
    counters('the take', st)
    whole('A\'s take', st, by_id(st, OWN)['clips'][0], ran)
    check('the take is the last undo step ("%s")' % st['undo'], st['undo'] == 'Record take')
    lr.studio('undo', wait=0.3)
    st = state()
    check('undone, the take is gone and the changes made during it stand; the next step back is the last of them ("%s")' % st['undo'],
          by_id(st, OWN)['clips'] == [] and near(by_id(st, backing)['gainDb'], -12) and st['undo'] == 'Unsolo track')
    lr.studio('redo', wait=0.3)
    st = state()
    check('redone, the take is back', len(by_id(st, OWN)['clips']) == 1 and st['undo'] == 'Record take')

    # ---------------------------------------------------------------------------------------------------------
    say('--- punch (6 s to 8 s): Stop puts the playhead back at the start of the run-up, 2 s')
    lr.studio('punch', **{'from': 6 * R, 'to': 8 * R, 'on': True}); lr.studio('locate', pos=R // 2)
    lr.studio('recordTake')
    for _ in range(100):
        time.sleep(0.1)
        st = lr.get('/state')['studio']
        if st['position'] >= 6 * R + R // 2: break
    check('the punch is being recorded (at %.2f s)' % (st['position'] / R), st['recording'] and 6 * R <= st['position'] < 8 * R)
    lr.studio('stop', wait=1.0)
    st = state()
    check('stopped inside the punch: the playhead is at 2 s (at %s)' % st['position'], not st['recording'] and st['position'] == 2 * R and len(by_id(st, OWN)['clips']) >= 2, (st['position'], st['notice']))
    lr.studio('locate', pos=R // 2); lr.studio('recordTake')
    for _ in range(140):
        time.sleep(0.1)
        st = lr.get('/state')['studio']
        if not st['recording'] and st['position'] > 8 * R: break
    check('a punch that runs its course ends by itself and leaves the timeline playing (at %.2f s)' % (st['position'] / R),
          not st['recording'] and st['playing'] and st['position'] > 8 * R, (st['recording'], st['playing'], st['position']))
    lr.studio('stop', wait=0.8)
    st = state()
    check('the Stop that ends that playing goes back to 2 s too (at %s)' % st['position'], not st['playing'] and st['position'] == 2 * R)
    lr.studio('punch', **{'from': 0, 'to': 0, 'on': False})
    own_clips = len(by_id(st, OWN)['clips'])

    # ---------------------------------------------------------------------------------------------------------
    say('--- Record take from a phone, with A\'s Studio track still armed: the band, from the top')
    f = lr.WORK + '/take-band.wav'
    # (A's own track holds the takes made above and is not one of the band's: it would play under the band take, as a
    #  backing track does. Muted, and still armed, so that the backing tone is the only thing in the Main mix.)
    door(OWN, 'mute', True, wait=0.2)
    lr.studio('locate', pos=3 * R); lr.studio('capture', seconds=40.0); lr.studio('resetCounters')
    st0 = state()
    check('before it, the Studio\'s own Record take would record A\'s track (muted, and still armed): %s' % (target(st0),),
          target(st0) == (False, '1 track', [ownA['name']]) and by_id(st0, OWN)['mute'] and by_id(st0, OWN)['armed'])
    lr.cmd(a='bandRecord'); began = time.time()
    st = state()
    bandA, bandB = of(st, uid[A], 'wet', True), of(st, uid[B], 'wet', True)
    check('it records the band (a band take, "%s")' % st['takeName'], st['recording'] and st['recordingBand'] and None not in (bandA, bandB), st['notice'])
    in_folder = sorted(t['id'] for t in st['tracks'] if t['parent'] == st['bandFolder'] and st['bandFolder'] != 0)
    check('R is lit on the band\'s four tracks and on nothing else: A\'s own track is not being recorded', armed(st) == in_folder and len(in_folder) == 4, armed(st))
    check('while it runs the target reads the band, with C left out: %s' % (target(st),),
          target(st) == (True, 'Band', []) and [l['uid'] for l in st['recordTarget']['leftOut']] == [uid[C]])
    check('C, with no input chosen, has no track in it', not any(t['member'] == uid[C] for t in st['tracks']))
    refused(st, backing, other, song, elsewhere, B)
    changes(backing, other, -6.0, 0.5, drag=True)
    lr.studio('stop', wait=1.2); ran = time.time() - began - 1.2
    lr.studio('capture', file=f, wait=0.6)
    st = state()
    check('Stop: one band take, and the playhead is at the top (at %s)' % st['position'], not st['recording'] and len(st['bandTakes']) == 1 and st['position'] == 0, (st['position'], st['notice']))
    check('R is out on the band\'s tracks, and A\'s own tracks are armed again as they were', armed(st) == armed(st0) and len(armed(st)) == 2, armed(st))
    check('A\'s own track was not recorded by it (still %d clips); the band\'s tracks each hold the take' % own_clips,
          len(by_id(st, OWN)['clips']) == own_clips and len(by_id(st, bandA['id'])['clips']) == 1 and len(by_id(st, bandB['id'])['clips']) == 1)
    states = [at(-12, -0.5), at(-6, -0.5), at(-6, 0.5), (0.0, 0.0)]
    h = heard(f, states)
    check('the Main mix heard each change: -12 dB half left, -6 dB (dragged there), half right, muted, back, silenced by a solo, back (%d periods, %d on the way)' % (h['periods'], h['moving']),
          h['order'] == [0, 1, 2, 3, 2, 3, 2] and h['moving'] < 1000, h)
    check('and every change was ramped: the largest step is %.6f (may be %.6f)' % (h['step'], may_step), 0 < h['step'] <= may_step)
    counters('the band take', st)
    whole('A\'s part of the band take', st, by_id(st, bandA['id'])['clips'][0], ran)
    check('the band take is the last undo step ("%s")' % st['undo'], st['undo'] == 'Record take')
    lr.studio('undo', wait=0.3)
    st = state()
    check('undone alone: the take is gone, the folder and tracks made for it stay, the changes stand ("%s" is next)' % st['undo'],
          st['bandTakes'] == [] and by_id(st, bandA['id']) is not None and by_id(st, bandA['id'])['clips'] == [] and near(by_id(st, backing)['gainDb'], -6) and st['undo'] == 'Unsolo track')
    lr.studio('redo', wait=0.3)
    st = state()
    check('redone, the band take is back', len(st['bandTakes']) == 1 and len(by_id(st, bandA['id'])['clips']) == 1)
    check('the band\'s wet tracks were made at their players\' levels (A -6 dB, B -3 dB)', near(by_id(st, bandA['id'])['gainDb'], -6) and near(by_id(st, bandB['id'])['gainDb'], -3))

    say('--- a drag is one undo step')
    door(backing, 'gainDb', -5.0, wait=0.1); door(backing, 'gainDb', -4.0, same=True, wait=0.1); door(backing, 'gainDb', -3.0, same=True, wait=0.1)
    answer = door_answer(backing, 'gainDb', -3.0)
    st = state()
    check('three steps of one drag leave the level at -3 dB; the same value again is done with no new step', near(by_id(st, backing)['gainDb'], -3) and answer == 1 and st['undo'] == 'Track level')
    lr.studio('undo', wait=0.3)
    st = state()
    check('one undo takes the whole drag back: -6 dB, and the band take is the step before it', near(by_id(st, backing)['gainDb'], -6) and st['undo'] == 'Record take', (by_id(st, backing)['gainDb'], st['undo']))

    # ---------------------------------------------------------------------------------------------------------
    say('--- nothing armed: the Studio\'s Record take records the band. A wet track changed during its own take keeps the Studio\'s level')
    lr.studio('arm', member=A, on=False, wait=0.3)
    volume(A, -10); volume(B, -9)
    st0 = state()
    check('with nothing armed the target is the band: %s' % (target(st0),), target(st0) == (True, 'Band', []) and armed(st0) == [])
    lr.studio('locate', pos=5 * R); lr.studio('resetCounters')
    lr.studio('recordTake'); began = time.time()
    st = state()
    check('it is a band take', st['recording'] and st['recordingBand'], st['notice'])
    saves = st['saves']
    door(bandA['id'], 'gainDb', -3.5)
    time.sleep(4.2)   # (longer than the 3 s after which an edit is saved by itself when nothing is being recorded)
    st = state()
    check('nothing is saved by itself during the take: the change is still only in memory (%s saves, as when the take began)' % st['saves'],
          st['recording'] and st['dirty'] and st['saves'] == saves, (saves, st['saves'], st['dirty']))
    lr.studio('stop', wait=1.2)
    st = state()
    a, b2 = by_id(st, bandA['id']), by_id(st, bandB['id'])
    check('Stop: two band takes, the playhead at the top', not st['recording'] and len(st['bandTakes']) == 2 and st['position'] == 0, (st['position'], st['notice']))
    check('A\'s track, moved to -3.5 dB during the take, kept that and what it took before (-6 dB): %s' % ((a['gainDb'], a.get('recordedDb')),),
          near(a['gainDb'], -3.5) and near(a.get('recordedDb'), -6) and not a['levelUntouched'])
    check('B\'s track, untouched, took B\'s level again (-9 dB): %s' % ((b2['gainDb'], b2.get('recordedDb')),), near(b2['gainDb'], -9) and near(b2.get('recordedDb'), -9))
    counters('the second band take', st)
    for _ in range(40):
        if not st['dirty']: break
        time.sleep(0.25); st = lr.get('/state')['studio']
    check('and once it has stopped the song is saved', not st['dirty'])

    say('--- outside a take the refused things work (so their refusal above was the take\'s doing)')
    lr.studio('addEffect', track=backing, plugin='No plugin', wait=0.5)
    st = state()
    check('an effect is added to the backing track', len(by_id(st, backing)['effects']) == 1, by_id(st, backing)['effects'])
    lr.studio('undo', wait=0.3)
    folders = sum(1 for t in state()['tracks'] if t['kind'] == 'folder')
    run('do newfolder')
    st = state()
    check('a folder is added', sum(1 for t in st['tracks'] if t['kind'] == 'folder') == folders + 1 and by_id(st, backing)['effects'] == [])
    lr.studio('undo', wait=0.3)

    # ---------------------------------------------------------------------------------------------------------
    say('--- saved in the middle of a take, then the copy killed: the take is put back on the song as it was saved')
    lr.studio('save', wait=0.8)
    lr.studio('recordTake', wait=1.5)
    door(backing, 'gainDb', -7.0, wait=0.3)
    lr.studio('save', wait=1.0)
    st = state()
    journal = st['folder'] + '/recording.xml'
    check('the third band take is being recorded, and the save was made (not dirty)', st['recording'] and st['recordingBand'] and not st['dirty'], (st['recording'], st['dirty'], st['notice']))
    on_disk = ET.parse(st['folder'] + '/project.xml').getroot()
    saved_backing = next((t for t in on_disk.findall('TRACK') if t.get('name') == 'Backing'), None)
    saved_a = next((t for t in on_disk.findall('TRACK') if t.get('id') == str(bandA['id'])), None)
    check('the song on disk has the level set during the take (-7 dB), no clip of the take yet, and the journal is still beside it',
          saved_backing is not None and near(float(saved_backing.get('gainDb')), -7) and os.path.exists(journal)
          and saved_a is not None and len(saved_a.findall('CLIP')) == 2, (os.path.exists(journal), saved_a is not None and len(saved_a.findall('CLIP'))))
    time.sleep(1.0)
    pid = int(open(lr.WORK + '/pid').read())
    os.kill(pid, signal.SIGKILL)                          # (this check's own copy, by its process id: the crash)
    try: os.waitpid(pid, 0)
    except ChildProcessError: pass
    time.sleep(1.0)
    start_copy()
    st = lr.get('/state')['studio']
    check('the copy came back with the song open and the journal gone', st['project'] == song and not os.path.exists(journal), (st['project'], os.path.exists(journal)))
    a = next((t for t in st['tracks'] if t['id'] == bandA['id']), None)
    check('the take was put back: three band takes, three clips on A\'s track', a is not None and len(a['clips']) == 3 and len(st['bandTakes']) == 3, (a and len(a['clips']), len(st['bandTakes'])))
    check('with the backing track at the -7 dB it was given during the take', near(by_id(st, backing)['gainDb'], -7), by_id(st, backing)['gainDb'])
    check('and nobody left armed', armed(st) == [], armed(st))
finally:
    lr.stop()

say()
say('ALL PASS %d' % count[0] if not failures else '%d of %d FAILED:\n  ' % (len(failures), count[0]) + '\n  '.join(failures))
sys.exit(1 if failures else 0)
