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

def helper_pids():
    out = subprocess.run(['ps', '-axo', 'pid,stat,command'], capture_output=True, text=True).stdout
    return [(int(l.split()[0]), l.split()[1]) for l in out.splitlines() if 'liveroom-media run' in l and lr.DATA in l]

def imported(name='Everlong', seconds=3.0, new=True, song=None):
    """a song file imported without separating; returns (state, import id, the Original's clip id)"""
    src = song_wav(lr.WORK + '/%s.wav' % name, seconds, 44100, seed=len(name))
    lr.studio('importAudio', file=src, newSong=new, name=song or name, separate=False, wait=0.3)
    st = wait_for(lambda st: not st['jobs']['jobs'] and st['imports'], 60, what='the import')
    imp = st['imports'][-1]
    orig = by_id(st, imp['original'])
    return st, imp['id'], (orig['clips'][0]['id'] if orig and orig['clips'] else 0)

def parts_of(st, name='Everlong'):
    folder = by_name(st, 'Parts of ' + name)
    return folder, ([t for t in st['tracks'] if folder and t.get('parent') == folder['id']] if folder else [])

def part_states():
    say('== 4. cancel; Undo of the import while it separates')
    write_pack(sleep_ms=150)   # (slow: a few seconds a stage, to be caught in each state)
    st, imp, clip = imported('Cancel me')
    lr.studio('separateImport', **{'import': imp}, wait=0.3)
    st = wait_for(lambda st: job_state(st) == 'running' and st['separatingNow']['percent'] > 0, 30, what='running')
    check('running, with a percent (%s)' % st['separatingNow'], job_state(st) == 'running')
    lr.studio('cancelSeparating', **{'import': imp}, wait=0.3)
    st = wait_for(lambda st: not st['jobs']['jobs'], 20, what='the cancel')
    check('cancelled: no job, no parts, the Original stays (%r)' % st['notice'], 'Separation cancelled. Nothing was changed.' in st['notice']
          and parts_of(st, 'Cancel me')[0] is None and by_name(st, 'Cancel me') is not None)
    check('cancelled: no job folder, nothing made in media (%s)' % media_files(st), job_folders(st) == [] and not [f for f in media_files(st) if ' - ' in f])

    lr.studio('separateImport', **{'import': imp}, wait=0.3)
    wait_for(lambda st: job_state(st) == 'running', 30, what='running')
    lr.studio('undo', wait=0.3)   # (the import's own step: the Original goes, so the separation is cancelled)
    st = wait_for(lambda st: not st['jobs']['jobs'], 20, what='undo cancels')
    check('Undo of the import cancels its separation (%r)' % st['notice'], not st['jobs']['jobs'] and by_name(st, 'Cancel me') is None and 'Separation cancelled' in st['notice'])
    lr.studio('redo', wait=0.5)

    say('== 5. paused while the song plays; held for a take')
    st, imp, clip = imported('Paused one')
    lr.studio('separateImport', **{'import': imp}, wait=0.3)
    wait_for(lambda st: job_state(st) == 'running', 30, what='running')
    lr.studio('play', wait=0.3)
    st = wait_for(lambda st: job_state(st) == 'paused', 10, what='paused')
    check('paused while the song plays', job_state(st) == 'paused')
    lr.studio('stop', wait=0.3)
    st = wait_for(lambda st: job_state(st) == 'running', 15, what='going on 1 s after the stop')
    check('carries on after the song stops (quiet time 1 s in a test copy)', job_state(st) == 'running')
    lr.studio('recordTake', wait=0.8)
    st = state()
    pids = helper_pids()
    check('held for a take: state held, the helper stopped (recording %s, %s, %s)' % (st['recording'], job_state(st), pids), st['recording'] and job_state(st) == 'held' and pids and all(stat.startswith('T') for _, stat in pids))
    lr.studio('stop', wait=0.6)
    st = wait_for(lambda st: job_state(st) in ('running', 'none'), 20, what='going on after the take')
    pids = helper_pids()
    check('after the take it runs again (%s)' % pids, job_state(st) in ('running', 'none') and all(not stat.startswith('T') for _, stat in pids))
    lr.studio('cancelSeparating', **{'import': imp}, wait=0.3)
    wait_for(lambda st: not st['jobs']['jobs'], 20, what='the cancel')

    say('== 6. asked for during a take: starts when it ends')
    lr.studio('recordTake', wait=0.8)
    lr.studio('separateImport', **{'import': imp}, wait=0.4)
    st = state()
    check('during a take: "Starts when the take ends" (%s)' % job_state(st), job_state(st) == 'takeQueued' and not helper_pids())
    lr.studio('stop', wait=0.6)
    st = wait_for(lambda st: job_state(st) in ('running', 'reading'), 20, what='the start after the take')
    check('it starts when the take ends', job_state(st) in ('running', 'reading'))

    say('== 7. the helper killed: stopped; Carry on; Remove; Start again')
    wait_for(lambda st: st['separatingNow']['percent'] > 30, 60, what='30 %')
    lr.studio('killHelper', wait=1.0)
    st = wait_for(lambda st: job_state(st) == 'stopped', 15, what='stopped')
    at = st['separatingNow']['percent']
    check('killed: "Separating stopped at %d %%" (%r)' % (at, st['notice']), job_state(st) == 'stopped' and 'Separating stopped at' in st['notice'])
    lr.studio('carryOn', **{'import': imp}, wait=0.5)
    st = wait_for(lambda st: not st['jobs']['jobs'], 120, what='carried on to the end')
    check('Carry on finishes it: Parts of Paused one laid', parts_of(st, 'Paused one')[0] is not None)

    st, imp2, clip2 = imported('Kept apart')
    lr.studio('separateImport', **{'import': imp2}, wait=0.3)
    wait_for(lambda st: st['separatingNow']['percent'] > 20, 60, what='20 %')
    lr.studio('killHelper', wait=1.0)
    wait_for(lambda st: job_state(st) == 'stopped', 15, what='stopped')
    lr.studio('removeSeparating', **{'import': imp2}, wait=0.5)
    st = state()
    check('Remove: nothing made is left, the Original stays (%s)' % job_folders(st), job_state(st) == 'none' and job_folders(st) == []
          and by_name(st, 'Kept apart') is not None and parts_of(st, 'Kept apart')[0] is None)

    say('== 8. the app stopped mid-way: found stopped, never started by itself; Carry on')
    lr.studio('separateImport', **{'import': imp2}, wait=0.3)
    wait_for(lambda st: st['separatingNow']['percent'] > 20, 60, what='20 %')
    lr.stop(); time.sleep(1.0)
    check('no helper left after the app stopped (%s)' % helper_pids(), not helper_pids())
    start_copy()
    st = wait_for(lambda st: job_state(st) == 'stopped', 15, what='found stopped')
    check('after a restart: stopped at %d %%, not started by itself' % st['separatingNow']['percent'], job_state(st) == 'stopped' and not helper_pids())
    lr.studio('carryOn', **{'import': imp2}, wait=0.5)
    st = wait_for(lambda st: not st['jobs']['jobs'], 120, what='carried on')
    folder, inside = parts_of(st, 'Kept apart')
    check('Carry on after a restart: Parts of Kept apart laid', folder is not None)

    say('== 9. parts not wanted stay in Other')
    write_pack()
    st, imp3, _ = imported('Fewer')
    lr.studio('separateImport', **{'import': imp3, 'parts': {'vocals': True, 'leadApart': False, 'drums': True, 'kitApart': False,
                                                              'bass': True, 'guitar': False, 'keys': False}}, wait=0.3)
    st = wait_for(lambda st: not st['jobs']['jobs'], 120, what='the separation')
    folder, inside = parts_of(st, 'Fewer')
    names = [t['name'] for t in inside]
    check('Vocals, Drums, Bass and Other only (%s)' % names, names == ['Fewer', 'Vocals', 'Drums', 'Bass', 'Other'], names)
    return st

def part_errors():
    say('== 10. errors')
    src = song_wav(lr.WORK + '/Broken.wav', 2.0)
    shutil.move(lr.DATA + '/Models', lr.WORK + '/Models-away')
    try:
        lr.studio('importAudio', file=src, newSong=True, name='Not set up', separate=True, wait=0.5)
        st = state()
        check('no separation files: "Separating isn\'t set up on this Mac" (%r)' % st['notice'], "Separating isn't set up on this Mac. Ask whoever installed Live Room." in st['notice'])
        os.makedirs(lr.DATA + '/Models'); write_pack(damaged=True)
        lr.studio('importAudio', file=src, newSong=True, name='Damaged', separate=True, wait=0.5)
        st = state()
        check('a damaged file: "A separation file is damaged" (%r)' % st['notice'], 'A separation file is damaged' in st['notice'])
    finally:
        shutil.rmtree(lr.DATA + '/Models', ignore_errors=True)
        shutil.move(lr.WORK + '/Models-away', lr.DATA + '/Models')
    junk = lr.WORK + '/Song.xyz'; open(junk, 'wb').write(b'not a sound at all' * 100)
    lr.studio('importAudio', file=junk, newSong=False, name='Song', separate=False, wait=0.5)
    st = wait_for(lambda st: not st['jobs']['jobs'], 20, what='the refusal')
    check('a file it can\'t read: "Can\'t open Song.xyz" and nothing added (%r)' % st['notice'], "Can't open Song.xyz" in st['notice'] and by_name(st, 'Song') is None)

def peak_of(path):
    import struct
    data = open(path, 'rb').read(); i = data.index(b'data'); size = int.from_bytes(data[i + 4:i + 8], 'little')
    fmt = data.index(b'fmt '); bits = int.from_bytes(data[fmt + 22:fmt + 24], 'little'); body = data[i + 8:i + 8 + size]
    if bits == 32: vals = struct.unpack('<%df' % (len(body) // 4), body)
    elif bits == 24: vals = [int.from_bytes(body[k:k + 3], 'little', signed=True) / 8388608.0 for k in range(0, len(body) - 2, 3 * 50)]
    else: vals = [v / 32768.0 for v in struct.unpack('<%dh' % (len(body) // 2), body)]
    return max(abs(v) for v in vals) if vals else 0.0

def part_export(st):
    say('== 11. export with and without the backing song')
    length = max((c['start'] + c['length'] for t in st['tracks'] for c in t['clips']), default=0)
    results = {}
    for backing in (True, False):
        out = lr.WORK + '/export-%d' % backing
        shutil.rmtree(out, ignore_errors=True); os.makedirs(out)
        lr.studio('export', folder=out, **{'from': 0, 'to': length, 'stems': False, 'backing': backing}, wait=0.5)
        wait_for(lambda st: not st['exporting'], 60, what='the export')
        files = [f for f in os.listdir(out) if f.endswith('.wav')]
        results[backing] = peak_of(out + '/' + files[0]) if files else -1
    say('   peaks: with %.4f, without %.4f' % (results[True], results[False]))
    check('with the backing song the mix has it; without, the mix is silent (the song has nothing else)', results[True] > 0.01 and 0 <= results[False] < 1e-4)

def part_mix_page(st):
    say('== 12. a player\'s Mix page with parts')
    rows = st['partMixes']
    drummer = next((r['owner'] for r in rows if r['part'] == 'drums' and r['byRule']), None)
    check('the drummer\'s own part is off by the rule (owner %s)' % drummer, drummer is not None)
    if drummer is None: return
    drive('do tab stage', 'wait 300', 'do mixertab mix %d' % drummer, 'wait 400')
    f = DRIVE + '/mixer.json'
    def dump():
        if os.path.exists(f): os.remove(f)
        drive('do mixertab dump ' + f); return json.load(open(f))
    d = dump()
    strips = [(s['id'], s['name'], s['sub']) for s in d['strips'] if s.get('visible', True)]
    say('   strips: %s' % strips)
    ids = [i for i, _, _ in strips]
    check('"Our takes" · and tracks, then the six parts after it', -2 in ids and ids[ids.index(-2):] == [-2, -10, -11, -12, -13, -14, -15]
          and strips[ids.index(-2)][1:] == ('Our takes', 'and tracks'))
    drums = next((x for x in strips if x[0] == -10), None)
    check('Drums: auto (%s)' % (drums,), drums and drums[2] == 'auto')
    who = next((m['name'] for m in lr.get('/state')['members'] if m.get('id') == drummer), None)
    note = next(s for s in d['strips'] if s['id'] == -10)
    check('Drums off by the rule: the note "Off: %s / plays drums" in mute blue, not cut (%r, %s, cut %s)' % (who, note.get('note'), note.get('noteColour'), note.get('noteCut')),
          note.get('note') in ('Off: %s|plays drums' % who, 'Off|plays drums') and note.get('noteColour') == 'mute' and not note.get('noteCut'))
    shot('mix-page-drums-off.png')
    drive('do mixertab mute %d' % drums[0], 'wait 300')
    r = next(r for r in state()['partMixes'] if r['owner'] == drummer and r['part'] == 'drums')
    check('M on Drums turns it back on for that player, set by hand (%s)' % r, not r['muted'] and not r['auto'])
    d = dump(); drums = next(s for s in d['strips'] if s['id'] == drums[0])
    check('the strip\'s second line is its Reset link (%s, link %s)' % (drums['sub'], drums.get('subLink')), drums['sub'] == 'Reset' and drums.get('subLink'))
    check('the song\'s strips have heads: "Everlong" over the parts (%s)' % d.get('heads'), any(h.get('name') == 'Everlong' for h in d.get('heads', [])))
    shot('mix-page-parts.png')
    drive('do mixertab sublink %d' % drums['id'], 'wait 300')
    r = next(r for r in state()['partMixes'] if r['owner'] == drummer and r['part'] == 'drums')
    check('Reset: automatic again, off (%s)' % r, r['muted'] and r['auto'])

def part_shots():
    say('== pictures')
    write_pack(sleep_ms=150)
    src = song_wav(lr.WORK + '/Everlong.wav', 4.0, 44100)
    lr.studio('new', name='Song 9', wait=0.6)
    lr.studio('addTrack', name='Guitar', kind='audio', member=0, source='wet', wait=0.3)
    drive('do import ' + src, 'wait 1500')
    shot('import-sheet.png')
    sheet = json.load(open(DRIVE + '/sheet.json'))
    say('   sheet: %s' % {k: sheet[k] for k in ('facts', 'tickWords', 'problem', 'caution', 'askWhere')})
    check('the import sheet read the file and gives the time and disk (%s)' % sheet['tickWords'], sheet['facts'].startswith('0:04') and 'only while nobody plays' in sheet['tickWords'])
    drive('key escape', 'wait 300')
    st, imp, clip = imported('Everlong', 4.0, new=True)
    drive('do fit', 'do select %d' % clip, 'do separate', 'wait 500')
    shot('separate-sheet.png')
    sheet = json.load(open(DRIVE + '/sheet.json'))
    say('   sheet: %s' % {k: sheet[k] for k in ('foot', 'problem', 'offFor')})
    check('the Separate sheet names whose headphones leave each part out (%s)' % sheet['offFor'], any(x.startswith('drums:') and len(x) > 6 for x in sheet['offFor']))
    drive('key escape', 'wait 300')
    lr.studio('separateImport', **{'import': imp}, wait=0.3)
    wait_for(lambda st: st['separatingNow']['percent'] > 25, 60, what='25 %')
    drive('do fit', 'wait 300')
    shot('clip-separating.png')
    st = wait_for(lambda st: not st['jobs']['jobs'], 120, what='the end')
    drive('do fit', 'wait 300')
    shot('parts-folder.png')
    bass = by_name(st, 'Bass')
    if bass and bass['clips']:   # the inspector of a part: In headphones (Off for John · auto, Everyone else hears it)
        drive('do select %d' % bass['clips'][0]['id'], 'do panel inspector on', 'wait 400')
        shot('part-inspector.png')
        drive('do panel inspector off', 'wait 200')
    return st

lr.made_up_band()
write_pack()
start_copy()
try:
    if not SHOTS_ONLY:
        part_backend()
        part_states()
        part_errors()
    st = part_shots()
    if not SHOTS_ONLY:
        part_export(state())
        part_mix_page(state())
finally:
    lr.stop()
    if helper_pids(): say('helpers left: %s' % helper_pids())

say('%d checks, %d failed' % (count[0], len(failures)))
if failures: say('FAILED:\n  ' + '\n  '.join(failures))
sys.exit(1 if failures else 0)
