# Every way liveroom-media refuses an import (Source/Media/Main.cpp): the last line it prints is {"error": <code>, ...},
# its exit status is 1, and it leaves nothing behind but its job folder (the app deletes that). The codes: unreadable,
# protected, tooLong, noSpace, internal ("cancelled" is in import_cancel.py). A job that asks for a split (the app
# separated songs until 2026-12-23) is refused as "internal". The helper is run as a command-line program on made-up files.
#     python3 Tests/import_fail.py
import hashlib, json, os
import media
from media import check

media.need_helper()
W = media.WORK
song = media.make(W + '/song.wav', 'test', 44100, 2, 88200, 'pcm16')

def refused(name, code, words, leaves, **job_args):
    job = media.Job(name, **job_args)
    lines, status = job.run()
    got = media.error_of(lines, status)
    check(got == code, '%s: %s -> "%s" (%s)' % (name, words, code, got if got == code else media.last(lines)))
    left = [n for n in job.left_in_media() if not n.endswith('job.json')]
    check(sorted(left) == sorted(leaves) and not any(n.endswith('.tmp') for n in left), '%s: left behind: %s' % (name, left or 'nothing'))
    return media.last(lines), job

# unreadable
open(W + '/words.wav', 'w').write('This is not a sound file. ' * 400)
refused('fail words', 'unreadable', 'a text file called .wav', [], what='import', source=W + '/words.wav')
refused('fail absent', 'unreadable', 'a file that is not there', [], what='import', source=W + '/nothing.wav')
media.make(W + '/empty.wav', 'silence', 44100, 2, 0, 'pcm16')
refused('fail empty', 'unreadable', 'a sound file of no samples', [], what='import', source=W + '/empty.wav')
cut = open(song, 'rb').read()[:30]; open(W + '/cut.wav', 'wb').write(cut)
refused('fail cut', 'unreadable', 'a WAV file cut off inside its heading', [], what='import', source=W + '/cut.wav')

# protected
box = b'\0\0\0\x18ftypM4A \0\0\0\0M4A mp42' + b'\0' * 64 + b'\0\0\0\x30stsd\0\0\0\0\0\0\0\x01\0\0\0\x20drms' + b'\0' * 28
open(W + '/bought.m4a', 'wb').write(box)
refused('fail protected', 'protected', 'an .m4a whose sound is marked "drms" (made-up bytes, no bought file)', [], what='import', source=W + '/bought.m4a')
open(W + '/bought.m4p', 'wb').write(b'\0' * 2000)
refused('fail m4p', 'protected', 'a file called .m4p', [], what='import', source=W + '/bought.m4p')

# tooLong
line, _ = refused('fail long import', 'tooLong', 'a 2 s file against an import limit of 1.2 s', [], what='import', source=song, limits={'importMinutes': 0.02})
check(line.get('what') == 'import' and abs(line.get('seconds', 0) - 2.0) < 0.01 and abs(line.get('limitSeconds', 0) - 1.2) < 0.01, 'tooLong says what, how long and the limit (%s)' % line)

# noSpace
line, _ = refused('fail space', 'noSpace', 'more room to be left alone than the disk has', [], source=song, headroomMB=1.0e9)
check(line.get('needBytes', 0) > line.get('freeBytes', 1) > 0, 'noSpace says what is needed and what is free (%s needed, %s free)' % (line.get('needBytes'), line.get('freeBytes')))

# internal
job = media.Job('fail job', what='import', source=song)
open(job.folder + '/job.json', 'w').write('{"job": 1, "what": ')
lines, status = job.run()
check(media.error_of(lines, status) == 'internal', 'a job.json cut off -> "internal" (%s)' % media.error_of(lines, status))
refused('fail what', 'internal', 'a job that asks for something unknown', [], what='mix', source=song)
refused('fail split', 'internal', 'a job that asks for a split', [], what='split', source=song)
refused('fail import+split', 'internal', 'a job that asks for an import and a split', [], what='import+split', source=song, pack=W + '/pack')
job = media.Job('x', what='import', source=song, folder=W + '/fail_slash'); job.job['name'] = '../outside'; job.write()
lines, status = job.run()
check(media.error_of(lines, status) == 'internal' and not os.path.exists(W + '/fail_slash/outside.wav'), 'a name with a slash in it -> "internal", nothing written outside the media folder')
media.done()
