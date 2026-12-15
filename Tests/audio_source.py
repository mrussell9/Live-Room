# An audio source (a tablet, a phone, a player on a line input) is its own kind of thing beside a member's
# instruments: named "Audio source", always on like a microphone, and not their microphone (one can still be added).
# Run: python3 Tests/audio_source.py
import lr, sys, time
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def drummer(): return next(m for m in get('/state')['members'] if any(r['id'] == lr.DRUMS for r in m['rig']))
def sources(): return [r for r in drummer()['rig'] if r.get('source')]

made_up_band()   # (a made-up band: Mason on drums with no kit plugin, Yash, John; Tests/fixtures/made_up_band.xml)
try:
    start()
    d = drummer(); owner = d['id']
    check('none to begin with', sources() == [])
    cmd(a='attach', owner=owner, type='source', wait=0.5)
    s = sources()
    check('one is added', len(s) == 1, [r['label'] for r in drummer()['rig']])
    check('it is called Audio source', s and s[0]['label'] == 'Audio source', s and s[0]['label'])
    check('it is always on, with no plugin and no input yet', s and s[0]['live'] and s[0]['plugin'] == '' and s[0]['input'] == -1, s)
    check('the drums are still the live instrument', any(r['id'] == lr.DRUMS and r['live'] for r in drummer()['rig']))
    mics = lambda: [r for r in drummer()['rig'] if r['mic'] and not r.get('source')]
    if not mics():
        check('a microphone can still be added', drummer()['canAddMic'] is True)
        cmd(a='attach', owner=owner, type='vocals', wait=0.5)
    check('their microphone is one thing and the source another', len(mics()) == 1 and len(sources()) == 1, [(r['label'], r['mic'], r.get('source')) for r in drummer()['rig']])
    check('with a microphone already, another is not offered', drummer()['canAddMic'] is False)
    cmd(a='attach', owner=owner, type='source', wait=0.5)
    check('a second source is called Audio source 2', sorted(r['label'] for r in sources()) == ['Audio source', 'Audio source 2'], [r['label'] for r in sources()])

    print('stopped and started again')
    check('saved', saved()); stop(); time.sleep(0.5)
    check('kept in the saved band', session_text().count('source="1"') == 2, session_text().count('source="1"'))
    start()
    check('still two sources and one microphone', len(sources()) == 2 and len([r for r in drummer()['rig'] if r['mic'] and not r.get('source')]) == 1)
finally:
    stop()
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
