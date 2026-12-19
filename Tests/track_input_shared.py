# Studio: one interface input, taken by more than one (docs/track-inputs-plan.md 2.2, 2.4; step 3: the engine).
#
#   A track of nobody's on input 1 is heard. A player added afterwards on the same input: the track says whose input
#   it also is, and left to itself is no longer heard there (the player's own way is how it is heard: twice would be
#   louder and hollow); "always" brings it back, on top. Both recorded in one take: each has a file of its own with
#   the same impulses at the same places, to the sample. Two tracks on one input: two files. The player gone again:
#   the track's input is heard as before.
#
# One silent test copy with a band of its own: nobody at first, then one made-up player. Made-up signals stand in for
# the interface's input on both ways in (`studio do=inputSignal` for the tracks, `do=signal` for the player): the
# interface's own input is never heard or recorded. Nothing of the real band is read.
#   python3 Tests/track_input_shared.py
import math, os, sys, time, wave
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

PERIOD = 48
BEAT = 12000
F = lr.WORK + '/own-input-shared.wav'
R = 48000

def size(x):
    mid = x[len(x) // 4: 3 * len(x) // 4]
    return math.sqrt(2 * sum(v * v for v in mid) / max(1, len(mid)))
def heard(seconds=0.5):
    """the tone's size in the Main mix as it is now, on its left"""
    lr.studio('capture', seconds=4.0, always=True, wait=0.05); time.sleep(seconds); lr.studio('capture', file=F, wait=0.4)
    return size(lr.readwav(F)[0])
def near(got, want): return abs(got - want) < max(1e-5, want * 0.03)

def track_signal(mode, level=0.1, delay=0):
    lr.studio('inputSignal', input=0, mode=mode, level=level, frequency=R / PERIOD, period=BEAT, delay=delay, wait=0.2)
def player_signal(who, mode, level=0.2, delay=0):
    lr.studio('signal', member=who, mode=mode, level=level, frequency=R / PERIOD, period=BEAT, delay=delay, wait=0.2)

def impulses_of(st, clip, above=0.1):
    """(channels, where each impulse of the clip's file stands on the timeline, their sizes)"""
    w = wave.open(st['folder'] + '/media/' + clip['file']); n, width, data = w.getnchannels(), w.getsampwidth(), w.readframes(w.getnframes()); w.close()
    x = [int.from_bytes(data[i:i + width], 'little', signed=True) / float(1 << (8 * width - 1)) for i in range(0, len(data) - width * n + 1, width * n)]
    at = [(clip['start'] + (i - clip['offset']), abs(v)) for i, v in enumerate(x) if abs(v) > above and i >= clip['offset']]
    return n, [a for a, _ in at], [v for _, v in at]

lr.own_band()
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    song = 'Shared %d' % (time.time() % 100000)
    lr.studio('new', name=song, wait=1.0)
    lr.studio('countIn', bars=0)
    st = state()
    R = int(st.get('deviceRate', 0))
    if R <= 0 or st['trackInputs'] < 1:
        print('SKIPPED: this Mac offers the test copy no audio input (%d wired, device rate %d)' % (st['trackInputs'], R))
        sys.exit(lr.SKIPPED)

    say('== 1. a track alone on input 1')
    track_signal('sine', 0.1)
    lr.studio('addAudioTrack', name='Mine', wait=0.4)
    T = state()['trackInput']
    t = by_id(state(), T)
    alone = heard()
    check('it is armed, shares its input with nobody and is heard (%.4f for a tone of 0.10)' % alone,
          t['armed'] and t['inputSharedWith'] == '' and t['inputHeard'] and near(alone, 0.1), (t['inputSharedWith'], t['inputHeard'], alone))

    say('== 2. a player added afterwards, on the same input')
    lr.cmd(a='plainMember', wait=0.3)
    for _ in range(40):
        if len(lr.get('/state')['members']) >= 1: break
        time.sleep(0.25)
    members = lr.get('/state')['members']
    check('one made-up player', len(members) == 1, members)
    A = members[0]['id']
    player_signal(A, 'sine', 0.2)                 # (before their input is chosen: the interface's own input is never heard)
    lr.cmd(a='input', id=A, ch=0, wait=0.6)
    st = state(); t = by_id(st, T)
    say('        the track says: also %r' % t['inputSharedWith'])
    check('the track says whose input it also is', "'s " in t['inputSharedWith'] or t['inputSharedWith'] != '', t['inputSharedWith'])
    check('...and left to itself is no longer heard here, still armed and still recordable', t['inputHeard'] is False and t['armed'] and t['canRecord'], t)
    check('there is no free input left on a one-input device, or the next one is offered (%s)' % st['firstFreeInput'], st['firstFreeInput'] != 0, st['firstFreeInput'])
    both = heard()
    check('the Main mix has the player alone (%.4f for their tone of 0.20): the track adds nothing' % both, near(both, 0.2), both)
    lr.cmd(a='mute', id=A, on=True, wait=0.4)
    muted = heard()
    check('...with the player muted there is nothing at all (%.6f)' % muted, muted < 1e-5, muted)
    lr.studio('trackMonitor', track=T, mode='on', wait=0.3)
    forced = heard()
    check('Hear it at always: the track\'s input is heard whoever else has it (%.4f for 0.10)' % forced, near(forced, 0.1) and by_id(state(), T)['inputHeard'], forced)
    lr.studio('trackMonitor', track=T, mode='auto', wait=0.3)
    check('...and back to when armed: not heard', heard() < 1e-5)

    say('== 3. both recorded in one take')
    st = state()
    loop = st['graphLatency'] + st['deviceOut'] + st['deviceBlock'] + st['deviceIn']
    lr.studio('arm', member=A, on=True, wait=0.5)
    st = state()
    theirs = [t for t in st['tracks'] if t['member'] and t['armed']]
    check('the player is armed too (%d track%s of theirs)' % (len(theirs), '' if len(theirs) == 1 else 's'), len(theirs) >= 1 and by_id(st, T)['armed'], [t['name'] for t in theirs])
    say('        Record take would record: %s %s' % (st['recordTarget']['words'], st['recordTarget']['tracks']))
    check('Record take names the track beside the player\'s (whose wet and dry are named once)', st['recordTarget']['band'] is False
          and 'Mine' in st['recordTarget']['tracks'] and len(st['recordTarget']['tracks']) == 2, st['recordTarget'])
    track_signal('impulses', 0.5, loop); player_signal(A, 'impulses', 0.5, loop)   # (the same input: the same impulses, late by the way round)
    lr.studio('resetCounters')
    lr.studio('locate', pos=0); lr.studio('recordTake', wait=0.5)
    check('recording', state()['recording'])
    time.sleep(1.6)
    lr.studio('stop', wait=1.6)
    st = state()
    mine = by_id(st, T)['clips']
    check('the track has its clip', len(mine) == 1, mine)
    n, at, sizes = impulses_of(st, mine[0])
    wanted = [p for p in range(0, mine[0]['start'] + mine[0]['length'] - loop, BEAT) if p >= mine[0]['start']]   # (the made-up impulses are made only while the timeline rolls, each late by the way round: the last stretch of a take, that long, has none)
    check('...one channel, every impulse where it was played, to the sample (%s)' % at[:5], n == 1 and len(at) >= 3 and at == wanted and all(abs(v - 0.5) < 1e-4 for v in sizes), (at, wanted))
    files = {mine[0]['file']}
    for other in [t for t in st['tracks'] if t['member'] and t['clips'] and t['kind'] == 'audio']:
        clip = other['clips'][0]
        _, theirs_at, their_sizes = impulses_of(st, clip)
        files.add(clip['file'])
        check('the player\'s %s track (%s): the same impulses at the same places (%s)' % (other['source'], other['name'], theirs_at[:5]),
              theirs_at == at and all(abs(v - 0.5) < 1e-3 for v in their_sizes), (theirs_at, at))
    check('each has a file of its own (%d files)' % len(files), len(files) >= 2, files)
    check('nothing dropped, no late block (dropped %s, late blocks %s, underruns %s)' % (st['dropped'], st['lateBlocks'], st['underruns']),
          st['dropped'] == 0 and st['lateBlocks'] == 0 and st['underruns'] == 0)

    say('== 4. two tracks on one input')
    lr.studio('arm', member=A, on=False, wait=0.4)
    lr.studio('addAudioTrack', name='Second', left=0, wait=0.4)
    S = state()['trackInput']
    st = state()
    check('a second track on input 1, armed beside the first', by_id(st, S)['input'] == 0 and by_id(st, S)['armed'] and by_id(st, T)['armed'], by_id(st, S))
    check('Record take: 2 tracks', (st['recordTarget']['band'], st['recordTarget']['words']) == (False, '2 tracks'), st['recordTarget'])
    lr.studio('locate', pos=5 * R); lr.studio('recordTake', wait=0.5)
    taps = state()['inputTaps']
    time.sleep(1.4)
    lr.studio('stop', wait=1.6)
    st = state()
    first = [c for c in by_id(st, T)['clips'] if c['start'] >= 5 * R]
    second = by_id(st, S)['clips']
    check('two taps while it ran, none after', taps == 2 and st['inputTaps'] == 0, (taps, st['inputTaps']))
    check('a clip on each', len(first) == 1 and len(second) == 1, (first, second))
    if first and second:
        _, a1, s1 = impulses_of(st, first[0]); _, a2, s2 = impulses_of(st, second[0])
        check('two files', first[0]['file'] != second[0]['file'], (first[0]['file'], second[0]['file']))
        check('...with the same impulses at the same places, on the beat (%s)' % a1[:4], len(a1) >= 3 and a1 == a2 and all(p % BEAT == 0 for p in a1) and s1 == s2, (a1, a2))

    say('== 5. the player gone again')
    track_signal('sine', 0.1)
    lr.studio('armTrack', track=S, on=False, wait=0.2)
    lr.cmd(a='removeMember', owner=A, wait=1.0)
    for _ in range(40):
        if len(lr.get('/state')['members']) == 0: break
        time.sleep(0.25)
    check('nobody in the band again', lr.get('/state')['members'] == [])
    st = state(); t = by_id(st, T)
    check('the track shares its input with nobody and is heard again', t['inputSharedWith'] == '' and t['inputHeard'] is True and t['armed'], t)
    lr.studio('locate', pos=20 * R)   # (clear of the takes: only the input)
    again = heard()
    check('...in the Main mix at its own size (%.4f for 0.10)' % again, near(again, 0.1), again)
    check('input 1 is free of players again (the first free input: %s)' % st['firstFreeInput'], st['firstFreeInput'] == 0, st['firstFreeInput'])
    track_signal('off')
finally:
    lr.stop()

print()
print('ALL PASS %d' % count[0] if not failures else 'FAILED %d of %d:\n  ' % (len(failures), count[0]) + '\n  '.join(failures))
sys.exit(1 if failures else 0)
