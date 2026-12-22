# Engine::bandHeard, "is the band playing?" (docs/stem-split-plan.md appendix A 4.2, step G1: separating a song is paused
# while the band plays; Design/05-studio.md U4; docs/realtime-rules.md 3.15). Played is more than "has a signal".
#  1. The rule for one input (heard::PlayMeter and heard::PlayJudge, Source/Heard.h) on made-up sound with a made-up
#     clock, by the app's own `--test-heard` (its HEARD lines): no audio device, no band, no sound, minutes in a moment.
#     Silence, hisses and hums from the start and switched on and off, a click: not playing. Struck notes loud and soft,
#     talking, dense soft playing for six minutes, a loud held note: playing. And the two stated limits.
#  2. In a silent test copy of the made-up band (Tests/fixtures/made_up_band.xml; never the real app, never the band's
#     data), through the engine itself with the real clock: a made-up signal in place of each player's input (the
#     Studio's `signal`: silence, sine for a hum, noise for a hiss, plucks for something played, talk for somebody
#     talking) and notes as if from an electronic kit (`midiFrom`). The answer is read from the state's `bandHeard`
#     (a test copy only): heard, who, what, heldFor, and each input's level, floor and when it last counted.
#     Silence: false. A hiss, a hum and a hiss on a microphone at realistic levels, switched on: false. Notes on the
#     guitar: true, Yash's guitar, and heldFor counts the seconds. Twenty seconds after the last note: false. On an
#     instrument on standby or muted for everyone: false; unmuted: true at once. A drum hit over MIDI: true, Mason's
#     kit, and not the guitarist whose feed is given the same notes. Talking into the microphone: Yash's mic, and
#     still true and still counting after more than the 20 s.
# It takes about two and a half minutes: the 20 seconds are waited for twice, on the real clock.
#   python3 Tests/band_heard.py
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)

print('== 1. the rule for one input, on made-up sound with a made-up clock (--test-heard)')
out = lr.once(['--test-heard'], timeout=300)
lines = [l for l in out.splitlines() if l.startswith('HEARD ')]
check('--test-heard reported (%d lines)' % len(lines), len(lines) == 28, out[-600:])
for l in lines:
    check(l[len('HEARD '):].rsplit(': ', 1)[0], l.endswith(': ok'), l)
for l in out.splitlines():
    if l.startswith('HEARDCOST '): print('        what the audio thread pays, timed on this Mac: ' + l[len('HEARDCOST '):].strip())

print('== 2. in a test copy: the made-up band, the real clock')
MASON, YASH_MIC, ELECTRIC, ACOUSTIC, BASS = 1, 2, 3, 4, 5
HOLD = 20.0
lr.made_up_band()
pid = lr.start(wait_for_kit=False); time.sleep(3)

def heard(): return lr.get('/state')['bandHeard']
def signal(member, mode, **c): lr.studio('signal', member=member, mode=mode, wait=0.05, **c)
def one(h, member): return next(i for i in h['inputs'] if i['id'] == member)
def brief(h): return dict(heard=h['heard'], who=h['who'], what=h['what'], heldFor=round(h['heldFor'], 2),
                          inputs=[(i['id'], round(i['level'], 1), i['floor'], round(i['playedAgo'], 1), round(i['notesAgo'], 1)) for i in h['inputs']])
def watch(seconds, every=0.25):
    """the answers over that long"""
    seen = []; end = time.time() + seconds
    while time.time() < end: seen.append(heard()); time.sleep(every)
    return seen
def until(want, timeout):
    """waits until `heard` is `want`; returns the seconds it took and the answer (None if it never was)"""
    t = time.time()
    while time.time() - t < timeout:
        h = heard()
        if h['heard'] == want: return time.time() - t, h
        time.sleep(0.1)
    return None, heard()

try:
    h = heard()
    check('the state of a test copy carries bandHeard, with an input for each of the five instruments and the hold of 20 s',
          [i['id'] for i in h['inputs']] == [MASON, YASH_MIC, ELECTRIC, ACOUSTIC, BASS] and h['holdSeconds'] == HOLD, h)
    check('...in use: all but the acoustic, which is on standby', [i['inUse'] for i in h['inputs']] == [True, True, True, False, True], h['inputs'])

    # Silence. (The copy's inputs are this Mac's own, its microphone perhaps: a made-up silence takes their place first,
    # and whatever the room did before that is waited out.)
    for m in (MASON, YASH_MIC, ELECTRIC, ACOUSTIC, BASS): signal(m, 'silence')
    took, h = until(False, HOLD + 6)
    check('silence on every input: nobody is heard (after at most the 20 s of whatever this Mac\'s own inputs carried before)', took is not None, brief(h))
    seen = watch(4)
    check('...and it stays so: heard false, nobody named, heldFor 0 (%d answers)' % len(seen),
          all(not s['heard'] and s['who'] == '' and s['what'] == '' and s['heldFor'] == 0 for s in seen), [brief(s) for s in seen if s['heard']][:2])

    # Hum and hiss at realistic levels, switched on after silence
    signal(ELECTRIC, 'sine', level=0.01, frequency=50)   # a 50 Hz hum, -43 dB RMS
    signal(BASS, 'noise', level=0.001)                   # a hiss of -60 dB
    signal(YASH_MIC, 'noise', level=0.004)               # a microphone's hiss of -48 dB
    signal(ACOUSTIC, 'plucks', level=0.2)                # ...and notes on an instrument on standby
    seen = watch(8)
    h = seen[-1]
    print('        levels read: hum %.1f dB, bass hiss %.1f dB, mic hiss %.1f dB' % (one(h, ELECTRIC)['level'], one(h, BASS)['level'], one(h, YASH_MIC)['level']))
    check('a 50 Hz hum of -43 dB on the guitar, a hiss of -60 dB on the bass, a hiss of -48 dB on the microphone, all switched on: nobody is heard (%d answers over 8 s)' % len(seen),
          all(not s['heard'] for s in seen), [brief(s) for s in seen if s['heard']][:2])
    check('...the levels are read as given (the hum within 1 dB of -43, the hisses of -60 and -48)',
          abs(one(h, ELECTRIC)['level'] + 43) < 1 and abs(one(h, BASS)['level'] + 60) < 1.5 and abs(one(h, YASH_MIC)['level'] + 48) < 1.5, brief(h))
    check('...and it is not the noise floor that keeps the hum out: the guitar\'s floor is still the silence before (%s dB), so the hum passes it and is left out for holding still'
          % one(h, ELECTRIC)['floor'], one(h, ELECTRIC)['floor'] is not None and one(h, ELECTRIC)['floor'] <= -100, brief(h))
    check('notes struck on the acoustic, which is on standby, count for nothing though its input hears them',
          not h['heard'] and 0 <= one(h, ACOUSTIC)['playedAgo'] < 1.0, brief(h))
    signal(ACOUSTIC, 'silence')

    # Something played: the guitar
    signal(ELECTRIC, 'plucks', level=0.1, frequency=196)
    took, h = until(True, 3)
    check('notes struck on the guitar (-20 dB, twice a second): heard within a second (%.2f s, with the asking)' % (took or -1), took is not None and took < 1.0, brief(h))
    check('...and it is Yash\'s guitar', h['who'] == 'Yash' and h['what'] == 'guitar' and h['holder'] == ELECTRIC, brief(h))
    a = heard(); t = time.time(); time.sleep(3); b = heard(); passed = time.time() - t
    check('heldFor counts the seconds: %.2f s more after %.2f s' % (b['heldFor'] - a['heldFor'], passed), b['heard'] and abs((b['heldFor'] - a['heldFor']) - passed) < 0.3, (brief(a), brief(b)))

    # ...and stopped: the 20 seconds
    signal(ELECTRIC, 'sine', level=0.01, frequency=50); stopped = time.time()   # (the hum is back)
    seen = watch(HOLD - 2)
    check('the notes stop and the hum is back: still heard for the next %d s, still Yash\'s guitar' % (HOLD - 2),
          all(s['heard'] and s['who'] == 'Yash' and s['what'] == 'guitar' for s in seen), [brief(s) for s in seen if not s['heard']][:1])
    took, h = until(False, 6); released = time.time() - stopped
    print('        let go %.1f s after the last note was asked to stop' % released)
    check('let go 20 s after the last note (%.1f s: the hum, which the floor has not caught up with, counts for up to 1.5 s after it, Heard.h "counted a little long")' % released, took is not None and HOLD - 0.5 <= released <= HOLD + 2.5, brief(h))
    check('...then heard false, nobody named, heldFor 0', not h['heard'] and h['who'] == '' and h['heldFor'] == 0, brief(h))

    # Muted for everyone, and unmuted
    lr.cmd(a='mute', id=BASS, on=True, wait=0.3)
    signal(BASS, 'plucks', level=0.1, frequency=82)
    seen = watch(3)
    check('notes on the bass while it is muted for everyone: nobody is heard, though its input hears them',
          all(not s['heard'] for s in seen) and not one(seen[-1], BASS)['inUse'] and 0 <= one(seen[-1], BASS)['playedAgo'] < 1.0, brief(seen[-1]))
    lr.cmd(a='mute', id=BASS, on=False, wait=0.2)
    h = heard()
    check('unmuted: heard at once, John\'s bass', h['heard'] and h['who'] == 'John' and h['what'] == 'bass', brief(h))
    signal(BASS, 'noise', level=0.001); bassStopped = time.time()

    # An electronic kit: a note-on
    time.sleep(4.0)   # (whoever plays next is named once John has not played for two seconds; the bass's hiss, which its floor
                      #  has not caught up with, counts for up to 1.5 s after his last note: Heard.h, "counted a little long")
    lr.cmd(a='midiFrom', device='Made-up kit', note=38, vel=100, wait=0.3)
    h = heard()
    check('one drum hit over MIDI: Mason\'s kit', h['heard'] and h['who'] == 'Mason' and h['what'] == 'kit', brief(h))
    check('...counted for the kit alone: the guitar, the bass and the microphone are given the same note and are not played by it',
          0 <= one(h, MASON)['notesAgo'] < 1.5 and all(one(h, m)['notesAgo'] == -1 for m in (YASH_MIC, ELECTRIC, ACOUSTIC, BASS))
          and all(one(h, m)['notes'] >= 1 for m in (MASON, ELECTRIC, BASS)), brief(h))

    # A microphone picking up talk: named, and for as long as it lasts
    time.sleep(2.2)
    signal(YASH_MIC, 'talk', level=0.02); talking = time.time()   # -34 dB at a syllable's loudest
    time.sleep(1.5)
    h = heard()
    check('somebody talking into Yash\'s microphone (-34 dB): Yash\'s mic', h['heard'] and h['who'] == 'Yash' and h['what'] == 'mic' and h['holder'] == YASH_MIC, brief(h))
    seen = watch(HOLD + 6, every=0.5)
    h = seen[-1]
    check('...it goes on for %d s, longer than the hold after the bass and the kit: heard all the time, and Yash\'s mic from 2 s after the hit' % (time.time() - talking),
          all(s['heard'] for s in seen) and all(s['who'] == 'Yash' and s['what'] == 'mic' for s in seen[2:]), [brief(s) for s in seen if not s['heard'] or s['what'] != 'mic'][:2])
    since_bass = time.time() - bassStopped
    check('...heldFor has counted without a break since the bass was unmuted: %.1f s (%.1f s since the bass stopped)' % (h['heldFor'], since_bass),
          since_bass - 1 <= h['heldFor'] <= since_bass + 6 and h['heldFor'] > HOLD + 6, brief(h))
    check('...the talk never became the microphone\'s floor (still its hiss or the silence before: %s dB)' % one(h, YASH_MIC)['floor'], one(h, YASH_MIC)['floor'] is not None and one(h, YASH_MIC)['floor'] <= -46, brief(h))
    signal(YASH_MIC, 'silence')
finally:
    lr.stop()

left = lr.running_test_copies()
print('no test copy of mine is left running (others\', if any: %s)' % left)
print('%d failed' % len(fails) if fails else 'all good')
sys.exit(1 if fails else 0)
