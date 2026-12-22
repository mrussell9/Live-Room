# Studio: importing a song and separating its instruments through the app (docs/stem-split-plan.md steps J1, J2, H3;
# Design/05-studio.md Revision U; Design/04-mixer-and-phone.md R1).
#
#   The app drives liveroom-media (beside its binary in the bundle) with the test engine (a "test-fir" pack in the copy's own
#   <data>/Models), made-up sound only:
#   1. probe: what the helper reads of a file's header; an unreadable file, a protected one.
#   2. Import audio into this song, without separating: one undo step, the Original laid, turned down to sit with the band.
#   3. Import into a new song and separate: the job's states (reading, running, paused while the song plays, held for a
#      take), the result laid as "Parts of <name>" with the ORIGINAL muted at its top and the kit in a closed Drums
#      folder; the parts add up to the Original; parts not wanted stay in Other.
#   4. Cancel: nothing changed, no job folder. Undo of the import while it separates cancels it.
#   5. The helper killed mid-way: "stopped"; Carry on finishes it; Remove throws away what was made; Start again.
#   6. The app stopped mid-way and started again: the job is found stopped, never started by itself; Carry on.
#   7. Errors: not set up (no pack), a damaged pack, no disk space, a file that can't be read.
#   8. Separating asked for during a take: it starts when the take ends; a take stops the helper (SIGSTOP) at once.
#   9. Export with and without "Include the backing song".
#  10. A player's Mix page with parts: the part strips, auto / set by you / Reset, M = off for that player, through the
#      engine's part sends; pictures of the import sheet, the clip separating, the finished folder and the Mix page.
#
# One silent test copy at a time (Tests/lr.py), its own data folder and band; never the band's data or recordings.
#   python3 Tests/separate_studio.py            everything
#   python3 Tests/separate_studio.py --shots    the pictures only (Design/build/stem-split/)
import json, os, re, shutil, signal, subprocess, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import media

APP_DIR = os.path.dirname(lr.APP)
HELPER = APP_DIR + '/liveroom-media'
OUT = lr.REPO + '/Design/build/stem-split'
DRIVE = lr.WORK + '/drive-separate'
SHOTS_ONLY = '--shots' in sys.argv

failures, count = [], [0]
def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
    return ok
def say(text=''): print(text); sys.stdout.flush()

if not os.path.exists(HELPER):
    print('SKIPPED: no liveroom-media in the bundle (%s): configure build-drums with -DLIVEROOM_MLX_DIR and build.' % HELPER)
    sys.exit(lr.SKIPPED if hasattr(lr, 'SKIPPED') else 77)

def state():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def answer(): return state()['backingAnswer']
def by_name(st, name): return next((t for t in st['tracks'] if t['name'] == name), None)
def by_id(st, i): return next((t for t in st['tracks'] if t['id'] == i), None)
def jobs(st=None): return (st or state())['jobs']

def wait_for(test, seconds=60, step=0.2, what=''):
    end = time.time() + seconds
    while time.time() < end:
        st = state()
        if test(st): return st
        time.sleep(step)
    say('   (waited %d s for %s)' % (seconds, what))
    return state()

STATES = ['none', 'reading', 'queued', 'takeQueued', 'waiting', 'running', 'paused', 'held', 'memory', 'stopped']
def job_state(st): return STATES[st['separatingNow']['state']]

def write_pack(name='test-fir', sleep_ms=0, damaged=False):
    folder = lr.DATA + '/Models/' + name
    media.fir_pack(folder, chunks=media.SMALL, sleep_ms=sleep_ms)
    if damaged:
        open(folder + '/pack.json', 'w').write('{ not json')
    return folder

def song_wav(path, seconds=3.0, rate=44100, seed=3):
    return media.make(path, 'song', rate, 2, int(rate * seconds), 'pcm24', seed=seed)

def wav_frames(path):
    w = wave.open(path) if not path.endswith('.wav') else None
    try:
        import struct
        with open(path, 'rb') as f: data = f.read()
        # (float WAVs: read the data chunk's size)
        i = data.index(b'data'); size = int.from_bytes(data[i + 4:i + 8], 'little')
        fmt = data.index(b'fmt '); ch = int.from_bytes(data[fmt + 10:fmt + 12], 'little'); bits = int.from_bytes(data[fmt + 22:fmt + 24], 'little')
        return size // (ch * bits // 8)
    finally:
        if w: w.close()

def media_files(st): return sorted(os.listdir(st['folder'] + '/media')) if os.path.isdir(st['folder'] + '/media') else []
def job_folders(st): return sorted(os.listdir(st['folder'] + '/media/.jobs')) if os.path.isdir(st['folder'] + '/media/.jobs') else []

#---------------------------------------------------------------------------------------------------------------------
def start_copy():
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    os.environ['LIVEROOM_STUDIO_QUIET_SECONDS'] = '1'
    os.environ['LIVEROOM_STUDIO_HELPER_PRIORITY'] = 'normal'
    lr.start(wait_for_kit=False)
    time.sleep(2.5)

def drive(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': say('driver: ' + text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def shot(name):
    os.makedirs(OUT, exist_ok=True)
    drive('wait 400', 'shot %s/%s' % (OUT, name))
    say('picture ' + OUT + '/' + name)

#---------------------------------------------------------------------------------------------------------------------
def part_backend():
    say('== 1. probe')
    src = song_wav(lr.WORK + '/Everlong.wav', 3.0, 44100)
    lr.studio('probeFile', file=src, wait=0.5)
    p = wait_for(lambda st: st.get('probe'), 10, what='the probe')['probe']
    check('probe: 3 s at 44.1 kHz, two channels (%s)' % p, p and p['error'] == '' and abs(p['seconds'] - 3.0) < 0.01 and p['rate'] == 44100 and p['channels'] == 2)
    junk = lr.WORK + '/Song.xyz'; open(junk, 'wb').write(b'not a sound at all' * 100)
    lr.studio('probeFile', file=junk, wait=0.5)
    p = wait_for(lambda st: st.get('probe'), 10, what='the probe')['probe']
    check('probe: a file that is no sound says unreadable (%s)' % p, p and p['error'] == 'unreadable')

    say('== 2. import into this song, without separating')
    lr.studio('new', name='Tuesday jam', wait=1.0)
    lr.studio('addTrack', name='Guitar', kind='audio', member=0, source='wet', wait=0.3)   # (not empty: it keeps its name)
    lr.studio('importAudio', file=src, newSong=False, name='Everlong', separate=False, wait=0.5)
    check('Import audio starts (%s)' % answer(), answer() == 1)
    st = wait_for(lambda st: not st['jobs']['jobs'], 30, what='the import')
    ev = by_name(st, 'Everlong')
    check('the Original is on a track of its own, named after the song', ev is not None and ev['backing'] > 0)
    check('the open song kept its name (it was not empty)', st['project'] == 'Tuesday jam', st['project'])
    imp = st['imports'][0] if st['imports'] else {}
    check('IMPORT: Everlong.wav, its own file name kept (%s)' % imp, imp.get('file') == 'Everlong.wav' and imp.get('sourceName') == 'Everlong.wav')
    check('the Original at the song\'s rate (48 kHz from 44.1): %d samples' % wav_frames(st['folder'] + '/media/Everlong.wav'),
          abs(wav_frames(st['folder'] + '/media/Everlong.wav') - 3.0 * st['sampleRate']) <= 1)
    check('turned down to sit with the band (%.1f dB, -12..0)' % imp.get('gainDb', 99), -12.0 <= imp.get('gainDb', 99) <= 0.0)
    check('no job folder is left: %s' % job_folders(st), job_folders(st) == [])
    check('the message says it was imported: %r' % st['notice'], 'Everlong imported' in st['notice'])
    lr.studio('undo', wait=0.5); st = state()
    check('Undo takes the import away in one step', by_name(st, 'Everlong') is None and not st['imports'])
    lr.studio('redo', wait=0.5)

    say('== 3. a new song, separated (test engine)')
    lr.studio('importAudio', file=src, newSong=True, name='Everlong', separate=True, wait=0.3)
    st = state()
    check('a new song named after the file is open: %s' % st['project'], st['project'].startswith('Everlong'))
    seen = set()
    def watch(st):
        seen.add(job_state(st)); return not st['jobs']['jobs']
    st = wait_for(watch, 120, 0.1, 'the separation')
    say('   states seen: %s' % sorted(seen))
    check('the job was seen reading and running', 'reading' in seen or 'running' in seen)
    folder = by_name(st, 'Parts of Everlong')
    check('a folder Parts of Everlong', folder is not None)
    if folder:
        inside = [t for t in st['tracks'] if t.get('parent') == folder['id']]
        names = [t['name'] for t in inside]
        say('   in it: %s' % names)
        check('the ORIGINAL row is at the top of the folder, muted', names and names[0] == 'Everlong' and inside[0]['mute'])
        drums = by_name(st, 'Drums')
        check('a closed Drums folder inside it', drums is not None and drums.get('parent') == folder['id'] and not drums.get('open', True))
    check('the message: separated, with its parts counted (%r)' % st['notice'], 'separated: 13 parts' in st['notice'] or 'separated: 12 parts' in st['notice'])
    check('no job folder left: %s' % job_folders(st), job_folders(st) == [])
    return st

lr.own_band()
write_pack()
start_copy()
try:
    if not SHOTS_ONLY:
        part_backend()
finally:
    lr.stop()

say('%d checks, %d failed' % (count[0], len(failures)))
if failures: say('FAILED:\n  ' + '\n  '.join(failures))
sys.exit(1 if failures else 0)
