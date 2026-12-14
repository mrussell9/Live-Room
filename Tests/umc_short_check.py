# Six amps on the band's audio interface, short: which device the copy really opened (a picture of the window's
# status line, which names it, to be looked at) and, at the buffer given, 15 s of nothing and thirty page turns:
# late blocks, underruns, device xruns, the slowest block. Muted (LIVEROOM_STUDIO_SILENT), no input, a made-up tone.
#   python3 Tests/umc_short_check.py "<device name>" [buffer size, default 512] [picture folder]
import os, sys, time, shutil
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
name = sys.argv[1]; block = sys.argv[2] if len(sys.argv) > 2 else '512'
OUT = sys.argv[3] if len(sys.argv) > 3 else lr.REPO + '/build-art/handoff/umc'
DRIVE = lr.WORK + '/drive-umc'
TK, NO, DG = 'Tone King Imperial MKII X', 'Archetype Nolly X', 'Darkglass Ultimate'
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def run(*lines, timeout=120):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done): return open(done).read().strip() == 'ok'
    raise Exception('driver did not finish')
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def audio(): return lr.get('/state')['studio']
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
os.makedirs(OUT, exist_ok=True); os.makedirs(lr.WORK, exist_ok=True)
f = lr.WORK + '/empty_session.xml'; open(f, 'w', encoding='utf-8').write(EMPTY)
lr.fixture_band(f)
open(lr.DATA + '/audio.xml', 'w').write('<?xml version="1.0" encoding="UTF-8"?>\n\n<DEVICESETUP deviceType="CoreAudio" audioOutputDeviceName="%s"\n'
    '             audioInputDeviceName="" audioDeviceRate="48000.0" audioDeviceBufferSize="%s"/>\n' % (name, block))
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
pid = lr.start(wait_for_kit=False); time.sleep(2)
try:
    made = []
    for kind, plugin in [('Guitar', TK), ('Guitar', NO), ('Bass', DG)] * 2:
        had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
        for _ in range(40):
            new = [i for i in rigs() if i not in had]
            if new: break
            time.sleep(0.25)
        lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); lr.cmd(a='input', id=new[0], ch=-1, wait=0.2); made.append((plugin, new[0]))
    for _ in range(240):
        time.sleep(0.5)
        if all(r.get('plugin') and not r.get('loading') for r in rigs().values()): break
    run('do tab stage', 'size 1440 900', 'wait 800')
    for _, i in made: lr.cmd(a='volume', id=i, db=-24, wait=0.1); lr.studio('signal', member=i, mode='sine', level=0.1, frequency=240, period=1, delay=0, wait=0.3)
    run('shot %s/status-line.png' % OUT); print('picture: %s/status-line.png (the window\'s status line names the device)' % OUT)
    st = audio(); print('device: %s Hz, blocks of %s samples' % (st.get('deviceRate'), st.get('deviceBlock')))
    check('the block size is the one asked for', str(int(st.get('deviceBlock') or 0)) == block, st.get('deviceBlock'))
    def stretch(label, work):
        lr.studio('resetCounters', wait=0.3); x0 = audio().get('deviceXruns', 0); t0 = time.time(); work(); time.sleep(max(0.0, 15.0 - (time.time() - t0)))
        s = audio(); b = max(1, s.get('blocks', 1))
        print('  %-18s %s late blocks, underruns %s, xruns %s, slowest %s us, mean %.0f us of %.0f us, %d blocks' % (label, s.get('lateBlocks'), s.get('underruns'), s.get('deviceXruns', 0) - x0, s.get('slowestBlockMicros'), s.get('blockMicros', 0) / b, 1e6 * s['deviceBlock'] / s['deviceRate'], b))
        return s.get('lateBlocks', 0) == 0 and s.get('underruns', 0) == 0
    def turns():
        lines = []
        for k in range(5):
            for _, i in made: lines += ['do engine page %d %s' % (i, 'pedals' if k % 2 == 0 else 'amp'), 'wait 100']
        run(*lines)
    ok1 = stretch('nothing done', lambda: None); ok2 = stretch('thirty page turns', turns)
    check('no late blocks or underruns, baseline and page turns', ok1 and ok2)
finally:
    lr.stop()
print('\n%d failed' % len(fails) if fails else '\nall ok'); sys.exit(1 if fails else 0)
