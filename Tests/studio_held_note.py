# Studio: a note held by a MIDI track through a player's plugin, while levels are moved (the follow-up of the
# architect's review R2: docs/realtime-rules.md sections 3.6 and 6, docs/stage4-plan.md, the R2 row).
#
#   Every change to the song hands the audio thread a new snapshot, and a dragged fader is many a second. A player's
#   feed (MemberFeed::processBlock) used to end the notes its plugin was holding at every one of them and start none
#   again: a held chord was cut whenever anyone moved any fader. Now it ends them only when that player's own notes
#   changed (TrackPlan::notesMark, worked out in the Studio's rebuild by markNotes).
#
#   Held          One long note on a made-up MIDI track of a guitarist with Neural Amp Modeler (built in: no plugin
#                 of this Mac is loaded). While it is held: a level dragged on another track, on the MIDI track itself
#                 and on the Song master, the MIDI track's pan dragged, another track muted and unmuted, the MIDI
#                 track soloed and unsoloed (it stays heard). The plugin is handed the note-on, then nothing at all
#                 until the note's own note-off, at its own sample.
#   Mute          Muting the track while the note is held ends it there and then (note off, sustain let go, all
#                 notes off).
#   Solo          So does another track's solo, which silences it.
#   A MIDI edit   So does a change to the track's own notes (a second clip put on it), on the way that a level no
#                 longer takes: the notes are ended by name while the track goes on playing the plugin.
#
# What is looked at is the feed's own list of every MIDI message handed to the plugin, with its timeline sample
# (the test word midiLog). The amp makes no sound of a note; nothing is listened to. One silent test copy with a
# band of its own, made here; nothing of the real band is read (not its plugin list or its audio settings).
#   python3 Tests/studio_held_note.py
import os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-studio-held-note'
NAME = 'Neural Amp Modeler'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
# (as Tests/studio_take.py: a plugin list that is not empty and the note that Audio Units have been looked for, so the
#  copy looks for no plugin on this Mac when it starts. The one entry is no plugin at all.)
NO_PLUGINS = '''<?xml version="1.0" encoding="UTF-8"?>

<KNOWNPLUGINS>
  <PLUGIN name="No plugin (Tests/studio_held_note.py)" format="VST3" category="Fx" manufacturer="Tests" version="1"
          file="/nowhere/studio_held_note.vst3" uniqueId="1" isInstrument="0" fileTime="0" infoUpdateTime="0" numInputs="2"
          numOutputs="2" isShell="0" hasARAExtension="0" uid="1"/>
</KNOWNPLUGINS>
'''
NOTE, VEL = 60, 100
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def own_folder(path, session):
    shutil.rmtree(path, ignore_errors=True); os.makedirs(path)
    open(path + '/plugins.xml', 'w', encoding='utf-8').write(NO_PLUGINS)
    open(path + '/audio-units-scanned', 'w', encoding='utf-8').write('Audio Units have been looked for.')
    open(path + '/session.xml', 'w', encoding='utf-8').write(session)

def state():
    """the Studio's state once everything sent so far has been done (two of its ten-a-second refreshes later)"""
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def by_id(st, i): return next((t for t in st['tracks'] if t['id'] == i), None)
def named(st, name): return next((t for t in st['tracks'] if t['name'] == name), None)
def position(): return lr.get('/state')['studio']['position']
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}

def door(track, name, value, same=False, wait=0.02):
    """a track's level, pan, mute or solo through the one door (Arrange::setTrackMix), as a header or a strip would"""
    lr.studio('trackMix', track=track, name=name, value=value, same=same, wait=wait)

def drag(track, name, values):
    """as a fader or a pan knob is dragged: one step after another, all one gesture"""
    for i, v in enumerate(values): door(track, name, v, same=i > 0)

def held(G, on, off, during):
    """plays the song from the top and does `during` while the note is held. Returns where the timeline was just before
    and just after it (samples), and everything the player's plugin was handed in the pass: [(sample, status, d1, d2, from)]"""
    lr.studio('stop', wait=0.3); lr.studio('locate', pos=0, wait=0.3)
    lr.studio('midiLog', member=G, clear=True)
    lr.studio('play', wait=0.0)
    R = on[1]
    for _ in range(400):
        if position() >= on[0] + R // 2: break
        time.sleep(0.02)
    before = position(); during(); after = state()['position']
    for _ in range(1000):
        p = position()
        if p >= off + R // 2 or p < before: break
        time.sleep(0.02)
    lr.studio('stop', wait=0.5)
    f = lr.WORK + '/held-note-sent.txt'
    if os.path.exists(f): os.remove(f)
    lr.studio('midiLog', member=G, file=f, wait=0.4)
    sent = []
    for line in open(f):
        w = line.split()
        if len(w) == 5: sent.append((int(w[0]), int(w[1]), int(w[2]), int(w[3]), w[4]))
    return before, after, sent

def note_ons(sent): return [e for e in sent if e[1] & 0xf0 == 0x90 and e[2] == NOTE and e[3] > 0]
def note_offs(sent): return [e for e in sent if (e[1] & 0xf0 == 0x80 or (e[1] & 0xf0 == 0x90 and e[3] == 0)) and e[2] == NOTE]
def between(sent, a, b): return [e for e in sent if a < e[0] < b]
def seconds(samples, R): return '%.3f s' % (samples / R)

own_folder(lr.DATA, EMPTY)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False)
try:
    time.sleep(3)
    had = set(rigs()); lr.cmd(a='addMember', type='Guitar', wait=0.3)
    G = None
    for _ in range(40):
        new = [i for i in rigs() if i not in had]
        if new: G = new[0]; break
        time.sleep(0.25)
    check('a guitarist in a band of the check\'s own', G is not None, sorted(rigs()))
    lr.cmd(a='plugin', id=G, name=NAME, wait=0.4)
    for _ in range(240):
        r = rigs()[G]
        if (r.get('plugin') or '') == NAME and not r.get('loading'): break
        time.sleep(0.25)
    r = rigs()[G]
    check('their plugin is %s (built in), running, with no fault' % NAME, r.get('plugin') == NAME and not r.get('loading') and not r.get('error'), (r.get('plugin'), r.get('error')))
    lr.studio('signal', member=G, mode='silence', wait=0.2)   # (silence in place of the input: never the interface's own)
    lr.cmd(a='mute', id=G, on=True, wait=0.1)

    lr.studio('new', name='Held %d' % (time.time() % 100000), wait=1.0)
    lr.studio('countIn', bars=0)
    st = state()
    R = int(st.get('deviceRate') or 48000)
    ON, OFF = R * 3 // 2, R * 3 // 2 + R * 9          # the note: from 1.5 s, nine seconds long
    lr.studio('addTrack', name='Held notes', kind='midi', source='wet', member=G, wait=0.3)
    lr.studio('addTrack', name='Other', kind='audio', source='wet', member=0, wait=0.3)
    st = state()
    notes, other = named(st, 'Held notes'), named(st, 'Other')
    master = next((t for t in st['tracks'] if t['master']), None)
    check('the song has a MIDI track of the guitarist\'s, another track and its Song master',
          notes is not None and other is not None and master is not None and notes['kind'] == 'midi' and notes['member'] != '' and other['member'] == '',
          [(t['name'], t['kind'], t['member']) for t in st['tracks']])
    notes, other, master = notes['id'], other['id'], master['id']
    lr.studio('addMidiClip', track=notes, start=R, length=R * 10, notes=[dict(t=R // 2, len=OFF - ON, note=NOTE, vel=VEL)], wait=0.4)
    st = state()
    check('one clip on it with one note, held from %s to %s; the song plays at the device\'s rate (%d Hz)' % (seconds(ON, R), seconds(OFF, R), R),
          len(by_id(st, notes)['clips']) == 1 and by_id(st, notes)['clips'][0]['notes'] == 1 and int(st['sampleRate']) == R, (st['sampleRate'], by_id(st, notes)['clips']))
    lr.studio('resetCounters')

    # ---------------------------------------------------------------------------------------------------------
    say('--- levels and pans dragged, and mutes and solos that leave it heard, while the note is held')
    steps = [-0.5 * k for k in range(1, 25)]             # 24 steps down to -12 dB
    def moving():
        drag(other, 'gainDb', steps)                     # another track's level
        drag(notes, 'gainDb', steps)                     # its own level
        drag(master, 'gainDb', [v / 4 for v in steps])   # the Song master's
        drag(notes, 'pan', [k / 24 for k in range(1, 25)])   # its own pan
        door(other, 'mute', True, wait=0.1); door(other, 'mute', False, wait=0.1)   # another track muted and back
        door(notes, 'solo', True, wait=0.1); door(notes, 'solo', False, wait=0.1)   # itself soloed and back: it stays heard
    before, after, sent = held(G, (ON, R), OFF, moving)
    st = state()
    check('the levels and the pan arrived (other %.1f dB, the MIDI track %.1f dB and pan %.2f, the Song master %.1f dB)'
          % (by_id(st, other)['gainDb'], by_id(st, notes)['gainDb'], by_id(st, notes)['pan'], by_id(st, master)['gainDb']),
          abs(by_id(st, other)['gainDb'] + 12) < 1e-6 and abs(by_id(st, notes)['gainDb'] + 12) < 1e-6 and abs(by_id(st, notes)['pan'] - 1) < 1e-6
          and abs(by_id(st, master)['gainDb'] + 3) < 1e-6 and st['trackMix'] == 1)
    check('all of it while the note was held: from %s to %s of a note held from %s to %s (100 drag steps and 4 switches)'
          % (seconds(before, R), seconds(after, R), seconds(ON, R), seconds(OFF, R)), ON < before < after < OFF, (before, after))
    ons, offs = note_ons(sent), note_offs(sent)
    check('the plugin was handed the note once, at its own sample, from the track', len(ons) == 1 and ons[0][0] == ON and ons[0][3] == VEL and ons[0][4] == 'track', ons)
    inside = between(sent, ON, OFF)
    check('and nothing at all while it was held: no note off, no sustain let go, no "all notes off" (%d messages between)' % len(inside), inside == [], inside[:6])
    check('the note ended once, with its own note-off at its own sample', len(offs) == 1 and offs[0][0] == OFF and offs[0][4] == 'track', offs)
    say('   (the pass: %d messages handed to the plugin in all)' % len(sent))

    # put back for the passes that follow
    door(other, 'gainDb', 0.0); door(notes, 'gainDb', 0.0); door(master, 'gainDb', 0.0); door(notes, 'pan', 0.0, wait=0.2)

    # ---------------------------------------------------------------------------------------------------------
    def ended_there(what, before, after, sent):
        """the note was ended between `before` and `after` (give or take a fifth of a second: where the timeline is,
        is read ten times a second), well before its own end: note off, sustain let go and all notes off on its channel"""
        offs = note_offs(sent)
        lo, hi = before - R // 5, after + R // 5
        check('%s: the note is ended there and then, at %s (the change was made between %s and %s; its own end is at %s)'
              % (what, seconds(offs[0][0], R) if offs else 'never', seconds(before, R), seconds(after, R), seconds(OFF, R)),
              len(offs) >= 1 and lo <= offs[0][0] <= hi and offs[0][0] < OFF - R and offs[0][4] == 'track', offs)
        at = offs[0][0] if offs else -1
        same = [e for e in sent if e[0] == at]
        check('%s: with the sustain pedal let go and "all notes off" on its channel at the same sample' % what,
              any(e[1] == 0xb0 and e[2] == 64 and e[3] == 0 for e in same) and any(e[1] == 0xb0 and e[2] == 123 for e in same), same)
        check('%s: the note had begun at its own sample, once' % what, len(note_ons(sent)) == 1 and note_ons(sent)[0][0] == ON, note_ons(sent))
        return at

    say('--- muted while the note is held')
    def muting(): time.sleep(0.5); door(notes, 'mute', True, wait=0.1)
    before, after, sent = held(G, (ON, R), OFF, muting)
    ended_there('muted', before, after, sent)
    door(notes, 'mute', False, wait=0.2)

    say('--- silenced by another track\'s solo while the note is held')
    def soloing(): time.sleep(0.5); door(other, 'solo', True, wait=0.1)
    before, after, sent = held(G, (ON, R), OFF, soloing)
    ended_there('another track soloed', before, after, sent)
    door(other, 'solo', False, wait=0.2)

    say('--- its own notes changed while the note is held (a second clip put on the track)')
    def editing(): time.sleep(0.5); lr.studio('addMidiClip', track=notes, start=R * 14, length=R, notes=[dict(t=0, len=R // 4, note=NOTE + 7, vel=VEL)], wait=0.1)
    before, after, sent = held(G, (ON, R), OFF, editing)
    at = ended_there('a MIDI edit', before, after, sent)
    later = [e for e in sent if e[0] > at and e[4] == 'track']
    check('a MIDI edit: and the track goes on playing the plugin (the note\'s own note-off still comes, at its own sample)',
          any(e[0] == OFF and e[1] & 0xf0 == 0x80 and e[2] == NOTE for e in later), later[:6])

    st = state()
    check('no late block and no underrun in the whole of it (late blocks %s, underruns %s; slowest block %s us of a %s-sample block at %d Hz)'
          % (st['lateBlocks'], st['underruns'], st['slowestBlockMicros'], st.get('deviceBlock'), R), st['lateBlocks'] == 0 and st['underruns'] == 0)
finally:
    lr.stop()

print()
print('ALL PASS %d' % count[0] if not failures else '%d FAILED of %d:\n  ' % (len(failures), count[0]) + '\n  '.join(failures))
sys.exit(1 if failures else 0)
