# The Studio's sheets (step V10 of docs/stage4-plan.md; Design/06-studio-lower.md section 6): Export with only what is
# built, the name dialog and the confirm dialog, as flat panels with a 1 px line.
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's session
# is read, only its plugin list and audio device, as lr.fixture_band does). In a new song:
#   - Export with nothing on the timeline: "There is nothing on the timeline to export yet", Export disabled;
#   - with one track holding a made-up tone: Make (the stereo mix, always; a file for each track), Range (Whole song,
#     Loop range disabled with no loop, "Bar 1.1 to ... long"), Save in (Studio::exportsFolder: Music > Live Room > the song; a test copy's <data>/Recordings/<song>), Cancel and Export;
#   - ticking "A file for each track" and pressing Export writes the mix and the track's file: the done state says so,
#     with Show in Finder, Export again and Done, and the files are in the folder;
#   - the name dialog (and refused), the confirm dialog and each state of Export drawn off screen
#     (LIVEROOM_SHEET_GALLERY), since the driver cannot open the dialogs.
# Pictures (the live sheet at 1440 x 900 and 1240 x 660, and the off-screen ones) go to Design/build/stage4/ to be
# looked at. Not checked: Return and Escape on a sheet (the driver's keys go to the view), Choose..., Stop part way.
#   python3 Tests/studio_sheets.py
import json, math, os, shutil, struct, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = lr.REPO + '/Design/build/stage4'
GALLERY = SHOTS + '/sheets'
DRIVE = lr.WORK + '/drive-sheets'
os.makedirs(SHOTS, exist_ok=True)
shutil.rmtree(GALLERY, ignore_errors=True)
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
def sheet():
    time.sleep(0.3)
    f = DRIVE + '/sheet.json'
    return json.load(open(f)) if os.path.exists(f) else {}
def button(s, text): return next((b for b in s.get('buttons', []) if b['text'] == text), {})
def press(b):
    r = b['rect']; x, y = r[0] + r[2] // 2, r[1] + r[3] // 2
    run('mouse view down %d %d' % (x, y), 'mouse view up %d %d' % (x, y))
def open_export():
    if os.path.exists(DRIVE + '/sheet.json'): os.remove(DRIVE + '/sheet.json')
    run('do export', 'wait 500')
    return sheet()

lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ['LIVEROOM_SHEET_GALLERY'] = GALLERY
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    lr.studio('new', name='Sheets %d' % (time.time() % 100000), wait=1.0)
    run('do tab studio', 'wait 600')

    # --- nothing on the timeline
    s = open_export()
    say('   export (empty song): %s' % {k: s.get(k) for k in ('state', 'range')})
    check('the view shows a sheet', frame().get('sheet') is True)
    check('nothing to export: it says so and Export is disabled',
          s.get('state') == 'nothing to export' and s.get('range') == 'There is nothing on the timeline to export yet' and button(s, 'Export').get('enabled') is False, s.get('state'))
    run('shot %s/sheet-export-empty-1440.png' % SHOTS, 'do close', 'wait 300')

    # --- one track with a made-up tone
    tone = lr.WORK + '/sheets-tone.wav'
    w = wave.open(tone, 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(lr.SR)
    w.writeframes(b''.join(struct.pack('<h', int(3000 * math.sin(2 * math.pi * 220 * i / lr.SR))) for i in range(lr.SR * 4))); w.close()
    lr.studio('addTrack', name='Tone', kind='audio', source='wet', wait=0.3)
    t = next(t for t in lr.get('/state')['studio']['tracks'] if t['name'] == 'Tone')
    lr.studio('addClip', track=t['id'], file=tone, start=0, length=lr.SR * 4, offset=0, wait=0.5)

    s = open_export()
    say('   export: %s' % {k: s.get(k) for k in ('state', 'range', 'folder')})
    check('setting up: "Bar 1.1 to ... long"', s.get('state') == 'setting up' and s.get('range', '').startswith('Bar 1.1 to ') and s.get('range', '').endswith(' long'), s.get('range'))
    check('Make: the stereo mix, ticked and always made; a file for each track, not ticked',
          button(s, 'The stereo mix').get('on') is True and button(s, 'A file for each track').get('on') is False)
    check('Range: Whole song chosen; Loop range disabled with no loop',
          button(s, 'Whole song').get('on') is True and button(s, 'Loop range').get('enabled') is False)
    check('Save in: the Studio\'s exports folder (a test copy\'s Recordings/<song>), not an Exports folder inside the song',
          '/Recordings/' in s.get('folder', '') and not s.get('folder', '').endswith('/Exports'), s.get('folder'))
    check('Cancel and Export, Export enabled; no Show in Finder yet',
          button(s, 'Cancel').get('visible') and button(s, 'Export').get('enabled') is True and button(s, 'Show in Finder').get('visible') is False)
    check('only what is built: no file type, normalise, tail or name controls',
          not any(k in json.dumps(s) for k in ('Normalise', 'bit', 'Tail', 'WAV')))
    run('shot %s/sheet-export-1440.png' % SHOTS)
    run('size 1240 660', 'wait 600')
    s = sheet()
    b = [int(v) for v in s.get('bounds', '0 0 0 0').split()]
    check('at 1240 x 660 the sheet fits in the window (%s)' % s.get('bounds'), b[2] > 0 and b[0] > 0 and b[1] > 0 and b[0] + b[2] <= 1240 and b[1] + b[3] <= 660)
    run('shot %s/sheet-export-1240.png' % SHOTS)
    run('size 1440 900', 'wait 600')

    # --- export the mix and a file for the track
    s = sheet()
    press(button(s, 'A file for each track'))
    s = sheet()
    check('ticking "A file for each track"', button(s, 'A file for each track').get('on') is True)
    press(button(s, 'Export'))
    for _ in range(120):
        s = sheet()
        if s.get('state') in ('done', 'failed'): break
        time.sleep(0.25)
    say('   after Export: %s' % {k: s.get(k) for k in ('state', 'result')})
    r = s.get('result') or ''
    check('done: "Saved <the mix>.wav in <the folder, in words>, with 1 track."', s.get('state') == 'done' and r.startswith('Saved ') and '.wav in ' in r
          and r.endswith(', with 1 track.') and '/' not in r, r)
    check('...into the Studio\'s exports folder, not an "Exports" folder inside the song', not s.get('folder', '').rstrip('/').endswith('/Exports'), s.get('folder'))
    check('done: Show in Finder, Export again, Done',
          button(s, 'Show in Finder').get('visible') is True and button(s, 'Export again').get('visible') is True and button(s, 'Done').get('visible') is True)
    wavs = [f for f in os.listdir(s.get('folder', '/nowhere')) if f.endswith('.wav')] if os.path.isdir(s.get('folder', '')) else []
    check('the folder holds the mix and the track\'s file (%d files)' % len(wavs), len(wavs) >= 2, wavs)
    run('shot %s/sheet-export-done-1440.png' % SHOTS)
    press(button(s, 'Done'))
    run('wait 400')
    check('Done closes the sheet', frame().get('sheet') is False)

    # --- the off-screen pictures
    pictures = json.load(open(GALLERY + '/sheets.json')) if os.path.exists(GALLERY + '/sheets.json') else []
    check('the off-screen pictures of every sheet and state', set(pictures) >= {'export-setting-up', 'export-exporting', 'export-done', 'export-failed', 'name', 'name-refused', 'confirm'}
          and all(os.path.exists('%s/%s.png' % (GALLERY, p)) for p in pictures), pictures)
finally:
    lr.stop()

say('%d checks, %d failed' % (count[0], len(failures)))
for f in failures: say('  FAIL ' + f)
sys.exit(1 if failures else 0)
