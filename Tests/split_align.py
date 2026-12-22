# The alignment test of the stem split (docs/stem-split-plan.md appendix A 5): every part at the right sample. The null
# test cannot see a part that is 30 samples late (the error pours into Other), so here each of the thirteen parts is
# compared, sample for sample, with what it must be. The pack's engine is "test-fir": fixed band filters with a
# deliberate delay (37 samples in front of 255 taps) that, like a model, are right only away from a chunk's edges.
# What the parts must be is computed another way by Tests/split_ref.cpp (one plain convolution over the whole sound in
# 64-bit: no chunks, no window, none of the helper's code). That proves the chunking, the padding, the delay removal,
# the residuals and, at 48 kHz, both rate conversions.
#     python3 Tests/split_align.py
# Pass: at 44.1 kHz every part within -120 dBFS of what it must be (clicks at known samples, the first and last sample
# among them, a sweep and noise; small chunks for many joins, then the real models' chunk sizes; the lead stage fed the
# song or the vocals). At 48 kHz the sound goes to 44.1 kHz and back through the system's converter, which this check
# can only compare with a converter of its own, on sound that has nothing above 15 kHz: within -110 dBFS there, and the
# cross-correlation of the parts with the Original peaks at lag 0.
import media
from media import check

media.need_helper()
CONVERTED_DBFS = -110.0   # (measured 2026-12-21: -126 to -137)
cases = [  # name, kind, rate, channels, frames, chunks, lead stage's input
    ('align small',   'test',   44100, 2, media.next_prime(120000), media.SMALL, 'vocals'),
    ('align song in', 'test',   44100, 2, media.next_prime(120000), media.SMALL, 'song'),
    ('align real',    'test',   44100, 2, media.next_prime(400000), None,        'song'),   # (8 s, 8 s, 4 s and the kit model's chunk)
    ('align mono',    'test',   44100, 1, 90001,                    media.SMALL, 'vocals'),
    ('align 48k',     'smooth', 48000, 2, 144000,                   media.SMALL, 'song'),
    ('align 96k',     'smooth', 96000, 2, 200000,                   media.SMALL, 'vocals'),
    ('align 22k',     'smooth', 22050, 1, 66150,                    media.SMALL, 'vocals'),
]
for name, kind, rate, channels, frames, chunks, karaoke in cases:
    pack = media.fir_pack(media.WORK + '/pack_' + name.replace(' ', '_'), karaoke=karaoke, chunks=chunks)
    source = media.make(media.WORK + '/%s.wav' % name.replace(' ', '_'), kind, rate, channels, frames, 'float32', seed=3)
    job = media.Job(name, source=source, rate=rate, pack=pack)
    lines, status = job.run()
    if not check(media.result_ok(lines, status), '%s: the helper finished (%s)' % (name, media.last(lines) if status else 'ok')): continue
    converted = rate != 44100
    got = media.ref('fir', job.original(), job.prefix(), karaoke, *(['converted'] if converted else []))
    mark = CONVERTED_DBFS if converted else media.PASS_DBFS
    check(got['sameShape'], '%s: every part as long as the Original (%d samples)' % (name, got['frames']))
    check(got['worstDb'] < mark, '%s: every part within %.1f dBFS of what it must be (worst: %s; pass: under %.0f)' % (name, got['worstDb'], got['worstPart'], mark))
    quiet = [s for s, p in got['parts'].items() if p['peakDb'] < -70]
    check(not quiet, '%s: every part has sound to compare (quiet: %s)' % (name, ', '.join(quiet) or 'none'))
    if converted:
        # (said beside the exact comparison above, not instead of it. Only parts that are one band of the sound, whose
        # filter is symmetric: what is left over (Other, the backing vocals, the drum room) need not peak at lag 0 even
        # when it is exactly right. Judged where the peak of the cross-correlation is sharp enough to tell one sample
        # from the next: a part of low tones has a flat one)
        found = {stem: media.ref('lag', job.part(stem), job.original(), 64) for stem in ('bass', 'kick', 'guitar', 'keys', 'leadVocals')}
        lags = {stem: f['lag'] for stem, f in found.items() if f['neighbour'] < 0.999 and abs(f['correlation']) >= 0.05}
        check(len(lags) >= 2 and all(v == 0 for v in lags.values()), '%s: the parts whose place can be told by correlation sit at lag 0 against the Original (%s)' % (name, lags))
media.done()
