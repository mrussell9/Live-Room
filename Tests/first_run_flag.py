# The setup guide's launch rule, its flag, and opening it on a band that is there (docs/first-run-plan.md sections 1 and 6).
#   1. An empty band with no flag: the guide opens; "started" is written (pictures at 1440 x 900 and 1240 x 660).
#   2. Skip setup, confirmed: "skipped"; the next launch shows nothing.
#   3. A band with players and no flag: nothing shows, "notNeeded" is written.
#   4. A session.xml that cannot be read, no flag: nothing shows, nothing is written.
#   5. Help > Set up the band... on the made-up band: every step listed, the done ones ticked; opening, stepping
#      through, pressing Show me and closing leaves session.xml byte for byte as it was, and the flag as it was.
#   Revision B (Design/11-first-run.md): the caption shows by itself on each step, at its control; the Skip question asks
#   in the rail, and the caption hides while it does.
#   python3 Tests/first_run_flag.py
import time
from first_run import *

print('== 1, 2: an empty band, no flag; Skip')
lr.own_band(first_run=True)
start()
g = guide()
check('an empty band with no flag opens the guide', g['open'])
check('the flag reads "started" while it is open', flag() == 'started', flag())
s = shown(g)
check('it opens on the first step not done (Interface, or Band where this Mac has an interface)', s is not None and s['state'] in ('toDo', 'blocked') and s['kind'] in ('interface', 'band'), s and (s['kind'], s['state'], s['title']))
check('before anyone is added: one Players entry', [x['kind'] for x in g['steps']] == ['interface', 'band', 'player', 'record', 'playBack', 'phones'] and g['steps'][2]['rail'] == 'Players', [x['rail'] for x in g['steps']])
both('flag-first-launch')
run('do guide skip', 'wait 300')
g = guide()
check('Skip asks first, in the rail: Keep going / Skip', g['confirmingSkip'] and g['railButtons'] == ['Keep going', 'Skip'], g['railButtons'])
check('... and the caption and its ring hide meanwhile', not g['caption']['shown'] and g['ring'] == 'none', (g['caption'].get('shown'), g['ring']))
check('... and writes nothing yet', flag() == 'started', flag())
shot('flag-skip-confirm')
run('do guide keep', 'wait 300')
check('Keep going: still open', guide()['open'] and not guide()['confirmingSkip'])
check('... and the caption is back', guide()['caption']['shown'], guide()['caption'])
run('do guide skip', 'wait 200', 'do guide confirm', 'wait 300')
check('Skip writes "skipped" and closes', flag() == 'skipped' and not guide()['open'], flag())
lr.stop(); start()
check('the next launch shows nothing', not guide()['open'])
check('... and the flag still reads "skipped"', flag() == 'skipped', flag())
run('do stagetab command Set up the band...', 'wait 500')
check('Help > Set up the band... opens it whatever the flag says', guide()['open'])
check('... without changing the flag', flag() == 'skipped', flag())
lr.stop()

print('== 3: a band with players, no flag')
lr.fixture_band(lr.MADE_UP_BAND, first_run=True)
start()
check('no guide', not guide()['open'])
check('"notNeeded" is written', flag() == 'notNeeded', flag())
lr.stop()

print('== 4: a band file that cannot be read, no flag')
lr.own_band(session='<LiveRoom <<< not a band file', first_run=True)
start()
import glob
check('the copy found the band file unreadable', len(glob.glob(lr.DATA + '/session.xml.unreadable-*')) == 1, glob.glob(lr.DATA + '/session.xml*'))
check('no guide', not guide()['open'])
check('nothing is written: no flag', flag() is None, flag())
lr.stop()
check('... nor after quitting', flag() is None, flag())

print('== 5: Help > Set up the band... on the made-up band')
def band_bytes(): return open(lr.DATA + '/session.xml', 'rb').read()
lr.fixture_band(lr.MADE_UP_BAND)
# (the copy writes the band only when something changes, then in its own form: a mute put on and taken off before quitting)
start()
lr.cmd(a='mute', id=1, on=True, wait=0.3); lr.cmd(a='mute', id=1, on=False, wait=0.3)
for _ in range(60):
    if b'made-up band for the checks' not in band_bytes(): break
    time.sleep(0.5)
time.sleep(3.0); lr.stop()
before = band_bytes()
check('(the baseline is the copy\'s own writing of the band)', before.count(b'<Member') == 5 and b'made-up band for the checks' not in before)
start(); time.sleep(1.0)
check('before the guide: not open', not guide()['open'])
run('do stagetab command Set up the band...', 'wait 800')
g = guide()
kinds = [x['kind'] for x in g['steps']]
check('every step is listed: Interface, Band, one per player, Record, Play back, Phone app', kinds == ['interface', 'band', 'player', 'player', 'player', 'record', 'playBack', 'phones'], [x['rail'] for x in g['steps']])
check('the Band step is ticked (the band is there)', step(g, 'band')['state'] == 'done', step(g, 'band')['state'])
states = [(x['rail'], x['state']) for x in g['steps']]
first = next(i for i, x in enumerate(g['steps']) if x['state'] in ('toDo', 'blocked'))
check('it starts at the first step not done', g['index'] == first, (g['index'], states))
both('flag-made-up-band')
# a player heard: ticked. (Their other parts: a made-up sound on each instrument, and headphones where the device has pairs.)
p = step(g, 'player')
print('   first player:', p['rail'], p['part'], p['title'])
for i in range(len(g['steps']) + 1):
    run('do guide show %d' % i, 'wait 500')
    d = guide(); s = shown(d)
    check('step %d shown: %s' % (i, s['title'] if s else d['finishedTitle']), d['index'] == i and (s is not None or d['finished']), d['index'])
    c = d['caption']
    check('... its caption shows by itself (%s, %s, %s)' % (c.get('home'), c.get('side'), c.get('title')), c.get('shown') and c.get('home') in ('window', 'desktop', 'rail'), c)
    if s is not None and c.get('showMe'):
        run('do guide press showMe', 'wait 700')
        d = guide()
        print('      Show me: ring %s at %r, caption %s' % (d['ring'], d.get('ringArea'), d['caption'].get('title')))
shot('flag-made-up-band-finished')
run('do guide show 0', 'wait 200', 'do guide next', 'wait 200', 'do guide next', 'wait 200', 'do guide back', 'wait 300')
run('do guide close', 'wait 500')
check('closed', not guide()['open'])
check('the flag is as it was', flag() == 'notNeeded', flag())
run('do stagetab command Set up the band...', 'wait 500', 'do guide close', 'wait 1500')
lr.stop()
after = band_bytes()
check('session.xml is byte for byte as it was', after == before, '%d -> %d bytes' % (len(before), len(after)))
if after != before:
    import difflib
    print('\n'.join(list(difflib.unified_diff(before.decode().split('\n'), after.decode().split('\n'), lineterm='', n=1))[:40]))
done()
