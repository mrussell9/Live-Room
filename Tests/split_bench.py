# The stem split measured against the trial that chose its models (docs/stem-split-plan.md section 10b; the trial's
# folder is not in the repository). SKIPPED (exit 77) unless LIVEROOM_TEST_MODELS names a model pack and
# LIVEROOM_TEST_TRIAL names the trial's folder (its out/song/song.wav and out/align/align.wav are made-up sound from
# its make_song.py; its out/chain/* are the parts its Python chain made from them with the same weights). No real
# song is read. liveroom-media is run as a command-line program at its usual low priority: no test copy, no device,
# no sound. About seven minutes of the graphics processor.
#     LIVEROOM_TEST_MODELS=<pack> LIVEROOM_TEST_TRIAL=<trial folder> python3 Tests/split_bench.py
#   - The made-up four-minute song with the pack as it is (first, while the machine is cool): the time for the whole
#     job and each stage, the helper's peak memory, the null test, and how far the eleven parts that do not depend on
#     what the lead-vocal model is fed are from the trial's. Pass: 8 minutes or less (the plan's mark; the trial took
#     321 s), peak memory within the helper's 4096 MB ceiling (the trial: 3.85 GB), the parts add up within -120 dBFS.
#   - Parity: the trial's 30 s alignment sound, with the lead-vocal model fed the vocals as the trial fed it: each of
#     the thirteen parts against the trial's file, sample for sample (the pass marks and their reason are below).
import json, os, sys, time
import media, lr
from media import check

media.need_helper()
pack = media.need_models()
trial = os.environ.get('LIVEROOM_TEST_TRIAL', '')
if not os.path.exists(trial + '/out/song/song.wav') or not os.path.exists(trial + '/out/chain/song_mlx_utility/kick.wav'):
    print('SKIPPED: set LIVEROOM_TEST_TRIAL to the stem-split trial\'s folder (out/song/song.wav and out/chain/song_mlx_utility). Not run.')
    sys.exit(lr.SKIPPED)
THEIRS = {'leadVocals': 'lead_vocals', 'backingVocals': 'backing_vocals', 'bass': 'bass', 'guitar': 'guitar', 'keys': 'keys', 'other': 'other', 'kick': 'kick',
          'snare': 'snare', 'toms': 'toms', 'hihat': 'hihat', 'ride': 'ride', 'crash': 'crash', 'drumRoom': 'drum_room'}
# How alike can two runs of this chain be? Its networks magnify the smallest difference: the trial's own Python chain,
# its input nudged by noise at -140 dBFS (under a 24-bit file's last bit), gives parts that differ from its own by up
# to -45 dBFS at their worst sample and -75 dBFS rms (measured 2026-12-21 on the 30 s alignment sound; run twice on
# the same input it gives the same bytes). The helper is other code around the same weights (another FFT, in 64-bit),
# so it cannot be nearer than that; measured: -59 dBFS at the worst sample, -93 dBFS rms. The pass marks sit between.
PARITY_PEAK_DBFS, PARITY_RMS_DBFS = -50.0, -85.0
facts = json.load(open(pack + '/pack.json'))

def compare(job, folder, stems):
    peak, rms = -999.0, -999.0
    for stem in stems:
        d = media.ref('diff', trial + '/out/chain/%s/%s.wav' % (folder, THEIRS[stem]), job.part(stem))
        print('      %-14s the trial\'s peaks at %7.1f dBFS; difference: worst sample %7.1f dBFS, rms %7.1f dBFS%s' % (stem, d['peakADb'], d['peakDb'], d['rmsDb'], '' if d['sameShape'] else '  NOT THE SAME LENGTH'))
        peak, rms = max(peak, d['peakDb'] if d['sameShape'] else 0.0), max(rms, d['rmsDb'] if d['sameShape'] else 0.0)
    return peak, rms

def chunks(r):
    return '; '.join('%s: a chunk took %.2f s at first, %.2f s in the middle, %.2f s at the end' % (k, v['engine']['chunkFirst'], v['engine']['chunkMedian'], v['engine']['chunkLast'])
                     for k, v in r.get('stages', {}).items() if 'chunkMedian' in v.get('engine', {}))

def said(r): return ', '.join('%s %.1f s' % (k, v['seconds']) for k, v in r.get('stages', {}).items())

# the four-minute song
job = media.Job('bench song', source=trial + '/out/song/song.wav', rate=44100, pack=pack)
began = time.time()
lines, status = job.run()
wall = time.time() - began
if check(media.result_ok(lines, status), 'the made-up four-minute song is imported and separated' if status == 0 else str(media.last(lines))):
    r = media.last(lines)
    print('      %s' % said(r))
    print('      %s' % chunks(r))
    print('      the trial (Python, MLX, utility priority): kim 77.4 s, karaoke 101.5 s, sw 100.2 s, drumsep 42.2 s; 321.3 s; peak memory 3850 MB')
    check(wall <= 480.0, 'the whole job took %.1f s (%.1f s by the helper\'s own count; pass: 480 s or less; the trial\'s chain: 321 s)' % (wall, r['seconds']))
    check(r['peakMemoryMB'] <= 4096.0, 'the helper\'s peak memory was %.0f MB (pass: within its 4096 MB ceiling; the trial: 3850 MB)' % r['peakMemoryMB'])
    null = media.null_of(job)
    check(null['sameShape'] and null['nullDb'] < media.PASS_DBFS, 'the thirteen parts add up to the Original within %.1f dBFS (the trial: -139.0)' % null['nullDb'])
    stems = [s for s in media.LEAVES if facts['karaokeInput'] == 'vocals' or s not in ('leadVocals', 'backingVocals')]
    peak, rms = compare(job, 'song_mlx_utility', stems)
    print('      (%d parts against the trial\'s: worst sample %.1f dBFS, rms %.1f dBFS. Printed, not judged: how far a nudge moves the trial\'s own chain on this song was not measured%s)' % (len(stems), peak, rms,
          '' if len(stems) == 13 else '; lead and backing vocals are not compared: the trial fed that model the vocals, this pack feeds it the song'))
    size = sum(os.path.getsize(job.media + '/' + n) for n in job.left_in_media())
    print('      on disk: %.2f GB for the Original and thirteen parts at 44.1 kHz' % (size / 1e9))
# parity on the 30 s alignment sound, the lead-vocal model fed the vocals (a variant of the pack, its weights linked)
variant = media.WORK + '/pack_vocals'
os.makedirs(variant, exist_ok=True)
for entry in facts['files']: os.symlink(os.path.realpath(pack + '/' + entry['file']), variant + '/' + entry['file'])
json.dump(dict(facts, id=facts['id'] + '-vocals', karaokeInput='vocals'), open(variant + '/pack.json', 'w'))
job = media.Job('bench align', source=trial + '/out/align/align.wav', rate=44100, pack=variant)
lines, status = job.run()
if check(media.result_ok(lines, status), 'the trial\'s 30 s alignment sound is separated (%s; peak memory %.0f MB)' % (said(media.last(lines)), media.last(lines).get('peakMemoryMB', 0)) if status == 0 else str(media.last(lines))):
    peak, rms = compare(job, 'align_song_mlx', list(media.LEAVES))
    check(peak < PARITY_PEAK_DBFS and rms < PARITY_RMS_DBFS, 'all thirteen parts are the trial\'s within %.1f dBFS at the worst sample and %.1f dBFS rms (pass: under %.0f and %.0f)' % (peak, rms, PARITY_PEAK_DBFS, PARITY_RMS_DBFS))
    check(media.null_of(job)['nullDb'] < media.PASS_DBFS, 'they add up to the Original within %.1f dBFS (the trial: -143.7)' % media.null_of(job)['nullDb'])

media.done()
