# The import window (File > Import..., Shift Cmd I; owner, 2026-12-26: "we don't need to have an import _ for every file
# type we can import"; Design/05-studio.md U2, StudioSheets.cpp ImportCard). One window: the type, the file, what that type asks.
#   1. opened with nothing: Audio, no file, Import can't be pressed; MIDI asks who plays it; Logic project asks nothing;
#   2. MIDI: a file in it, Import puts the notes on the chosen player's track; another type takes the file out again;
#   3. a .mid dropped, with two who play MIDI: the window, not a guess; a sound file dropped on the open window goes in it;
#   4. audio: into a new song of its own; a file that is no sound says why and can't be imported;
#   5. a Logic project: a new song.
#   6. nobody plays MIDI: it says so.
# Not checked: the macOS file chooser itself (it can't be driven), Return and Escape.
# Pictures to look at: IMPORT_SHOTS=<folder>. A silent test copy, made-up files.  python3 Tests/import_window.py
import json, os, shutil, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
from logic_project import BAR1, Project, members, wav, zipped

failures = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok else '   ' + repr(detail)[:500])); sys.stdout.flush()
    if not ok: failures.append(what)

W, DRIVE = lr.WORK, lr.WORK + '/drive-import'
SHOTS = os.environ.get('IMPORT_SHOTS', DRIVE)
def drive(*lines):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    end = time.time() + 20
    while time.time() < end and not os.path.exists(done): time.sleep(0.05)
    text = open(done).read().strip() if os.path.exists(done) else 'no answer'
    if text != 'ok': print('   driver:', text)
def window():
    try: return json.load(open(DRIVE + '/sheet.json'))
    except (OSError, ValueError): return {}
def wait_for(test, seconds=20):
    end = time.time() + seconds
    while time.time() < end and not test(): time.sleep(0.1)
    return test()
def button(text): return next((b for b in window().get('buttons', []) if b['text'] == text), {})
def press(text):
    r = button(text)['rect']; x, y = r[0] + r[2] // 2, r[1] + r[3] // 2
    drive('mouse view down %d %d' % (x, y), 'mouse view up %d %d' % (x, y), 'wait 300')
def forget():
    if os.path.exists(DRIVE + '/sheet.json'): os.remove(DRIVE + '/sheet.json')
def opened(*lines): forget(); drive(*lines, 'wait 300'); return window()
def shot(name): drive('shot %s/%s.png' % (SHOTS, name))
def studio(): return lr.get('/state')['studio']
def midi_clips(): return {t['member']: [c['name'] for c in t['clips']] for t in studio()['tracks'] if t.get('kind') == 'midi' and t['clips']}

os.makedirs(DRIVE, exist_ok=True); os.makedirs(SHOTS, exist_ok=True)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
song = W + '/Everlong.wav'; open(song, 'wb').write(wav(96000))
junk = W + '/Words.wav'; open(junk, 'wb').write(b'not a sound at all' * 100)
mid = W + '/Made up drums.mid'
events = b'\x00\x99\x24\x60\x83\x60\x89\x24\x00\x00\xff\x2f\x00'
open(mid, 'wb').write(b'MThd' + struct.pack('>IHHH', 6, 0, 1, 480) + b'MTrk' + struct.pack('>I', len(events)) + events)
p = Project(['Kick']); p.region(1, BAR1, p.file('K.wav'), 0, 48000, 'Kick')
logic = zipped(W + '/Demo.zip', members('Demo', p.data(), {'K.wav': wav(48000)}, {})) or W + '/Demo.zip'

lr.own_band(); lr.start(wait_for_kit=False); time.sleep(2.5)
try:
    drive('do tab studio', 'wait 400'); shot('empty-song')
    w = opened('do import', 'do import'); types = ('Audio', 'MIDI', 'Logic project')
    check('1. File > Import... with no file: one window, Audio first', w.get('sheet') == 'import' and w['type'] == 'audio' and w['file'] == '' and [button(t).get('on') for t in types] == [True, False, False], w)
    check('...Import can\'t be pressed yet, Choose... can', not button('Import')['enabled'] and button('Choose...')['enabled'])
    shot('audio-none'); press('MIDI'); w = window()
    check('6. MIDI with nobody who plays it: it says so', w['type'] == 'midi' and 'Nobody in the band plays MIDI yet' in w['problem'] and not button('Import')['enabled'], w)
    shot('midi-nobody'); press('Logic project'); w = window()
    check('...Logic project: nothing to ask, nothing wrong', w['type'] == 'logic' and w['problem'] == '' and not button('This song')['visible'], w)
    shot('logic-none'); press('Cancel')

    for kind in ('Drums', 'Keys'): lr.cmd(a='addMember', type=kind, wait=0.6)
    lr.studio('new', name='Tuesday jam', wait=1.0); lr.studio('addTrack', name='Mine', kind='audio', member=0, source='wet', wait=0.4)

    w = opened('do import ' + mid)
    check('2. a .mid in the window: the type is MIDI, someone is chosen to play it (%s), Import can be pressed' % w.get('player'), w.get('type') == 'midi' and w['file'] == 'Made up drums.mid' and w['player'] and button('Import')['enabled'], w)
    shot('midi'); press('Import'); wait_for(midi_clips)
    check('...Import: one clip, on one player\'s MIDI track', list(midi_clips().values()) == [['Made up drums']], midi_clips())

    w = opened('do drop ' + mid)
    check('3. a .mid dropped with two who play MIDI: the window asks', w.get('type') == 'midi' and w['file'] == 'Made up drums.mid', w)
    press('Audio'); w = window()
    check('...another type takes the file out', w['type'] == 'audio' and w['file'] == '' and not button('Import')['enabled'], w)
    drive('do drop ' + song, 'wait 300'); wait_for(lambda: window().get('read')); w = window()
    check('...a sound file dropped on the open window goes into it (%s)' % w.get('facts'), w['type'] == 'audio' and w['file'] == 'Everlong.wav' and '0:02' in w['facts'], w)
    check('4. the open song has something in it: where to put it is asked, New song first, named after the file', w['askWhere'] and w['newSong'] and w['name'] == 'Everlong' and button('Import')['enabled'], w)
    shot('audio'); press('Import'); wait_for(lambda: studio()['project'] == 'Everlong' and studio()['imports'])
    check('...Import: a new song with it in', studio()['project'] == 'Everlong' and len(studio()['imports']) == 1, studio()['project'])
    opened('do import ' + junk); wait_for(lambda: window().get('problem')); w = window()
    check('...a file that is no sound: why, and no Import', "Can't open Words.wav" in w['problem'] and not button('Import')['enabled'], w)
    shot('audio-refused'); press('Cancel')

    w = opened('do import ' + logic)
    check('5. a .zip is taken for a Logic project', w.get('type') == 'logic' and w['file'] == 'Demo.zip' and button('Import')['enabled'], w)
    shot('logic'); press('Import'); wait_for(lambda: studio()['project'] == 'Demo')
    check('...Import: a new song with its track', studio()['project'] == 'Demo' and [t['name'] for t in studio()['tracks'] if not t['master']] == ['Kick'], studio()['project'])
finally:
    lr.stop()
print('%d failed' % len(failures) if failures else 'all passed')
sys.exit(1 if failures else 0)
