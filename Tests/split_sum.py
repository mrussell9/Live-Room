# The null test of the stem split (docs/stem-split-plan.md appendix A 5): the part files added up, minus the Original,
# stay under -120 dBFS over the whole length, and every part is exactly as long as the Original, at its rate, in its
# number of channels, as 32-bit float. Run with the test engine (no model file) on made-up sound at four rates, mono
# and stereo, 16-bit to float, and on sound louder than full scale. liveroom-media is run as a command-line program:
# no test copy, no device, no sound. The same test with the real models is in split_models.py.
#     python3 Tests/split_sum.py
import media
from media import check

media.need_helper()
pack = media.fir_pack(media.WORK + '/pack', chunks=media.SMALL)
cases = [  # name, kind, file's rate, channels, frames, file's format, song's rate
    ('sum 44k',       'test',  44100, 2, media.next_prime(160000), 'pcm16',   44100),
    ('sum 44k to 48', 'test',  44100, 2, media.next_prime(160000), 'pcm24',   48000),
    ('sum 48k',       'test',  48000, 2, 150001,                   'float32', 48000),
    ('sum 96k',       'test',  96000, 2, 200003,                   'pcm24',   96000),
    ('sum 22k mono',  'test',  22050, 1, 60013,                    'pcm16',   48000),
    ('sum loud',      'loud',  48000, 2, 100003,                   'float32', 48000),
    ('sum song',      'song',  44100, 2, 220500,                   'pcm16',   48000),
]
for name, kind, rate, channels, frames, fmt, song_rate in cases:
    source = media.make(media.WORK + '/%s.wav' % name.replace(' ', '_'), kind, rate, channels, frames, fmt)
    job = media.Job(name, source=source, rate=song_rate, pack=pack)
    lines, status = job.run()
    if not check(media.result_ok(lines, status), '%s: the helper finished (%s)' % (name, media.last(lines) if status else 'ok')): continue
    null = media.null_of(job)
    wanted = max(1, round(frames * song_rate / rate))
    check(null['sameShape'] and null['frames'] == wanted and null['channels'] == channels and null['parts'] == 13,
          '%s: thirteen parts, each %d samples of %d channel(s) as the Original, float at the song\'s rate (%d found)' % (name, wanted, channels, null['frames']))
    check(null['finite'] and null['nullDb'] < media.PASS_DBFS,
          '%s: the parts add up to the Original within %.1f dBFS (pass: under %.0f; the Original peaks at %.1f)' % (name, null['nullDb'], media.PASS_DBFS, null['originalPeakDb']))
    manifest = job.manifest()
    listed = {p['stem']: p for p in manifest['parts']}
    check(manifest.get('complete') is True and sorted(listed) == sorted(media.LEAVES) and manifest['original']['sha256'] == media.sha(job.original()),
          '%s: the manifest is complete, lists the thirteen parts and the Original\'s SHA-256' % name)
    kick = media.ref('info', job.part('kick'))
    check(abs(listed['kick']['peakDb'] - kick['peakDb']) < 0.02, '%s: the manifest\'s peak of Kick (%.2f dB) is the file\'s (%.2f dB)' % (name, listed['kick']['peakDb'], kick['peakDb']))
    left = job.left_in_media()
    check(len(left) == 15 and not any('.jobs' in n or n.endswith('.tmp') for n in left), '%s: the media folder holds the Original, thirteen parts and the manifest; the job folder is gone (%d files)' % (name, len(left)))
media.done()
