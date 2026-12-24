# Stopping an import (Import audio...: liveroom-media's only job, Source/Media/Main.cpp). The helper is run as a
# command-line program on made-up sound; it is told things on its stdin as the app would tell it, and killed by its
# own process id. A long made-up song (12 minutes) gives it time to be stopped.
#   - Cancel during the import: the last line is {"error": "cancelled"}; nothing is left at all (no Original, no
#     half-written file, no job folder).
#   - Pause and resume: the helper says "paused", prints no progress while paused, says "resumed", and finishes with
#     the same Original, byte for byte, as a run that was never paused.
#   - Killed by its process id: the job folder stays (the app cleans it up); run again (--fresh, as the app always
#     asks) it gives the same Original and leaves nothing else.
#   - The app has gone (its stdin ends): the helper ends with status 3 and no last line.
#     python3 Tests/import_cancel.py
import os, signal, time
import media
from media import check

media.need_helper()
source = media.make(media.WORK + '/long.wav', 'test', 44100, 2, 44100 * 60 * 12, 'pcm16', seed=7)
def job_named(name, **more): return media.Job(name, source=source, rate=48000, **dict({'priority': 'normal'}, **more))
def at(done, act):
    """Does `act` once, at the first progress line of the import at or past `done`."""
    fired = []
    def on_line(line, proc, say):
        if not fired and line.get('stage') == 'import' and line.get('done', 0) >= done:
            fired.append(1); act(proc, say)
    on_line.fired = fired
    return on_line

ref_job = job_named('whole', priority='utility')
lines, status = ref_job.run()
progress = [l for l in lines if l.get('stage') == 'import']
check(media.result_ok(lines, status), 'an uninterrupted run finishes (%d progress lines)' % len(progress))
want = media.sha(ref_job.original())
stages = media.last([l for l in lines if l.get('event') == 'started']).get('stages')
check(stages == ['import'], 'its one stage: %s' % stages)
check(ref_job.left_in_media() == ['whole.wav'], 'it leaves the Original and nothing else (%s)' % ref_job.left_in_media())

# Cancel
job = job_named('cancel')
on = at(0.2, lambda proc, say: say('cancel'))
lines, status = job.run(on_line=on)
check(on.fired and media.error_of(lines, status) == 'cancelled', 'cancel during the import: the error "cancelled" (%s)' % media.error_of(lines, status))
check(job.left_in_media() == [] and not os.path.exists(job.folder), 'cancel: nothing is left, no job folder (%s)' % job.left_in_media())

# Pause and resume
job = job_named('pause')
marks = {}
def on_line(line, proc, say):
    if line.get('stage') == 'import' and line.get('done', 0) >= 0.2 and 'asked' not in marks: marks['asked'] = True; say('pause')
    if line.get('event') == 'paused': marks['paused'] = time.time(); time.sleep(0.8); say('resume')
    if line.get('event') == 'resumed': marks['resumed'] = time.time()
lines, status = job.run(on_line=on_line)
names = [l.get('event') or ('progress' if 'stage' in l else '?') for l in lines]
between = names[names.index('paused') + 1:names.index('resumed')] if 'paused' in names and 'resumed' in names else ['?']
check('paused' in marks and 'resumed' in marks and marks['resumed'] - marks['paused'] >= 0.75 and between == [],
      'pause: "paused", nothing for %.2f s, then "resumed"' % (marks.get('resumed', 0) - marks.get('paused', 0)))
check(media.result_ok(lines, status) and media.sha(job.original()) == want and job.left_in_media() == ['pause.wav'],
      'pause: it finishes with the same Original as the uninterrupted run, and nothing else')

# Killed by its process id, then run again
job = job_named('kill')
on = at(0.4, lambda proc, say: os.kill(proc.pid, signal.SIGKILL))
lines, status = job.run(on_line=on)
check(on.fired and status == -signal.SIGKILL and os.path.exists(job.folder), 'killed: the job folder stays (the app cleans it up)')
lines, status = job.run(fresh=True)
check(media.result_ok(lines, status) and media.sha(job.original()) == want and job.left_in_media() == ['kill.wav'],
      'killed, then run again: the same Original as the uninterrupted run, and nothing else (%s)' % job.left_in_media())

# The app has gone: stdin ends
job = job_named('gone')
lines, status = job.run(close_stdin_at=lambda line: line.get('stage') == 'import' and line.get('done', 0) >= 0.3)
check(status == 3 and 'error' not in media.last(lines) and 'result' not in media.last(lines), 'stdin ended: the helper ends with status 3 and no last line (status %s)' % status)
media.done()
