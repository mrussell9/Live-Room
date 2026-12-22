# The parts of a backing song stand on the same sample in a player's headphones as in the Main mix, whatever delays
# the effects between a track and the Main mix (docs/stem-split-plan.md, step E1; docs/architecture.md section 7).
#
#   While a song has parts a player's mix is given each track after the track's own effects, before its bus and the Song
#   master; the Main mix has it after them. A track's clips are read ahead by the delay of all of those effects, so where
#   the players' mixes take it, it is early by the bus's and the master's delay: StudioMix holds it back by exactly that
#   (TapDelay). Here: three single-sample hits, on a drums part, on an ordinary track 1000 samples later, and on a bass
#   part that plays into a bus 2000 samples later; a singer's mix (nothing left out by the rule) and the Main mix are
#   kept while the song plays, and the three samples must stand at the same places in both
#     a. with no effect anywhere,
#     b. with an effect 300 samples late on the Song master,
#     c. and another on the bus (that track is then 600 early where the mix takes it),
#     d. and another on the drums part itself (read ahead, and made up for by the track's own read-ahead alone),
#     e. and with that bus muted the bass part is gone from both: a part plays through its bus like any track.
#   The delaying effect is the test copy's own "Late test effect" (Source/TestEffect.h: 300 samples, which it reports),
#   so no real plugin is needed. If it cannot be loaded the check says so and is skipped (exit 77).
#
# One silent test copy with a band of its own; every sound is made up here.   python3 Tests/backing_latency.py
import array, math, os, struct, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

failures = []
count = [0]
def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def studio():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def track(name): return next((t for t in studio()['tracks'] if t['name'] == name), None)

LATE = 'Late test effect'
HITS = [('Drums hit', 0, 0.5), ('Plain hit', 1000, 0.25), ('Bass hit', 2000, 0.125)]   # track, samples after the first, size

def hit_file(path, rate, at, size, seconds=2.0):
    a = array.array('i', [0]) * (int(rate * seconds) * 2)
    a[at * 2] = a[at * 2 + 1] = int(2147483647 * size)
    w = wave.open(path, 'wb'); w.setnchannels(2); w.setsampwidth(4); w.setframerate(rate); w.writeframes(a.tobytes()); w.close()

def read_left(path):
    d = open(path, 'rb').read(); i = 12; fmt = None; data = b''
    while i + 8 <= len(d):
        cid = d[i:i+4]; size = struct.unpack('<I', d[i+4:i+8])[0]
        if cid == b'fmt ': fmt = struct.unpack('<HHIIHH', d[i+8:i+24])
        if cid == b'data':
            data = d[i+8:i+8+size] if size and i+8+size <= len(d) else d[i+8:]; break
        i += 8 + size + (size & 1)
    a = array.array('f'); a.frombytes(data[:len(data) // 4 * 4]); return a[0::fmt[1]]

def hits(of=None, seconds=1.3):
    """the song played from its top: where the samples louder than -40 dB stand in the Main mix's own tap, or in what one
    player's mix sends to its output: [(place, size)]"""
    f = lr.WORK + '/latency-heard.wav'
    if os.path.exists(f): os.remove(f)
    c = dict(seconds=seconds + 4.0)
    if of is not None: c['mix'] = of
    lr.studio('locate', pos=0, wait=0.1); lr.studio('capture', **c); lr.studio('play'); time.sleep(seconds); lr.studio('stop', wait=0.35)
    lr.studio('capture', file=f, wait=0.4)
    try: x = read_left(f)
    except Exception: return []
    return [(i, round(v, 4)) for i, v in enumerate(x) if abs(v) > 0.01]

def loaded(name):
    for _ in range(40):
        t = track(name); e = t['effects'] if t else []
        if e and all(x['loaded'] or (x['status'] and x['status'] != 'Loading...') for x in e): return e
        time.sleep(0.25)
    return (track(name) or {}).get('effects', [])

lr.own_band()
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    lr.cmd(a='addMember', type='Vocals', wait=0.6)
    V = lr.get('/state')['members'][0]['id']
    lr.studio('signal', member=V, mode='silence', wait=0.1)
    lr.cmd(a='mixOutput', owner=V, code=1000, wait=0.3)
    lr.studio('new', name='Rate', wait=1.0); st = studio(); R = int(st['sampleRate'])
    say('   (the song at %d Hz; device blocks of %s samples; graph latency %s)' % (R, st.get('deviceBlock'), st.get('graphLatency')))
    graph_latency = st.get('graphLatency')

    folder = lr.DATA + '/Projects/Late'; os.makedirs(folder + '/media', exist_ok=True)
    first = R // 2; text = ''
    for k, (name, after, size) in enumerate(HITS):
        hit_file(folder + '/media/%s.wav' % name, R, first + after, size)
        more = {'Drums hit': ' backing="90" part="drums" stem="drums"', 'Plain hit': '', 'Bass hit': ' backing="90" part="bass" stem="bass" output="30"'}[name]
        text += ('<TRACK id="%d" name="%s" kind="audio" member="" source="wet" gainDb="0" pan="0"%s>'
                 '<CLIP id="%d" name="%s" start="0" length="%d" file="%s.wav" offset="0" gainDb="0" fadeIn="0" fadeOut="0"/></TRACK>' % (k + 1, name, more, 40 + k, name, 2 * R, name))
    text += '<TRACK id="30" name="Late bus" kind="audio" member="" source="wet" gainDb="0" pan="0" bus="1"/>'
    text += '<IMPORT id="90" name="Made up" file="Made up.wav" sourceName="Made up.mp3" gainDb="0"/>'
    open(folder + '/project.xml', 'w', encoding='utf-8').write(
        '<?xml version="1.0" encoding="UTF-8"?>\n<PROJECT name="Late" sampleRate="%d" bpm="120" beatsPerBar="4" nextId="200">%s</PROJECT>' % (R, text))
    lr.studio('switchSong', name='Late', wait=1.5); lr.studio('countIn', bars=0)
    st = studio()
    parts = {t['name']: t['part'] for t in st['tracks']}
    check('the song is read: a drums part, an ordinary track, a bass part that plays into a bus',
          parts.get('Drums hit') == 'drums' and parts.get('Plain hit') == '' and parts.get('Bass hit') == 'bass' and 'Late bus' in parts and st['songTapped'], parts)
    master = next((t['id'] for t in st['tracks'] if t['name'] == 'Song master'), None)
    bus = track('Late bus')['id']; drums = track('Drums hit')['id']
    check('...with its Song master', master is not None, [t['name'] for t in st['tracks']])
    lr.studio('resetCounters')
    want_sizes = [size for _, _, size in HITS]

    def both(label, delays):
        main = hits(); mine = hits(V); st = studio()
        say('   %s: Main mix %s; the singer\'s mix %s; tracks held back for the mixes: %s' % (label, main, mine, st['tapDelays']))
        check('%s: three samples in the Main mix, 1000 and 2000 apart, at their sizes' % label,
              len(main) == 3 and main[1][0] - main[0][0] == 1000 and main[2][0] - main[0][0] == 2000 and all(abs(v - w) < 1e-3 for (_, v), w in zip(main, want_sizes)), main)
        check('%s: the same three samples at the same places in the singer\'s mix' % label, mine == main, (main, mine))
        check('%s: %d track(s) held back for the players\' mixes' % (label, delays), st['tapDelays'] == delays, st['tapDelays'])
        return main

    say('== a. no effect anywhere')
    plain = both('no effect', 0)
    check('the first sample stands where its clip has it, half a second in (%s; the capture begins with the playing)' % (plain[0][0] if plain else None),
          bool(plain) and abs(plain[0][0] - first) <= 1, plain)

    say('== b. an effect 300 samples late on the Song master')
    lr.studio('addEffect', track=master, plugin=LATE, exact=True, wait=0.6); e = loaded('Song master')
    if not (e and e[0]['loaded'] and e[0]['latency'] == 300):
        say('SKIPPED: the test copy\'s own "%s" did not load on the Song master (%s): nothing here was checked with a delaying effect' % (LATE, e))
        lr.stop(); sys.exit(lr.SKIPPED)
    time.sleep(0.4)
    got = both('the Song master 300 late', 3)
    check('...and where they stood with no effect', got == plain, (plain, got))

    say('== c. and one on the bus the bass part plays into')
    lr.studio('addEffect', track=bus, plugin=LATE, exact=True, wait=0.6); e = loaded('Late bus'); time.sleep(0.4)
    check('the bus has its effect, 300 late', bool(e) and e[0]['loaded'] and e[0]['latency'] == 300, e)
    got = both('the master and the bus 300 late each', 3)
    check('...and where they stood with no effect', got == plain, (plain, got))

    say('== d. and one on the drums part itself')
    lr.studio('addEffect', track=drums, plugin=LATE, exact=True, wait=0.6); e = loaded('Drums hit'); time.sleep(0.4)
    check('the part has its effect, 300 late', bool(e) and e[0]['loaded'] and e[0]['latency'] == 300, e)
    got = both('the master, the bus and the part 300 late each', 3)
    check('...and where they stood with no effect', got == plain, (plain, got))

    say('== e. the bass part does play into its bus: the bus muted, it is gone from the Main mix and from the singer\'s mix')
    check('the bass part\'s output is the bus', track('Bass hit')['output'] == bus, track('Bass hit')['output'])
    lr.studio('set', track=bus, name='mute', value=True, wait=0.5)
    main = hits(); mine = hits(V)
    check('the bus muted: the other two samples alone, in both, where they stood', main == plain[:2] and mine == plain[:2], (main, mine))
    lr.studio('set', track=bus, name='mute', value=False, wait=0.5)
    main = hits(); mine = hits(V)
    check('the bus heard again: the three samples in both, where they stood', main == plain and mine == plain, (main, mine))

    say('== the same song with no part in force: the Song channel is the whole song after the Song master, as it always was')
    lr.studio('mixParts', **{'import': 90}, wait=0.8)
    st = studio()
    check('Mix them like other tracks: the players\' mixes are given the song whole', not st['songTapped'] and st['tapDelays'] == 0, (st['songTapped'], st['tapDelays']))
    main = hits(); mine = hits(V)
    check('the three samples where they stood, in the Main mix and in the singer\'s', main == plain and mine == plain, (plain, main, mine))

    st = studio()
    check('no late block, no underrun (slowest block %s us)' % st['slowestBlockMicros'], st['lateBlocks'] == 0 and st['underruns'] == 0, (st['lateBlocks'], st['underruns']))
    check('the graph\'s latency is what it was (%s)' % st['graphLatency'], st['graphLatency'] == graph_latency)
finally:
    lr.stop()

say('\n%d checks, %d failed' % (count[0], len(failures)))
for f in failures: say('   FAILED: ' + f)
sys.exit(1 if failures else 0)
