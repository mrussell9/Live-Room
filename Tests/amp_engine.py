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
#      older ones mean 0 and stay the same bytes); presets leave it with the player and a scene puts it back
#
# "Nothing on the heap": every malloc, realloc and free made by the thread that is inside processBlock is counted
# (macOS's malloc_logger hook). 0 is the rule (docs/realtime-rules.md 2).
#
#   python3 Tests/amp_engine.py
import json, os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models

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
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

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
    report = FOLDER + '/report.json'
    out = lr.once(['--test-amp', FOLDER, report], timeout=600)
    check('the copy ran the amp and reported', 'AMP done' in out and os.path.exists(report), out.strip()[-400:])
    if not os.path.exists(report): return
    r = json.load(open(report))
    check('the run reached its end', r.get('done') is True)

    say('\n1. Files a player adds')
    a = r['added']
    for name in ('a2.nam', 'a2b.nam', 'a1_standard.nam', 'a1_nano.nam', 'speaker.nam', 'cab.wav', 'cab2.wav', 'cab_long.wav'):
        check('%s is accepted and copied in under its fingerprint' % name, a[name]['ok'] and a[name]['inFolder'] and len(a[name]['id']) == 64, a[name]['error'] + ' ' + a[name]['detail'])
    check('an amp sound takes the name its file carries', a['a2.nam']['name'] == 'Script A2 one', a['a2.nam']['name'])
    check('a cab takes its file\'s name', a['cab.wav']['name'] == 'cab', a['cab.wav']['name'])
    check('a sound captured with its speaker is known as one', a['speaker.nam']['includesSpeaker'] and not a['a2.nam']['includesSpeaker'])
    for name, words in (('a1_44k.nam', '44.1\u00a0kHz'), ('heavy.nam', 'too heavy'), ('wild.nam', 'can read'), ('junk.nam', 'can read'),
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
    check('fifteen settings, Input level the first, Transpose after Output level, each a number all the way',
          len(k['each']) == 15 and k['each'][0]['name'] == 'Input level' and [e['name'] for e in k['each']][3:5] == ['Output level', 'Transpose'] and k['eachFinite'], len(k['each']))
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
    check('and said by its name', 'Somebody\'s amp' in m['status'] and 'not on this Mac' in m['status'], m['status'])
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
        check('fifteen settings: `input` still the first, `cabOn` still the last', (t['count'], t['firstId'], t['lastId']) == (15, 'input', 'cabOn'), (t['count'], t['firstId'], t['lastId']))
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

try:
    main()
finally:
    left = lr.running_test_copies()
    check('no test copy is left running', not left, left)
say('\n%s' % ('ALL PASS' if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)
