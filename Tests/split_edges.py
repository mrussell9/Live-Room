# The stem split on the edge inputs of docs/stem-split-plan.md appendix A 5, with the test engine (no model file):
# shorter than one chunk, one sample, a prime length, mono, six channels, 22.05 / 44.1 / 48 / 96 kHz, 16-bit / 24-bit /
# float, silence, DC, a full-scale square. For each: the helper finishes; thirteen parts, each exactly as long as the
# Original, at its rate and channel count, 32-bit float, no value that is not a number; the parts add up to the
# Original within -120 dBFS; and where the sound is at 44.1 kHz each part is, sample for sample, what it must be
# (Tests/split_ref.cpp's own plain convolution). Six channels in: the first two are kept, exactly.
#     python3 Tests/split_edges.py
import media
from media import check

media.need_helper()
small = media.fir_pack(media.WORK + '/pack_small', chunks=media.SMALL)
real = media.fir_pack(media.WORK + '/pack_real')   # (the real models' chunk sizes: 8 s, 8 s, 4 s, 2.96 s)
cases = [  # name, kind, rate, channels, frames, format, pack, the song's rate
    ('edge under a chunk', 'test',    44100, 2, 30011,  'float32', real,  44100),
    ('edge one sample',    'dc',      44100, 2, 1,      'float32', real,  44100),
    ('edge one at 48k',    'dc',      48000, 2, 1,      'pcm16',   real,  48000),
    ('edge two samples',   'test',    44100, 1, 2,      'pcm24',   small, 44100),
    ('edge prime',         'test',    44100, 2, 100003, 'pcm24',   small, 44100),
    ('edge one chunk',     'test',    44100, 2, 8192,   'float32', small, 44100),
    ('edge mono',          'test',    44100, 1, 50021,  'pcm16',   small, 44100),
    ('edge six channels',  'test',    44100, 6, 40009,  'pcm16',   small, 44100),
    ('edge 22k',           'test',    22050, 2, 30011,  'pcm16',   small, 22050),
    ('edge 48k',           'test',    48000, 2, 70001,  'pcm24',   small, 48000),
    ('edge 96k',           'test',    96000, 2, 120011, 'float32', small, 96000),
    ('edge silence',       'silence', 44100, 2, 50021,  'pcm16',   small, 44100),
    ('edge silence 48k',   'silence', 48000, 2, 50021,  'float32', small, 48000),
    ('edge dc',            'dc',      44100, 2, 50021,  'float32', small, 44100),
    ('edge square',        'square',  44100, 2, 50021,  'pcm16',   small, 44100),
    ('edge square 48k',    'square',  48000, 2, 50021,  'float32', small, 48000),
]
for name, kind, rate, channels, frames, fmt, pack, song_rate in cases:
    tag = name.replace(' ', '_')
    source = media.make(media.WORK + '/%s.wav' % tag, kind, rate, channels, frames, fmt, seed=5)
    job = media.Job(name, source=source, rate=song_rate, pack=pack)
    lines, status = job.run()
    if not check(media.result_ok(lines, status), '%s: the helper finished (%s)' % (name, media.last(lines) if status else 'ok')): continue
    null = media.null_of(job)
    kept = min(channels, 2)
    check(null['sameShape'] and null['finite'] and null['frames'] == frames and null['channels'] == kept and null['parts'] == 13,
          '%s: thirteen parts of %d sample(s) and %d channel(s), all numbers' % (name, frames, kept))
    check(null['nullDb'] < media.PASS_DBFS, '%s: the parts add up to the Original within %.1f dBFS' % (name, null['nullDb']))
    if rate == song_rate:
        same = media.ref('rate', source, job.original())
        check(same['sameChannels'] or channels > 2, '%s: the Original has the file\'s channels' % name)
        check(same['frames'] == frames and same['format'] == 'float32' and same['errorDb'] < -150, '%s: the Original is the file\'s own samples (difference %.1f dBFS), as 32-bit float' % (name, same['errorDb']))
    if song_rate == 44100:
        got = media.ref('fir', job.original(), job.prefix(), 'vocals')
        check(got['sameShape'] and got['worstDb'] < media.PASS_DBFS, '%s: every part within %.1f dBFS of what it must be (worst: %s)' % (name, got['worstDb'], got['worstPart']))
    manifest = job.manifest()
    if kind == 'silence':
        check(manifest['original']['lufs'] is None and all(p['peakDb'] is None for p in manifest['parts']), '%s: silence is written as no level at all (null), not as a number' % name)
    else:
        check(isinstance(manifest['original']['peakDb'], float), '%s: the Original\'s peak is in the manifest (%.2f dB)' % (name, manifest['original']['peakDb']))
media.done()
