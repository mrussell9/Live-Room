# Studio: a track's own input in the song (docs/track-inputs-plan.md, section 1 and step 2).
#
#   A track of no one (no player), audio and not a bus, keeps `input` (an interface input, from 0; the second device's
#   from 1000) and `inputRight` (a pair: input is the left). An audio or MIDI track of no one keeps `monitor` ("on",
#   "off"; absent: automatic). Each change is one undo step; undo and redo put it back. They are refused on a player's
#   track, a bus, the Song master and a folder, and an input on a MIDI track; giving a track a player drops them in
#   the same step. Saved and opened again they are the same (and the song opens unchanged, not wanting saving). A song
#   from before has none and opens as it did. A song with nonsense in them is mended when opened; an input number the
#   interface lacks is kept, and the song plays without trouble.
#   The engine part (hearing, recording, "Input 9 is not on this interface") is step 3's and not checked here.
#
# One silent test copy with a band of its own: nobody at first (the empty band the plan is for), then one made-up player
# for a player's track. The songs are made here. Nothing of the real band is read.
#   python3 Tests/track_input_song.py
import os, sys, time, xml.etree.ElementTree as ET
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

INPUTS = ('input', 'inputRight', 'monitor')
def saved_tracks():
    """the song as saved now: {track id: {input, inputRight, monitor that it has}}"""
    lr.studio('save', wait=0.6)
    root = ET.parse(state()['folder'] + '/project.xml').getroot()
    return {int(t.get('id')): {k: t.get(k) for k in INPUTS if t.get(k) is not None} for t in root.findall('TRACK')}
def of(tid): return saved_tracks().get(tid)
def put(tid, name, value): lr.studio('set', track=tid, name=name, value=value, wait=0.2)

lr.own_band()
lr.start(wait_for_kit=False)
time.sleep(2)
try:
    check('an empty band', lr.get('/state')['members'] == [], lr.get('/state')['members'])
    song = 'Inputs %d' % (time.time() % 100000)
    lr.studio('new', name=song, wait=1.0)
    for name, kind in (('Guitar', 'audio'), ('Keys', 'midi')):
        lr.studio('addTrack', name=name, kind=kind, source='wet', wait=0.3)
    lr.studio('addBus', name='Reverb', master=False, wait=0.3)
    lr.studio('addFolder', name='Somewhere', wait=0.3)
    st = state()
    T, M, B, F = [by_name(st, n)['id'] for n in ('Guitar', 'Keys', 'Reverb', 'Somewhere')]
    master = next(t['id'] for t in st['tracks'] if t['master'])
    check('a new track of no one has no input, no pair and automatic monitoring', of(T) == {} and of(M) == {}, (of(T), of(M)))

    # ---------------------------------------------------------------------------------------------------------
    say('--- set, one undo step each')
    put(T, 'input', 2)
    check('input 2: kept, mono, one step ("%s")' % state()['undo'], of(T) == {'input': '2'} and state()['undo'] == 'Change', of(T))
    put(T, 'inputRight', 3)
    check('a pair, 2 and 3', of(T) == {'input': '2', 'inputRight': '3'}, of(T))
    put(T, 'monitor', 'on')
    check('heard always', of(T) == {'input': '2', 'inputRight': '3', 'monitor': 'on'}, of(T))
    lr.studio('undo', wait=0.3)
    check('one undo: automatic again, the pair kept', of(T) == {'input': '2', 'inputRight': '3'}, of(T))
    lr.studio('undo', wait=0.3)
    check('two: mono again', of(T) == {'input': '2'}, of(T))
    lr.studio('undo', wait=0.3)
    check('three: no input', of(T) == {}, of(T))
    for _ in range(3): lr.studio('redo', wait=0.3)
    check('three redos: input 2 and 3, heard always', of(T) == {'input': '2', 'inputRight': '3', 'monitor': 'on'}, of(T))
    put(T, 'input', 3)
    check('input 3 asked of a pair 2+3: input 3, mono (a side can\'t be its own pair)', of(T) == {'input': '3', 'monitor': 'on'}, of(T))
    lr.studio('undo', wait=0.3)
    check('and its undo is the pair again, in one step', of(T) == {'input': '2', 'inputRight': '3', 'monitor': 'on'}, of(T))
    put(T, 'input', 1003)
    check('an input of the second device (1003) keeps its number, and its pair', of(T) == {'input': '1003', 'inputRight': '3', 'monitor': 'on'}, of(T))
    put(T, 'input', 2)
    put(T, 'monitor', 'automatic')
    check('automatic takes the property away', of(T) == {'input': '2', 'inputRight': '3'}, of(T))
    put(T, 'monitor', 'off')

    say('--- refused')
    before = of(T)
    for value in (2, 2000, -2, 1.5, 'loud', True):
        put(T, 'inputRight' if value == 2 else 'input', value)
    check('a pair of 2 with itself, input 2000, -2, 1.5, "loud", true: nothing changed', of(T) == before, of(T))
    put(T, 'monitor', 'maybe')
    check('monitor "maybe": nothing changed', of(T) == before, of(T))
    for tid in (M, B, master, F):
        put(tid, 'input', 4); put(tid, 'inputRight', 5)
    s = saved_tracks()
    check('no input on a MIDI track, a bus, the Song master or a folder', all(s[t] == {} for t in (M, B, master, F)), {t: s[t] for t in (M, B, master, F)})
    for tid in (M, B, master, F): put(tid, 'monitor', 'on')
    s = saved_tracks()
    check('monitoring on a MIDI track of no one; not on a bus, the Song master or a folder',
          s[M] == {'monitor': 'on'} and all(s[t] == {} for t in (B, master, F)), {t: s[t] for t in (M, B, master, F)})

    say('--- a player\'s track')
    lr.cmd(a='plainMember', wait=0.3)
    for _ in range(40):
        if len(lr.get('/state')['members']) >= 1: break
        time.sleep(0.25)
    members = lr.get('/state')['members']
    check('one made-up player', len(members) == 1, members)
    A = members[0]['id']
    lr.studio('addTrack', name='Players', kind='audio', source='wet', member=A, wait=0.3)
    P = by_name(state(), 'Players')['id']
    check('the player\'s track is theirs', by_name(state(), 'Players')['member'] != '', by_name(state(), 'Players'))
    put(P, 'input', 4); put(P, 'monitor', 'on')
    check('no input and no monitoring on a player\'s track (it records through the player)', of(P) == {}, of(P))
    uid = by_name(state(), 'Players')['member']
    put(T, 'member', uid)
    st = state()
    check('the Guitar track given the player: its input, pair and monitoring dropped, in that one step ("%s")' % st['undo'],
          of(T) == {} and st['undo'] == 'Change', of(T))
    lr.studio('undo', wait=0.3)
    check('one undo: no one\'s again, with input 2+3, heard never', of(T) == {'input': '2', 'inputRight': '3', 'monitor': 'off'} and by_name(state(), 'Guitar')['member'] == '', of(T))
    put(T, 'input', -1)
    check('input -1: none, the pair with it; monitoring is its own choice and stays', of(T) == {'monitor': 'off'}, of(T))
    lr.studio('undo', wait=0.3)

    # ---------------------------------------------------------------------------------------------------------
    say('--- kept')
    lr.studio('save', wait=0.8)
    folder = state()['folder']
    written = open(folder + '/project.xml', encoding='utf-8').read()
    lr.stop()
    lr.start(wait_for_kit=False)
    time.sleep(2)
    st = state()
    check('after a restart: the same song, not wanting saving', st['project'] == song and not st['dirty'], (st['project'], st['dirty']))
    s = saved_tracks()
    check('input 2+3 heard never, the MIDI track heard always', s[T] == {'input': '2', 'inputRight': '3', 'monitor': 'off'} and s[M] == {'monitor': 'on'}, (s[T], s[M]))
    check('saved again, the file is the same as before', open(folder + '/project.xml', encoding='utf-8').read() == written)

    # ---------------------------------------------------------------------------------------------------------
    say('--- a song from before')
    R = int(st.get('deviceRate') or 48000)
    old = lr.DATA + '/Projects/Older inputs'
    os.makedirs(old + '/media')
    OLD = '''<?xml version="1.0" encoding="UTF-8"?>

<PROJECT name="Older inputs" sampleRate="%d.0" bpm="120.0" beatsPerBar="4" loopStart="0" loopEnd="0" loopOn="0" nextId="20">
  <TRACK id="2" name="Vocal" kind="audio" colour="ff4a90d9" member="" source="wet" gainDb="-3.0" pan="0.2"
         mute="0" solo="0" armed="1" height="64"/>
  <TRACK id="3" name="Song master" kind="audio" colour="ff4f9df7" member="" source="wet" gainDb="0.0" pan="0.0"
         mute="0" solo="0" armed="0" height="44" bus="1" master="1"/>
</PROJECT>
''' % R
    open(old + '/project.xml', 'w', encoding='utf-8').write(OLD)
    lr.studio('open', name='Older inputs', wait=1.5)
    st = state()
    check('it opens unchanged: not wanting saving, nothing to undo', st['project'] == 'Older inputs' and not st['dirty'] and not st['canUndo'], (st['project'], st['dirty'], st['canUndo']))
    s = saved_tracks()
    check('its tracks have no input and no monitoring', s == {2: {}, 3: {}}, s)
    root = ET.parse(old + '/project.xml').getroot()
    check('saved, each track has the attributes it had, no more', [sorted(t.attrib) for t in root.findall('TRACK')] == [sorted(t.attrib) for t in ET.fromstring(OLD.split('\n', 2)[2]).findall('TRACK')])

    # ---------------------------------------------------------------------------------------------------------
    say('--- a song with nonsense in it, and inputs this interface lacks')
    odd = lr.DATA + '/Projects/Odd inputs'
    os.makedirs(odd + '/media')
    def tr(i, name, kind, extra, member=''):
        return ('  <TRACK id="%d" name="%s" kind="%s" colour="ff4a90d9" member="%s" source="%s" gainDb="0.0" pan="0.0" mute="0" solo="0" armed="0" height="44" %s/>\n'
                % (i, name, kind, member, 'wet' if kind == 'audio' else '', extra))
    open(odd + '/project.xml', 'w', encoding='utf-8').write(
        '<?xml version="1.0" encoding="UTF-8"?>\n\n<PROJECT name="Odd inputs" sampleRate="%d.0" bpm="120.0" beatsPerBar="4" loopStart="0" loopEnd="0" loopOn="0" nextId="40">\n' % R
        + tr(2, 'Far', 'audio', 'input="31" inputRight="1007" monitor="on"')
        + tr(3, 'Played', 'audio', 'input="1" monitor="on"', member='someone-elses-uid')
        + tr(4, 'Loud', 'audio', 'input="loud" inputRight="2" monitor="maybe"')
        + tr(5, 'Self', 'audio', 'input="6" inputRight="6"')
        + tr(6, 'Half', 'audio', 'input="2.5" monitor="off"')
        + tr(7, 'Bus', 'audio', 'bus="1" input="1" monitor="on"')
        + tr(8, 'Notes', 'midi', 'input="1" inputRight="2" monitor="off"')
        + tr(9, 'Huge', 'audio', 'input="5000"')
        + tr(10, 'Song master', 'audio', 'bus="1" master="1"')
        + '</PROJECT>\n')
    lr.studio('open', name='Odd inputs', wait=1.5)
    st = state()
    check('it opens, mended, and so wants saving', st['project'] == 'Odd inputs' and st['dirty'], (st['project'], st['dirty']))
    s = saved_tracks()
    want = {2: {'input': '31', 'inputRight': '1007', 'monitor': 'on'}, 3: {}, 4: {}, 5: {'input': '6'}, 6: {'monitor': 'off'}, 7: {}, 8: {'monitor': 'off'}, 9: {}, 10: {}}
    for i, what in ((2, 'numbers the interface may lack (31, 1007) are kept'), (3, 'a player\'s track: dropped'),
                    (4, '"loud", a pair with no input, "maybe": dropped'), (5, 'a pair of 6 with itself: mono'),
                    (6, 'input 2.5: dropped, monitoring kept'), (7, 'a bus: dropped'), (8, 'a MIDI track: input dropped, monitoring kept'),
                    (9, 'input 5000: dropped'), (10, 'the Song master: nothing')):
        check(what, s.get(i) == want[i], s.get(i))
    lr.studio('locate', pos=0)
    lr.studio('play'); time.sleep(1.0); lr.studio('stop', wait=0.4)
    st = state()
    check('it plays and stops with them; the copy still answers', st['project'] == 'Odd inputs' and not st.get('playing', False), st.get('playing'))
finally:
    lr.stop()

say()
say('ALL PASS %d' % count[0] if not failures else '%d of %d FAILED:\n  ' % (len(failures), count[0]) + '\n  '.join(failures))
sys.exit(1 if failures else 0)
