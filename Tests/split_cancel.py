# Stopping the stem split and carrying it on (docs/stem-split-plan.md appendix A 4.1 and 5), with the test engine
# slowed down by a short sleep a chunk. liveroom-media is run as a command-line program on made-up sound; it is told
# things on its stdin as the app would tell it, and killed by its own process id.
#   - Cancel during a split: the last line is {"error": "cancelled"}; the Original stays, whole; no job folder, no
#     part, no half-written file. Cancel during the import: nothing is left at all.
#   - Pause and resume: the helper says "paused", prints no progress while paused, says "resumed", and finishes with
#     the same files as a run that was never paused.
#   - Killed by its process id in each stage, then run again ("Carry on"): it starts at the first unfinished stage and
#     ends with the same files, byte for byte, as an uninterrupted run. The same when its stdin ends (the app has
#     gone: exit status 3). With --fresh ("Start again") it starts from the import.
#   - Carried on with another pack: nothing an earlier pack made is used.
#   - A split asked for later, of an Original imported earlier, adds up to it and sits at the same place.
#     python3 Tests/split_cancel.py
import os, signal, time
import media
from media import check

media.need_helper()
pack = media.fir_pack(media.WORK + '/pack', chunks=media.SMALL, sleep_ms=12)
source = media.make(media.WORK + '/song.wav', 'test', 44100, 2, 220511, 'pcm16', seed=7)
# (the runs that are stopped ask for ordinary priority: at the helper's usual low priority macOS stretches a 12 ms sleep
# to about 55 ms, and the check would take four minutes. The uninterrupted run keeps the usual priority.)
def job_named(name, **more): return media.Job(name, source=source, rate=48000, pack=pack, **dict({'priority': 'normal'}, **more))
def files_of(job): return {os.path.basename(p).replace(job.name, '*'): media.sha(p) for p in [job.original()] + job.parts()}
def manifest_text(job): return open('%s/%s.split.json' % (job.media, job.name)).read().replace(job.name, '*')
def at(stage, done, act):
    """Does `act` once, at the first progress line of `stage` at or past `done`."""
    fired = []
    def on_line(line, proc, say):
        if not fired and line.get('stage') == stage and line.get('done', 0) >= done:
            fired.append(1); act(proc, say)
    on_line.fired = fired
    return on_line

ref_job = job_named('whole', priority='utility')
lines, status = ref_job.run()
check(media.result_ok(lines, status), 'an uninterrupted run finishes')
want, want_manifest = files_of(ref_job), manifest_text(ref_job)
stages = media.last([l for l in lines if l.get('event') == 'started'])['stages']
check(stages == ['import', 'prepare', 'vocals', 'lead', 'parts', 'kit', 'finish'], 'its stages: %s' % ' '.join(stages))

# Cancel
job = job_named('cancel')
on = at('lead', 0.3, lambda proc, say: say('cancel'))
lines, status = job.run(on_line=on)
check(on.fired and media.error_of(lines, status) == 'cancelled', 'cancel during the lead stage: the last line is the error "cancelled" (%s)' % media.error_of(lines, status))
left = job.left_in_media()
check(left == ['cancel.wav'] and media.sha(job.original()) == want['*.wav'], 'cancel: the Original stays, whole, and nothing else (%s)' % left)
check(not os.path.exists(job.folder), 'cancel: the job folder is gone')

long_source = media.make(media.WORK + '/long.wav', 'silence', 44100, 1, 44100 * 60 * 12, 'pcm16')
job = media.Job('cancel import', what='import', source=long_source, rate=48000)
on = at('import', 0.01, lambda proc, say: say('cancel'))
lines, status = job.run(on_line=on)
check(on.fired and media.error_of(lines, status) == 'cancelled', 'cancel during the import: the error "cancelled" (%s)' % media.error_of(lines, status))
check(job.left_in_media() == [], 'cancel during the import: nothing is left (%s)' % job.left_in_media())

# Pause and resume
job = job_named('pause')
marks = {}
def on_line(line, proc, say):
    if line.get('stage') == 'parts' and line.get('done', 0) >= 0.2 and 'asked' not in marks: marks['asked'] = True; say('pause')
    if line.get('event') == 'paused': marks['paused'] = time.time(); time.sleep(0.8); say('resume')
    if line.get('event') == 'resumed': marks['resumed'] = time.time()
lines, status = job.run(on_line=on_line)
names = [l.get('event') or ('progress' if 'stage' in l else '?') for l in lines]
between = names[names.index('paused') + 1:names.index('resumed')] if 'paused' in names and 'resumed' in names else ['?']
check('paused' in marks and 'resumed' in marks and marks['resumed'] - marks['paused'] >= 0.75 and between == [],
      'pause: "paused", nothing for %.2f s, then "resumed"' % (marks.get('resumed', 0) - marks.get('paused', 0)))
check(media.result_ok(lines, status) and files_of(job) == want and manifest_text(job) == want_manifest, 'pause: it finishes with the same files and manifest as the uninterrupted run')

# Killed by its process id in each stage, then carried on
for stage, done in (('vocals', 0.4), ('lead', 0.4), ('parts', 0.4), ('kit', 0.4), ('finish', 0.0)):
    job = job_named('kill ' + stage)
    on = at(stage, done, lambda proc, say: os.kill(proc.pid, signal.SIGKILL))
    lines, status = job.run(on_line=on)
    check(on.fired and status == -signal.SIGKILL and os.path.exists(job.folder + '/journal.jsonl'), 'killed in "%s": the job folder and its journal stay' % stage)
    lines, status = job.run()
    began = media.last([l for l in lines if l.get('event') == 'started']).get('from')
    check(began == stage, 'killed in "%s": Carry on starts at "%s"' % (stage, began))
    same = media.result_ok(lines, status) and files_of(job) == want and manifest_text(job) == want_manifest
    check(same, 'killed in "%s": carried on, the Original, the thirteen parts and the manifest are the uninterrupted run\'s, byte for byte' % stage)
    check(len(job.left_in_media()) == 15, 'killed in "%s": nothing else is left (%d files)' % (stage, len(job.left_in_media())))

# The app has gone: stdin ends
job = job_named('gone')
lines, status = job.run(close_stdin_at=lambda line: line.get('stage') == 'parts' and line.get('done', 0) >= 0.3)
check(status == 3 and 'error' not in media.last(lines) and 'result' not in media.last(lines), 'stdin ended in "parts": the helper ends with status 3 and no last line (status %s)' % status)
lines, status = job.run()
began = media.last([l for l in lines if l.get('event') == 'started']).get('from')
check(began == 'parts' and media.result_ok(lines, status) and files_of(job) == want, 'stdin ended: Carry on starts at "parts" and gives the same files (from "%s")' % began)

# Start again
job = job_named('again')
job.run(on_line=at('kit', 0.4, lambda proc, say: os.kill(proc.pid, signal.SIGKILL)))
lines, status = job.run(fresh=True)
began = media.last([l for l in lines if l.get('event') == 'started']).get('from')
check(began == 'import' and media.result_ok(lines, status) and files_of(job) == want, 'killed in "kit", then --fresh: it starts from "import" and gives the same files (from "%s")' % began)

# Carried on with another pack
job = job_named('other pack')
job.run(on_line=at('parts', 0.4, lambda proc, say: os.kill(proc.pid, signal.SIGKILL)))
other = media.fir_pack(media.WORK + '/pack_other', karaoke='song', chunks=media.SMALL)
job.job['pack'] = other; job.write()
lines, status = job.run()
began = media.last([l for l in lines if l.get('event') == 'started']).get('from')
check(began == 'prepare' and media.result_ok(lines, status) and job.manifest()['pack']['karaokeInput'] == 'song', 'killed in "parts", then another pack: the split starts over, the Original is kept (from "%s")' % began)
clean = media.Job('other pack clean', source=source, rate=48000, pack=other)
clean.run()
check(files_of(job) == files_of(clean) and files_of(job) != want, 'another pack: every part is the one a clean run with that pack gives, and the lead and backing vocals are not the first pack\'s')

# A split asked for later
job = media.Job('later', what='import', source=source, rate=48000)
lines, status = job.run()
check(media.result_ok(lines, status) and job.left_in_media() == ['later.wav'] and media.sha(job.original()) == want['*.wav'], 'import alone: the Original and nothing else, the same file')
job.job.update(what='split', pack=pack); del job.job['source']
os.makedirs(job.folder, exist_ok=True); job.write()
lines, status = job.run()
# (asked for with the import, the models hear the file's own 44.1 kHz; asked for later they hear the 48 kHz Original
# brought back to 44.1 kHz, so the parts are not the same bytes: they must add up all the same, and sit at the same place)
null = media.null_of(job) if media.result_ok(lines, status) else {'sameShape': False, 'nullDb': 0}
check(null['sameShape'] and null['nullDb'] < media.PASS_DBFS and len(job.left_in_media()) == 15 and media.sha(job.original()) == want['*.wav'],
      'a split asked for later: the Original untouched, thirteen parts that add up to it within %.1f dBFS, no job folder' % null['nullDb'])
moved = media.ref('lag', job.part('bass'), ref_job.part('bass'), 64)
check(moved['lag'] == 0 and moved['correlation'] > 0.999, 'a split asked for later: its Bass is the earlier run\'s Bass, at lag %d (correlation %.6f)' % (moved['lag'], moved['correlation']))
media.done()
