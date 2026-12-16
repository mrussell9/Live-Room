# The rooms' pixel loops on Windows (docs/windows-port-plan.md 2.3.1, point 5, step 1; Source/win/StagePixels.h): what
# CoreGraphics does for the Mac's Art, as plain C++, held to known pictures before anything is built on it, with no
# window, no catalogue and no band (`--test-stage-pixels <report.json>`):
#   - a picture scaled to its own size on whole pixels comes back byte for byte (four channels and one);
#   - a flat colour stays flat, edge to edge, at every reduction from 1 to 5 (and an enlargement);
#   - a one-pixel line stays where it is, its centre of weight at (50 + 0.5) / r, its weight whole (no half-pixel shift);
#   - the three blends (shadow, over, faded) on known values, rounded as (x x y + 127) / 255.
# Windows only: the Mac's loops are CoreGraphics' own and have no such aid.
#   python Tests/stage_pixels.py
# Silent test copy with its own data folder (Tests/lr.py); never the real app.
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

if not lr.WIN:
    print('not run: the pixel loops are Windows\' (the Mac composes with CoreGraphics)'); sys.exit(0)

report = lr.WORK + '/stage-pixels.json'
if os.path.exists(report): os.remove(report)
said = lr.once(['--test-stage-pixels', report], timeout=60)
print(said.strip())
r = json.load(open(report))
for c in r['checks']:
    print(('ok    ' if c['ok'] else 'FAIL  ') + c['check'] + ('   %s' % json.dumps(c['figures']) if 'figures' in c else ''))
print('%d checks, %d failed' % (len(r['checks']), r['failed']))
sys.exit(1 if r['failed'] else 0)
