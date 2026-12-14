# The mix engine's pan, mute in a mix, limiter read-out for each player's mix and the meter before the Main mix volume
# (docs/mixes-headroom-plan.md, the engine part; no screen and no phone command is driven here except Copy mix from,
# which the Mixes tab owns).
#
#  1. The app's own check of the two audio-thread stages, with no audio device (`--test-mix`): the pan law, centre
#     gains bit for bit what they were without a pan, left/right/muted/single-output mixes sample for sample, a pan
#     moved while it sounds is ramped, each mix's limiter, the meter before the volume.
#  2. Over a silent test copy, with a quiet tone in place of a plain player's input, listening to the Main mix and to
#     players' mixes: a band saved before there was a pan loads at the centre and its file gains no attribute; the
#     centre is the level it was; left and right follow the law at -1, 0, +1 and half way; each mix's pan is its own;
#     mute in a mix silences that mix only; a channel turned down in the Main mix still shows on its meter before the
#     volume; a mix that is too loud lights its own limiter and nobody else's; a mix (and the Main mix) on a single
#     output ignores its pans and keeps them; pans and mutes are saved and loaded (session.xml, levels.xml), kept in
#     scenes, copied by Copy mix from and put back by Undo copy, and come back with a saved player; a recorded track
#     plays at its own pan and is not moved by its player's Main mix pan (docs/stage4-plan.md 1.1; the level and pan a
#     wet track is made with: Tests/track_kept_level.py).
#
# A band of the check's own (lr.own_band, as Tests/phone_pan.py); nothing of the real band is read.
# Silent test copy, its own data folder (Tests/lr.py); never the real app. Set and read through `do engine ...`
# (Source/Studio/StudioTest.cpp) and heard through the Studio's test capture ({mix: a player's id} for their mix).
#   python3 Tests/mixer_pan.py
import json, math, os, shutil, struct, subprocess, sys, time, wave, xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-pan'
SR = lr.SR
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)

def start_copy():
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False)
    time.sleep(3)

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

def engine(*words):
    return run(*['do engine ' + w for w in words])

def dump():
    f = DRIVE + '/engine.json'
    if os.path.exists(f): os.remove(f)
    run('do engine dump ' + f)
    return json.load(open(f))

def channel(d, i): return next(c for c in d['channels'] if c['id'] == i)
def mix(d, o): return next(m for m in d['mixes'] if m['owner'] == o)
def send(d, o, i): return next(s for s in mix(d, o)['sends'] if s['id'] == i)
def triple(s): return (round(s['db'], 3), round(s['pan'], 3), bool(s['mutedHere']))
def near(a, b, t=0.01): return abs(a - b) <= t
def db(x): return 20 * math.log10(x + 1e-12)

def heard(of=None, rolling=False):
    """how loud each side is, as (left, right) peak amplitudes of a steady tone: of the Main mix, or of a player's mix
    ({mix: id}). rolling: while the song plays (for a recorded track), else as the band stands"""
    f = lr.WORK + '/pan.wav'
    if os.path.exists(f): os.remove(f)
    c = dict(seconds=4.0)
    if of is not None: c['mix'] = of
    if rolling:
        lr.studio('locate', pos=0); lr.studio('capture', **c); lr.studio('play'); time.sleep(1.6); lr.studio('stop', wait=0.4)
    else:
        lr.studio('capture', always=True, **c); time.sleep(0.8)
    lr.studio('capture', file=f, wait=0.5)
    try: sides = lr.readwav(f)
    except Exception: return (0.0, 0.0)
    out = []
    for side in sides[:2]:
        seg = side[SR // 2: SR // 2 + SR // 4] if rolling else side[-(SR // 3):-(SR // 20)]   # (well after any ramp, and before the stop)
        out.append(math.sqrt(2 * sum(x * x for x in seg) / max(1, len(seg))))                  # (a sine's peak from its mean square)
    return tuple(out)

SILENT = 1e-5   # -100 dB
def is_level(x, want, tol=0.15): return x > SILENT and abs(db(x) - db(want)) < tol
def show(pair): return 'left %.1f dB, right %.1f dB' % (db(pair[0]), db(pair[1]))

def wait_saved(test, seconds=25):
    """until the copy's autosave has written session.xml the way `test` wants (it saves a few seconds after a change)"""
    for _ in range(int(seconds * 2)):
        try:
            if test(ET.fromstring(lr.session_text())): return True
        except ET.ParseError: pass
        time.sleep(0.5)
    return False

def saved_member(root, i): return next((m for m in root.findall('Member') if m.get('id') == str(i)), None)
def saved_send(root, o, i):
    m = saved_member(root, o)
    return None if m is None else next((s for s in m.findall('Send') if s.get('to') == str(i)), None)

# ---------------------------------------------------------------------------------------------------------------
# 1. the two audio-thread stages by themselves, with no audio device
print('--- the stages by themselves (--test-mix)')
out = lr.once(['--test-mix'])
lines = [l for l in out.splitlines() if l.startswith('MIXPAN ')]
check('--test-mix reported its pan and mute cases (%d lines)' % len(lines), len(lines) >= 25, out[-400:])
for l in lines:
    check(l[len('MIXPAN '):].rsplit(':', 1)[0], l.endswith(': ok'), l)
old_line = next((l for l in out.splitlines() if l.startswith('MIXER ')), '')
check('and its older cases still read as expected (mix 1 0.25, mix 2 at the ceiling, mix 3 0.4)',
      'main 0.000, mix 0 0.000, mix 1 0.250, mix 2 0.891, mix 3 0.400' in old_line, old_line)

# ---------------------------------------------------------------------------------------------------------------
# 2. the engine in a silent copy
# A band of the check's own (lr.own_band): Tests/fixtures/stage_old_session.xml's first three players, a made-up band saved before
# there was a pan (no plugins, no inputs, no Send, no pan and no mute in a mix in it). Nothing of the real band is read, not its
# band, plugin list, audio settings or levels (owner, 2026-12-12: made-up only; as Tests/phone_pan.py).
root = ET.parse(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fixtures', 'stage_old_session.xml')).getroot()
for extra in [m for m in root.findall('Member') if m.get('owner') != '0'][:]: root.remove(extra)
for extra in root.findall('Member')[3:]: root.remove(extra)
for scene in root.findall('Scene'): root.remove(scene)   # (the fixture's own scenes: the check keeps its own)
for m in root.iter('Member'):
    m.attrib.pop('pan', None)
    for s_ in m.findall('Send'): s_.attrib.pop('pan', None); s_.attrib.pop('muted', None)
lr.own_band(session=ET.tostring(root, encoding='unicode'))
old_sends = len(root.findall('Member/Send'))

start_copy()
try:
    print('--- a band saved before there was a pan')
    d = dump()
    band = [c['id'] for c in d['channels']]
    check('the old band loaded (%d channels, %d send levels in its file)' % (len(band), old_sends), len(band) > 0)
    check('every channel is at the centre of the Main mix', all(c['pan'] == 0 for c in d['channels']), [(c['id'], c['pan']) for c in d['channels']])
    check('and its Main mix gain is the same on both sides: its volume alone',
          all(c['gainLeft'] == c['gainRight'] and near(c['gainLeft'], 0.0 if c['gainDb'] <= -60 else 10 ** (c['gainDb'] / 20), 1e-5) for c in d['channels']))
    check('every send of every mix is at the centre and not muted in that mix',
          all(s['pan'] == 0 and not s['mutedHere'] for m in d['mixes'] for s in m['sends']))
    check('and has the same gain on both sides', all(s['gainLeft'] == s['gainRight'] for m in d['mixes'] for s in m['sends']))

    # Only a quiet made-up tone is heard: the band's own channels are muted for everyone, and three plain players are
    # added (no plugin, no input): S plays the tone, B and C listen. Each has a mix of their own.
    for i in band: lr.cmd(a='mute', id=i, on=True)
    for _ in range(3): lr.cmd(a='plainMember', wait=0.3)
    d = dump()
    new = [c['id'] for c in d['channels'] if c['id'] not in band]
    check('three plain players were added', len(new) == 3, new)
    S, B, C = new
    uid = {c['id']: c['uid'] for c in d['channels']}
    check('each of them has a mix (the band has room for them)', all(mix(d, o)['mixIndex'] >= 0 for o in new), [(o, mix(d, o)['mixIndex']) for o in new])
    stereo = next((c for c in d['outputChoices'] if c >= 1000), None)
    single = next((c for c in d['outputChoices'] if c < 1000), None)
    check('the device offers a stereo pair and a single output (%s, %s)' % (stereo, single), stereo is not None and single is not None, d['outputChoices'])
    for o in new: lr.cmd(a='mixOutput', owner=o, code=stereo)
    run('do engine mainoutput %d' % stereo)
    lr.studio('new', name='Pan %d' % (time.time() % 100000), wait=1.0)   # an empty song: nothing recorded plays under the tone
    TONE = 0.1
    def tone(level=TONE): lr.studio('signal', member=S, mode='sine', level=level, frequency=440, period=1, delay=0, wait=0.3)
    tone()

    # no pan or mute was set yet, but the band changed (mutes, new players): the file is written, and still has neither
    wrote = wait_saved(lambda r: saved_member(r, C) is not None and saved_member(r, C).get('mixOutput') == str(stereo))
    r = ET.fromstring(lr.session_text())
    check('the band was saved again, and with every pan at the centre the file has no pan attribute',
          wrote and all(m.get('pan') is None for m in r.findall('Member')) and all(s.get('pan') is None and s.get('muted') is None for s in r.findall('Member/Send')))

    print('--- the centre is the level it was')
    main0 = heard(); b0 = heard(B); c0 = heard(C); s0 = heard(S)
    check('the tone reaches the Main mix at its own level on both sides (%s)' % show(main0), is_level(main0[0], TONE) and is_level(main0[1], TONE))
    for who, got in (('B', b0), ('C', c0), ('S, its player,', s0)):
        check('and %s\'s mix the same (%s)' % (who, show(got)), is_level(got[0], TONE) and is_level(got[1], TONE))
    check('left and right are alike to the sample at the centre', near(db(main0[0]), db(main0[1]), 0.001) and near(db(b0[0]), db(b0[1]), 0.001))

    print('--- left and right follow the law, in a player\'s mix')
    for pan, left, right in ((-1, 1.0, 0.0), (1, 0.0, 1.0), (-0.5, 1.0, 0.5), (0.5, 0.5, 1.0), (0.25, 0.75, 1.0), (0, 1.0, 1.0)):
        engine('sendpan %d %d %s' % (B, S, pan)); time.sleep(0.2)
        got = heard(B)
        ok = all((g < SILENT) if want == 0 else is_level(g, TONE * want) for g, want in zip(got, (left, right)))
        check('pan %+.2f in B\'s mix: left x%.2f, right x%.2f (%s)' % (pan, left, right, show(got)), ok)
        s = send(dump(), B, S)
        check('   and the engine says so (pan %s, gains %.3f %.3f)' % (s['pan'], s['gainLeft'], s['gainRight']),
              near(s['pan'], pan, 1e-6) and near(s['gainLeft'], left, 1e-6) and near(s['gainRight'], right, 1e-6))
    engine('sendpan %d %d 5' % (B, S)); check('a pan past the end is the end', send(dump(), B, S)['pan'] == 1)
    engine('sendpan %d %d -9' % (B, S)); check('on either side', send(dump(), B, S)['pan'] == -1)
    engine('sendpan %d -2 0.5' % B); check('the song\'s playback has no pan: setting one is refused', send(dump(), B, -2)['pan'] == 0)

    print('--- each mix\'s pan is its own')
    engine('sendpan %d %d -1' % (B, S)); time.sleep(0.2)
    b = heard(B); c = heard(C); s = heard(S); m = heard()
    check('B has the tone fully left (%s)' % show(b), is_level(b[0], TONE) and b[1] < SILENT)
    check('C still has it in the centre (%s)' % show(c), is_level(c[0], TONE) and is_level(c[1], TONE))
    check('so does its own player (%s)' % show(s), is_level(s[0], TONE) and is_level(s[1], TONE))
    check('and the Main mix (%s)' % show(m), is_level(m[0], TONE) and is_level(m[1], TONE))
    d = dump()
    check('the engine holds one pan for it in B\'s mix and none anywhere else',
          send(d, B, S)['pan'] == -1 and send(d, C, S)['pan'] == 0 and send(d, S, S)['pan'] == 0 and channel(d, S)['pan'] == 0)

    print('--- left and right follow the law, in the Main mix')
    for pan, left, right in ((1, 0.0, 1.0), (-1, 1.0, 0.0), (0.5, 0.5, 1.0), (0, 1.0, 1.0)):
        engine('pan %d %s' % (S, pan)); time.sleep(0.2)
        got = heard()
        ok = all((g < SILENT) if want == 0 else is_level(g, TONE * want) for g, want in zip(got, (left, right)))
        check('pan %+.2f in the Main mix: left x%.2f, right x%.2f (%s)' % (pan, left, right, show(got)), ok)
    engine('pan %d 1' % S); time.sleep(0.2)
    m = heard(); b = heard(B); c = heard(C)
    check('fully right in the Main mix (%s)...' % show(m), m[0] < SILENT and is_level(m[1], TONE))
    check('...B still has it fully left: the Main mix pan reaches nobody\'s own mix (%s)' % show(b), is_level(b[0], TONE) and b[1] < SILENT)
    check('...and C in the centre (%s)' % show(c), is_level(c[0], TONE) and is_level(c[1], TONE))
    lr.cmd(a='volume', id=S, db=-6, wait=0.4); m = heard()
    check('the Main mix volume and pan work together: -6 dB on the right, nothing on the left (%s)' % show(m), m[0] < SILENT and is_level(m[1], TONE * 10 ** (-6 / 20)))
    lr.cmd(a='send', owner=B, id=S, db=-12, wait=0.4); b = heard(B)
    check('and a send level with that mix\'s pan: -12 dB on the left (%s)' % show(b), is_level(b[0], TONE * 10 ** (-12 / 20)) and b[1] < SILENT)
    check('moving the level kept the pan', send(dump(), B, S)['pan'] == -1)
    lr.cmd(a='send', owner=B, id=S, db=0); lr.cmd(a='volume', id=S, db=0); engine('pan %d 0' % S, 'sendpan %d %d 0' % (B, S)); time.sleep(0.3)

    print('--- mute in a mix')
    engine('sendmute %d %d on' % (B, S)); time.sleep(0.3)
    b = heard(B); c = heard(C); s = heard(S); m = heard()
    check('muted in B\'s mix: B hears nothing of it (%s)' % show(b), b[0] < SILENT and b[1] < SILENT)
    check('C hears it as before (%s)' % show(c), is_level(c[0], TONE) and is_level(c[1], TONE))
    check('so does its own player (%s)' % show(s), is_level(s[0], TONE) and is_level(s[1], TONE))
    check('and the Main mix (%s)' % show(m), is_level(m[0], TONE) and is_level(m[1], TONE))
    d = dump()
    check('it is muted in B\'s mix only, and not "muted for everyone"',
          send(d, B, S)['mutedHere'] and not send(d, C, S)['mutedHere'] and not send(d, S, S)['mutedHere'] and not channel(d, S)['muted'])
    check('its level and pan in B\'s mix are kept while it is muted there', near(send(d, B, S)['db'], 0) and send(d, B, S)['pan'] == 0 and send(d, B, S)['gainLeft'] == 0 and send(d, B, S)['gainRight'] == 0)
    engine('sendpan %d %d -0.5' % (B, S)); lr.cmd(a='send', owner=B, id=S, db=-6, wait=0.3)
    b = heard(B)
    check('moving its level and pan there does not unmute it (%s)' % show(b), b[0] < SILENT and b[1] < SILENT and send(dump(), B, S)['mutedHere'])
    engine('sendmute %d %d off' % (B, S)); time.sleep(0.3); b = heard(B)
    check('unmuted, it is back where it was put: -6 dB, half left (%s)' % show(b), is_level(b[0], TONE * 10 ** (-6 / 20)) and is_level(b[1], TONE * 0.5 * 10 ** (-6 / 20)))
    lr.cmd(a='send', owner=B, id=S, db=0); engine('sendpan %d %d 0' % (B, S)); time.sleep(0.3)
    engine('sendmute %d -2 on' % B); check('the song\'s playback can be muted in a mix too', send(dump(), B, -2)['mutedHere'])
    engine('sendmute %d -2 off' % B)

    print('--- the meter before the Main mix volume')
    time.sleep(0.5); d = dump()
    check('at 0 dB both meters show the tone (after %.3f, before %.3f)' % (channel(d, S)['level'], channel(d, S)['sendLevel']),
          near(channel(d, S)['level'], TONE, 0.01) and near(channel(d, S)['sendLevel'], TONE, 0.01))
    lr.cmd(a='volume', id=S, db=-60, wait=1.2); d = dump()
    check('turned right down in the Main mix, the Main mix meter shows nothing (%.4f)' % channel(d, S)['level'], channel(d, S)['level'] < 0.001)
    check('but the meter for the players\' mixes still shows it (%.3f)' % channel(d, S)['sendLevel'], near(channel(d, S)['sendLevel'], TONE, 0.01))
    check('and B\'s mix still carries it (%.3f)' % mix(d, B)['level'], near(mix(d, B)['level'], TONE, 0.01))
    b = heard(B); m = heard()
    check('B hears it at full level, the Main mix not at all (%s; Main %s)' % (show(b), show(m)), is_level(b[0], TONE) and is_level(b[1], TONE) and m[0] < SILENT and m[1] < SILENT)
    engine('pan %d -1' % S); time.sleep(0.6); d = dump()
    check('the Main mix pan does not move that meter either (%.3f)' % channel(d, S)['sendLevel'], near(channel(d, S)['sendLevel'], TONE, 0.01))
    engine('pan %d 0' % S)
    lr.cmd(a='mute', id=S, on=True, wait=1.2); d = dump()
    check('muted for everyone, it shows nothing: nobody hears it (%.4f)' % channel(d, S)['sendLevel'], channel(d, S)['sendLevel'] < 0.001)
    lr.cmd(a='mute', id=S, on=False, wait=0.5)

    print('--- each mix\'s own limiter')
    time.sleep(1.0); d = dump()
    check('with a quiet tone no limiter works (Main %.2f, B %.2f, C %.2f dB)' % (d['limiterDb'], mix(d, B)['limiterDb'], mix(d, C)['limiterDb']),
          d['limiterDb'] == 0 and mix(d, B)['limiterDb'] == 0 and mix(d, C)['limiterDb'] == 0)
    lr.cmd(a='send', owner=C, id=S, db=-20)
    tone(1.5); time.sleep(1.0); d = dump()   # (the Main mix volume is still right down: the Main mix has nothing to limit)
    want = db(1.5 / 0.891)
    check('a tone too loud for B\'s mix: B\'s limiter works by about %.1f dB (%.2f)' % (want, mix(d, B)['limiterDb']), near(mix(d, B)['limiterDb'], want, 0.5))
    check('C, who has it 20 dB down, has an idle limiter (%.2f)' % mix(d, C)['limiterDb'], mix(d, C)['limiterDb'] == 0)
    check('and so has the Main mix, where it is turned down (%.2f)' % d['limiterDb'], d['limiterDb'] == 0)
    b = heard(B)
    check('B\'s mix is held at the ceiling (%s)' % show(b), max(b) < 0.9 * math.sqrt(2) and max(b) > 0.5)
    lr.cmd(a='mixLevel', owner=B, db=-10, wait=1.5); d = dump()
    check('with B\'s mix level pulled down its limiter lets go (%.2f)' % mix(d, B)['limiterDb'], mix(d, B)['limiterDb'] == 0)
    lr.cmd(a='mixLevel', owner=B, db=0); lr.cmd(a='send', owner=C, id=S, db=0); tone(); lr.cmd(a='volume', id=S, db=0, wait=1.5)
    d = dump()
    check('back to the quiet tone, every limiter is idle again', d['limiterDb'] == 0 and mix(d, B)['limiterDb'] == 0 and mix(d, C)['limiterDb'] == 0)

    print('--- a mix on a single output')
    engine('sendpan %d %d -1' % (B, S)); lr.cmd(a='mixOutput', owner=B, code=single, wait=0.5)
    d = dump(); b = heard(B)
    check('B\'s mix plays from one output: the engine says so', mix(d, B)['mono'] and not mix(d, C)['mono'] and not d['mainMono'])
    check('its pan is kept (-1) but not used: the same gain on both sides', send(d, B, S)['pan'] == -1 and send(d, B, S)['gainLeft'] == 1 and send(d, B, S)['gainRight'] == 1)
    check('and the tone is at its full level there, not 6 dB down (%s)' % show(b), is_level(b[0], TONE) and is_level(b[1], TONE))
    engine('sendpan %d %d 0.5' % (B, S)); b = heard(B)
    check('a pan set meanwhile changes nothing heard (%s) and is kept' % show(b), is_level(b[0], TONE) and is_level(b[1], TONE) and send(dump(), B, S)['pan'] == 0.5)
    engine('sendmute %d %d on' % (B, S)); time.sleep(0.3); b = heard(B)
    check('mute in this mix still works there (%s)' % show(b), b[0] < SILENT and b[1] < SILENT)
    engine('sendmute %d %d off' % (B, S), 'sendpan %d %d -1' % (B, S))
    lr.cmd(a='mixOutput', owner=B, code=stereo, wait=0.5); b = heard(B)
    check('back on a stereo pair the pan is back: fully left (%s)' % show(b), is_level(b[0], TONE) and b[1] < SILENT and not mix(dump(), B)['mono'])
    engine('pan %d 1' % S); run('do engine mainoutput %d' % single, 'wait 400')
    d = dump(); m = heard(); b = heard(B)
    check('the Main mix on one output: the engine says so, and its pan is kept (1) but not used', d['mainMono'] and channel(d, S)['pan'] == 1 and channel(d, S)['gainLeft'] == 1 and channel(d, S)['gainRight'] == 1)
    check('the tone is on both sides of the Main mix at full level (%s)' % show(m), is_level(m[0], TONE) and is_level(m[1], TONE))
    check('B\'s stereo mix is not touched by that (%s)' % show(b), is_level(b[0], TONE) and b[1] < SILENT)
    run('do engine mainoutput %d' % stereo, 'wait 400'); m = heard()
    check('back on a stereo pair the Main mix pan is back: fully right (%s)' % show(m), m[0] < SILENT and is_level(m[1], TONE) and not dump()['mainMono'])

    print('--- a recorded track plays at its own pan: its player\'s Main mix pan does not move it')
    lr.studio('signal', member=S, mode='off', period=1, delay=0, wait=0.3)
    clip = lr.WORK + '/pan-tone.wav'; w = wave.open(clip, 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(SR)
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * TONE * math.sin(2 * math.pi * 300 * i / SR)))[:3] for i in range(SR * 3))); w.close()
    lr.studio('addTrack', name='S take', kind='audio', source='wet', member=S, wait=0.4)
    t = next(x for x in lr.get('/state')['studio']['tracks'] if x['name'] == 'S take')
    lr.studio('addClip', track=t['id'], file=clip, start=0, length=SR * 3, offset=0, wait=0.8)
    engine('pan %d 0' % S); time.sleep(0.3); m = heard(rolling=True)
    check('at the centre the take plays at its level on both sides (%s)' % show(m), is_level(m[0], TONE, 0.3) and is_level(m[1], TONE, 0.3))
    engine('pan %d -1' % S); time.sleep(0.3); m = heard(rolling=True)
    check('its player fully left in the Main mix: the take still plays on both sides (%s)' % show(m), is_level(m[0], TONE, 0.3) and is_level(m[1], TONE, 0.3))
    engine('pan %d 0.5' % S); time.sleep(0.3); m = heard(rolling=True)
    check('its player half right: the same (%s)' % show(m), is_level(m[0], TONE, 0.3) and is_level(m[1], TONE, 0.3))
    lr.studio('set', track=t['id'], name='pan', value=-1.0, wait=0.3); engine('pan %d 1' % S); time.sleep(0.3); m = heard(rolling=True)
    check('the track\'s own pan places it, alone: track left and its player right in the room, the take is on the left only (%s)' % show(m), is_level(m[0], TONE, 0.3) and m[1] < SILENT)
    lr.studio('set', track=t['id'], name='pan', value=0.5, wait=0.3); m = heard(rolling=True)
    check('the track half right: the left at half (%s)' % show(m), is_level(m[0], TONE * 0.5, 0.3) and is_level(m[1], TONE, 0.3))
    lr.studio('set', track=t['id'], name='pan', value=0.0, wait=0.3); lr.studio('set', track=t['id'], name='member', value='', wait=0.4); m = heard(rolling=True)
    check('a track of no one plays the same (%s)' % show(m), is_level(m[0], TONE, 0.3) and is_level(m[1], TONE, 0.3))
    lr.studio('set', track=t['id'], name='mute', value=True, wait=0.3)
    engine('pan %d 0' % S, 'sendpan %d %d 0' % (B, S)); tone()

    print('--- saving and loading')
    # S -0.5 in the Main mix; in B's mix S at 0.25; in C's mix S fully left and muted there, and B placed (0.75) with a
    # level that was never moved; the song's playback muted in C's mix
    engine('pan %d -0.5' % S, 'sendpan %d %d 0.25' % (B, S), 'sendpan %d %d -1' % (C, S), 'sendmute %d %d on' % (C, S),
           'sendpan %d %d 0.75' % (C, B), 'sendmute %d -2 on' % C)
    kept = dump()
    def as_wanted(r):
        m, a, b, c = saved_member(r, S), saved_send(r, B, S), saved_send(r, C, S), saved_send(r, C, B)
        song = saved_send(r, C, -2)
        return (m is not None and m.get('pan') is not None and a is not None and a.get('pan') is not None and b is not None and b.get('muted') is not None
                and c is not None and song is not None and song.get('muted') is not None)
    check('the changes reached session.xml (autosave)', wait_saved(as_wanted))
    r = ET.fromstring(lr.session_text())
    check('session.xml: pan on the Member (-0.5)', near(float(saved_member(r, S).get('pan', 'nan')), -0.5, 1e-6))
    check('session.xml: pan on B\'s Send (0.25), and no muted there', near(float(saved_send(r, B, S).get('pan', 'nan')), 0.25, 1e-6) and saved_send(r, B, S).get('muted') is None)
    check('session.xml: pan (-1) and muted on C\'s Send', near(float(saved_send(r, C, S).get('pan', 'nan')), -1, 1e-6) and saved_send(r, C, S).get('muted') == '1')
    check('session.xml: a Send is written for a pan whose level was never moved (0.75, 0 dB)',
          saved_send(r, C, B) is not None and near(float(saved_send(r, C, B).get('pan', 'nan')), 0.75, 1e-6) and near(float(saved_send(r, C, B).get('db', 'nan')), 0, 1e-6))
    check('session.xml: the song\'s Send is muted in C\'s mix, with no pan', saved_send(r, C, -2) is not None and saved_send(r, C, -2).get('muted') == '1' and saved_send(r, C, -2).get('pan') is None)
    check('session.xml: a channel at the centre has no pan attribute', saved_member(r, B).get('pan') is None and saved_member(r, C).get('pan') is None)
    check('session.xml: a send at the centre has none, nor a muted one', all(s.get('pan') is None and s.get('muted') is None for s in saved_member(r, S).findall('Send')))
    lv = {l.get('between'): l for l in ET.parse(lr.DATA + '/levels.xml').getroot().findall('Level')}
    key = lambda o, i: uid[o] + '|' + uid[i]
    check('levels.xml: the pan between two people is beside their level (B has S at 0.25, C has B at 0.75)',
          key(B, S) in lv and near(float(lv[key(B, S)].get('pan', 'nan')), 0.25, 1e-6) and key(C, B) in lv and near(float(lv[key(C, B)].get('pan', 'nan')), 0.75, 1e-6))
    check('levels.xml: no mute is kept there', all(l.get('muted') is None for l in lv.values()))

    pid = int(open(lr.WORK + '/pid').read())
    lr.stop()
    start_copy()
    check('the copy was started again', int(open(lr.WORK + '/pid').read()) != pid)
    d = dump()
    check('after a restart the Main mix pan is kept (-0.5)', near(channel(d, S)['pan'], -0.5, 1e-6))
    for o in (S, B, C):
        check('after a restart every send of %d\'s mix is as it was (level, pan, mute in this mix)' % o,
              all(triple(send(d, o, s['id'])) == triple(s) for s in mix(kept, o)['sends']),
              [(s['id'], triple(s), triple(send(d, o, s['id']))) for s in mix(kept, o)['sends'] if triple(send(d, o, s['id'])) != triple(s)])
    check('and the channels nobody placed are still at the centre', all(c['pan'] == 0 for c in d['channels'] if c['id'] != S))
    lr.studio('new', name='Pan again %d' % (time.time() % 100000), wait=1.0)
    tone(); time.sleep(0.3)
    m = heard(); b = heard(B); c = heard(C)
    check('heard again: half left in the Main mix (%s)' % show(m), is_level(m[0], TONE) and is_level(m[1], TONE * 0.5))
    check('a quarter right in B\'s mix (%s)' % show(b), is_level(b[0], TONE * 0.75) and is_level(b[1], TONE))
    check('still muted in C\'s mix (%s)' % show(c), c[0] < SILENT and c[1] < SILENT)

    print('--- scenes')
    lr.cmd(a='scene', n=-1, wait=1.0)   # the band as it stands, kept as a scene
    kept = dump()
    engine('pan %d 0.9' % S, 'sendpan %d %d -0.7' % (B, S), 'sendmute %d %d on' % (B, S), 'sendmute %d %d off' % (C, S), 'sendpan %d %d 0' % (C, B), 'sendpan %d %d 0.3' % (S, C))
    d = dump()
    check('changed after the scene was kept', near(channel(d, S)['pan'], 0.9, 1e-6) and send(d, B, S)['mutedHere'] and not send(d, C, S)['mutedHere'])
    lr.cmd(a='scene', n=0, wait=3.0)
    d = dump()
    check('recalling the scene puts the Main mix pan back (-0.5: %s)' % channel(d, S)['pan'], near(channel(d, S)['pan'], -0.5, 1e-6))
    for o in (S, B, C):
        check('and every send of %d\'s mix: level, pan and mute in this mix' % o, all(triple(send(d, o, s['id'])) == triple(s) for s in mix(kept, o)['sends']),
              [(s['id'], triple(s), triple(send(d, o, s['id']))) for s in mix(kept, o)['sends'] if triple(send(d, o, s['id'])) != triple(s)])
    time.sleep(0.3); m = heard(); b = heard(B); c = heard(C)
    check('heard: half left in the Main mix, a quarter right for B, muted for C (%s; %s; %s)' % (show(m), show(b), show(c)),
          is_level(m[0], TONE) and is_level(m[1], TONE * 0.5) and is_level(b[0], TONE * 0.75) and is_level(b[1], TONE) and max(c) < SILENT)

    print('--- Copy mix from, and Undo copy')
    lr.cmd(a='send', owner=C, id=S, db=-6); lr.cmd(a='send', owner=B, id=C, db=-3, wait=0.3)
    run('do mixertab mix %d' % B, 'wait 400', 'do mixertab fader -2 -9', 'wait 200')
    before = dump(); ids = [s['id'] for s in mix(before, B)['sends']]
    check('B\'s and C\'s mixes differ before the copy (S: %s and %s)' % (triple(send(before, B, S)), triple(send(before, C, S))), triple(send(before, B, S)) != triple(send(before, C, S)))
    check('copying C\'s mix into B\'s', run('do mixertab copy %d' % C, 'wait 300'))
    d = dump()
    check('B now has every channel as C has it: level, pan and mute in this mix',
          all(triple(send(d, B, i)) == triple(send(before, C, i)) for i in ids), [(i, triple(send(d, B, i)), triple(send(before, C, i))) for i in ids if triple(send(d, B, i)) != triple(send(before, C, i))])
    check('S came over at -6 dB, fully left and muted in this mix', triple(send(d, B, S)) == (-6.0, -1.0, True))
    check('C\'s own mix was not changed by it', all(triple(send(d, C, i)) == triple(send(before, C, i)) for i in ids))
    b = heard(B)
    check('and B hears it so: nothing of the tone (%s)' % show(b), max(b) < SILENT)
    check('Undo copy', run('do mixertab undocopy', 'wait 300'))
    d = dump()
    check('puts back every level, pan and mute B had', all(triple(send(d, B, i)) == triple(send(before, B, i)) for i in ids),
          [(i, triple(send(d, B, i)), triple(send(before, B, i))) for i in ids if triple(send(d, B, i)) != triple(send(before, B, i))])
    b = heard(B)
    check('and B hears the tone a quarter right again (%s)' % show(b), is_level(b[0], TONE * 0.75) and is_level(b[1], TONE))
    # from the Main mix: its levels and pans, every mute in this mix cleared, the song's level kept
    lr.cmd(a='volume', id=C, db=-4); engine('pan %d 0.4' % C, 'sendmute %d %d on' % (B, C), 'sendmute %d -2 on' % B); time.sleep(0.3)
    before = dump()
    check('copying the Main mix into B\'s', run('do mixertab copy 0', 'wait 300'))
    d = dump()
    members = [i for i in ids if i != -2]
    check('B has every channel at its Main mix level and pan, none muted in this mix',
          all(triple(send(d, B, i)) == (round(channel(before, i)['gainDb'], 3), round(channel(before, i)['pan'], 3), False) for i in members),
          [(i, triple(send(d, B, i)), channel(before, i)['gainDb'], channel(before, i)['pan']) for i in members])
    check('S at 0 dB half left, C at -4 dB and 0.4 right', triple(send(d, B, S)) == (0.0, -0.5, False) and triple(send(d, B, C)) == (-4.0, 0.4, False))
    check('the song\'s playback keeps its level (-9 dB) and is no longer muted in this mix', triple(send(d, B, -2)) == (-9.0, 0.0, False), triple(send(d, B, -2)))
    check('the Main mix itself was not changed', all(channel(d, i)['pan'] == channel(before, i)['pan'] and channel(d, i)['gainDb'] == channel(before, i)['gainDb'] for i in members))
    b = heard(B); m = heard()
    check('B now hears the tone as the Main mix has it (%s; Main %s)' % (show(b), show(m)), near(db(b[0]), db(m[0]), 0.15) and near(db(b[1]), db(m[1]), 0.15))
    check('Undo copy', run('do mixertab undocopy', 'wait 300'))
    d = dump()
    check('puts back every level, pan and mute B had, the mutes too', all(triple(send(d, B, i)) == triple(send(before, B, i)) for i in ids) and send(d, B, C)['mutedHere'] and send(d, B, -2)['mutedHere'],
          [(i, triple(send(d, B, i)), triple(send(before, B, i))) for i in ids if triple(send(d, B, i)) != triple(send(before, B, i))])
    engine('sendmute %d %d off' % (B, C), 'sendmute %d -2 off' % B)
    run('do mixertab mix 0', 'wait 300')

    print('--- a saved player leaves and comes back')
    # S has C a little left and B muted in their own mix; B has S a quarter right (0.25) and, just now, muted
    engine('sendpan %d %d -0.3' % (S, C), 'sendmute %d %d on' % (S, B), 'sendmute %d %d on' % (B, S)); time.sleep(0.3)
    lr.cmd(a='removeMember', owner=S, save=True, wait=1.5)
    d = dump()
    check('S has left', all(c['id'] != S for c in d['channels']))
    lr.cmd(a='addSaved', uid=uid[S], wait=2.0)
    d = dump()
    back = next((c['id'] for c in d['channels'] if c['uid'] == uid[S]), None)
    check('and is back, under a new number (%s, was %s)' % (back, S), back is not None and back != S)
    if back is not None:
        check('B has them where they were placed (0.25: %s)' % send(d, B, back)['pan'], near(send(d, B, back)['pan'], 0.25, 1e-6))
        check('but not muted in B\'s mix: nobody comes back silenced in someone\'s ears', not send(d, B, back)['mutedHere'])
        check('their place in the Main mix came back with them (-0.5: %s)' % channel(d, back)['pan'], near(channel(d, back)['pan'], -0.5, 1e-6))
        check('and their own mix: C a little left (-0.3: %s), B still muted there' % send(d, back, C)['pan'], near(send(d, back, C)['pan'], -0.3, 1e-6) and send(d, back, B)['mutedHere'])
        lr.cmd(a='mixOutput', owner=back, code=stereo)
        lr.studio('signal', member=back, mode='sine', level=TONE, frequency=440, period=1, delay=0, wait=0.4)
        b = heard(B)
        check('B hears them a quarter right (%s)' % show(b), is_level(b[0], TONE * 0.75) and is_level(b[1], TONE))
        lr.studio('signal', member=back, mode='off', period=1, delay=0, wait=0.2)

    st = lr.get('/state')['studio']
    print('   (the audio thread over the whole run since the restart: %s late blocks, %s underruns)' % (st.get('lateBlocks'), st.get('underruns')))
finally:
    lr.stop()

for _ in range(20):
    out = subprocess.run(['ps', '-axo', 'pid,command'], capture_output=True, text=True).stdout
    left = [l for l in out.splitlines() if l.strip().split(' ', 1)[-1].startswith(lr.APP)]
    if not left: break
    time.sleep(0.5)
check('no test copy is left running', not left)
print('\n%d checks, %s' % (count[0], 'all passed' if not failures else '%d FAILED:' % len(failures)))
for f in failures: print('   ' + f)
sys.exit(1 if failures else 0)
