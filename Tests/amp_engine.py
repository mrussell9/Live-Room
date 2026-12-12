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
    check('fourteen settings, Input level the first, each a number all the way', len(k['each']) == 14 and k['each'][0]['name'] == 'Input level' and k['eachFinite'], len(k['each']))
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

try:
    main()
finally:
    left = lr.running_test_copies()
    check('no test copy is left running', not left, left)
say('\n%s' % ('ALL PASS' if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)
