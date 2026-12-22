# Every way liveroom-media refuses a job (docs/stem-split-plan.md appendix A 4.1): the last line it prints is
# {"error": <code>, ...}, its exit status is 1, and what it leaves behind is what the plan says. The codes: unreadable,
# protected, tooLong, noSpace, modelMissing, modelDamaged, outOfMemory, internal ("cancelled" is in split_cancel.py).
# The helper is run as a command-line program on made-up files; the "model files" here are made-up bytes that are
# never loaded (each refusal comes before a load). outOfMemory from the real models' own ceiling is in split_models.py.
#     python3 Tests/split_fail.py
import hashlib, json, os
import media
from media import check

media.need_helper()
W = media.WORK
song = media.make(W + '/song.wav', 'test', 44100, 2, 88200, 'pcm16')
fir = media.fir_pack(W + '/pack_fir', chunks=media.SMALL)

def mlx_pack(folder, change=None):
    """A pack that names two made-up weight files (never loaded). change: 'byte' alters one byte of the first after
    pack.json was written (same size, another SHA-256), 'size' makes it one byte longer, 'missing' removes it."""
    os.makedirs(folder, exist_ok=True)
    files = []
    for name in ('one.safetensors', 'two.safetensors'):
        data = bytes((i * 7 + len(name)) % 251 for i in range(4096))
        open(folder + '/' + name, 'wb').write(data)
        files.append({'file': name, 'size': len(data), 'sha256': hashlib.sha256(data).hexdigest(), 'name': 'made up', 'source': 'this test', 'licence': 'none'})
    pack = {'pack': 1, 'id': 'made-up', 'name': 'Made up', 'version': '1', 'engine': 'mlx', 'rate': 44100, 'overlap': 0.25, 'karaokeInput': 'song',
            'files': files, 'stages': [{'stage': 'vocals', 'file': 'one.safetensors', 'chunk': 352800}, {'stage': 'parts', 'file': 'two.safetensors', 'chunk': 176400}]}
    json.dump(pack, open(folder + '/pack.json', 'w'))
    first = folder + '/one.safetensors'
    if change == 'byte':
        data = bytearray(open(first, 'rb').read()); data[1000] ^= 1; open(first, 'wb').write(bytes(data))
    if change == 'size': open(first, 'ab').write(b'\0')
    if change == 'missing': os.remove(first)
    return folder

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
refused('fail no original', 'unreadable', 'a split of an Original that is not there', [], what='split', pack=fir)

# protected
box = b'\0\0\0\x18ftypM4A \0\0\0\0M4A mp42' + b'\0' * 64 + b'\0\0\0\x30stsd\0\0\0\0\0\0\0\x01\0\0\0\x20drms' + b'\0' * 28
open(W + '/bought.m4a', 'wb').write(box)
refused('fail protected', 'protected', 'an .m4a whose sound is marked "drms" (made-up bytes, no bought file)', [], what='import', source=W + '/bought.m4a')
open(W + '/bought.m4p', 'wb').write(b'\0' * 2000)
refused('fail m4p', 'protected', 'a file called .m4p', [], what='import', source=W + '/bought.m4p')

# tooLong
line, _ = refused('fail long import', 'tooLong', 'a 2 s file against an import limit of 1.2 s', [], what='import', source=song, limits={'importMinutes': 0.02})
check(line.get('what') == 'import' and abs(line.get('seconds', 0) - 2.0) < 0.01 and abs(line.get('limitSeconds', 0) - 1.2) < 0.01, 'tooLong says what, how long and the limit (%s)' % line)
line, _ = refused('fail long split', 'tooLong', 'a 2 s file against a split limit of 1.2 s', [], source=song, pack=fir, limits={'splitMinutes': 0.02})
check(line.get('what') == 'split', 'tooLong for the split says "split", and nothing was imported')

# noSpace
line, _ = refused('fail space', 'noSpace', 'more room to be left alone than the disk has', [], source=song, pack=fir, headroomMB=1.0e9)
check(line.get('needBytes', 0) > line.get('freeBytes', 1) > 0, 'noSpace says what is needed and what is free (%s needed, %s free)' % (line.get('needBytes'), line.get('freeBytes')))

# modelMissing
refused('fail no pack', 'modelMissing', 'a pack folder that is not there', [], source=song, pack=W + '/no_such_pack')
os.makedirs(W + '/pack_bare', exist_ok=True)
refused('fail bare pack', 'modelMissing', 'a pack folder without pack.json', [], source=song, pack=W + '/pack_bare')
refused('fail no weights', 'modelMissing', 'a pack whose weights file is not there', [], source=song, pack=mlx_pack(W + '/pack_missing', 'missing'), needFreeMB=0)

# modelDamaged
os.makedirs(W + '/pack_garbled', exist_ok=True); open(W + '/pack_garbled/pack.json', 'w').write('{"pack": 1, "stages": [')
refused('fail garbled', 'modelDamaged', 'a pack.json cut off', [], source=song, pack=W + '/pack_garbled')
refused('fail size', 'modelDamaged', 'a weights file one byte longer than pack.json says', [], source=song, pack=mlx_pack(W + '/pack_size', 'size'), needFreeMB=0)
line, job = refused('fail byte', 'modelDamaged', 'a weights file with one byte changed (same size)', ['.jobs/1/journal.jsonl', '.jobs/1/mix44.f32', 'fail byte.wav'],
                    source=song, pack=mlx_pack(W + '/pack_byte', 'byte'), needFreeMB=0)
check('SHA-256' in line.get('detail', ''), 'the changed byte is found by the SHA-256, before the file is loaded; the Original, the 44.1 kHz copy and the journal stay')
# (the pack put right: the job is carried on from where it stopped, the import is not done again)
job.job['pack'] = fir; job.write()
lines, status = job.run()
began = media.last([l for l in lines if l.get('event') == 'started']).get('from')
check(media.result_ok(lines, status) and began == 'prepare', 'with a pack that is whole the same job carries on after the import (from "%s")' % began)

# outOfMemory (asked before any model is loaded: the system must have this much to give)
line, _ = refused('fail memory', 'outOfMemory', 'a need of more free memory than any Mac has', [], source=song, pack=mlx_pack(W + '/pack_memory'), needFreeMB=1.0e9)
check(line.get('needMB', 0) > line.get('availableMB', 1.0e12) > 0, 'outOfMemory says what is needed and what the system can give (%.0f MB now)' % line.get('availableMB', 0))

# internal
job = media.Job('fail job', what='import', source=song)
open(job.folder + '/job.json', 'w').write('{"job": 1, "what": ')
lines, status = job.run()
check(media.error_of(lines, status) == 'internal', 'a job.json cut off -> "internal" (%s)' % media.error_of(lines, status))
refused('fail what', 'internal', 'a job that asks for something unknown', [], what='mix', source=song)
job = media.Job('x', what='import', source=song, folder=W + '/fail_slash'); job.job['name'] = '../outside'; job.write()
lines, status = job.run()
check(media.error_of(lines, status) == 'internal' and not os.path.exists(W + '/fail_slash/outside.wav'), 'a name with a slash in it -> "internal", nothing written outside the media folder')
media.done()
