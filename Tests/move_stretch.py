# "Move the looped stretch to" (owner, 2026-12-22: R U Mine's opening guitar was in Backing vocals; Project::moveStretch).
#
#   A song written by hand: a made-up import with two parts, Backing vocals (one tone) and Guitar (another), and the loop
#   over 1.0-2.0 s. Backing vocals' stretch is moved to Guitar through the arrange view (as the clip menu does), then:
#     1. the song's clips: Backing vocals keeps 0-1 s and 2-4 s, Guitar gains a clip of Backing vocals' file over the
#        stretch, the cuts cross over in 10 ms;
#     2. worked out from the clips, sample by sample, with the engine's own linear fades: the two parts still add up to
#        what they did before (the Original), and Backing vocals alone has no step at either cut;
#     3. heard: with Guitar muted, the Main mix has the Backing tone before and after the stretch and not inside it;
#        with Guitar on, it has it throughout;
#     4. one undo step ("Move to Guitar") puts the song back as it was.
#
# A silent test copy with a band of its own; every sound is made up here.  python3 Tests/move_stretch.py
import array, math, os, struct, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

TURNS = dict(vocals=17, guitar=11)   # whole turns in WINDOW samples: each tone is blind to the other there
WINDOW = 4800
LEVEL = 0.05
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
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok else '   ' + repr(detail)[:400])); sys.stdout.flush()
    if not ok: failures.append(what)

def studio(): return lr.get('/state')['studio']
def track(st, name): return next(t for t in st['tracks'] if t['name'] == name)

def render(clips, files, n):
    """a track as the engine plays it (Timeline.cpp renderClips): every clip not muted, its file from offset, linear fades"""
    out = [0.0] * n
    for c in clips:
        if c['mute']: continue
        x = files[c['file']]; s, L, off, fi, fo = int(c['start']), int(c['length']), int(c['offset']), int(c['fadeIn']), int(c['fadeOut'])
        for i in range(max(0, s), min(n, s + L)):
            g = 1.0
            if fi > 0 and i < s + fi: g *= (i - s) / fi
            if fo > 0 and i >= s + L - fo: g *= (s + L - i) / fo
            out[i] += x[off + i - s] * g
    return out

def heard():
    """the Main mix (its own tap) from the top for 3 s: the Backing tone's size around 0.4, 1.4 and 2.4 s"""
    f = lr.WORK + '/move-heard.wav'
    if os.path.exists(f): os.remove(f)
    lr.studio('locate', pos=0, wait=0.1); lr.studio('capture', seconds=7.0); lr.studio('play'); time.sleep(3.0); lr.studio('stop', wait=0.35)
    lr.studio('capture', file=f, wait=0.4)
    x = read_wav(f)[1][0]
    # (the capture starts a little before the song does: find the song's start by the first sound)
    start = next((i for i, v in enumerate(x) if abs(v) > 1e-4), 0)
    return {at: size_of(x, TURNS['vocals'], start + int(at * R[0])) for at in (0.4, 1.4, 2.4)}

def clips_of(st): return {t['name']: sorted((c['file'], c['start'], c['length'], c['offset'], c['fadeIn'], c['fadeOut']) for c in t['clips'])
                          for t in st['tracks'] if t['name'] in ('Backing vocals', 'Guitar')}

lr.own_band()
DRIVE = lr.WORK + '/drive-move-stretch'   # (the Studio's own view is made in a test copy with a driver folder: the arrange view's edits)
os.makedirs(DRIVE, exist_ok=True)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    lr.studio('new', name='Rate', wait=1.0); R[0] = r = int(studio()['sampleRate'])
    folder = write_song('Moves', [('Backing vocals', 'vocals', 'vocals'), ('Guitar', 'guitar', 'guitar')], seconds=4.0)
    lr.studio('switchSong', name='Moves', wait=1.5); lr.studio('countIn', bars=0)
    files = {f: read_wav(folder + '/media/' + f)[1][0] for f in ('Backing vocals.wav', 'Guitar.wav')}
    n = 4 * r
    before = studio()
    sum_before = [a + b for a, b in zip(render(track(before, 'Backing vocals')['clips'], files, n), render(track(before, 'Guitar')['clips'], files, n))]

    lr.studio('loop', **{'from': r, 'to': 2 * r, 'on': False}, wait=0.2)
    lr.studio('arrange', verb='moveStretch', clip=track(before, 'Backing vocals')['clips'][0]['id'], to=track(before, 'Guitar')['id'], wait=0.4)
    st = studio()
    a = st.get('arrange'); print('   arrange view:', a if not isinstance(a, dict) else (a.get('status'), a.get('verb')))
    bv, gt = track(st, 'Backing vocals')['clips'], track(st, 'Guitar')['clips']
    half = round(0.010 * r) // 2
    print('   Backing vocals: %s' % [(c['start'], c['start'] + c['length'], c['fadeIn'], c['fadeOut']) for c in bv])
    print('   Guitar:         %s' % [(c['file'], c['start'], c['start'] + c['length'], c['fadeIn'], c['fadeOut']) for c in gt])
    check('1. Backing vocals keeps the song either side of the stretch, crossing over at each cut',
          sorted((c['start'], c['start'] + c['length']) for c in bv) == [(0, r + half), (2 * r - half, n)], bv)
    moved = [c for c in gt if c['file'] == 'Backing vocals.wav']
    check('...and Guitar gains the stretch, from Backing vocals\' file, at the same place, crossing over in 10 ms',
          len(moved) == 1 and moved[0]['start'] == r - half and moved[0]['start'] + moved[0]['length'] == 2 * r + half
          and moved[0]['offset'] == r - half and moved[0]['fadeIn'] == 2 * half and moved[0]['fadeOut'] == 2 * half, moved)
    check('...in one undo step, "Move to Guitar"', st.get('undo') == 'Move to Guitar', st.get('undo'))

    b_now, g_now = render(bv, files, n), render(gt, files, n)
    worst = max(abs(a + b - c) for a, b, c in zip(b_now, g_now, sum_before))
    check('2. the two parts still add up to what they did (largest difference %.1f dB)' % db(worst), worst < 1e-6, worst)
    tone = files['Backing vocals.wav']
    slope = max(abs(tone[i + 1] - tone[i]) for i in range(WINDOW))
    steps = max(abs(b_now[i + 1] - b_now[i]) for i in list(range(r - 2 * half, r + 2 * half)) + list(range(2 * r - 2 * half, 2 * r + 2 * half)))
    check('...and Backing vocals alone has no step at either cut (%.5f against the tone\'s own %.5f)' % (steps, slope), steps <= slope * 1.05, steps)
    inside = max(abs(v) for v in b_now[r + half: 2 * r - half])
    check('...and nothing of it is left inside the stretch', inside == 0.0, inside)

    found = heard()
    check('3. heard: the Backing tone throughout with Guitar on (%s)' % ' '.join('%.1f' % db(v) for v in found.values()),
          all(abs(db(v) - db(LEVEL)) < 0.5 for v in found.values()), found)
    lr.studio('set', track=track(st, 'Guitar')['id'], name='mute', value=True, wait=0.3)
    found = heard()
    check('...and with Guitar muted, before and after the stretch but not inside it (%s)' % ' '.join('%.1f' % db(v) for v in found.values()),
          abs(db(found[0.4]) - db(LEVEL)) < 0.5 and abs(db(found[2.4]) - db(LEVEL)) < 0.5 and db(found[1.4]) < -100, found)

    lr.studio('undo', wait=0.3)   # (the mute)
    lr.studio('undo', wait=0.4)   # (the move)
    check('4. undo puts both parts back as they were', clips_of(studio()) == clips_of(before), (clips_of(studio()), clips_of(before)))
finally:
    lr.stop()
print('%d failed' % len(failures) if failures else 'all passed')
sys.exit(1 if failures else 0)
