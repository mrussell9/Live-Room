# The player's own kit across sound libraries. Libraries name their places differently (the kick is "KickR" in one and
# "Kick" in another, a floor tom "Tom4" or "Floortom1", the ride "Cymbal4" or "Ride1"), so a pad whose own place a kit
# does not have stands in at the place that does the same job: no pad goes missing from the phone's kit page. Back on
# the first kit every pad is at its own place again. Nothing is played. Run: python3 Tests/kit_other_library.py
import lr, sys, time
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def mine(): return {k['name']: (k['box'], k['place']) for k in drummap()['myKit']}
def label(n): return next(p['label'] for p in drummap()['pieces'] if p['box'] == n)

fresh_band()
try:
    start(); quiet_band()
    presets = get('/params?id=%d' % lr.DRUMS)['presets']
    other = next((x['name'] for x in presets if 'Indiependent' in x.get('group', '')), None)
    if other is None: print('the Indiependent library is not installed: nothing to check'); sys.exit(0)
    load_kit('Dry Seventies')
    for want in ('Kick', 'Snare', 'Hi-hat', 'Rack tom 2', 'Floor tom 1', 'Cymbal 2', 'Ride'):
        p = next(p for p in drummap()['pieces'] if p['label'] == want)
        r = change(a='kitPad', add=dict(name=want, box=p['box'], notes=[])); check('a pad at ' + want, r['ok'], r)
    home = mine(); check('each stands at its own place', all(place == name for name, (box, place) in home.items()), home)

    load_kit(other); time.sleep(4); there = mine()
    check('in a library that names its places differently, no pad goes missing', all(box >= 0 for box, place in there.values()), there)
    want = {'Kick': 'Kick', 'Snare': 'Snare', 'Hi-hat': 'Hi-hat', 'Rack tom 2': 'Rack tom 1', 'Floor tom 1': 'Floor tom 1', 'Cymbal 2': 'Cymbal 2', 'Ride': 'Ride'}
    check('each stands in at the place that does its job', {n: p for n, (b, p) in there.items()} == want, there)
    check('and no two share a place', len(set(b for b, p in there.values())) == len(there), there)

    load_kit('Dry Seventies'); time.sleep(4)
    check('back on the first kit, every pad is at its own place again', mine() == home, (home, mine()))
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
