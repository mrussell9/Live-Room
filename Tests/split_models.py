# The stem split with the real models (docs/stem-split-plan.md appendix A 5), on made-up sound. SKIPPED (exit 77)
# unless LIVEROOM_TEST_MODELS names a model pack (tools/stem-models/make_pack.py makes one; the weights are never in
# the repository). liveroom-media is run as a command-line program: no test copy, no device, no sound. It uses the
# graphics processor for about two minutes.
#     LIVEROOM_TEST_MODELS=<pack folder> python3 Tests/split_models.py
#   - A made-up song (a beat, a bass, chords, a sung-like tone; 20 s at 44.1 kHz) into a 48 kHz song: thirteen parts
#     that add up to the Original within -120 dBFS; every part that has sound, and whose cross-correlation with the
#     Original has a peak sharp enough to place, peaks at lag 0.
#   - Steady noise (30 s) into a 44.1 kHz song: the level of each part over the cross-fades between chunks against its
#     level between them, for every stage the part went through: a chunking fault shows as a steady rise or dip of
#     1 dB or more (judged where the part holds real sound, within 20 dB of the input).
#   - The helper's own memory ceiling: with "memoryMB" far under what a model needs it stops with "outOfMemory".
# What the models put where is the models' business and is not judged here.
import json, math
import media
from media import check

media.need_helper()
pack = media.need_models()
facts = json.load(open(pack + '/pack.json'))
chunk_of = {s['stage']: s['chunk'] for s in facts['stages']}
overlap = facts['overlap']
print('pack: %s %s (%s), the lead-vocal model hears the %s' % (facts['id'], facts['version'], facts['engine'], facts['karaokeInput']))

def said(lines):
    r = media.last(lines)
    return 'stages ' + ', '.join('%s %.1f s' % (k, v['seconds']) for k, v in r.get('stages', {}).items()) + '; %.1f s in all; peak memory %.0f MB' % (r.get('seconds', 0), r.get('peakMemoryMB', 0))

# a made-up song, through both rate conversions
source = media.make(media.WORK + '/song.wav', 'song', 44100, 2, 44100 * 20, 'pcm16', seed=3)
job = media.Job('models song', source=source, rate=48000, pack=pack)
lines, status = job.run()
if check(media.result_ok(lines, status), 'a 20 s made-up song is separated (%s)' % (said(lines) if status == 0 else media.last(lines))):
    null = media.null_of(job)
    check(null['sameShape'] and null['finite'] and null['frames'] == 48000 * 20, 'thirteen parts, each as long as the Original (%d samples at 48 kHz)' % null['frames'])
    check(null['nullDb'] < media.PASS_DBFS, 'the parts add up to the Original within %.1f dBFS' % null['nullDb'])
    engines = [media.last(lines)['stages'][s].get('engine', {}) for s in ('vocals', 'lead', 'parts', 'kit')]
    check(all(e.get('tf32') is False for e in engines), 'every model ran with MLX\'s reduced-precision products off (MLX %s)' % engines[0].get('mlx'))
    judged = 0
    for stem in media.LEAVES:
        lag = media.ref('lag', job.part(stem), job.original(), 256)
        if lag['rmsADb'] < -70: print('      %-14s %7.1f dBFS: no sound, not judged' % (stem, lag['rmsADb'])); continue
        sharp = lag['neighbour'] < 0.999 and abs(lag['correlation']) >= 0.05   # (the trial's rule: a bass note or a held tone gives 0.9996 and more, and the peak then moves a sample either way by itself)
        print('      %-14s %7.1f dBFS  lag %+d  correlation %+.3f  next sample %.6f of the peak%s' % (stem, lag['rmsADb'], lag['lag'], lag['correlation'], lag['neighbour'],
              '' if sharp else '  (too flat or too weak to place: not judged)'))
        if sharp:
            judged += 1
            if lag['lag'] != 0: check(False, '%s sits at lag %d against the Original' % (stem, lag['lag']))
    check(judged >= 4, '%d parts judged, each at lag 0 against the Original' % judged)

# steady noise: the joins between chunks
n = 44100 * 30
source = media.make(media.WORK + '/noise.wav', 'noise', 44100, 2, n, 'float32', seed=9)
job = media.Job('models noise', source=source, rate=44100, pack=pack)
lines, status = job.run()
if check(media.result_ok(lines, status), '30 s of steady noise is separated (%s)' % (said(lines) if status == 0 else media.last(lines))):
    went_through = {'vocals': list(media.LEAVES), 'lead': ['leadVocals', 'backingVocals'], 'parts': ['bass', 'guitar', 'keys', 'other', 'kick', 'snare', 'toms', 'hihat', 'ride', 'crash', 'drumRoom'],
                    'kit': ['kick', 'snare', 'toms', 'hihat', 'ride', 'crash', 'drumRoom']}
    input_rms = media.ref('info', job.original())['rmsDb']
    worst, judged = 0.0, 0
    for stem in media.LEAVES:
        rms = media.ref('info', job.part(stem))['rmsDb']
        row = {}
        for stage, chunk in chunk_of.items():
            if stem not in went_through[stage]: continue
            fade = round(overlap * chunk); step = chunk - fade
            in_fade, between = [], []
            k = 1
            while k * step - fade + step <= n:
                a = k * step - fade
                in_fade += [a, a + fade]; between += [a + fade, a + step]; k += 1
            if not in_fade: continue
            p = media.ref('power', job.part(stem), *(in_fade + between))['power']
            half = len(p) // 2
            if sum(p[half:]) > 0 and sum(p[:half]) > 0: row[stage] = 10 * math.log10((sum(p[:half]) / half) / (sum(p[half:]) / half))
        real = rms >= input_rms - 20.0
        print('      %-14s %7.1f dBFS  %s%s' % (stem, rms, '  '.join('%s %+.2f dB' % kv for kv in row.items()), '' if real else '  (too little sound in this part: not judged)'))
        if real and row: judged += 1; worst = max([worst] + [abs(v) for v in row.values()])
    check(judged >= 1 and worst < 1.0, 'the level over the cross-fades against the level between them: worst %.2f dB in %d part(s) judged (pass: under 1 dB)' % (worst, judged))
    null = media.null_of(job)
    check(null['nullDb'] < media.PASS_DBFS, 'the noise\'s parts add up to it within %.1f dBFS' % null['nullDb'])

# the helper's own ceiling
source = media.make(media.WORK + '/short.wav', 'song', 44100, 2, 44100 * 9, 'pcm16', seed=4)
job = media.Job('models ceiling', source=source, rate=44100, pack=pack, memoryMB=300)
lines, status = job.run()
check(media.error_of(lines, status) == 'outOfMemory', 'with a ceiling of 300 MB the helper stops with "outOfMemory" (%s)' % (media.last(lines).get('detail') or media.last(lines)))
check('models ceiling.wav' in job.left_in_media() and not any(' - ' in n for n in job.left_in_media()), 'and leaves the Original and no part')
media.done()
