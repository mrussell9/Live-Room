# Import Clone Hero song... (owner, 2026-12-22: "import from a folder for the clone hero song and it will automatically
# take care of everything using what is in the folder"; Studio::importCloneHero, Source/Studio/DrumChart.h).
#
#   Made-up Clone Hero folders, a made-up song in each, and the test separation engine (a "test-fir" pack):
#   1. notes.chart (pro drums, a tempo change, accents and ghosts, a tom and the three cymbals) with song.ini: a new
#      song named "Artist - Name"; the drum chart on the drummer's MIDI track, heard (unmuted), each hit at its time to
#      the sample through the tempo change, on General MIDI drum notes with its velocity; one undo step; the song
#      separated, and its drum parts laid muted while every other part plays.
#   2. notes.mid (the Rock Band layout: PART DRUMS, tom marks, [ENABLE_CHART_DYNAMICS]): the same notes.
#   3. A folder whose song is in pieces (drums.ogg, guitar.ogg): refused, saying why, nothing made.
#
# One silent test copy at a time (Tests/lr.py), a made-up band; never the band's data.   python3 Tests/clone_hero.py
import os, re, shutil, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import media

HELPER = os.path.dirname(lr.APP) + '/liveroom-media'
if not os.path.exists(HELPER):
    print('SKIPPED: no liveroom-media in the bundle'); sys.exit(77)

failures = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok else '   ' + repr(detail)[:600])); sys.stdout.flush()
    if not ok: failures.append(what)

def state():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now

def wait_for(test, seconds=90):
    end = time.time() + seconds
    while time.time() < end:
        st = state()
        if test(st): return st
        time.sleep(0.2)
    return state()

# The made-up drum part: resolution 192; 120 BPM for the first bar (768 ticks = 2 s), then 60 BPM (192 ticks = 1 s).
#   tick    seconds  what                                    -> note, velocity
#   0       0.0      kick + yellow cymbal                    -> 36 96, 42 96
#   384     1.0      red accented                            -> 38 120
#   768     2.0      blue tom                                -> 45 96
#   960     3.0      green cymbal + red ghost                -> 49 96, 38 50
#   1152    4.0      blue cymbal alone + 2x kick             -> 57 96 (crash 2), 36 96
#   1344    5.0      yellow tom                              -> 48 96
#   1440..  5.5-7.0  blue cymbal ridden, 4 hits 0.5 s apart  -> 51 96 each
WANT = [(0.0, 36, 96), (0.0, 42, 96), (1.0, 38, 120), (2.0, 45, 96), (3.0, 38, 50), (3.0, 49, 96), (4.0, 36, 96), (4.0, 57, 96), (5.0, 48, 96)] + [(5.5 + 0.5 * i, 51, 96) for i in range(4)]

CHART = '''\ufeff[Song]\r\n{\r\n  Name = "Test song"\r\n  Resolution = 192\r\n  Offset = 0\r\n}\r\n[SyncTrack]\r\n{\r\n  0 = TS 4\r\n  0 = B 120000\r\n  768 = B 60000\r\n}\r\n[ExpertDrums]\r\n{\r\n
  0 = N 0 0\r\n  0 = N 2 0\r\n  0 = N 66 0\r\n
  384 = N 1 0\r\n  384 = N 35 0\r\n
  768 = N 3 0\r\n
  960 = N 4 0\r\n  960 = N 68 0\r\n  960 = N 1 0\r\n  960 = N 41 0\r\n
  1152 = N 3 0\r\n  1152 = N 67 0\r\n  1152 = N 32 0\r\n
  1344 = N 2 0\r\n  1344 = S 2 192\r\n''' + ''.join('  %d = N 3 0\r\n  %d = N 67 0\r\n' % (t, t) for t in (1440, 1536, 1632, 1728)) + '''}\r\n'''

def vlq(n):
    b = [n & 0x7f]; n >>= 7
    while n: b.insert(0, 0x80 | (n & 0x7f)); n >>= 7
    return bytes(b)
def mtrk(events):
    data = bytearray(); last = 0
    for tick, b in sorted(events, key=lambda e: e[0]):
        data += vlq(tick - last) + b; last = tick
    data += vlq(0) + b'\xff\x2f\x00'
    return b'MTrk' + struct.pack('>I', len(data)) + bytes(data)
def notes_mid(path):
    """the same part in the Rock Band layout, 480 ticks a beat"""
    tempo = mtrk([(0, b'\xff\x51\x03' + (500000).to_bytes(3, 'big')), (1920, b'\xff\x51\x03' + (1000000).to_bytes(3, 'big'))])
    ev = [(0, b'\xff\x03\x0aPART DRUMS'), (0, b'\xff\x01\x17[ENABLE_CHART_DYNAMICS]')]
    def hit(tick, n, v=100): ev.extend([(tick, bytes([0x90, n, v])), (tick + 60, bytes([0x80, n, 0]))])
    def mark(tick, n): ev.extend([(tick, bytes([0x90, n, 100])), (tick + 100, bytes([0x80, n, 0]))])
    hit(0, 96); hit(0, 98)
    hit(960, 97, 127)
    mark(1920, 111); hit(1920, 99)
    hit(2400, 100); hit(2400, 97, 1)
    hit(2880, 99); hit(2880, 95)
    mark(3360, 110); hit(3360, 98)
    for t in (3600, 3840, 4080, 4320): hit(t, 99)
    open(path, 'wb').write(b'MThd' + struct.pack('>IHHH', 6, 1, 2, 480) + tempo + mtrk(ev))

def folder(name, chart=None, mid=False, pieces=False, seconds=8):
    f = lr.WORK + '/charts/' + name
    shutil.rmtree(f, ignore_errors=True); os.makedirs(f)
    open(f + '/song.ini', 'w').write('[song]\r\nname = %s\r\nartist = Made up\r\npro_drums = True\r\ndelay = 0\r\n' % name)
    if mid: notes_mid(f + '/notes.mid')
    else: open(f + '/notes.chart', 'w', encoding='utf-8', newline='').write(CHART)
    media.make(f + '/song.wav', 'song', 44100, 2, 44100 * seconds, 'pcm24', seed=len(name))
    if pieces:
        for p in ('drums', 'guitar'): media.make(f + '/%s.wav' % p, 'song', 44100, 2, 44100, 'pcm24', seed=2)
    return f

def chart_notes(st):
    lr.studio('save', wait=0.6)
    text = open(st['folder'] + '/project.xml', encoding='utf-8').read()
    clip = re.search(r'<CLIP [^>]*name="Drum chart"[^>]*>(.*?)</CLIP>', text, re.S)
    if not clip: return None
    return sorted((int(a['t']), int(a['note']), int(a['velocity']), int(a.get('channel', 1)), int(a['length']))
                  for a in (dict(re.findall(r'(\w+)="([^"]*)"', n)) for n in re.findall(r'<NOTE [^>]*>', clip.group(1))))

lr.own_band()
os.makedirs(lr.DATA + '/Models', exist_ok=True)
media.fir_pack(lr.DATA + '/Models/test-fir', chunks=media.SMALL)
os.environ['LIVEROOM_STUDIO_QUIET_SECONDS'] = '1'
os.environ['LIVEROOM_STUDIO_HELPER_PRIORITY'] = 'normal'
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    lr.cmd(a='addMember', type='Drums', wait=0.8)
    drummer = lr.get('/state')['members'][0]['id']

    for case, mid in (('1. notes.chart', False), ('2. notes.mid', True)):
        name = 'Chart' if not mid else 'Midchart'
        lr.studio('importCloneHero', folder=folder(name, mid=mid), member=drummer, wait=0.5)
        st = state(); said = st.get('midiImport', '')
        print('   ' + said)
        check(case + ': a new song, "Made up - %s"' % name, st['project'].startswith('Made up - ' + name), st['project'])
        midi = [t for t in st['tracks'] if t.get('kind') == 'midi' and t['clips']]
        check('...the drum chart on the drummer\'s MIDI track, heard',
              len(midi) == 1 and not midi[0].get('mute'), [(t['name'], t.get('mute')) for t in midi])
        R = int(st['sampleRate'])
        got = chart_notes(st)
        want = sorted((int(round(s * R)), n, v, 10, int(round(0.06 * R))) for s, n, v in WANT)
        check('...every hit at its time to the sample through the tempo change, its drum and velocity', got == want, (got, want))

        st = wait_for(lambda st: not st['jobs']['jobs'] and any(t.get('part') for t in st['tracks']))
        parts = [t for t in st['tracks'] if t.get('part') and t.get('kind') == 'audio']
        drums = [t for t in parts if t['part'] == 'drums']; others = [t for t in parts if t['part'] != 'drums']
        print('   parts: %s' % [(t['name'], t['part'], bool(t.get('mute'))) for t in parts])
        check('...separated: the song\'s drum parts muted, every other part heard',
              drums and others and all(t.get('mute') for t in drums) and not any(t.get('mute') for t in others),
              [(t['name'], t['part'], t.get('mute')) for t in parts])
        if not mid:
            steps = []
            for _ in range(3):   # (the separation, the song's import, the chart: the chart is one step of its own)
                steps.append(state().get('undo')); lr.studio('undo', wait=0.4)
            st = state()
            print('   undone: %s' % steps)
            check('...undo takes the chart away again, as its own step "Import drum chart"', steps[-1] == 'Import drum chart' and  not any(t['clips'] for t in st['tracks'] if t.get('kind') == 'midi'),
                  [(t['name'], t['clips']) for t in st['tracks'] if t.get('kind') == 'midi'])

    # 4. played at once: the drum chart is there before the song, and playing it must not hold the song back (owner,
    #    2026-12-23: "it only seems to import the MIDI"; the helper paused reading the song while the song played)
    f = folder('Played', seconds=240)
    lr.studio('importCloneHero', folder=f, member=drummer, wait=0.05)
    lr.studio('locate', pos=0, wait=0.05); lr.studio('play', wait=0.2)
    st = wait_for(lambda st: any(t.get('kind') == 'audio' and t['clips'] and not t.get('part') for t in st['tracks']), seconds=30)
    playing = state().get('playing')
    lr.studio('stop', wait=0.3)
    check('4. played as soon as the chart is in: the song itself arrives while it plays',
          playing and any(t.get('kind') == 'audio' and t['clips'] and not t.get('part') for t in st['tracks']),
          (playing, [(t['name'], t.get('kind'), len(t['clips'])) for t in st['tracks']]))
    wait_for(lambda st: not st['jobs']['jobs'], seconds=120)

    songs = state()['project']
    lr.studio('importCloneHero', folder=folder('Pieces', pieces=True), member=drummer, wait=0.5)
    st = state()
    check('3. a song in pieces is refused, saying why (%s), nothing made' % st.get('midiImport'),
          'pieces' in st.get('midiImport', '') and st['project'] == songs, st['project'])
finally:
    lr.stop()
print('%d failed' % len(failures) if failures else 'all passed')
sys.exit(1 if failures else 0)
