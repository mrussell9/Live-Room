# Studio: the editing additions of docs/stage4-plan.md step M5.
#
#   Cut, copy, paste  A clipboard in the arrange view: copies go to the playhead onto the tracks they came from, or onto
#                     the chosen track when they came from one track of its kind; new clips (new id, a take group of
#                     their own); one undo step each; not into another song (refused with a sentence).
#   One take alone    Option-click a take lane (Arrange::auditionTake): that take is heard, and only that track, in place
#                     of what the comp plays. Not an edit. It ends at Stop, at an edit of that track (not of another), and
#                     at endAudition (the next click).
#   Song files        The song's own recordings listed by take, and one placed on an audio track at a snapped place as
#                     one undo step; refused on a MIDI track.
#   Markers           moveMarker snaps and is one undo step; goToMarker moves the playhead there.
#   Auto grid         The finest of bar, beat, 1/2 and 1/4 whose lines are 12 px apart or more, and snapping goes by it.
#
# One silent test copy with a band of its own: one plain player (A) whose input is a made-up tone. The backing track and
# the songs are made here. Nothing of the real band is read. What is heard is the Studio's test capture of the Main mix.
#   python3 Tests/studio_edits.py
import json, math, os, shutil, struct, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-studio-edits'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
NO_PLUGINS = '''<?xml version="1.0" encoding="UTF-8"?>

<KNOWNPLUGINS>
  <PLUGIN name="No plugin (Tests/studio_edits.py)" format="VST3" category="Fx" manufacturer="Tests" version="1"
          file="/nowhere/studio_edits.vst3" uniqueId="1" isInstrument="0" fileTime="0" infoUpdateTime="0" numInputs="2"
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

TONE = 0.05
def db(x): return 20 * math.log10(abs(x) + 1e-12)

def state():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def by_id(st, i): return next((t for t in st['tracks'] if t['id'] == i), None)
def named(st, name): return next((t for t in st['tracks'] if t['name'] == name), None)
def arrange(verb, **c):
    lr.studio('arrange', verb=verb, wait=0.2, **c)
    return state()['arrange']

def heard(name):
    """the Main mix from 0.25 s for 1.5 s: the size of what plays (both tones together), left side"""
    f = lr.WORK + '/edits-' + name + '.wav'
    lr.studio('locate', pos=R // 4); lr.studio('capture', seconds=4.0)
    lr.studio('play'); time.sleep(1.5); lr.studio('stop', wait=0.4)
    lr.studio('capture', file=f, wait=0.6)
    left = lr.readwav(f)[0]
    a, b = len(left) // 4, 3 * len(left) // 4
    return math.sqrt(2 * sum(v * v for v in left[a:b]) / max(1, b - a))

own_folder(lr.DATA, EMPTY)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False)
time.sleep(3)
try:
    lr.cmd(a='plainMember', wait=0.3)
    for _ in range(40):
        if len(lr.get('/state')['members']) >= 1: break
        time.sleep(0.25)
    d = dump()
    A = d['channels'][0]['id']
    pair = next((c for c in d['outputChoices'] if c >= 1000), None)
    engine('mainoutput %d' % pair)
    lr.cmd(a='input', id=A, ch=0, wait=0.2)
    lr.cmd(a='mute', id=A, on=True, wait=0.1)   # (A's live sound out of the Main mix: only the song is heard)
    elsewhere = 'Edits elsewhere %d' % (time.time() % 100000)
    song = 'Edits %d' % (time.time() % 100000)
    lr.studio('new', name=elsewhere, wait=1.0)
    lr.studio('save', wait=0.5)
    lr.studio('newSong', name=song, wait=1.0)
    lr.studio('countIn', bars=0)
    st = state()
    R = int(st.get('deviceRate') or 48000)

    # the backing track: a tone of its own (half the period of A's, at half its size)
    backing_file = lr.WORK + '/edits-backing.wav'
    w = wave.open(backing_file, 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(R)
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * TONE * 0.5 * math.sin(2 * math.pi * i / 50)))[:3] for i in range(R * 4))); w.close()
    lr.studio('addTrack', name='Backing', kind='audio', member=0, source='wet', wait=0.3)
    lr.studio('addTrack', name='Other', kind='audio', member=0, source='wet', wait=0.3)
    lr.studio('addTrack', name='Keys', kind='midi', member=0, source='', wait=0.3)
    st = state()
    backing, other, keys = named(st, 'Backing')['id'], named(st, 'Other')['id'], named(st, 'Keys')['id']
    lr.studio('addClip', track=backing, file=backing_file, start=0, length=R * 4, offset=0, wait=0.5)

    say('--- two takes on A\'s track, the second over the first')
    lr.studio('arm', member=A, on=True, wait=0.3)
    for level in (TONE, TONE / 4):
        lr.studio('signal', member=A, mode='sine', level=level, frequency=R / 100, period=1, delay=0, wait=0.3)
        lr.studio('locate', pos=0); lr.studio('record', wait=0.2); time.sleep(2.5); lr.studio('stop', wait=1.2)
    lr.studio('arm', member=A, on=False, wait=0.3)
    lr.studio('signal', member=A, mode='silence', wait=0.2)
    st = state()
    own = next(t for t in st['tracks'] if t['kind'] == 'audio' and t['source'] == 'wet' and t['member'] != '')
    take1 = [c for c in own['clips'] if c['file'] == own['clips'][0]['file']]
    check('A\'s track holds two takes, the second over the first (take 1 heard only where take 2 is not)',
          len({c['file'] for c in own['clips']}) == 2 and take1[0]['mute'] and not any(c['mute'] for c in own['clips'] if c['file'] != take1[0]['file']), own['clips'])
    check('each recorded clip is named after its track ("%s"); the take carries which one it is, the files keep their own names' % own['name'],
          all(c['name'] == own['name'] for c in own['clips']) and len({c['file'] for c in own['clips']}) == 2, [(c['name'], c['file']) for c in own['clips']])
    both = math.sqrt((TONE / 4) ** 2 + (TONE / 2) ** 2)

    # ---------------------------------------------------------------------------------------------------------
    say('--- one take heard alone')
    h = heard('as-is')
    check('as it is: take 2 with the backing track (%.2f dB, expected %.2f)' % (db(h), db(both)), abs(db(h) - db(both)) < 0.5)
    undo0 = state()['undo']
    a = arrange('audition', track=own['id'], **{'pass': 1})
    st = state()
    check('Option-click take 1: it is heard alone on that track (%s, take %s), and nothing is an undo step' % (a['auditionTrack'], a['auditionPass']),
          a['auditionTrack'] == own['id'] and a['auditionPass'] == 1 and st['audition'] == own['id'] and st['undo'] == undo0 and sorted(st['auditionClips']) == sorted(c['id'] for c in take1))
    h = heard('take1-alone')
    check('take 1 alone is heard: A\'s first take, at its size, and no backing track (%.2f dB, expected %.2f)' % (db(h), db(TONE)), abs(db(h) - db(TONE)) < 0.5)
    check('Stop ended it', state()['audition'] == 0)
    h = heard('after-stop')
    check('then as before (%.2f dB)' % db(h), abs(db(h) - db(both)) < 0.5)
    arrange('audition', track=own['id'], **{'pass': 1})
    lr.studio('set', track=backing, name='gainDb', value=-1.0, wait=0.3)
    check('an edit of another track leaves it', state()['audition'] == own['id'])
    lr.studio('set', track=own['id'], name='gainDb', value=-1.0, wait=0.3)
    check('an edit of its own track ends it', state()['audition'] == 0)
    lr.studio('undo', wait=0.2); lr.studio('undo', wait=0.2)
    arrange('audition', track=own['id'], **{'pass': 2})
    a = arrange('endAudition')
    check('and the next click ends it (endAudition)', state()['audition'] == 0 and a['auditionTrack'] == 0)

    say('--- where an export goes')
    ef = state()['exportsFolder']
    check('unless another is chosen, into a folder of the song\'s name with the band\'s recordings, not the song\'s own folder (here the test copy\'s Recordings, in place of Music > Live Room: "%s")' % ef,
          os.path.realpath(ef) == os.path.realpath(lr.DATA + '/Recordings/' + song) and '/Projects/' not in ef, ef)

    say('--- an export started while a take is heard alone holds the whole song')
    out = lr.WORK + '/edits-export'
    shutil.rmtree(out, ignore_errors=True)
    arrange('audition', track=own['id'], **{'pass': 1})
    check('(take 1 heard alone again)', state()['audition'] == own['id'])
    lr.studio('export', folder=out, wait=0.3, **{'from': R // 4, 'to': R // 4 + int(1.5 * R), 'stems': False})
    for _ in range(300):
        st = state()
        if not st['exporting']: break
        time.sleep(0.1)
    wavs = sorted(f for f in os.listdir(out) if f.endswith('.wav')) if os.path.isdir(out) else []
    size_out = None
    if len(wavs) == 1:
        w = wave.open(out + '/' + wavs[0], 'rb'); ch, width, frames = w.getnchannels(), w.getsampwidth(), w.readframes(w.getnframes()); w.close()
        left = [int.from_bytes(frames[i:i + 3], 'little', signed=True) / 8388608.0 for i in range(0, len(frames), ch * width)] if width == 3 else []
        a_, b_ = len(left) // 4, 3 * len(left) // 4
        size_out = math.sqrt(2 * sum(v * v for v in left[a_:b_]) / max(1, b_ - a_)) if left else None
    check('the export ended the take heard alone and holds the whole mix: take 2 with the backing track (%s dB, expected %.2f; "%s")'
          % ('%.2f' % db(size_out) if size_out else size_out, db(both), st['exported']),
          st['audition'] == 0 and size_out is not None and abs(db(size_out) - db(both)) < 0.5, wavs)

    # ---------------------------------------------------------------------------------------------------------
    say('--- cut, copy, paste')
    st = state()
    original = by_id(st, backing)['clips'][0]
    arrange('select', clips=[original['id']])
    a = arrange('copy')
    check('copied: "%s", and it can be pasted here' % a['status'], a['canPaste'] and a['status'] == 'Copied clip')
    arrange('paste', at=10 * R)
    st = state()
    clips = by_id(st, backing)['clips']
    new = next((c for c in clips if c['id'] != original['id']), None)
    check('pasted at 10 s on the track it came from: a new clip of the same file, its own take group, no band take',
          len(clips) == 2 and new is not None and new['start'] == 10 * R and new['file'] == original['file'] and new['length'] == original['length']
          and new['take'] != original['take'] and new['pass'] == 0, clips)
    check('one undo step ("%s")' % st['undo'], st['undo'] == 'Paste clip')
    arrange('select', clips=[new['id']])
    a = arrange('cut')
    st = state()
    check('cut: the clip is gone and can be pasted (%s)' % st['undo'], len(by_id(st, backing)['clips']) == 1 and a['canPaste'] and st['undo'] == 'Cut clip')
    lr.studio('locate', pos=20 * R)
    arrange('paste')
    st = state()
    check('pasted at the playhead, 20 s', sorted(c['start'] for c in by_id(st, backing)['clips']) == [0, 20 * R])
    for _ in range(3): lr.studio('undo', wait=0.2)
    st = state()
    check('three undos: the backing track as it was', [c['id'] for c in by_id(st, backing)['clips']] == [original['id']])
    arrange('select', clips=[original['id']]); arrange('copy')
    arrange('selectTrack', track=other)
    arrange('paste', at=5 * R)
    st = state()
    check('with another audio track chosen, a clip from one track is pasted onto it', len(by_id(st, other)['clips']) == 1 and by_id(st, other)['clips'][0]['start'] == 5 * R
          and len(by_id(st, backing)['clips']) == 1)
    lr.studio('undo', wait=0.2)
    arrange('selectTrack', track=keys)
    arrange('paste', at=5 * R)
    st = state()
    check('with a MIDI track chosen, an audio clip goes onto its own track', by_id(st, keys)['clips'] == [] and len(by_id(st, backing)['clips']) == 2)
    lr.studio('undo', wait=0.2)
    arrange('selectTrack', track=0)
    lr.studio('switchSong', name=elsewhere, wait=1.0)
    a = arrange('paste', at=0)
    st = state()
    check('in another song it cannot be pasted, and says why ("%s")' % a['status'], not a['canPaste'] and a['status'] == 'Clips can only be pasted into the song they were copied from'
          and all(t['clips'] == [] for t in st['tracks']))
    lr.studio('switchSong', name=song, wait=1.0)
    check('back in its own song it can', arrange('rows')['canPaste'])

    # ---------------------------------------------------------------------------------------------------------
    say('--- song files')
    a = arrange('songFiles')
    files = {f['name']: f for f in a['songFiles']}
    takes = sorted({c['file'] for c in own['clips']}, key=lambda f: f != take1[0]['file'])
    check('the song\'s recordings are listed: the backing file and A\'s two takes, each with its track and length',
          original['file'] in files and all(t in files for t in takes) and files[takes[0]]['track'] == own['name']
          and abs(files[original['file']]['length'] - 4 * R) <= 1, a['songFiles'])
    a = arrange('placeFile', file=takes[0], track=other, start=3 * R + 123)
    st = state()
    placed = by_id(st, other)['clips']
    check('take 1\'s file placed on Other at 3 s (snapped from 3 s and 123 samples), the whole recording, one undo step ("%s")' % st['undo'],
          len(placed) == 1 and placed[0]['start'] == 3 * R and placed[0]['file'] == takes[0] and abs(placed[0]['length'] - files[takes[0]]['length']) <= 1
          and st['undo'].startswith('Place'), placed)
    lr.studio('undo', wait=0.2)
    a = arrange('placeFile', file=takes[0], track=keys, start=0)
    check('refused on a MIDI track, with a sentence ("%s")' % a['status'], by_id(state(), keys)['clips'] == [] and a['status'] == 'A recording goes on an audio track')

    # ---------------------------------------------------------------------------------------------------------
    say('--- markers')
    arrange('addMarker', t=R, name='Verse'); arrange('addMarker', t=4 * R, name='Chorus')
    a = arrange('moveMarker', index=0, t=2 * R + 1000)
    check('Verse dragged to 2 s and 1000 samples lands on the beat, 2 s', [m['t'] for m in a['markers']] == [2 * R, 4 * R], a['markers'])
    st = state()
    check('one undo step ("%s")' % st['undo'], st['undo'] == 'Move marker')
    lr.studio('undo', wait=0.2)
    check('undone: back at 1 s', [m['t'] for m in arrange('rows')['markers']] == [R, 4 * R])
    arrange('goToMarker', index=1)
    check('a click on Chorus moves the playhead there', state()['position'] == 4 * R, state()['position'])

    # ---------------------------------------------------------------------------------------------------------
    say('--- the Auto grid (120 bpm: a beat is half a second)')
    arrange('grid', grid='auto', snap=True)
    seen = []
    for pps, want in ((1500, '1/64 note'), (400, '1/64 note'), (200, '1/32 note'), (100, '1/16 note'), (60, '1/8 note'), (30, '1/4 note'), (10, 'Bar'), (2, 'Bar')):
        a = arrange('zoom', pps=pps)
        seen.append((pps, a['gridInForce']))
        check('at %d px a second Auto is %s (%s)' % (pps, want, a['gridInForce']), a['grid'] == 'Auto' and a['gridInForce'] == want)
    arrange('zoom', pps=30)
    a = arrange('rows', snapOf=int(R * 0.3))
    check('and snapping goes by it: 0.3 s snaps to the beat at 0.5 s (%s)' % a['snapped'], a['snapped'] == R // 2)
    arrange('zoom', pps=400)
    a = arrange('rows', snapOf=int(R * 0.29))
    check('zoomed in to 400 px a second it snaps by the 1/64 note (1/16 beat): 0.29 s to 0.28125 s (%s)' % a['snapped'], a['snapped'] == R * 9 // 32)
    a = arrange('grid', grid='eighth', snapOf=int(R * 0.29))
    check('the 1/32 note grid chosen (1/8 beat, "%s"): 0.29 s snaps to 0.3125 s (%s)' % (a['grid'], a['snapped']), a['grid'] == '1/32 note' and a['snapped'] == R * 5 // 16)
finally:
    lr.stop()

say()
say('ALL PASS %d' % count[0] if not failures else '%d of %d FAILED:\n  ' % (len(failures), count[0]) + '\n  '.join(failures))
sys.exit(1 if failures else 0)
