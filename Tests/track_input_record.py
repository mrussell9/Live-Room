# Studio: a track with no player records an interface input of its own (docs/track-inputs-plan.md, step 3: the engine).
#
#   Nobody in the band. The Main mix has its way out all the same, and a track of nobody's plays into it.
#   A new audio track (Studio::addAudioTrack) is on the first free input, armed, and Record take names it: "1 track".
#   A take: one clip, one file with one channel, every impulse where it was played to the sample, nothing dropped,
#   and the graph's delay what it was before the track existed. A pair: two channels, the sides not swapped.
#   A punch with a count-in. During a take the input cannot be changed. An input the device lacks: named, kept,
#   not armed, left out, no crash. Nothing armed and nobody in the band: Record take says the next step.
#
# One silent test copy with a band of its own (nobody in it). Made-up impulses stand in for the interface's inputs
# (`studio do=inputSignal`): the interface's own input is never recorded. Nothing of the real band is read.
#   python3 Tests/track_input_record.py
import math, os, struct, sys, time, wave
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
def answer(): return state()['trackInput']

def pcm(path):
    """a take's file: (channels, [samples of each channel])"""
    w = wave.open(path); width, channels, data = w.getsampwidth(), w.getnchannels(), w.readframes(w.getnframes()); w.close()
    scale = float(1 << (8 * width - 1)); step = width * channels
    out = [[] for _ in range(channels)]
    for i in range(0, len(data) - step + 1, step):
        for c in range(channels):
            out[c].append(int.from_bytes(data[i + c * width:i + (c + 1) * width], 'little', signed=True) / scale)
    return channels, out
def impulses(samples, above):
    return [i for i, x in enumerate(samples) if abs(x) > above]

PERIOD = 12000
def signal(input_number, mode, level=0.5, delay=0):
    lr.studio('inputSignal', input=input_number, mode=mode, period=PERIOD, delay=delay, level=level, wait=0.15)

def loop(st):
    """how far a take's file runs ahead of the timeline: the way round the interface (Take::shift, the dry rule)"""
    return st['graphLatency'] + st['deviceOut'] + st['deviceBlock'] + st['deviceIn']

def on_timeline(st, clip, channel=0, above=0.2):
    """where each impulse of a take's clip stands on the timeline, and how many channels its file has"""
    channels, data = pcm(st['folder'] + '/media/' + clip['file'])
    return channels, [clip['start'] + (i - clip['offset']) for i in impulses(data[channel], above)], data

lr.own_band()
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    check('nobody in the band', lr.get('/state')['members'] == [], lr.get('/state')['members'])
    song = 'Own input %d' % (time.time() % 100000)
    lr.studio('new', name=song, wait=1.0)
    lr.studio('countIn', bars=0)
    st = state()
    R = int(st.get('deviceRate', 0))
    inputs = st['trackInputs']
    say('   (the device: %d Hz, blocks of %s, %d input%s wired to the Studio\'s tracks, graph delay %s)'
        % (R, st.get('deviceBlock'), inputs, '' if inputs == 1 else 's', st['graphLatency']))
    if R <= 0 or inputs < 1:
        print('SKIPPED: this Mac offers the test copy no audio input (%d wired, device rate %d): nothing to record from' % (inputs, R))
        sys.exit(lr.SKIPPED)
    delay_before = st['graphLatency']
    def cost(st): return (st['studioMicros'] / max(1, st['blocks']), st['blockMicros'] / max(1, st['blocks']))
    lr.studio('resetCounters', wait=1.0)
    block_before = cost(state())

    say('== 1. the Main mix with nobody in the band')
    check('the Main mix has its way to the interface\'s outputs', st['mainMixWired'] is True, st['mainMixWired'])
    tone = lr.WORK + '/own-input-tone.wav'
    w = wave.open(tone, 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(R)
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * 0.05 * math.sin(2 * math.pi * i / 100)))[:3] for i in range(R))); w.close()
    lr.studio('addTrack', name='Backing', kind='audio', member=0, source='wet', wait=0.3)
    backing = next(t['id'] for t in state()['tracks'] if t['name'] == 'Backing')
    lr.studio('addClip', track=backing, file=tone, start=0, length=R, offset=0, wait=0.8)
    f = lr.WORK + '/own-input-main.wav'
    lr.studio('locate', pos=0); lr.studio('capture', seconds=3.0); lr.studio('play'); time.sleep(0.8); lr.studio('stop', wait=0.4)
    lr.studio('capture', file=f, wait=0.6)
    heard = lr.readwav(f)
    loudest = max(max(abs(x) for x in side) for side in heard[:2]) if heard and len(heard[0]) else 0.0
    check('a track of nobody\'s plays into it (the tone at 0.05 is heard at %.4f)' % loudest, abs(loudest - 0.05) < 0.005, loudest)
    lr.studio('removeTrack', track=backing, wait=0.3)
    check('a track with no input costs no tap and no input', state()['inputTaps'] == 0)

    say('== 2. a new audio track')
    st = state()
    check('the first free input is Input 1 (number 0)', st['firstFreeInput'] == 0, st['firstFreeInput'])
    signal(0, 'silence')   # (from here on the interface's own input 1 is never what a track takes)
    lr.studio('addAudioTrack', name='', wait=0.4)
    st = state(); T = st['trackInput']; t = by_id(st, T)
    check('it is made, named Audio 1', t is not None and t['name'] == 'Audio 1', t and t['name'])
    check('...on input 0, one channel, armed, Hear it left to itself', t['input'] == 0 and t['inputRight'] == -1 and t['armed'] and t['monitor'] == 'auto', t)
    check('...it can be recorded, has no problem and shares its input with nobody', t['canRecord'] and t['inputProblem'] == '' and t['inputSharedWith'] == '', (t['canRecord'], t['inputProblem'], t['inputSharedWith']))
    check('...and its input is heard, being armed', t['inputHeard'] is True)
    check('Record take names it: 1 track', (st['recordTarget']['band'], st['recordTarget']['words'], st['recordTarget']['tracks']) == (False, '1 track', ['Audio 1']), st['recordTarget'])
    check('the graph\'s delay is what it was before the track (%d samples)' % delay_before, st['graphLatency'] == delay_before, st['graphLatency'])
    lr.studio('undo', wait=0.3)
    check('adding it is one undo step', by_id(state(), T) is None)
    lr.studio('redo', wait=0.3)
    lr.studio('armTrack', track=T, on=True, wait=0.2)   # (arming is not an edit: redo brings the track back as the song holds it)
    check('...and back', by_id(state(), T) is not None and by_id(state(), T)['input'] == 0)

    say('== 3. a take: impulses, to the sample')
    lr.studio('resetCounters')
    signal(0, 'impulses', level=0.5, delay=loop(st))   # (made as if played on the beat: late by the way round the interface)
    lr.studio('locate', pos=0)
    lr.studio('recordTake', wait=0.5)
    during = state()
    check('the take is being recorded, through one tap', during['recording'] and during['inputTaps'] == 1, (during['recording'], during['inputTaps']))
    lr.studio('trackInput', track=T, left=-1, wait=0.2)
    check('...during it the input cannot be changed', answer() == 0 and by_id(state(), T)['input'] == 0, by_id(state(), T)['input'])
    lr.studio('trackMonitor', track=T, mode='off', wait=0.2)
    check('...Hear it can (it changes what is heard, not what is recorded)', answer() == 1 and by_id(state(), T)['monitor'] == 'off')
    lr.studio('trackMonitor', track=T, mode='auto', wait=0.2)
    time.sleep(2.2)
    lr.studio('stop', wait=1.5)
    st = state(); t = by_id(st, T)
    check('one clip on the track', t is not None and len(t['clips']) == 1, t and t['clips'])
    clip = t['clips'][0]
    channels, at, data = on_timeline(st, clip)
    say('        the file skips %d samples (the way round), the clip is %d long from %d; impulses at %s' % (clip['offset'], clip['length'], clip['start'], at[:6]))
    check('its file has one channel', channels == 1, channels)
    check('the clip skips the way round the interface (%d samples)' % loop(st), clip['offset'] == loop(st), clip['offset'])
    expected = [p for p in range(0, clip['start'] + clip['length'] - loop(st), PERIOD) if p >= clip['start']]   # (the made-up impulses are made only while the timeline rolls, each late by the way round: the last stretch of a take, that long, has none)
    check('every impulse stands where it was played, to the sample (%d of them)' % len(expected), len(at) >= 4 and at == expected, (at, expected))
    check('...each at its own level, one sample long', all(abs(abs(data[0][i]) - 0.5) < 1e-4 for i in impulses(data[0], 0.2)))
    check('nothing dropped, no late block, no underrun (dropped %s, late blocks %s, underruns %s, slowest block %s us)'
          % (st['dropped'], st['lateBlocks'], st['underruns'], st['slowestBlockMicros']),
          st['dropped'] == 0 and st['lateBlocks'] == 0 and st['underruns'] == 0)
    check('the tap is taken off, and the take is one undo step', st['inputTaps'] == 0 and st['undo'] == 'Record take', (st['inputTaps'], st['undo']))
    check('the playhead is back where the take began', st['position'] == 0, st['position'])
    check('the graph\'s delay is still what it was', st['graphLatency'] == delay_before, st['graphLatency'])
    say('        the Studio\'s own work: %.1f us a block through the take, %.1f with no track; a whole block %.1f us, %.1f before'
        % (cost(st)[0], block_before[0], cost(st)[1], block_before[1]))

    say('== 4. a pair')
    if True:
        if inputs < 2:
            lr.studio('pretendInputs', count=2, wait=0.3)
            say('        (this Mac has one input: the copy is told to take a second as there; a made-up signal stands in for each)')
            check('two inputs for the tracks now', state()['trackInputs'] == 2, state()['trackInputs'])
        lr.studio('armTrack', track=T, on=False, wait=0.2)
        signal(1, 'silence')
        lr.studio('addAudioTrack', name='Pair', left=0, right=1, wait=0.4)
        st = state(); P = st['trackInput']; p = by_id(st, P)
        check('a track on inputs 1-2, armed', p is not None and (p['input'], p['inputRight'], p['armed']) == (0, 1, True), p)
        check('Record take: 1 track, the pair', st['recordTarget']['tracks'] == ['Pair'], st['recordTarget'])
        signal(0, 'impulses', level=0.5, delay=loop(st)); signal(1, 'impulses', level=0.25, delay=loop(st) + 100)
        lr.studio('locate', pos=0); lr.studio('recordTake', wait=0.5); time.sleep(1.6); lr.studio('stop', wait=1.5)
        st = state(); p = by_id(st, P)
        check('one clip', len(p['clips']) == 1, p['clips'])
        clip = p['clips'][0]
        channels, left, data = on_timeline(st, clip, 0, 0.4)
        _, right, _ = on_timeline(st, clip, 1, 0.1)
        check('its file has two channels', channels == 2, channels)
        check('the left is input 1 (0.5, on the beat)', len(left) >= 3 and all(a % PERIOD == 0 for a in left) and abs(max(abs(x) for x in data[0]) - 0.5) < 1e-4, left[:4])
        check('the right is input 2 (0.25, 100 samples after it): the sides are not swapped',
              len(right) >= 3 and all(a % PERIOD == 100 for a in right) and abs(max(abs(x) for x in data[1]) - 0.25) < 1e-4, right[:4])
        check('the other track, not armed, was not recorded', len(by_id(st, T)['clips']) == 1)
        lr.studio('armTrack', track=P, on=False, wait=0.2)
        lr.studio('armTrack', track=T, on=True, wait=0.2)

    say('== 5. a punch, with a count-in')
    st = state()
    bar = int(R * 60.0 / st['bpm'] * st['beatsPerBar'])
    lr.studio('countIn', bars=1)
    lr.studio('punch', **{'from': 2 * bar + PERIOD // 2, 'to': 2 * bar + PERIOD // 2 + 3 * PERIOD, 'on': True})
    signal(0, 'impulses', level=0.3, delay=loop(st))
    lr.studio('recordTake', wait=0.3)
    check('counting in', state()['countingIn'] or state()['recording'])
    for _ in range(120):
        time.sleep(0.25)
        if not state()['recording']: break
    lr.studio('stop', wait=1.2)
    lr.studio('punch', **{'from': 0, 'to': 0, 'on': False}); lr.studio('countIn', bars=0)
    st = state(); t = by_id(st, T)
    new = [c for c in t['clips'] if not c['mute'] and c['start'] >= 2 * bar]
    check('the punch laid a clip over its stretch', len(new) == 1, t['clips'])
    if new:
        clip = new[0]
        _, at, data = on_timeline(st, clip, 0, 0.2)
        wanted = [p for p in range(0, clip['start'] + clip['length'] - loop(st), PERIOD) if p >= clip['start']]   # (the made-up impulses are made only while the timeline rolls, each late by the way round: the last stretch of a take, that long, has none)
        say('        the punched clip: from %d, %d long (the punch from %d for %d, with 10 ms either side); impulses at %s' % (clip['start'], clip['length'], 2 * bar + PERIOD // 2, 3 * PERIOD, at))
        check('...its impulses stand where they were played, to the sample', len(at) == 3 and at == wanted, (at, wanted))
        check('...at the level they were played at in this take (0.3)', all(abs(abs(data[0][i]) - 0.3) < 1e-4 for i in impulses(data[0], 0.2)))
    check('nothing dropped (dropped %s, late blocks %s)' % (st['dropped'], st['lateBlocks']), st['dropped'] == 0)

    say('== 6. an input the device lacks; nothing armed and nobody in the band')
    lr.studio('trackInput', track=T, left=500, wait=0.3)
    st = state(); t = by_id(st, T)
    check('the number is kept', answer() == 1 and t['input'] == 500, t['input'])
    check('it is named: %r' % t['inputProblem'], t['inputProblem'] == 'Input 501 is not on this interface', t['inputProblem'])
    check('it cannot be recorded, is not armed and is not heard', not t['canRecord'] and not t['armed'] and not t['inputHeard'], (t['canRecord'], t['armed'], t['inputHeard']))
    lr.studio('armTrack', track=T, on=True, wait=0.2)
    check('arming it is refused', answer() == 0 and not by_id(state(), T)['armed'])
    check('Record take has no track to name', state()['recordTarget']['band'] is True, state()['recordTarget'])
    lr.studio('recordTake', wait=0.4)
    st = state()
    check('Record take refuses with the next step, not "nobody in the band": %r' % st['notice'], not st['recording']
          and st['notice'] in ("Nothing to record yet: turn on Pair's record button (R), or add the band on the Stage.",
                               "Nothing to record yet: turn on a track's record button (R), or add the band on the Stage."), st['notice'])
    # (step 5: a track that can record is named first)
    lr.studio('locate', pos=0); lr.studio('play'); time.sleep(0.6); lr.studio('stop', wait=0.4)
    check('the song plays with it, the copy is alive', state()['project'] == song)
    lr.studio('trackInput', track=T, left=-1, wait=0.3)
    check('with no input: "No input chosen"', by_id(state(), T)['inputProblem'] == 'No input chosen', by_id(state(), T)['inputProblem'])
    lr.studio('trackInput', track=T, left=0, wait=0.3)
    lr.studio('armTrack', track=T, on=True, wait=0.2)
    t = by_id(state(), T)
    check('given its input back it can be armed again', t['canRecord'] and t['armed'] and t['inputProblem'] == '', t)
    for i in (0, 1): signal(i, 'off')
finally:
    lr.stop()

print()
print('ALL PASS %d' % count[0] if not failures else 'FAILED %d of %d:\n  ' % (len(failures), count[0]) + '\n  '.join(failures))
sys.exit(1 if failures else 0)
