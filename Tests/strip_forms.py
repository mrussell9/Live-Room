# The Studio's forms of the shared channel strip (docs/stage4-plan.md step UX0; Design/06-studio-lower.md 2.2 to 2.5,
# Design/05-studio.md 4.2): the Song mixer's signed scale and "dB" / "peak" captions, sends with their bright edge, the pan
# without the state note, a doubled pan, the folder strip, the line under a folder's tracks, and the header's level
# (LevelFader) in its states, a level above +12 included (K7). The copy draws them off screen once when started with
# LIVEROOM_STRIP_GALLERY (ChannelStrip.cpp, writeStripGallery) and writes a picture and a report; this checks the report
# and leaves the picture to be looked at.
#   python3 Tests/strip_forms.py
# Silent test copy with its own data folder and a made-up band (Tests/fixtures/stage_old_session.xml); never the real app.
# Picture: Design/build/stage4/strip-forms.png.
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

OUT = lr.REPO + '/Design/build/stage4'
GALLERY = lr.WORK + '/strip-gallery'
INF = '∞'

passed = failed = 0
def check(what, ok, detail=''):
    global passed, failed
    if ok: passed += 1
    else: failed += 1; print('FAIL', what, detail)

shutil.rmtree(GALLERY, ignore_errors=True)
os.makedirs(OUT, exist_ok=True)
os.environ['LIVEROOM_STRIP_GALLERY'] = GALLERY
os.environ.pop('LIVEROOM_STUDIO_TEST', None)
lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml')
lr.start(wait_for_kit=False)

report = None
for _ in range(60):
    f = GALLERY + '/strip-forms.json'
    if os.path.exists(f) and os.path.exists(GALLERY + '/strip-forms.png'):
        time.sleep(0.3); report = json.load(open(f)); break
    time.sleep(0.5)
lr.stop()
check('the copy wrote its report', report is not None)
if report is None: print('FAILED (no report)'); sys.exit(1)
shutil.copy(GALLERY + '/strip-forms.png', OUT + '/strip-forms.png')

t, plain, d = report['track'], report['plain'], report['doubled']
fo, fc, ins, m = report['folderOpen'], report['folderClosed'], report['inside'], report['master']
fd = report['faders']

# the scale
check('signed scale', report['scaleSigned'] == '+12 +6 0 -6 -' + INF, report['scaleSigned'])
check('unsigned scale as before', report['scaleUnsigned'] == '12 6 ' + INF, report['scaleUnsigned'])

# the Song mixer's track strip against the same strip with every new form off
check('no state note in the Song mixer', t['noteHeight'] == 0 and plain['noteHeight'] == 30, (t['noteHeight'], plain['noteHeight']))
check('pan read as on the Mixes tab', t['panShown'] == 'R30' and plain['panShown'] == 'R30', (t['panShown'], plain['panShown']))
# same height: the captions take 12 px from the fader, the note's 30 px go back to it
check('fader gets the note row back, less the captions', t['faderHeight'] - plain['faderHeight'] == 30 - 12, (t['faderHeight'], plain['faderHeight']))
check('names and player lines whole', not any(s['nameIsCut'] for s in (t, plain, d, fo, fc, ins, m)))
check('player line', t['plateLine'] == 'Yash' and m['plateLine'] == 'To Main mix', (t['plateLine'], m['plateLine']))

# doubled pan: reads "doubled", keeps L30, a change tried says why and changes nothing
check('doubled read-out', d['panShown'] == 'doubled', d['panShown'])
check('doubled pan kept', abs(report['doubledPanAfterNudge'] - -0.3) < 1e-6, report['doubledPanAfterNudge'])
check('doubled says why, with its pan', report['doubledSaid'] == "Electric is doubled: it plays on both sides, so it can't be panned. Its pan, L30, is kept.", report['doubledSaid'])
check('doubled help line', d['helpPan'].startswith('Pan (doubled) | Electric is doubled'), d['helpPan'])

# the folder strip
for name, f in (('open', fo), ('closed', fc)):
    check('folder %s: no fader' % name, f['faderEmpty'], f)
    check('folder %s: arrow, M and S' % name, f['arrow'] and f['letters'] == 2, f)
    check('folder %s: plate' % name, f['plateLine'] == '5 tracks', f['plateLine'])
check('folder help, open', fo['helpFolder'] == 'Full band takes | Five tracks, shown as one strip. The meter is the loudest track inside. Click to close it · Option-click: every folder', fo['helpFolder'])
check('folder help, closed', fc['helpFolder'].endswith('Click to open it · Option-click: every folder'), fc['helpFolder'])
check('a click on the arrow reaches its owner', report['folderClicks'] == 1, report['folderClicks'])
check('a track strip has no arrow', not t['arrow'] and not t['faderEmpty'])

# a send dragged 12 px right from -14.5 dB: higher, to a tenth of a dB, and the row drawn outlined (picture)
check('send dragged', -14.5 < report['sendAfterDrag'] <= 0 and abs(report['sendAfterDrag'] * 10 - round(report['sendAfterDrag'] * 10)) < 1e-3, report['sendAfterDrag'])

# the header's level
check('header value', fd['Header level'] == '-5.0', fd['Header level'])
check('automated value', fd['Automated'] == '-2.5', fd['Automated'])
check('above the top reads true', fd['Above the top (+15 after migration)'] == '+15.0', fd['Above the top (+15 after migration)'])
check('off reads "off", as the inspector says it', fd['Off'] == 'off', fd['Off'])
check('the song\'s floor (-144 dB) reads "off" too', fd['Song floor (-144)'] == 'off', fd['Song floor (-144)'])
check('above the top: up does nothing', fd['aboveTopNudgedUp'] == '+15.0', fd['aboveTopNudgedUp'])
check('above the top: down comes down', fd['aboveTopNudgedDown'] == '+14.5', fd['aboveTopNudgedDown'])
check('under the top: up stops at +12', fd['nearTopNudgedUp'] == '+12.0', fd['nearTopNudgedUp'])
check('one run of the wheel is one gesture', fd['gestureStarts'] == 1 and fd['gestureEndsBeforeTimer'] == 0, (fd['gestureStarts'], fd['gestureEndsBeforeTimer']))

print('picture:', OUT + '/strip-forms.png')
print('ALL PASS %d' % passed if failed == 0 else 'FAILED %d of %d' % (failed, passed + failed))
sys.exit(0 if failed == 0 else 1)
