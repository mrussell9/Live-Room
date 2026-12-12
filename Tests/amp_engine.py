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
    for name, words in (('a1_44k.nam', '44.1 kHz'), ('heavy.nam', 'too heavy'), ('wild.nam', 'could not be read'), ('junk.nam', 'could not be read'),
                        ('convnet.nam', 'cannot be played live'), ('convnet_inside.nam', 'cannot be played live'),
                        ('junk.wav', 'could not be read'), ('notes.txt', '.nam')):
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
        check('%-9s to its top, its bottom and back: no step larger than 1.5 times the steady sound\'s' % e['name'], e['worstStepRatio'] <= 1.5, 'worst %.2f times, loudest %.3f' % (e['worstStepRatio'], e['loudest']))
    check('thirteen settings, each a number all the way', len(k['each']) == 13 and k['eachFinite'], len(k['each']))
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

try:
    main()
finally:
    left = lr.running_test_copies()
    check('no test copy is left running', not left, left)
say('\n%s' % ('ALL PASS' if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)
