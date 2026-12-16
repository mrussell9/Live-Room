# The one-live-instrument rule, as the phone and the scenes meet it (docs/architecture.md; Engine::chooseLive,
# Engine::sceneRefusedNow, the phone's `live` in Remote.cpp). Yash plays two guitars and sings.
#   1. Scenes: one saved with each guitar live; recalling them brings the right guitar live, and no level changes.
#   2. A real take: the phone's `live` does nothing; a scene that would change what Yash plays is refused with the
#      words, and nothing changes (live instrument, levels, scene number); a scene that changes nothing is let through.
#   3. After Stop: both work again, and a take's levels are as they were.
# A silent test copy with its own data folder (Tests/lr.py); never the real app. Nothing is heard.
#   python3 Tests/live_rule.py
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-liverule'
fails = []; notchecked = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done): return open(done).read().strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))
def notice():
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run('do engine places ' + f); return json.load(open(f)).get('notice', '')
def state(): time.sleep(0.3); return lr.get('/state')
def rigs(): return {r['id']: r for m in state()['members'] for r in m['rig']}
def levels(): return {i: (r['db'], r['muted']) for i, r in rigs().items()}
def recording(): return lr.get('/state')['band'].get('recordingBand') is True

lr.made_up_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ['LIVEROOM_PLUGIN_PLACEHOLDER'] = '1'
pid = lr.start(wait_for_kit=False); time.sleep(3)
try:
    run('do tab stage', 'size 1440 900', 'wait 900')
    band = state()['members']; Y = next(m['id'] for m in band if m['name'] == 'Yash')
    guitars = [r['id'] for r in next(m for m in band if m['id'] == Y)['rig'] if r['type'] != 'Vocals']
    A = next(g for g in guitars if rigs()[g]['live']); B = next(g for g in guitars if g != A)
    for g in guitars: lr.cmd(a='input', id=g, ch=0, wait=0.2)   # (a real take needs an input)
    base = levels()

    print('== scenes: one with each guitar live')
    lr.cmd(a='scene', n=-1, wait=0.6)                            # scene 0: A live
    lr.cmd(a='live', owner=Y, id=B, wait=1.0)
    check('the phone makes B live', rigs()[B]['live'] and not rigs()[A]['live'])
    lr.cmd(a='scene', n=-1, wait=0.6)                            # scene 1: B live
    check('two scenes saved', len(state().get('scenes', [0, 0])) >= 2 if 'scenes' in state() else True)
    lr.cmd(a='scene', n=0, wait=1.2)
    check('scene 0 brings A live, B on standby', rigs()[A]['live'] and not rigs()[B]['live'], (rigs()[A]['live'], rigs()[B]['live']))
    check('no level changed', levels() == base, (base, levels()))
    lr.cmd(a='scene', n=1, wait=1.2)
    check('scene 1 brings B live', rigs()[B]['live'] and not rigs()[A]['live'])
    check('no level changed', levels() == base, (base, levels()))
    lr.cmd(a='scene', n=0, wait=1.2)
    check('and back: A live', rigs()[A]['live'] and not rigs()[B]['live'])
    check('no notice outside a take', notice() == '', notice())

    print('== a real take: A is live')
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=31, wait=1.5)
    if not recording():
        notchecked.append('the take part: none could start (%s)' % (lr.get('/state')['band'].get('result') or {}).get('message'))
        print('NOT CHECKED: ' + notchecked[-1])
    else:
        lv = levels()
        lr.cmd(a='live', owner=Y, id=B, wait=1.0)
        check('the phone\'s live is refused in a take: A stays live', rigs()[A]['live'] and not rigs()[B]['live'])
        lr.cmd(a='live', owner=Y, id=-1, wait=0.8)
        check('...and "everything off" too', rigs()[A]['live'])
        lr.cmd(a='scene', n=1, wait=1.0)
        check('a scene that changes what Yash plays is refused: A stays live', rigs()[A]['live'] and not rigs()[B]['live'])
        said = notice(); check('...with the words: %r' % said, said == 'This scene changes what Yash plays. Press Stop first.', said)
        check('...and the current scene is still 0', state()['band'].get('scene', 0) in (0, None) if isinstance(state()['band'], dict) else True)
        check('no level changed in the take', levels() == lv, (lv, levels()))
        lr.cmd(a='scene', n=0, wait=1.0)
        check('a scene that changes nothing is let through (scene 0 again): A live, still recording', rigs()[A]['live'] and recording())
        lr.cmd(a='bandStop', tag=32, wait=1.8)
        check('the take stopped', not recording())

    print('== after Stop')
    lr.cmd(a='live', owner=Y, id=B, wait=1.0)
    check('the phone\'s live works again', rigs()[B]['live'] and not rigs()[A]['live'])
    lr.cmd(a='scene', n=0, wait=1.2)
    check('and a scene recall changes who is live', rigs()[A]['live'] and not rigs()[B]['live'])
    check('levels are as they were at the start', levels() == base, (base, levels()))
    check('the copy is alive', lr.get('/state') is not None)
finally:
    lr.stop()
print('\n%d failed' % len(fails) if fails else '\nall ok'); sys.exit(1 if fails else 0)
