# Studio: the song model of backing songs (docs/stem-split-plan.md, step M1; appendix A sections 2, 3, 5 and 7).
#
#   An old song opens and saves as it was (no version mark, nothing added); a hand-written song with parts where they may
#   not be loses them. A song brought in (Studio::importSong): IMPORT, a track, a clip at the start, one undo step,
#   into the open song or a new one. The rules of `part` (refused on a folder, a bus, a MIDI track, a track with an input,
#   during a take; a word that is no part). A separation laid from its manifest (Studio::laySeparation): "Parts of <name>"
#   under the Original, the kit pieces in a closed "Drums" folder, each part's backing, part, stem, level and clips as the
#   Original's, the Original muted, one undo step; the parts refuse to move, trim or split alone, with the help line's
#   words. "Mix them like other tracks" and "Leave each player's part out again", one undo step each. Kept through a save
#   and opening the song again. A separation that finishes during a take is laid when it stops; one for a song that is
#   not open, when that song is opened; one undone is not laid again by opening. Export without the backing song.
#
# One silent test copy with a band of its own (nobody in it). Every sound is made up here; nothing of the real band is read.
# The take (part 7) needs an audio device; it records a made-up silence in place of the interface's input (inputSignal).
#   python3 Tests/backing_song_model.py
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

PARTS = [('Lead vocals', 'vocals', 'leadVocals'), ('Backing vocals', 'vocals', 'backingVocals'), ('Kick', 'drums', 'kick'),
         ('Snare', 'drums', 'snare'), ('Bass', 'bass', 'bass'), ('Guitar', 'guitar', 'guitar'), ('Other', 'other', 'other')]

def write_parts(st, original_file, name, parts=PARTS, complete=True):
    """the helper's work, made up: a file per part beside the Original in media/, and the manifest; returns its path"""
    media = st['folder'] + '/media'; R = int(st['sampleRate']); listed = []
    for k, (part_name, part, stem) in enumerate(parts):
        f = '%s - %s.wav' % (name, part_name); tone(media + '/' + f, R, 2.0, 200 + 50 * k, 0.05)
        listed.append({'file': f, 'name': part_name, 'part': part, 'stem': stem})
    path = media + '/%s.split.json' % name
    json.dump({'complete': complete, 'original': original_file, 'pack': 'made-up', 'parts': listed}, open(path, 'w'))
    return path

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
    check('a hand-written song: the part stays where it may be (an audio track of no one, no input)', by_name(st, 'Bass part')['part'] == 'bass', by_name(st, 'Bass part'))
    check('...and goes from a folder, a track with an input and a word that is no part',
          by_name(st, 'A folder')['part'] == '' and by_name(st, 'With input')['part'] == '' and by_name(st, 'Odd word')['part'] == '' and by_name(st, 'With input')['input'] == 0,
          [(t['name'], t['part'], t['input']) for t in st['tracks']])
    check('...its IMPORT is read', [(i['id'], i['name']) for i in imports(st)] == [(9, 'Hand')], imports(st))
    lr.studio('addTrack', name='New one', kind='audio', member=0, source='wet', wait=0.3)
    check('...and no new id is the IMPORT\'s, though the file\'s nextId was 1', by_name(state(), 'New one')['id'] > 9, by_name(state(), 'New one')['id'])
    lr.studio('save', wait=0.5); text = xml('Hand song')
    check('...saved: the dropped parts are not written, the rest is', 'part="drums"' not in text and 'part="keys"' not in text and 'banjo' not in text
          and 'part="bass"' in text and 'stem="bass"' in text and 'backing="9"' in text and '<IMPORT' in text, text[:600])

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
    check('...a track of no one with backing, no part, no stem, at the starting level',
          t is not None and 'memberId' not in t and t['backing'] == E and t['part'] == '' and t['stem'] == '' and abs(t['gainDb'] + 7.5) < 1e-9, t)
    check('...one clip of the whole file at the song\'s start', len(t['clips']) == 1 and t['clips'][0]['start'] == 0 and t['clips'][0]['length'] == 2 * R and t['clips'][0]['offset'] == 0, t['clips'])
    check('...not fixed yet (no parts)', t['clips'][0]['fixed'] == '', t['clips'][0]['fixed'])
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

    say('== 3. the rules of part')
    st = state(); everlong = by_name(st, 'Everlong')['id']; master = by_name(st, 'Song master')['id']
    lr.studio('addTrack', name='Plain audio', kind='audio', member=0, source='wet', wait=0.3)
    lr.studio('addTrack', name='Keys MIDI', kind='midi', member=0, source='', wait=0.3)
    lr.studio('addFolder', name='Some folder', wait=0.3)
    st = state(); pa, km, sf = by_name(st, 'Plain audio')['id'], by_name(st, 'Keys MIDI')['id'], by_name(st, 'Some folder')['id']
    for name, tid in (('the Song master (a bus)', master), ('a MIDI track', km), ('a folder', sf)):
        lr.studio('trackPart', track=tid, part='keys', wait=0.2)
        check('a part is refused on %s' % name, answer() == 0 and by_id(state(), tid)['part'] == '')
    lr.studio('trackPart', track=pa, part='banjo', wait=0.2)
    check('...and a word that is no part', answer() == 0 and by_id(state(), pa)['part'] == '')
    lr.studio('trackPart', track=pa, part='keys', wait=0.2); st = state()
    check('an audio track of no one takes one, one undo step', answer() == 1 and by_id(st, pa)['part'] == 'keys' and st['undo'] == 'Part', (by_id(st, pa)['part'], st['undo']))
    lr.studio('trackInput', track=pa, left=0, wait=0.2)
    check('...a track with a part is given no input', state()['trackInput'] == 0 and by_id(state(), pa)['input'] == -1, by_id(state(), pa)['input'])
    lr.studio('trackPart', track=pa, part='', wait=0.2)
    check('...and "" takes it away', answer() == 1 and by_id(state(), pa)['part'] == '')
    lr.studio('trackInput', track=pa, left=0, wait=0.2)
    lr.studio('trackPart', track=pa, part='bass', wait=0.2)
    check('a track with an input of its own takes no part', by_id(state(), pa)['input'] == 0 and answer() == 0 and by_id(state(), pa)['part'] == '', by_id(state(), pa))
    lr.studio('removeTrack', track=pa, wait=0.2); lr.studio('removeTrack', track=km, wait=0.2); lr.studio('removeFolder', track=sf, wait=0.2)

    say('== 4. a separation laid from its manifest')
    st = state(); orig_clip = by_name(st, 'Everlong')['clips'][0]
    lr.studio('set', clip=orig_clip['id'], name='gainDb', value=-2.0, wait=0.2)
    lr.studio('fades', clip=orig_clip['id'], **{'in': 480, 'out': 960}); time.sleep(0.2)
    manifest = write_parts(state(), imp['file'], 'Everlong')
    lr.studio('laySeparation', manifest=manifest, wait=0.8)
    st = state(); laid = answer()
    check('laid now (answer 1)', laid == 1, laid)
    names = [t['name'] for t in st['tracks']]
    check('...one undo step, "Separate Everlong"', st['undo'] == 'Separate Everlong', st['undo'])
    folder = by_name(st, 'Parts of Everlong'); drums = by_name(st, 'Drums')
    # (owner, 2026-12-21: the Original goes inside the folder, at its top, where it stood; Design/05-studio.md U5)
    check('..."Parts of Everlong" where the Original stood, the Original first inside it', folder is not None and names.index('Parts of Everlong') == names.index('Everlong') - 1
          and by_name(st, 'Everlong')['parent'] == folder['id'], names)
    check('...a "Drums" folder inside it, closed, holding Kick and Snare', drums is not None and drums['parent'] == folder['id'] and not drums['open']
          and by_name(st, 'Kick')['parent'] == drums['id'] and by_name(st, 'Snare')['parent'] == drums['id'], drums)
    check('...then the parts in the folder: vocals, drums, bass, guitar, keys, other',
          [t['name'] for t in st['tracks'] if t['parent'] == folder['id']] == ['Everlong', 'Lead vocals', 'Backing vocals', 'Drums', 'Bass', 'Guitar', 'Other'],
          [t['name'] for t in st['tracks'] if t['parent'] == folder['id']])
    o = by_name(st, 'Everlong'); oc = o['clips'][0]; good = True; detail = []
    for part_name, part, stem in PARTS:
        t = by_name(st, part_name); c = t['clips'][0] if t and t['clips'] else None
        ok = (t is not None and t['backing'] == E and t['part'] == part and t['stem'] == stem and abs(t['gainDb'] + 7.5) < 1e-9 and t['pan'] == 0
              and len(t['clips']) == 1 and (c['start'], c['length'], c['offset'], c['fadeIn'], c['fadeOut'], c['mute']) == (oc['start'], oc['length'], oc['offset'], oc['fadeIn'], oc['fadeOut'], oc['mute'])
              and c['file'] == 'Everlong - %s.wav' % part_name)
        good = good and ok
        if not ok: detail.append((part_name, t))
    check('...each part: backing, part, stem, the starting level, the centre, the Original\'s clip (place, trims, fades) on its own file', good, detail)
    check('...the Original muted, and marked separated', o['mute'] and next(i for i in imports(st) if i['id'] == E)['separated'] == 'Everlong.split.json', (o['mute'], imports(st)))
    lead = by_name(st, 'Lead vocals')['clips'][0]   # (a clip's gain is not in the state: read from the saved song in part 7)

    say('== 5. the parts move together (not yet: refused)')
    words = "Everlong's parts can't be moved or cut yet: they'd stop lining up. Experimental > Mix them like other tracks lets you, but then everyone hears every part."
    check('a part\'s clip and the Original\'s are fixed, with the help line\'s words', lead['fixed'] == words and o['clips'][0]['fixed'] == words, (lead['fixed'], o['clips'][0]['fixed']))
    lr.studio('moveClip', clip=lead['id'], start=1000, wait=0.3)
    check('...moving one is refused', by_name(state(), 'Lead vocals')['clips'][0]['start'] == lead['start'])
    lr.studio('moveClip', clip=o['clips'][0]['id'], start=1000, wait=0.3)
    check('...the Original too', by_name(state(), 'Everlong')['clips'][0]['start'] == 0)
    lr.studio('trimClip', clip=lead['id'], **{'from': 100, 'to': lead['length'] - 100}); time.sleep(0.3)
    check('...trimming is refused', (by_name(state(), 'Lead vocals')['clips'][0]['start'], by_name(state(), 'Lead vocals')['clips'][0]['length']) == (lead['start'], lead['length']))
    lr.studio('split', clip=lead['id'], at=R, wait=0.3)
    check('...splitting is refused', len(by_name(state(), 'Lead vocals')['clips']) == 1)
    lr.studio('addTrack', name='Outsider', kind='audio', member=0, source='wet', wait=0.3)
    ot = by_name(state(), 'Outsider')['id']; lr.studio('addClip', track=ot, file=plain, start=0, length=R, offset=0, wait=0.6)
    oclip = by_id(state(), ot)['clips'][0]['id']
    lr.studio('moveClip', clip=oclip, start=0, track=by_name(state(), 'Bass')['id'], wait=0.3)
    check('...and no other clip is moved onto a part', len(by_id(state(), ot)['clips']) == 1 and len(by_name(state(), 'Bass')['clips']) == 1)
    lr.studio('moveClip', clip=oclip, start=500, wait=0.3)
    check('...while an ordinary clip moves as before', by_id(state(), ot)['clips'][0]['start'] == 500)
    lr.studio('removeTrack', track=ot, wait=0.2)
    say('   (the arrange view\'s own refusal, Arrange::fixedSelected, is not driven here: no screen in this step)')

    say('== 6. undo and redo of the separation; mix them like other tracks')
    for _ in range(8):   # (back over part 5's own steps: the outsider's track and clip)
        if state()['undo'] == 'Separate Everlong': break
        lr.studio('undo', wait=0.3)
    lr.studio('undo', wait=0.5); st = state()
    check('undo: no folder, no parts, the Original heard again', by_name(st, 'Parts of Everlong') is None and by_name(st, 'Kick') is None and not by_name(st, 'Everlong')['mute'])
    check('...and its clip free again, out of the folder where it was', by_name(st, 'Everlong')['clips'][0]['fixed'] == '' and not by_name(st, 'Everlong')['parent'], by_name(st, 'Everlong')['parent'])
    check('...the part files stay', os.path.exists(st['folder'] + '/media/Everlong - Kick.wav'))
    lr.studio('redo', wait=0.5); st = state()
    check('redo: all back', by_name(st, 'Parts of Everlong') is not None and by_name(st, 'Kick')['part'] == 'drums' and by_name(st, 'Everlong')['mute'])
    lr.studio('mixParts', **{'import': E}); time.sleep(0.4); st = state()
    parts_now = [(by_name(st, n)['part'], by_name(st, n)['partWas']) for n, _, _ in PARTS]
    check('Mix them like other tracks: every part cleared, kept as partWas', answer() == 1 and parts_now == [('', p) for _, p, _ in PARTS], parts_now)
    check('...one undo step, the clips free', st['undo'] == 'Mix them like other tracks' and by_name(st, 'Kick')['clips'][0]['fixed'] == '', st['undo'])
    check('...the backing kept (the export\'s tick box still knows them)', all(by_name(st, n)['backing'] == E for n, _, _ in PARTS))
    lr.studio('mixParts', **{'import': E}); time.sleep(0.2)
    check('...asked again: nothing to do, refused', answer() == 0)
    lr.studio('undo', wait=0.4)
    check('...undone: the parts back', [by_name(state(), n)['part'] for n, _, _ in PARTS] == [p for _, p, _ in PARTS])
    lr.studio('redo', wait=0.4)
    lr.studio('partsOutAgain', **{'import': E}); time.sleep(0.4); st = state()
    check('Leave each player\'s part out again: the parts back, one undo step', answer() == 1 and [by_name(st, n)['part'] for n, _, _ in PARTS] == [p for _, p, _ in PARTS]
          and st['undo'] == "Leave each player's part out again" and by_name(st, 'Kick')['partWas'] == '', st['undo'])
    lr.studio('undo', wait=0.4)
    check('...undone: cleared again', [by_name(state(), n)['part'] for n, _, _ in PARTS] == [''] * len(PARTS))
    lr.studio('redo', wait=0.4)
    check('...redone', [by_name(state(), n)['part'] for n, _, _ in PARTS] == [p for _, p, _ in PARTS])

    say('== 7. kept through a save and opening the song again')
    lr.studio('save', wait=0.5); text = xml('Backing A')
    check('the saved song holds the IMPORT, backing, part and stem', '<IMPORT' in text and 'backing="%d"' % E in text and 'part="drums"' in text and 'stem="kick"' in text)
    check('...and each part\'s clip gain as the Original\'s (-2 dB)', len(re.findall(r'file="Everlong - [^"]+\.wav"[^>]*gainDb="-2(\.0)?"', text)) == len(PARTS), re.findall(r'<CLIP[^>]*Everlong - Kick[^>]*>', text))
    snapshot_before = [(t['name'], t['backing'], t['part'], t['stem'], t['parent'], t['mute']) for t in state()['tracks']]
    lr.studio('switchSong', name='Old song', wait=1.0); lr.studio('switchSong', name='Backing A', wait=1.0)
    st = state()
    check('opened again: the same tracks, backing, parts, stems, folders, mutes', [(t['name'], t['backing'], t['part'], t['stem'], t['parent'], t['mute']) for t in st['tracks']] == snapshot_before)
    check('...the IMPORT with its mark, and nothing laid twice', [(i['id'], i['separated']) for i in imports(st)] == [(E, 'Everlong.split.json')] and len([t for t in st['tracks'] if t['name'] == 'Kick']) == 1)
    check('...the parts still move together', by_name(st, 'Kick')['clips'][0]['fixed'] == words)

    say('== 8. refused during a take; a separation finished during it is laid when it stops')
    lr.studio('importSong', file=original, name='Song two', wait=0.6); S2 = answer()
    st = state(); s2file = next(i['file'] for i in imports(st) if i['id'] == S2)
    manifest2 = write_parts(st, s2file, 'Song two', parts=PARTS[:3])
    took = False
    if st.get('deviceRate', 0) and st['deviceRate'] > 0:
        lr.studio('pretendInputs', count=1, wait=0.3)
        lr.studio('inputSignal', input=0, mode='silence', period=1000, delay=0, level=0.0, wait=0.2)
        lr.studio('addAudioTrack', name='Take track', left=0, wait=0.4)
        lr.studio('locate', pos=0); lr.studio('recordTake', wait=0.8)
        during = state(); took = during['recording']
        if took:
            lr.studio('trackPart', track=by_name(during, 'Song two')['id'], part='other', wait=0.2)
            check('during a take: a part by hand is refused', answer() == 0 and by_name(state(), 'Song two')['part'] == '')
            lr.studio('mixParts', **{'import': E}); time.sleep(0.2)
            check('...Mix them like other tracks is refused', answer() == 0 and by_name(state(), 'Kick')['part'] == 'drums')
            lr.studio('importSong', file=original, name='During', wait=0.4)
            check('...bringing a song in is refused', answer() == 0 and by_name(state(), 'During') is None)
            lr.studio('laySeparation', manifest=manifest2, wait=0.4); st = state()
            check('...a finished separation waits (answer 2), nothing laid yet', answer() == 2 and by_name(st, 'Parts of Song two') is None and st['waitingSeparations'] == 1, (answer(), st['waitingSeparations']))
            time.sleep(1.0)
            lr.studio('stop', wait=1.5); time.sleep(0.5); st = state()
            check('...the take stops and the separation is laid after it, an undo step of its own', not st['recording'] and by_name(st, 'Parts of Song two') is not None
                  and st['undo'] == 'Separate Song two' and st['waitingSeparations'] == 0, (st['undo'], st['waitingSeparations']))
            lr.studio('undo', wait=0.4)
            check('...undoing it leaves the take', by_name(state(), 'Parts of Song two') is None and len(by_name(state(), 'Take track')['clips']) == 1, st['undo'])
            lr.studio('redo', wait=0.4)
        lr.studio('inputSignal', input=0, mode='off', wait=0.2)
    if not took:
        say('   SKIPPED the take: no audio device for the test copy (the waiting is then not checked)')

    say('== 9. a separation for a song that is not open is laid when it is opened, once')
    lr.studio('importSong', file=original, name='Third', wait=0.6); T3 = answer()
    st = state(); t3file = next(i['file'] for i in imports(st) if i['id'] == T3); folderA = st['folder']
    lr.studio('save', wait=0.4)
    lr.studio('switchSong', name='Old song', wait=1.0)
    manifest3 = write_parts({'folder': folderA, 'sampleRate': R}, t3file, 'Third', parts=PARTS[2:5])
    lr.studio('laySeparation', manifest=manifest3, wait=0.4)
    check('asked while another song is open: answer 3 (when it is opened), nothing laid in this one', answer() == 3 and by_name(state(), 'Parts of Third') is None)
    lr.studio('switchSong', name='Backing A', wait=1.2); st = state()
    check('...opened: laid, one undo step of its own', by_name(st, 'Parts of Third') is not None and st['undo'] == 'Separate Third' and by_name(st, 'Third')['mute'], st['undo'])
    lr.studio('undo', wait=0.4); lr.studio('save', wait=0.4)
    lr.studio('switchSong', name='Old song', wait=1.0); lr.studio('switchSong', name='Backing A', wait=1.2); st = state()
    check('...undone, then opened again: not laid a second time', by_name(st, 'Parts of Third') is None and not by_name(st, 'Third')['mute'])
    lr.studio('laySeparation', manifest=manifest3, wait=0.6)
    check('...asked for again by hand ("Add its parts"): laid', answer() == 1 and by_name(state(), 'Parts of Third') is not None)
    lr.studio('laySeparation', manifest=manifest3, wait=0.4)
    check('...and not twice', answer() == 0 and len([t for t in state()['tracks'] if t['name'] == 'Parts of Third']) == 1)
    bad = write_parts(state(), t3file, 'Broken', parts=PARTS[:1], complete=False)
    lr.studio('laySeparation', manifest=bad, wait=0.3)
    check('a manifest not complete is refused', answer() == 0)

    say('== 10. into a new song named after the file')
    lr.studio('importSong', file=original, name='Song B', newSong=True, wait=1.2); st = state()
    check('a new song "Song B", opened, holding the Original at its start', answer() > 0 and st['song'] == 'Song B' and by_name(st, 'Song B') is not None
          and by_name(st, 'Song B')['clips'][0]['start'] == 0 and 'Song B' in st['songs'], (st['song'], st['songs']))
    check('...one undo step', st['undo'] == 'Import Song B', st['undo'])
    lr.studio('undo', wait=0.4)
    check('...undone: the new song is empty', by_name(state(), 'Song B') is None and imports(state()) == [])
    lr.studio('redo', wait=0.4)

    say('== 11. export without the backing song')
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
