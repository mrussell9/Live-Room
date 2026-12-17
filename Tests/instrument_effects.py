# An instrument's effects: up to four effect plugins after its plugin, or after its input when it has no plugin
# (Direct, "DI"). Engine::addEffect, removeEffect, moveEffect, setEffectOn, loadEffectAgain, chainLatency; the
# phones' `effectOn` and `rig[].effects`; <Effect> in the band's file and in scenes.
#
# A silent test copy of a made-up band (Tests/fixtures/effects_band.xml: Ada's guitar with no plugin, Ben's bass on the
# built-in amp), never the real app, and nothing is heard. The effects are the test copy's own (Source/TestEffect.h):
# each delays by a known number of samples, then multiplies by Gain, then holds the sound within Ceiling, so two in a
# chain say which came first; one kind is 300 samples late with a bypass of its own, one 300 late with none. A made-up
# tone or made-up impulses stand in for Ada's input (the Studio's `signal`), and the Main mix is kept in memory
# (`capture`): levels are read from that, to the sample.
#   1. what an effect slot offers; a band from before effects has none
#   2. DI and an effect; an effect after the amp
#   3. order: Gain then Ceiling against Ceiling then Gain; moved, and the order in /state
#   4. on and off (the phones' effectOn); what is heard while one is moved: a short fade, no click
#   5. the chain's delay: counted for an effect that is off where the plugin bypasses itself, not where the graph
#      passes the sound round it
#   6. refused as during a take (the engine's rule alone, `pretendTake`)
#   7. a real band take: add, remove, move and Load it again refused; wet and dry in time with each other and with
#      the timeline, with late effects on, and again with the one that has no bypass switched off
#   8. a missing effect: named, passed over, kept; at most four
#   9. scenes: the same chain keeps running and takes its switches; another chain is loaded; refused during a take
#  10. saved, and read again: the chain, its order, its switches and its settings
#   python3 Tests/instrument_effects.py
import glob, json, math, os, re, struct, sys, time, wave
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

PLAIN, LATE, LATE_HARD = 'Test effect', 'Late test effect', 'Late test effect, no bypass'
NOWHERE = 'No plugin (Tests/lr.py own_band)'   # the one entry of the made-up plugin list: a VST3 effect whose file is not there
LATE_BY = 300
TONE = 0.1          # the made-up tone's level
CAP = lr.WORK + '/effects-capture.wav'

def state(): return lr.get('/state')
def rig(i): return next(r for m in state()['members'] for r in m['rig'] if r['id'] == i)
def effects(i): return rig(i)['effects']
def names(i): return [(e['name'], e['on']) for e in effects(i)]
def answer(): return state()['lastEffect']
def settle(i, n=80):
    for _ in range(n):
        if not any(e['loading'] for e in effects(i)): return True
        time.sleep(0.1)
    return False
def add(i, name, at=None):
    c = dict(a='effectAdd', id=i, name=name)
    if at is not None: c['at'] = at
    lr.cmd(wait=0.25, **c)
    said = answer(); settle(i)
    return int(said.split()[1]) if said.startswith('effectAdd ') else 0
def remove(i, e): lr.cmd(a='effectRemove', id=i, effect=e, wait=0.3); return answer() == 'effectRemove true'
def move(i, e, to): lr.cmd(a='effectMove', id=i, effect=e, to=to, wait=0.3); return answer() == 'effectMove true'
def again(i, e): lr.cmd(a='effectAgain', id=i, effect=e, wait=0.3); return answer() == 'effectAgain true'
def setting(i, e, **values): lr.cmd(a='effectSet', id=i, effect=e, wait=0.25, **values)
def on(i, e, switch): lr.cmd(a='effectOn', id=i, effect=e, on=switch, wait=0.3)
def tone(i, level=TONE): lr.studio('signal', member=i, mode='sine', level=level, frequency=440.0)
def silence(i): lr.studio('signal', member=i, mode='silence')

def heard(seconds=0.5, during=None):
    """the Main mix while the timeline rolls for that long: its left side's samples"""
    lr.studio('locate', pos=0); lr.studio('capture', seconds=seconds + 4)
    lr.studio('play', wait=seconds / 2)
    if during: during()
    time.sleep(seconds / 2); lr.studio('stop', wait=0.4); lr.studio('capture', file=CAP, wait=0.5)
    return lr.readwav(CAP)[0]
def peak(samples=None):
    s = heard() if samples is None else samples
    s = s[len(s) // 4:]   # (past the start of playing)
    return max(abs(x) for x in s) if len(s) else 0.0
def near(a, b, by=0.004): return abs(a - b) <= by

def song():
    files = glob.glob(lr.DATA + '/Projects/*/project.xml')
    return (ET.fromstring(open(files[0], encoding='utf-8').read()), os.path.dirname(files[0])) if files else (None, None)
def pcm(path):
    """a take's file: its first channel as numbers -1..1"""
    w = wave.open(path); width, channels, data = w.getsampwidth(), w.getnchannels(), w.readframes(w.getnframes()); step = width * channels
    scale = float(1 << (8 * width - 1))
    return [int.from_bytes(data[i:i + width], 'little', signed=True) / scale for i in range(0, len(data) - step + 1, step)]
def impulses(samples, above):
    """where each impulse begins: the first sample above the level, then nothing counted for a while"""
    found = []; i = 0
    while i < len(samples):
        if abs(samples[i]) > above: found.append(i); i += 2000
        else: i += 1
    return found
def saved_after(t0, n=60):
    for _ in range(n):
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > t0: return True
    return False
def session(): return ET.fromstring(lr.session_text())

lr.fixture_band(lr.REPO + '/Tests/fixtures/effects_band.xml')
pid = lr.start(wait_for_kit=False); time.sleep(2.5)
ADA, BEN = 1, 2
try:
    lr.studio('new', name='Effects %d' % (time.time() % 100000), wait=1.0)
    lr.cmd(a='countIn', bars=0, wait=0.2)
    silence(BEN); tone(ADA)

    say('== 1. what a slot offers; a band from before effects')
    st = state(); offered = st['effectChoices']
    say('        offered: %s' % offered)
    check('an effect slot offers the test copy\'s effects and the plugin list\'s effect', all(n in offered for n in (PLAIN, LATE, LATE_HARD, NOWHERE)), offered)
    check('...and never the built-in amp', not any('Neural Amp Modeler' in n for n in offered), offered)
    check('a band saved before effects opens with none (Ada: Direct; Ben: the built-in amp)', effects(ADA) == [] and effects(BEN) == [] and rig(ADA)['plugin'] == '' and 'Neural Amp' in rig(BEN)['plugin'], (rig(ADA), rig(BEN)))
    counters = {k: st['studio'].get(k) for k in ('lateBlocks', 'underruns')}
    sends = lambda: {s['id']: s['stereo'] for m in state()['members'] for s in m['mix']['sends']}
    check('Ada, Direct: one side to the mixes', sends().get(ADA) is False, sends())

    say('== 2. DI and an effect; an effect after the amp')
    p = peak(); check('Direct: the tone as it comes in (%.4f)' % p, near(p, TONE), p)
    A = add(ADA, PLAIN)
    check('an effect added to an instrument with no plugin', A > 0 and names(ADA) == [(PLAIN, True)], (A, effects(ADA)))
    check('...running: no error, not loading', effects(ADA)[0]['error'] == '' and not effects(ADA)[0]['loading'], effects(ADA))
    p = peak(); check('at Gain 1 the tone is as it was (%.4f)' % p, near(p, TONE), p)
    setting(ADA, A, gain=2.0)
    p = peak(); check('at Gain 2 it is twice as loud (%.4f)' % p, near(p, 2 * TONE), p)
    check('...and Ada now reaches the mixes on two sides (the effect has two outputs)', sends().get(ADA) is True, sends())
    silence(ADA); tone(BEN, 0.25)
    amp = peak(); say('        Ben through the built-in amp alone: %.4f' % amp)
    B0 = add(BEN, PLAIN); setting(BEN, B0, gain=4.0, ceiling=0.02)
    p = peak()
    check('an effect after the amp: held within its Ceiling of 0.02 (%.4f), where the amp alone gave %.4f' % (p, amp), amp > 0.02 and near(p, 0.02, 0.001), (amp, p))
    check('...removed again', remove(BEN, B0) and effects(BEN) == [], effects(BEN))
    silence(BEN); tone(ADA)

    say('== 3. order')
    C = add(ADA, PLAIN); setting(ADA, C, ceiling=0.05)
    check('a second effect goes to the end of the chain', [e['id'] for e in effects(ADA)] == [A, C], effects(ADA))
    p = peak(); check('Gain 2 then Ceiling 0.05: 0.05 (%.4f)' % p, near(p, 0.05, 0.001), p)
    check('the second moved before the first', move(ADA, C, 0) and [e['id'] for e in effects(ADA)] == [C, A], effects(ADA))
    say('        the move held the message thread for %.1f ms' % state()['lastEffectMs'])
    p = peak(); check('Ceiling 0.05 then Gain 2: 0.1 (%.4f)' % p, near(p, 0.1, 0.002), p)
    D = add(ADA, PLAIN, at=1); setting(ADA, D, gain=0.5)
    check('one added in the middle (`at`)', [e['id'] for e in effects(ADA)] == [C, D, A], effects(ADA))
    p = peak(); check('Ceiling 0.05, Gain 0.5, Gain 2: 0.05 (%.4f)' % p, near(p, 0.05, 0.001), p)
    check('...and taken out again', remove(ADA, D) and [e['id'] for e in effects(ADA)] == [C, A], effects(ADA))

    say('== 4. on and off; what is heard while one is moved')
    on(ADA, C, False)
    check('the phones\' effectOn switches one off, and it stays in the chain', names(ADA) == [(PLAIN, False), (PLAIN, True)], names(ADA))
    p = peak(); check('...the sound passes it by: Gain 2 alone, 0.2 (%.4f)' % p, near(p, 0.2), p)
    on(ADA, A, False)
    p = peak(); check('both off: the tone as it comes in (%.4f)' % p, near(p, TONE), p)
    on(ADA, C, True); on(ADA, A, True)
    p = peak(); check('both on again, with the settings they had: 0.1 (%.4f)' % p, near(p, 0.1, 0.002), p)
    # moved back while the Main mix is kept: [Ceiling .05, Gain 2] = 0.1 becomes [Gain 2, Ceiling .05] = 0.05
    s = heard(1.2, during=lambda: lr.cmd(a='effectMove', id=ADA, effect=C, to=1))
    step = 2 * math.pi * 440.0 / lr.SR * 0.2 * 1.05   # the steepest the sound climbs between two samples by itself: the tone at Gain 2 (the Ceiling only flattens it)
    jumps = max(abs(s[i + 1] - s[i]) for i in range(len(s) // 8, len(s) - 1))
    # The level over each turn of the tone (110 samples), and finer (24 samples) for how far down the fade goes.
    turn = [max(abs(x) for x in s[i:i + 110]) for i in range(0, len(s) - 109, 110)]
    low = [k for k in range(len(turn) // 8, len(turn)) if turn[k] < 0.045]          # under the quieter of the two levels: the dip
    dip = (low[-1] - low[0] + 1) * 110 * 1000.0 / lr.SR if low else 0.0
    unbroken = bool(low) and low == list(range(low[0], low[-1] + 1))
    before = max(turn[max(0, low[0] - 60):low[0] - 8]) if low and low[0] > 68 else 0.0
    after = max(turn[low[-1] + 8:low[-1] + 60]) if low and low[-1] + 60 < len(turn) else 0.0
    floor = min(max(abs(x) for x in s[i:i + 24]) for i in range(low[0] * 110, (low[-1] + 1) * 110, 24)) if low else 1.0
    say('        the Main mix kept for %.2f s; its level every 100 ms: %s' % (len(s) / lr.SR, ' '.join('%.3f' % max(abs(x) for x in s[i:i + 4800]) for i in range(0, len(s) - 4799, 4800))))
    say('        while it was moved: a dip of %.1f ms, down to %.5f; %.4f before, %.4f after; the largest step between two samples %.5f (the sound\'s own %.5f)' % (dip, floor, before, after, jumps, step))
    check('moved while it plays: one dip in this instrument\'s sound, between 2 and 150 ms long', unbroken and 2.0 <= dip <= 150.0, (dip, low[:3], low[-3:]))
    check('...down to nothing, or nearly (under 0.005)', floor < 0.005, floor)
    check('...the old order before it, the new after', near(before, 0.1, 0.002) and near(after, 0.05, 0.001), (before, after))
    check('...and no step in the sound larger than its own: no click', jumps <= step, (jumps, step))
    check('the order in /state follows', [e['id'] for e in effects(ADA)] == [A, C], effects(ADA))

    say('== 5. the chain\'s delay')
    check('two effects that report no delay: none', rig(ADA)['chainLatency'] == 0 and state()['studio']['graphLatency'] == 0, (rig(ADA)['chainLatency'], state()['studio']['graphLatency']))
    check('both removed', remove(ADA, A) and remove(ADA, C) and effects(ADA) == [])
    L = add(ADA, LATE)
    check('a late effect: the chain is %d samples late, and so is the graph' % LATE_BY, rig(ADA)['chainLatency'] == LATE_BY and state()['studio']['graphLatency'] == LATE_BY, (rig(ADA)['chainLatency'], state()['studio']['graphLatency']))
    on(ADA, L, False)
    check('switched off, with a bypass of its own: it keeps its delay, and nothing moves in time', rig(ADA)['chainLatency'] == LATE_BY and state()['studio']['graphLatency'] == LATE_BY, rig(ADA)['chainLatency'])
    on(ADA, L, True)
    H = add(ADA, LATE_HARD)
    check('a second late effect, one with no bypass: %d' % (2 * LATE_BY), rig(ADA)['chainLatency'] == 2 * LATE_BY and state()['studio']['graphLatency'] == 2 * LATE_BY, (rig(ADA)['chainLatency'], state()['studio']['graphLatency']))
    on(ADA, H, False)
    check('that one switched off: the graph passes the sound round it undelayed, so the chain is %d late (the graph still counts %d)' % (LATE_BY, 2 * LATE_BY),
          rig(ADA)['chainLatency'] == LATE_BY and state()['studio']['graphLatency'] == 2 * LATE_BY and names(ADA)[1] == (LATE_HARD, False), (rig(ADA)['chainLatency'], state()['studio']['graphLatency'], names(ADA)))
    p = peak(); check('...and the tone is whole through both (%.4f)' % p, near(p, TONE), p)
    on(ADA, H, True)

    say('== 6. refused as during a take (the engine\'s rule alone)')
    lr.cmd(a='pretendTake', on=True, wait=0.3)
    check('an effect is not added', add(ADA, PLAIN) == 0 and len(effects(ADA)) == 2, effects(ADA))
    check('...nor removed', not remove(ADA, L) and len(effects(ADA)) == 2, effects(ADA))
    check('...nor moved', not move(ADA, H, 0) and [e['id'] for e in effects(ADA)] == [L, H], effects(ADA))
    on(ADA, L, False)
    check('one with a bypass of its own is switched off all the same', names(ADA)[0] == (LATE, False), names(ADA))
    on(ADA, L, True)
    on(ADA, H, False)
    check('one with no bypass and a delay is not: its switch would move the wet take in time', names(ADA)[1] == (LATE_HARD, True), names(ADA))
    lr.cmd(a='pretendTake', on=False, wait=0.3)

    say('== 7. a real band take')
    def take(number):
        """records the band for two seconds with impulses in place of Ada's input; returns (wet, dry) as (positions, clip) each"""
        lr.studio('signal', member=ADA, mode='impulses', period=12000, level=0.5)
        lr.cmd(a='bandRecord', tag=10 * number, wait=1.0)
        band = state()['band']
        check('take %d: the band is being recorded' % number, band.get('recordingBand') is True, band.get('result'))
        if number == 1:
            check('...during it an effect is not added', add(ADA, PLAIN) == 0 and len(effects(ADA)) == 2, effects(ADA))
            check('...nor removed, nor moved', not remove(ADA, L) and not move(ADA, H, 0) and [e['id'] for e in effects(ADA)] == [L, H], effects(ADA))
            on(ADA, H, False)
            check('...nor is the one with no bypass switched', names(ADA)[1] == (LATE_HARD, True), names(ADA))
            check('...and the take goes on', state()['band'].get('recordingBand') is True)
        time.sleep(1.5); lr.cmd(a='bandStop', tag=10 * number + 1, wait=1.5)
        lr.cmd(a='volume', id=BEN, db=-1.0 - number, wait=1.5)   # (anything that has the song written)
        project, folder = song()
        if project is None: return None
        uid = 'effects-ada'; found = {}
        for t in project.findall('TRACK'):
            if t.get('member') == uid and t.get('kind') == 'audio':
                clips = t.findall('CLIP')
                if clips: found[t.get('source')] = (clips[-1], folder + '/media/' + clips[-1].get('file'))
        return found
    def in_time(number, found, late):
        if not found or 'wet' not in found or 'dry' not in found:
            check('take %d: Ada has a wet clip and a dry clip' % number, False, found); return
        out = {}
        for source in ('wet', 'dry'):
            clip, path = found[source]
            samples = pcm(path); at = impulses(samples, 0.2)
            offset, begins = int(float(clip.get('offset', '0'))), int(float(clip.get('start', '0')))
            out[source] = [begins + (i - offset) for i in at]   # where each impulse stands on the timeline
            say('        take %d %s: %d impulses, the file skips %d samples, the first at %s on the timeline' % (number, source, len(at), offset, out[source][:3]))
        wet, dry = out['wet'], out['dry']
        check('take %d: the impulses are in both (at least 4 each)' % number, len(wet) >= 4 and len(dry) >= 4, (len(wet), len(dry)))
        check('...wet and dry stand at the same places, to the sample, with the chain %d samples late' % late, wet[:4] == dry[:4], (wet[:4], dry[:4]))
        # (An impulse made at the feed for timeline position t has not been round the loop a played note goes: out of the
        #  interface, into the player's ears, and in again. The dry track's skip takes that loop out, so the impulse
        #  stands that much before t; what is checked is that it was recorded at t exactly, and the wet with it.)
        loop = int(float(found['dry'][0].get('offset', '0')))
        skips = int(float(found['wet'][0].get('offset', '0'))) - loop
        check('...and those are the places they were made at: every 12000 samples of the timeline, less the %d samples the dry track is moved by' % loop,
              len(dry) >= 4 and all((p + loop) % 12000 == 0 for p in dry[:4] + wet[:4]), (dry[:4], wet[:4]))
        check('...the wet file skips %d samples more than the dry: the chain\'s delay' % late, skips == late, skips)
    found = take(1); in_time(1, found, 2 * LATE_BY)
    on(ADA, H, False)
    check('after Stop the one with no bypass is switched off', names(ADA)[1] == (LATE_HARD, False), names(ADA))
    found = take(2); in_time(2, found, LATE_BY)
    lr.studio('new', name='Effects after takes %d' % (time.time() % 100000), wait=1.0)   # (an empty song: the takes do not play under what is measured next)
    tone(ADA)

    say('== 8. a missing effect; at most four')
    M = add(ADA, NOWHERE, at=0)
    e = effects(ADA)[0] if effects(ADA) else {}
    check('an effect whose file is not on this Mac: in the chain, named, missing', M > 0 and e.get('name') == NOWHERE and e.get('errorKind') == 'missing' and e.get('error') != '' and not e.get('loading'), effects(ADA))
    p = peak(); check('...and passed over: the instrument is heard (%.4f)' % p, near(p, TONE), p)
    check('Load it again is tried, and it is still missing', again(ADA, M) and settle(ADA) and effects(ADA)[0]['errorKind'] == 'missing', effects(ADA))
    check('...not tried for one that is running', not again(ADA, L))
    F = add(ADA, PLAIN)
    check('a fourth effect', F > 0 and len(effects(ADA)) == 4, effects(ADA))
    check('a fifth is refused', add(ADA, PLAIN) == 0 and len(effects(ADA)) == 4, effects(ADA))
    setting(ADA, F, gain=1.5)
    p = peak(); check('the chain as it stands: missing, late, late (off), Gain 1.5: 0.15 (%.4f)' % p, near(p, 0.15), p)

    say('== 9. scenes')
    lr.cmd(a='scene', n=-1, wait=0.8)                 # scene 0: [missing, L on, H off, F on at 1.5]
    chain0 = [(e['id'], e['name'], e['on']) for e in effects(ADA)]
    on(ADA, L, False); setting(ADA, F, gain=0.5)
    p = peak(); check('changed since: one off, Gain 0.5 (%.4f)' % p, near(p, 0.05), p)
    # (the missing one makes this "another chain": it would be loaded again. So it is taken out of the band and the
    #  scene is kept afresh, to see the same chain recalled.)
    check('the missing one removed', remove(ADA, M) and len(effects(ADA)) == 3, effects(ADA))
    on(ADA, L, True); setting(ADA, F, gain=1.5)
    lr.cmd(a='scene', n=-1, wait=0.8)                 # scene 1: [L on, H off, F on at 1.5]
    chain1 = [(e['id'], e['name'], e['on']) for e in effects(ADA)]
    on(ADA, L, False); setting(ADA, F, gain=0.5); time.sleep(0.3)
    lr.cmd(a='scene', n=1, wait=1.0); settle(ADA)
    check('a scene with the chain the instrument has: the same effects keep running (their numbers), switches as saved', [(e['id'], e['name'], e['on']) for e in effects(ADA)] == chain1, (chain1, effects(ADA)))
    p = peak(); check('...and their settings as saved: 0.15 (%.4f)' % p, near(p, 0.15), p)
    check('one effect removed', remove(ADA, F) and len(effects(ADA)) == 2)
    lr.cmd(a='pretendTake', on=True, wait=0.3)
    lr.cmd(a='scene', n=1, wait=0.8)
    words = state().get('notice', '')
    check('as during a take, a scene that brings another chain is refused, with the words', len(effects(ADA)) == 2 and 'effects' in words and 'Stop' in words, (words, effects(ADA)))
    lr.cmd(a='pretendTake', on=False, wait=0.3)
    lr.cmd(a='scene', n=1, wait=1.0); settle(ADA); time.sleep(0.5)
    now = [(e['name'], e['on']) for e in effects(ADA)]
    check('after it, the scene brings its chain back: three effects, in order, switches as saved', now == [(n, o) for _, n, o in chain1] and not any(e['error'] or e['loading'] for e in effects(ADA)), effects(ADA))
    p = peak(); check('...with their settings: 0.15 (%.4f)' % p, near(p, 0.15), p)
    lr.cmd(a='scene', n=0, wait=1.0); settle(ADA); time.sleep(0.5)
    check('the scene with the missing effect brings it too, still missing, in its place', [(e['name'], e['on']) for e in effects(ADA)] == [(n, o) for _, n, o in chain0] and effects(ADA)[0]['errorKind'] == 'missing', effects(ADA))

    say('== 10. saved, and read again')
    F = effects(ADA)[3]['id']; setting(ADA, F, gain=1.25, ceiling=3.0)
    asSaved = [(e['id'], e['name'], e['on'], e['errorKind']) for e in effects(ADA)]
    p0 = peak()
    t0 = time.time(); lr.cmd(a='volume', id=BEN, db=-7.0); lr.cmd(a='volume', id=BEN, db=-6.0)
    check('the band was saved', saved_after(t0))
    st = state()
    say('        late blocks %s -> %s, underruns %s -> %s over the whole check' % (counters['lateBlocks'], st['studio'].get('lateBlocks'), counters['underruns'], st['studio'].get('underruns')))
    lr.stop(); time.sleep(1.0)
    ada = next(m for m in session().findall('Member') if m.get('uid') == 'effects-ada')
    ben = next(m for m in session().findall('Member') if m.get('uid') == 'effects-ben')
    written = [(int(x.get('id')), x.find('PLUGIN').get('name') if x.find('PLUGIN') is not None else None, x.get('on') == '1') for x in ada.findall('Effect')]
    say('        in the file: %s' % written)
    check('the file has Ada\'s four effects, in order, each with its plugin, switch and settings', written == [(i, n, o) for i, n, o, _ in asSaved] and all(x.get('state') is not None for x in ada.findall('Effect')), written)
    check('...as grandchildren: Ada has no PLUGIN of her own, Ben has his amp and no effect', ada.find('PLUGIN') is None and ben.find('PLUGIN') is not None and ben.findall('Effect') == [])
    held = [len(next(m for m in s.iter('Member') if m.get('uid') == 'effects-ada').findall('Effect')) for s in session().findall('Scene')]
    check('...and the two scenes hold their chains (4 and 3 effects)', held == [4, 3], held)
    pid = lr.start(wait_for_kit=False); time.sleep(2.5); settle(ADA)
    back = [(e['id'], e['name'], e['on'], e['errorKind']) for e in effects(ADA)]
    check('read again: the same chain, numbers, order, switches; the missing one still missing', back == asSaved, (asSaved, back))
    lr.studio('new', name='Effects again %d' % (time.time() % 100000), wait=1.0)
    silence(BEN); tone(ADA)
    p = peak(); check('...and the settings: the tone at %.4f as before the quit (%.4f)' % (p0, p), near(p, p0) and near(p, 0.125), (p0, p))
    check('...and the chain\'s delay as it was', rig(ADA)['chainLatency'] == LATE_BY, rig(ADA)['chainLatency'])
finally:
    lr.stop()

left = lr.running_test_copies()
print('no test copy is left running' if not left else 'LEFT RUNNING: %s' % left)
print('%d failed:\n  %s' % (len(fails), '\n  '.join(fails)) if fails else 'all good')
sys.exit(1 if fails else 0)
