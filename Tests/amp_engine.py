# Neural Amp Modeler, built in (Source/Amp.cpp, docs/nam-plan.md phase 1): the amp itself, run by hand inside a test copy
# with no audio device, no window, no band and no sound (`--test-amp`, Source/AmpTest.cpp). The amp sounds and cabs are
# made here by Tests/amp_models.py: random numbers, nothing downloaded, nothing captured.
#
#   1. files a player adds: accepted, or refused with one sentence (another rate, too heavy, not numbers, not a sound,
#      a kind that touches the heap while it plays)
#   2. no amp sound chosen: the instrument passes clean and undelayed; a sound chosen: heard, every sample a number
#   3. another amp sound while a tone plays: a dip of about 20 ms and no click; nothing on the heap in the audio thread
#   4. a cab, another cab, no cab while it plays: JUCE's own crossfade, no click; nothing on the heap
#   5. every knob and switch thrown to its ends and back while it plays: no click; nothing on the heap
#   6. blocks of every length
#   7. the settings there and back byte for byte; handed back unchanged they load nothing; presets; a sound that is not
#      on this Mac (silent, said, still named); a sound captured with its speaker switches the cab off
#   8. an amp sound that gives numbers that are not numbers: silence in its place, counted; one of a kind that touches
#      the heap, put in the folder by hand: never played, silence, said
#   9. a device that is not at 48 kHz: silent and said so; back at 48 kHz the sound is back
#  10. what the whole amp costs at 64 samples, one and six, Full and Lite (printed; the bars are loose, the Mac is shared)
#  11. Input: at 0 dB the amp is bit for bit what it was before it had the knob; +6 dB is the tone played 6 dB harder,
#      sample for sample (so it stands before the gate's listening, the Boost, Gain and the amp sound, and after the
#      meter); ramped; nothing on the heap; settings from before the knob mean 0 dB and stay the same bytes. Presets
#      keep Input and Output level with the player: a preset's file holds neither, loading one leaves both, turning
#      either never marks it edited, a scene still puts both back, and Put my edited settings back leaves both
#  12. Transpose (docs/nam-plan.md 5c): at 0 the amp is bit for bit what it was before it had it (a fixed run through an
#      amp sound, a cab and the Boost, in blocks of 64 and of odd lengths), also after it has been on; the parameter
#      (-12 to +12 in 25 steps, discrete, last in Levels); a tone comes out moved by whole semitones, the meter is
#      before it, the gate listens after it; no latency reported, nothing on the heap, no bad block at -5 and +7 in
#      blocks of 64, 32 and 1 to 64; changed while a tone plays, no click; settings (not written at 0, read back,
#      older ones mean 0 and stay the same bytes); presets leave it with the player and a scene puts it back; the same
#      fixed run at Transpose -5, as the build before the pedal board gave it
#  13. Pedals of the band's own (docs/nam-plan.md 5d): files made into saved pedals or refused in a sentence, the
#      index, the two sizes; the thirty parameters, the pool hidden, `shape`; each knob on a pedal that changes nothing
#      and on one that turns the signal over; the footswitch (off is bit for bit no pedal, and the file is no longer
#      run); order; knobs thrown; the board changed under a tone (one dip, no step, nothing on the heap), with an amp
#      sound, and twenty times in a second; three pedals of every kind that plays live in blocks of 1 to 4096; what
#      they cost, one amp and six; the band's room; settings, presets, a saved pedal deleted, one not on this Mac, one
#      deleted while its board is built; a pedal whose output is not numbers; 44.1 kHz and back
#
# "Nothing on the heap": every malloc, realloc and free made by the thread that is inside processBlock is counted
# (macOS's malloc_logger hook). 0 is the rule (docs/realtime-rules.md 2).
#
#   python3 Tests/amp_engine.py
import json, os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models
HERE = 'this computer' if lr.WIN else 'this Mac'   # (the app's word for the computer it runs on: step W7)

FOLDER = lr.WORK + '/amp-engine'
NAME = 'Neural Amp Modeler'
# What a second of the tone through the script's first amp sound came to, from rest, in the build before the amp had
# its Input knob (commit 46dcd1a, this Mac, the Release build): as it comes, and with the Boost on (AmpTest.cpp:
# printOf, section 11). At 0 dB the amp must still be that amp, bit for bit. If the amp's sound is ever changed on
# purpose, or a new compiler rounds differently, make these again from the build before that change, and say so here.
BEFORE_INPUT = {'plain': 'd527235dddca940f', 'boosted': '552da0dd4c788158'}
# The same for Transpose: what section 12's fixed run (AmpTest.cpp: fixedRun; an amp sound, a cab, the Boost on, every
# knob off its middle, a tone with noise over it and rests, two seconds in blocks of 64 and one in blocks of odd lengths)
# came to in the build before the amp had Transpose (commit 3f0071f with only this run added to AmpTest.cpp, this Mac,
# the Release build, run twice). At Transpose 0 the amp must still be that amp, bit for bit. Made again only as above.
BEFORE_TRANSPOSE = 'b479ae159e0831ec'

# The same fixed run at Transpose -5, from the build before the amp had a pedal board (62326ba with only this run added
# to AmpTest.cpp; twice, the same): the transposer stands before the board, and the cutting of the loop after it for
# the board's stages may not move one bit of what it gives (docs/nam-plan.md 5c section 12, 5d section 11).
BEFORE_BOARD_DOWN = '33dc3951897317f2'
if sys.platform == 'win32':
    # WINDOWS (docs/windows-port-plan.md 2.5.1, step W3). The four prints above are the Mac's: Apple silicon, Apple's
    # Clang, Apple's maths library. A PC gives other last bits for the same source, and no Windows build exists of the
    # commits the Mac's prints were made from (the port began after them). So the Windows prints are of the first
    # Windows build made by the rule: the whole program with /arch:AVX2 (clang-cl 19.1.5, the Release build, a Ryzen 5
    # 3600X, 2026-12-15), the same in two runs. From that build on they hold the amp to its bits as the Mac's do; that
    # it is the amp from before the Input knob, Transpose and the board is known on Windows only by way of the Mac,
    # which proves it of the same source. They are never made from a plain build and never held against one's (a plain
    # build of the same day gave 71fcb479c94365e5, f02c2b217a2cb22b, 23cf1e7ba59650b2 and 01d3aacc60be5b14: with the
    # switch a multiply and an add are one instruction, rounded once). Seen on that one processor only: Microsoft's
    # maths library picks its own way through exp and the like by the processor it runs on, and another make's may
    # give other last bits. Made again only as the Mac's are: on purpose, and said here.
    BEFORE_INPUT = {'plain': '2bec5f4c8fd93ac1', 'boosted': 'dac0f9297de4497f'}
    BEFORE_TRANSPOSE = '5a9016959ae41b8e'
    BEFORE_BOARD_DOWN = '670f9ac75bde45a8'
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

def heap_counted_windows(r):
    """WINDOWS (docs/windows-port-plan.md 6.3, step W5): the app counts heap calls on Windows through its own imports of the
    heap's three calls (Source/win/HeapCount.h) while `--test-amp` runs. A 0 is worth something only if the count sees each way
    of asking for memory, so the app first makes each on purpose and reports how many it counted (`heapControl`); every one
    must be 1 or more, and every figure must be 0 or more (-1 was step W3's "not counted"). Nothing of this runs on a Mac."""
    if os.environ.get('LIVEROOM_ASAN'):   # (a copy built with the address sanitizer: its own allocator stands in front of the heap's calls, so nothing counts there. It is run for what the sanitizer finds, never for a heap figure or a time; step W5)
        say('  --    heap figures are not counted in a copy built with the address sanitizer (LIVEROOM_ASAN): this run is judged for what the sanitizer says, not for these')
        return r
    c = r.get('heapControl', {})
    ways = ('new', 'malloc', 'alignedMalloc32', 'vector', 'juceHeapBlock')
    for k in ways:
        check('the count sees %s (%s heap calls counted on purpose)' % (k, c.get(k)), isinstance(c.get(k), int) and c[k] >= 1)
    if any(not (isinstance(c.get(k), int) and c[k] >= 1) for k in ways):
        sys.exit('the count does not see every way of asking for memory: nothing below is judged by it')
    seen, negative = [0], []
    def walk(v):
        if isinstance(v, dict):
            for k in v:
                if 'heapcalls' in k.lower() and isinstance(v[k], (int, float)) and not isinstance(v[k], bool):
                    seen[0] += 1
                    if v[k] < 0: negative.append((k, v[k]))
                else: walk(v[k])
        elif isinstance(v, list):
            for x in v: walk(x)
    walk(r)
    say('  --    %d heap figures in the report, each a count (0 is the rule)' % seen[0])
    check('every heap figure the app gave is a count, none is "not counted" (-1)', seen[0] > 0 and not negative, negative[:6])
    return r

def heard(r, what, longest_ms, dip=None, click=1.6):
    """one change made while a steady tone played (AmpTest.cpp: changeHeard)"""
    steady = max(r['stepBefore'], r['stepAfter'])
    detail = 'changed for %.1f ms, began %.1f ms after it was asked; largest step %.4f against %.4f in the steady tone; quietest %.5f; rms %.4f -> %.4f; heap calls %d' % (
        r['changedMs'], r['startedAfterMs'], r['stepDuring'], steady, r['quietestPeak'], r['rmsBefore'], r['rmsAfter'], r['heapCalls'])
    check(what + ': it arrived', r.get('arrived', True))
    check(what + ': every sample a number', r['finite'])
    check(what + ': no click (no step larger than %.1f times the steady tone\'s)' % click, r['stepDuring'] <= click * steady + 1e-6, detail)
    check(what + ': over within %d ms' % longest_ms, 0 <= r['changedMs'] <= longest_ms, '%.1f ms' % r['changedMs'])
    check(what + ': nothing on the heap in the audio thread', r['heapCalls'] == 0, r['heapCalls'])
    if dip is not None:
        check(what + ': the old sound is faded right out before the new one comes in', r['quietestPeak'] <= dip * max(r['peakBefore'], 1e-9), '%.5f of %.4f' % (r['quietestPeak'], r['peakBefore']))

def main():
    shutil.rmtree(FOLDER, ignore_errors=True); os.makedirs(FOLDER)
    amp_models.write_all(FOLDER + '/made')
    amp_models.write_pedals(FOLDER + '/made/pedals')
    report = FOLDER + '/report.json'
    out = lr.once(['--test-amp', FOLDER, report], timeout=600)
    check('the copy ran the amp and reported', 'AMP done' in out and os.path.exists(report), out.strip()[-400:])
    if not os.path.exists(report): return
    r = json.load(open(report, encoding='utf-8'))   # (the app writes UTF-8; said outright, because a PC's Python would read it in the PC's code page)
    if sys.platform == 'win32': r = heap_counted_windows(r)
    check('the run reached its end', r.get('done') is True)

    say('\n1. Files a player adds')
    a = r['added']
    for name in ('a2.nam', 'a2b.nam', 'a1_standard.nam', 'a1_nano.nam', 'speaker.nam', 'cab.wav', 'cab2.wav', 'cab_long.wav'):
        check('%s is accepted and copied in under its fingerprint' % name, a[name]['ok'] and a[name]['inFolder'] and len(a[name]['id']) == 64, a[name]['error'] + ' ' + a[name]['detail'])
    check('an amp sound takes the name its file carries', a['a2.nam']['name'] == 'Script A2 one', a['a2.nam']['name'])
    check('a cab takes its file\'s name', a['cab.wav']['name'] == 'cab', a['cab.wav']['name'])
    check('a sound captured with its speaker is known as one', a['speaker.nam']['includesSpeaker'] and not a['a2.nam']['includesSpeaker'])
    for name, words in (('a1_44k.nam', '44.1\u00a0kHz'), ('heavy.nam', 'more computer power'), ('wild.nam', 'can read'), ('junk.nam', 'can read'),
                        ('convnet.nam', 'cannot be played live'), ('convnet_inside.nam', 'cannot be played live'),
                        ('junk.wav', 'can read'), ('notes.txt', '.nam')):
        check('%s is refused, in a sentence' % name, not a[name]['ok'] and words in a[name]['error'] and not a[name]['inFolder'], a[name]['error'])
    for name in a:
        check('what is said about %s uses the amp\'s one name, if any' % name, 'Live Room Amp' not in a[name]['error'] and "Live Room's amp" not in a[name]['error'], a[name]['error'])
    say('     what each costs alone, as measured when it arrived (share of real time, 64 samples at 48 kHz): ' +
        ', '.join('%s %.1f %%' % (n, a[n]['costPercent']) for n in ('a2.nam', 'a1_standard.nam', 'a1_nano.nam', 'heavy.nam')))
    check('the same file added twice is one sound, under the name it had', r['addedTwiceKeepsName'])
    check('five amp sounds and three cabs are listed', r['ampSounds'] == 5 and r['cabs'] == 3, (r['ampSounds'], r['cabs']))

    say('\n2. No amp sound, then one')
    c = r['clean']
    check('with no amp sound the instrument passes clean, sample for sample', c['arrived'] and c['farthestFromInput'] < 1e-4, c['farthestFromInput'])
    check('no added delay is reported', c['latency'] == 0, c['latency'])
    check('nothing is said (no sound is not a fault)', c['status'] == '', c['status'])
    check('nothing on the heap in the audio thread', c['heapCalls'] == 0, c['heapCalls'])
    s = r['sound']
    check('an amp sound made by the script loads and is heard', s['arrived'] and s['rms'] > 1e-4 and s['outputPeak'] > 1e-4, 'rms %.5f, peak %.4f' % (s['rms'], s['peak']))
    check('every sample is a number, and no block was replaced by silence', s['finite'] and s['badBlocks'] == 0, s['badBlocks'])
    check('a steady tone in gives a steady tone out', s['repeats'])
    check('the input meter sees the tone', abs(s['inputPeak'] - 0.2) < 0.01, s['inputPeak'])
    check('a second of playing: nothing on the heap in the audio thread', s['heapCalls'] == 0, s['heapCalls'])

    say('\n3. Another amp sound while it plays')
    # (the fade down and up is 20 ms; the new sound is then itself only once what it remembers, up to a tenth of a
    #  second of playing, is all its own: that is not a dip and not a click, and is counted here as "changed")
    heard(r['swap'], 'amp sound swap', longest_ms=150, dip=0.02)
    check('the swap begins within a block or two of the sound being ready, and the other sound is then heard', r['swap']['rmsAfter'] > 1e-4 and abs(r['swap']['rmsAfter'] - r['swap']['rmsBefore']) > 1e-6,
          'rms %.5f -> %.5f' % (r['swap']['rmsBefore'], r['swap']['rmsAfter']))

    say('\n4. Cabs while it plays')
    # (JUCE's convolution builds the new cab on its own thread, the old one playing on meanwhile, then crosses over in
    #  50 ms; then the cab's own tail. On a busy Mac the building has taken a quarter of a second: it is not heard.
    #  The bar is for a change that never ends.)
    heard(r['firstCab'], 'the first cab', longest_ms=1000)
    heard(r['otherCab'], 'another cab', longest_ms=1000)
    heard(r['noCab'], 'no cab', longest_ms=1000)
    check('each cab changes the sound', abs(r['firstCab']['rmsAfter'] - r['firstCab']['rmsBefore']) > 1e-6 and abs(r['otherCab']['rmsAfter'] - r['otherCab']['rmsBefore']) > 1e-7)
    ratio = r['firstCab']['rmsAfter'] / max(r['firstCab']['rmsBefore'], 1e-12)
    check('a cab neither adds nor takes much level (within 20 dB on one tone; the made-up cab is noise)', 0.1 < ratio < 10.0, '%.2f' % ratio)

    say('\n5. Every knob and switch moved while it plays')
    k = r['knobs']
    steady = max(k['stepBefore'], k['stepAfter'])
    check('every sample a number', k['finite'])
    check('nothing on the heap in the audio thread', k['heapCalls'] == 0, k['heapCalls'])
    check('the Boost\'s knobs were moved with the Boost on', k['each'][0] == 'Boost', k['each'][0]); k['each'] = k['each'][1:]
    for e in k['each']:
        check('%-12s to its top, its bottom and back: no step larger than 1.5 times the steady sound\'s' % e['name'], e['worstStepRatio'] <= 1.5, 'worst %.2f times, loudest %.3f' % (e['worstStepRatio'], e['loudest']))
    check('thirty-two settings (the amp\'s seventeen and the pedal board\'s pool of fifteen), Input level the first, Transpose after Output level, each a number all the way',
          len(k['each']) == 32 and k['each'][0]['name'] == 'Input level' and [e['name'] for e in k['each']][3:5] == ['Output level', 'Transpose'] and k['eachFinite'], len(k['each']))
    g = r['gate']
    check('the gate shuts out a tone 10 dB under where it opens, and switched off lets it through', g['switch'] == 'Gate on' and g['rmsShut'] * 30 < g['rmsOpen'], 'rms %.2e shut, %.2e open' % (g['rmsShut'], g['rmsOpen']))
    say('     all at once: largest step %.4f (steady tone %.4f, loudest moment %.3f)' % (k['stepDuring'], steady, k['peakDuring']))
    # every setting at once to its top is far louder and brighter than the steady tone, so the bar is against the loudest
    # moment: a click is a step the size of the signal itself
    check('no step from one sample to the next as large as the loudest moment itself (a click)', k['stepDuring'] < 0.6 * k['peakDuring'], '%.4f of %.4f' % (k['stepDuring'], k['peakDuring']))
    check('back where they were, the sound is back', abs(k['rmsAfter'] - k['rmsBefore']) < 0.02 * k['rmsBefore'], '%.5f -> %.5f' % (k['rmsBefore'], k['rmsAfter']))

    say('\n6. Blocks of every length')
    b = r['blocks']
    check('1 to 4096 samples: numbers out, sound out, nothing on the heap', b['finite'] and b['rms'] > 1e-5 and b['heapCalls'] == 0, b)

    say('\n7. Settings, presets, a missing sound')
    t = r['settings']
    check('the settings come back byte for byte, through another amp and again', t['same'])
    check('the settings are small', t['bytes'] < 1000, '%d bytes' % t['bytes'])
    check('they name the sounds by fingerprint and name, and hold no sound', 'amp="' in t['text'] and 'ampName="Script A2 two"' in t['text'] and 'cabName="cab2"' in t['text'], t['text'][:200])
    check('nothing in them says Live Room Amp', 'Live Room Amp' not in t['text'])
    check('settings handed back unchanged load nothing again', t['handedBackLoadsNothing'])
    check('an amp given another\'s settings sounds like it', t['soundsAlike'])
    p = r['preset']
    check('a preset is saved, listed, and the amp is on it', p['saved'] and p['listed'] == 1 and p['onIt'], p)
    check('a knob turned marks it edited; loading it again clears that', p['editedAfterAKnob'] and p['loaded'] and p['backOnIt'], p)
    check('an amp that never loaded it is not on it', p['anotherAmpIsNotOnIt'])
    m = r['missing']
    check('a sound that is not on this Mac: silent', m['peak'] == 0.0, m['peak'])
    check('and said by its name', 'Somebody\'s amp' in m['status'] and 'not on ' + HERE in m['status'], m['status'])
    check('and still named in what is saved', m['stillNamed'])
    check('a sound with its speaker switches Cab off; the next without one switches it on', r['speaker']['works'] and r['speaker']['cabSwitch'] == 'Cab', r['speaker'])

    say('\n8. An amp sound that gives numbers that are not numbers')
    w = r['wild']
    check('a file put in the folder by hand is listed (no index entry)', w['listedWithoutIndex'])
    check('silence in its place, and counted', w['arrived'] and w['finite'] and w['peak'] == 0.0 and w['badBlocks'] > 0, w)

    h = r['heapKind']
    check('a kind of amp sound that touches the heap while it plays, put in the folder by hand: silent, and it says so',
          h['arrived'] and h['peak'] == 0.0 and 'could not be read' in h['status'], h)
    check('and nothing on the heap in the audio thread', h['heapCalls'] == 0, h['heapCalls'])

    say('\n9. A device that is not at 48 kHz')
    o = r['otherRate']
    check('silent, and it says why', o['peakAt44'] == 0.0 and '48 kHz' in o['status'] and '44.1' in o['status'] and NAME in o['status'], o['status'])
    check('back at 48 kHz the sound is back and nothing is said', o['rmsBackAt48'] > 1e-4 and o['statusBack'] == '', o)
    check('another block size at the same rate: nothing loaded again, the sound stays', o['blockSizeChangeKeepsSound'])

    say('\n10. What the whole amp costs (64 samples at 48 kHz is 1333 us; 512 is 10667 us), the quietest of seven runs')
    for c in r['cost']:
        say('     %-44s x%d  block %3d   median %7.1f us  %5.2f %%   mean %7.1f us   worst %8.1f us   heap calls %d' % (
            c['what'], c['instances'], c['block'], c['medianMicros'], c['medianPercent'], c['meanMicros'], c['worstMicros'], c['heapCalls']))
    check('no heap call in any of those runs', all(c['heapCalls'] == 0 for c in r['cost']), [c['heapCalls'] for c in r['cost']])
    six = next(c for c in r['cost'] if c['what'] == 'A2 Full with cab' and c['instances'] == 6 and c['block'] == 64)
    lite = next(c for c in r['cost'] if c['what'] == 'A2 Lite with cab' and c['instances'] == 6)
    check('six amps at Full with cabs take under half a block of 64 (loose: the Mac is shared)', six['medianPercent'] < 50, '%.1f %%' % six['medianPercent'])
    check('Lite is lighter than Full', lite['medianMicros'] < six['medianMicros'], '%.0f against %.0f us' % (lite['medianMicros'], six['medianMicros']))
    cost = lambda what, n: next(c for c in r['cost'] if c['what'] == what and c['instances'] == n and c['block'] == 64)
    bare, down, up = cost('no amp sound, no cab (gate, tone, levels)', 1), cost('no amp sound, no cab, Transpose -5', 1), cost('no amp sound, no cab, Transpose +7', 1)
    say('     Transpose on a steady tone adds %.1f us a block at -5 and %.1f at +7 to an amp with no amp sound; six amps with it at -5 take %.1f us against %.1f' % (
        down['medianMicros'] - bare['medianMicros'], up['medianMicros'] - bare['medianMicros'], cost('A2 Full with cab, Transpose -5', 6)['medianMicros'], six['medianMicros']))
    check('Transpose adds under 1 % of a block of 64 to one amp (docs/nam-plan.md 5c.7\'s budget for -1 to -5 on average; Tests/amp_transpose.py measures it alone)',
          max(down['medianMicros'], up['medianMicros']) - bare['medianMicros'] < 13.3, '%.2f and %.2f us' % (down['medianMicros'] - bare['medianMicros'], up['medianMicros'] - bare['medianMicros']))

    say('\n11. Input')
    i = r['input']; six, twelve_down = 10 ** (6 / 20), 10 ** (-12 / 20)
    check('the amps for this arrived', i['arrived'])
    check('the fingerprint is the amp\'s own: the same from an amp that played other things first', i['printPlain'] == i['printAgain'], (i['printPlain'], i['printAgain']))
    check('at 0 dB the amp is, bit for bit, what it was before it had the knob (a second through an amp sound, as it comes)', i['printPlain'] == BEFORE_INPUT['plain'], '%s, was %s; rms %.5f' % (i['printPlain'], BEFORE_INPUT['plain'], i['rmsPlain']))
    check('and with the Boost on and its knobs and Gain moved', i['printBoosted'] == BEFORE_INPUT['boosted'], '%s, was %s; rms %.5f' % (i['printBoosted'], BEFORE_INPUT['boosted'], i['rmsBoosted']))
    check('Input is the first setting: -12 to +12 dB, starting at 0, read as "0.0 dB"', i['there'] and i.get('first') and i['lowest'] == -12 and i['highest'] == 12 and abs(i['startsAt']) < 1e-6 and i['reads'] == '0.0 dB' and i['unit'] == 'dB',
          {k: i.get(k) for k in ('there', 'first', 'lowest', 'highest', 'startsAt', 'reads', 'unit')})
    if i['there']:
        check('(the second of those amps had Input at +6 dB and then put back to 0 dB as a phone, a scene or a preset puts it: %.1e dB, not the number 0, and still exactly the amp it was)' % i['zeroThroughTheHost'],
              abs(i['zeroThroughTheHost']) < 1e-6, i['zeroThroughTheHost'])
        check('+6 dB is the tone played 6 dB harder, sample for sample, with the Boost on (so Input stands before the gate\'s listening, the Boost, Gain and the amp sound)',
              abs(i['sixDb'] - 6) < 1e-5 and i['farthestFromPlayingHarder'] == 0.0 and i['finite'], 'farthest %.3g' % i['farthestFromPlayingHarder'])
        check('and that is not the sound at 0 dB: the amp sound is driven harder', i['farthestFromZeroDb'] > 1e-3 and abs(i['rmsAtSix'] - i['rmsAtZero']) > 1e-4,
              'rms %.5f at +6 dB, %.5f at 0 dB; farthest apart %.4f' % (i['rmsAtSix'], i['rmsAtZero'], i['farthestFromZeroDb']))
        check('the input meter reads the instrument before Input: 0.05 at +6 dB, and %.4f only when it is played harder' % (0.05 * six),
              abs(i['meterAtSix'] - 0.05) < 1e-4 and abs(i['meterPlayedHarder'] - 0.05 * six) < 1e-4, (i['meterAtSix'], i['meterPlayedHarder']))
        check('the gate listens after Input: a tone 10 dB under where it opens is shut out at 0 dB and heard at +12 dB', i['gateRmsAtZero'] * 30 < i['gateRmsAtTwelve'], 'rms %.2e at 0 dB, %.2e at +12 dB' % (i['gateRmsAtZero'], i['gateRmsAtTwelve']))
        check('with no amp sound it is a level and nothing else: +6 dB and -12 dB to a thousandth', abs(i['cleanSixOverZero'] / six - 1) < 1e-3 and abs(i['cleanLowOverZero'] / twelve_down - 1) < 1e-3,
              '%.5f (%.5f), %.5f (%.5f)' % (i['cleanSixOverZero'], six, i['cleanLowOverZero'], twelve_down))
        check('thrown from end to end at the tone\'s peak: no step larger than 1.5 times the steady tone\'s (it is ramped)', i['jumpAtPeakStepRatio'] <= 1.5, '%.2f times' % i['jumpAtPeakStepRatio'])
        check('and the new level has arrived within 20 to 40 ms (a 30 ms ramp, as Output\'s)', 20 <= i['rampMs'] <= 40, '%.1f ms' % i['rampMs'])
        check('nothing on the heap in the audio thread, from each of these amps\' first block', i['heapCalls'] == 0, i['heapCalls'])
        check('settings: Input away from 0 dB is written (input="6.00"); at 0 dB it is left out, never touched or turned back to it',
              i['writtenWhenNotZero'] and i['notWrittenAtZero'] and i['presets']['backAtZeroNotWritten'], i['freshSettings'][-200:])
        check('settings from before the knob load, mean 0 dB, and keep their own knobs', i['oldRead'] and abs(i['oldMeansDb']) < 1e-6 and i.get('oldKeptItsKnobs'), (i['oldRead'], i['oldMeansDb']))
        check('and written again they are the same bytes as before the knob', i.get('oldSameBytes') is True)
        check('Input at -7.5 dB comes back byte for byte through another amp', i['thereAndBack'] and ' input="-7.50"' in i['thereAndBackText'], i['thereAndBackText'][-220:])
        p = i['presets']; near = lambda got, want: all(abs(g - w) < 1e-4 for g, w in zip(got, want))
        check('a preset from before the knob (output -3 dB in its file, no input), loaded by a player at +6 and +2 dB: the levels stay, its knobs arrive, not edited',
              p['oldWritten'] and p['oldLoaded'] and near(p['oldLeftLevels'], (6, 2)) and abs(p['oldBroughtGain'] - 7.3) < 1e-4 and p['oldOnItUnedited'], (p['oldLeftLevels'], p['oldBroughtGain']))
        check('one whose file holds an input too (+9 dB), loaded by a player at 0 and +4 dB: the levels stay, not edited',
              p['betweenWritten'] and p['betweenLoaded'] and near(p['betweenLeftLevels'], (0, 4)) and p['betweenOnItUnedited'], p['betweenLeftLevels'])
        check('turning Input or Output never marks a preset edited; a knob of the sound does', p['trimmedNotEdited'] and p['aKnobEdits'], (p['trimmedNotEdited'], p['aKnobEdits']))
        check('a preset saved at +6 and -3 dB holds neither level (and holds the knobs); the amp is on it, not edited', p['saved'] and p['fileHoldsNeither'] and p['onItUnedited'], p['fileText'][-330:])
        check('the player\'s own settings still hold both (input="6.00", output="-3.00")', p['settingsHoldBoth'])
        check('loading it at -2 and +4 dB with a knob moved: the knob comes back, the levels stay, not edited', p['loaded'] and near(p['loadedLeftLevels'], (-2, 4)) and abs(p['loadedGain'] - 2.0) < 1e-4 and p['loadedUnedited'], (p['loadedLeftLevels'], p['loadedGain']))
        check('another player at -7.5 and +1.5 dB loads it: the band\'s knobs, that player\'s levels, not edited', p['anotherLoaded'] and near(p['anotherLeftLevels'], (-7.5, 1.5)) and abs(p['anotherGain'] - 2.0) < 1e-4 and p['anotherUnedited'], (p['anotherLeftLevels'], p['anotherGain']))
        check('a scene (the player\'s settings handed back) still puts both back: +5.5 and -6 dB', near(p['sceneLevels'], (5.5, -6)), p['sceneLevels'])
        check('Put my edited settings back: the knobs as they were kept (Gain 3.5), the levels as they are now (+4 and +3 dB, not the +1 and -2 kept), and edited again',
              p['againLoaded'] and p['putBack'] and abs(p['putBackGain'] - 3.5) < 1e-4 and near(p['putBackLevels'], (4, 3)) and p['putBackEdited'], (p['putBackGain'], p['putBackLevels']))
        check('settings that are not the amp\'s are not put back', p['putBackRefusesOthers'])

    say('\n12. Transpose')
    t = r.get('transpose', {})
    check('the fixed run at Transpose 0 is, bit for bit, what it was before the amp had Transpose (three seconds through an amp sound, a cab and the Boost)',
          t.get('printPlain') == BEFORE_TRANSPOSE, '%s, was %s; rms %.5f, peak %.3f' % (t.get('printPlain'), BEFORE_TRANSPOSE, t.get('rmsPlain', 0), t.get('peakPlain', 0)))
    check('and the same from an amp that played other things first; numbers, sound, no bad block',
          t.get('printAgain') == BEFORE_TRANSPOSE and t.get('finite') and t.get('rmsPlain', 0) > 0.01 and t.get('badBlocks') == 0 and t.get('arrived'), t.get('printAgain'))
    check('at Transpose -5 the amp is, bit for bit, what it was before it had a pedal board (the same fixed run)',
          t.get('printDown') == BEFORE_BOARD_DOWN, '%s, was %s; rms %.5f, its tap %.1f samples behind' % (t.get('printDown'), BEFORE_BOARD_DOWN, t.get('rmsDown', 0), t.get('downDelay', 0)))
    check('and that fingerprint too is the amp\'s own (from an amp that played other things first), every sample a number',
          t.get('printDownAgain') == BEFORE_BOARD_DOWN and t.get('downFinite') and t.get('rmsDown', 0) > 0.01 and t.get('downBadBlocks') == 0, t.get('printDownAgain'))
    check('Transpose is there', t.get('there') is True)
    if t.get('there'):
        check('its settings at the start hold no transpose', 'transpose=' not in t['freshSettings'] and t['notWrittenAtZero'], t['freshSettings'][-200:])
        check('the parameter: `transpose`, in Levels after Output level, -12 to +12, 25 steps, discrete, 0 at the start, in semitones',
              (t['id'], t['group'], t['afterOutput'], t['lowest'], t['highest'], t['steps'], t['discrete'], t['startsAt'], t['unit']) == ('transpose', 'Levels', True, -12, 12, 25, True, 0, 'semitones'),
              (t['id'], t['group'], t['index'], t['lowest'], t['highest'], t['steps'], t['discrete'], t['startsAt'], t['unit']))
          # (it can be automated, as every setting of the amp: a scene and a phone set it through the same door)
        check('it reads "-12", "-2", "0", "+2", "+12", and "+7" and "-3" are read back', t['texts'] == ['-12', '-2', '0', '+2', '+12'] and t['plusSevenRead'] == 7 and t['minusThreeRead'] == -3, t['texts'])
        check('thirty-two settings with the board\'s pool and the Doubler\'s two: `input` still the first, `cabOn` still the last', (t['count'], t['firstId'], t['lastId']) == (32, 'input', 'cabOn'), (t['count'], t['firstId'], t['lastId']))
        check('a phone\'s pick of the eleventh of 25 (10/24) is -2; a value between two semitones is the nearer whole one', t['pickedTen'] == -2 and t['between'] == -2, (t['pickedTen'], t['between']))
        check('back at 0 after it has been on (set through the host, no fresh start), a second from rest is section 11\'s print from before the Input knob',
              t['printAfterOn'] == BEFORE_INPUT['plain'] and t['zeroThroughTheHost'] == 0 and t['delayWhileOn'] > 16 and t['delayBackAtZero'] == 0,
              '%s, was %s; its tap stood %.1f samples behind while on, %.1f back at 0' % (t['printAfterOn'], BEFORE_INPUT['plain'], t['delayWhileOn'], t['delayBackAtZero']))
        want = lambda st: 240.0 * 2 ** (st / 12.0)
        check('with no amp sound a 240 Hz tone comes out at 240 x 2^(st/12) Hz (its upward crossings in a second, within 1), as loud as it went in (within 0.1 %)',
              [h['st'] for h in t['heard']] == [0, -12, -5, -2, -1, 2, 7, 12] and all(abs(h['hz'] - want(h['st'])) <= 1.0 and abs(h['rms'] / (0.2 / 2 ** 0.5) - 1) < 1e-3 and h['finite'] for h in t['heard']),
              ', '.join('%+d: %d Hz (%.1f)' % (h['st'], h['hz'], want(h['st'])) for h in t['heard']))
        check('the input meter is before it (0.2 at every shift), and no latency is reported at any (docs/nam-plan.md 5c.6)',
              all(abs(h['meter'] - 0.2) < 1e-6 and h['latency'] == 0 for h in t['heard']), [h['latency'] for h in t['heard']])
        check('its tap stands behind the newest sample while it is on, and nowhere at 0',
              all((h['delay'] == 0) if h['st'] == 0 else (16 <= h['delay'] <= 1408) for h in t['heard']), ', '.join('%+d: %.1f ms' % (h['st'], h['delay'] / 48.0) for h in t['heard']))
        check('the gate listens after it: at -5 a tone 10 dB under where the gate opens is shut out, and heard with the gate off',
              t['gateRmsShut'] < 1e-7 and t['gateRmsOpen'] > 100 * t['gateRmsShut'] and t['gateRmsOpen'] > 1e-6, 'rms %.2e shut, %.2e open' % (t['gateRmsShut'], t['gateRmsOpen']))
        w = t['whole']
        check('through the whole amp (an amp sound, a cab, the Boost) at -5 and +7 in blocks of 64, of 32 and of 1 to 64: numbers, sound, no bad block',
              [(x['st'], x['blocks']) for x in w] == [(-5, 64), (-5, 32), (-5, 0), (7, 64), (7, 32), (7, 0)] and all(x['finite'] and x['rms'] > 0.01 and x['badBlocks'] == 0 for x in w),
              ', '.join('%.4f' % x['rms'] for x in w))
        check('nothing on the heap in the audio thread in any of them, nor anywhere in this section', all(x['heapCalls'] == 0 for x in w) and t['heapCalls'] == 0, ([x['heapCalls'] for x in w], t['heapCalls']))
        check('no latency reported in any of them', all(x['latency'] == 0 for x in w), [x['latency'] for x in w])
        check('however the samples are cut into blocks, the tap stands in the same place at the end, to the last bit',
              len({x['delay'] for x in w[:3]}) == 1 and len({x['delay'] for x in w[3:]}) == 1 and all(x['delay'] > 16 for x in w), ', '.join('%.4f' % x['delay'] for x in w))
        # The click rule is the first of these two lines, with no amp sound: the shifter's own doing, limit 1.1. The second,
        # through an amp sound, is only a coarse guard at 2.0 (docs/nam-plan.md 5c.12, "The click limit"): the made-up amp
        # sound's own answer to a pitch that moves reaches 1.7 times with no shifter in the path at all, depending on
        # where in the tone the change falls. If the second fails while the first passes, it is the amp sound, not the shifter.
        for key, what, most, rule in (('changedClean', 'with no amp sound', 1.1, 'no click'), ('changedThroughAnAmp', 'through an amp sound', 2.0, 'a coarse guard, the click rule is the line above')):
            c = t[key]
            check('changed 13 times while a tone plays (to and from 0, between shifts, across 0, -12 to +12 at once), %s: %s (no step larger than %.1f times the steady tone\'s either side)' % (what, rule, most),
                  len(c['changes']) == 13 and c['worstStepRatio'] <= most and c['finite'] and c['badBlocks'] == 0 and c['heapCalls'] == 0,
                  'worst %.2f times (%s)' % (c['worstStepRatio'], ', '.join('%+d %.2f' % (x['to'], x['stepRatio']) for x in c['changes'])))
        check('at -2 the settings hold transpose="-2.00" after output, and come back byte for byte through another amp',
              t['writtenWhenNotZero'] and t['thereAndBack'] and ' output="0.00" transpose="-2.00" boostOn=' in t['thereAndBackText'], t['thereAndBackText'][-230:])
        check('settings from before Transpose load into an amp at -5, mean 0, and keep their own knobs', t['oldRead'] and t['oldMeans'] == 0 and t.get('oldKeptItsKnobs'), (t['oldRead'], t['oldMeans']))
        check('and written again they are the same bytes as before Transpose', t.get('oldSameBytes') is True)
        check('set to +7 and back to 0, it is not written again', t['backAtZeroNotWritten'])
        p = t['presets']
        check('a preset saved at -2 holds no transpose (and holds the knobs); the amp is on it, not edited', p['saved'] and p['fileHoldsNone'] and p['onItUnedited'], p['fileText'][-330:])
        check('the player\'s own settings still hold it (transpose="-2.00")', p['settingsHoldIt'])
        check('picking another Transpose, or 0, never marks the preset edited', p['pickedNotEdited'] and p['atZeroNotEdited'])
        check('a preset\'s file made by hand with transpose="-3.00", loaded by a player at +4: read past (still +4), its knobs arrive, not edited',
              p.get('tunedWritten') and p['tunedLoaded'] and p['tunedLeft'] == 4 and abs(p['tunedBroughtGain'] - 7.3) < 1e-4 and p['tunedOnItUnedited'], (p['tunedLeft'], p['tunedBroughtGain']))
        check('the same file loaded by a player at 0: still 0, still not written, not edited', p['anotherLoaded'] and p['anotherLeft'] == 0 and p['anotherNotWritten'] and p['anotherUnedited'], p['anotherLeft'])
        check('loading the preset saved at -2, at +4 with a knob moved: the knob comes back, Transpose stays +4, not edited',
              p['loaded'] and p['loadedLeft'] == 4 and abs(p['loadedGain'] - 2.0) < 1e-4 and p['loadedUnedited'], (p['loadedLeft'], p['loadedGain']))
        check('a scene (the player\'s settings handed back) puts it back: one kept at -2 gives -2, one kept at 0 gives 0, the same bytes as kept',
              p['sceneDown'] == -2 and p['sceneNone'] == 0 and p['sceneSameBytes'], (p['sceneDown'], p['sceneNone']))
        check('Put my edited settings back: the knobs as they were kept (Gain 3.5), Transpose as it is now (+3, not the -1 kept), and edited again',
              p['againLoaded'] and p['putBack'] and abs(p['putBackGain'] - 3.5) < 1e-4 and p['putBackLeft'] == 3 and p['putBackEdited'], (p['putBackGain'], p['putBackLeft']))

    say('\n13. Pedals of the band\'s own (docs/nam-plan.md 5d): .nam files on the amp\'s board, before the amp sound')
    p = r.get('pedals')
    check('the pedal part ran', p is not None)
    if p is not None: pedals(p)
    doubler_part(r)

def pedals(p):
    a = p['adds']
    say('    files made into pedals (made here by amp_models.write_pedals; no pedal was captured, nothing downloaded)')
    for key in ('unity', 'flip', 'offset', 'a', 'b', 'two', 'saysAmp'):
        check('%-7s is accepted, copied into Pedals under its fingerprint and listed' % key, a[key]['ok'] and a[key]['inFolder'] and a[key]['inIndex'] and len(a[key]['id']) == 64 and a[key]['cost'] >= 0.01, a[key]['error'] + ' ' + a[key]['detail'])
    check('a pedal takes the name its maker gives it, or else the name its file carries', a['a']['name'] == 'Green Drive' and a['two']['name'] == 'Script two sizes', (a['a']['name'], a['two']['name']))
    check('what the file says it is is kept ("pedal"); one that says it is an amp is accepted and the answer says so', a['a']['gear'] == 'pedal' and not a['a']['saysAmp'] and a['saysAmp']['gear'] == 'amp' and a['saysAmp']['saysAmp'], (a['a']['gear'], a['saysAmp']['gear']))
    for key, words, what in (('convnet', 'cannot be played live', 'a ConvNet (it touches the heap while it plays)'), ('stereo', 'stereo', 'a stereo file'), ('rate44', '44.1 kHz', 'one made for 44.1 kHz'),
                             ('wild', 'can read', 'one whose output is not numbers'), ('heavy', 'more computer power', 'the made-up heavy shape (%.1f %% alone, the bar is 12)' % a['heavy']['cost']),
                             ('junk', 'can read', 'a file that is not a .nam at all'), ('wav', 'Only .nam', 'a .wav')):
        check('refused as a pedal, in a sentence: %s' % what, not a[key]['ok'] and words in a[key]['error'] and not a[key]['inIndex'] and 'pedal' in a[key]['error'].lower(), a[key]['error'])
    check('the same file is never two pedals: added again it is the pedal the band has, under the name it has, its look untouched',
          a['again']['ok'] and a['again']['known'] and a['again']['knownAs'] == 'Green Drive' and a['again']['id'] == a['a']['id'] and p['againKeepsLook'] and p['saved'] == 7, (a['again']['knownAs'], p['saved']))
    ix = p['index']
    check('Pedals/index.xml: each pedal by fingerprint with its name, paint, knobs, knob style, light, cost and what the file says, and its <File>',
          ix.count('<Pedal ') == 7 and ix.count('<File ') == 7 and 'name="Green Drive" paint="racing-green" knobs="drive,tone" knobStyle="black"' in ix and 'light="green" cost="' in ix and 'gear="pedal"' in ix and a['a']['id'] in ix, ix[:400])
    check('a file with two sizes is measured, and played, at the smaller as a pedal, whatever the amps play at: %.2f %% as a pedal, %.2f %% as an amp sound at Full' % (p['twoSizesAsPedal'], p['twoSizesAsAmp']),
          p['twoSizesAmpOk'] and 0.01 <= p['twoSizesAsPedal'] < 0.5 * p['twoSizesAsAmp'], (p['twoSizesAsPedal'], p['twoSizesAsAmp']))
    check('a knob\'s value in words', p['words'] == 'Level 6.5 · +3.6 dB | Drive 2.5 · -6.0 dB into the pedal | Tone 5.0 · as the pedal is | Tone 10.0 · +10.0 dB of treble | Blend 10.0 · the pedal alone | Blend 3.0 · 30 % pedal', p['words'])

    say('    the parameters')
    q = p['parameters']; ids = q['ids'].split(',')
    pool = ['p%d%s' % (n, k) for n in (1, 2, 3) for k in ('On', 'Drive', 'Tone', 'Blend', 'Level')]
    check('thirty-two: `input` first, `cabOn` last, the Doubler\'s two after Transpose, then the Boost\'s three and the pool\'s fifteen (p1On ... p3Level) before Gain',
          q['count'] == 32 and ids[0] == 'input' and ids[-1] == 'cabOn' and ids[4:7] == ['transpose', 'doubler', 'doublerSpread'] and ids[7:10] == ['boostOn', 'drive', 'tight'] and ids[10:25] == pool and ids[25] == 'gain', q['ids'])
    check('with the board every amp starts with, the pool is hidden (not automatable: the phones\' list leaves it out) and the amp\'s own seventeen are shown',
          q['shownAtStart'].split(',') == [i for i in ids if i not in pool], q['shownAtStart'])
    check('the Boost\'s three are in a group of their own, "Pedals / Boost"; an empty place is "Pedals / Pedal 1"', q['boostGroup'] == 'Pedals / Boost' and q['emptyGroup'] == 'Pedals / Pedal 1', (q['boostGroup'], q['emptyGroup']))
    check('a pedal put on the board by a person: playing, on, its knobs at rest (5, 5, 5), in the first place, under its own name',
          q['putOnOk'] and q['place'] == 0 and q['onAtRest'] == '1 5.00 5.00 5.00' and q['groupWithA'] == 'Pedals / Green Drive' and q['stateWithA'] == 'playing', (q['onAtRest'], q['groupWithA'], q['stateWithA']))
    check('its switch and the knobs it has are shown (On, Drive, Tone, Level); the one it has not (Blend) stays hidden, at rest',
          q['shownWithA'].split(',') == [i for i in ids if i not in pool or i in ('p1On', 'p1Drive', 'p1Tone', 'p1Level')] and q['blendHiddenAtRest'], q['shownWithA'])
    check('swapped for another with as many knobs: the place has the new pedal\'s name, and the new pedal is on, at rest (not at the old one\'s Drive 7)',
          q['groupWithB'] == 'Pedals / Red Fuzz' and q['swappedInAtRest'] == '1 5.00', (q['groupWithB'], q['swappedInAtRest']))
    check('moved: the order changes, the pedal keeps its place and its knobs', q['movedKeepsPlaceAndKnobs'] and q['orderAfterMove'].split(',')[1] == 'boost', q['orderAfterMove'])
    check('the Boost taken off the board: its three hidden, its switch off, Drive 8 and Tight 6 kept', q['boostOffTheBoard'] == '0 8.00 6.00' and 'boostOn' not in q['shownWithoutBoost'] and ',drive,' not in q['shownWithoutBoost'] and 'tight' not in q['shownWithoutBoost'], (q['boostOffTheBoard'], q['shownWithoutBoost']))
    check('put back by a person, at the end of the board: it comes back on, Drive 8 and Tight 6 as they were', q['boostPutBack'] == '1 8.00 6.00' and q['orderWithBoostLast'].endswith(',boost'), (q['boostPutBack'], q['orderWithBoostLast']))
    check('its maker takes a knob off a saved pedal and renames it: on every board the knob goes to rest and is hidden, and the place has the new name',
          q['knobTakenOff'] and q['groupRenamed'] == 'Pedals / Red Fuzz II', q['groupRenamed'])
    s = q['shapes']
    # (a move alone raised nothing as first built; the review, 5d 15, has it raise: a phone's `board` is in the board's order)
    check('shape() goes up with every change of a name, of what is shown or of the order (put on, swapped, a second put on, a move alone, Boost off, Boost back, knob off, knob back)',
          s[0] == 0 and all(s[i + 1] > s[i] for i in range(8)), s)
    check('setBoard refuses a fourth pedal, a pedal twice, the Boost twice and a pedal the band does not have, each in a sentence, and then nothing has changed',
          'three more pedals' in q['refusedFour'] and 'already' in q['refusedTwice'] and 'already' in q['refusedBoostTwice'] and 'does not have' in q['refusedUnknown'] and q['refusedChangesNothing'],
          (q['refusedFour'], q['refusedTwice'], q['refusedBoostTwice'], q['refusedUnknown']))
    check('no delay is reported with pedals on the board', q['latency'] == 0, q['latency'])

    say('    each knob, on a pedal that changes nothing (a file of one weight, 1), no amp sound after it')
    k = p['knobs']
    check('on, at rest, it is the input but for the 10 Hz filter every .nam file is played through (%.4f dB at 240 Hz, %.4f at 200 Hz, %.4f at 8 kHz)' % (k['atRest240'], k['atRest200'], k['atRest8k']),
          all(abs(k[x]) < 0.02 for x in ('atRest240', 'atRest200', 'atRest8k')), (k['atRest240'], k['atRest200'], k['atRest8k']))
    for name in ('level', 'drive'):
        check('%s at 0, 2.5, 5, 7.5 and 10 is -12, -6, 0, +6 and +12 dB, to a thousandth' % name.capitalize(), all(abs(x - want) < 0.001 for x, want in zip(k[name], (-12, -6, 0, 6, 12))), ['%.5f' % x for x in k[name]])
    check('Tone leaves 200 Hz alone (%+.3f, %+.3f dB at its ends)' % (k['tone200'][0], k['tone200'][2]), all(abs(x) < 0.1 for x in k['tone200']), k['tone200'])
    check('and moves 8 kHz by -10 and +10 dB at its ends (%+.2f, %+.2f); at 5 it is the samples that came in' % (k['tone8k'][0], k['tone8k'][2]),
          abs(k['tone8k'][0] + 10) < 0.5 and abs(k['tone8k'][2] - 10) < 0.5 and abs(k['tone8k'][1]) < 1e-5, k['tone8k'])
    check('Blend at 0, 5 and 10 on a pedal that changes nothing: the same level each time, the right way up', all(abs(x) < 0.02 for x in k['blendUnity']) and all(w > 0.99 for w in k['wayUnity']), (k['blendUnity'], k['wayUnity']))
    check('on a pedal that turns the signal over (one weight, -1) Blend at 5 does not cancel: %.3f dB, and the clean side is turned over to match' % k['blendFlip'][1],
          all(abs(x) < 0.02 for x in k['blendFlip']) and all(w < -0.99 for w in k['wayFlip']), (k['blendFlip'], k['wayFlip']))
    check('a file with an offset (0.2 added to every sample): none comes out, and no bad block', k['offsetLeft'] < 1e-5 and k['badBlocks'] == 0, (k['offsetLeft'], k['badBlocks']))

    say('    the footswitch, through an amp sound and a cab, the Boost on')
    f = p['footswitch']
    check('a pedal on the board is heard (rms %.4f without, %.4f with), and its model is alive' % (f['rmsPlain'], f['rmsWithPedal']), f['onIsHeard'] and f['aliveWithAPedal'] == 1, f['aliveWithAPedal'])
    check('switched off, the amp is bit for bit the amp without the pedal (a second from rest)', f['offIsNotThere'], (f['printPlain'], f['printOff']))
    check('on, its model runs in every piece (750 in a second); switched off it runs %d more (the 30 ms fade and 8192 samples of silence), and a second later none: off costs nothing' % f['piecesAfterOff'],
          f['piecesInASecondOn'] == 750 and 128 <= f['piecesAfterOff'] <= 160 and f['piecesASecondLater'] == 0, (f['piecesInASecondOn'], f['piecesAfterOff'], f['piecesASecondLater']))
    for key, what in (('switchedOff', 'switched off'), ('switchedOn', 'switched on again')):
        h = f[key]
        check('%s while the tone plays: every sample a number, no step larger than the sound itself makes' % what, h['finite'] and h['stepDuring'] <= 1.1 * max(h['stepBefore'], h['stepAfter']), 'step %.5f against %.5f' % (h['stepDuring'], max(h['stepBefore'], h['stepAfter'])))
    check('on again it plays from rest as it did the first time, bit for bit', f['onAgainIsTheSame'])
    check('the board every amp starts with, come back to: bit for bit the amp it was, the pedal\'s model freed, and its settings hold no <Board>', f['startingBoardAgain'] and f['aliveBackAtStart'] == 0 and f['writesNoBoard'] and f['badBlocks'] == 0, (f['aliveBackAtStart'], f['badBlocks']))

    say('    the order')
    d = p['order']
    check('pedal A then B is another sound than B then A, and each is the same on every run', d['abThenBaDiffer'] and d['abAgain'] and d['baAgain'], d['prints'])
    check('the Boost before a pedal is another sound than the Boost after it, the same on every run', d['boostBeforeAndAfterDiffer'] and d['boostLastAgain'], d['prints'])
    check('the Boost off the board is, bit for bit, the Boost switched off', d['boostOffTheBoardIsBoostOff'])

    say('    every switch and knob of two pedals thrown end to end while a tone plays')
    for m in p['thrown']:
        check('%-18s no step larger than 1.5 times the steady sound\'s' % m['name'], m['finite'] and m['worstStepRatio'] <= 1.5, 'worst %.2f times' % m['worstStepRatio'])
    check('nothing on the heap in the audio thread, no bad block', p['thrownHeapCalls'] == 0 and p['thrownBadBlocks'] == 0, (p['thrownHeapCalls'], p['thrownBadBlocks']))

    say('    the board changed while a tone plays')
    for c in p['changes']:
        both = c['what'].startswith('an amp sound')
        check('%-34s one dip, one board taken%s, nothing on the heap in the audio thread, no bad block' % (c['what'] + ':', ' and the amp sound with it' if both else ''),
              c['ok'] and c['dips'] == 1 and c['boards'] == 1 and c['swaps'] == (1 if both else 0) and c['heapCalls'] == 0 and c['badBlocks'] == 0 and c['finite'], (c['dips'], c['boards'], c['swaps'], c['heapCalls']))
        # (a board alone: 1.1 times the steady sound's largest step; with an amp sound, the amp sound's own rule, 1.6, section 3)
        check('%-34s no step larger than the sound itself makes, faded right out in between; %.0f ms from the request to the dip' % ('', c['requestToDipMs']),
              c['stepDuring'] <= (1.6 if both else 1.1) * max(c['stepBefore'], c['stepAfter']) + 1e-6 and c['quietestPeak'] <= 0.25 * max(c['peakBefore'], c['peakAfter'], 1e-9) and c['requestToDipMs'] < 100,
              'step %.5f against %.5f; quietest %.5f of %.4f' % (c['stepDuring'], max(c['stepBefore'], c['stepAfter']), c['quietestPeak'], max(c['peakBefore'], c['peakAfter'])))
    check('after all of them no model is left alive that is not playing', p['aliveAfterChanges'] == 0, p['aliveAfterChanges'])
    t = p['twenty']
    # (a board that a later one overtook during its own fade is handed back unplayed, 5d 15: its dip is a dip that changes
    #  nothing. This run plays 64 samples every 4 ms, a third of real time, so a fade of 10 ms is 30 ms of the clock and
    #  most boards are overtaken in it; in the room it needs two changes of one board within about 30 ms.)
    check('twenty boards asked for in a second: the last one plays (bit for bit a fresh amp given that board); %d were taken and %d handed back unplayed, each in one dip' % (t['boardsTaken'], t['boardsPassed']),
          t['lastPlays'] and t['order'].startswith('boost,') and len(t['order'].split(',')) == 4 and 1 <= t['boardsTaken'] <= 20 and t['dips'] == t['boardsTaken'] + t['boardsPassed'],
          (t['order'], t['boardsTaken'], t['boardsPassed'], t['dips']))
    check('and three pedals\' models are alive, no more; the audio thread freed none (nothing on the heap), every sample a number', t['alive'] == 3 and t['heapCalls'] == 0 and t['finite'] and t['badBlocks'] == 0, (t['alive'], t['heapCalls']))

    say('    three pedals of each kind that plays live, all on, knobs off their rest, with the Boost, an amp sound and a cab')
    for x in p['kinds']:
        check('%-6s in blocks of 1 to 4096: nothing on the heap in the audio thread, every sample a number, no bad block, no delay reported' % x['kind'],
              x['added'] and x['onTheBoard'] and x['heapCalls'] == 0 and x['finite'] and x['rms'] > 1e-5 and x['badBlocks'] == 0 and x['latency'] == 0 and x['states'] == 'playing playing playing playing',
              (x['heapCalls'], x['badBlocks'], x['states']))
        check('%-6s from the request for a board of three to its dip: %.0f ms (target: under 100)' % (x['kind'], x['requestToDipMs']), x['requestToDipMs'] < 100, x['requestToDipMs'])
        say('          one amp with these three: %5.1f us a piece of 64 (%.1f %% of its time; slowest %.0f us); six such amps %5.1f us (%.1f %%; slowest %.0f us); the three add up to %.2f in the band\'s count'
            % (x['oneMedianMicros'], x['oneMedianMicros'] / 13.333, x['oneWorstMicros'], x['sixMedianMicros'], x['sixMedianMicros'] / 13.333, x['sixWorstMicros'], x['costsAddedUp']))
        check('%-6s measured so: nothing on the heap' % x['kind'], x['oneHeapCalls'] == 0 and x['sixHeapCalls'] == 0, (x['oneHeapCalls'], x['sixHeapCalls']))

    say('    the band\'s room')
    m = p['room']
    check('an amp with no amp sound counts nothing; an amp sound counts what it cost when it was added (%.2f); Transpose counts 1 while it is not 0' % m['ampSoundCost'],
          m['empty'] == 0 and abs(m['ampSound'] - m['ampSoundCost']) < 1e-9 and m['ampSoundCost'] > 0 and abs(m['transpose'] - 1.0) < 1e-9, (m['empty'], m['ampSound'], m['transpose']))
    check('a pedal on a board counts its cost (%.2f), on or off' % m['pedalCost'], abs(m['pedal'] - m['pedalCost']) < 1e-9 and abs(m['offStillCounts'] - m['pedalCost']) < 1e-9 and m['pedalCost'] > 0, (m['pedal'], m['offStillCounts']))
    check('no room for one more, put on by a person: refused in a sentence that names it and says what to do, with what it needs (%.2f) and what is free (%.2f)' % (m['refusedNeeds'], m['refusedFree']),
          not m['refusedOk'] and m['refused'].startswith('No room for Red Fuzz:') and 'smaller version' in m['refused'] and m['refusedNeeds'] > m['refusedFree'] >= 0, m['refused'])
    check('canAdd says the same beforehand, and after the refusal the board has not changed and nothing was loaded', m['canAddSaysTheSame'] and m['refusedChangesNothing'])
    check('swapped for one that costs as much, it fits: what the pedal leaving takes is given back first', m['swapOk'])
    check('brought by settings where there is no room: it stays on the board, is passed by (its model never runs), and the amp says so', m['broughtStates'] == 'boost,b: noRoom' and m['broughtIsPassedBy'] == 0 and 'No room for the pedal "Red Fuzz"' in m['broughtStatus'], (m['broughtStates'], m['broughtIsPassedBy'], m['broughtStatus']))
    check('and its settings are written back byte for byte, its Drive of 7.5 kept', m['broughtWrittenBackTheSame'] and abs(m['broughtKnobKept'] - 7.5) < 1e-5, m['broughtKnobKept'])
    check('room appearing changes nothing by itself; asked again (tryBoardAgain) it plays, and the amp has nothing more to say', m['roomAloneChangesNothing'] == 'noRoom' and m['askedAgain'] == 'playing' and m['askedAgainPlays'] == 375 and m['askedAgainStatus'] == '', (m['roomAloneChangesNothing'], m['askedAgain'], m['askedAgainPlays']))
    check('an amp sound is never refused: with the limit far under what plays it is loaded and heard, the band is over (overFull), and pedals that had room keep it', m['overFull'] and m['ampSoundPlaysAnyway'] > 1e-4 and m['roomKept'] == 'playing playing', (m['overFull'], m['ampSoundPlaysAnyway'], m['roomKept']))
    # (the limit is not written here: amp::Library::bandRoom, as this copy was built. docs/nam-plan.md 5e section 18)
    check('a sound whose cost was never measured counts as 3; the band\'s limit starts at the build\'s own, bandRoom (%g)' % m['bandRoom'], m['unmeasuredCountsAs'] == 3.0 and m['limitAtStart'] == m['bandRoom'] > 0, (m['unmeasuredCountsAs'], m['limitAtStart'], m['bandRoom']))

    say('    the settings')
    s = p['settings']
    check('the board every amp starts with writes no <Board> and none of the pool: settings are what they were before boards', s['startingBoardWritesNone'])
    check('a board of three with the Boost second: there and back byte for byte, the order kept', s['thereAndBack'] and s['orderKept'], s['text'][-700:])
    check('<Board> holds the board left to right, each pedal with its switch and its own knobs, two figures',
          '<Board><Pedal id="' in s['text'] and ' name="Red Fuzz" on="1" drive="7.25" tone="3.50" level="6.00"/><Boost/><Pedal ' in s['text'] and ' name="Green Drive" on="0" drive="5.00" tone="5.00" level="5.00"/>' in s['text']
          and ' name="Unity" on="1" drive="5.00" tone="5.00" blend="4.00" level="5.00"/></Board>' in s['text'] and 'p1On' not in s['text'], s['text'][-700:])
    check('a knob a pedal does not have is not written (Green Drive and Red Fuzz have no Blend, Unity has every knob)',
          s['knobsWritten'] == 'Red Fuzz: id name on drive tone level; Green Drive: id name on drive tone level; Unity: id name on drive tone blend level; ', s['knobsWritten'])
    check('handed back unchanged (a scene with the same board), nothing is loaded: no board taken, no swap, no dip', s['handedBackLoadsNothing'])
    check('two amps given the same settings play the same, bit for bit', s['soundsTheSame'])
    check('settings without <Board> take the pedals off, come back the same bytes, and every parameter of the pool is hidden again', s['noBoardTakesThePedalsOff'] and s['thenAllHidden'])
    check('a <Board> without <Boost/>: the Boost is off the board and off, whatever boostOn said, and is written so', s['noBoostInTheBoard'])
    pr = s['preset']
    check('a preset holds the board, and not the player\'s own levels and tuning', pr['saved'] and pr['holdsTheBoard'] and pr['onIt'])
    check('a pedal\'s knob turned, or a pedal moved: the preset is edited', pr['editedAfterAPedalsKnob'] and pr['editedAfterAMove'])
    check('loaded on another amp it brings its board, leaves that player\'s Transpose (-3) and Output level (-4 dB), and is not edited', pr['loaded'] and pr['bringsItsBoard'] and pr['leavesThePlayersOwn'] == '-3 -4.0' and pr['loadedIsOnIt'], pr['leavesThePlayersOwn'])
    check('pedalUsers names the boards and the preset that hold a pedal', pr['usersOfB'] == '3 boards; presets: With pedals', pr['usersOfB'])

    say('    a saved pedal deleted')
    d = s['delete']
    check('refused for the Boost, for an id the band does not have, and while the band is recorded or counted in (nothing changed)', d['refusedBoost'] and d['refusedUnknown'] and d['refusedDuringATake'])
    check('deleted while on a board: the board loses it in one dip and keeps its other pedal and that pedal\'s settings', d['usersBefore'] == 1 and d['removed'] and d['boardLosesIt'].count(',') == 1 and d['boardLosesIt'].startswith('boost,') and d['oneDip'] == 1 and d['othersKeepTheirs'], (d['boardLosesIt'], d['oneDip']))
    check('its room goes back to the band (%.2f), its model is freed, it is out of the index and Live Room\'s copy of its file is gone' % d['itsCost'],
          abs(d['roomGivenBack'] - d['itsCost']) < 1e-9 and d['modelFreed'] == 1 and d['outOfTheIndex'] and d['fileGone'], (d['roomGivenBack'], d['modelFreed'], d['outOfTheIndex'], d['fileGone']))
    m = s['missing']
    check('settings kept aside still name it, byte for byte, and brought back it is in its place on the board, passed by', m['byteForByte'] and m['order'].count(',') == 2 and m['state'] == 'missing' and m['hiddenWhileMissing'], (m['order'], m['state']))
    check('the instrument is heard without it (bit for bit the board without that pedal), and the amp says which pedal', m['heardWithoutIt'] and m['status'] == 'The pedal "Late Bloomer" is not on %s. Playing without it until it is found.' % HERE, m['status'])
    check('the board entry says which knobs its settings hold, to start from when the file is found', m['knobsToStartFrom'].split() == ['drive', 'tone'], m['knobsToStartFrom'])
    check('the same file added again as a new pedal: it plays again, with the knobs its settings hold (Drive 7.25, Tone 3.5, Level 6.5, on), bit for bit as before it was deleted',
          m['addedAgain'] and m['stateOnceAdded'] == 'playing' and m['knobsAsItsSettingsSay'] == '7.25 3.50 6.50 1' and m['playsAgain'] and m['statusOnceAdded'] == '', (m['stateOnceAdded'], m['knobsAsItsSettingsSay']))
    c = s['deletedWhileBuilt']
    check('added, put on a board and deleted before the board was built, twenty times over: the board is without it, the amp plays, no bad block, nothing to say',
          c['wasOnTheBoardEachTime'] == 20 and c['order'].count(',') == 1 and c['finite'] and c['badBlocks'] == 0 and c['status'] == '', (c['order'], c['status']))
    check('and its file is gone, and no model is left alive that is not playing', c['fileGone'] and c['alive'] == -2, (c['fileGone'], c['alive']))

    say('    a pedal gone wrong, another rate')
    w = p['goneWrong']
    check('a pedal whose output is not numbers (put in the folder past the checks): the instrument is heard as without it, bit for bit, every sample a number, and it is counted (%d pieces)' % w['wildBadBlocks'],
          w['wildListed'] and w['wildFinite'] and w['wildHeardAsWithoutIt'] and w['wildBadBlocks'] > 0 and w['wildHeapCalls'] == 0, (w['wildBadBlocks'], w['wildHeapCalls']))
    check('a pedal of a kind that touches the heap, put in the folder past the checks, is never built: passed by, said, nothing on the heap in the audio thread',
          w['heapKindState'] == 'unreadable' and w['heapKindStatus'] == 'The pedal "Heap" could not be read. Playing without it.' and w['heapKindHeardAsWithoutIt'] and w['heapKindHeapCalls'] == 0, (w['heapKindState'], w['heapKindStatus']))
    o = p['otherRate']
    check('a device at 44.1 kHz: the amp is silent and says so, the pedals\' models are freed, the board keeps its order', '44.1 kHz' in o['status'] and o['peakAt44'] == 0 and o['modelsFreedAt44'] == 2 and o['orderAt44'].count(',') == 2, (o['status'], o['modelsFreedAt44']))
    check('back at 48 kHz the board is built again and plays bit for bit as a fresh amp with that board, nothing to say', o['modelsBack'] == 0 and o['statesBack'] == 'playing playing' and o['statusBack'] == '' and o['playsAsBefore'], (o['modelsBack'], o['statesBack']))
    check('an amp with pedals and no amp sound says the rate too', '44.1 kHz' in o['statusWithPedalsOnly'], o['statusWithPedalsOnly'])
    say('    what the real-time review asked for (docs/nam-plan.md 5d 15, P4a)')
    v = p['review']
    check('a pedal moved along the board: shape() goes up, though no name and no place changed; the same board again: it does not',
          v['shapeUpOnAMove'] >= 1 and v['shapeUpOnTheSameAgain'] == 0 and v['orderAfterTheMove'].split(',')[1] == 'boost', (v['shapeUpOnAMove'], v['shapeUpOnTheSameAgain'], v['orderAfterTheMove']))
    check('a board overtaken while its own dip fades down is handed back unplayed: when that dip is over, one dip, no board taken, one passed by',
          v['overtakenDipsByThen'] == 1 and v['overtakenBoardsByThen'] == 0 and v['overtakenPassedByThen'] == 1, (v['overtakenDipsByThen'], v['overtakenBoardsByThen'], v['overtakenPassedByThen']))
    check('and the board that was playing plays on as it was (a pedal at Level 10, %+.1f dB), not with the later board\'s knobs: %+.2f dB against before' % (v['loudDb'], v['overtakenLevelBetweenDb']),
          abs(v['loudDb'] - 12.0) < 0.2 and abs(v['overtakenLevelBetweenDb']) < 0.05, (v['loudDb'], v['overtakenLevelBetweenDb']))
    check('the later board follows in a dip of its own and plays bit for bit as a fresh amp given it: two dips, one board taken, no bad block',
          v['overtakenDips'] == 2 and v['overtakenBoards'] == 1 and v['overtakenPassed'] == 1 and abs(v['overtakenLevelAfterDb']) < 0.05 and v['overtakenLastPlays'] and v['overtakenBadBlocks'] == 0,
          (v['overtakenDips'], v['overtakenBoards'], v['overtakenPassed'], v['overtakenLevelAfterDb'], v['overtakenLastPlays'], v['overtakenOrder']))
    check('a pedal whose output is numbers far beyond any sound, its Tone and Level up, the Boost after it: every sample out is a number, the amp sound is given silence, and each piece is counted (%d of %d)' % (v['hugeBadWhileOn'], v['hugePieces']),
          v['hugeState'] == 'playing' and v['hugeFinite'] and v['hugePeakWhileOn'] < 1e-5 and v['hugeBadWhileOn'] >= v['hugePieces'] and v['hugeHeapCalls'] == 0, (v['hugeState'], v['hugeFinite'], v['hugePeakWhileOn'], v['hugeBadWhileOn'], v['hugeHeapCalls']))
    check('switched off, the amp is at once the amp without it: no bad block after its fade, sound again, and from rest bit for bit the amp with the Boost alone',
          v['hugeBadAfterOff'] == 0 and v['hugePeakAfterOff'] > 0.001 and v['hugeOffPlaysAsWithoutIt'], (v['hugeBadAfterOff'], v['hugePeakAfterOff'], v['hugeOffPlaysAsWithoutIt']))
    say('    what a file counts (docs/nam-plan.md 5d 15b): its figure and the reference\'s beside it, this Mac\'s reference')
    mf = v['markedFigures']
    check('both indexes say how their costs were measured (measured="3") and on which Mac (%s); the amp sounds\' holds this Mac\'s reference (%.3f %%)' % (v['mac'], v['reference']),
          v['indexesMarked'] and v['reference'] > 0, v['ampsRoot'])
    check('read again the figures are kept: an amp sound counts %.2f (timed %.3f, the reference beside it %.3f), a pedal %.2f (%.3f, %.3f)' % tuple(mf),
          len(mf) == 6 and v['markedAmpCost'] > 0 and v['markedPedalCost'] > 0 and min(mf) > 0 and v['markedReference'] == v['reference'], (mf, v['markedReference'], v['reference']))
    check('what counts is the file\'s figure times this Mac\'s reference over the reference\'s beside it, never more than its own figure: so for all %d sounds and pedals' % v['countedFiles'],
          v['countedFiles'] >= 8 and v['countedBySum'] < 1e-9 and mf[0] <= mf[1] + 1e-12 and mf[3] <= mf[4] + 1e-12, v['countedBySum'])
    check('a higher reference seen (twice it) changes nothing and writes nothing', v['higherKept'] == v['markedReference'] and v['higherWroteNothing'], (v['higherKept'], v['higherWroteNothing']))
    lf = v['lowerFigures']
    def halved(now, was): return abs(now - max(0.01, was * 0.5)) <= 0.001 * was   # (the reference is kept to three decimals)
    check('a lower reference (half) lowers every count at once: %.3f and %.3f where they were %.3f and %.3f; the figures as timed are untouched' % (lf[0], lf[3], mf[0], mf[3]),
          abs(v['lowerKept'] - v['markedReference'] * 0.5) < 0.0006 and halved(lf[0], mf[0]) and halved(lf[3], mf[3]) and lf[1:3] == mf[1:3] and lf[4:6] == mf[4:6], (v['lowerKept'], lf))
    check('and writes nothing but the one number: the amp sounds\' index differs in `reference` alone, the pedals\' index is the same bytes', v['lowerWroteOnlyTheNumber'], v['lowerRoot'])
    check('read back, the lower reference and its counts stand, to the last digit', v['lowerReadBack'] == v['lowerKept'] and v['lowerReadBackFigures'] == lf,
          (v['lowerReadBack'], v['lowerReadBackFigures']))
    check('an index marked measured="2" (figures with no reference beside them): its sounds and pedals are listed as before, their costs and its reference not used (measured again after launch)',
          v['unmarkedListed'] and v['unmarkedAmpCost'] == 0 and v['unmarkedPedalCost'] == 0 and v['unmarkedReference'] == 0, (v['unmarkedListed'], v['unmarkedAmpCost'], v['unmarkedPedalCost'], v['unmarkedReference']))
    check('an index that says nothing: the same', v['noMarkAmpCost'] == 0 and v['noMarkPedalCost'] == 0, (v['noMarkAmpCost'], v['noMarkPedalCost']))
    check('an index from another model of Mac: listed, its costs and its reference not used (measured again after launch)',
          v['otherMacListed'] and v['otherMacAmpCost'] == 0 and v['otherMacPedalCost'] == 0 and v['otherMacReference'] == 0, (v['otherMacAmpCost'], v['otherMacPedalCost'], v['otherMacReference']))
    costs, timed, beside = v['costsOfOneFile'], v['timedOfOneFile'], v['besideOfOneFile']
    check('one file measured five times (deleted and added again): what counts, the highest no more than 1.1 times the lowest', len(costs) == 5 and min(costs) > 0 and max(costs) <= 1.1 * min(costs),
          '%s; highest over lowest %.3f' % (', '.join('%.3f' % c for c in costs), max(costs) / max(1e-9, min(costs))))
    say('          as timed %s; the reference beside it %s; this Mac\'s reference after them %.3f' % (', '.join('%.3f' % c for c in timed), ', '.join('%.3f' % c for c in beside), v['referenceAfterFive']))
    rt = v['referenceTimedOfOneFile']
    say('          the reference\'s own lowest window in each %s' % ', '.join('%.3f' % c for c in rt))
    if sys.platform == 'win32':   # (the Mac's bar is Apple silicon's: a Ryzen 5 3600X takes 76 us for the same work, built for AVX2 as the app is there; 82 us built plain. Tests/amp_cost.py)
        check('the reference was timed beside each (5 to 250 us a piece of 64 on a PC: %.1f us), and this PC\'s is no higher than the lowest it was timed at in any of them' % (min(rt) * 13.3333),
              len(rt) == 5 and 5.0 <= min(rt) * 13.3333 <= 250.0 and v['referenceAfterFive'] <= min(rt) + 1e-12, (rt, v['referenceAfterFive']))
    else:
      check('the reference was timed beside each (5 to 50 us a piece of 64: %.1f us), and this Mac\'s is no higher than the lowest it was timed at in any of them' % (min(rt) * 13.3333),
          len(rt) == 5 and 5.0 <= min(rt) * 13.3333 <= 50.0 and v['referenceAfterFive'] <= min(rt) + 1e-12, (rt, v['referenceAfterFive']))
    # (5d 15c: the figure kept beside a file is the file's figure over the middle of the windows' ratios; unslowed
    #  and steady it is the reference's own figure, a little over its lowest window)
    check('unslowed, the figure kept beside the file is the reference\'s own to within 5 %% (%.3f to %.3f of its lowest window)' % (min(b / r for b, r in zip(beside, rt)), max(b / r for b, r in zip(beside, rt))),
          all(0.95 <= b / r <= 1.05 for b, r in zip(beside, rt)), (beside, rt))
    say('    a saved pedal whose copy in Live Room\'s folder is damaged or gone, and the same file added again')
    whole, d, g, w = v['readdWholeLevelDb'], v['readdDamaged'], v['readdGone'], v['readdWhole']
    check('a copy that is no longer the file (as long, other bytes) is unreadable on a board and passed by: 12 dB down', v['readdDamagedState'] == 'unreadable' and abs(v['readdDamagedLevelDb'] - (whole - 12.04)) < 0.1,
          (v['readdDamagedState'], '%+.2f dB against %+.2f whole' % (v['readdDamagedLevelDb'], whole)))
    for what, r, was in (('damaged', d, v['readdDamagedState']), ('gone', g, v['readdGoneState'])):
        check('the same file added again, its copy %s: said to be the band\'s already, under its own name, and replaced; the copy is the file again' % what,
              r['ok'] and r['known'] and r['replaced'] and r['knownAs'] == 'Unity' and r['lookKept'] and r['copyIsTheFile'], (r['ok'], r['known'], r['replaced'], r['knownAs'], r['copyIsTheFile']))
        check('   and the board that has it reads it again in one dip and plays it, its Level where it was; an amp without it loads nothing',
              was in ('unreadable', 'missing') and r['state'] == 'playing' and r['boards'] == 1 and r['dips'] == 1 and r['boardsOfAnAmpWithoutIt'] == 0 and abs(r['levelDb'] - whole) < 0.05 and abs(r['levelKnob'] - 10) < 1e-6,
              ('was ' + was, r['state'], r['boards'], r['dips'], r['boardsOfAnAmpWithoutIt'], '%+.2f dB against %+.2f' % (r['levelDb'], whole)))
    check('a copy that is gone is missing on a board', v['readdGoneState'] == 'missing', v['readdGoneState'])
    check('added again with its copy whole: the band\'s already, nothing replaced, nothing written, no board read again, no dip',
          w['ok'] and w['known'] and not w['replaced'] and v['readdWholeNotWritten'] and w['boards'] == 0 and w['dips'] == 0 and w['state'] == 'playing' and abs(w['levelDb'] - whole) < 0.05 and v['readdBadBlocks'] == 0,
          (w['known'], w['replaced'], v['readdWholeNotWritten'], w['boards'], w['dips'], v['readdBadBlocks']))
    say('    an amp sound and a cab the band has already, the copy damaged or gone, and the same file added again')
    for kind, word, d, g, w, kept in (('amp sound', 'The amp sound', v['soundDamaged'], v['soundGone'], v['soundWhole'], v['soundWholeNotWritten']), ('cab', 'The cab', v['cabDamaged'], v['cabGone'], v['cabWhole'], v['cabWholeNotWritten'])):
        check('%s: a copy that is no longer the file (as long, other bytes) cannot be read, a copy that is gone is not on this Mac, and the amp says so%s' % (kind, '; it is silent' if kind == 'amp sound' else ''),
              d['statusBefore'].startswith(word + ' "') and d['statusBefore'].endswith('could not be read.') and g['statusBefore'].startswith(word + ' "') and g['statusBefore'].endswith('is not on %s.' % HERE)
              and (kind == 'cab' or (d['peakBefore'] == 0 and g['peakBefore'] == 0)),
              (d['statusBefore'], g['statusBefore'], 'silent' if d['peakBefore'] == 0 and g['peakBefore'] == 0 else 'heard without it: %+.2f and %+.2f dB against whole' % (d['levelBeforeDb'], g['levelBeforeDb'])))
        for what, r in (('damaged', d), ('gone', g)):
            check('%s, the same file added again, its copy %s: the band\'s already under its own name, listed once, and replaced; the copy is the file again' % (kind, what),
                  r['ok'] and r['replaced'] and r['nameKept'] and r['listedOnce'] and r['copyIsTheFile'], (r['ok'], r['replaced'], r['nameKept'], r['listedOnce'], r['copyIsTheFile']))
            # (an amp sound arrives in a dip; a cab is taken by its own crossfade, as when one is chosen, with no dip)
            check('   and the amp that plays it reads it again, once, %s, says nothing more and sounds as it did; an amp that plays another loads nothing' % ('in one dip' if kind == 'amp sound' else 'by the cab\'s crossfade, with no dip'),
                  r['arrived'] and r['status'] == '' and r['swaps'] == 1 and r['dips'] == (1 if kind == 'amp sound' else 0) and r['swapsOfAnAmpWithAnother'] == 0 and abs(r['levelDb']) < 0.01 and r['peak'] > 0.001,
                  (r['status'], 'loads %d, dips %d, the other amp %d' % (r['swaps'], r['dips'], r['swapsOfAnAmpWithAnother']), '%+.4f dB against whole' % r['levelDb']))
        check('%s added again with its copy whole: nothing replaced, nothing written, nothing read again, no dip' % kind,
              w['ok'] and not w['replaced'] and kept and w['swaps'] == 0 and w['dips'] == 0 and w['status'] == '' and abs(w['levelDb']) < 0.01, (w['replaced'], kept, w['swaps'], w['dips']))
    check('through all of that no bad block, and whole at the start the amp had nothing to say and a level that stood still', v['soundBadBlocks'] == 0 and v['soundWholeStatus'] == '' and v['soundWholeSteady'],
          (v['soundBadBlocks'], v['soundWholeStatus'], v['soundWholeSteady']))
    check('at the end of it all no model is left alive', p['modelsAliveAtTheEnd'] == 0, p['modelsAliveAtTheEnd'])

def doubler_part(r):
    say('\n14. The Doubler (docs/nam-plan.md 5e, step D3)')
    d = r.get('doubler')
    check('the Doubler part ran', d is not None)
    if d is None: return
    check('the amps for this arrived', d['arrived'])
    b = d['bus']
    check('the bus: one channel in, two out, and the description says so; that layout and no other', (b['ins'], b['outs'], b['describedIns'], b['describedOuts']) == (1, 2, 1, 2) and b['monoToStereo'] and not b['monoToMono'] and not b['stereoToStereo'],
          (b['ins'], b['outs'], b['describedIns'], b['describedOuts'], b['monoToStereo'], b['monoToMono'], b['stereoToStereo']))
    check('a block handed over with one channel still plays, the same samples as the left of two; the second channel, handed over holding anything, is written whole; latency 0',
          b['oneChannelPlays'] and b['secondChannelWritten'] and b['latency'] == 0, (b['oneChannelPlays'], b['secondChannelWritten'], b['latency']))
    q = d['parameters']; ids = q['ids'].split(',')
    check('the parameters: `doubler` and `doublerSpread`, in Levels straight after `transpose`; `input` first, `cabOn` last; thirty-two in all',
          q['there'] and ids[4:7] == ['transpose', 'doubler', 'doublerSpread'] and q['groups'] == 'Levels,Levels,Levels' and ids[0] == 'input' and ids[-1] == 'cabOn' and q['count'] == 32, (q['groups'], ids[:8]))
    check('shown as "Doubler", a switch, off at the start, and "Doubler spread", a knob of 5 to 20 ms that starts at 6',
          q['names'] == 'Doubler,Doubler spread' and q['switchIsASwitch'] and q['switchAtStart'] == 0 and q['switchDefault'] == 0 and (q['knobLeast'], q['knobMost']) == (5, 20) and abs(q['knobAtStart'] - 6) < 1e-6 and abs(q['knobDefault'] - 6) < 1e-6,
          (q['names'], q['knobLeast'], q['knobMost'], q['knobAtStart'], q['knobDefault']))
    check('the knob reads as a time ("6 ms", "11.5 ms", "6.25 ms": hundredths), and "12 ms" and "7.5" are read back', (q['textAtStart'], q['textAtElevenAndAHalf'], q['textInHundredths'], q['knobLabel']) == ('6 ms', '11.5 ms', '6.25 ms', 'ms')
          and abs(q['hundredths'] - 6.25) < 1e-5 and abs(q['fromText'] - 12) < 1e-5 and abs(q['fromTextBare'] - 7.5) < 1e-5, (q['textAtStart'], q['textAtElevenAndAHalf'], q['textInHundredths'], q['fromText'], q['fromTextBare']))
    check('asked for 3 ms it gives 5, asked for 60 it gives 20; doubled() reads the switch', q['askedForThree'] == 5 and q['askedForSixty'] == 20 and q['doubledReadsTheSwitch'] and q['doubledWhenOn'], (q['askedForThree'], q['askedForSixty']))
    t = d['told']
    check('the engine is told when the switch changes and only then: on (1), on again with the knob turned (1), the same settings handed back (1), another amp switched on by a scene (2), off (3)',
          (t['on'], t['onAgain'], t['sameSettings'], t['byAScene'], t['off']) == (1, 1, 1, 2, 3) and t['otherIsDoubled'] and t['offReads'], (t['on'], t['onAgain'], t['sameSettings'], t['byAScene'], t['off']))
    s = d['settings']
    check('the settings: neither is written at its start; on at 12 ms both are, after `output` and before `boostOn`, and come back the same bytes', s['notWrittenAtTheStart'] and s['written'] and s['thereAndBack'], s['writtenText'][-330:])
    check('on at 6 ms only the switch is written; off at 15 ms only the knob; with Transpose they stand after it', s['onAtSix'] and s['offAtFifteen'] and s['withTranspose'], (s['onAtSix'], s['offAtFifteen'], s['withTranspose']))
    check('settings from before the Doubler, read by an amp that had it on at 15 ms: off, 6 ms, and the same bytes written again', s['oldRead'] and s['oldSwitchesOff'] and abs(s['oldSpread'] - 6) < 1e-6 and s['oldSameBytes'], (s['oldSwitchesOff'], s['oldSpread'], s['oldSameBytes']))
    pr = s['presets']
    check('a preset saved with the Doubler on at 12 ms holds neither; the amp is on it, not edited, and the player\'s own settings hold both', pr['saved'] and pr['fileHoldsNeither'] and pr['onItUnedited'] and pr['settingsHoldThem'])
    check('turning Spread or switching the Doubler off never marks the preset edited', pr['turnedNotEdited'] and pr['offNotEdited'])
    check('a preset file that holds them (made by hand), loaded by a player who has it off at 6 ms: read past, its knobs brought, not edited, nothing written',
          pr['handMadeWritten'] and pr['handMadeLoaded'] and pr['handMadeLeavesOff'] and abs(pr['handMadeBroughtGain'] - 7.3) < 1e-5 and pr['handMadeUnedited'], (pr['handMadeLeavesOff'], pr['handMadeBroughtGain']))
    check('a preset loaded by a player who has it on at 12 ms: the knob comes back, the Doubler stays', pr['loaded'] and pr['loadedLeavesOn'] and abs(pr['loadedGain'] - 2) < 1e-5 and pr['loadedUnedited'], (pr['loadedLeavesOn'], pr['loadedGain']))
    check('a scene (the player\'s own settings handed back) puts them back: on at 12 ms, then off at 6, the same bytes', pr['sceneOn'] and pr['sceneOff'] and pr['sceneSameBytes'])
    check('"Put my edited settings back" brings the knobs as they were kept and leaves the Doubler as the player has it now', pr['againLoaded'] and pr['putBack'] and abs(pr['putBackGain'] - 3.5) < 1e-5 and pr['putBackLeaves'], (pr['putBackGain'], pr['putBackLeaves']))

    say('    the left side is the amp as it was (section 12\'s fixed run, on two sides)')
    f = d['left']; tr = r['transpose']
    check('Doubler off: the left is, bit for bit, what the amp gave before it had a Doubler or Transpose, and the right is the left, bit for bit',
          f['printLeftOff'] == BEFORE_TRANSPOSE and f['printLeftOff'] == tr['printPlain'] and f['rightIsLeftOff'], '%s, was %s' % (f['printLeftOff'], BEFORE_TRANSPOSE))
    check('Doubler on at 6 ms: the left is the same bits; the right is another take, as loud within 0.1 dB, every sample a number', f['printLeftOn'] == BEFORE_TRANSPOSE and f['rightDiffersOn'] and abs(f['rightRmsOnDb']) < 0.1 and f['finite'],
          '%s; the right %+.3f dB against the left' % (f['printLeftOn'], f['rightRmsOnDb']))
    check('the switch and Spread thrown about all through the run (%d times): the left is the same bits still' % f['throws'], f['printLeftThrown'] == BEFORE_TRANSPOSE and f['throws'] > 200 and f['thrownFinite'], f['printLeftThrown'])
    check('off, with Volume and Output level swept all through the run: the right is the left, bit for bit', f['sweptRightIsLeft'])
    check('at Transpose -5: off the left is what it was before the board and the right is the left; on at 20 ms the left is the same bits',
          f['printDownOff'] == BEFORE_BOARD_DOWN and f['printDownOn'] == BEFORE_BOARD_DOWN and f['downRightIsLeftOff'] and f['downRightDiffersOn'], '%s and %s, was %s' % (f['printDownOff'], f['printDownOn'], BEFORE_BOARD_DOWN))
    check('with two pedals on the board, both on: heard; off the right is the left; on at 11.5 ms the left is the same bits as off',
          f['boardSet'] and f['boardIsHeard'] and f['printBoardOn'] == f['printBoardOff'] and f['boardRightIsLeftOff'] and f['boardRightDiffersOn'], (f['printBoardOff'], f['printBoardOn']))
    check('no bad block in any of those runs', f['badBlocks'] == 0, f['badBlocks'])

    say('    the struck notes, through the whole amp (the made-up riff of Tests/amp_doubler.py in, in blocks of 16; the audio thread\'s own count)')
    a = d['attacks']
    for name, what, within in (('clean', 'an amp sound and a cab, the knobs as they come, Spread 6', 2.0), ('driven', 'the Boost on, Drive and Gain at 9, Spread 6', 2.0),
                               ('pedals', 'driven, with two pedals on the board, Spread 5', 2.0), ('down5', 'driven, Transpose -5, Spread 6', 8.0), ('down12', 'driven, Transpose -12, Spread 20', 8.0)):
        e = a[name]
        check('%s: every hit of the riff taken (%d of %d), within %g ms, and nothing taken that is no hit' % (what, e['found'], e['hits'], within),
              e['found'] == e['hits'] == 49 and e['extra'] == 0 and e['attacks'] == 49 and e['turns'] == 0 and e['boardOk'], 'at worst %.2f ms after the hit (a block of 16 is 0.33 ms); %d taken, %d that are no hit' % (e['worstMs'], e['attacks'], e['extra']))
        check('   between changes the right is the left\'s own samples, that many samples earlier, bit for bit; the distance between Spread and Spread plus 10 ms',
              e['wrong'] == 0 and e['checked'] > 100000 and e['leastMs'] >= e['spread'] - 0.011 and e['mostMs'] <= e['spread'] + 10.011 and e['finite'],
              '%d samples compared, %d other; %.2f to %.2f ms behind' % (e['checked'], e['wrong'], e['leastMs'], e['mostMs']))
        check('   nothing on the heap, no bad block, latency 0; and in a chord struck once and held 8 s, its beginning and nothing after it',
              e['heapCalls'] == 0 and e['badBlocks'] == 0 and e['latency'] == 0 and e['heldAttacks'] == 1 and e['heldWrong'] == 0 and e['heldChecked'] > 100000, (e['heapCalls'], e['badBlocks'], e['latency'], 'held: %d taken' % e['heldAttacks']))

    say('    switched and turned under a tone')
    g = d['switched']
    check('switched on under a tone: its beginning is the one struck note, and the second take stands between 6 and 16 ms behind', g['onAttacks'] == 1 and 6 - 0.011 <= g['onLeastMs'] and g['onMostMs'] <= 16.011, (g['onAttacks'], g['onLeastMs'], g['onMostMs']))
    check('Spread turned to 15 with nothing struck: one turn counted, no struck note, the second take then 15 to 25 ms behind, the right the left\'s own samples that much earlier',
          g['turnTurns'] == 1 and g['turnAttacks'] == 0 and 15 - 0.011 <= g['turnEndsAtMs'] <= 25.011 and g['turnWrong'] == 0 and g['turnChecked'] > 50000, (g['turnTurns'], g['turnAttacks'], '%.2f ms' % g['turnEndsAtMs'], g['turnChecked'], g['turnWrong']))
    check('switched off: the distance reads 0, and the right is the left again, bit for bit', g['offDistanceMs'] == 0 and g['offRightIsLeftAtTheEnd'], g['offDistanceMs'])
    # (5e 14: what holds on any sound. A fade between two taps adds its own slope, 2/144 of the largest sample, and the switch's ramp 2/1440)
    allowed = g['stepLeft'] + g['peakLeft'] * (2 / 144.0 + 2 / 1440.0)
    check('the switch and Spread thrown %d times under a tone, in blocks of 1 to 64: the left is, bit for bit, an amp\'s that never had a Doubler' % g['changes'], g['leftIsTheTwins'] and g['changes'] > 100, g['changes'])
    check('   and the right makes no step larger than the played sound\'s own plus what a 3 ms fade between two taps and the switch\'s ramp can add', g['stepRight'] <= allowed * 1.0001 and g['finite'],
          'largest step %.5f on the right, %.5f on the left; allowed %.5f' % (g['stepRight'], g['stepLeft'], allowed))
    check('   nothing on the heap in the audio thread (blocks of 1 to 64, of 32 and of 64), every sample a number, no bad block, latency 0',
          (g['heapCalls'], g['heapCalls32'], g['heapCalls64']) == (0, 0, 0) and g['finite32'] and g['finite64'] and g['badBlocksAtTheEnd'] == 0 and g['latency'] == 0, (g['heapCalls'], g['heapCalls32'], g['heapCalls64'], g['badBlocksAtTheEnd']))

    say('    prepared and reset with the switch on; another rate; an amp sound gone wrong; a piece the last look refuses')
    h = d['starts']
    check('prepared with the switch on (no amp sound: no delay): the left plays from the first sample, the right is silent until the second take\'s distance has gone by, with no ramp from the played sound',
          h['preparedLeftSilentForMs'] < 0.05 and 11.5 <= h['preparedRightSilentForMs'] <= 21.6 and h['preparedFinite'], 'the right silent for %.2f ms at Spread 11.5' % h['preparedRightSilentForMs'])
    check('reset while it plays: the same; nothing from before the reset is heard on the right', h['resetLeftSilentForMs'] < 0.05 and 11.5 <= h['resetRightSilentForMs'] <= 21.6 and h['resetFinite'], 'the right silent for %.2f ms' % h['resetRightSilentForMs'])
    e = h['backAtRate']
    check('a device at 44.1 kHz: silent on both sides, every sample a number; back at 48 kHz the doubler plays again (every hit, the right the left\'s own samples)',
          h['otherRatePeak'] == 0 and h['otherRateFinite'] and e['found'] == e['hits'] and e['extra'] == 0 and e['wrong'] == 0 and e['checked'] > 100000 and h['badBlocks'] == 0, (h['otherRatePeak'], e['found'], e['extra'], e['wrong'], e['firstWrong'], e['lastWrong'], e['wrongLeft'], e['wrongRight'], e['wrongDistance']))
    w = d['wild']
    check('an amp sound gone wrong with the Doubler on: one bad block for each piece (%d), silence on both sides, every sample a number' % w['pieces'], w['badBlocks'] == w['pieces'] and w['peak'] == 0 and w['finite'], (w['badBlocks'], w['peak']))
    e = w['after']
    check('   and straight after, with a sound that plays: no bad block, every hit taken, the right the left\'s own samples', w['badBlocksAfter'] == 0 and e['found'] == e['hits'] and e['extra'] == 0 and e['wrong'] == 0 and e['checked'] > 100000 and e['finite'],
          (w['badBlocksAfter'], e['found'], e['wrong']))
    l = d['lastLook']; ps, rf = l['passed'], l['refused']
    check('a piece at 200 whose last sample is 1e38, Output level at 0 dB: not refused, and it is in the doubler\'s ring (it plays on the right 20 to 30 ms later). That is the control',
          ps['badBlocks'] == 0 and ps['rightPeakAfter'] > 100 and ps['finiteAfter'], 'bad blocks %d; the right afterwards up to %.0f' % (ps['badBlocks'], ps['rightPeakAfter']))
    check('the same piece with Output level at +12 dB leaves the amp as an infinity: the last look refuses it (silence on both sides, counted) and nothing of it is heard on the right afterwards',
          rf['badBlocks'] >= 1 and rf['pieceLeftPeak'] == 0 and rf['pieceRightPeak'] == 0 and rf['rightPeakAfter'] == 0 and rf['leftPeakAfter'] == 0 and rf['finiteAfter'] and rf['playsAgain'],
          'bad blocks %d; the right afterwards %.3g' % (rf['badBlocks'], rf['rightPeakAfter']))
    c = d['cost']
    say('     the whole amp, two sides, a block of 64: %.2f us with the Doubler off, %.2f on (the made-up riff through an amp sound and a cab)' % (c['offMicros'], c['onMicros']))
    check('the Doubler adds under 2 us to a block of 64 through the whole amp (Tests/amp_doubler.py measures the class alone; loose: the Mac is shared)', c['onMicros'] - c['offMicros'] < 2.0, '%+.2f us' % (c['onMicros'] - c['offMicros']))
    t = d['take']
    check('no file is added while the band is recorded or counted in: an amp sound and a pedal refused in the page\'s words, nothing listed; afterwards it is taken',
          t['soundRefused'] and t['pedalRefused'] and t['soundSays'] == t['pedalSays'] == 'Not while recording: press Stop first.' and t['nothingListed'] and t['soundAfterwards'], (t['soundSays'], t['nothingListed']))

try:
    main()
finally:
    left = lr.running_test_copies()
    check('no test copy is left running', not left, left)
say('\n%s' % ('ALL PASS' if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)
