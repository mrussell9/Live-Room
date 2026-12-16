# Denormals on the audio thread (docs/windows-port-plan.md 2.5, docs/realtime-rules.md). A number below about 1.2e-38
# is kept by the processor in a second, slower form (a "denormal"): on a PC's processor a sum or a product that meets
# one can take many times longer (Intel's above all), and the end of every decay passes through them. On Windows the whole device block runs
# with them switched off (juce::ScopedNoDenormals at the top of Timeline::audioDeviceIOCallbackWithContext): such a
# number is taken as 0 and never made. The Mac's arithmetic is as it was (Apple silicon hardly slows on them).
#
# Shown with a song of the check's own in a test copy, silent, on whatever device the computer offers: sixteen tracks,
# eight with their faders at 0 dB and eight turned down 40 dB, and three places in the song:
#   1. on the first eight, a clip at an ordinary level (a tone at -62 dB each: -44 dB together), for what a block costs
#      with nothing odd in it
#   2. on the first eight, a clip whose every sample is a denormal (the tone at 1e-39)
#   3. on the eight turned down, a clip just above them (the tone at 4e-38): the fader's product is the denormal
# For each, three times in turn: what a device block took on average while it played (the copy's own count, /state
# studio.blockMicros over studio.blocks; the middle one of the three is judged), the slowest, the late ones; and what
# the Main mix held (a capture, 32-bit float).
#   - everywhere: a block at place 2 or 3 costs no more than 1.5 times a block at place 1, and none is late
#   - Windows: the Main mix holds nothing but 0 at places 2 and 3 (no denormal reaches the mixes or the outputs)
# Nothing is heard: the copy is muted, and the loudest place is at -44 dB inside it.
#
# On the owner's Windows desktop (Ryzen 5 3600X, Windows Audio at 480 samples, 48 kHz), 2026-12-15: the build before
# the line (11a0858) kept 787,764 denormals in 792,720 samples of the Main mix at place 2 and 789,195 in 794,160 at
# place 3; the build with it, none. The cost hardly moved on that processor (68.5, 71.0 and 70.0 us a block before;
# 69.1, 67.5 and 69.9 us with the line: inside the spread of three turns), so there the 0s are what proves the line,
# and the cost is the bar for a processor that stalls on such numbers (Intel's: not measured here).
#
#   python3 Tests/denormal_blocks.py
import lr, sys, os, struct, math, time
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)

SMALLEST = 1.17549435e-38   # the smallest ordinary float: below it, and not 0, is a denormal
SECONDS = 8                 # each clip's length
HEARD = 5.0                 # how long each is measured

def float_wav(path, level):
    """a mono 32-bit float WAV (format 3: Python's wave module writes whole numbers only), a 150 Hz tone at `level`"""
    samples = struct.pack('<%df' % (SR * SECONDS), *[level * math.sin(2 * math.pi * 150 * i / SR) for i in range(SR * SECONDS)])
    fmt = struct.pack('<HHIIHH', 3, 1, SR, SR * 4, 4, 32)
    body = b'WAVE' + b'fmt ' + struct.pack('<I', len(fmt)) + fmt + b'fact' + struct.pack('<II', 4, SR * SECONDS) + b'data' + struct.pack('<I', len(samples)) + samples
    open(path, 'wb').write(b'RIFF' + struct.pack('<I', len(body)) + body)

def st(): return get('/state')['studio']
def track(name): return next(x for x in st()['tracks'] if x['name'] == name)

def played(start):
    """rolls through the clips that start at `start` and returns (mean block micros, slowest, late blocks, blocks, the Main mix's left side)"""
    f = lr.WORK + '/denormal-heard.wav'
    studio('locate', pos=start + SR // 2); studio('capture', seconds=HEARD + 2); studio('play', wait=0.5)
    studio('resetCounters', wait=HEARD)
    s = st(); studio('stop', wait=0.5); studio('capture', file=f, wait=0.8)
    blocks = max(1, s.get('blocks') or 1)
    return (s.get('blockMicros') or 0) / blocks, s.get('slowestBlockMicros') or 0, s.get('lateBlocks') or 0, blocks, lr.readwav(f)[0]

def said(label, r):
    mean, slowest, late, blocks, L = r
    print('   %-46s a block took %6.1f us on average (slowest %d us, %d late, of %d); the Main mix: %d samples, %d not 0, %d of them denormal, loudest %.3g'
          % (label, mean, slowest, late, blocks, len(L), sum(1 for x in L if x != 0.0), sum(1 for x in L if x != 0.0 and abs(x) < SMALLEST), max([abs(x) for x in L] or [0.0])))

TRACKS = 8
LABELS = {'ordinary': 'ordinary clips (-62 dB each), faders at 0 dB:', 'denormal': 'clips of denormals (1e-39), faders at 0 dB:', 'above': 'clips at 4e-38, faders at -40 dB:'}
own_band()
try:
    start(wait_for_kit=False)
    studio('new', name='Denormals %d' % (time.time() % 100000), wait=1.0)
    files = {'ordinary': lr.WORK + '/denormal-ordinary.wav', 'denormal': lr.WORK + '/denormal-tiny.wav', 'above': lr.WORK + '/denormal-above.wav'}
    float_wav(files['ordinary'], 10 ** (-62 / 20)); float_wav(files['denormal'], 1.0e-39); float_wav(files['above'], 4.0e-38)
    places = {'ordinary': SR, 'denormal': SR * (SECONDS + 2), 'above': SR * (2 * SECONDS + 3)}
    for i in range(TRACKS):
        studio('addTrack', name='At 0 dB %d' % i, kind='audio', source='wet', wait=0.3); t = track('At 0 dB %d' % i)['id']
        studio('addClip', track=t, file=files['ordinary'], start=places['ordinary'], length=SR * SECONDS, offset=0, wait=0.4)
        studio('addClip', track=t, file=files['denormal'], start=places['denormal'], length=SR * SECONDS, offset=0, wait=0.4)
        studio('addTrack', name='Turned down %d' % i, kind='audio', source='wet', wait=0.3); t = track('Turned down %d' % i)['id']
        studio('addClip', track=t, file=files['above'], start=places['above'], length=SR * SECONDS, offset=0, wait=0.4)
        studio('set', track=t, name='gainDb', value=-40, wait=0.3)
    s = st()
    check('the copy plays through a device', (s.get('deviceRate') or 0) > 0 and (s.get('deviceBlock') or 0) > 0, (s.get('deviceRate'), s.get('deviceBlock')))
    print('   the device: %s samples at %s Hz, a block lasts %.0f us' % (s.get('deviceBlock'), s.get('deviceRate'), 1e6 * (s.get('deviceBlock') or 0) / (s.get('deviceRate') or 1)))
    mine = [t for t in s['tracks'] if t['name'].startswith(('At 0 dB', 'Turned down'))]
    check('sixteen tracks, twenty-four clips', len(mine) == 2 * TRACKS and sum(len(t['clips']) for t in mine) == 3 * TRACKS, [(t['name'], len(t['clips'])) for t in s['tracks']])

    for place in places: played(places[place])   # (once unmeasured: the clips' files are read in, the song has rolled)
    runs = {place: [] for place in places}
    for turn in range(3):
        for place in places:
            r = played(places[place]); runs[place].append(r); said(LABELS[place], r)
    middle = {place: sorted(r[0] for r in runs[place])[1] for place in places}
    print('   the middle one of three: ' + ', '.join('%s %.1f us' % (place, middle[place]) for place in places))
    loudest = max(abs(x) for x in runs['ordinary'][0][4])
    check('the ordinary clips are in the Main mix', 0.003 < loudest < 0.012, loudest)
    for place in ('denormal', 'above'):
        label = LABELS[place]
        check('%s a block costs no more than 1.5 times the ordinary clips\'' % label, middle[place] <= 1.5 * middle['ordinary'] + 5.0, '%.1f us against %.1f us (%.2f times)' % (middle[place], middle['ordinary'], middle[place] / max(middle['ordinary'], 1e-9)))
        check('%s no late block' % label, all(r[2] == 0 for r in runs[place]), [r[2] for r in runs[place]])
        held = [x for r in runs[place] for x in r[4]]
        if lr.WIN: check('%s the Main mix holds nothing but 0 (Windows: denormals are off for the whole block)' % label, len(held) > 3 * SR * 3 and all(x == 0.0 for x in held), '%d samples, %d not 0' % (len(held), sum(1 for x in held if x != 0.0)))
        else: print('   (the Mac leaves denormals on outside the amp: what the Main mix holds is printed, not judged)')
finally:
    stop()
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
