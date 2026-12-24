# The song in a player's headphones is the whole song as the Main mix has it (docs/architecture.md sections 2 and 3):
# StudioMix has one pair of outputs, wired to the Main mix and to the Song channel of the players' mixes (the mixer's
# slot 23). Written when the part channels of a backing song were taken out (2026-12-23), because nothing else listens
# to the Song channel.
#
#   A song of two single-sample hits: one on an ordinary track, one 1000 samples later on a track that plays into a bus.
#   A singer's mix and the Main mix are kept while the song plays:
#     a. the two samples stand at the same places, at the same sizes, in both;
#     b. the Song channel turned down 6 dB in the singer's mix: half the size there, the Main mix as it was;
#     c. the Song master turned down 6 dB: half again in both (the Song channel is taken after the Song master);
#     d. the bus muted: its sample is gone from both;
#     e. an effect 300 samples late on the Song master (the test copy's own "Late test effect", Source/TestEffect.h):
#        the samples where they stood, in both. Passed over, saying so, if the effect cannot be loaded.
#   And the graph's latency is what it was, with no late block.
#
# One silent test copy with a band of its own; every sound is made up here.   python3 Tests/song_in_mix.py
import array, os, struct, sys, time, wave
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
HITS = [('Plain hit', 0, 0.5), ('Bus hit', 1000, 0.25)]   # track, samples after the first, size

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
    """the song played from its top: where the samples louder than -60 dB stand in the Main mix's own tap, or in what one
    player's mix sends to its output: [(place, size)]"""
    f = lr.WORK + '/song-heard.wav'
    if os.path.exists(f): os.remove(f)
    c = dict(seconds=seconds + 4.0)
    if of is not None: c['mix'] = of
    lr.studio('locate', pos=0, wait=0.1); lr.studio('capture', **c); lr.studio('play'); time.sleep(seconds); lr.studio('stop', wait=0.35)
    lr.studio('capture', file=f, wait=0.4)
    try: x = read_left(f)
    except Exception: return []
    return [(i, round(v, 4)) for i, v in enumerate(x) if abs(v) > 0.001]

def sized(got, sizes): return len(got) == len(sizes) and all(abs(v - w) < 1e-3 for (_, v), w in zip(got, sizes))
def places(got): return [i for i, _ in got]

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

    folder = lr.DATA + '/Projects/Heard'; os.makedirs(folder + '/media', exist_ok=True)
    first = R // 2; text = ''
    for k, (name, after, size) in enumerate(HITS):
        hit_file(folder + '/media/%s.wav' % name, R, first + after, size)
        more = ' output="30"' if name == 'Bus hit' else ''
        text += ('<TRACK id="%d" name="%s" kind="audio" member="" source="wet" gainDb="0" pan="0"%s>'
                 '<CLIP id="%d" name="%s" start="0" length="%d" file="%s.wav" offset="0" gainDb="0" fadeIn="0" fadeOut="0"/></TRACK>' % (k + 1, name, more, 40 + k, name, 2 * R, name))
    text += '<TRACK id="30" name="A bus" kind="audio" member="" source="wet" gainDb="0" pan="0" bus="1"/>'
    open(folder + '/project.xml', 'w', encoding='utf-8').write(
        '<?xml version="1.0" encoding="UTF-8"?>\n<PROJECT name="Heard" sampleRate="%d" bpm="120" beatsPerBar="4" nextId="200">%s</PROJECT>' % (R, text))
    lr.studio('switchSong', name='Heard', wait=1.5); lr.studio('countIn', bars=0)
    st = studio()
    names = [t['name'] for t in st['tracks']]
    master = next((t['id'] for t in st['tracks'] if t['name'] == 'Song master'), None)
    bus = track('A bus')['id'] if track('A bus') else None
    check('the song is read: an ordinary track, a track that plays into a bus, the Song master',
          'Plain hit' in names and bus is not None and master is not None and track('Bus hit')['output'] == bus, names)
    lr.studio('resetCounters')
    whole = [size for _, _, size in HITS]

    say('== a. the song as it is')
    main = hits(); mine = hits(V)
    say('   Main mix %s; the singer\'s mix %s' % (main, mine))
    check('two samples in the Main mix, 1000 apart, at their sizes', sized(main, whole) and main[1][0] - main[0][0] == 1000, main)
    check('the first stands where its clip has it, half a second in (%s; the capture begins with the playing)' % (main[0][0] if main else None),
          bool(main) and abs(main[0][0] - first) <= 1, main)
    check('the same two samples at the same places in the singer\'s mix', mine == main, (main, mine))
    plain = main

    say('== b. the Song channel 6 dB down in the singer\'s mix')
    lr.cmd(a='send', owner=V, id=-2, db=-6.0, wait=0.4)
    half = 10 ** (-6.0 / 20)
    main = hits(); mine = hits(V)
    check('the singer\'s mix has them at half the size, where they stood', sized(mine, [w * half for w in whole]) and places(mine) == places(plain), mine)
    check('the Main mix is as it was', main == plain, (plain, main))
    lr.cmd(a='send', owner=V, id=-2, db=0.0, wait=0.4)

    say('== c. the Song master 6 dB down')
    lr.studio('set', track=master, name='gainDb', value=-6.0, wait=0.4)
    main = hits(); mine = hits(V)
    check('half the size in the Main mix', sized(main, [w * half for w in whole]) and places(main) == places(plain), main)
    check('...and in the singer\'s mix: the Song channel is taken after the Song master', mine == main, (main, mine))
    lr.studio('set', track=master, name='gainDb', value=0.0, wait=0.4)

    say('== d. the bus muted')
    lr.studio('set', track=bus, name='mute', value=True, wait=0.5)
    main = hits(); mine = hits(V)
    check('the bus\'s sample is gone from both, the other where it stood', main == plain[:1] and mine == plain[:1], (main, mine))
    lr.studio('set', track=bus, name='mute', value=False, wait=0.5)
    main = hits(); mine = hits(V)
    check('heard again: both samples in both, where they stood', main == plain and mine == plain, (plain, main, mine))

    say('== e. an effect 300 samples late on the Song master')
    lr.studio('addEffect', track=master, plugin=LATE, exact=True, wait=0.6)
    for _ in range(40):
        e = (track('Song master') or {}).get('effects', [])
        if e and all(x['loaded'] or (x['status'] and x['status'] != 'Loading...') for x in e): break
        time.sleep(0.25)
    if e and e[0]['loaded'] and e[0]['latency'] == 300:
        time.sleep(0.4)
        main = hits(); mine = hits(V)
        check('the two samples where they stood with no effect, in the Main mix', main == plain, (plain, main))
        check('...and in the singer\'s mix', mine == plain, (plain, mine))
    else:
        say('   NOT CHECKED: the test copy\'s own "%s" did not load on the Song master (%s)' % (LATE, e))

    st = studio()
    check('no late block, no underrun (slowest block %s us)' % st['slowestBlockMicros'], st['lateBlocks'] == 0 and st['underruns'] == 0, (st['lateBlocks'], st['underruns']))
    check('the graph\'s latency is what it was (%s)' % st['graphLatency'], st['graphLatency'] == graph_latency)
finally:
    lr.stop()

say('\n%d checks, %d failed' % (count[0], len(failures)))
for f in failures: say('   FAILED: ' + f)
sys.exit(1 if failures else 0)
