# "Move the looped stretch to" (owner, 2026-12-22: R U Mine's opening guitar was in Backing vocals and Other; Project::moveStretch).
#
#   A song written by hand: a made-up import with three parts, Backing vocals, Guitar and Other, each its own tone, and
#   the loop over 1.0-2.0 s. As the owner did: Backing vocals' stretch is moved to Guitar, then Other's (the arrange
#   view's own edit, as the clip menu makes it). Then:
#     1. the parts moved from stay one clip each, the song's length, with the stretch as a gap (owner: "it should stay
#        the full song length"); Guitar gains the two stretches, each from its own file, crossing over in 10 ms;
#     2. heard, the Main mix sample by sample against the three files added up: the parts still add up to the song,
#        at the crossovers too (the first build let the newer clip on Guitar cut away what lay beneath it: Guitar's own
#        sound and the first stretch, which this catches);
#     3. heard, with Guitar muted: Backing vocals and Other before and after the stretch and not inside it;
#     4. the two moves are two undo steps, and undoing them puts the song back as it was.
#
# A silent test copy with a band of its own; every sound is made up here.  python3 Tests/move_stretch.py [--shot <folder>]
#   --shot: also a picture of the Studio after the two moves (moves.png): the parts drawn whole, the stretches seamless
import array, math, os, struct, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

TURNS = dict(vocals=17, guitar=11, other=19)   # whole turns in WINDOW samples: each tone is blind to the others there
WINDOW = 4800
LEVEL = 0.3 if '--shot' in sys.argv else 0.05   # (louder for the picture, so the waves can be seen)
R = [48000]
def db(x): return 20 * math.log10(abs(x) + 1e-12)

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

failures = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok else '   ' + repr(detail)[:500])); sys.stdout.flush()
    if not ok: failures.append(what)

def studio(): return lr.get('/state')['studio']
def track(st, name): return next(t for t in st['tracks'] if t['name'] == name)
PARTS = ('Backing vocals', 'Guitar', 'Other')

def capture(seconds=3.0):
    """the Main mix (its own tap) played from the top: left side, from the song's first sound"""
    f = lr.WORK + '/move-heard.wav'
    if os.path.exists(f): os.remove(f)
    lr.studio('locate', pos=0, wait=0.1); lr.studio('capture', seconds=seconds + 4.0); lr.studio('play'); time.sleep(seconds); lr.studio('stop', wait=0.35)
    lr.studio('capture', file=f, wait=0.4)
    x = read_wav(f)[1][0]
    first = next((i for i, v in enumerate(x) if abs(v) > 1e-6), 0)
    return x[max(0, first - 1):]   # (the song's first sample is a zero: every tone starts at its own zero)

def clips_of(st): return {name: sorted((c['file'], c['start'], c['length'], c['offset'], c['fadeIn'], c['fadeOut'], tuple(map(tuple, c.get('gaps', []))))
                                         for c in track(st, name)['clips']) for name in PARTS}

lr.own_band()
DRIVE = lr.WORK + '/drive-move-stretch'   # (the Studio's own view is made in a test copy with a driver folder: the arrange view's edits)
os.makedirs(DRIVE, exist_ok=True)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    lr.studio('new', name='Rate', wait=1.0); R[0] = r = int(studio()['sampleRate'])
    folder = write_song('Moves', [('Backing vocals', 'vocals', 'vocals'), ('Guitar', 'guitar', 'guitar'), ('Other', 'other', 'other')], seconds=4.0)
    lr.studio('switchSong', name='Moves', wait=1.5); lr.studio('countIn', bars=0)
    files = {name: read_wav(folder + '/media/' + name + '.wav')[1][0] for name in PARTS}
    n = 4 * r
    song = [a + b + c for a, b, c in zip(*(files[p] for p in PARTS))]
    before = studio()

    lr.studio('loop', **{'from': r, 'to': 2 * r, 'on': False}, wait=0.2)
    for name in ('Backing vocals', 'Other'):
        lr.studio('arrange', verb='moveStretch', clip=track(before, name)['clips'][0]['id'], to=track(before, 'Guitar')['id'], wait=0.4)
        a = studio().get('arrange'); print('   ' + (a.get('status') if isinstance(a, dict) else str(a)))
    st = studio()
    half = round(0.010 * r) // 2
    for name in PARTS:
        print('   %-15s %s' % (name, [(c['file'][:7], c['start'], c['start'] + c['length'], c['fadeIn'], c['fadeOut'], c.get('adds'), c.get('gaps')) for c in track(st, name)['clips']]))
    for name in ('Backing vocals', 'Other'):
        cs = track(st, name)['clips']
        check('1. %s stays one clip the song\'s length, with the stretch as a gap' % name,
              len(cs) == 1 and cs[0]['start'] == 0 and cs[0]['length'] == n and cs[0]['gaps'] == [[r, 2 * r, 2 * half]], cs)
    gt = track(st, 'Guitar')['clips']
    own = [c for c in gt if c['file'] == 'Guitar.wav']
    check('...and Guitar keeps its own clip whole', len(own) == 1 and own[0]['length'] == n and not own[0]['gaps'], own)
    for name in ('Backing vocals', 'Other'):
        moved = [c for c in gt if c['file'] == name + '.wav']
        check('...and gains %s stretch, at the same place, crossing over in 10 ms' % (name + ("'" if name.endswith('s') else "'s")),
              len(moved) == 1 and moved[0]['adds'] and moved[0]['start'] == r - half and moved[0]['length'] == r + 2 * half
              and moved[0]['offset'] == r - half and moved[0]['fadeIn'] == 2 * half and moved[0]['fadeOut'] == 2 * half, moved)
    check('...each move one undo step, "Move to Guitar"', st.get('undo') == 'Move to Guitar', st.get('undo'))
    if '--shot' in sys.argv:
        out = sys.argv[sys.argv.index('--shot') + 1]; os.makedirs(out, exist_ok=True)
        lr.studio('arrange', verb='zoom', pps=300, wait=0.2); lr.studio('arrange', verb='select', wait=0.2)
        done = DRIVE + '/done.txt'
        if os.path.exists(done): os.remove(done)
        open(DRIVE + '/run.tmp', 'w').write('wait 600\nshot %s/moves.png\n' % out); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
        for _ in range(100):
            time.sleep(0.1)
            if os.path.exists(done): break
        print('   picture %s/moves.png' % out)

    x = capture()
    # (lined up by the song itself: the lag, within 20 ms, at which a stretch before the move matches best; the first
    #  50 ms are left out, where starting to play may fade in)
    probe = range(int(0.2 * r), int(0.2 * r) + 2000)
    lag = min(range(-1000, 1000), key=lambda k: sum(abs(x[i + k] - song[i]) for i in probe[::10]) if all(0 <= i + k < len(x) for i in (probe[0], probe[-1])) else 9e9)
    span = range(int(0.05 * r), 3 * r)
    worst = max((abs(x[i + lag] - song[i]), i) for i in span) if len(x) > 3 * r + abs(lag) else (1.0, -1)
    edges = max(abs(x[i + lag] - song[i]) for i in list(range(r - 4 * half, r + 4 * half)) + list(range(2 * r - 4 * half, 2 * r + 4 * half))) if worst[1] >= 0 else 1.0
    check('2. heard: the Main mix is the three parts added up, sample by sample from 50 ms (largest difference %.1f dB at %.4f s; '
          'around the crossovers %.1f dB; lag %d)' % (db(worst[0]), worst[1] / r, db(edges), lag), worst[0] < 1e-5, worst)

    lr.studio('set', track=track(st, 'Guitar')['id'], name='mute', value=True, wait=0.3)
    x = capture()
    sizes = {name: [size_of(x, TURNS[w], int(at * r)) for at in (0.4, 1.4, 2.4)] for name, w in (('Backing vocals', 'vocals'), ('Guitar', 'guitar'), ('Other', 'other'))}
    show = '; '.join('%s %s' % (k, ' '.join('%.0f' % db(v) for v in vs)) for k, vs in sizes.items())
    check('3. with Guitar muted, Backing vocals and Other before and after the stretch, not inside it, and no Guitar (%s)' % show,
          all(abs(db(sizes[k][0]) - db(LEVEL)) < 0.5 and abs(db(sizes[k][2]) - db(LEVEL)) < 0.5 and db(sizes[k][1]) < -100 for k in ('Backing vocals', 'Other'))
          and all(db(v) < -100 for v in sizes['Guitar']), sizes)

    lr.studio('undo', wait=0.3)   # (the mute)
    lr.studio('undo', wait=0.3)   # (Other's move)
    lr.studio('undo', wait=0.4)   # (Backing vocals' move)
    check('4. undo puts all three parts back as they were', clips_of(studio()) == clips_of(before), (clips_of(studio()), clips_of(before)))
finally:
    lr.stop()
print('%d failed' % len(failures) if failures else 'all passed')
sys.exit(1 if failures else 0)
