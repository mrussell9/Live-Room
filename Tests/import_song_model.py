# Studio: the song model of an imported song (Import audio...; Project.h, IMPORT).
#
#   An old song opens and saves as it was (no version mark, nothing added). A hand-written song from when the app split
#   songs loses its parts' properties (part, partWas, stem; Project.h, RETIRED 2026-12-23) and keeps its IMPORT. A song
#   brought in (Studio::importSong): IMPORT, a track, a clip at the start, one undo step, into the open song or a new
#   one; refused at another rate and for a file that cannot be read. Kept through a save and opening the song again.
#   Export without the backing song.
#
# One silent test copy with a band of its own (nobody in it). Every sound is made up here; nothing of the real band is read.
#   python3 Tests/import_song_model.py
import json, math, os, re, shutil, struct, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def state():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def by_name(st, name): return next((t for t in st['tracks'] if t['name'] == name), None)
def by_id(st, i): return next((t for t in st['tracks'] if t['id'] == i), None)
def answer(): return state()['backingAnswer']
def imports(st): return st['imports']

def tone(path, rate, seconds, freq, level, channels=2):
    """a made-up tone, 24-bit"""
    n = int(rate * seconds); w = wave.open(path, 'wb'); w.setnchannels(channels); w.setsampwidth(3); w.setframerate(rate)
    out = bytearray()
    for i in range(n):
        v = level * math.sin(2 * math.pi * freq * i / rate)
        for _ in range(channels): out += struct.pack('<i', int(8388607 * v))[:3]
    w.writeframes(bytes(out)); w.close()

def peak(path):
    w = wave.open(path); width, channels, data = w.getsampwidth(), w.getnchannels(), w.readframes(w.getnframes()); w.close()
    scale = float(1 << (8 * width - 1))
    return max((abs(int.from_bytes(data[i:i + width], 'little', signed=True)) for i in range(0, len(data) - width + 1, width)), default=0) / scale

def xml(song): return open(lr.DATA + '/Projects/' + song + '/project.xml', encoding='utf-8').read()

lr.own_band()
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    say('== 1. an old song opens and saves as it was')
    lr.studio('new', name='Old song', wait=1.0); lr.studio('countIn', bars=0)
    st = state(); R = int(st['sampleRate'])
    say('   (the song at %d Hz; the device %s Hz)' % (R, st.get('deviceRate')))
    plain = lr.WORK + '/plain.wav'; tone(plain, R, 1.0, 220, 0.1)
    lr.studio('addTrack', name='Guitar', kind='audio', member=0, source='wet', wait=0.3)
    g = by_name(state(), 'Guitar')['id']
    lr.studio('addClip', track=g, file=plain, start=0, length=R, offset=0, wait=0.6)
    lr.studio('save', wait=0.5)
    before = xml('Old song')
    lr.studio('newSong', name='Somewhere else', wait=1.0)
    lr.studio('switchSong', name='Old song', wait=1.0)
    lr.studio('save', wait=0.5)
    after = xml('Old song')
    check('saved again after opening, it is the same file, byte for byte', before == after, (len(before), len(after)))
    check('...with nothing of backing in it and no version mark', not re.search(r'IMPORT|backing=|part=|stem=|partWas=|<PROJECT[^>]*version', after))

    hand = lr.DATA + '/Projects/Hand song'; os.makedirs(hand + '/media', exist_ok=True)
    open(hand + '/project.xml', 'w').write(
        '<?xml version="1.0" encoding="UTF-8"?>\n<PROJECT name="Hand song" sampleRate="%d" bpm="120" beatsPerBar="4" nextId="1">'
        '<TRACK id="1" name="A folder" kind="folder" part="drums"/>'
        '<TRACK id="2" name="Bass part" kind="audio" member="" source="wet" backing="9" part="bass" stem="bass"/>'
        '<TRACK id="4" name="With input" kind="audio" member="" source="wet" input="0" part="keys"/>'
        '<TRACK id="5" name="Odd word" kind="audio" member="" source="wet" part="banjo" partWas="keys"/>'
        '<IMPORT id="9" name="Hand" file="Hand.wav" sourceName="Hand.mp3" gainDb="-6"/></PROJECT>' % R)
    lr.studio('switchSong', name='Hand song', wait=1.0)
    st = state()
    check('a hand-written song from when songs were split: no part, partWas or stem is left, and a part\'s track loses its backing',
          all(k not in t for t in st['tracks'] for k in ('part', 'partWas', 'stem')) and by_name(st, 'Bass part')['backing'] == 0
          and by_name(st, 'With input')['input'] == 0, [(t['name'], t.get('backing'), t.get('input')) for t in st['tracks']])
    check('...its IMPORT is read', [(i['id'], i['name']) for i in imports(st)] == [(9, 'Hand')], imports(st))
    lr.studio('addTrack', name='New one', kind='audio', member=0, source='wet', wait=0.3)
    check('...and no new id is the IMPORT\'s, though the file\'s nextId was 1', by_name(state(), 'New one')['id'] > 9, by_name(state(), 'New one')['id'])
    lr.studio('save', wait=0.5); text = xml('Hand song')
    check('...saved: no part, partWas or stem is written; the IMPORT is', not re.search(r' part=| partWas=| stem=', text) and '<IMPORT' in text, text[:600])
    check('...and what was read is kept as project.before-parts.xml', os.path.exists(hand + '/project.before-parts.xml'))

    say('== 2. a song brought in, into the open song')
    lr.studio('newSong', name='Backing A', wait=1.0); lr.studio('countIn', bars=0)
    original = lr.WORK + '/Everlong source.wav'; tone(original, R, 2.0, 440, 0.3)
    lr.studio('importSong', file=original, name='Everlong', sourceName='/Users/someone/Music/Everlong.m4a', gainDb=-7.5, wait=0.6)
    E = answer(); st = state()
    check('importSong answers the IMPORT\'s id', E > 0, E)
    imp = next((i for i in imports(st) if i['id'] == E), None)
    check('...an IMPORT named Everlong, its file in the song\'s media/, the file\'s own name and never its path',
          imp is not None and imp['name'] == 'Everlong' and os.path.exists(st['folder'] + '/media/' + imp['file']) and imp['sourceName'] == 'Everlong.m4a', imp)
    t = by_name(st, 'Everlong')
    check('...a track of no one with backing, at the starting level, the IMPORT\'s Original',
          t is not None and 'memberId' not in t and t['backing'] == E and abs(t['gainDb'] + 7.5) < 1e-9 and imp['original'] == t['id'], t)
    check('...one clip of the whole file at the song\'s start', len(t['clips']) == 1 and t['clips'][0]['start'] == 0 and t['clips'][0]['length'] == 2 * R and t['clips'][0]['offset'] == 0, t['clips'])
    check('...one undo step, "Import Everlong"', st['undo'] == 'Import Everlong', st['undo'])
    check('the file given is left where it was', os.path.exists(original))
    lr.studio('undo', wait=0.4); st = state()
    check('undo: no track, no IMPORT; the file stays in media/', by_name(st, 'Everlong') is None and imports(st) == [] and os.path.exists(st['folder'] + '/media/' + imp['file']))
    lr.studio('redo', wait=0.4); st = state()
    check('redo: both back', by_name(st, 'Everlong') is not None and [i['id'] for i in imports(st)] == [E])
    other_rate = lr.WORK + '/other rate.wav'; tone(other_rate, 44100 if R != 44100 else 48000, 0.5, 440, 0.1)
    lr.studio('importSong', file=other_rate, name='Wrong rate', wait=0.4)
    check('a file not at the song\'s rate is refused, with a sentence', answer() == 0 and by_name(state(), 'Wrong rate') is None and 'Hz' in state()['notice'], state()['notice'])
    lr.studio('importSong', file=lr.WORK + '/nothing here.wav', name='Missing', wait=0.4)
    check('a file that cannot be read is refused', answer() == 0 and by_name(state(), 'Missing') is None, state()['notice'])
    lr.studio('clearMessage')

    say('== 3. kept through a save and opening the song again')
    lr.studio('save', wait=0.5); text = xml('Backing A')
    check('the saved song holds the IMPORT and the track\'s backing', '<IMPORT' in text and 'backing="%d"' % E in text)
    snapshot_before = [(t['name'], t['backing'], t['parent'], t['mute'], t['gainDb']) for t in state()['tracks']]
    lr.studio('switchSong', name='Old song', wait=1.0); lr.studio('switchSong', name='Backing A', wait=1.0)
    st = state()
    check('opened again: the same tracks, backing, folders, mutes, levels', [(t['name'], t['backing'], t['parent'], t['mute'], t['gainDb']) for t in st['tracks']] == snapshot_before)
    check('...the IMPORT, and not marked changed', [i['id'] for i in imports(st)] == [E] and st['dirty'] is False, st['dirty'])
    check('...and no project.before-parts.xml (nothing was retired)', not os.path.exists(st['folder'] + '/project.before-parts.xml'))

    say('== 4. into a new song named after the file')
    lr.studio('importSong', file=original, name='Song B', newSong=True, wait=1.2); st = state()
    check('a new song "Song B", opened, holding the Original at its start', answer() > 0 and st['song'] == 'Song B' and by_name(st, 'Song B') is not None
          and by_name(st, 'Song B')['clips'][0]['start'] == 0 and 'Song B' in st['songs'], (st['song'], st['songs']))
    check('...one undo step', st['undo'] == 'Import Song B', st['undo'])
    lr.studio('undo', wait=0.4)
    check('...undone: the new song is empty', by_name(state(), 'Song B') is None and imports(state()) == [])
    lr.studio('redo', wait=0.4)

    say('== 5. export without the backing song')
    st = state()
    if not (st.get('deviceRate', 0) and int(st['deviceRate']) == R):
        say('   SKIPPED: the export needs the device at the song\'s rate')
    else:
        lr.studio('newSong', name='Export C', wait=1.0)
        lr.studio('addTrack', name='Plain', kind='audio', member=0, source='wet', wait=0.3)
        pl = by_name(state(), 'Plain')['id']; lr.studio('addClip', track=pl, file=plain, start=0, length=R, offset=0, wait=0.6)
        lr.studio('importSong', file=original, name='Orig', wait=0.6)
        out = {}
        for with_backing in (False, True):   # (without first: the one after it, with no word about the backing, shows it is back)
            folder_out = lr.WORK + '/export-%s' % ('with' if with_backing else 'without'); shutil.rmtree(folder_out, ignore_errors=True)
            more = {} if with_backing else {'backing': False}
            lr.studio('export', folder=folder_out, stems=True, wait=0.4, **dict(more, **{'from': 0, 'to': R}))
            for _ in range(300):
                if not state()['exporting']: break
                time.sleep(0.1)
            out[with_backing] = sorted(os.listdir(folder_out)) if os.path.isdir(folder_out) else []
            say('   exported %s the backing: %s' % ('with' if with_backing else 'without', out[with_backing]))
        mix_with = peak(lr.WORK + '/export-with/Export C - mix.wav'); mix_without = peak(lr.WORK + '/export-without/Export C - mix.wav')
        check('without the backing: no file of its own, and the mix is the plain track alone (loudest %.3f)' % mix_without,
              out[False] == ['Export C - Plain.wav', 'Export C - mix.wav'] and abs(mix_without - 0.1) < 0.01, out[False])
        check('the next export, with the backing (the default): its own file, and in the mix (loudest %.3f)' % mix_with,
              'Export C - Orig.wav' in out[True] and mix_with > 0.3, out[True])
finally:
    lr.stop()

print('\n%d checks, %d failed' % (count[0], len(failures)))
for f in failures: print('  FAIL ' + f)
sys.exit(1 if failures else 0)
