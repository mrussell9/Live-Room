# A song saved while Live Room still split songs opens as ordinary tracks that sound as it did (owner, 2026-12-23:
# 'Get rid of clone hero imports and song splitting in this app. it is out of scope'; Project.h, RETIRED 2026-12-23).
#
#   A song written by hand as the app with splitting saved it: a made-up import with three parts, Backing vocals,
#   Guitar and Other, each its own tone; the looped stretch [1 s, 2 s) moved from Backing vocals and from Other to
#   Guitar (the first written with `adds`, the second without, as the first build did: GAP children on the clips moved
#   from); Other's part taken away by Mix them like other tracks (partWas); a drum chart flag and a player's part
#   sends. Opened, then:
#     1. the parts are ordinary tracks: Backing vocals and Other are the two pieces each played, crossing over as
#        before; each stretch moved into Guitar is on a track of its own beside it, "Guitar (moved in)", with Guitar's
#        level, pan and effects and ids of their own; no retired property in the state; the song is marked changed;
#     2. project.before-parts.xml holds the file as it was read; saved, the file has no retired property;
#     3. every track can be armed;
#     4. heard, the Main mix is the three files added up, sample for sample, at the crossovers too;
#     5. with Guitar and its moved-in tracks muted, Backing vocals and Other are heard whole outside the stretch, not in it;
#     6. opened again, nothing changes, the song is not marked changed and its file is not written again.
#
# A silent test copy with a band of its own; every sound is made up here.  python3 Tests/old_split_song_opens.py
import array, json, math, os, struct, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

TURNS = dict(vocals=17, guitar=11, other=19)   # whole turns in WINDOW samples: each tone is blind to the others there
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


RETIRED = ('separated=', ' part=', 'partWas=', 'stem=', 'PARTSENDS', 'PARTSEND', '<GAP', ' adds=', 'drumChart=')
PARTS = ('Backing vocals', 'Guitar', 'Other')

def write_old_song(name, seconds=4.0, import_id=90):
    """the song as the app with splitting saved it after two moves of the looped stretch [1 s, 2 s) to Guitar: Backing
    vocals' with `adds` on the moved clip, Other's without it (as the first build wrote it); Other's part was taken
    away by Mix them like other tracks (partWas); a drum chart flag; a player's part sends"""
    r = R[0]; n = int(r * seconds); half = round(0.010 * r) // 2
    folder = lr.DATA + '/Projects/' + name; os.makedirs(folder + '/media', exist_ok=True)
    for track, what in zip(PARTS, ('vocals', 'guitar', 'other')):
        tone_file(folder + '/media/%s.wav' % track, TURNS[what], seconds)
    gap = '<GAP from="%d" to="%d" fadeIn="%d"/>' % (r, 2 * r, 2 * half)
    def clip(cid, f, start, length, offset, fade, extra='', inner=''):
        return ('<CLIP id="%d" name="%s" start="%d" length="%d" file="%s.wav" offset="%d" gainDb="0" fadeIn="%d" fadeOut="%d" take="%d"%s>%s</CLIP>'
                % (cid, f, start, length, f, offset, fade, fade, cid, extra, inner))
    moved = dict(start=r - half, length=r + 2 * half, offset=r - half, fade=2 * half)
    tracks = [
        ('Backing vocals', ' part="vocals" stem="backingVocals"', clip(40, 'Backing vocals', 0, n, 0, 0, inner=gap)),
        ('Guitar', ' part="guitar" stem="guitar"', clip(41, 'Guitar', 0, n, 0, 0)
            + clip(43, 'Backing vocals', extra=' adds="1"', **moved) + clip(44, 'Other', **moved)),
        ('Other', ' partWas="other" stem="other"', clip(42, 'Other', 0, n, 0, 0, inner=gap)),
    ]
    text = ''
    for k, (track, props, clips) in enumerate(tracks):
        text += ('<TRACK id="%d" name="%s" kind="audio" member="" source="wet" gainDb="0" pan="0" backing="%d"%s>%s'
                 '<FX id="%d" name="Made-up effect" plugin="nothing:here" state="" bypass="1"/></TRACK>' % (k + 1, track, import_id, props, clips, 60 + k))
    text += '<IMPORT id="%d" name="Made up" file="Made up.wav" sourceName="Made up.mp3" gainDb="0" separated="Made up.split.json"/>' % import_id
    text += '<PARTSENDS><PARTSEND member="m1" part="guitar" gainDb="-6" mute="0"/></PARTSENDS>'
    open(folder + '/project.xml', 'w', encoding='utf-8').write(
        '<?xml version="1.0" encoding="UTF-8"?>\n<PROJECT name="%s" sampleRate="%d" bpm="120" beatsPerBar="4" nextId="200" drumChart="1">%s</PROJECT>'
        % (name, R[0], text))
    return folder

failures = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok else '   ' + repr(detail)[:500])); sys.stdout.flush()
    if not ok: failures.append(what)

def studio(): return lr.get('/state')['studio']
def track(st, name): return next(t for t in st['tracks'] if t['name'] == name)

def capture(seconds=3.0):
    """the Main mix (its own tap) played from the top: left side, from the song's first sound"""
    f = lr.WORK + '/old-split-heard.wav'
    if os.path.exists(f): os.remove(f)
    lr.studio('locate', pos=0, wait=0.1); lr.studio('capture', seconds=seconds + 4.0); lr.studio('play'); time.sleep(seconds); lr.studio('stop', wait=0.35)
    lr.studio('capture', file=f, wait=0.4)
    x = read_wav(f)[1][0]
    first = next((i for i, v in enumerate(x) if abs(v) > 1e-6), 0)
    return x[max(0, first - 1):]   # (the song's first sample is a zero: every tone starts at its own zero)

lr.own_band()
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    lr.studio('new', name='Rate', wait=1.0); R[0] = r = int(studio()['sampleRate'])
    folder = write_old_song('Old split')
    written = open(folder + '/project.xml', encoding='utf-8').read()
    lr.studio('switchSong', name='Old split', wait=1.5); lr.studio('countIn', bars=0)
    st = studio()
    half = round(0.010 * r) // 2
    names = [t['name'] for t in st['tracks'] if not t.get('master')]
    for t in st['tracks']:
        print('   %-26s %s' % (t['name'], [(c['file'][:7], c['start'], c['start'] + c['length'], c['offset'], c['fadeIn'], c['fadeOut']) for c in t.get('clips', [])]))

    check('1. opened as ordinary tracks: each part, then a track of its own for each stretch moved into Guitar (%s)' % names,
          names[:5] == ['Backing vocals', 'Guitar', 'Guitar (moved in)', 'Guitar (moved in)', 'Other'], names)
    bv = sorted((c['start'], c['length'], c['offset'], c['fadeIn'], c['fadeOut']) for c in track(st, 'Backing vocals')['clips'])
    want = [(0, r + half, 0, 0, 2 * half), (2 * r - half, 2 * r + half, 2 * r - half, 2 * half, 0)]
    check('...Backing vocals is the two pieces it played, crossing over in 10 ms', bv == want, (bv, want))
    oth = sorted((c['start'], c['length'], c['offset'], c['fadeIn'], c['fadeOut']) for c in track(st, 'Other')['clips'])
    check('...and so is Other', oth == want, oth)
    pieces = track(st, 'Backing vocals')['clips']
    check('...its pieces have ids of their own and one take group', len(pieces) == 2 and pieces[0]['id'] != pieces[1]['id']
          and pieces[0].get('take') == pieces[1].get('take'), pieces)
    g = [t for t in st['tracks'] if t['name'] in ('Guitar', 'Guitar (moved in)')]
    files = [[c['file'] for c in t['clips']] for t in g]
    check('...Guitar keeps its own clip, each moved stretch on its own track (%s)' % files,
          files == [['Guitar.wav'], ['Backing vocals.wav'], ['Other.wav']], files)
    check('...the moved-in tracks have Guitar\'s level, pan and effects, and ids of their own',
          all(t['gainDb'] == g[0]['gainDb'] and t['pan'] == g[0]['pan'] and len(t.get('effects', [])) == len(g[0].get('effects', [])) for t in g)
          and len({t['id'] for t in g}) == 3
          and len({e['id'] for t in g for e in t.get('effects', [])}) == len([e for t in g for e in t.get('effects', [])]), g)
    text = json.dumps(st)
    check('...no retired property in the state', not any(w in text for w in ('"part"', '"partWas"', '"stem"', '"adds"', '"gaps"', '"separated"', 'drumChart', 'partSends')), [w for w in ('"part"', '"stem"', '"adds"', '"gaps"') if w in text])
    check('...the song is marked changed (it is no longer what the file says)', st.get('dirty') is True, st.get('dirty'))
    before = folder + '/project.before-parts.xml'
    check('2. project.before-parts.xml holds the file as it was read', os.path.exists(before) and open(before, encoding='utf-8').read() == written)

    lr.studio('save', wait=0.8)
    saved = open(folder + '/project.xml', encoding='utf-8').read()
    check('...saved, the song file has no retired property (%s)' % [w for w in RETIRED if w in saved], not any(w in saved for w in RETIRED))
    check('...and the IMPORT itself is kept', '<IMPORT' in saved and 'sourceName="Made up.mp3"' in saved)

    for t in st['tracks']:
        if t['name'] in PARTS or t['name'] == 'Guitar (moved in)':
            lr.studio('set', track=t['id'], name='armed', value=True, wait=0.1)
    armed = {t['name'] + str(t['id']): t.get('armed') for t in studio()['tracks'] if t['name'] in PARTS or t['name'] == 'Guitar (moved in)'}
    check('3. every track can be armed as any other (%s)' % armed, len(armed) == 5 and all(armed.values()), armed)
    for t in st['tracks']:
        if t['name'] in PARTS or t['name'] == 'Guitar (moved in)':
            lr.studio('set', track=t['id'], name='armed', value=False, wait=0.1)

    wavs = {name: read_wav(folder + '/media/' + name + '.wav')[1][0] for name in PARTS}
    song = [a + b + c for a, b, c in zip(*(wavs[p] for p in PARTS))]
    x = capture()
    probe = range(int(0.2 * r), int(0.2 * r) + 2000)
    lag = min(range(-1000, 1000), key=lambda k: sum(abs(x[i + k] - song[i]) for i in probe[::10]) if all(0 <= i + k < len(x) for i in (probe[0], probe[-1])) else 9e9)
    span = range(int(0.05 * r), 3 * r)
    worst = max((abs(x[i + lag] - song[i]), i) for i in span) if len(x) > 3 * r + abs(lag) else (1.0, -1)
    edges = max(abs(x[i + lag] - song[i]) for i in list(range(r - 4 * half, r + 4 * half)) + list(range(2 * r - 4 * half, 2 * r + 4 * half))) if worst[1] >= 0 else 1.0
    check('4. heard: the Main mix is the three files added up, sample by sample from 50 ms (largest difference %.1f dB at %.4f s; '
          'around the crossovers %.1f dB; lag %d)' % (db(worst[0]), worst[1] / r, db(edges), lag), worst[0] < 1e-5, worst)

    for t in g:
        lr.studio('set', track=t['id'], name='mute', value=True, wait=0.2)
    x = capture()
    sizes = {name: [size_of(x, TURNS[w], int(at * r)) for at in (0.4, 1.4, 2.4)] for name, w in (('Backing vocals', 'vocals'), ('Guitar', 'guitar'), ('Other', 'other'))}
    show = '; '.join('%s %s' % (k, ' '.join('%.0f' % db(v) for v in vs)) for k, vs in sizes.items())
    check('5. with Guitar and its moved-in tracks muted, Backing vocals and Other before and after the stretch, not inside it, and no Guitar (%s)' % show,
          all(abs(db(sizes[k][0]) - db(LEVEL)) < 0.5 and abs(db(sizes[k][2]) - db(LEVEL)) < 0.5 and db(sizes[k][1]) < -100 for k in ('Backing vocals', 'Other'))
          and all(db(v) < -100 for v in sizes['Guitar']), sizes)
    for t in g:
        lr.studio('set', track=t['id'], name='mute', value=False, wait=0.2)
    lr.studio('save', wait=0.8)

    saved = open(folder + '/project.xml', encoding='utf-8').read()
    same = lambda s: [(t['name'], t['id'], [(c['id'], c['file'], c['start'], c['length'], c['offset'], c['fadeIn'], c['fadeOut']) for c in t.get('clips', [])]) for t in s['tracks']]
    kept = same(studio())
    lr.studio('switchSong', name='Rate', wait=1.0)
    lr.studio('switchSong', name='Old split', wait=1.5)
    again = studio()
    check('6. opened again: not marked changed', again.get('dirty') is False, again.get('dirty'))
    check('...and nothing in it changed', same(again) == kept, (same(again), kept))
    time.sleep(4.0)
    check('...and the file is not written again', open(folder + '/project.xml', encoding='utf-8').read() == saved)
    check('...and project.before-parts.xml is still the file as it was first read', open(before, encoding='utf-8').read() == written)
finally:
    lr.stop()
print('%d failed' % len(failures) if failures else 'all passed')
sys.exit(1 if failures else 0)
