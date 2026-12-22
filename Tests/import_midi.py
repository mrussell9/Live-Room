# Import MIDI file... (owner, 2026-12-22: a song's drum part, from a chart, heard through the drummer's own kit;
# Studio::importMidi, tools/chart-to-midi).
#
#   A made-up band: a drummer (a drum kit plays MIDI) and a guitarist (does not). A made-up MIDI file, two tracks
#   (tempo and notes), 480 ticks a beat, 120 BPM for its first bar and then 60 BPM, so its tempo change must be
#   followed: kick at 0 s, snare at 1 s, hi-hat at 2 s (quiet), crash at 3 s held 1 s, a hi-hat pedal controller at 3 s.
#     1. offered to the guitarist: refused, nothing changed;
#     2. to the drummer: one MIDI clip from the start of the song on the drummer's MIDI track, which is now heard
#        (unmuted), named after the file; every note at its time to the sample, its length, velocity and channel; the
#        controller too; one undo step, "Import MIDI file";
#     3. undo takes the clip away again.
#   Not heard: a drum plugin's sound is not part of this test (the test copy has no plugins).
#
# A silent test copy with a band of its own; every file is made up here.  python3 Tests/import_midi.py
import os, re, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

failures = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok else '   ' + repr(detail)[:500])); sys.stdout.flush()
    if not ok: failures.append(what)

def vlq(n):
    b = [n & 0x7f]; n >>= 7
    while n: b.insert(0, 0x80 | (n & 0x7f)); n >>= 7
    return bytes(b)

def track(events):
    """events: [(tick, bytes)] in order -> an MTrk chunk"""
    data = bytearray(); last = 0
    for tick, b in events:
        data += vlq(tick - last) + b; last = tick
    data += vlq(0) + b'\xff\x2f\x00'
    return b'MTrk' + struct.pack('>I', len(data)) + bytes(data)

def made_up_midi(path):
    tempo = track([(0, b'\xff\x51\x03' + (500000).to_bytes(3, 'big')), (1920, b'\xff\x51\x03' + (1000000).to_bytes(3, 'big'))])
    notes = track([(0, b'\x99\x24\x60'), (240, b'\x89\x24\x00'),          # kick, 0 s, 0.25 s long
                   (960, b'\x99\x26\x78'), (1080, b'\x89\x26\x00'),       # snare, 1 s, 0.125 s, accented
                   (1920, b'\x99\x2a\x32'), (2160, b'\x89\x2a\x00'),      # hi-hat, 2 s (60 BPM from here), 0.5 s, quiet
                   (2400, b'\xb9\x04\x5a'),                               # hi-hat pedal (CC4) 90 at 3 s
                   (2400, b'\x99\x31\x60'), (2880, b'\x89\x31\x00')])     # crash, 3 s, 1 s
    open(path, 'wb').write(b'MThd' + struct.pack('>IHHH', 6, 1, 2, 480) + tempo + notes)

def studio(): return lr.get('/state')['studio']

lr.own_band()
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    for kind in ('Drums', 'Guitar'): lr.cmd(a='addMember', type=kind, wait=0.5)
    for _ in range(40):
        if len(lr.get('/state')['members']) >= 2: break
        time.sleep(0.25)
    members = lr.get('/state')['members']
    drummer = next(m['id'] for m in members if m['what'] == 'Drums')
    guitarist = next(m['id'] for m in members if m['what'] == 'Guitar')
    lr.studio('new', name='Midi', wait=1.0); R = int(studio()['sampleRate'])
    f = lr.WORK + '/Made up drums.mid'; made_up_midi(f)
    before = [(t['name'], len(t['clips'])) for t in studio()['tracks']]

    lr.studio('importMidi', file=f, member=guitarist, wait=0.4)
    st = studio()
    check('1. a guitarist is refused (%s), and nothing changes' % st.get('midiImport'),
          'MIDI' in st.get('midiImport', '') and [(t['name'], len(t['clips'])) for t in st['tracks']] == before, st.get('midiImport'))

    lr.studio('importMidi', file=f, member=drummer, wait=0.6)
    st = studio()
    print('   ' + st.get('midiImport', ''))
    midi = [t for t in st['tracks'] if t.get('kind') == 'midi' and t['clips']]
    check('2. one MIDI clip on one MIDI track, from the start of the song, named after the file',
          len(midi) == 1 and len(midi[0]['clips']) == 1 and midi[0]['clips'][0]['start'] == 0
          and midi[0]['clips'][0]['name'] == 'Made up drums', [(t['name'], t['clips']) for t in midi])
    check('...the track is heard (not muted)', len(midi) == 1 and not midi[0].get('mute'), midi[0].get('mute') if midi else None)
    check('...in one undo step, "Import MIDI file"', st.get('undo') == 'Import MIDI file', st.get('undo'))

    lr.studio('save', wait=0.6)
    text = open(lr.DATA + '/Projects/Midi/project.xml', encoding='utf-8').read()
    notes = sorted((int(a['t']), int(a['length']), int(a['note']), int(a['velocity']), int(a.get('channel', 1)))
                   for a in (dict(re.findall(r'(\w+)="([^"]*)"', n)) for n in re.findall(r'<NOTE [^>]*>', text)))
    want = [(0, R // 4, 36, 96, 10), (R, R // 8, 38, 120, 10), (2 * R, R // 2, 42, 50, 10), (3 * R, R, 49, 96, 10)]
    check('...every note at its time to the sample, through the file\'s tempo change, with its length, velocity and channel',
          notes == want, (notes, want))
    ccs = [dict(re.findall(r'(\w+)="([^"]*)"', c)) for c in re.findall(r'<CC [^>]*>', text)]
    check('...and the hi-hat pedal controller', len(ccs) == 1 and int(ccs[0]['t']) == 3 * R and int(ccs[0]['number']) == 4
          and int(ccs[0]['value']) == 90 and int(ccs[0].get('channel', 1)) == 10, ccs)

    lr.studio('undo', wait=0.4)
    st = studio()
    check('3. undo takes the clip away again', not any(t['clips'] for t in st['tracks'] if t.get('kind') == 'midi'),
          [(t['name'], t['clips']) for t in st['tracks'] if t.get('kind') == 'midi'])
finally:
    lr.stop()
print('%d failed' % len(failures) if failures else 'all passed')
sys.exit(1 if failures else 0)
