# Import Logic project... (owner, 2026-12-26: "I have a .zip folder that was created with logic. I want to be able to import
# it to Live Room"; docs/logic-import.md). Made-up projects only, written by Tests/logic_project.py: never anyone's own.
#
#   A. The helper by itself (no copy of Live Room, no sound): names and order, places, trims, a comp whose other take is not
#      heard and whose end is cut by its folder, an odd-sized data chunk without its pad byte, a missing recording, a notes
#      region, tempo changes, other sample rates, the same project as a folder, binary plists, several alternatives, damaged and
#      cut-off project files (every length of a small one, and random bytes changed), what is no Logic project, names that lead out
#      of the folder, two recordings of one name, a password, cancel.
#   B. Through the app: the new song, its tracks and clips, the open song unchanged, saved and opened again, an undo afterwards,
#      what it says, export with a file for each track, refusals that leave nothing, cancel, a take that holds it, a drop.
#
#   python3 Tests/import_logic.py            both
#   python3 Tests/import_logic.py helper     A only (does not wait for the test copy's turn); app: B only
#   LOGIC_SHOTS=<folder>                     keeps B's two pictures (the sheet, the song); LOGIC_FUZZ=<n>: more damaged files
import json, os, random, shutil, signal, struct, subprocess, sys, time, unicodedata, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, media
import logic_project as lp
from logic_project import BAR1, ORIGIN, PPQ, Project, members, wav, zipped, on_disk

W = lr.WORK + '/logic'
def check(what, ok, detail=''):
    media.check(bool(ok), what + ('' if ok or detail == '' else '  | %s' % (str(detail)[:700],))); sys.stdout.flush(); return ok
def say(t): print(t); sys.stdout.flush()

BAR = 4 * PPQ
META = {'SampleRate': 48000, 'BeatsPerMinute': 120.0, 'SongSignatureNumerator': 4, 'SongSignatureDenominator': 4, 'NumberOfTracks': 5}

def demo():
    """at 120 a bar is 2 s = 96000 samples; one tick is 25 samples"""
    p = Project(['Kick', 'Gtr L\u00e9ad', 'Vocals', 'Keys', 'Empty'])
    kick, guitar, one, two, gone, other = (p.file(n) for n in ('Kick#01.wav', 'Gtr L\u00e9ad#02.wav', 'Vox take 1.wav', 'Vox take 2.wav', 'Gone.wav', 'Room 44.wav'))
    p.region(2, BAR1 + BAR + 0.04, guitar, 0, 20001, 'Gtr whole')            # (a part of a tick: one sample)
    p.region(1, ORIGIN + 2 * PPQ, kick, 0, 48000, 'Kick intro')              # two beats before bar 1
    p.region(1, BAR1 + 3 * BAR, kick, 1000, 5000, 'Kick trimmed')
    p.region(2, BAR1 + 2 * BAR, gone, 0, 48000, 'Gone solo')
    # a comp from bar 2, one bar long: take 1 is heard for its first half, take 2 from there; the end of take 2 is past the folder's
    p.folder(3, BAR1 + BAR, BAR, 'Vocals: Comp A',
             [(True, [(0, one, 2000, 48000, 'Vox 1a'), (2 * PPQ, two, 7000, 90000, 'Vox 2b')]),
              (False, [(0, two, 0, 96000, 'Vox 2 whole')])])
    p.notes(4, BAR1)
    p.region(1, BAR1 + 5 * BAR, other, 4410, 22050, 'Room from 44.1')
    wavs = {'Kick#01.wav': wav(60000, channels=2), 'Gtr L\u00e9ad#02.wav': wav(20001, first=100001, pad=False, extra=b'junk\x04\0\0\0abcd'),
            'Vox take 1.wav': wav(60000, first=200001), 'Vox take 2.wav': wav(100000, first=300001), 'Room 44.wav': wav(44100, rate=44100, first=1),
            'Never used.wav': wav(5000)}
    meta = dict(META, AudioFiles=['Audio Files/' + n for n in ('Kick#01.wav', 'Gtr L\u00e9ad#02.wav', 'Vox take 1.wav', 'Vox take 2.wav', 'Gone.wav', 'Room 44.wav')])
    return p, wavs, meta

def demo_zip(path, extra=None, **more):
    p, wavs, meta = demo()
    files = members('Demo', p.data(), wavs, meta, **more)
    files = {unicodedata.normalize('NFD', n): c for n, c in files.items()}   # (as a Mac's zip writes them)
    files.update({'__MACOSX/Demo.logicx/Alternatives/000/._ProjectData': b'x', '__MACOSX/Demo.logicx/Alternatives/001/ProjectData': b'x',
                  'Demo.logicx/Alternatives/000/Project File Backups/01/ProjectData': b'old', 'Demo.logicx/Alternatives/000/Undo Data.nosync/3': b'u',
                  'Demo.logicx/Alternatives/000/Undo Data.nosync/Alternatives/7/ProjectData': b'u'})
    files.update(extra or {})
    return zipped(path, files)

def samples(path, start, count):
    """`count` samples of a 32-bit float WAV's first channel, as the 24-bit numbers they were; and its channels and rate"""
    d = open(path, 'rb').read(); f = d.index(b'fmt '); ch, rate = struct.unpack_from('<HI', d, f + 10); bits = struct.unpack_from('<H', d, f + 22)[0]
    at = d.index(b'data', f) + 8; assert bits == 32, bits
    total = (len(d) - at) // (4 * ch)
    got = [round(struct.unpack_from('<f', d, at + 4 * ch * n)[0] * 8388608) for n in range(start, min(start + count, total))]
    return got, ch, rate, total

runs = [0]
def helper(source, rate=48000, name='Fallback', on_line=None, program=None):
    """the helper's last line, and its media folder"""
    runs[0] += 1
    folder = W + '/job-%d' % runs[0]; shutil.rmtree(folder, ignore_errors=True); os.makedirs(folder + '/media')
    json.dump({'job': 1, 'what': 'logic', 'name': name, 'media': folder + '/media', 'rate': rate, 'source': source, 'headroomMB': 10, 'priority': 'normal'},
              open(folder + '/job.json', 'w'))
    p = subprocess.Popen([program or media.HELPER, 'run', folder, '--fresh'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    last = {}
    for raw in p.stdout:
        last = json.loads(raw)
        if on_line: on_line(last, p)
    err = p.stderr.read().decode('utf-8', 'replace'); p.wait()
    last['status'], last['stderr'] = p.returncode, err
    return last, folder + '/media'

def clips(song): return [(t['name'], [(c['name'], c['start'], c['offset'], c['length']) for c in t['clips']]) for t in song['tracks']]
def problems(song): return sorted((p['what'], p['name'], p['track'], p['file']) for p in song['problems'])

B = 96000   # (a bar; the song starts one before bar 1: Kick intro is at two beats of it)
EXPECTED = [('Kick', [('Kick intro', B // 2, 0, 48000), ('Kick trimmed', 4 * B, 1000, 5000), ('Room from 44.1', 6 * B, 4800, 24000)]),
            ('Gtr L\u00e9ad', [('Gtr whole', 2 * B + 1, 0, 20001)]),
            ('Vocals', [('Vox 1a', 2 * B, 2000, 48000), ('Vox 2b', 2 * B + 48000, 7000, 48000)])]
MISSING = [('missing', 'Gone solo', 'Gtr L\u00e9ad', 'Gone.wav')]

def part_helper():
    say('== A1. the whole of it')
    r, where = helper(demo_zip(W + '/Demo zipped.zip'))
    song = r.get('song', {'tracks': [], 'problems': []})
    check('it is read (%s)' % {k: v for k, v in r.items() if k not in ('song', 'stderr')}, r.get('result') == 'ok', r)
    check('named after the project, not the zip; 120 BPM, 4 beats a bar', (song.get('name'), song.get('bpm'), song.get('beatsPerBar')) == ('Demo', 120.0, 4), song)
    check('tracks in Logic\'s order with its names (none for the empty one), every clip\'s start, offset and length to the sample', clips(song) == EXPECTED, clips(song))
    check('the missing recording is named, with its region and track; nothing else is wrong', problems(song) == MISSING, song['problems'])
    check('the notes track is named', song.get('notes') == ['Keys'], song.get('notes'))
    files = sorted(os.listdir(where))
    check('only the recordings the song uses, and nothing half-done (%s)' % files,
          [unicodedata.normalize('NFC', f) for f in files] == ['Gtr L\u00e9ad 02.wav', 'Kick 01.wav', 'Room 44.wav', 'Vox take 1.wav', 'Vox take 2.wav'], files)
    by = {c['name']: c for t in song['tracks'] for c in t['clips']}
    def heard(name, count=3): c = by[name]; return samples(where + '/' + c['file'], c['offset'], count)
    check('the sound at a trimmed clip\'s start is that sample of its recording (stereo kept)', heard('Kick trimmed')[0] == [1001, 1002, 1003] and heard('Kick trimmed')[1] == 2, heard('Kick trimmed'))
    got = heard('Gtr whole', 20001)
    check('an odd-sized data chunk without its pad byte: every sample, no more', got[0][:2] == [100001, 100002] and got[0][-1] == 120001 and got[3] == 20001, (got[0][:2], got[0][-1], got[1:]))
    check('the comp: take 1, then take 2, each from its own place', heard('Vox 1a')[0][0] == 202001 and heard('Vox 2b')[0][0] == 307001, (heard('Vox 1a')[0], heard('Vox 2b')[0]))
    room = heard('Room from 44.1', 101)
    check('the 44.1 kHz recording is at 48 kHz, in step (%s for %.1f)' % (room[0][100], 1 + 4900 * 44100 / 48000), room[2] == 48000 and room[3] == 48000 and abs(room[0][100] - (1 + 4900 * 44100 / 48000)) < 3, room[1:])

    say('== A2. other ways it can come')
    r, _ = helper(demo_zip(W + '/b.zip', binary=True)); check('binary plists', clips(r.get('song', {'tracks': []})) == EXPECTED, r)
    p, wavs, meta = demo(); files = members('Demo', p.data(), wavs, meta)
    on_disk(W + '/disk', files)
    r, _ = helper(W + '/disk/Demo.logicx'); check('the .logicx itself', clips(r.get('song', {'tracks': []})) == EXPECTED and r['song']['name'] == 'Demo', r)
    r, _ = helper(W + '/disk'); check('a folder with the one .logicx in it', clips(r.get('song', {'tracks': []})) == EXPECTED, r)
    beside = {n.replace('Demo.logicx/Media/', ''): c for n, c in files.items()}
    on_disk(W + '/beside', beside)
    r, _ = helper(W + '/beside/Demo.logicx'); check('Logic\'s "folder" kind of project: Audio Files beside the .logicx', clips(r.get('song', {'tracks': []})) == EXPECTED, r)
    os.symlink('/etc/hosts', W + '/disk/Demo.logicx/Media/Audio Files/Gone.wav')
    r, _ = helper(W + '/disk/Demo.logicx'); check('a link in the project is not followed', problems(r['song']) == MISSING, r['song']['problems'])
    r, where = helper(demo_zip(W + '/c.zip'), rate=44100); song = r['song']
    c = {c['name']: c for t in song['tracks'] for c in t['clips']}
    check('into a song at 44.1 kHz: places and lengths at that rate', (c['Kick trimmed']['start'], c['Kick trimmed']['offset'], c['Kick trimmed']['length']) == (4 * 88200, 919, 4594)
          and (c['Room from 44.1']['offset'], c['Room from 44.1']['length']) == (4410, 22050) and samples(where + '/' + c['Room from 44.1']['file'], 4410, 1)[0] == [4411], c)

    say('== A3. bars and tempo')
    def simple(name, regions, tempos=((ORIGIN, 120.0),), meta=META, **more):
        p = Project(['One'], tempos); f = p.file('a.wav')
        for i, t in enumerate(regions): p.region(1, t, f, 0, 4800, 'R%d' % i)
        return helper(zipped(W + '/%s.zip' % name, members(name, p.data(), {'a.wav': wav(4800)}, meta, **more)))[0].get('song')
    def starts(s): return [c['start'] for c in s['tracks'][0]['clips']]
    check('nothing before bar 1: the song starts at bar 1', starts(simple('late', [BAR1, BAR1 + BAR])) == [0, B])
    s = simple('tempo', [BAR1 + BAR, BAR1 + 2 * BAR, BAR1 + 3 * BAR], [(ORIGIN, 120.0), (BAR1 + BAR, 60.0), (BAR1 + 2.5 * BAR, 240.0)])
    check('through tempo changes: 2 s, then 4 s, then 2 + 0.5 s; the first tempo is the song\'s and it says there are more',
          starts(s) == [B, 3 * B, 3 * B + 96000 + 24000] and s['bpm'] == 120 and s['tempoChanges'] is True, (s and starts(s), s))
    s = simple('three', [BAR1 - 960], meta=dict(META, SongSignatureNumerator=3))
    check('3/4: the song starts one of its own bars before bar 1', starts(s) == [2 * 24000] and s['beatsPerBar'] == 3, s)
    s = simple('odd', [BAR1], meta=dict(META, SongSignatureNumerator=7, SongSignatureDenominator=8)); check('7/8 is said to be odd', s['meterOdd'] == '7/8' and s['beatsPerBar'] == 4, s)
    s = simple('notempo', [BAR1 + BAR], [], dict(META, BeatsPerMinute=60.0)); check('no tempo in the project file: MetaData\'s', starts(s) == [2 * B] and s['bpm'] == 60, s)
    s = simple('unused', [BAR1], meta=dict(META, AudioFiles=['a.wav', 'Audio Files/Elsewhere.wav']))
    check('a recording the project lists that no region plays is named', problems(s) == [('unused', '', '', 'Elsewhere.wav')], s['problems'])
    files = members('Two', Project(['x']).data(), {'a.wav': wav(4800)}, META, variants={'0': 'First', '1': 'Second mix'})
    p = Project(['New']); p.region(1, BAR1, p.file('a.wav'), 0, 4800, 'R')
    files.update({k: v for k, v in members('Two', p.data(), {}, META, number='001').items() if '/001/' in k})
    with zipfile.ZipFile(W + '/two.zip', 'w') as z:
        for n, content in files.items(): z.writestr(zipfile.ZipInfo(n, (2026, 5, 2 if '/001/' in n else 1, 12, 0, 0)), content)
    s = helper(W + '/two.zip')[0].get('song'); check('two alternatives: the one saved last, and which it is', s and (s['alternatives'], s['alternative'], s['tracks'][0]['name']) == (2, 'Second mix', 'New'), s)

    say('== A4. names that lead elsewhere')
    p = Project(['../../Track', '']); a, b, c, d = p.file('../../../escape.wav'), p.file('/etc/evil.wav'), p.file('Same.wav'), p.file('Take/Same.wav')
    for i, f in enumerate((a, b, c, d)): p.region(1 + i % 2, BAR1 + i * BAR, f, 0, 4800, '../r%d' % i)
    files = members('../../Out', p.data(), {}, META); root = '../../Out.logicx/'
    files.update({root + 'Media/Audio Files/../../../../escape.wav': wav(4800), '../../../../../../tmp/evil.wav': wav(4800),
                  root + 'Media/Audio Files/Same.wav': wav(4800, first=5001)})
    before = sorted(os.listdir(W)); r, where = helper(zipped(W + '/out.zip', files)); s = r.get('song')
    check('../ in names: read, every file inside the folder under a plain name (%s)' % sorted(os.listdir(where)), s and sorted(os.listdir(where)) == ['Same 2.wav', 'Same.wav', 'escape.wav', 'evil.wav'], r)
    check('...nothing written anywhere else', sorted(f for f in os.listdir(W) if f not in before) == ['job-%d' % runs[0], 'out.zip'], os.listdir(W))
    check('...the song\'s name and the clips\' files lead nowhere', s and '/' not in s['name'] and all('/' not in c['file'] for t in s['tracks'] for c in t['clips']), s)

    say('== A5. refused, and nothing left')
    def refused(what, source, code):
        r, where = helper(source); check('%s: %s' % (what, code), r.get('error') == code and r['status'] == 1 and os.listdir(where) == [], (r, os.listdir(where)))
    p, wavs, meta = demo(); whole = p.data()
    refused('a ProjectData cut short', zipped(W + '/cut.zip', members('Cut', whole[:len(whole) * 2 // 3], wavs, meta)), 'projectUnreadable')
    refused('one with other first bytes', zipped(W + '/magic.zip', members('Magic', b'xxxx' + whole[4:], wavs, meta)), 'projectUnreadable')
    huge = bytearray(whole); struct.pack_into('<Q', huge, 24 + 28, 0xffffffffffffffff)
    refused('one with a chunk of 2^64 bytes', zipped(W + '/huge.zip', members('Huge', bytes(huge), wavs, meta)), 'projectUnreadable')
    refused('a zip of photographs', zipped(W + '/photos.zip', {'photos/one.jpg': b'jpg' * 100}), 'notLogic')
    refused('an empty zip', zipped(W + '/empty.zip', {}), 'notLogic')
    open(W + '/not.zip', 'wb').write(b'this is no zip' * 500); refused('a file that is no zip', W + '/not.zip', 'badZip')
    d = open(W + '/Demo zipped.zip', 'rb').read(); open(W + '/half.zip', 'wb').write(d[:len(d) // 2]); refused('half a zip', W + '/half.zip', 'badZip')
    refused('two projects', zipped(W + '/both.zip', {**members('A', whole, {}, meta), **members('B', whole, {}, meta)}), 'manyProjects')
    refused('none of its recordings in it', zipped(W + '/none.zip', members('None', whole, {}, meta)), 'noRecordings')
    p = Project(['Synth']); p.notes(1, BAR1); refused('only notes', zipped(W + '/notes.zip', members('Notes', p.data(), {}, META)), 'nothingToImport')
    os.makedirs(W + '/plain folder', exist_ok=True); refused('a folder with no project', W + '/plain folder', 'notLogic')
    # one recording damaged inside the zip: named, and the rest comes in
    files = members('Dmg', whole, wavs, meta); zipped(W + '/dmg.zip', files, stored=True); d = bytearray(open(W + '/dmg.zip', 'rb').read())
    at = d.index(b'Audio Files/Kick#01.wavRIFF') + 5000; d[at] ^= 0xff; open(W + '/dmg.zip', 'wb').write(d)
    s = helper(W + '/dmg.zip')[0].get('song'); check('a damaged recording: named for both its regions, the rest is there', s and [x for x in problems(s) if x[0] == 'damaged'] ==
          [('damaged', 'Kick intro', 'Kick', 'Kick#01.wav'), ('damaged', 'Kick trimmed', 'Kick', 'Kick#01.wav')] and [t['name'] for t in s['tracks']] == ['Kick', 'Gtr L\u00e9ad', 'Vocals'], s and s['problems'])
    # a password (the flag is what is read)
    d = bytearray(open(W + '/Demo zipped.zip', 'rb').read()); at = -1
    while (at := d.find(b'PK\x01\x02', at + 1)) >= 0: d[at + 8] |= 1
    open(W + '/locked.zip', 'wb').write(d); refused('a password', W + '/locked.zip', 'locked')
    big = wav(48000 * 40); p = Project(['Long']); [p.region(1, BAR1 + i * BAR, p.file('L%d.wav' % i), 0, 48000, 'L%d' % i) for i in range(6)]
    zipped(W + '/long.zip', members('Long', p.data(), {'L%d.wav' % i: big for i in range(6)}, META))
    def cancel(line, proc):
        if 'overall' in line and not getattr(proc, 'told', False): proc.told = True; proc.stdin.write(b'cancel\n'); proc.stdin.flush()
    r, where = helper(W + '/long.zip', on_line=cancel); check('cancelled while it reads: "cancelled", no half-written file', r.get('error') == 'cancelled' and not [f for f in os.listdir(where) if f.endswith('.tmp') or 'unpacked' in f], (r, os.listdir(where)))

    say('== A6. damaged project files of every kind: an answer each time, never a crash')
    p = Project(['One', 'Two']); f = p.file('a.wav'); p.region(1, BAR1, f, 0, 4800, 'R'); p.folder(2, BAR1, BAR, 'F', [(True, [(0, f, 0, 4800, 'T')])]); small = p.data()
    rng = random.Random(7); odd = []; n = int(os.environ.get('LOGIC_FUZZ', '150'))
    on_disk(W + '/fuzz', members('F', small, {'a.wav': wav(4800)}, META)); target = W + '/fuzz/F.logicx/Alternatives/000/ProjectData'
    for i in range(n):
        d = bytearray(small)
        if i % 3 == 0: d = d[:rng.randrange(len(d))]
        else:
            for _ in range(rng.randint(1, 12)):
                at = rng.randrange(24, len(d)); d[at] = rng.choice((0, 1, 0x7f, 0x80, 0xff, rng.randrange(256)))
        open(target, 'wb').write(d); r, where = helper(W + '/fuzz/F.logicx')
        if r['status'] not in (0, 1) or r['stderr'] or r.get('error') == 'internal' or not ('song' in r or 'error' in r): odd.append((i, r))
        shutil.rmtree(os.path.dirname(where))
    check('%d damaged project files: each read or refused' % n, not odd, odd[:2])
    odd = []; whole = open(zipped(W + '/f.zip', members('F', small, {'a.wav': wav(4800)}, META)), 'rb').read()
    for i in range(n // 3):
        d = bytearray(whole)
        for _ in range(rng.randint(1, 8)):   # (mostly in its directory, at the end)
            at = rng.randrange(len(d) - 700, len(d)) if rng.random() < 0.8 else rng.randrange(len(d)); d[at] = rng.choice((0, 1, 0xff, rng.randrange(256)))
        open(W + '/f.zip', 'wb').write(d); r, where = helper(W + '/f.zip')
        if r['status'] not in (0, 1) or r['stderr'] or r.get('error') == 'internal' or not ('song' in r or 'error' in r): odd.append((i, r))
        shutil.rmtree(os.path.dirname(where))
    check('%d damaged zips: each read or refused' % (n // 3), not odd, odd[:2])

#---------------------------------------------------------------------------------------------------------------------
STATES = ['none', 'reading', 'queued', 'takeQueued', 'held']   # (MediaJobs.h, Importing::State)
DRIVE = lr.WORK + '/drive-logic'
def state():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05); now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def wait_for(test, seconds=60, what=''):
    end = time.time() + seconds
    while time.time() < end:
        st = state()
        if test(st): return st
        time.sleep(0.1)
    say('   (waited %d s for %s)' % (seconds, what)); return state()
def idle(st): return not st['jobs']['jobs']
def songs(): return sorted(os.listdir(lr.DATA + '/Projects')) if os.path.isdir(lr.DATA + '/Projects') else []
def staging(): return os.listdir(lr.DATA + '/Importing') if os.path.isdir(lr.DATA + '/Importing') else []
def laid(st): return [(t['name'], [(c['start'], c['offset'], c['length']) for c in t['clips']]) for t in st['tracks'] if not t['master']]
def drive(*lines, seconds=20):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    end = time.time() + seconds
    while time.time() < end and not os.path.exists(done): time.sleep(0.05)
    return os.path.exists(done)
def sheet():
    try: return json.load(open(DRIVE + '/sheet.json'))
    except (OSError, ValueError): return {}
def reported(title, seconds=10):
    end = time.time() + seconds
    while time.time() < end and title not in sheet().get('title', ''): time.sleep(0.1)
    return sheet()
def forget_sheet():
    """OK pressed, as a hand would"""
    ok = next((b['rect'] for b in sheet().get('buttons', []) if b['text'] == 'OK'), None)
    if ok: x, y = ok[0] + ok[2] // 2, ok[1] + ok[3] // 2; drive('mouse view down %d %d' % (x, y), 'mouse view up %d %d' % (x, y), 'wait 400')
    if os.path.exists(DRIVE + '/sheet.json'): os.remove(DRIVE + '/sheet.json')

def part_app():
    if not os.path.exists(os.path.dirname(lr.APP) + '/liveroom-media'): print('SKIPPED: no liveroom-media in the bundle'); sys.exit(lr.SKIPPED)
    os.makedirs(DRIVE, exist_ok=True); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE; os.environ['LIVEROOM_STUDIO_HELPER_PRIORITY'] = 'normal'
    zip_file = demo_zip(W + '/My zip.zip'); lr.own_band(); lr.start(wait_for_kit=False); time.sleep(2.5)
    try:
        say('== B1. a new song')
        lr.studio('new', name='Open song', wait=1.0); lr.studio('addTrack', name='Mine', kind='audio', member=0, source='wet', wait=0.3)
        drive('do tab studio'); R = int(state()['sampleRate']); k = R / 48000.0
        lr.studio('importLogic', file=zip_file, wait=0.2)
        check('it starts', state()['backingAnswer'] == 1)
        st = wait_for(lambda st: idle(st) and st['project'] == 'Demo', 60, 'the import')
        want = [(n, [(round(s * k), round(o * k), round(l * k)) for _, s, o, l in c]) for n, c in EXPECTED]
        near = [(n, len(c)) for n, c in laid(st)] == [(n, len(c)) for n, c in want] and all(abs(a - b) <= (0 if R == 48000 else 1) for (_, x), (_, y) in zip(laid(st), want) for p, q in zip(x, y) for a, b in zip(p, q))
        check('a new song "Demo", its tracks in order, each clip in place to the sample (the song at %d Hz)' % R, st['project'] == 'Demo' and near, laid(st))
        check('at Logic\'s tempo', st['bpm'] == 120 and st['beatsPerBar'] == 4, (st['bpm'], st['beatsPerBar']))
        check('ordinary tracks of no one: no backing, not muted, not armed, 0 dB', all(not t['backing'] and t['member'] == '' and not t['mute'] and not t['armed'] and t['gainDb'] == 0 for t in st['tracks'] if not t['master']) and st['imports'] == [])
        check('the footer\'s line: %r' % st['notice'], st['notice'].startswith('Demo imported from Logic: 3 tracks with 6 clips.') and 'Not all of it' in st['notice'])
        r = reported('Demo imported'); text = r.get('text', ''); say('   ' + text.replace('\n', '\n   '))
        check('the sheet says what came in, what did not, the notes track and the missing recording', all(w in text for w in
              ('3 tracks with 6 clips came in at 120 BPM', 'volume, pan, plugins, fades and automation did not', 'nor the notes on Keys', '"Gone solo" on Gtr L\u00e9ad', 'Gone.wav')), text)
        drive('shot %s/sheet.png' % DRIVE); forget_sheet(); drive('do fit', 'wait 600', 'shot %s/song.png' % DRIVE)
        for n in ('sheet', 'song'):
            if os.environ.get('LOGIC_SHOTS') and os.path.exists('%s/%s.png' % (DRIVE, n)): shutil.copy('%s/%s.png' % (DRIVE, n), os.environ['LOGIC_SHOTS'])
        folder = lr.DATA + '/Projects/Demo'
        check('only the recordings the song uses in media/ (%s), and nothing in Importing' % sorted(os.listdir(folder + '/media')), len(os.listdir(folder + '/media')) == 5 and staging() == [], staging())
        text = open(folder + '/project.xml', encoding='utf-8').read()
        check('the clips have the regions\' names', all('name="%s"' % n in text for n in ('Kick trimmed', 'Vox 2b', 'Room from 44.1')))
        lr.studio('undo', wait=0.4); check('nothing to undo in it yet', laid(state()) == laid(st))
        was = laid(st)
        lr.studio('export', folder=W + '/export', stems=True, wait=0.4, **{'from': 0, 'to': 8 * 2 * R})
        end = time.time() + 60
        while time.time() < end and lr.get('/state')['studio'].get('exporting'): time.sleep(0.2)
        time.sleep(0.5); out = sorted(f for _, _, fs in os.walk(W + '/export') for f in fs)
        check('export has a file for each of its tracks (%s)' % out, all(any(n in unicodedata.normalize('NFC', f) for f in out) for n in ('Kick', 'Gtr L\u00e9ad', 'Vocals')), out)
        lr.studio('switchSong', name='Open song', wait=1.0); st = state()
        check('the song that was open is as it was', [t['name'] for t in st['tracks'] if not t['master']] == ['Mine'], [t['name'] for t in st['tracks']])
        lr.studio('switchSong', name='Demo', wait=1.0); check('saved, and opened again the same', laid(state()) == was, laid(state()))

        say('== B2. dropped, a second time')
        drive('do drop %s' % zip_file); st = wait_for(lambda st: idle(st) and st['project'] == 'Demo 2', 60, 'the drop')
        check('the zip dropped on the Studio: another song, "Demo 2"; the first is kept', st['project'] == 'Demo 2' and laid(st) == was and 'Demo' in songs(), (st['project'], songs()))
        reported('Demo 2 imported'); forget_sheet()

        say('== B3. refused: said, and nothing left')
        have = songs()
        for what, source, words in (('a zip of photographs', zipped(W + '/photos.zip', {'photos/one.jpg': b'jpg'}), 'is not a Logic project'),
                                    ('a project that cannot be read', zipped(W + '/Bad.zip', members('Bad', demo()[0].data()[:3000], {}, META)), 'export'),
                                    ('none of its recordings there', zipped(W + '/None.zip', members('None', demo()[0].data(), {}, META)), 'Consolidate')):
            lr.studio('importLogic', file=source, wait=0.3); st = wait_for(idle, 30, 'the refusal'); r = reported('Nothing was imported')
            check('%s: %r' % (what, st['notice']), words.lower() in st['notice'].lower() and r.get('text') == st['notice'] and songs() == have and staging() == [] and st['project'] == 'Demo 2', (r, songs(), staging()))
            forget_sheet()

        say('== B4. cancel, a take, a quit')
        big = wav(48000 * 60); p = Project(['Long']); [p.region(1, BAR1 + i * BAR, p.file('L%d.wav' % i), 0, 48000, 'L%d' % i) for i in range(48)]
        long_zip = zipped(W + '/Long.zip', members('Long', p.data(), {'L%d.wav' % i: big for i in range(48)}, META))
        def reading(): lr.studio('importLogic', file=long_zip, wait=0.1); return wait_for(lambda st: STATES[st['importingNow']['state']] == 'reading' and st['importingNow']['percent'] > 2, 30, 'reading')
        st = reading(); check('it is read with progress (%.0f %%), the window answering' % st['importingNow']['percent'], st['importingNow']['percent'] > 2, st['importingNow'])
        lr.studio('cancelImport', wait=0.3); st = wait_for(idle, 10, 'the cancel')
        check('cancelled: %r, no song, nothing left' % st['notice'], 'Import cancelled' in st['notice'] and songs() == have and staging() == [], (songs(), staging()))
        lr.studio('new', name='Take song', wait=0.8); lr.studio('pretendInputs', count=2, wait=0.3); lr.studio('addAudioTrack', name='In', left=0, wait=0.4)
        reading(); lr.studio('recordTake', wait=0.2); st = wait_for(lambda st: st['recording'], 10, 'the take')
        if st['recording']:
            a = wait_for(lambda st: STATES[st['importingNow']['state']] == 'held', 5, 'held')['importingNow']; time.sleep(1.5); b = state()['importingNow']
            check('a take holds it (%.0f %% and %.0f %%)' % (a['percent'], b['percent']), STATES[b['state']] == 'held' and a['percent'] == b['percent'], (a, b))
            check('...and no song is opened under the take', state()['project'] == 'Take song')
            lr.studio('stop', wait=0.5); st = wait_for(lambda st: idle(st) and st['project'] == 'Long', 90, 'the import after the take')
            check('...it goes on afterwards: 48 clips', st['project'] == 'Long' and len(laid(st)[0][1]) == 48, st['project'])
            reported('Long imported'); forget_sheet()
        else: check('a take could be recorded', False, st['notice'])
        have = songs(); reading(); lr.stop(); left = staging()
        lr.start(wait_for_kit=False); time.sleep(2.5)
        check('Live Room quit while it read: its folder (%d) is gone at the next start, and no song was made' % len(left), staging() == [] and songs() == have, (staging(), songs()))
    finally:
        lr.stop()

if __name__ == '__main__':
    media.need_helper()
    shutil.rmtree(W, ignore_errors=True); os.makedirs(W)
    if 'app' not in sys.argv[1:]: part_helper()
    if 'helper' not in sys.argv[1:]: part_app()
    media.done()
