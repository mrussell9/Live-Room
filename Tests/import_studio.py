# Studio: importing a song through the app (Import audio...; Source/Studio/MediaJobs.cpp). The app drives liveroom-media
# (beside its binary in the bundle), made-up sound only:
#   1. probe: what the helper reads of a file's header; a file that is no sound.
#   2. Import audio into this song: the Original on a track of its own, turned down to sit with the band, one undo step,
#      no job folder left; a file it can't read is refused, nothing added.
#   3. Into a new song named after the file.
#   4. A take holds the helper (SIGSTOP) while it reads: "held", and it reads on after the take; the Original laid.
#   5. Cancel while it reads: nothing changed, no Original, no job folder. Undo of an import takes it away in one step.
#   6. The helper killed while it reads: "reading it stopped", nothing laid, nothing left.
#   7. The app stopped while it reads and started again: what was left is cleaned up, nothing laid, nothing started.
#   8. A leftover job folder beside a whole <name>.wav that a clip plays (no IMPORT names it): the file stays; beside
#      one that nothing plays, it goes. The job folders go either way.
# (Song splitting was taken out on 2026-12-23: the owner, "I dont want song splitting as part of this app".)
#
# One silent test copy at a time (Tests/lr.py), its own data folder and band; never the band's data or recordings.
#   python3 Tests/import_studio.py
import json, os, re, shutil, signal, subprocess, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import media

APP_DIR = os.path.dirname(lr.APP)
HELPER = APP_DIR + '/liveroom-media'
DRIVE = lr.WORK + '/drive-import'

failures, count = [], [0]
def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
    return ok
def say(text=''): print(text); sys.stdout.flush()

if not os.path.exists(HELPER):
    print('SKIPPED: no liveroom-media in the bundle (%s): build build-drums.' % HELPER)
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

STATES = ['none', 'reading', 'queued', 'takeQueued', 'held']   # (MediaJobs.h, Importing::State)
def job_state(st): return STATES[st['importingNow']['state']]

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

def media_files(st): return sorted(f for f in os.listdir(st['folder'] + '/media') if not f.startswith('.')) if os.path.isdir(st['folder'] + '/media') else []
def job_folders(st): return sorted(os.listdir(st['folder'] + '/media/.jobs')) if os.path.isdir(st['folder'] + '/media/.jobs') else []
def helper_pids():
    out = subprocess.run(['ps', '-axo', 'pid,stat,command'], capture_output=True, text=True).stdout
    return [(int(l.split()[0]), l.split()[1]) for l in out.splitlines() if 'liveroom-media run' in l and lr.DATA in l]

def start_copy():
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    os.environ['LIVEROOM_STUDIO_HELPER_PRIORITY'] = 'normal'
    lr.start(wait_for_kit=False)
    time.sleep(2.5)

LONG = []
def long_song():
    """twelve made-up minutes at 44.1 kHz: long enough to be caught while it is read in (made once)"""
    if not LONG: LONG.append(media.make(lr.WORK + '/Long one.wav', 'test', 44100, 2, 44100 * 60 * 12, 'pcm16', seed=9))
    return LONG[0]

def reading(name):
    """Import audio of the long song into a new song; waits until it is being read, with some percent done"""
    lr.studio('importAudio', file=long_song(), newSong=True, name=name, wait=0.3)
    return wait_for(lambda st: job_state(st) == 'reading' and st['importingNow']['percent'] > 3, 30, 0.05, 'reading')

def part_import():
    say('== 1. probe')
    src = song_wav(lr.WORK + '/Everlong.wav', 3.0, 44100)
    lr.studio('probeFile', file=src, wait=0.5)
    p = wait_for(lambda st: st.get('probe'), 10, what='the probe')['probe']
    check('probe: 3 s at 44.1 kHz, two channels (%s)' % p, p and p['error'] == '' and abs(p['seconds'] - 3.0) < 0.01 and p['rate'] == 44100 and p['channels'] == 2)
    junk = lr.WORK + '/Song.xyz'; open(junk, 'wb').write(b'not a sound at all' * 100)
    lr.studio('probeFile', file=junk, wait=0.5)
    p = wait_for(lambda st: st.get('probe'), 10, what='the probe')['probe']
    check('probe: a file that is no sound says unreadable (%s)' % p, p and p['error'] == 'unreadable')

    say('== 2. import into this song')
    lr.studio('new', name='Tuesday jam', wait=1.0)
    lr.studio('addTrack', name='Guitar', kind='audio', member=0, source='wet', wait=0.3)   # (not empty: it keeps its name)
    lr.studio('importAudio', file=src, newSong=False, name='Everlong', wait=0.5)
    check('Import audio starts (%s)' % answer(), answer() == 1)
    st = wait_for(lambda st: not st['jobs']['jobs'] and st['imports'], 30, what='the import')
    ev = by_name(st, 'Everlong')
    check('the Original is on a track of its own, named after the song', ev is not None and ev['backing'] > 0)
    check('the open song kept its name (it was not empty)', st['project'] == 'Tuesday jam', st['project'])
    imp = st['imports'][0] if st['imports'] else {}
    check('IMPORT: Everlong.wav, its own file name kept (%s)' % imp, imp.get('file') == 'Everlong.wav' and imp.get('sourceName') == 'Everlong.wav')
    check('the Original at the song\'s rate (from 44.1 kHz): %d samples' % wav_frames(st['folder'] + '/media/Everlong.wav'),
          abs(wav_frames(st['folder'] + '/media/Everlong.wav') - 3.0 * st['sampleRate']) <= 1)
    check('turned down to sit with the band (%.1f dB, -12..0)' % imp.get('gainDb', 99), -12.0 <= imp.get('gainDb', 99) <= 0.0)
    check('no job folder is left: %s' % job_folders(st), job_folders(st) == [])
    check('the message says it was imported: %r' % st['notice'], 'Everlong imported' in st['notice'])
    check('one undo step, "Import Everlong" (%s)' % st['undo'], st['undo'] == 'Import Everlong')
    lr.studio('undo', wait=0.5); st = state()
    check('Undo takes the import away in one step', by_name(st, 'Everlong') is None and not st['imports'])
    lr.studio('redo', wait=0.5); st = state()
    check('Redo brings it back', by_name(st, 'Everlong') is not None and len(st['imports']) == 1)
    lr.studio('importAudio', file=junk, newSong=False, name='Song', wait=0.5)
    st = wait_for(lambda st: not st['jobs']['jobs'], 20, what='the refusal')
    check('a file it can\'t read: "Can\'t open Song.xyz" and nothing added (%r)' % st['notice'], "Can't open Song.xyz" in st['notice'] and by_name(st, 'Song') is None)
    check('...and nothing left in media (%s)' % media_files(st), media_files(st) == ['Everlong.wav'] and job_folders(st) == [])

    say('== 3. into a new song')
    lr.studio('importAudio', file=src, newSong=True, name='Everlong', wait=0.3)
    st = wait_for(lambda st: not st['jobs']['jobs'] and st['imports'], 30, what='the import')
    check('a new song named after the file is open, holding the Original (%s)' % st['project'],
          st['project'].startswith('Everlong') and st['project'] != 'Tuesday jam' and by_name(st, 'Everlong') is not None)

def part_states():
    say('== 4. a take holds the helper while it reads')
    st = reading('Held one')
    check('reading, with a percent (%s)' % st['importingNow'], job_state(st) == 'reading')
    lr.studio('recordTake', wait=0.8)
    st = state(); pids = helper_pids()
    check('held for a take: state held, the helper stopped (recording %s, %s, %s)' % (st['recording'], job_state(st), pids),
          st['recording'] and job_state(st) == 'held' and pids and all(stat.startswith('T') for _, stat in pids))
    at = st['importingNow']['percent']; time.sleep(1.0)
    check('...and it reads nothing while held (%.1f %%, then %.1f %%)' % (at, state()['importingNow']['percent']), state()['importingNow']['percent'] == at)
    lr.studio('stop', wait=0.6)
    st = wait_for(lambda st: not st['jobs']['jobs'] and st['imports'], 120, what='the import after the take')
    check('after the take it reads on to the end: the Original laid (%r)' % st['notice'], by_name(st, 'Held one') is not None and job_folders(st) == [])

    say('== 5. cancel while it reads')
    st = reading('Cancel me')
    lr.studio('cancelImport', wait=0.3)
    st = wait_for(lambda st: not st['jobs']['jobs'], 20, what='the cancel')
    check('cancelled: "Import cancelled. Nothing was changed." (%r)' % st['notice'], 'Import cancelled. Nothing was changed.' in st['notice'])
    check('...nothing laid, no Original, no job folder (%s, %s)' % (media_files(st), job_folders(st)),
          by_name(st, 'Cancel me') is None and not st['imports'] and media_files(st) == [] and job_folders(st) == [])
    check('...and no helper left (%s)' % helper_pids(), not helper_pids())

    say('== 6. the helper killed while it reads')
    st = reading('Killed one')
    lr.studio('killHelper', wait=1.0)
    st = wait_for(lambda st: not st['jobs']['jobs'], 15, what='the end of the job')
    check('killed: "reading it stopped. Import it again." (%r)' % st['notice'], 'reading it stopped. Import it again.' in st['notice'])
    check('...nothing laid, nothing left (%s, %s)' % (media_files(st), job_folders(st)),
          by_name(st, 'Killed one') is None and not st['imports'] and media_files(st) == [] and job_folders(st) == [])

    say('== 7. the app stopped while it reads, and started again')
    st = reading('Left over')
    folder = st['folder']
    lr.stop(); time.sleep(1.0)
    check('no helper left after the app stopped (%s)' % helper_pids(), not helper_pids())
    check('...its job folder is still there', os.path.isdir(folder + '/media/.jobs') and os.listdir(folder + '/media/.jobs'))
    start_copy()
    lr.studio('switchSong', name=os.path.basename(folder), wait=1.5)
    st = wait_for(lambda st: st['folder'] == folder, 10, what='the song')
    time.sleep(1.0); st = state()
    check('started again: what was left is cleaned up, nothing laid, nothing started (%s, %s, %s)' % (media_files(st), job_folders(st), helper_pids()),
          job_folders(st) == [] and media_files(st) == [] and not st['imports'] and not st['jobs']['jobs'] and not helper_pids())

def part_leftovers():
    say('== 8. leftovers beside a file a clip plays')
    st = state(); R = int(st['sampleRate'])
    folder = lr.DATA + '/Projects/Leftovers'; media_dir = folder + '/media'
    for base in ('Kept', 'Gone'):
        os.makedirs(media_dir + '/.jobs/' + base, exist_ok=True)
        json.dump({'name': base, 'sourceName': base + '.mp3', 'import': True, 'importLaid': False}, open(media_dir + '/.jobs/%s/app.json' % base, 'w'))
        song_wav(media_dir + '/%s.wav' % base, 1.0, R)
    open(folder + '/project.xml', 'w', encoding='utf-8').write(
        '<?xml version="1.0" encoding="UTF-8"?>\n<PROJECT name="Leftovers" sampleRate="%d" bpm="120" beatsPerBar="4" nextId="100">'
        '<TRACK id="1" name="Plays it" kind="audio" member="" source="wet" gainDb="0" pan="0">'
        '<CLIP id="2" name="Kept" start="0" length="%d" file="Kept.wav" offset="0" gainDb="0" fadeIn="0" fadeOut="0"/></TRACK></PROJECT>' % (R, R))
    lr.studio('switchSong', name='Leftovers', wait=1.5)
    st = wait_for(lambda st: st['folder'] == folder, 10, what='the song'); time.sleep(0.5); st = state()
    check('a whole Original a clip plays stays, though no IMPORT names it; one nothing plays goes (%s)' % media_files(st), media_files(st) == ['Kept.wav'])
    check('...and both job folders go (%s)' % job_folders(st), job_folders(st) == [])

lr.made_up_band()
start_copy()
try:
    part_import()
    part_states()
    part_leftovers()
finally:
    lr.stop()
    if helper_pids(): say('helpers left: %s' % helper_pids())

say('%d checks, %d failed' % (count[0], len(failures)))
if failures: say('FAILED:\n  ' + '\n  '.join(failures))
sys.exit(1 if failures else 0)
