# The player's own kit: the pads they really have, each standing at a place of the kit. A pad's notes stay at its place
# when the kit changes (a place the new kit leaves empty is given a drum), a pad can be moved to another place, and it
# is all kept with the member. Run: python3 Tests/my_kit.py
import lr, sys, time, re
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def box(n): return next(p for p in drummap()['pieces'] if p['box'] == n)
def notes_at(n): return sorted(x for a in box(n)['pads'] if not a['control'] for x in a['notes'])
def where(note): return [p['box'] for p in drummap()['pieces'] if any(note in a['notes'] for a in p['pads'] if not a['control'])]
def mine(): return drummap()['myKit']

fresh_band()
try:
    start(); quiet_band()
    kits = [x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets']]
    first = next(k for k in kits if 'Dry Yamaha Rock' in k); load_kit(first)
    crash = 49; was = where(crash); empty = next(p for p in drummap()['pieces'] if p.get('label') == 'Cymbal 1')
    print('this kit: note %d plays box %s; Cymbal 1 is box %d, %s' % (crash, was, empty['box'], 'empty' if empty['empty'] else 'not empty'))
    check('nothing in the kit of their own yet', mine() == [], mine())

    print('a crash pad is added at Cymbal 1')
    r = change(a='kitPad', add=dict(name='Crash', box=empty['box'], notes=[crash])); check('accepted', r['ok'], r)
    k = mine(); check('it is in their kit, at that place', len(k) == 1 and k[0]['name'] == 'Crash' and k[0]['box'] == empty['box'] and k[0]['notes'] == [crash], k)
    check('its note now plays Cymbal 1 and nothing else', where(crash) == [empty['box']], where(crash))
    check('the place was given a cymbal', not box(empty['box'])['empty'], box(empty['box']).get('label'))
    named = lambda n: next(x.get('name', '') for x in get('/params?id=%d' % lr.DRUMS)['kit'] if x['box'] == n)
    check('it is a crash, and the pad is noted as one', mine()[0].get('type') == 'Crash' and 'Crash' in named(empty['box']), (mine()[0].get('type'), named(empty['box'])))
    check('the place says which kinds of cymbal it takes', 'Crash' in box(empty['box']).get('kinds', []), box(empty['box']).get('kinds'))
    r = change(a='kitPad', add=dict(name='X', box=empty['box'], notes=[])); check('a place that already has a pad is not taken by tapping it again', not r['ok'] and mine()[0]['name'] == 'Crash', r)
    spare = next(p for p in drummap()['pieces'] if p.get('label') and p['box'] != empty['box'] and not p.get('empty') and any(a['notes'] for a in p['pads']))
    has = notes_at(spare['box'])
    r = change(a='kitPad', add=dict(name='', box=spare['box'], notes=[])); k = mine()
    check('a place added by itself starts with the notes the kit has there', r['ok'] and len(k) == 2 and sorted(k[1]['notes']) == has and k[1]['name'] == spare['label'], (r, k, has))
    r = change(a='kitPad', remove=1); check('and can be removed again', r['ok'] and len(mine()) == 1, r)

    print('another kit: the pad stays at its place')
    seen = 0
    for other in [k for k in kits if k != first][:4]:
        load_kit(other); time.sleep(2.0); k = mine()[0]
        if k['box'] < 0: print('   %s has no Cymbal 1 place: the note plays box %s' % (other, where(crash))); continue
        seen += 1
        check('%s: the note plays their place, and only it' % other, where(crash) == [k['box']], (where(crash), k))
        check('%s: something stands there' % other, not box(k['box'])['empty'])
        print('   %s: %s (place takes %s)' % (other, named(k['box']), box(k['box']).get('kinds')))
        if 'Crash' in box(k['box']).get('kinds', []): check('%s: a crash stands there' % other, 'Crash' in named(k['box']), named(k['box']))
    check('at least one other kit had the place', seen > 0)
    load_kit(first); time.sleep(2.0)
    check('back on the first kit: still there', where(crash) == [mine()[0]['box']], where(crash))

    print('the pad is moved to another place')
    to = next(p for p in drummap()['pieces'] if p.get('label') == 'Cymbal 4')
    r = change(a='kitPad', move=0, box=to['box']); check('accepted', r['ok'], r)
    check('its note plays the new place only', where(crash) == [to['box']] and mine()[0]['box'] == to['box'], (where(crash), mine()))

    print('a drum of theirs keeps the notes the way each kit has them')
    lay = lambda label: sorted((a['label'], sorted(a['notes'])) for p in drummap()['pieces'] if p.get('label') == label for a in p['pads'] if not a['control'])
    other = [k for k in kits if k != first][0]
    load_kit(other); time.sleep(2.0); plain = lay('Snare')
    load_kit(first); time.sleep(2.0)
    snare = next(p for p in drummap()['pieces'] if p.get('label') == 'Snare')
    r = change(a='kitPad', add=dict(name='', box=snare['box'], notes=[])); check('snare added to their kit', r['ok'], r)
    load_kit(other); time.sleep(2.0)
    check('on another kit the snare\'s notes are as that kit has them', lay('Snare') == plain, [x for x in lay('Snare') if x not in plain][:4])
    load_kit(first); time.sleep(2.0)
    r = change(a='kitPad', remove=len(mine()) - 1); check('snare removed again', r['ok'], r)

    print('stopped and started again')
    check('saved', saved()); check('kept with the member', '<KitPad name="Crash" position="Cymbal5"' in session_text(), re.findall(r'<KitPad[^>]*>', session_text()))
    stop(); time.sleep(0.5); start()
    check('still theirs', len(mine()) == 1 and where(crash) == [mine()[0]['box']], (mine(), where(crash)))

    print('removed: the pad is forgotten, its note stays where it is')
    r = change(a='kitPad', remove=0); check('accepted', r['ok'] and mine() == [], (r, mine()))
    check('the note still plays there', where(crash) == [to['box']], where(crash))
finally:
    stop()
print('\nall passed' if not fails else '\nFAILED: ' + '; '.join(fails)); sys.exit(1 if fails else 0)
