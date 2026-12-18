# The Studio's empty song (step V10 of docs/stage4-plan.md; Design/05-studio.md section 14, frames i and j; the
# pictures Design/previews/stage4/empty-1440.png and empty-1240.png).
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's session
# is read, only its plugin list and audio device, as lr.fixture_band does). Every instrument but Lee's microphone is
# given an input, so a band take would leave Lee out. Then, in a new song:
#   - the middle says "Nothing recorded in this song yet", one sentence, and one button with the words
#     recordTakeWords gives ("Record take · Band": the toolbar's button uses the same function);
#   - "Will record:" lists everyone recordTarget() does not leave out; the orange "N left out" sign with each one's
#     reason ("Lee's vocals: no input chosen") and Choose on the Stage;
#   - "Click on · 1 bar count-in · 120 bpm · Space stops", and it follows the click and count-in when they change;
#   - New track... is not there before the first take; "Not saved yet: your first take saves the song.";
#   - pressing the button records a band take through Studio::recordTake(), the empty song gives way to its tracks;
#   - with every track removed again the song is saved, and New track... is there.
# Its description is the frame's emptyShell (StudioEmpty::describe). Pictures at 1440 x 900 and 1240 x 660 go to Design/build/stage4/ to be looked at.
# Not checked here: the room with no one in it (the fixture has a band), and what Choose on the Stage opens.
#   python3 Tests/studio_empty.py
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = lr.REPO + '/Design/build/stage4'
DRIVE = lr.WORK + '/drive-empty'
os.makedirs(SHOTS, exist_ok=True)
DOT = ' · '
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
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

def frame():
    f = DRIVE + '/view.json'
    if os.path.exists(f): os.remove(f)
    run('dump ' + f); return json.load(open(f)).get('frame') or {}
def empty():
    time.sleep(0.4)   # (it looks itself again four times a second)
    return frame().get('emptyShell') or {}
def studio(): return lr.get('/state')['studio']
def press(rect):
    x, y = rect[0] + rect[2] // 2, rect[1] + rect[3] // 2
    run('mouse view down %d %d' % (x, y), 'mouse view up %d %d' % (x, y))

lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    band = {m['name']: m['id'] for m in lr.get('/state')['members']}
    check('the made-up band is in the copy', {'Mason', 'Yash', 'John', 'Lee'} <= set(band), sorted(band))
    for i, name in enumerate(n for n in band if n != 'Lee'):
        lr.cmd(a='input', id=band[name], ch=i, wait=0.15)
    lr.studio('new', name='Empty %d' % (time.time() % 100000), wait=1.0)
    lr.studio('countIn', bars=1)
    lr.studio('click', on=True, wait=0.3)
    run('do tab studio', 'wait 800')

    e = empty()
    say('   empty: %s' % {k: e.get(k) for k in ('title', 'button', 'willRecord', 'leftOut', 'reasons', 'plan', 'newTrack', 'saved')})
    check('the view shows the empty song', frame().get('empty') is True and e.get('visible') is True)
    check('"Record take" and its line (Revision S1)',
          e.get('title') == 'Record take' and e.get('sentence') == 'The whole band, in one press.', (e.get('title'), e.get('sentence')))
    check('one button: "Record take · Band"', e.get('button') == 'Record take' + DOT + 'Band' and e.get('buttonShown') is True, e.get('button'))
    will = e.get('willRecord') or []
    check('"Will record:" lists the players with an input (Mason, Yash, John...)',
          any(w.startswith('Mason' + DOT) for w in will) and any(w.startswith('Yash' + DOT) for w in will) and any(w.startswith('John' + DOT) for w in will), will)
    check('Lee is not among them', not any(w.startswith('Lee' + DOT) for w in will), will)
    reasons = e.get('reasons') or []
    check('the sign says how many are left out, one reason each (%s)' % e.get('leftOut'),
          e.get('leftOut') == '%d not recorded' % len(reasons) and len(reasons) >= 1, (e.get('leftOut'), reasons))
    check('Lee\'s reason: "Lee\'s ...: no input chosen"', any(r.startswith("Lee's ") and r.endswith(': no input chosen') for r in reasons), reasons)
    cards = e.get('cards') or []
    lee = [c for c in cards if c['player'] == 'Lee']
    check('a card per instrument; Lee\'s says why and offers "Fix on the Stage"', len(cards) >= 4 and lee and lee[0]['why'] and lee[0]['fixRect'], [(c['player'], c['instrument'], c['why'], c['kept']) for c in cards])
    check('a card that records says what is kept ("Wet · Dry" or "Wet · MIDI")', all(c['kept'] in ('Wet' + DOT + 'Dry', 'Wet' + DOT + 'MIDI') for c in cards if not c['why']), [c['kept'] for c in cards])
    check('the click and the count-in are under the cards', e.get('clickRect') and e.get('countInRect') and e.get('countIn') == '1 bar', (e.get('clickRect'), e.get('countIn')))
    check('"Click on · 1 bar count-in · 120 bpm · Space stops"', e.get('plan') == DOT.join(['Click on', '1 bar count-in', '120 bpm', 'Space stops']), e.get('plan'))
    check('+ Track from the start (Revision S1), nothing recorded yet', e.get('newTrack') is True and e.get('recorded') is False)
    check('"Not saved yet: your first take saves the song." exactly while the song has no folder',
          e.get('notSavedWords') == ('' if e.get('saved') else 'Not saved yet: your first take saves the song.'))
    run('shot %s/empty-1440.png' % SHOTS)

    # it follows the click and count-in
    lr.studio('click', on=False); lr.studio('countIn', bars=0, wait=0.3)
    e = empty()
    check('click off, no count-in: "Click off · No count-in · 120 bpm · Space stops"', e.get('plan') == DOT.join(['Click off', 'No count-in', '120 bpm', 'Space stops']), e.get('plan'))
    lr.studio('click', on=True); lr.studio('countIn', bars=1, wait=0.3)

    # the smallest window the Studio is made for
    run('size 1240 660', 'wait 800')
    e = empty()
    f = frame()
    lanes = f.get('lanes') or {}
    inside = lambda r: r and lanes and r[0] >= 0 and r[0] + r[2] <= 1240 and r[1] + r[3] <= 660
    fixes = [c['fixRect'] for c in (e.get('cards') or []) if c.get('fixRect')]
    check('at 1240 x 660 the button and every "Fix on the Stage" are inside the window', inside(e.get('recordRect')) and fixes and all(inside(r) for r in fixes), (e.get('recordRect'), fixes, lanes))
    run('shot %s/empty-1240.png' % SHOTS)
    run('size 1440 900', 'wait 800')

    # the button records a band take (Studio::recordTake)
    e = empty()
    before = len(studio()['bandTakes'])
    press(e['recordRect'])
    time.sleep(0.6)
    check('pressing it starts a take (count-in included)', studio()['recording'] or studio().get('countingIn'), studio().get('message'))
    time.sleep(3.0)   # (one bar of count-in at 120 bpm, then a little recording)
    lr.studio('stop', wait=1.5)
    check('a band take was recorded', len(studio()['bandTakes']) == before + 1, studio().get('message'))
    check('the empty song gave way to its tracks', frame().get('empty') is False)

    # every track removed again: the song is saved now, and New track... is there
    for t in reversed(studio()['tracks']):
        lr.studio('removeTrack', track=t['id'], wait=0.15)
    run('wait 600')
    e = empty()
    check('with no tracks again the empty song is back, saved, with New track...',
          frame().get('empty') is True and e.get('recorded') is True and e.get('newTrack') is True and e.get('newTrackRect'), {k: e.get(k) for k in ('recorded', 'newTrack')})
    run('shot %s/empty-after-take-1440.png' % SHOTS)
finally:
    lr.stop()

say('%d checks, %d failed' % (count[0], len(failures)))
for f in failures: say('  FAIL ' + f)
sys.exit(1 if failures else 0)
