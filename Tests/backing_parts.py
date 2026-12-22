# The six part channels of a backing song (docs/stem-split-plan.md, step E1; appendix A sections 6 and 7; Design/05-studio.md U6).
#
#   A song written by hand here: six made-up tones on six part tracks (drums, bass, guitar, keys, vocals, other) of a
#   made-up import, and a seventh tone on an ordinary track. A made-up band of the five kinds, each player with a mix,
#   the bass player with a guitar on standby beside the bass. Which tones are in which mix is read from what each mix
#   sends to its output (the test copy's capture), tone by tone:
#     1. the Main mix has all seven (a part is a track like any other there: its bus, the Song master);
#     2. left alone, a player's own part is absent from their mix and from theirs only; Vocals and Other are never left
#        out by themselves; the ordinary track is in everyone's (the Song channel carries the song without its parts);
#     3. a player's own change (a part put back, a part muted, a level) overrides the rule, in their mix only;
#     4. it lasts with the song: written into project.xml, there again when the song is opened again, and another song
#        with a part starts automatic;
#     5. back to automatic (Reset);
#     6. making another instrument live moves the automatic mute (the bass player's guitar: Bass back, Guitar out);
#     7. a band take recorded over the song holds none of the seven tones (and does hold what the players played);
#     8. "Mix them like other tracks" (the way to stop leaving each player's part out): no part channels, all seven
#        tones in every mix; "Leave each player's part out again" puts them back, the players' own changes with them;
#        and the Song master's level reaches the Main mix but not the headphones while the song has parts (the players'
#        mixes take every track after its own effects, level and pan, before its bus and the Song master); and a
#        delaying effect put on the Song master while the song plays, and taken off, makes no click in a player's mix;
#     9. export with and without the backing song, with the parts in force;
#    10. the meters of the part channels, the counters, and what the Studio's node costs with and without parts.
#
# Silent test copies with bands of their own (nothing of the real band is read); every sound is made up here.
#   python3 Tests/backing_parts.py           everything
#   python3 Tests/backing_parts.py --cost    only what the Studio's node costs with a song that has no part (runs on a
#                                            build from before the part channels too: the figure to compare with)
#   python3 Tests/backing_parts.py --cost-parts   the same, and with the six tracks as six parts
import array, json, math, os, re, struct, sys, time, wave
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
def db(x): return 20 * math.log10(abs(x) + 1e-12)

PARTS = ['drums', 'bass', 'guitar', 'keys', 'vocals', 'other']
TURNS = dict(drums=5, bass=7, guitar=11, keys=13, vocals=17, other=19, song=23, played=29)   # whole turns in WINDOW samples: each tone is blind to the others there
WINDOW = 4800
LEVEL = 0.05          # each tone, about -26 dB: seven of them stay far under the mixes' limiters
SILENT = 2e-6         # -114 dB: a tone that is not there (the files are 32-bit; the mixes are float)
R = [48000]

def tone_file(path, turns, seconds, level=LEVEL):
    """a made-up tone on both sides, 32-bit, at the song's rate: `turns` whole turns in every WINDOW samples"""
    n = int(R[0] * seconds); one = [int(2147483647 * level * math.sin(2 * math.pi * turns * i / WINDOW)) for i in range(WINDOW)]
    a = array.array('i')
    for i in range(n):
        v = one[i % WINDOW]; a.append(v); a.append(v)
    w = wave.open(path, 'wb'); w.setnchannels(2); w.setsampwidth(4); w.setframerate(R[0]); w.writeframes(a.tobytes()); w.close()

def read_wav(path):
    """(rate, [channels]) of a WAV: float or whole numbers of any width"""
    d = open(path, 'rb').read(); i = 12; fmt = None; data = b''; kind = 1
    while i + 8 <= len(d):
        cid = d[i:i+4]; size = struct.unpack('<I', d[i+4:i+8])[0]
        if cid == b'fmt ':
            fmt = struct.unpack('<HHIIHH', d[i+8:i+24]); kind = fmt[0]
            if kind == 0xfffe and size >= 26: kind = struct.unpack('<H', d[i+32:i+34])[0]   # (the extensible form: the real kind is in its GUID)
        if cid == b'data':
            data = d[i+8:i+8+size] if size and i+8+size <= len(d) else d[i+8:]; break
        i += 8 + size + (size & 1)
    _, channels, rate, _, _, bits = fmt
    if kind == 3:
        flat = array.array('f'); flat.frombytes(data[:len(data) // 4 * 4])
    else:
        width = bits // 8; scale = float(1 << (bits - 1))
        flat = [int.from_bytes(data[k:k + width], 'little', signed=True) / scale for k in range(0, len(data) - width + 1, width)]
    return rate, [flat[c::channels] for c in range(channels)]

def size_of(x, turns, at):
    """how much of the tone of `turns` is in x over the WINDOW samples from `at`"""
    part = x[at:at + WINDOW]
    if len(part) < WINDOW: return 0.0
    c = sum(v * math.cos(2 * math.pi * turns * i / WINDOW) for i, v in enumerate(part))
    s = sum(v * math.sin(2 * math.pi * turns * i / WINDOW) for i, v in enumerate(part))
    return 2 * math.hypot(c, s) / WINDOW

def tones_in(x, at=None):
    """every tone's size in x, by name (well inside what was kept unless `at` says where)"""
    at = len(x) // 2 - WINDOW // 2 if at is None else at
    return {name: size_of(x, turns, at) for name, turns in TURNS.items()}

def write_song(name, tracks, seconds=4.0, import_id=90, extra=''):
    """a song folder written by hand: tracks = [(track name, part or '', tone name)]; a part track belongs to the made-up
    import. The copy mends ids and the rest when it opens it (Project::open)."""
    folder = lr.DATA + '/Projects/' + name; os.makedirs(folder + '/media', exist_ok=True)
    n = int(R[0] * seconds); text = ''
    for k, (track, part, what) in enumerate(tracks):
        f = '%s.wav' % track; tone_file(folder + '/media/' + f, TURNS[what], seconds)
        backing = ' backing="%d" part="%s" stem="%s"' % (import_id, part, part) if part else ''
        text += ('<TRACK id="%d" name="%s" kind="audio" member="" source="wet" gainDb="0" pan="0"%s>'
                 '<CLIP id="%d" name="%s" start="0" length="%d" file="%s" offset="0" gainDb="0" fadeIn="0" fadeOut="0"/></TRACK>'
                 % (k + 1, track, backing, 40 + k, track, n, f))
    if any(part for _, part, _ in tracks):
        text += '<IMPORT id="%d" name="Made up" file="Made up.wav" sourceName="Made up.mp3" gainDb="0"/>' % import_id
    open(folder + '/project.xml', 'w', encoding='utf-8').write(
        '<?xml version="1.0" encoding="UTF-8"?>\n<PROJECT name="%s" sampleRate="%d" bpm="120" beatsPerBar="4" nextId="200">%s%s</PROJECT>' % (name, R[0], text, extra))
    return folder

def xml(song): return open(lr.DATA + '/Projects/' + song + '/project.xml', encoding='utf-8').read()

def heard(of=None, seconds=1.3):
    """the song played from its top for a moment: what the Main mix (its own tap), or one player's mix (what it sends to
    its output), was in that time; the left side"""
    f = lr.WORK + '/parts-heard.wav'
    if os.path.exists(f): os.remove(f)
    c = dict(seconds=seconds + 4.0)
    if of is not None: c['mix'] = of
    lr.studio('locate', pos=0, wait=0.1); lr.studio('capture', **c); lr.studio('play'); time.sleep(seconds); lr.studio('stop', wait=0.35)
    lr.studio('capture', file=f, wait=0.4)
    try: return read_wav(f)[1][0]
    except Exception: return []

def which(found, level=LEVEL, tol=0.1):
    """the tones that are there at their level, those that are not there at all, and the rest (neither: wrong)"""
    there = sorted(k for k, v in found.items() if v > SILENT and abs(db(v) - db(level)) < tol)
    absent = sorted(k for k, v in found.items() if v <= SILENT)
    return there, absent, {k: round(db(v), 2) for k, v in found.items() if k not in there and k not in absent}

def has(found, want_there, level=LEVEL):
    """exactly these of the seven song tones at their level, and the others not there at all"""
    there, absent, odd = which({k: v for k, v in found.items() if k != 'played'}, level)
    return there == sorted(want_there) and not odd

def show(found): return ' '.join('%s %s' % (k, ('%.1f' % db(v)) if v > SILENT else '--') for k, v in found.items() if k != 'played')

# ---------------------------------------------------------------------------------------------------------------
def per_block(seconds, playing):
    """the Studio's nodes' time and the whole block's, for each device block, over `seconds` (nanoseconds; the two sums
    Timeline keeps: Timeline::Stopwatch round StudioMix and the players' feeds, and the device callback as a whole)"""
    if playing: lr.studio('locate', pos=0, wait=0.1); lr.studio('play', wait=0.5)
    lr.studio('resetCounters', wait=0.0); time.sleep(seconds); st = lr.get('/state')['studio']
    if playing: lr.studio('stop', wait=0.4)
    blocks = max(1, st['blocks'])
    return st['studioNanos'] / blocks, st['blockNanos'] / blocks, st['lateBlocks'], blocks, st.get('slowestBlockMicros', 0)

def cost(with_parts):
    """nobody in the band, so the Stopwatch times StudioMix alone: six tracks playing, as ordinary tracks and (with_parts)
    as the six parts; and stopped"""
    say('== what the Studio\'s node costs (nobody in the band: the Stopwatch times StudioMix alone)')
    lr.own_band(); lr.start(wait_for_kit=False); time.sleep(2.5)
    try:
        lr.studio('new', name='Rate', wait=1.0); st = studio(); R[0] = int(st['sampleRate'])
        say('   device: %s Hz, blocks of %s samples (%.0f us); graph latency %s' % (st.get('deviceRate'), st.get('deviceBlock'),
            1e6 * st.get('deviceBlock', 0) / max(1.0, st.get('deviceRate', 1.0)), st.get('graphLatency')))
        names = [p.capitalize() for p in PARTS]
        write_song('Cost plain', [(n, '', p) for n, p in zip(names, PARTS)], seconds=14.0)
        lr.studio('switchSong', name='Cost plain', wait=1.5); lr.studio('countIn', bars=0)
        rows = []
        for label, playing in (('stopped', False), ('six ordinary tracks playing', True)):
            runs = [per_block(4.0, playing) for _ in range(3)]
            rows.append((label, runs))
        if with_parts:
            write_song('Cost parts', [(n, p, p) for n, p in zip(names, PARTS)], seconds=14.0)
            lr.studio('switchSong', name='Cost parts', wait=1.5); lr.studio('countIn', bars=0)
            st = studio()
            check('the song of six parts is read as six parts', sorted(t['part'] for t in st['tracks'] if t['part']) == sorted(PARTS), [(t['name'], t['part']) for t in st['tracks']])
            rows.append(('the same six tracks as six parts, playing', [per_block(4.0, True) for _ in range(3)]))
        for label, runs in rows:
            say('   %-42s StudioMix %s ns a block; the whole block %s ns; slowest block %s us; late blocks %s; blocks %s'
                % (label + ':', ' / '.join('%.0f' % r[0] for r in runs), ' / '.join('%.0f' % r[1] for r in runs), ' / '.join('%s' % r[4] for r in runs),
                   sum(r[2] for r in runs), runs[0][3]))
        return rows
    finally:
        lr.stop()

if '--cost' in sys.argv or '--cost-parts' in sys.argv:
    cost(with_parts='--cost-parts' in sys.argv)
    sys.exit(0)

SONG = [('Drums', 'drums', 'drums'), ('Bass', 'bass', 'bass'), ('Guitar', 'guitar', 'guitar'), ('Keys', 'keys', 'keys'),
        ('Vocals', 'vocals', 'vocals'), ('Other', 'other', 'other'), ('Our take', '', 'song')]
ALL = [what for _, _, what in SONG]

def step_check(V, song_master):
    """part 8c: the song 'Parts' open, a singer V with a mix, nothing left out of it"""
    say('== 8c. a delaying effect put on the Song master while the song plays, and taken off again: no click in a player\'s mix')
    # (The headphones take each track before the Song master and hold it back by the master's delay, a line that has to
    #  be made new when that delay changes. A line changed under the sound would be a cut to silence and a cut back.
    #  The track is faded out first, the line changed, filled, and the track faded in: every step from one sample to
    #  the next stays within what the seven tones' own slope and a fade of 5 ms allow.)
    f = lr.WORK + '/parts-step.wav'
    if os.path.exists(f): os.remove(f)
    gave_up = studio().get('tapHoldsGivenUp', -1)
    lr.studio('locate', pos=0, wait=0.1); lr.studio('capture', seconds=9.0, mix=V); lr.studio('play'); time.sleep(0.6)
    lr.studio('addEffect', track=song_master, plugin='Late test effect', exact=True, wait=0.9)
    mid = studio(); late = next(t for t in mid['tracks'] if t['id'] == song_master)['effects']
    check('while it plays the Song master has its effect, 300 samples late, and all seven tracks are held back for the mixes',
          len(late) == 1 and late[0]['loaded'] and late[0]['latency'] == 300 and mid['tapDelays'] == 7 and mid['playing'], (late, mid['tapDelays'], mid.get('playing')))
    if late: lr.studio('removeEffect', effect=late[0]['id'], wait=0.9)
    after = studio()
    lr.studio('stop', wait=0.35); lr.studio('capture', file=f, wait=0.4)
    check('...and taken off again while it plays: no track held back', after['tapDelays'] == 0 and after['playing'], (after['tapDelays'], after.get('playing')))
    try: x = read_wav(f)[1][0]
    except Exception: x = []
    sounding = [i for i in range(0, len(x), 16) if abs(x[i]) > 0.01]
    first, last = int(0.3 * R[0]), (sounding[-1] if sounding else 0) - int(0.15 * R[0])   # (the start's and the stop's own fades are left out)
    region = x[first:last]
    slope = 2 * math.pi * LEVEL * sum(TURNS[w] for w in ALL) / WINDOW          # the seven tones at their steepest, all at once
    fade = LEVEL * len(ALL) / (0.005 * R[0])                                    # all seven at their tops, through a fade of 5 ms
    largest = max((abs(region[i + 1] - region[i]) for i in range(len(region) - 1)), default=9.0)
    steady = max(abs(x[i + 1] - x[i]) for i in range(first, int(0.5 * R[0]))) if len(x) > R[0] else 9.0
    # How much of the sound is there at each sample: the seven tones come round every WINDOW samples, so one round
    # taken while nothing had been touched yet is what every later sample would be, undisturbed (read only where that
    # is not near a crossing of nothing).
    ref = x[first:first + WINDOW]
    share = [(i, region[i] / ref[i % WINDOW]) for i in range(len(region)) if len(ref) == WINDOW and abs(ref[i % WINDOW]) > 0.02]
    quickest = max((abs(b - a) for (i, a), (k, b) in zip(share, share[1:]) if k == i + 1), default=9.0)
    dips = []
    for i, g in share:
        if g < 0.5:
            if dips and i - dips[-1][1] < 64: dips[-1][1] = i; dips[-1][2] = min(dips[-1][2], g); dips[-1][3] += g < 1e-4
            else: dips.append([i, i, g, int(g < 1e-4)])
    whole = [g for i, g in share if not any(a - 160 <= i <= b + 160 for a, b, _, _ in dips)]   # (a fade's upper half is 120 samples at 48 kHz)
    say('   kept %d samples, looked at %d; largest step %.5f (playing undisturbed: %.5f; allowed %.5f = the tones\' slope %.5f + the fade %.5f)'
        % (len(x), len(region), largest, steady, slope + fade, slope, fade))
    say('   its share of the undisturbed sound: under a half %d times (%s); moving at most %.5f a sample (a 5 ms fade: %.5f); elsewhere %.4f to %.4f'
        % (len(dips), ', '.join('%d samples, lowest %.4f, at nothing for %d read' % (b - a + 1, low, zero) for a, b, low, zero in dips), quickest, 1 / (0.005 * R[0]),
           min(whole, default=0), max(whole, default=0)))
    check('the singer\'s mix went down to nothing twice (the effect put on, and taken off), the first time for the new line\'s 300 samples and more',
          len(dips) == 2 and all(low < 0.02 for _, _, low, _ in dips) and dips[0][1] - dips[0][0] >= 300 + 240, dips)
    check('...by fades no quicker than 5 ms for the whole way (%.5f a sample against %.5f)' % (quickest, 1 / (0.005 * R[0])), quickest <= 1.05 / (0.005 * R[0]), quickest)
    check('...and whole everywhere else (%.4f to %.4f of the undisturbed sound)' % (min(whole, default=0), max(whole, default=0)),
          len(whole) > R[0] // 2 and min(whole) > 0.999 and max(whole) < 1.001, len(whole))
    check('no step from one sample to the next larger than the tones\' own slope and a 5 ms fade allow (%.5f against %.5f)' % (largest, slope + fade),
          len(region) > R[0] and largest <= (slope + fade) * 1.02, (len(region), largest))
    check('the taps\' hold never gave up', studio().get('tapHoldsGivenUp', -1) == gave_up and gave_up >= 0, (gave_up, studio().get('tapHoldsGivenUp')))
    found = tones_in(heard(V))
    check('and afterwards the singer hears all seven at their level (%s)' % show(found), has(found, ALL))

if '--step' in sys.argv:   # part 8c alone, with a singer and nobody else
    lr.own_band(); lr.start(wait_for_kit=False); time.sleep(2.5)
    try:
        lr.cmd(a='addMember', type='Vocals', wait=0.6); V = lr.get('/state')['members'][0]['id']
        lr.studio('signal', member=V, mode='silence', wait=0.1); lr.cmd(a='mixOutput', owner=V, code=1000, wait=0.3)
        lr.studio('new', name='Rate', wait=1.0); R[0] = int(studio()['sampleRate'])
        write_song('Parts', SONG); lr.studio('switchSong', name='Parts', wait=1.5); lr.studio('countIn', bars=0)
        lr.studio('resetCounters')
        step_check(V, next(t['id'] for t in studio()['tracks'] if t['name'] == 'Song master'))
        st = studio(); say('   late blocks %s, slowest block %s us' % (st['lateBlocks'], st['slowestBlockMicros']))
    finally:
        lr.stop()
    sys.exit(1 if failures else 0)

# ---------------------------------------------------------------------------------------------------------------
cost_rows = cost(with_parts=True)

def members(): return lr.get('/state')['members']
def part_rows(st, owner): return {r['part']: r for r in st['partMixes'] if r['owner'] == owner}
def in_song(st): return sorted(c['part'] for c in st['partChannels'] if c['inSong'])
def without(*parts): return [w for w in ALL if w not in parts]

lr.own_band()
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    say('== the band: five players of the five kinds, each with a mix; the bass player has a guitar on standby')
    for kind in ('Drums', 'Bass', 'Guitar', 'Keys', 'Vocals'): lr.cmd(a='addMember', type=kind, wait=0.5)
    for _ in range(40):
        if len(members()) >= 5: break
        time.sleep(0.25)
    who = {m['what']: m['id'] for m in members()}
    check('five players: drums, bass, guitar, keys, vocals', sorted(who) == ['Bass', 'Drums', 'Guitar', 'Keys', 'Vocals'], who)
    D, B, G, K, V = who['Drums'], who['Bass'], who['Guitar'], who['Keys'], who['Vocals']
    lr.cmd(a='attach', owner=B, type='Guitar', wait=0.8)
    rig = next(m for m in members() if m['id'] == B)['rig']
    BG = next((r['id'] for r in rig if r['type'] == 'Guitar'), None)
    check('the bass player has a bass and a guitar', BG is not None and len(rig) == 2, rig)
    lr.cmd(a='live', owner=B, id=B, wait=0.6)
    rig = next(m for m in members() if m['id'] == B)['rig']
    check('...the bass live, the guitar on standby', [r['live'] for r in rig if r['id'] == B] == [True] and [r['live'] for r in rig if r['id'] == BG] == [False], rig)
    for m in members():
        for r in m['rig']: lr.studio('signal', member=r['id'], mode='silence', wait=0.05)   # (nothing of the Mac's own microphone in any mix)

    lr.studio('new', name='Rate', wait=1.0); st = studio(); R[0] = int(st['sampleRate'])
    pair = 1000
    for o in (D, B, G, K, V): lr.cmd(a='mixOutput', owner=o, code=pair, wait=0.1)
    time.sleep(0.4)
    say('   (the song at %d Hz; device blocks of %s samples; graph latency %s)' % (R[0], st.get('deviceBlock'), st.get('graphLatency')))
    graph_latency = st.get('graphLatency')

    write_song('Parts', SONG)
    lr.studio('switchSong', name='Parts', wait=1.5); lr.studio('countIn', bars=0)
    st = studio()
    check('the hand-made song is read: six part tracks and an ordinary one', sorted(t['part'] for t in st['tracks'] if t['part']) == sorted(PARTS)
          and [t['part'] for t in st['tracks'] if t['name'] == 'Our take'] == [''], [(t['name'], t['part']) for t in st['tracks']])
    check('the engine has the six parts as in the song, and the players\' mixes are given its tracks one by one', in_song(st) == sorted(PARTS) and st['songTapped'], (in_song(st), st['songTapped']))
    lr.studio('resetCounters')

    say('== 1. the Main mix has every part and the rest of the song')
    main = tones_in(heard())
    check('all seven tones at their level in the Main mix (%s)' % show(main), has(main, ALL))

    say('== 2. left alone: a player\'s own part is out of their mix, and of theirs only')
    own = {D: 'drums', B: 'bass', G: 'guitar', K: 'keys'}
    names = {D: 'the drummer', B: 'the bass player', G: 'the guitarist', K: 'the keyboard player', V: 'the singer'}
    for o in (D, B, G, K):
        found = tones_in(heard(o))
        check('%s hears everything but the %s part (%s)' % (names[o], own[o], show(found)), has(found, without(own[o])))
    found = tones_in(heard(V))
    check('the singer hears all of it: Vocals are never left out by themselves (%s)' % show(found), has(found, ALL))
    st = studio()
    rows = {o: part_rows(st, o) for o in (D, B, G, K, V)}
    check('the engine says so: every part automatic, each off only for who plays it',
          all(r['auto'] for o in rows for r in rows[o].values())
          and all(rows[o][p]['muted'] == (own.get(o) == p) and rows[o][p]['byRule'] == (own.get(o) == p) for o in rows for p in PARTS),
          {o: [(p, r['muted'], r['auto']) for p, r in rows[o].items()] for o in rows})
    check('Other and Vocals are off by the rule for nobody', not any(rows[o][p]['byRule'] for o in rows for p in ('vocals', 'other')))
    check('a part that is off is given to the mix at nothing, one that is on at unity',
          rows[D]['drums']['left'] == 0 and rows[D]['drums']['right'] == 0 and abs(rows[D]['bass']['left'] - 1) < 1e-6 and abs(rows[V]['vocals']['right'] - 1) < 1e-6, rows[D])
    time.sleep(0.2); lr.studio('locate', pos=0, wait=0.1); lr.studio('play', wait=0.6); st = studio(); lr.studio('stop', wait=0.3)
    levels = {c['part']: c['level'] for c in st['partChannels']}
    check('the part channels\' meters move while the song plays (%s)' % ' '.join('%s %.3f' % kv for kv in levels.items()),
          all(abs(db(v) - db(LEVEL)) < 1.5 for v in levels.values()), levels)

    say('== 3. a player\'s own change overrides the rule, in their mix only')
    lr.studio('partSend', owner=D, part='drums', muted=False, wait=0.3)
    check('the command was taken', studio()['backingAnswer'] == 1)
    found = tones_in(heard(D))
    check('the drummer put the drums part back: all seven (%s)' % show(found), has(found, ALL))
    lr.studio('partSend', owner=V, part='vocals', muted=True, wait=0.2)
    lr.studio('partSend', owner=V, part='other', db=-6.0, wait=0.3)
    found = tones_in(heard(V))
    there, absent, odd = which({k: v for k, v in found.items() if k != 'played'})
    check('the singer muted Vocals and turned Other down 6 dB: Vocals gone, Other 6 dB down, the rest as it was (%s)' % show(found),
          absent == ['vocals'] and list(odd) == ['other'] and abs(db(found['other']) - db(LEVEL) + 6.0) < 0.1 and there == sorted(without('vocals', 'other')), (there, absent, odd))
    found = tones_in(heard(G))
    check('the guitarist\'s mix is as it was (%s)' % show(found), has(found, without('guitar')))
    st = studio(); rows = {o: part_rows(st, o) for o in (D, V, G)}
    check('the engine: the drummer\'s Drums and the singer\'s Vocals and Other are set by them, nothing else is',
          sorted((o, p) for o in rows for p in PARTS if not rows[o][p]['auto']) == sorted([(D, 'drums'), (V, 'vocals'), (V, 'other')]),
          [(o, p) for o in rows for p in PARTS if not rows[o][p]['auto']])
    check('...and the rule still says the drummer plays drums (so Reset has somewhere to go back to)', rows[D]['drums']['byRule'] and not rows[D]['drums']['muted'])

    say('== 4. it lasts with the song, and another song starts automatic')
    lr.studio('save', wait=0.6); text = xml('Parts')
    sends = re.findall(r'<PARTSEND [^>]*/>', text)
    check('the song\'s file holds the three changes, by player and part (%d PARTSEND)' % len(sends), len(sends) == 3 and len(re.findall(r'<PARTSENDS>', text)) == 1
          and sum('part="drums"' in s and 'mute="0"' in s for s in sends) == 1 and sum('part="vocals"' in s and 'mute="1"' in s for s in sends) == 1
          and sum('part="other"' in s and 'gainDb="-6' in s for s in sends) == 1, sends)
    session = lr.session_text()
    check('the band\'s file holds none of it (no send to a part channel)', not re.search(r'<Send [^>]*to="-1[0-5]"', session), re.findall(r'<Send [^>]*/>', session)[:6])
    write_song('Second', [('Drums two', 'drums', 'drums'), ('Plain two', '', 'song')], import_id=91)
    lr.studio('switchSong', name='Second', wait=1.5); lr.studio('countIn', bars=0)
    st = studio()
    check('another song with only a drums part: the engine has that part alone', in_song(st) == ['drums'], in_song(st))
    found = tones_in(heard(D))
    check('...and there the drummer\'s Drums are automatic again: off (%s)' % show(found), has(found, ['song']) and part_rows(st, D)['drums']['auto'])
    found = tones_in(heard(V))
    check('...the singer hears its drums and the rest (%s)' % show(found), has(found, ['drums', 'song']))
    check('...and a part that song has no track of is given to nobody', all(r['left'] == 0 and r['right'] == 0 for r in st['partMixes'] if r['part'] != 'drums'))
    lr.studio('switchSong', name='Parts', wait=1.5); lr.studio('countIn', bars=0)
    found = tones_in(heard(D))
    check('back in the first song the drummer\'s Drums are on again, as the drummer left them (%s)' % show(found), has(found, ALL))
    found = tones_in(heard(V))
    check('...and the singer\'s Vocals off and Other 6 dB down (%s)' % show(found),
          found['vocals'] <= SILENT and abs(db(found['other']) - db(LEVEL) + 6.0) < 0.1 and has({k: v for k, v in found.items() if k not in ('vocals', 'other')}, without('vocals', 'other')))

    say('== 5. back to automatic')
    lr.studio('partReset', owner=D, part='drums', wait=0.2); lr.studio('partReset', owner=V, part='vocals', wait=0.2); lr.studio('partReset', owner=V, part='other', wait=0.3)
    found = tones_in(heard(D))
    check('the drummer\'s Drums are off again (%s)' % show(found), has(found, without('drums')))
    found = tones_in(heard(V))
    check('the singer hears all of it again (%s)' % show(found), has(found, ALL))
    lr.studio('save', wait=0.6)
    check('the song\'s file holds no change any more', not re.search(r'<PARTSEND ', xml('Parts')), re.findall(r'<PARTSEND[^>]*>', xml('Parts')))

    say('== 6. making another instrument live moves the automatic mute')
    lr.cmd(a='live', owner=B, id=BG, wait=0.8)
    found = tones_in(heard(B))
    check('the bass player\'s guitar live: Bass is back and Guitar is out (%s)' % show(found), has(found, without('guitar')))
    found = tones_in(heard(G))
    check('the guitarist\'s mix is untouched by it (%s)' % show(found), has(found, without('guitar')))
    lr.cmd(a='live', owner=B, id=-1, wait=0.8)
    found = tones_in(heard(B))
    check('every instrument of the bass player on standby: nothing is left out (%s)' % show(found), has(found, ALL))
    lr.cmd(a='live', owner=B, id=B, wait=0.8)
    found = tones_in(heard(B))
    check('the bass live again: Bass out, Guitar back (%s)' % show(found), has(found, without('bass')))
    lr.studio('partSend', owner=K, part='keys', muted=False, wait=0.3)
    lr.cmd(a='attach', owner=K, type='Bass', wait=0.8)
    KB = next((r['id'] for r in next(m for m in members() if m['id'] == K)['rig'] if r['type'] == 'Bass'), None)
    lr.studio('signal', member=KB, mode='silence', wait=0.05)
    lr.cmd(a='live', owner=K, id=KB, wait=0.8)
    found = tones_in(heard(K))
    check('a part set by hand stays as set when its player changes instrument: the keyboard player, now on bass, hears Keys (set on) and no Bass (%s)' % show(found),
          has(found, without('bass')))
    lr.cmd(a='live', owner=K, id=K, wait=0.6); lr.studio('partReset', owner=K, part='keys', wait=0.3)

    say('== 7. a band take over the song holds none of it')
    lr.cmd(a='input', id=V, ch=0, wait=0.3)   # (a take needs an input chosen; the made-up tone stands in for it)
    lr.studio('signal', member=V, mode='sine', level=LEVEL, frequency=R[0] * TURNS['played'] / WINDOW, period=1, delay=0, wait=0.3)
    media = lr.DATA + '/Projects/Parts/media'; had = set(os.listdir(media))
    takes = len(studio()['bandTakes'])
    lr.studio('recordBand', wait=2.2); recording = studio()['recording']; lr.studio('stop', wait=1.5)
    st = studio()
    check('the band take was made while the song played', recording and not st['recording'] and len(st['bandTakes']) == takes + 1, st.get('message'))
    new = sorted(f for f in os.listdir(media) if f not in had and f.lower().endswith('.wav'))
    check('it wrote files of its own (%s)' % ', '.join(new), len(new) >= 1, os.listdir(media))
    played = 0
    for f in new:
        rate, sides = read_wav(media + '/' + f)
        worst = max(max(tones_in(side, at=len(side) // 2 - WINDOW // 2)[w] for w in ALL) for side in sides) if sides and len(sides[0]) > 2 * WINDOW else 1.0
        mine = max(tones_in(side, at=len(side) // 2 - WINDOW // 2)['played'] for side in sides) if sides and len(sides[0]) > 2 * WINDOW else 0.0
        played += mine > LEVEL / 2
        check('%s: none of the song\'s seven tones (the largest %.1f dB), the singer\'s own tone %.1f dB' % (f, db(worst), db(mine)), worst <= SILENT, (len(sides), len(sides[0]) if sides else 0))
    check('and what was played is in the take', played >= 1, played)
    lr.studio('signal', member=V, mode='silence', wait=0.2)
    lr.studio('undo', wait=0.8)   # (the take's tracks go again: the song as it was)
    st = studio()
    check('the take undone, the song is as it was (seven tracks and the Song master)', len([t for t in st['tracks'] if t['kind'] == 'audio']) == 8, [t['name'] for t in st['tracks']])

    say('== 8. Mix them like other tracks, and Leave each player\'s part out again')
    lr.studio('partSend', owner=D, part='drums', muted=False, wait=0.3)   # (a change of the drummer's, to see it come back)
    lr.studio('partSend', owner=D, part='bass', muted=True, wait=0.3)
    E = studio()['imports'][0]['id']
    lr.studio('mixParts', **{'import': E}, wait=0.8)
    st = studio()
    check('Mix them like other tracks: no part channels any more', st['backingAnswer'] == 1 and in_song(st) == [] and not st['songTapped'], (st['backingAnswer'], in_song(st), st['songTapped']))
    for o in (D, G, V):
        found = tones_in(heard(o))
        check('...%s hears all seven, in the Song channel (%s)' % (names[o], show(found)), has(found, ALL))
    main = tones_in(heard())
    check('...and the Main mix has all seven (%s)' % show(main), has(main, ALL))
    lr.studio('partsOutAgain', **{'import': E}, wait=0.8)
    st = studio()
    check('Leave each player\'s part out again: the six part channels are back', st['backingAnswer'] == 1 and in_song(st) == sorted(PARTS) and st['songTapped'])
    found = tones_in(heard(D))
    check('...with the drummer\'s own changes: Drums on, Bass off (%s)' % show(found), has(found, without('bass')))
    found = tones_in(heard(G))
    check('...and the guitarist\'s Guitar out by the rule (%s)' % show(found), has(found, without('guitar')))
    lr.studio('partReset', owner=D, part='drums', wait=0.2); lr.studio('partReset', owner=D, part='bass', wait=0.3)

    say('== 8b. the Song master is the room\'s and the export\'s; the headphones take the tracks before it while the song has parts')
    song_master = next((t['id'] for t in studio()['tracks'] if t['name'] == 'Song master'), None)
    lower = LEVEL * 10 ** (-6.0 / 20)
    lr.studio('set', track=song_master, name='gainDb', value=-6.0, wait=0.5)
    main = tones_in(heard())
    check('the Song master turned down 6 dB: all seven tones 6 dB down in the Main mix (%s)' % show(main), has(main, ALL, lower))
    found = tones_in(heard(V))
    check('...and at the tracks\' own level in the singer\'s mix (%s)' % show(found), has(found, ALL))
    found = tones_in(heard(G))
    check('...and in the guitarist\'s, Guitar left out as before (%s)' % show(found), has(found, without('guitar')))
    lr.studio('mixParts', **{'import': E}, wait=0.8)
    found = tones_in(heard(V))
    check('Mix them like other tracks: the singer now hears the whole song after the Song master, 6 dB down (%s)' % show(found), has(found, ALL, lower))
    lr.studio('partsOutAgain', **{'import': E}, wait=0.8)
    lr.studio('set', track=song_master, name='gainDb', value=0.0, wait=0.5)
    found = tones_in(heard(G))
    check('all put back: the guitarist\'s mix as before (%s)' % show(found), has(found, without('guitar')))

    step_check(V, song_master)

    say('== 9. export with and without the backing song, with the parts in force')
    if abs(st.get('deviceRate', 0) - R[0]) > 1:
        say('   SKIPPED: the export needs the device at the song\'s rate')
    else:
        import shutil
        for with_backing in (True, False):
            out = lr.WORK + '/parts-export-%s' % ('with' if with_backing else 'without'); shutil.rmtree(out, ignore_errors=True)
            lr.studio('export', folder=out, stems=False, backing=with_backing, wait=0.4, **{'from': 0, 'to': 2 * R[0]})
            for _ in range(200):
                time.sleep(0.25)
                if not studio()['exporting']: break
            try: side = read_wav(out + '/Parts - mix.wav')[1][0]
            except Exception as e: side = []; say('   no file: %s' % e)
            found = tones_in(side)
            if with_backing: check('with the backing song: all seven tones in the file (%s)' % show(found), has(found, ALL))
            else: check('without it: the ordinary track alone (%s)' % show(found), has(found, ['song']))
        found = tones_in(heard(G))
        check('after the exports the guitarist\'s mix is as before (%s)' % show(found), has(found, without('guitar')))

    say('== 10. the counters')
    st = studio()
    check('no late block, no underrun in all of this (slowest block %s us of %.0f)' % (st['slowestBlockMicros'], 1e6 * st['deviceBlock'] / st['deviceRate']),
          st['lateBlocks'] == 0 and st['underruns'] == 0, (st['lateBlocks'], st['underruns']))
    check('the graph\'s latency is what it was before the song (%s)' % st['graphLatency'], st['graphLatency'] == graph_latency)
finally:
    lr.stop()

say('\n%d checks, %d failed' % (count[0], len(failures)))
for f in failures: say('   FAILED: ' + f)
sys.exit(1 if failures else 0)
