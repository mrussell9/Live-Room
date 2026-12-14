# The phones and the built-in amp's pedals (docs/nam-plan.md 5d step P5, section 15 "For the phones" and 15a;
# docs/protocol.md 7): `shape` and `board` in /params and /values, `states` in /values, and `param` carrying the
# `shape` its list was read under. Two phones read the same guitarist's amp while the Mac changes the board.
#
#  1. what is said: `shape` in both, `board` in the board's order with each pedal's name, paint, state and the `i` of
#     its switch and knobs, which are the same parameters /params lists under the pedal's card; `states` in /values;
#  2. a pedal put on, moved, swapped for another with as many knobs: `shape` goes up every time, and a phone that
#     reads it asks for /params again and then has the new pedal's card;
#  3. a knob turned on a list a moment old (Live Room started again, with another pedal in that place): with its
#     `shape` nothing is done; with none, as an older page sends it, it lands on the new pedal (as it always did);
#     once the phone has read again, its turn lands. The `shape` a phone is told is never the same in another amp;
#  4. two phones turn the same knob at once: the last to arrive stands and both read it; a turn lost on the Wi-Fi
#     changes nothing and the drag ends where its last command put it;
#  5. a phone that slept across two changes of the board: its first /values does not fit its list, it reads again,
#     and nothing it sends from the old list is done;
#  6. a pedal's state changes with no change of `shape` (no room, then room given): `states` says so at once, and
#     a phone that reads only /values sees it;
#  7. a pedal the band does not have (deleted, then brought back by a scene that held it): no card, its entry in
#     `board` with no switch and no knobs, state missing;
#  8. two pedals with the same name and one called "Boost": each entry names its own switch and knobs, none shared,
#     so the page's cards (filed by entry, not by name) stay apart, and a knob turned on one moves that one alone.
#
# A band of the check's own (lr.own_band): one guitarist made here. The pedals are made-up files
# (Tests/amp_models.py: random numbers, nothing downloaded). Silent test copy; never the real app.
#   python3 Tests/phone_pedals.py
import os, shutil, sys, time, urllib.request
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models

AMP = 'Neural Amp Modeler'
DRIVE = lr.WORK + '/drive-phone-pedals'
MADE = lr.WORK + '/phone-pedals-made'
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def amps(i=0): return lr.get('/amps?id=%d' % i)
def params(): return lr.get('/params?id=%d' % G)
def values(): return lr.get('/values?id=%d' % G)
def settled(n=100):
    """until every pedal on the board has finished loading; the last /values"""
    for _ in range(n):
        v = values()
        if 'loading' not in v.get('states', []): return v
        time.sleep(0.05)
    return values()
def board(*ids):
    lr.cmd(a='board', id=G, ids=','.join(ids), wait=0.3); return amps(G)['lastBoard']
def add_pedal(path, **look):
    before = amps()['pedalAdds']; lr.cmd(a='pedalAdd', file=path, wait=0.1, **look)
    for _ in range(200):
        a = amps()
        if a['pedalAdds'] > before: return a['lastPedal']
        time.sleep(0.05)
    raise Exception('nothing was said about ' + path)
def value_at(v, p, i):
    """the value of parameter `i` in /values `v`, by where /params `p` lists it"""
    at = [q['i'] for q in p['params']].index(i); return v['v'][at]

class Phone:
    """what the phone page does with /params and /values (Assets/remote.html loadPlugin, poll and setParam)"""
    def __init__(self, name): self.name = name; self.desc = None; self.reads = 0; self.drawn = None
    def read_list(self): self.desc = params(); self.reads += 1
    def poll(self):
        """one tick: the values are drawn only when they fit the list; otherwise the list is read again"""
        d = values()
        fits = self.desc is not None and d['count'] == len(self.desc['params']) and d.get('shape', 0) == self.desc.get('shape', 0) \
               and (self.desc.get('board') is None or len(d.get('states', [])) == len(self.desc['board']))
        if not fits: self.read_list(); self.drawn = {'v': self.desc['v'], 'states': [e['state'] for e in self.desc.get('board', [])]}
        else: self.drawn = {'v': d['v'], 'states': d.get('states')}
        return fits
    def card(self, name): return {q['name']: q['i'] for q in self.desc['params'] if q['group'] == 'Pedals / ' + name}
    def entry_card(self, n):
        """the page's card for entry n of `board` (its switch and knobs by `i`, not filed by group name), by name"""
        e = self.desc['board'][n]; want = [e['on']] + [k['i'] for k in e.get('knobs', [])] if 'on' in e else []
        return {q['name'] + '#%d' % q['i']: q['i'] for q in self.desc['params'] if q['i'] in want}
    def cards(self): return [q['group'][len('Pedals / '):] for q in self.desc['params'] if q['group'].startswith('Pedals / ') and q['name'] in ('On', 'Boost')]
    def turn(self, i, v, with_shape=True):
        c = dict(a='param', id=G, i=i, v=v)
        if with_shape: c['shape'] = self.desc['shape']
        lr.cmd(**c)

lr.own_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
made = amp_models.write_pedals(MADE)
lr.start(wait_for_kit=False)
try:
    # The band's limit as this copy was built (amp::Library::bandRoom), read here and put back after section 6 has
    # moved it. No number is written: docs/nam-plan.md 5e section 18 (22 until P7, which may raise it).
    LIMIT = lr.get('/amps?id=0')['room']['limit']
    lr.cmd(a='addMember', type='Guitar', wait=0.5)
    G = next(iter(rigs()), None)
    lr.cmd(a='input', id=G, ch=-1, wait=0.2)
    lr.cmd(a='plugin', id=G, name=AMP, wait=0.5)
    for _ in range(120):
        r = rigs()[G]
        if (r.get('plugin') or '') == AMP and not r.get('loading'): break
        time.sleep(0.25)
    check('a guitarist of the check\'s own plays through %s' % AMP, rigs()[G].get('plugin') == AMP, rigs()[G])

    say('--- 1. what /params and /values say')
    p, v = params(), settled()
    check('`shape` is in both and the same', isinstance(p.get('shape'), int) and p['shape'] == v.get('shape'), (p.get('shape'), v.get('shape')))
    check('`board` is in both: the Boost alone, playing, its switch and its knobs Drive and Tight',
          p.get('board') == v.get('board') and len(p['board']) == 1 and p['board'][0]['boost'] is True and p['board'][0]['name'] == 'Boost'
          and p['board'][0]['state'] == 'playing' and [k['kind'] for k in p['board'][0]['knobs']] == ['drive', 'tight'], p.get('board'))
    boost = {q['name']: q['i'] for q in p['params'] if q['group'] == 'Pedals / Boost'}
    check('   whose `i` are the Boost card\'s own parameters in /params', p['board'][0]['on'] == boost.get('Boost') and [k['i'] for k in p['board'][0]['knobs']] == [boost.get('Drive'), boost.get('Tight')], (p['board'][0], boost))
    check('`states` is in /values, one for each entry of the board', v.get('states') == ['playing'], v.get('states'))
    check('`states` is not in /params (its board has each state)', 'states' not in p)

    green = add_pedal(made['drive_a'], name='Green Drive', knobs='drive,tone', paint='racing-green', knobStyle='black', light='green')
    red = add_pedal(made['drive_b'], name='Red Fuzz', knobs='drive,tone', paint='signal-red', knobStyle='cream', light='green')
    check('two made-up files are made into saved pedals', green['ok'] and red['ok'], (green.get('error'), red.get('error')))
    GREEN, RED = green['id'], red['id']

    say('--- 2. the board changes on the Mac: two phones follow by `shape`')
    A, B = Phone('A'), Phone('B'); A.read_list(); B.read_list(); A.poll(); B.poll()
    s0 = A.desc['shape']
    said = board('boost', GREEN); v = settled()
    check('Green Drive put on after the Boost', said.get('ok') is True, said)
    check('`shape` went up in /values', v['shape'] > s0, (s0, v['shape']))
    fitsA = A.poll(); fitsB = B.poll()
    check('both phones find that /values no longer fits their list, read it again, and now have its card', not fitsA and not fitsB and A.cards() == B.cards() == ['Boost', 'Green Drive'], A.cards())
    e = A.desc['board'][1]; card = A.card('Green Drive')
    check('its entry: name, paint, playing, its switch and knobs Drive, Tone, Level, the same `i` as its card',
          (e['name'], e['colour'], e['state'], e['boost']) == ('Green Drive', 'racing-green', 'playing', False)
          and e['on'] == card['On'] and [(k['kind'], k['i']) for k in e['knobs']] == [('drive', card['Drive']), ('tone', card['Tone']), ('level', card['Level'])], (e, card))
    check('the next tick fits: nothing read again', A.poll() and B.poll() and A.reads == 2 and B.reads == 2, (A.reads, B.reads))
    s1 = A.desc['shape']
    board(GREEN, 'boost'); v = settled()
    check('moved before the Boost: `shape` up again (the order is part of it)', v['shape'] > s1, (s1, v['shape']))
    A.poll(); B.poll()
    check('`board` is in the board\'s order (Green Drive, Boost); the cards of /params stay in the places\' order (Boost first)',
          [x['name'] for x in A.desc['board']] == ['Green Drive', 'Boost'] and A.cards() == ['Boost', 'Green Drive'], ([x['name'] for x in A.desc['board']], A.cards()))
    check('Green Drive kept its place and its parameters when moved', A.card('Green Drive') == card, (A.card('Green Drive'), card))

    say('--- 3. a knob turned on a list a moment old, across Live Room started again')
    # A place is a pedal's only while it stays on the board in one sitting: settings that bring a board afresh (the app
    # started, a band opened, a preset or scene) give out places in the board's order (5d 15). Green Drive is in the
    # first place now; a phone reads that; the board becomes Red Fuzz alone and the band is saved; Live Room is
    # started again, and Red Fuzz is in the first place. The phone, asleep all the while, then turns "Green Drive".
    board('boost', GREEN); settled()
    stale = Phone('stale'); stale.read_list(); stale.poll()
    green_drive = stale.card('Green Drive').get('Drive')
    board('boost', RED); settled()
    before = os.path.getmtime(lr.DATA + '/session.xml') if os.path.exists(lr.DATA + '/session.xml') else 0
    lr.cmd(a='volume', id=G, db=-1, wait=0.3); lr.cmd(a='volume', id=G, db=0)
    for _ in range(80):
        if os.path.exists(lr.DATA + '/session.xml') and os.path.getmtime(lr.DATA + '/session.xml') > before: break
        time.sleep(0.25)
    time.sleep(0.5); lr.stop(); time.sleep(1)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False)
    for _ in range(120):
        r = rigs().get(G, {})
        if (r.get('plugin') or '') == AMP and not r.get('loading'): break
        time.sleep(0.25)
    v = settled(); p = params()
    red_card = {q['name']: q['i'] for q in p['params'] if q['group'] == 'Pedals / Red Fuzz'}
    check('started again, Red Fuzz stands in the place Green Drive had: as many parameters, the same `i`, and a `shape` the phone has not seen',
          red_card.get('Drive') == green_drive and len(p['params']) == len(stale.desc['params']) and p['shape'] != stale.desc['shape'],
          (green_drive, red_card, p['shape'], stale.desc['shape']))
    say('   (the amp\'s own count of changes starts again at 0 in a new amp; the `shape` a phone is told does not: %d before, %d now)' % (stale.desc['shape'], p['shape']))
    red_drive = value_at(v, p, red_card['Drive'])
    stale.turn(green_drive, 0.9); time.sleep(0.4)
    check('the stale phone turns Green Drive\'s Drive with its old `shape`: nothing is done, Red Fuzz\'s Drive is where it was (%.3f)' % value_at(values(), p, red_card['Drive']),
          abs(value_at(values(), p, red_card['Drive']) - red_drive) < 1e-6)
    stale.turn(green_drive, 0.9, with_shape=False); time.sleep(0.4)
    check('the same turn with no `shape` (an older page) lands as it always did, on whatever stands in that place now: Red Fuzz\'s Drive 0.9 (what `shape` is for)',
          abs(value_at(values(), p, red_card['Drive']) - 0.9) < 1e-3)
    fits = stale.poll()
    check('the stale phone\'s next tick does not fit; it reads again and has Red Fuzz\'s card, not Green Drive\'s', not fits and 'Red Fuzz' in stale.cards() and 'Green Drive' not in stale.cards(), stale.cards())
    stale.turn(stale.card('Red Fuzz')['Drive'], 0.25); time.sleep(0.4)
    check('   and its turn now lands (0.25)', abs(value_at(values(), p, red_card['Drive']) - 0.25) < 1e-3)
    A.read_list(); B.read_list()                                       # (the two phones come back after the restart)

    say('--- 4. two phones at once; a turn lost on the Wi-Fi')
    A.poll(); B.poll(); lvl = A.card('Red Fuzz')['Level']
    A.turn(lvl, 0.2); B.turn(lvl, 0.7); time.sleep(0.4); A.poll(); B.poll()
    at = [q['i'] for q in A.desc['params']].index(lvl)
    check('A and B turn Red Fuzz\'s Level within a few ms: the last to arrive stands (0.7), and both phones read it',
          abs(A.drawn['v'][at] - 0.7) < 1e-3 and abs(B.drawn['v'][at] - 0.7) < 1e-3, (A.drawn['v'][at], B.drawn['v'][at]))
    for x in (0.3, 0.35, 0.4, 0.45, 0.5):                               # a drag; the 2nd and 4th commands are lost
        if x not in (0.35, 0.45): A.turn(lvl, x)
    time.sleep(0.4); B.poll()
    check('a drag whose middle commands were lost ends where its last one put it (0.5)', abs(B.drawn['v'][at] - 0.5) < 1e-3, B.drawn['v'][at])
    sent = values()['v']
    for body in (b'{"a":"param","id":%d,"i":%d,"v":0.9,"shape":' % (G, lvl), b'{"a":"param","id":%d' % G):
        req = urllib.request.Request(lr.BASE + '/cmd', data=body, method='POST')
        try: urllib.request.urlopen(req, timeout=10).read()
        except Exception: pass
    time.sleep(0.4)
    check('a `param` cut short changes nothing', values()['v'] == sent)

    say('--- 5. a phone that slept across two changes of the board')
    asleep = Phone('asleep'); asleep.read_list(); asleep.poll(); slept_shape = asleep.desc['shape']
    board(GREEN, 'boost', RED); settled(); board('boost', RED, GREEN); v = settled()
    asleep.turn(asleep.card('Red Fuzz')['Tone'], 0.05); time.sleep(0.4)       # (sent as it woke, from the list it had)
    p = params(); now_tone = value_at(values(), p, {q['name']: q['i'] for q in p['params'] if q['group'] == 'Pedals / Red Fuzz'}['Tone'])
    check('what it sends from the list it had is not done (Red Fuzz kept its place, but the list is not the board\'s now)', abs(now_tone - 0.05) > 1e-3 and v['shape'] != slept_shape, (now_tone, v['shape'], slept_shape))
    fits = asleep.poll()
    check('its first /values does not fit; it reads the whole list again: Boost, Red Fuzz, Green Drive on the board, in that order',
          not fits and [x['name'] for x in asleep.desc['board']] == ['Boost', 'Red Fuzz', 'Green Drive'], [x['name'] for x in asleep.desc['board']])

    say('--- 6. a pedal\'s state changes with no change of `shape`')
    board('boost', GREEN); settled(); lr.cmd(a='scene', n=-1, wait=1.0)        # scene 0: Green Drive on the board
    board('boost'); settled()
    lr.cmd(a='bandRoom', limit=0.001, wait=0.2)                          # the band's computer at its limit
    lr.cmd(a='scene', n=0, wait=1.0); v = settled()
    A.poll()
    gi = next((n for n, x in enumerate(A.desc['board']) if x['name'] == 'Green Drive'), None)
    check('a scene brings Green Drive back with no room for it: on the board, not playing (noRoom), its card still there',
          gi is not None and v['states'][gi] == 'noRoom' and 'Green Drive' in A.cards() and 'on' in A.desc['board'][gi], (v.get('states'), A.cards()))
    shape_now = v['shape']; reads = A.reads
    lr.cmd(a='bandRoom', limit=LIMIT, wait=0.2); lr.cmd(a='boardAgain', id=G, wait=0.3)
    t0 = time.time(); fits = True
    while time.time() - t0 < 3:
        fits = A.poll() and fits
        if A.drawn['states'][gi] == 'playing': break
        time.sleep(0.1)
    check('room given and Try again: `states` says playing (%.1f s), with `shape` unchanged, and the phone never read its list again' % (time.time() - t0),
          A.drawn['states'][gi] == 'playing' and values()['shape'] == shape_now and fits and A.reads == reads, (A.drawn['states'], values()['shape'], shape_now, A.reads, reads))

    say('--- 7. a pedal the band does not have')
    lr.cmd(a='pedalRemove', pedal=GREEN, wait=0.6); settled()
    lr.cmd(a='scene', n=0, wait=1.0); v = settled(); A.poll(); p = A.desc
    gi = next((n for n, x in enumerate(p['board']) if x['name'] == 'Green Drive'), None)
    check('deleted from the saved pedals, then brought back by the scene that held it: in `board`, missing, with no switch and no knobs',
          gi is not None and p['board'][gi]['state'] == 'missing' and 'on' not in p['board'][gi] and 'knobs' not in p['board'][gi], p['board'])
    check('   and no card for it in /params; `states` says missing too', 'Green Drive' not in A.cards() and v['states'][gi] == 'missing', (A.cards(), v.get('states')))

    say('--- 8. cards by board entry, not by name: two pedals called the same, and one called "Boost"')
    twin = add_pedal(made['late'], name='Red Fuzz', knobs='drive,tone', paint='signal-red', knobStyle='cream', light='green')
    called = add_pedal(made['a1_1'], name='Boost', knobs='drive', paint='racing-green', knobStyle='black', light='green')
    say('   added: %s, %s' % ((twin.get('name'), twin.get('id')), (called.get('name'), called.get('id'))))
    put = board('boost', RED, twin['id'], called['id']); v = settled(); A.read_list(); A.poll(); p = A.desc
    check('the board takes them (%s)' % put, put.get('ok') is True, put)
    say('   the board as said: %s' % [(x['name'], x.get('on'), [k['i'] for k in x.get('knobs', [])]) for x in p['board']])
    entries = [A.entry_card(n) for n in range(len(p['board']))]
    ids = [set(c.values()) for c in entries]
    check('four entries, each playing with a switch: Boost, Red Fuzz, %s, %s' % (p['board'][2]['name'], p['board'][3]['name']),
          len(p['board']) == 4 and all('on' in x for x in p['board']) and v['states'] == ['playing'] * 4, (p['board'], v.get('states')))
    check('   every entry\'s switch and knobs are its own: no parameter is in two entries',
          all(not (ids[a] & ids[b]) for a in range(4) for b in range(a + 1, 4)), ids)
    check('   every one of them is listed in /params (the page finds each by its `i`)',
          all(i in {q['i'] for q in p['params']} for c in ids for i in c), ids)
    check('   the two Red Fuzz entries have a switch and three knobs each (Drive, Tone and the Level every pedal has), the pedal called Boost a switch and two',
          [len(c) for c in ids[1:]] == [4, 4, 3], [len(c) for c in ids])
    A.turn(p['board'][2]['knobs'][0]['i'], 0.2); time.sleep(0.4); A.poll()
    check('   a knob turned on the second Red Fuzz moves that one alone',
          abs(value_at(A.drawn, p, p['board'][2]['knobs'][0]['i']) - 0.2) < 0.01 and abs(value_at(A.drawn, p, p['board'][1]['knobs'][0]['i']) - 0.2) > 0.01)
finally:
    lr.stop()

print('\n%d checks, %d failed' % (count[0], len(failures)))
for f in failures: print('  FAIL', f)
print('ALL PASS' if not failures else 'FAILED')
sys.exit(1 if failures else 0)
