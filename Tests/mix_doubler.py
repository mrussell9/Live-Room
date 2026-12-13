# The mix engine's three rules for a doubled amp (docs/nam-plan.md 5e, sections 5 and 9.4). A doubled channel has the
# played take on its left side and a second take, a little later, on its right. Live Room's own mixes never add the two:
#
#   rule 1  a player's mix on one output is given the played take alone (Engine::sendSides: twice the level on the
#           left and nothing on the right, which that mix's fold halves);
#   rule 2  so is the Main mix on one output (GainProcessor::setMainPlayedSide: its fold comes after its limiter);
#   rule 3  a doubled channel's pan is not used in any mix; it is kept and comes back when the Doubler is off.
#
#  1. The app's own checks of the two audio-thread stages, with no audio device:
#     `--test-mix` as it was (every line of it; a band with no doubled amp is untouched), and `--test-mix-doubler`
#     (Source/Main.cpp): a made-up channel, left a played take and right the same take 11 ms later, through the real
#     stages with the gains the engine hands over. This is where "bit for bit" is held: a mix on one output and the
#     Main mix on one output against the same amp with its Doubler off, the take's tap and the copy for the players'
#     mixes keeping both sides, every switch a ramp, and another maker's two-sided plugin added as before.
#  2. The engine in one silent test copy with a band of its own (four plain players; nothing of the real band is read,
#     not its plugin list or its audio settings either: the copy opens whatever device the Mac offers, muted). A quiet
#     made-up tone stands in for a player's input and is heard through the Studio's test capture.
#     THE STAND-IN: written before the amp had its Doubler (step D3), and kept because a second take that is silence
#     can be told from the first by level alone, to the hundredth of a dB: a channel is told to count as doubled
#     (`do engine doubled <id> on`, Engine::doubledForTest) and, where its two sides have to differ, its right side is
#     taken away (`do engine leftonly <id>`: the "second take" is silence). Nothing announces the stand-in's switch,
#     so the gains follow at the engine's meter tick: that path is what is tried here.
#       - the two sides the same (an amp whose fade has not begun): pans of -0.6 are not used while doubled and come
#         back; the gains the stages are handed; switched five times while a mix on one output and the Main mix are
#         captured: the level does not move, nothing steps;
#       - the two sides different: a mix on a pair has the played take left and the second right; a mix on one output
#         has the played take at its own level where any other two-sided channel is both sides added and halved; the
#         Main mix on one output is the played take on both sides of its own tap; switched while captured, no step;
#       - what the phones read: sends[].doubled, mix.hearsTwoSides (a mix on a pair, on one output, and no mix with
#         the Main mix on each), the pan still stored and still set by sendPan.
#  3. The amp itself, only when it lists a Doubler (after D3): its own switch, set as a phone sets it, is what the
#     engine and the phones go by, and a mix on one output is the played take alone. Printed as not tried otherwise.
#
# Silent test copy, its own data folder (Tests/lr.py for starting and stopping; never the real app).
#   python3 Tests/mix_doubler.py
import array, json, math, os, shutil, struct, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-mix-doubler'
AMP = 'Neural Amp Modeler'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
# A plugin list that is not empty, with the note that Audio Units have been looked for: with these the copy looks for no
# plugin on this Mac when it starts (an empty list makes it look through all of them). The one entry is no plugin at all;
# the built-in amp is not in this list and is offered all the same.
NO_PLUGINS = '''<?xml version="1.0" encoding="UTF-8"?>

<KNOWNPLUGINS>
  <PLUGIN name="No plugin (Tests/mix_doubler.py)" format="VST3" category="Fx" manufacturer="Tests" version="1"
          file="/nowhere/mix_doubler.vst3" uniqueId="1" isInstrument="0" fileTime="0" infoUpdateTime="0" numInputs="2"
          numOutputs="2" isShell="0" hasARAExtension="0" uid="1"/>
</KNOWNPLUGINS>
'''
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def own_folder(path, session=None):
    """a data folder that holds NO_PLUGINS (so nothing is scanned) and, if given, a band: nothing of the real band's"""
    shutil.rmtree(path, ignore_errors=True); os.makedirs(path)
    open(path + '/plugins.xml', 'w', encoding='utf-8').write(NO_PLUGINS)
    open(path + '/audio-units-scanned', 'w', encoding='utf-8').write('Audio Units have been looked for.')
    if session is not None: open(path + '/session.xml', 'w', encoding='utf-8').write(session)

def once(args, timeout=120):
    """as lr.once (one of the copy's command-line checks that report and quit), with a data folder of this check's own"""
    data = lr.WORK + '/once-mix-doubler'; own_folder(data)
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=data)
    env.pop('LIVEROOM_STUDIO_TEST', None)
    lr.refuse_if_another_copy()
    p = subprocess.Popen([lr.APP] + list(args), env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    try: return p.communicate(timeout=timeout)[0]
    except subprocess.TimeoutExpired:
        lr._halt(p.pid); raise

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
def engine(*words): return run(*['do engine ' + w for w in words])
def dump():
    f = DRIVE + '/engine.json'
    if os.path.exists(f): os.remove(f)
    run('do engine dump ' + f); return json.load(open(f))
def channel(d, i): return next(c for c in d['channels'] if c['id'] == i)
def mix(d, o): return next(m for m in d['mixes'] if m['owner'] == o)
def send(d, o, i): return next(s for s in mix(d, o)['sends'] if s['id'] == i)
def near(a, b, t=1e-6): return abs(a - b) <= t
def db(x): return 20 * math.log10(abs(x) + 1e-12)
def state(wait=0.35): time.sleep(wait); return lr.get('/state')   # (/state is rebuilt 10 times a second)
def person(st, o): return next(m for m in st['members'] if m['id'] == o)
def row(st, o, i): return next(s for s in person(st, o)['mix']['sends'] if s['id'] == i)

def readwav(path):
    """(rate, [left, right]) of a 32-bit float WAV"""
    d = open(path, 'rb').read(); i = 12; fmt = None; data = b''
    while i + 8 <= len(d):
        cid = d[i:i+4]; size = struct.unpack('<I', d[i+4:i+8])[0]
        if cid == b'fmt ': fmt = struct.unpack('<HHIIHH', d[i+8:i+24])
        if cid == b'data':
            data = d[i+8:i+8+size] if size and i+8+size <= len(d) else d[i+8:]; break
        i += 8 + size + (size & 1)
    a = array.array('f'); a.frombytes(data[:len(data)//4*4]); return fmt[2], [a[c::fmt[1]] for c in range(fmt[1])]

PERIOD = 100      # the tone is a hundredth of the device's rate (480 Hz at 48 kHz), so 100 samples are one whole turn
TONE = 0.1
SILENT = 1e-5     # -100 dB
RATE = [48000]

def capture(of=None, seconds=0.8, during=None):
    """what the Main mix's own tap keeps (before that mix is folded to one output), or what a player's mix sends to its
    output ({mix: id}), as the band stands: (left, right). `during` is called while it is kept"""
    f = lr.WORK + '/mix-doubler.wav'
    if os.path.exists(f): os.remove(f)
    c = dict(seconds=seconds + 4.0, always=True)
    if of is not None: c['mix'] = of
    lr.studio('capture', **c)
    if during is not None: during()
    else: time.sleep(seconds)
    lr.studio('capture', file=f, wait=0.5)
    try: RATE[0], sides = readwav(f)
    except Exception: return ([0.0] * 4800, [0.0] * 4800)
    return sides[0], sides[1]

COS = [math.cos(2 * math.pi * n / PERIOD) for n in range(PERIOD)]
SIN = [math.sin(2 * math.pi * n / PERIOD) for n in range(PERIOD)]
def turn(x, at):
    """the tone's size and where in its turn it stands, over the one whole turn of x that begins at `at`"""
    part = x[at:at + PERIOD]
    c = sum(a * b for a, b in zip(part, COS)); s = sum(a * b for a, b in zip(part, SIN))
    return 2 * math.hypot(c, s) / PERIOD, math.atan2(c, s)

def size(x):
    """the tone's size near the end of what was kept (well after any ramp, and before the stop)"""
    at = len(x) - RATE[0] // 4
    if at < 0: return 0.0
    return sum(turn(x, at + k * PERIOD)[0] for k in range(20)) / 20

def heard(of=None):
    left, right = capture(of); return size(left), size(right)
def is_level(x, want, tol=0.05): return x > SILENT and abs(db(x) - db(want)) < tol
def show(pair): return 'left %.2f dB, right %.2f dB' % (db(pair[0]), db(pair[1]))

def steady(x, skip=0.15):
    """over all of x but its first moments: how far the tone's size moves, in dB, turn by turn; and its largest step from
    one sample to the next against the largest the tone makes by itself"""
    a = int(skip * RATE[0]); sizes = [turn(x, k)[0] for k in range(a, len(x) - PERIOD, PERIOD // 4)]
    if not sizes or min(sizes) <= SILENT: return 99.0, 99.0
    step = max(abs(x[n] - x[n - 1]) for n in range(a + 1, len(x)))
    return db(max(sizes)) - db(min(sizes)), step / (max(sizes) * 2 * math.sin(math.pi / PERIOD))

def tone(who, level=TONE):
    lr.studio('signal', member=who, mode='sine' if level > 0 else 'off', level=level, frequency=RATE[0] / PERIOD, period=1, delay=0, wait=0.3)

def doubled(who, on, wait=0.25):
    """the stand-in's switch: nothing is announced, so the engine finds it at its next meter tick"""
    engine('doubled %d %s' % (who, on)); time.sleep(wait)

# ---------------------------------------------------------------------------------------------------------------
# 1. the two audio-thread stages by themselves, with no audio device
say('--- the stages by themselves: --test-mix as it was')
out = once(['--test-mix'])
lines = [l for l in out.splitlines() if l.startswith('MIXPAN ')]
check('--test-mix reported its pan and mute cases (%d lines)' % len(lines), len(lines) == 27, out[-400:])
check('every one of them ok: the centre bit for bit, the stages sample for sample, as before there was a Doubler',
      len(lines) > 0 and all(l.endswith(': ok') for l in lines), [l for l in lines if not l.endswith(': ok')])
old_line = next((l for l in out.splitlines() if l.startswith('MIXER ')), '')
check('and its older cases still read as expected (mix 1 0.25, mix 2 at the ceiling, mix 3 0.4)',
      'main 0.000, mix 0 0.000, mix 1 0.250, mix 2 0.891, mix 3 0.400' in old_line, old_line)

say('--- the stages by themselves: a made-up doubled channel (--test-mix-doubler)')
out = once(['--test-mix-doubler'])
lines = [l for l in out.splitlines() if l.startswith('MIXDOUBLER ')]
check('--test-mix-doubler reported (%d lines) and ended ALL OK' % len(lines), len(lines) >= 20 and lines[-1] == 'MIXDOUBLER ALL OK', out[-600:])
for l in lines[:-1]:
    check(l[len('MIXDOUBLER '):].rsplit(':', 1)[0], l.endswith(': ok'), l)

# ---------------------------------------------------------------------------------------------------------------
# 2. the engine in a silent copy
own_folder(lr.DATA, EMPTY)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False)
time.sleep(3)
try:
    check('the copy looked for no plugins as it started (no scan\'s files in its folder)',
          not os.path.exists(lr.DATA + '/crashed-plugins.txt') and not os.path.exists(lr.DATA + '/audio-unit-being-scanned.txt'), os.listdir(lr.DATA))
    for _ in range(4): lr.cmd(a='plainMember', wait=0.3)
    for _ in range(40):
        if len(lr.get('/state')['members']) >= 4: break
        time.sleep(0.25)
    d = dump()
    new = [c['id'] for c in d['channels']]
    check('four plain players in a band of the check\'s own', len(new) == 4, new)
    S, B, C, N = new                                    # S plays the tone; B listens on a pair, C on one output, N has no mix
    pair = next((c for c in d['outputChoices'] if c >= 1000), None)
    single = next((c for c in d['outputChoices'] if c < 1000), None)
    check('the device offers a pair of outputs and a single one (%s, %s)' % (pair, single), pair is not None and single is not None, d['outputChoices'])
    lr.cmd(a='mixOutput', owner=S, code=pair); lr.cmd(a='mixOutput', owner=B, code=pair); lr.cmd(a='mixOutput', owner=C, code=single)
    engine('mainoutput %d' % pair)
    lr.studio('new', name='Doubler %d' % (time.time() % 100000), wait=1.0)   # an empty song: nothing recorded plays under the tone
    capture(seconds=0.3)                                 # (to learn the device's rate)
    tone(S)
    say('   (the device runs at %d Hz: the tone is %.0f Hz)' % (RATE[0], RATE[0] / PERIOD))

    say('--- before anything is doubled')
    d = dump()
    check('no channel is doubled, and no volume stage has its played side on',
          all(not c['doubled'] and not c['doubledPushed'] and not c['mainPlayedSide'] for c in d['channels']))
    b0 = heard(B); c0 = heard(C); m0 = heard()
    check('the tone reaches B\'s mix (a pair) at its own level on both sides (%s)' % show(b0), is_level(b0[0], TONE) and is_level(b0[1], TONE))
    check('and C\'s mix (one output) the same (%s)' % show(c0), is_level(c0[0], TONE) and is_level(c0[1], TONE))
    check('and the Main mix (%s)' % show(m0), is_level(m0[0], TONE) and is_level(m0[1], TONE))

    # ---- rule 3, and the gains: the two sides the same
    say('--- a stored pan of -0.6, the two sides the same')
    engine('sendpan %d %d -0.6' % (B, S), 'sendpan %d %d -0.6' % (C, S), 'pan %d -0.6' % S); time.sleep(0.3)
    b = heard(B); m = heard()
    check('not doubled, B hears it left: the right side at 0.4 (%s)' % show(b), is_level(b[0], TONE) and is_level(b[1], TONE * 0.4))
    check('and so does the Main mix (%s)' % show(m), is_level(m[0], TONE) and is_level(m[1], TONE * 0.4))
    doubled(S, 'on')
    d = dump()
    check('the engine says the channel is doubled, and has pushed its gains for that (found at its meter tick: nobody announced it)',
          channel(d, S)['doubled'] and channel(d, S)['doubledPushed'] and not any(channel(d, o)['doubled'] for o in (B, C, N)))
    s = send(d, B, S)
    check('B\'s mix (a pair): the pan is kept (-0.6) and not used: both sides at the level (%.3f %.3f)' % (s['gainLeft'], s['gainRight']),
          near(s['pan'], -0.6) and near(s['gainLeft'], 1) and near(s['gainRight'], 1), s)
    s = send(d, C, S)
    check('C\'s mix (one output): twice the level on the left and nothing on the right (%.3f %.3f), the pan kept' % (s['gainLeft'], s['gainRight']),
          near(s['pan'], -0.6) and near(s['gainLeft'], 2) and s['gainRight'] == 0, s)
    c = channel(d, S)
    check('the Main mix (a pair): the pan kept and not used, both sides at the volume, the played side not on',
          near(c['pan'], -0.6) and near(c['gainLeft'], 1) and near(c['gainRight'], 1) and not c['mainPlayedSide'], c)
    # (A recorded track no longer follows the player at all: a wet track is made with the stored pan, the -0.6 read
    #  just above, as its own. Tests/track_kept_level.py.)
    check('no other channel\'s gains moved', all(near(send(d, o, i)['gainLeft'], 1) and near(send(d, o, i)['gainRight'], 1) for o in (S, B, C) for i in (B, C, N)))
    b = heard(B); c1 = heard(C); m = heard()
    check('doubled, B hears both sides equal (%s)' % show(b), is_level(b[0], TONE) and is_level(b[1], TONE))
    check('so does the Main mix (%s)' % show(m), is_level(m[0], TONE) and is_level(m[1], TONE))
    check('C, on one output, hears it at the level it had (%s)' % show(c1), is_level(c1[0], TONE) and is_level(c1[1], TONE))
    lr.cmd(a='sendPan', owner=B, id=S, pan=0.3); time.sleep(0.2); d = dump()
    check('a pan set while doubled is taken and kept, and still not used', near(send(d, B, S)['pan'], 0.3) and near(send(d, B, S)['gainLeft'], 1) and near(send(d, B, S)['gainRight'], 1), send(d, B, S))
    engine('sendpan %d %d -0.6' % (B, S))
    lr.cmd(a='send', owner=C, id=S, db=-6, wait=0.3); d = dump(); s = send(d, C, S); c1 = heard(C)
    check('a level moved while doubled: twice that level on the left (%.3f), and heard 6 dB down (%s)' % (s['gainLeft'], show(c1)),
          near(s['gainLeft'], 2 * 10 ** (-6 / 20), 1e-5) and s['gainRight'] == 0 and is_level(c1[0], TONE * 10 ** (-6 / 20)))
    lr.cmd(a='send', owner=C, id=S, db=0)
    engine('sendmute %d %d on' % (C, S)); time.sleep(0.3); d = dump(); c1 = heard(C)
    check('muted in C\'s mix while doubled: nothing on either side', send(d, C, S)['gainLeft'] == 0 and send(d, C, S)['gainRight'] == 0 and c1[0] < SILENT and c1[1] < SILENT, show(c1))
    engine('sendmute %d %d off' % (C, S)); time.sleep(0.3)

    say('--- the Main mix on one output, the two sides the same')
    engine('mainoutput %d' % single); time.sleep(0.3); d = dump(); c = channel(d, S)
    check('the played side is on for the doubled channel and for no other', c['mainPlayedSide'] and not any(channel(d, o)['mainPlayedSide'] for o in (B, C, N)), c)
    m = heard()
    check('the Main mix\'s own tap has it at its level on both sides (%s)' % show(m), is_level(m[0], TONE) and is_level(m[1], TONE))

    say('--- switched while it is heard, the two sides the same (the amp\'s own fade not begun)')
    def flip():
        time.sleep(0.5)
        for on in ('off', 'on', 'off', 'on', 'off'): doubled(S, on, wait=0.4)
    left, right = capture(C, seconds=3.0, during=flip); moved, step = steady(left)
    check('a mix on one output: the level steady within 0.01 dB through five switches (%.4f dB), no step (%.3f of the tone\'s own)' % (moved, step), moved <= 0.01 and step <= 1.02)
    doubled(S, 'on')
    left, right = capture(None, seconds=3.0, during=flip); moved, step = steady(left); movedR, stepR = steady(right)
    check('the Main mix on one output: the same on its left (%.4f dB, %.3f) and its right (%.4f dB, %.3f)' % (moved, step, movedR, stepR),
          moved <= 0.01 and step <= 1.02 and movedR <= 0.01 and stepR <= 1.02)
    engine('mainoutput %d' % pair); doubled(S, 'on')
    left, right = capture(None, seconds=3.0, during=flip); moved, step = steady(left); movedR, stepR = steady(right)
    check('the Main mix on a pair, the pan of -0.6 coming and going: the left steady (%.4f dB), the right between 0.4 and 1 by a ramp, no step (%.3f)' % (moved, stepR),
          moved <= 0.01 and step <= 1.02 and stepR <= 1.02 and abs(movedR - db(1 / 0.4)) < 0.1, (moved, step, movedR, stepR))

    say('--- the Doubler off: the pans come back')
    d = dump(); b = heard(B); m = heard()
    check('nothing is doubled, nothing has its played side on', not channel(d, S)['doubled'] and not channel(d, S)['doubledPushed'] and not channel(d, S)['mainPlayedSide'])
    check('B hears it left again, the right side at 0.4 (%s)' % show(b), is_level(b[0], TONE) and is_level(b[1], TONE * 0.4))
    check('and so does the Main mix (%s)' % show(m), is_level(m[0], TONE) and is_level(m[1], TONE * 0.4))
    check('C\'s mix has its plain gains again', near(send(d, C, S)['gainLeft'], 1) and near(send(d, C, S)['gainRight'], 1), send(d, C, S))
    engine('sendpan %d %d 0' % (B, S), 'sendpan %d %d 0' % (C, S), 'pan %d 0' % S); time.sleep(0.3)

    # ---- rules 1 and 2: the two sides different
    say('--- the two sides different (the stand-in: the right side silent)')
    engine('leftonly %d' % S); time.sleep(0.4)
    b = heard(B); c1 = heard(C); m = heard()
    check('not doubled, a mix on a pair has the tone on the left alone (%s)' % show(b), is_level(b[0], TONE) and b[1] < SILENT)
    check('and a mix on one output has both sides added and halved, 6 dB down, as for any two-sided channel (%s)' % show(c1), is_level(c1[0], TONE / 2) and is_level(c1[1], TONE / 2))
    check('the Main mix on a pair: the left alone (%s)' % show(m), is_level(m[0], TONE) and m[1] < SILENT)
    doubled(S, 'on')
    b = heard(B); c1 = heard(C); m = heard()
    check('doubled, a mix on a pair: left the played take, right the second (here silence) (%s)' % show(b), is_level(b[0], TONE) and b[1] < SILENT)
    check('RULE 1. a mix on one output: the played take alone, at its own level (%s)' % show(c1), is_level(c1[0], TONE, 0.01) and is_level(c1[1], TONE, 0.01))
    check('the Main mix on a pair keeps both sides (%s)' % show(m), is_level(m[0], TONE) and m[1] < SILENT)
    engine('mainoutput %d' % single); time.sleep(0.3); m = heard()
    check('RULE 2. the Main mix on one output: the played take on both sides of its own tap (%s)' % show(m), is_level(m[0], TONE, 0.01) and is_level(m[1], TONE, 0.01))
    b = heard(B)
    check('B\'s mix on a pair is not touched by that: the copy for the players\' mixes is taken before it (%s)' % show(b), is_level(b[0], TONE) and b[1] < SILENT)

    def off_on():
        time.sleep(0.5); doubled(S, 'off', wait=0.6); doubled(S, 'on', wait=0.6)
    left, right = capture(None, seconds=2.0, during=off_on); moved, step = steady(left)
    stepR = max(abs(right[n] - right[n - 1]) for n in range(1, len(right))) / (TONE * 2 * math.sin(math.pi / PERIOD))
    quietest = min(turn(right, k)[0] for k in range(int(0.15 * RATE[0]), len(right) - PERIOD, PERIOD // 4))
    check('switched off and on while the Main mix on one output is kept: its left steady (%.4f dB, %.3f); its right goes down to silence and comes back by a ramp, no step (%.3f of the tone\'s own)' % (moved, step, stepR),
          moved <= 0.01 and step <= 1.02 and stepR <= 1.05 and quietest < 0.02 * TONE, (moved, step, stepR, quietest))
    left, right = capture(C, seconds=2.0, during=off_on)
    stepC = max(abs(left[n] - left[n - 1]) for n in range(1, len(left))) / (TONE * 2 * math.sin(math.pi / PERIOD))
    sizes = [turn(left, k)[0] for k in range(int(0.15 * RATE[0]), len(left) - PERIOD, PERIOD // 4)]
    # (the stand-in's "off" still has two different sides, which no amp's has: the 6 dB here is the stand-in's, moved
    #  across one device block as every send is. A jump would be a step of 8 times the tone's own.)
    check('the same in a mix on one output: between the played take and both sides halved, moved by a ramp and not a jump (largest step %.3f of the tone\'s own)' % stepC,
          stepC <= 2.0 and abs(db(max(sizes)) - db(TONE)) < 0.05 and abs(db(min(sizes)) - db(TONE / 2)) < 0.2, (stepC, db(max(sizes)), db(min(sizes))))
    engine('mainoutput %d' % pair)

    # ---- what the phones read
    say('--- what the phones read (/state)')
    st = state()
    check('sends[].doubled is there in every row of every mix', all('doubled' in r for p in st['members'] for r in p['mix']['sends']))
    check('true for the doubled channel in every mix, its player\'s own too', all(row(st, o, S)['doubled'] is True for o in new))
    check('false for every other channel', all(row(st, o, i)['doubled'] is False for o in new for i in (B, C, N)))
    engine('sendpan %d %d -0.6' % (B, S)); st = state()
    check('its pan is still what is stored (-0.6): the page shows it as off', near(row(st, B, S)['pan'], -0.6, 1e-5), row(st, B, S))
    engine('sendpan %d %d 0' % (B, S))
    check('mix.hearsTwoSides is there for every player', all(isinstance(p['mix'].get('hearsTwoSides'), bool) for p in st['members']))
    def two(o, st): return person(st, o)['mix']['hearsTwoSides']
    check('a mix on a pair: true; a mix on one output: false', two(B, st) is True and two(S, st) is True and two(C, st) is False, [(o, two(o, st)) for o in new])
    check('no mix of their own, the Main mix on a pair: true (they hear the Main mix)', two(N, st) is True and person(st, N)['mix']['mono'] is False)
    engine('mainoutput %d' % single); st = state()
    check('no mix of their own, the Main mix on one output: false; the players with a mix as they were', two(N, st) is False and two(B, st) is True and two(C, st) is False, [(o, two(o, st)) for o in new])
    check('   and it is not the opposite of mix.mono, which is false with no output chosen', person(st, N)['mix']['mono'] is False)
    engine('mainoutput off'); st = state()
    check('no mix of their own and no Main mix output: false', two(N, st) is False)
    engine('mainoutput %d' % pair)
    lr.cmd(a='mixOutput', owner=B, code=single, wait=0.3); st = state(); d = dump()
    check('B moves to one output: hearsTwoSides false, and the doubled channel is the played take alone there (2, 0)',
          two(B, st) is False and near(send(d, B, S)['gainLeft'], 2) and send(d, B, S)['gainRight'] == 0, send(d, B, S))
    lr.cmd(a='mixOutput', owner=B, code=pair, wait=0.3); st = state(); d = dump()
    check('and back on a pair: true, both sides at the level (1, 1)', two(B, st) is True and near(send(d, B, S)['gainLeft'], 1) and near(send(d, B, S)['gainRight'], 1), send(d, B, S))
    check('the dump and /state agree on it', all(mix(d, o)['hearsTwoSides'] == two(o, st) for o in new))
    doubled(S, 'amp'); st = state(); d = dump()
    check('the stand-in taken away: nothing is doubled (a plain player has no amp to ask)', not channel(d, S)['doubled'] and row(st, B, S)['doubled'] is False)
    tone(S, 0)

    # -----------------------------------------------------------------------------------------------------------
    # 3. the amp itself, when it has a Doubler
    say('--- the amp\'s own switch')
    def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
    had = set(rigs()); lr.cmd(a='addMember', type='Guitar', wait=0.5)
    G = next((i for i in rigs() if i not in had), None)
    names = {}
    if G is not None:
        lr.cmd(a='input', id=G, ch=-1, wait=0.3)          # (nothing of the device's inputs: the made-up tone only)
        lr.cmd(a='plugin', id=G, name=AMP, wait=0.5)
        for _ in range(120):
            r = rigs()[G]
            if (r.get('plugin') or '') == AMP and not r.get('loading'): break
            time.sleep(0.25)
        try: names = {p['name']: p['i'] for p in lr.get('/params?id=%d' % G)['params']}   # (each with the number `param` takes)
        except Exception: names = {}
    check('a guitar plays through %s' % AMP, G is not None and rigs()[G].get('plugin') == AMP, rigs().get(G))
    if 'Doubler' not in names:
        d = dump(); st = state()
        check('the amp has no Doubler yet (before D3): it is not doubled and is not two-sided for the phones',
              G is not None and not channel(d, G)['doubled'] and row(st, B, G)['doubled'] is False and row(st, B, G)['stereo'] is False, row(st, B, G) if G is not None else '')
        say('   NOT TRIED: the amp\'s own switch (it lists no Doubler). The stand-in above stood for it.')
    else:
        def set_param(name, v): lr.cmd(a='param', id=G, i=names[name], v=v, wait=0.4)
        lr.cmd(a='mixOutput', owner=G, code=pair)
        tone(G); time.sleep(0.5)
        st = state(); d = dump()
        check('the Doubler off: not doubled, and not two-sided for the phones', not channel(d, G)['doubled'] and row(st, B, G)['doubled'] is False and row(st, B, G)['stereo'] is False)
        lb, rb = capture(B); offB = (size(lb), size(rb)); offC = heard(C)
        check('off, a mix on a pair has the same on both sides (%s)' % show(offB), offB[0] > SILENT and abs(db(offB[0]) - db(offB[1])) < 0.01)
        set_param('Doubler', 1.0)
        st = state(0.1); d = dump()
        check('switched on as a phone does it: the engine goes by the amp\'s switch, in the same turn', channel(d, G)['doubled'] and channel(d, G)['doubledPushed'])
        check('the phones read doubled and stereo in every mix', all(row(st, o, G)['doubled'] is True and row(st, o, G)['stereo'] is True for o in new))
        check('a mix on one output is given the left twice (2, 0), a mix on a pair both sides (1, 1)',
              near(send(d, C, G)['gainLeft'], 2) and send(d, C, G)['gainRight'] == 0 and near(send(d, B, G)['gainLeft'], 1) and near(send(d, B, G)['gainRight'], 1))
        time.sleep(0.5)
        lb, rb = capture(B); at = len(lb) - RATE[0] // 4
        (al, pl), (ar, pr) = turn(lb, at), turn(rb, at)
        apart = abs((pl - pr + math.pi) % (2 * math.pi) - math.pi)          # how far the right side's tone stands from the left's, in its turn
        added = math.cos(apart / 2)                                         # what the two added and halved would be, against the left alone
        check('on, a mix on a pair: the left is the played take at the level it had (%.2f dB against %.2f)' % (db(al), db(offB[0])), abs(db(al) - db(offB[0])) < 0.02)
        check('   and the right is as loud, later (%.2f dB, %.0f degrees behind in the tone\'s turn)' % (db(ar), math.degrees(apart)), abs(db(ar) - db(al)) < 0.05)
        onC = heard(C)
        if added < 0.97:
            check('RULE 1 with the amp. a mix on one output is the played take alone: as loud as with the Doubler off (%.2f dB against %.2f; the two takes added would be %.2f dB down)'
                  % (db(onC[0]), db(offC[0]), -db(added)), abs(db(onC[0]) - db(offC[0])) < 0.02)
        else:
            say('   NOT TOLD APART: the second take stands %.0f degrees from the first in this tone\'s turn, so adding them would hardly be heard; a mix on one output reads %.2f dB against %.2f'
                % (math.degrees(apart), db(onC[0]), db(offC[0])))
        engine('mainoutput %d' % single); time.sleep(0.4); d = dump()
        lm, rm = capture(None); at = len(lm) - RATE[0] // 4
        (al, pl), (ar, pr) = turn(lm, at), turn(rm, at)
        between = abs((pl - pr + math.pi) % (2 * math.pi) - math.pi)
        check('RULE 2 with the amp. the Main mix on one output: the played side on, and both sides of its own tap are the played take: as loud, and %.2f degrees apart where the two takes are %.0f'
              % (math.degrees(between), math.degrees(apart)),
              channel(d, G)['mainPlayedSide'] and al > SILENT and abs(db(al) - db(ar)) < 0.01 and between < 0.005, (db(al), db(ar), between, apart))
        if apart <= 0.1: say('   (NOT TOLD APART by where the tone stands: the two takes are %.0f degrees apart in this tone\'s turn)' % math.degrees(apart))
        engine('mainoutput %d' % pair)
        set_param('Doubler', 0.0)
        st = state(0.1); d = dump()
        check('switched off: not doubled, not stereo, the plain gains', not channel(d, G)['doubled'] and row(st, B, G)['doubled'] is False and row(st, B, G)['stereo'] is False
              and near(send(d, C, G)['gainLeft'], 1) and near(send(d, C, G)['gainRight'], 1))
        tone(G, 0)
finally:
    lr.stop()

print('\n%d checks, %d failed' % (count[0], len(failures)))
for f in failures: print('  FAIL', f)
print('ALL OK' if not failures else 'FAILED')
sys.exit(1 if failures else 0)
