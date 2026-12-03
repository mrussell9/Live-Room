# An instrument played over MIDI can be given one MIDI device to listen to (the bottom bar's Input menu, under
# MIDI), or every device, or none (as it comes). Measured: a kick from a made-up device is heard, or is not, in the main mix.
# The devices here are names only (a test command sends "a note from the device called X"); no real device is used.
# Run: python3 Tests/midi_input.py
import lr, sys, time, math
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)

def heard(device, note=36):
    """the level (dB) of the main mix over the second after a note arrives from that device"""
    f = lr.WORK + '/midi_input.wav'
    studio('locate', pos=0); studio('capture', seconds=3.0); studio('play'); time.sleep(0.5)
    cmd(a='midiFrom', device=device, note=note, vel=110); time.sleep(1.6)
    studio('stop', wait=0.4); studio('capture', file=f, wait=0.6)
    L = readwav(f)[0]
    return round(10 * math.log10(sum(x * x for x in L) / max(1, len(L)) + 1e-12), 1)
def loud(db): return db > -60
def away(): return [r['midiInputAway'] for m in get('/state')['members'] for r in m['rig'] if r['id'] == lr.DRUMS][0]
def chosen(): return [r['midiInput'] for m in get('/state')['members'] for r in m['rig'] if r['id'] == lr.DRUMS][0]

fresh_band()
try:
    start()
    print('as it comes: no device plays the drums')
    check('nothing chosen', chosen() == '', chosen())
    check('and nothing is being waited for', away() is False, away())
    a, b = heard('Kit A'), heard('Keys B')
    check('a kick from a device is not heard', not loud(a), a); check('nor from another', not loud(b), b)

    print('every device')
    cmd(a='midiInput', id=lr.DRUMS, device='*', wait=0.3)
    a, b = heard('Kit A'), heard('Keys B')
    check('a kick from one device is heard', loud(a), a); check('and from another', loud(b), b)

    print('the drums are given Kit A alone')
    cmd(a='midiInput', id=lr.DRUMS, device='Kit A', wait=0.3)
    check('it is the one chosen', chosen() == 'Kit A', chosen())
    check('it is not connected (a made-up name), so the bar shows no device while it stays chosen', away() is True, away())
    a, b = heard('Kit A'), heard('Keys B')
    check('Kit A plays them', loud(a), a); check('Keys B does not', not loud(b), b)
    a = heard('Kit A')
    check('Kit A still does, after the other was turned away', loud(a), a)

    print('stopped and started again')
    stop(); time.sleep(0.5)
    check('the choice is in the saved band', 'midiInput="Kit A"' in session_text())
    start()
    check('still chosen', chosen() == 'Kit A', chosen())
    a, b = heard('Kit A'), heard('Keys B')
    check('Kit A plays them', loud(a), a); check('Keys B does not', not loud(b), b)

    print('back to every device, which is kept too')
    cmd(a='midiInput', id=lr.DRUMS, device='*', wait=0.3)
    a, b = heard('Kit A'), heard('Keys B')
    check('both play them again', loud(a) and loud(b), (a, b))
    stop(); time.sleep(0.5)
    check('it is in the saved band', 'midiInput="*"' in session_text())
    start()
    a = heard('Keys B')
    check('and still so after starting again', chosen() == '*' and loud(a), (chosen(), a))

    print('back to none')
    cmd(a='midiInput', id=lr.DRUMS, device='', wait=0.3)
    a = heard('Kit A')
    check('no device plays them', not loud(a), a)
    stop(); time.sleep(0.5)
    check('and nothing is kept in the saved band', 'midiInput=' not in session_text())
finally:
    stop()
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
