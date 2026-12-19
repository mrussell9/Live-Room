# The screens of an audio track's own input (docs/track-inputs-plan.md step 5; Design/05-studio.md Revision T, mock-up
# Design/mockups/studio-track-inputs.html): the empty song with nobody in the band, + Track > Audio track, the header's
# INPUT 1 / FILES, Hear it, R by canRecord, NOT CONNECTED and ALSO NAME'S, the INPUT block's panel, the inspector's
# readings and Record take's words with nobody in the band.
#
# One silent test copy with its own data folder and a made-up band (Tests/lr.py own_band: nobody in it, no plugins),
# never the real app and nothing of the band's. The interface's first eight inputs are taken as there (pretendInputs) and
# a made-up sine stands in for input 1 (inputSignal), so a meter moves without anything plugged in; nothing is heard
# (the copy is muted) and nothing is recorded.
# Pictures at 1440 x 900 and 1240 x 760 go to Design/build/track-inputs/ to be looked at.
#   python3 Tests/studio_track_inputs.py
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = lr.REPO + '/Design/build/track-inputs'
DRIVE = lr.WORK + '/drive-track-inputs'
os.makedirs(SHOTS, exist_ok=True)
fails = []

def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def view():
    f = DRIVE + '/view.json'
    if os.path.exists(f): os.remove(f)
    run('dump ' + f); return json.load(open(f))
def frame(): return view().get('frame') or {}
def fxpanel():
    f = DRIVE + '/fx.json'
    if os.path.exists(f): os.remove(f)
    run('do effects dump ' + f); return json.load(open(f))
def studio(): return lr.get('/state')['studio']
def track(name): return next((t for t in studio()['tracks'] if t['name'] == name), None)
def header(name):
    return next((h for h in (frame().get('headerList') or {}).get('headers', []) if h.get('name') == name), None)
def press(rect):
    x, y = rect[0] + rect[2] // 2, rect[1] + rect[3] // 2
    run('mouse view down %d %d' % (x, y), 'mouse view up %d %d' % (x, y), 'wait 600')
def press_box(b):   # a header's button: {x, y, w, h} in the header list's coordinates
    x, y = b['x'] + b['w'] // 2, b['y'] + b['h'] // 2
    run('mouse headers down %d %d' % (x, y), 'mouse headers up %d %d' % (x, y), 'wait 500')
def shot(name, w, h):
    run('size %d %d' % (w, h), 'wait 900', 'shot %s/%s-%dx%d.png' % (SHOTS, name, w, h))
def inspector_words():
    ins = frame().get('inspectorShell') or {}
    return [(l['left'], l['right']) for l in ins.get('lines', []) if l.get('shown')]

lr.own_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ['LIVEROOM_PLUGIN_PLACEHOLDER'] = '1'
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    lr.studio('pretendInputs', count=8, wait=0.3)
    lr.studio('new', name='Inputs %d' % (time.time() % 100000), wait=1.0)
    run('do tab studio', 'size 1440 900', 'wait 1000')

    say('== 1. the empty song with nobody in the band (T1)')
    e = frame().get('emptyShell') or {}
    say('   %s' % {k: e.get(k) for k in ('title', 'sentence', 'ways', 'buttonShown', 'newTrack', 'plan')})
    check('NOBODY IN THE BAND YET and its line', e.get('nobody') and e.get('title') == 'Nobody in the band yet'
          and e.get('sentence') == 'Record on a track of your own now, or add the band first.', (e.get('title'), e.get('sentence')))
    check('two ways in: On your own (New track) and With the band (Go to Stage)', e.get('ways') == ['On your own', 'With the band']
          and e.get('newAudioTrackRect') and e.get('goStageRect') and not e.get('buttonShown'), e)
    check('the click and count-in are there for a first take', e.get('clickRect') is not None and e.get('countInRect') is not None)
    st = studio()
    check('Record take names no target with nobody in the band', st['recordTarget']['words'] == '' and st['recordTarget']['band'], st['recordTarget'])
    lr.studio('recordTake', wait=0.4)
    st = studio()
    check('Record take refuses with the next step (T1): %r' % st.get('notice'), not st['recording']
          and st.get('notice') == 'Nothing to record yet: add a track (+ Track) or add the band on the Stage.', st.get('notice'))
    lr.studio('clearMessage')
    shot('nobody', 1440, 900)
    shot('nobody', 1240, 760)
    run('size 1440 900', 'wait 800')

    say('== 2. New track: Audio 1 on Input 1, armed, its INPUT open below (T1, T4)')
    press((frame().get('emptyShell') or {}).get('newAudioTrackRect'))
    time.sleep(0.8)
    t = track('Audio 1')
    check('Audio 1 is made on Input 1 and armed', t is not None and t['input'] == 0 and t['armed'] and t['canRecord'], t)
    check('it is heard (Hear it left to itself, armed)', t is not None and t['inputHeard'] and t.get('monitor') in (None, '', 'auto', 'automatic'), t and (t['inputHeard'], t.get('monitor')))
    p = fxpanel()
    i = p.get('input') or {}
    check('the lower zone shows its INPUT block', p.get('open') and p.get('state') == 'input' and p.get('inputShown'), (p.get('open'), p.get('state')))
    say('   panel: %s' % {k: i.get(k) for k in ('chooser', 'hear', 'hearLine', 'outputLine', 'howlLine', 'takeLine', 'takeShown')})
    socks = i.get('sockets') or []
    check('eight sockets, Input 1 its own (AUDIO 1), the others FREE', len(socks) == 8 and socks[0]['mine'] and socks[0]['label'] == 'Audio 1'
          and all(s['label'] == 'Free' for s in socks[1:]), [(s['input'], s['label'], s['mine']) for s in socks])
    check('COMES IN ON reads Input 1, mono', i.get('chooser') == 'Input 1' and not i.get('stereo'))
    check('HEAR IT: When armed, "You hear it now: its record button is lit."', i.get('hear') == 'whenArmed' and i.get('hearLine') == 'You hear it now: its record button is lit.', i.get('hearLine'))
    check('nobody in the band: played from Outputs 1-2, and the howl caution', i.get('outputLine') == "Played from Outputs 1-2, the interface's main outputs."
          and i.get('howlLine', '').startswith('A microphone near speakers can howl'), (i.get('outputLine'), i.get('howlLine')))
    check('TAKE at 1440: "No takes yet."', i.get('takeShown') and i.get('takeLine') == 'No takes yet.', (i.get('takeShown'), i.get('takeLine')))
    status = view().get('status', '')
    check('the help line says what to do next: %r' % status, status.startswith('Audio 1 records Input 1: its record button is lit.'), status)
    check('...with the first-time howl caution', 'A microphone near speakers can howl' in status, status)
    h = header('Audio 1')
    check('its header: Hear it lit (heard), R lit', h and h['hear']['visible'] and h['hear']['label'] == 'heard' and h['R']['on'] and h['R']['enabled'], h and (h['hear'], h['R']))
    check('Record take now names it: "1 track"', studio()['recordTarget']['words'] == '1 track', studio()['recordTarget'])

    # a made-up sine on Input 1: its meter moves, in the panel and on its socket
    lr.studio('inputSignal', input=0, mode='sine', level=0.2, frequency=220, wait=1.5)
    i = fxpanel().get('input') or {}
    check('the meter moves: LOUDEST near -14 dB (a sine at 0.2)', -16.0 < i.get('loudest', -100) < -12.0, i.get('loudest'))
    check('its socket meter moves too', (i.get('sockets') or [{}])[0].get('level', 0) > 0.5, (i.get('sockets') or [{}])[0].get('level'))
    shot('added', 1440, 900)
    shot('added', 1240, 760)
    i = fxpanel().get('input') or {}
    check('at 1240 the TAKE card goes (three cards)', not i.get('takeShown'), i.get('cards'))
    run('size 1440 900', 'wait 800')

    say('== 3. Hear it: the header and the panel are one value (T3, T4)')
    h = header('Audio 1')
    press_box(h['hear']['rect'])
    t = track('Audio 1'); h = header('Audio 1')
    check('a click while heard: Never, at once', t['monitor'] == 'off' and not t['inputHeard'] and h['hear']['label'] == 'never', (t['monitor'], t['inputHeard'], h['hear']['label']))
    i = fxpanel().get('input') or {}
    check('the panel follows: NEVER chosen, "Not heard: Never is chosen."', i.get('hear') == 'never' and i.get('hearLine') == 'Not heard: Never is chosen.', (i.get('hear'), i.get('hearLine')))
    press_box(h['hear']['rect'])
    t = track('Audio 1')
    check('a click on Never: Always', t['monitor'] == 'on' and t['inputHeard'], (t['monitor'], t['inputHeard']))
    run('do effects input hear whenArmed', 'wait 400')
    check('WHEN ARMED in the panel puts it back', track('Audio 1')['monitor'] in ('', 'auto', 'automatic', None), track('Audio 1')['monitor'])

    say('== 4. Comes in on: a socket, a stereo pair, "Sound is coming in on Input 3" (T4, T12 answer 3)')
    run('do effects input socket 2', 'wait 400')
    t = track('Audio 1')
    check('a click on socket 3: Input 3, still armed', t['input'] == 2 and t['armed'], (t['input'], t['armed']))
    status = view().get('status', '')
    check('the help line follows the input: %r' % status, status.startswith('Audio 1 comes in on Input 3 now.'), status)
    run('do effects input pair', 'wait 400')
    t = track('Audio 1')
    check('STEREO PAIR: Inputs 3-4', t['input'] == 2 and t['inputRight'] == 3, (t['input'], t['inputRight']))
    run('do effects input mono', 'wait 400')
    check('MONO: Input 3 alone', track('Audio 1')['inputRight'] in (-1, None), track('Audio 1')['inputRight'])
    time.sleep(3.0)   # (the sine is on Input 1, this track on Input 3: the panel offers to record it instead)
    i = fxpanel().get('input') or {}
    check('"Sound is coming in on Input 1." while Input 3 is silent', i.get('instead') == 'Sound is coming in on Input 1.', i.get('instead'))
    shot('instead', 1440, 900)
    run('do effects input socket 0', 'wait 400')
    check('back on Input 1', track('Audio 1')['input'] == 0)
    lr.studio('inputSignal', input=0, mode='off', wait=0.3)

    say('== 5. the + Track menu\'s rows (T2): a track for files, a second on the same input')
    lr.studio('addAudioTrack', name='Loops', left=-1, wait=0.6)
    lr.studio('addAudioTrack', name='Idea', left=0, wait=0.6)
    h = header('Loops'); t = track('Loops')
    check('Loops: no input, R grey, no Hear it', t and t['input'] in (-1, None) and h and not h['R']['enabled'] and not h['hear']['visible'], h and (h['R'], h['hear']))
    check('...its R says why', h and 'has no input, so it cannot record' in h['R']['help'], h and h['R']['help'])
    run('do effects inputblock', 'wait 300')
    run('mouse view down 5 5', 'mouse view up 5 5')

    say('== 6. NOT CONNECTED (T3, T4)')
    lr.studio('trackInput', track=track('Idea')['id'], left=8, wait=0.5)
    t = track('Idea'); h = header('Idea')
    check('Idea on Input 9: not recordable, not armed, not heard', not t['canRecord'] and not t['armed'] and not t['inputHeard'], t)
    check('its header: NOT CONNECTED, R grey', h and h['status'] == 'Not connected' and not h['R']['enabled'], h and (h['status'], h['R']))
    run('do effects open %d 0' % t['id'], 'do effects inputblock', 'wait 600')
    i = fxpanel().get('input') or {}
    check('its panel: missing, "Input 9 is not on this interface"', i.get('missing') and i.get('problem') == 'Input 9 is not on this interface', (i.get('missing'), i.get('problem')))
    check('...Hear it: "Not heard: Input 9 is not on this interface."', i.get('hearLine') == 'Not heard: Input 9 is not on this interface.', i.get('hearLine'))
    shot('missing', 1440, 900)

    say('== 7. Record take with nobody armed, and the inspector (T6)')
    lr.studio('armTrack', track=track('Audio 1')['id'], on=False, wait=0.3)
    lr.studio('recordTake', wait=0.4)
    st = studio()
    check('Record take names the track to arm: %r' % st.get('notice'), not st['recording']
          and st.get('notice') == "Nothing to record yet: turn on Audio 1's record button (R), or add the band on the Stage.", st.get('notice'))
    lr.studio('clearMessage')
    run('do panel inspector on', 'wait 300')
    a1 = track('Audio 1')['id']
    run('do effects open %d 0' % a1, 'do effects inputblock', 'wait 600')
    words = inspector_words()
    say('   inspector: %s' % words)
    check('the plate: "An audio track of its own. It records Input 1."', ('An audio track of its own. It records Input 1.', '') in words or any(l == 'An audio track of its own. It records Input 1.' for l, _ in words), words)
    check('Input, Hear it and Kept readings', ('Input', 'Input 1 · mono') in words and any(l == 'Hear it' for l, _ in words) and ('Kept', 'As it comes in') in words, words)
    shot('inspector', 1440, 900)
    shot('inspector', 1240, 760)
    run('do panel inspector off', 'size 1440 900', 'wait 600')

    say('== 8. R on and off on the header; a take of Audio 1 and what Stop says (T7)')
    press_box(header('Audio 1')['R']['rect'])
    check('R on: armed', track('Audio 1')['armed'])
    press_box(header('Audio 1')['R']['rect'])
    status = view().get('status', '')
    check('R off says so: %r' % status, not track('Audio 1')['armed']
          and status == "Audio 1's record button is off: Record take leaves it out, and Input 1 is not heard now.", status)
    shot('r-off', 1440, 900)
    press_box(header('Audio 1')['R']['rect'])
    lr.studio('inputSignal', input=0, mode='sine', level=0.2, frequency=220, wait=0.3)
    lr.studio('recordTake', wait=2.5)
    check('a take of Audio 1 is recording', studio()['recording'], studio().get('notice'))
    lr.studio('stop', wait=1.5)
    status = view().get('status', '')
    check('after Stop: %r' % status, status == 'Take 1 recorded on Audio 1. Space plays it back. R records another.', status)
    shot('after-take', 1440, 900)
    lr.studio('inputSignal', input=0, mode='off', wait=0.2)
finally:
    lr.stop()

print('\n%d failed' % len(fails) if fails else '\nall passed')
sys.exit(1 if fails else 0)
