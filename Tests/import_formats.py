# The import of a song file by liveroom-media (Import audio...; Source/Media/Main.cpp): wav, aiff and flac at four rates
# and three depths, mono and stereo, and a six-channel file (its first two channels kept, exactly); m4a (AAC and Apple Lossless) made at test time from made-up sound with the Mac's
# own afconvert; mp3 from a made-up fixture (afconvert cannot write mp3: Tests/fixtures/made_up_smooth.mp3 is two
# seconds of split_ref's "smooth" sound, seed 11, written once with libsndfile). No test copy, no device, no sound.
#     python3 Tests/import_formats.py
# For every file, into a song at 48 kHz and into one at 44.1 kHz:
#   - the Original is 32-bit float at the song's rate, with the file's channels, and as long as it must be to the sample;
#   - at the file's own rate it holds the file's own samples, exactly (so a click stays on its sample);
#   - at another rate it is within -110 dBFS of the same sound through this check's own converter
#     (Tests/split_ref.cpp: a long windowed sinc), on sound with nothing above 15 kHz or a third of its rate; within
#     -100 dBFS for a 16-bit file, whose own rounding noise reaches up to half its rate, where two converters differ;
#   - lossy files (AAC, mp3): the length, the place (lag of the cross-correlation with the sound they were made from)
#     and the likeness are printed and must be: AAC as long as its source to the sample and at lag 0.
# A sweep to 0.49 of the rate, brought down to a lower rate, leaves nothing where it ran above the new rate's half.
# The loudness and true peak written with the import are checked on two tones whose values are known.
# The file given is never changed, and its folder is named nowhere in what the helper prints or writes.
import math, os
import media
from media import check

media.need_helper()
W = media.WORK
CONVERTED_DBFS = {'pcm16': -100.0, 'pcm24': -110.0, 'float32': -110.0}   # (measured 2026-12-21: 16-bit -110; the others under -120)
ALIAS_DB = -100.0
runs = 0

def imported(name, source, rate):
    global runs
    job = media.Job(name, what='import', source=source, rate=rate)
    lines, status = job.run()
    runs += 1
    return job, lines, status

worst = {'same': -999.0, 'pcm16': -999.0, 'pcm24': -999.0, 'float32': -999.0}
bad = []
def lossless(label, wav, source, file_rate, depth):
    """`source` holds exactly the samples of `wav` (the WAV this check wrote)."""
    for song_rate in (48000, 44100):
        job, lines, status = imported('%s to %d' % (label, song_rate), source[song_rate == file_rate], song_rate)
        if not media.result_ok(lines, status): bad.append('%s into %d: %s' % (label, song_rate, media.last(lines))); continue
        got = media.ref('rate', wav[song_rate == file_rate], job.original())
        ok = got['sameChannels'] and got['format'] == 'float32' and got['rate'] == song_rate and got['frames'] == got['framesWanted']
        kind = 'same' if song_rate == file_rate else depth
        worst[kind] = max(worst[kind], got['errorDb'])
        if not ok or got['errorDb'] >= (-150.0 if kind == 'same' else CONVERTED_DBFS[depth]):
            bad.append('%s into %d: %s' % (label, song_rate, got))

count = 0
for rate in (22050, 44100, 48000, 96000):
    for channels in (1, 2):
        for depth in ('pcm16', 'pcm24', 'float32'):
            tag = '%d_%d_%s' % (rate, channels, depth)
            # [0]: sound with nothing above 15 kHz, for the other rate; [1]: clicks, a sweep and noise, for the file's own rate
            wav = [media.make('%s/%s_smooth.wav' % (W, tag), 'smooth', rate, channels, int(rate * 1.5), depth, seed=2),
                   media.make('%s/%s_test.wav' % (W, tag), 'test', rate, channels, media.next_prime(int(rate * 0.7)), depth, seed=2)]
            lossless('wav ' + tag, wav, wav, rate, depth); count += 1
            made = {'pcm16': ('AIFF', 'BEI16', 'aiff'), 'pcm24': ('AIFF', 'BEI24', 'aiff'), 'float32': ('AIFC', 'BEF32', 'aifc')}[depth]
            other = [w[:-4] + '.' + made[2] for w in wav]
            if all(media.afconvert(w, o, '-f', made[0], '-d', made[1]) for w, o in zip(wav, other)): lossless('aiff ' + tag, wav, other, rate, depth); count += 1
            else: bad.append('afconvert could not write %s' % other[0])
            if depth != 'float32':
                other = [w[:-4] + '.flac' for w in wav]
                if all(media.afconvert(w, o, '-f', 'flac', '-d', 'flac') for w, o in zip(wav, other)): lossless('flac ' + tag, wav, other, rate, depth); count += 1
                else: bad.append('afconvert could not write %s' % other[0])
            if depth == 'pcm16' and rate >= 44100:
                other = [w[:-4] + '_alac.m4a' for w in wav]
                if all(media.afconvert(w, o, '-f', 'm4af', '-d', 'alac') for w, o in zip(wav, other)): lossless('alac ' + tag, wav, other, rate, depth); count += 1
                else: bad.append('afconvert could not write %s' % other[0])
check(not bad, '%d lossless files (wav, aiff, aifc, flac, Apple Lossless; 22.05 to 96 kHz; 16-bit, 24-bit, float; mono, stereo), each into a 48 kHz and a 44.1 kHz song: '
      'every Original is float at the song\'s rate, the file\'s channels, the right length to the sample%s' % (count, '' if not bad else '\n      ' + '\n      '.join(bad[:12])))
check(worst['same'] < -150.0, 'at the file\'s own rate the Original holds the file\'s own samples (largest difference: %s)' % ('none' if worst['same'] <= -900 else '%.1f dBFS' % worst['same']))
check(all(worst[d] < CONVERTED_DBFS[d] for d in CONVERTED_DBFS), 'at another rate it is within %.1f dBFS (24-bit), %.1f (float), %.1f (16-bit) of this check\'s own converter (pass: under -110, -110, -100)'
      % (worst['pcm24'], worst['float32'], worst['pcm16']))

# six channels in: the first two are kept, exactly (from Tests/split_edges.py, which went with song splitting)
six = media.make(W + '/six.wav', 'test', 44100, 6, 40009, 'pcm16', seed=5)
job, lines, status = imported('six channels', six, 44100)
if check(media.result_ok(lines, status), 'a six-channel file is imported (%s)' % ('ok' if status == 0 else media.last(lines))):
    same = media.ref('rate', six, job.original())
    check(same['sameChannels'] and same['frames'] == 40009 and same['format'] == 'float32' and same['errorDb'] < -150,
          'six channels: the Original is its first two channels, its own samples (difference %.1f dBFS), 40009 samples, float' % same['errorDb'])

# lossy files
for rate in (44100, 48000):
    wav = media.make('%s/lossy_%d.wav' % (W, rate), 'smooth', rate, 2, rate * 3, 'pcm16', seed=4)
    m4a = wav[:-4] + '.m4a'
    if not check(media.afconvert(wav, m4a, '-f', 'm4af', '-d', 'aac', '-b', '192000'), 'afconvert wrote an AAC .m4a at %d Hz' % rate): continue
    job, lines, status = imported('aac %d' % rate, m4a, rate)
    if not check(media.result_ok(lines, status), 'AAC at %d Hz is imported (%s)' % (rate, 'ok' if status == 0 else media.last(lines))): continue
    info, lag = media.ref('info', job.original()), media.ref('lag', job.original(), wav, 4096)
    check(info['frames'] == rate * 3 and lag['lag'] == 0 and lag['correlation'] > 0.99,
          'AAC at %d Hz: %d samples for %d, lag %d, likeness %.4f' % (rate, info['frames'], rate * 3, lag['lag'], lag['correlation']))
wav = media.make(W + '/mp3_source.wav', 'smooth', 44100, 2, 88200, 'pcm16', seed=11)
for song_rate in (44100, 48000):
    job, lines, status = imported('mp3 to %d' % song_rate, media.lr.REPO + '/Tests/fixtures/made_up_smooth.mp3', song_rate)
    if not check(media.result_ok(lines, status), 'the mp3 is imported into a %d Hz song (%s)' % (song_rate, 'ok' if status == 0 else media.last(lines))): continue
    info = media.ref('info', job.original())
    if song_rate == 44100:
        lag = media.ref('lag', job.original(), wav, 4096)
        check(abs(info['frames'] - 88200) <= 2 * 1152 and abs(lag['lag']) <= 1152 + 529 and lag['correlation'] > 0.98,
              'mp3: %d samples for 88200 (an mp3 is whole frames of 1152), lag %d (the format\'s own start, unless the file says how much to drop), likeness %.4f' % (info['frames'], lag['lag'], lag['correlation']))
    else:
        check(info['rate'] == 48000 and info['format'] == 'float32', 'mp3 into 48 kHz: %d samples, float' % info['frames'])

# a sweep brought down: nothing where it ran above the new rate's half
for file_rate, song_rate in ((96000, 48000), (96000, 44100), (48000, 44100)):
    seconds = 4.0
    sweep = media.make('%s/sweep_%d.wav' % (W, file_rate), 'sweep', file_rate, 2, int(file_rate * seconds), 'float32')
    job, lines, status = imported('sweep %d to %d' % (file_rate, song_rate), sweep, song_rate)
    if not check(media.result_ok(lines, status), 'the sweep at %d Hz is imported into %d Hz' % (file_rate, song_rate)): continue
    above = (1.02 * song_rate / 2 - 20.0) / (0.49 * file_rate - 20.0) * seconds   # (when the sweep passes 1.02 of the new half rate)
    power = media.ref('power', job.original(), int(0.1 * seconds * song_rate), int(0.3 * seconds * song_rate), int(above * song_rate), int((seconds - 0.02) * song_rate))['power']
    rise = 10 * math.log10(max(power[1], 1e-30) / power[0])
    check(rise < ALIAS_DB, 'sweep %d -> %d Hz: where it ran above %.0f Hz the Original holds %.1f dB of its level (pass: under %.0f)' % (file_rate, song_rate, 1.02 * song_rate / 2, rise, ALIAS_DB))

# loudness and true peak, on tones whose values are known
tone = media.make(W + '/tone_1k.wav', 'sine:1000:0.0707946:0', 48000, 2, 48000 * 6, 'float32')
job, lines, status = imported('tone', tone, 48000)
o = media.last(lines).get('original', {})
check(status == 0 and abs(o['lufs'] + 23.0) < 0.1, 'a 1 kHz tone at -23 dBFS on both sides reads %.2f LUFS (EBU Tech 3341\'s first signal: -23.0 within 0.1)' % o.get('lufs', 0))
check(media.sha(job.original()) is not None and media.ref('rate', tone, job.original())['errorDb'] < -150, 'the tone itself is unchanged: loudness is measured, never applied')
quarter = media.make(W + '/quarter.wav', 'sine:12000:0.5:45', 48000, 2, 48000 * 3, 'float32')
job, lines, status = imported('quarter', quarter, 48000)
o = media.last(lines).get('original', {})
check(status == 0 and abs(o['peakDb'] + 9.03) < 0.02 and abs(o['truePeakDb'] + 6.02) < 0.15,
      'a tone at a quarter of the rate whose samples all miss its crests: sample peak %.2f dB (-9.03), true peak %.2f dB (-6.02 within 0.15)' % (o.get('peakDb', 0), o.get('truePeakDb', 0)))

# the file given is never changed, its folder named nowhere
before = media.sha(tone)
job, lines, status = imported('untouched', tone, 44100)
told = repr(lines) + ''.join(open(os.path.join(job.media, n), 'rb').read().decode('latin-1') for n in job.left_in_media())
check(media.sha(tone) == before and W not in told.replace(job.media, ''), 'the file given is unchanged and its folder is named nowhere in what the helper printed or wrote (its own name is: "%s")' % media.last(lines)['original'].get('sourceName'))
print('(%d imports run)' % runs)
media.done()
