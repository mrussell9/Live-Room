# A second audio device can be listened to beside the band's interface (an e-drum module sending its own sound
# over USB). Two parts: the queue that keeps two clocks in step, tried with made-up tones (no device needed);
# and, when the device named below is connected, opening the real thing in a test copy.
# Run: python3 Tests/second_input.py [device name, default "EFNOTE Drums"]
import lr, sys, time, re
from lr import *
DEVICE = sys.argv[1] if len(sys.argv) > 1 else 'EFNOTE Drums'
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def second(): return get('/state')['secondInput']
def drummer(): return next(m for m in get('/state')['members'] if any(r['id'] == lr.DRUMS for r in m['rig']))

made_up_band()
try:
    start()
    print('the queue between two clocks: a 440 Hz tone for two minutes of made-up time')
    f = lr.WORK + '/second.txt'; cmd(a='secondInput', file=f, wait=1.0)
    for _ in range(40):
        try:
            if open(f).read().count('rate') == 3: break
        except Exception: pass
        time.sleep(0.5)
    for line in open(f).read().strip().split('\n'):
        v = dict(zip(line.split()[0::2], [float(x) for x in line.split()[1::2]]))
        name = 'device at %g Hz' % v['rate']
        check(name + ': the queue never ran dry or over', v['resyncs'] == 0, v['resyncs'])
        check(name + ': no sample jumps (a click would)', v['step'] < 0.035 * (48000 / min(48000, v['rate'])) , v['step'])
        check(name + ': the tone keeps its level', 0.49 < v['loudest'] < 0.51 and v['quietest'] > 0.48, (v['loudest'], v['quietest']))
        check(name + ': the queue stays short', v['queue'] < 8.0, '%.2f ms' % v['queue'])

    print('nothing chosen: nothing open')
    s = second(); check('no second device', s['wanted'] == '' and not s['open'], s)

    cmd(a='secondInput', device=DEVICE, wait=3.0)
    s = second()
    if not s['open']:
        print('(%s is not connected or would not open: %r - the rest is skipped)' % (DEVICE, s['error']))
    else:
        print('%s, opened beside the interface' % DEVICE)
        check('it has channels', s['channels'] >= 2, s['channels'])
        a = second()['frames']; time.sleep(2.0); b = second()['frames']
        check('its sound is arriving (about %d samples a second)' % s['rate'], abs((b - a) / 2.0 - s['rate']) < s['rate'] * 0.2, (b - a) / 2.0)
        time.sleep(4.0); r0 = second()['resyncs']; time.sleep(20.0); s = second()
        check('twenty seconds without the queue running dry or over', s['resyncs'] == r0, (r0, s['resyncs']))
        check('the queue is short', 0 < s['queueMs'] < 8.0, '%.2f ms' % s['queueMs'])
        print('   loudest on each channel just now (dB): ' + ' '.join('%.0f' % (20 * math.log10(p + 1e-10)) for p in s['peaks']))

        owner = drummer()['id']
        cmd(a='attach', owner=owner, type='source', wait=0.5)
        src = [r for r in drummer()['rig'] if r.get('source')][-1]
        cmd(a='inputPair', id=src['id'], left=1000, right=1001, wait=0.5)
        src = [r for r in drummer()['rig'] if r['id'] == src['id']][0]
        check('an audio source takes its channels 1 + 2 in stereo', src['input'] == 1000 and src['inputRight'] == 1001, (src['input'], src['inputRight']))

        kit = [r for r in drummer()['rig'] if r['type'] == 'Drums'][0]
        cmd(a='inputPair', id=kit['id'], left=1000, right=1001, wait=0.5)
        kit = [r for r in drummer()['rig'] if r['id'] == kit['id']][0]
        check('drums take the pair too', kit['input'] == 1000 and kit['inputRight'] == 1001, (kit['input'], kit['inputRight']))

        print('stopped and started again')
        check('saved', saved()); stop(); time.sleep(0.5)
        t = session_text()
        check('the device and the pair are in the saved band', 'secondInput="%s"' % DEVICE in t and 'inputRight="1001"' in t)
        start()
        for _ in range(30):
            if second()['open']: break
            time.sleep(0.5)
        check('opened again by itself', second()['open'], second())
        src = [r for r in drummer()['rig'] if r.get('source')][-1]
        check('the audio source still has its pair', src['input'] == 1000 and src['inputRight'] == 1001)
        kit = [r for r in drummer()['rig'] if r['type'] == 'Drums'][0]
        check('the drums still have theirs', kit['input'] == 1000 and kit['inputRight'] == 1001, (kit['input'], kit['inputRight']))
        cmd(a='secondInput', device='', wait=1.0)
        check('set to none: closed', not second()['open'] and second()['wanted'] == '')
finally:
    stop()
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
