# The pictures of README.md (docs/images), taken from one silent test copy with a made-up band and made-up sounds
# (nothing of the real band's is read, no plugin of another maker is shown). Checks nothing: look at the pictures.
#   python3 Tests/readme_shots.py [picture folder]      (default docs/images)
import math, os, random, shutil, struct, subprocess, sys, time, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models
import page as pg

SHOTS = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else lr.REPO + '/docs/images'
DRIVE = lr.WORK + '/drive-readme'
MADE = lr.WORK + '/readme-made'
SR = 48000
os.makedirs(SHOTS, exist_ok=True)

def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text, lines)
            return
    raise Exception('the driver did not finish: %r' % (lines,))
def stage(line, wait=600): run('do stagetab ' + line, 'wait %d' % wait)
def shot(name): run('wait 500', 'shot %s/%s.png' % (SHOTS, name)); print('picture', name); sys.stdout.flush()
def window_shot(name):   # (the system's picture of the window: the amp's page is black in the app's own)
    f = '%s/%s.png' % (SHOTS, name)
    if os.path.exists(f): os.remove(f)
    run('wait 400', 'do stagetab screen plugin windowshot ' + f, 'wait 400'); print('picture', name, os.path.exists(f)); sys.stdout.flush()
def track(name): return next(t for t in lr.get('/state')['studio']['tracks'] if t['name'] == name)

def phrase(name, freq, bars, hit=0.25, level=1.0, seed=1, every=1, swell=False):
    """a made-up part at 120 BPM: notes that die away, uneven in loudness, or (swell) long ones that come and go"""
    r = random.Random(seed); beat = SR // 2; out = []
    for b in range(bars * 4):
        rest = r.random() < (0.35 if swell else 0.08)
        a = 0.0 if rest else level * r.uniform(0.45, 1.0) * (1.0 if b % 4 == 0 else 0.75)
        f = freq * r.choice((1.0, 1.125, 1.25, 1.5))
        for i in range(beat):
            x = i / beat; step = (x * every) % 1.0
            env = math.sin(math.pi * x) ** 0.7 if swell else math.exp(-step / hit)
            out.append(struct.pack('<h', int(32767 * max(-1.0, min(1.0, a * env * (0.7 * math.sin(2 * math.pi * f * i / SR) + 0.3 * r.uniform(-1, 1)))))))
    path = MADE + '/' + name + '.wav'
    w = wave.open(path, 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(b''.join(out)); w.close()
    return path

# --- the band: guitar (and a spare acoustic), bass, an e-drum kit's own sound and keys on inputs, a singer's microphone
def member(i, kind, name, at, owner=0, model=0, amp=False):
    plugin = ('<PLUGIN name="Neural Amp Modeler" descriptiveName="Neural Amp Modeler" format="Live Room" category="Amp" manufacturer="Live Room" version="1" '
              'file="amp" uniqueId="4c52416d" isInstrument="0" fileTime="0" infoUpdateTime="0" numInputs="1" numOutputs="2" isShell="0" hasARAExtension="0" uid="4c52416d"/>') if amp else ''
    return ('<Member id="%d" type="%d" name="%s" model="%d" amp="0" ampX="-1.0" toneKingColour="3" ampSide="0" owner="%d" active="%d" x="0.5" y="0.5" input="%d" '
            'uid="readme-%d" mixOutput="-1" mixLevelDb="0.0" mixClick="%d">%s</Member>') % (i, kind, name, model, owner, 0 if owner else i, at, i, kind == 0, plugin)
os.makedirs(lr.WORK, exist_ok=True); shutil.rmtree(MADE, ignore_errors=True); os.makedirs(MADE)
band = MADE + '/band.xml'
open(band, 'w').write('<?xml version="1.0" encoding="UTF-8"?>\n<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4" '
    'click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="1">'
    + member(1, 1, 'Mike', 0, amp=True) + member(2, 1, 'Mike', 0, owner=1, model=3) + member(3, 2, 'Sam', 1, amp=True)
    + member(4, 0, 'Leo', 2) + member(5, 3, 'Ana', 3) + member(6, 4, 'Ana', 4, owner=5) + '</LiveRoom>\n')
MIKE, SAM, LEO, ANA, MIC = 1, 3, 4, 5, 6

lr.fixture_band(band)
open(lr.DATA + '/room.xml', 'w').write('<?xml version="1.0" encoding="UTF-8"?>\n<Room id="readme" name="The Garage" listed="0" salt="readme" password=""/>\n')   # (never the computer's own name)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(3)
    # --- the song, with a part from every player
    lr.studio('new', name='Night Drive', wait=1.0)
    run('do tab studio', 'size 1440 900', 'wait 800')
    parts = (('Drums', LEO, phrase('Drums', 70, 24, hit=0.10, level=1.4, seed=2, every=2), 0),
             ('Bass', SAM, phrase('Bass', 55, 24, hit=0.6, seed=3, every=2), 0),
             ('Electric', MIKE, phrase('Electric', 196, 20, hit=0.45, seed=4, every=4), 4),
             ('Keys', ANA, phrase('Keys', 262, 16, hit=0.9, level=0.9, seed=5), 8),
             ('Vocal', MIC, phrase('Vocal', 330, 16, level=1.0, seed=6, swell=True), 8))
    for name, who, path, bar in parts:
        lr.studio('addTrack', name=name, kind='audio', source='wet', member=who, wait=0.3)
        lr.studio('addClip', track=track(name)['id'], file=path, start=SR * 2 * bar, length=os.path.getsize(path) // 2 - 22, offset=0, wait=0.5)
    for bar, name in ((0, 'Intro'), (8, 'Verse'), (16, 'Chorus')): run('do marker %d %s' % (SR * 2 * bar, name), 'wait 200')
    run('do deselect', 'do fit', 'do zone mixer', 'wait 800'); shot('desktop-studio-mixer'); run('do zone close')

    # --- an amp sound and a cab for the guitar and the bass
    stage_sounds = {MIKE: ('Crunch', 1, 'dark'), SAM: ('Warm bass', 2, 'dark')}
    run('do tab stage', 'wait 800')
    cab = MADE + '/Four by twelve.wav'; amp_models.write_cab(cab)
    for who, (name, seed, look) in stage_sounds.items():
        f = MADE + '/' + name + '.nam'; amp_models.write_nam(f, amp_models.a2(seed=seed, name=name))
        stage('tab %d' % who); stage('block amp', 1500)
        stage('amppage %d add %s' % (who, f), 4000); stage('amppage %d adding add' % who, 2500)
    time.sleep(4)   # (what the page says after adding goes by itself)
    for who, i, db in ((MIKE, SAM, -4), (MIKE, LEO, -6), (MIKE, ANA, -9), (MIKE, MIC, -3), (MIKE, MIKE, 0)): lr.cmd(a='send', owner=who, id=i, db=db, wait=0.1)
    for who in (MIKE, SAM, LEO, ANA): lr.cmd(a='mixOutput', owner=who, code=1000, wait=0.2)
    stage('tab band', 800); shot('desktop-band')
    for who in (SAM, LEO, ANA): lr.cmd(a='mixOutput', owner=who, code=-1, wait=0.2)
    stage('tab %d' % MIKE); stage('block amp', 3000); window_shot('desktop-player')
    stage('block output', 1000); shot('desktop-mixer')

    # --- the import window
    run('do tab studio', 'wait 600', 'do import ' + parts[2][2], 'wait 2500'); shot('desktop-import'); run('do close', 'do engine mainoutput off', 'wait 300')   # (this Mac's one pair of outputs is then Mike's alone, as on an interface)

    # --- the phone, in WebKit
    src = lr.REPO + '/Tests/wk.swift'
    if not os.path.exists(pg.WK) or os.path.getmtime(pg.WK) < os.path.getmtime(src): subprocess.run(['swiftc', '-O', src, '-o', pg.WK], check=True)
    pg.SHOTS = SHOTS
    start = pg.js('for (let n = 0; n < 80 && !band; n++) await new Promise(r => setTimeout(r, 100));') + pg.wait(0.8)
    pg.run(start + pg.js("me = 0; keep('me', ''); view = null; shape = ''; render(); window.scrollTo(0, 0);") + pg.wait(1.0) + pg.shot('phone-home'), 390, 844)   # (WebKit remembers who was picked in an earlier run)
    pg.run(start + pg.js("me = %d; keep('me', String(me)); view = null; shape = ''; render(); window.scrollTo(0, 0);" % MIKE) + pg.wait(1.0) + pg.shot('phone-player')
           + pg.js("window.scrollTo(0, 760);") + pg.wait(0.6) + pg.shot('phone-mix'), 390, 844)
finally:
    lr.stop()
print('left running:', lr.running_test_copies())
