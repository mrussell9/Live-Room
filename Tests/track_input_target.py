# Studio: what Record take says and does with tracks of no one, and a take of one put back after a crash
# (docs/track-inputs-plan.md section 4 and 10, step 6).
#
#   1. Nobody in the band, nothing armed: Record take refuses with the next step (never "nobody in the band"), and the
#      state names no target. One armed track of no one: "1 track". Two: "2 tracks". Disarmed again: the refusal names the
#      button. A track that is armed is recorded by Record take: the band is not asked for.
#   2. A player in the room and a track of no one both armed: Record take records both (what it names). `recordBand` (the Stage,
#      the Mixes tab, a phone) records the band only: the track is not recorded, and arming is put back as it was.
#   3. The copy killed in the middle of a take on a track of no one: the journal names the track with no player; after the
#      restart the take is on the track, whole to the sample, the track still has its input and one clip of it, the journal
#      is gone. Killed in a count-in (nothing written): nothing is laid. The track gone from the saved song (as if added
#      after the last save): made again with the take on it, never a second track of no one, the journal gone.
#
# One silent test copy at a time, with a band of its own (nobody in it, then one made-up player). Made-up impulses stand
# in for the interface's inputs (`studio do=inputSignal`, and `signal` for the player). Nothing of the real band is read.
#   python3 Tests/track_input_target.py
import os, signal, sys, time, wave
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def state():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def by_id(st, i): return next((t for t in st['tracks'] if t['id'] == i), None)
def by_name(st, n): return next((t for t in st['tracks'] if t['name'] == n), None)
def armed(st): return sorted(t['name'] for t in st['tracks'] if t['armed'])
def target(st): return (st['recordTarget']['band'], st['recordTarget']['words'], st['recordTarget']['tracks'])

PERIOD = 12000
def signal_in(input_number, mode, level=0.5, delay=0):
    lr.studio('inputSignal', input=input_number, mode=mode, period=PERIOD, delay=delay, level=level, wait=0.15)
def loop(st): return st['graphLatency'] + st['deviceOut'] + st['deviceBlock'] + st['deviceIn']

def pcm(path):
    w = wave.open(path); width, channels, data = w.getsampwidth(), w.getnchannels(), w.readframes(w.getnframes()); w.close()
    scale = float(1 << (8 * width - 1)); step = width * channels
    return channels, [int.from_bytes(data[i:i + width], 'little', signed=True) / scale for i in range(0, len(data) - step + 1, step)]

def killed():
    """this check's own copy, by its process id: the crash"""
    pid = int(open(lr.WORK + '/pid').read())
    os.kill(pid, signal.SIGKILL)
    try: os.waitpid(pid, 0)
    except ChildProcessError: pass
    time.sleep(1.0)

def restart():
    lr.start(wait_for_kit=False); time.sleep(3.0)

def wait_for(test, seconds=10):
    for _ in range(int(seconds * 10)):
        if test(): return True
        time.sleep(0.1)
    return False

def on_timeline(st, clip, above=0.2):
    channels, data = pcm(st['folder'] + '/media/' + clip['file'])
    return channels, [clip['start'] + (i - clip['offset']) for i, x in enumerate(data) if abs(x) > above and i >= clip['offset']], data

lr.own_band()
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    check('nobody in the band', lr.get('/state')['members'] == [], lr.get('/state')['members'])
    song = 'Target %d' % (time.time() % 100000)
    lr.studio('new', name=song, wait=1.0)
    lr.studio('countIn', bars=0)
    st = state()
    R = int(st.get('deviceRate', 0))
    if R <= 0 or st['trackInputs'] < 1:
        print('SKIPPED: this Mac offers the test copy no audio input (%d wired, device rate %d)' % (st['trackInputs'], R))
        sys.exit(lr.SKIPPED)
    if st['trackInputs'] < 2:
        lr.studio('pretendInputs', count=2, wait=0.3)
        say('   (this Mac has one input: the copy is told to take a second as there; a made-up signal stands in for each)')
    for i in (0, 1): signal_in(i, 'silence')   # (from here on the interface's own inputs are never what a track takes)

    say('== 1. nothing armed and nobody in the band')
    st = state()
    check('Record take names no target (the song has no track)', st['recordTarget']['words'] == '' and st['recordTarget']['band'] is True, target(st))
    lr.studio('recordTake', wait=0.4)
    st = state()
    check('it refuses: %r' % st['notice'], not st['recording'] and st['notice'] == 'Nothing to record yet: add a track (+ Track) or add the band on the Stage.', st['notice'])
    check('...and not with "nobody in the band"', 'nobody' not in st['notice'].lower())
    check('nothing was begun (no tap, no clip, no journal)', st['inputTaps'] == 0 and not os.path.exists(st['folder'] + '/recording.xml') if st.get('folder') else st['inputTaps'] == 0)

    say('== 2. armed tracks of no one')
    lr.studio('addAudioTrack', name='One', left=0, wait=0.4)
    st = state(); one = st['trackInput']
    check('one armed track: "1 track", named', target(st) == (False, '1 track', ['One']), target(st))
    lr.studio('addAudioTrack', name='Two', left=1, wait=0.4)
    st = state(); two = st['trackInput']
    check('two armed tracks: "2 tracks"', target(st) == (False, '2 tracks', ['One', 'Two']), target(st))
    lr.studio('armTrack', track=one, on=False, wait=0.2); lr.studio('armTrack', track=two, on=False, wait=0.2)
    st = state()
    check('both disarmed: no target again', target(st)[1] == '' and armed(st) == [], (target(st), armed(st)))
    lr.studio('recordTake', wait=0.4)
    st = state()
    check('Record take refuses and says which button: %r' % st['notice'], not st['recording'] and st['notice'] == "Nothing to record yet: turn on a track's record button (R), or add the band on the Stage.", st['notice'])
    lr.studio('removeTrack', track=two, wait=0.3)
    lr.studio('recordTake', wait=0.4)
    st = state()
    check('with one track that could be armed it is named: %r' % st['notice'], not st['recording'] and st['notice'] == "Nothing to record yet: turn on One's record button (R), or add the band on the Stage.", st['notice'])
    lr.studio('armTrack', track=one, on=True, wait=0.2)
    st = state()
    signal_in(0, 'impulses', delay=loop(st))
    lr.studio('locate', pos=0); lr.studio('recordTake', wait=0.6)
    during = state()
    check('Record take records the armed track: a take, not a band take', during['recording'] and not during['recordingBand'] and during['inputTaps'] == 1, (during['recording'], during['recordingBand'], during['inputTaps']))
    time.sleep(1.2); lr.studio('stop', wait=1.5)
    st = state()
    check('it has one clip, and no band take was made', len(by_id(st, one)['clips']) == 1 and len(st['bandTakes']) == 0, (len(by_id(st, one)['clips']), len(st['bandTakes'])))
    signal_in(0, 'silence')

    say('== 3. a player in the room, and the band\'s Record take')
    lr.cmd(a='plainMember', wait=0.3)
    wait_for(lambda: len(lr.get('/state')['members']) >= 1)
    members = lr.get('/state')['members']
    check('one made-up player', len(members) == 1, members)
    A = members[0]['id']
    lr.studio('signal', member=A, mode='silence', level=0.3, frequency=440, period=PERIOD, delay=0, wait=0.3)
    lr.cmd(a='input', id=A, ch=0, wait=0.6)
    lr.studio('trackInput', track=one, left=1, wait=0.3)   # (the track on input 2: not the player's)
    lr.studio('armTrack', track=one, on=True, wait=0.3)
    st = state()
    before = armed(st)
    say('        armed before: %s; Record take would say: %s' % (before, target(st)))
    check('the track is armed and Record take names it (a player is in the room: it records armed tracks if any can be recorded)',
          'One' in before and st['recordTarget']['band'] is False and 'One' in st['recordTarget']['tracks'], target(st))
    signal_in(1, 'impulses', level=0.4, delay=loop(st)); lr.studio('signal', member=A, mode='impulses', level=0.3, frequency=440, period=PERIOD, delay=loop(st), wait=0.3)
    clips_one = len(by_id(st, one)['clips'])
    lr.studio('recordBand', wait=1.0)
    during = state()
    check('recordBand records a band take', during['recording'] and during['recordingBand'], (during['recording'], during['recordingBand'], during['notice']))
    say('        during the pass the armed tracks are: %s; taps %s' % (armed(during), during['inputTaps']))
    check('...the track of no one is not part of it: no tap on its input', during['inputTaps'] == 0, during['inputTaps'])
    check('...and not armed for its length (the pass arms only the band)', 'One' not in armed(during), armed(during))
    check('...it is still named in what is recorded? the take names the band only: %s' % (during['recordTarget']['tracks'],), during['recordTarget']['band'] is True, target(during))
    time.sleep(1.5); lr.studio('stop', wait=2.0)
    st = state()
    check('the band take is one in "Full band takes"', len(st['bandTakes']) == 1, st['bandTakes'])
    check('the track of no one has no new clip (it has its one from before: %d)' % clips_one, len(by_id(st, one)['clips']) == clips_one, len(by_id(st, one)['clips']))
    theirs = [t for t in st['tracks'] if t['member'] and t['clips']]
    check('the player\'s tracks have their takes (%s)' % [t['name'] for t in theirs], len(theirs) >= 1)
    after = armed(st)
    check('arming is as it was before the pass: %s' % after, after == before, (before, after))
    check('Record take names the track again', st['recordTarget']['band'] is False and 'One' in st['recordTarget']['tracks'], target(st))
    check('nothing dropped, no late block (dropped %s, late %s)' % (st['dropped'], st['lateBlocks']), st['dropped'] == 0 and st['lateBlocks'] == 0)
    signal_in(1, 'silence'); lr.studio('signal', member=A, mode='silence', level=0.3, frequency=440, period=PERIOD, delay=0, wait=0.2)
    lr.cmd(a='removeMember', owner=A, wait=0.8)
    wait_for(lambda: len(lr.get('/state')['members']) == 0)
    check('the player is taken out again', lr.get('/state')['members'] == [], lr.get('/state')['members'])

    say('== 4. the copy killed in the middle of a take on a track of no one')
    lr.studio('armTrack', track=one, on=False, wait=0.2)
    lr.studio('addAudioTrack', name='Alone', left=0, wait=0.4)
    st = state(); T = st['trackInput']
    check('"Alone" is armed on input 1', by_id(st, T)['armed'] and by_id(st, T)['input'] == 0, by_id(st, T))
    folder = st['folder']; journal = folder + '/recording.xml'
    D = loop(st)
    signal_in(0, 'impulses', level=0.5, delay=D)
    lr.studio('locate', pos=0); lr.studio('recordTake', wait=1.0)
    st = state()
    check('recording through one tap', st['recording'] and st['inputTaps'] == 1, (st['recording'], st['inputTaps'], st['notice']))
    time.sleep(3.0)
    j = ET.parse(journal).getroot() if os.path.exists(journal) else None
    take = j.find('Take') if j is not None else None
    say('        the journal: %s' % (ET.tostring(take).decode().strip() if take is not None else None))
    check('the journal names the track with no player (member empty, kind audio, the track\'s id)',
          take is not None and take.get('member') == '' and take.get('kind') == 'audio' and take.get('track') == str(T) and take.get('name') == 'Alone', take is not None and take.attrib)
    check('...and the song was saved when the take began (the track is in the file)', any(t.get('id') == str(T) for t in ET.parse(folder + '/project.xml').getroot().iter('TRACK')))
    time.sleep(0.5)
    killed()
    restart()
    st = state()
    t = by_id(st, T)
    check('the copy came back with the song open and the journal gone', st['project'] == song and not os.path.exists(journal), (st['project'], os.path.exists(journal)))
    check('the track is there once, with its input (%s)' % (t and t['input']), t is not None and sum(1 for x in st['tracks'] if x['name'] == 'Alone') == 1 and t['input'] == 0, t)
    check('the take is on it: one clip', t is not None and len(t['clips']) == 1, t and t['clips'])
    if t is not None and t['clips']:
        clip = t['clips'][0]
        channels, at, data = on_timeline(st, clip)
        seconds = clip['length'] / float(R)
        say('        the clip: from %d, %.2f s long (the copy ran the take for about 4.5 s), impulses at %s' % (clip['start'], seconds, at[:6]))
        check('...it starts where the take began and is a stretch of the take (%.2f s)' % seconds, clip['start'] == 0 and 1.5 < seconds < 5.0, (clip['start'], seconds))
        wanted = [p for p in range(0, clip['start'] + clip['length'] - D, PERIOD)]
        check('...one channel, every impulse where it was played, to the sample (%d of them)' % len(at), channels == 1 and len(at) >= 3 and at[:len(wanted)] == wanted[:len(at)] and all(a % PERIOD == 0 for a in at), (at, wanted))
        check('...the file is whole to its end: the last impulse is within a period of the clip\'s end', at and clip['start'] + clip['length'] - at[-1] <= PERIOD + 2 * D + 3000, (at[-1:], clip['length']))
    check('the song is saved again and the recovery is one undo step named "Recovered recording"', not st['dirty'] or st['undo'] == 'Recovered recording', (st['dirty'], st['undo']))
    check('nobody left in a take: not recording, no tap', not st['recording'] and st['inputTaps'] == 0, (st['recording'], st['inputTaps']))
    say('        after recovery: armed %s, input %s, monitor %s' % (t and t['armed'], t and t['input'], t and t['monitor']))
    signal_in(0, 'impulses', level=0.5, delay=D)
    lr.studio('armTrack', track=T, on=True, wait=0.3)
    lr.studio('locate', pos=0); lr.studio('recordTake', wait=0.8)
    st = state()
    check('the recovered track records another take (it is a whole track)', st['recording'] and st['inputTaps'] == 1, (st['recording'], st['notice']))
    time.sleep(1.2); lr.studio('stop', wait=1.5)
    check('...now two clips, the second a take over the first (take group)', len(by_id(state(), T)['clips']) >= 2, len(by_id(state(), T)['clips']))
    signal_in(0, 'silence')

    say('== 5. killed in a count-in: nothing was written')
    lr.studio('countIn', bars=2)
    st = state(); clips_before = len(by_id(st, T)['clips'])
    signal_in(0, 'impulses', level=0.5, delay=D)
    lr.studio('locate', pos=0); lr.studio('recordTake', wait=0.6)
    st = state()
    check('counting in', st['countingIn'] and st['recording'], (st['countingIn'], st['recording']))
    media_before = sorted(os.listdir(st['folder'] + '/media'))
    time.sleep(0.5)
    killed()
    restart()
    st = state(); t = by_id(st, T)
    check('the song is back, the journal gone', st['project'] == song and not os.path.exists(st['folder'] + '/recording.xml'), (st['project'], os.path.exists(st['folder'] + '/recording.xml')))
    check('no clip was laid by a take that wrote nothing (%d before, %d now)' % (clips_before, len(t['clips'])), len(t['clips']) == clips_before, len(t['clips']))
    left_over = [f for f in os.listdir(st['folder'] + '/media') if f not in media_before]
    empty = [f for f in left_over if os.path.getsize(st['folder'] + '/media/' + f) < 4096]
    say('        files the count-in left in media: %s' % left_over)
    check('...and no empty file left behind', empty == [], empty)

    say('== 6. the track gone from the saved song: made again with its take')
    lr.studio('countIn', bars=0)
    signal_in(0, 'impulses', level=0.5, delay=D)
    lr.studio('locate', pos=0); lr.studio('recordTake', wait=1.0)
    st = state(); folder = st['folder']; journal = folder + '/recording.xml'
    check('recording again', st['recording'], st['notice'])
    time.sleep(2.5)
    killed()
    tree = ET.parse(folder + '/project.xml'); root = tree.getroot()
    removed = False
    for parent in root.iter():
        for child in list(parent):
            if child.tag == 'TRACK' and child.get('id') == str(T): parent.remove(child); removed = True
    tree.write(folder + '/project.xml', encoding='utf-8', xml_declaration=True)
    check('(the song file now has no track "Alone": as if it was added after the last save)', removed)
    restart()
    st = state()
    again = [x for x in st['tracks'] if x['name'] == 'Alone']
    check('the journal is gone', not os.path.exists(journal), os.path.exists(journal))
    check('"Alone" is made again, once, with the take on it', len(again) == 1 and len(again[0]['clips']) == 1, [(x['name'], len(x['clips'])) for x in st['tracks']])
    if again:
        a = again[0]
        say('        made again: input %s, armed %s, member %r, kind %s' % (a['input'], a['armed'], a['member'], a['kind']))
        check('...a track with no player, and not a second one (%d tracks named Alone)' % len(again), a['member'] == '' and a['kind'] == 'audio')
        if a['clips']:
            channels, at, data = on_timeline(st, a['clips'][0])
            check('...its take whole to the sample (impulses at %s)' % at[:4], len(at) >= 2 and all(p % PERIOD == 0 for p in at), at)
        say('        (the journal holds no input: a track made again from it has %s)' % ('input %d' % a['input'] if a['input'] >= 0 else 'none, and says so'))
finally:
    lr.stop()

print()
print('ALL PASS %d' % count[0] if not failures else 'FAILED %d of %d:\n  ' % (len(failures), count[0]) + '\n  '.join(failures))
sys.exit(1 if failures else 0)
