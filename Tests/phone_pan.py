# The phone protocol for pan, mute in my mix and the limiter (docs/protocol.md, docs/mixes-headroom-plan.md 1.6,
# Design/04-mixer-and-phone.md 2.2 point 6): the commands `sendPan` and `sendMute`, and in /state `mix.mono`,
# `mix.limiterDb`, `mix.limiting`, and in each of `mix.sends` `pan`, `mutedHere`, `stereo` and `level` (now the meter
# before the Main mix volume). Everything is driven over /cmd and read from /state, as a phone would, except where the
# Mac's side of a simultaneous change is needed (`do engine sendpan`, Source/Studio/StudioTest.cpp, used as it is).
# And the read-only fields for a doubled amp (docs/nam-plan.md 5e): `mix.hearsTwoSides`, `sends[].doubled`, and
# (step D9) `mix.hears` and `mix.freePair`.
#
#  - each new command changes its own value and nothing else, in any mix;
#  - the rules of `send` hold: `owner` must be a person, an unknown owner or instrument does nothing;
#  - pan is clamped, a value that is not a number reads as the centre;
#  - mutedHere is not the mute for everyone, and the other way round;
#  - mono follows the mix's output; pans are kept while it is mono;
#  - hearsTwoSides and hears: a mix on a pair, on a single output, and no mix with the Main mix on each (and off);
#    freePair: the first pair no other mix plays from, for the mix the player hears; doubled is true for a
#    doubled channel in every mix and changes nothing a phone can set;
#  - limiterDb and limiting follow the mix's own limiter, with the 3 dB rule and the 3 s hold: each is asked of /state
#    every tenth of a second until it is so, and then how long it took is checked (docs/nam-plan.md 5e section 15,
#    asked for 3: one read after a fixed wait failed now and then);
#  - sends[].level is before the Main mix volume; stereo says how the instrument is wired; the built-in amp
#    (Neural Amp Modeler) is stereo only while its Doubler is on, and then reads doubled in every mix;
#  - while the band is recorded both commands work, as `send` does, and the recording goes on;
#  - simultaneous changes: the last command to arrive wins, from a phone or the Mac; pan, level and mute of one
#    channel are separate values; a phone that was away (asleep, off the Wi-Fi) reads what changed meanwhile; a drag
#    whose middle commands were lost ends where the last one put it; a broken command changes nothing.
#
# A band of the check's own (lr.own_band: three plain players and a guitar through the built-in amp, made here);
# nothing of the real band is read, not its band, plugin list or audio settings (owner, 2026-12-12: made-up only).
# Silent test copy, its own data folder (Tests/lr.py); never the real app.
#   python3 Tests/phone_pan.py
import json, math, os, shutil, sys, time, urllib.request, xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-phone-pan'
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            return open(done).read().strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def state(): return lr.get('/state')
def near(a, b, t=1e-5): return abs(a - b) <= t   # (a pan is kept as a 32-bit float: 0.3 reads 0.30000001...)
def fresh(wait=0.35): time.sleep(wait); return state()   # (/state is rebuilt 10 times a second)
def person(st, o): return next(m for m in st['members'] if m['id'] == o)
def mix(st, o): return person(st, o)['mix']
def send(st, o, i): return next(s for s in mix(st, o)['sends'] if s['id'] == i)
def rig(st, i): return next(r for m in st['members'] for r in m['rig'] if r['id'] == i)

def snapshot(st):
    """every value a phone can set in a mix or on an instrument, by where it is"""
    out = {}
    for m in st['members']:
        x = m['mix']
        for k in ('db', 'click', 'output'): out[(m['id'], 'mix', k)] = x[k]
        for s in x['sends']:
            for k in ('db', 'pan', 'mutedHere'): out[(m['id'], s['id'], k)] = s[k]
        for r in m['rig']:
            for k in ('db', 'muted', 'live'): out[('rig', r['id'], k)] = r[k]
    return out

def changes(before, after):
    return sorted((k, before.get(k), after.get(k)) for k in set(before) | set(after) if before.get(k) != after.get(k))

def only(before, after, keys, what):
    got = changes(before, after)
    check(what, [k for k, _, _ in got] == sorted(keys), got)

def raw_cmd(body):
    req = urllib.request.Request(lr.BASE + '/cmd', data=body, method='POST')
    with urllib.request.urlopen(req, timeout=30) as r: return r.status

def tone(who, level):
    lr.studio('signal', member=who, mode='sine' if level > 0 else 'off', level=level, frequency=440, period=1, delay=0, wait=0.3)

AMP = 'Neural Amp Modeler'

lr.own_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False)
try:
    check('a band of the check\'s own: nobody in it at the start, and no plugin was looked for (no scan\'s files in its folder)',
          state()['members'] == [] and not os.path.exists(lr.DATA + '/crashed-plugins.txt') and not os.path.exists(lr.DATA + '/audio-unit-being-scanned.txt'), os.listdir(lr.DATA))
    band = []
    for _ in range(3): lr.cmd(a='plainMember', wait=0.3)
    for _ in range(40):
        if len(state()['members']) >= 3: break
        time.sleep(0.25)
    st = fresh()
    new = [m['id'] for m in st['members'] if m['id'] not in band]
    check('three plain players were added', len(new) == 3, new)
    S, B, C = new
    stereo = next(o['code'] for o in st['outputs'] if o['code'] >= 1000)
    single = next(o['code'] for o in st['outputs'] if o['code'] < 1000)
    for o in new: lr.cmd(a='mixOutput', owner=o, code=stereo)
    lr.studio('new', name='Phone pan %d' % (time.time() % 100000), wait=1.0)
    st = fresh()
    check('each of them has a mix', all(mix(st, o)['available'] for o in new))

    print('--- the new /state fields')
    m = mix(st, B)
    check('mix.mono, mix.limiterDb and mix.limiting are there', isinstance(m.get('mono'), bool) and isinstance(m.get('limiterDb'), (int, float)) and isinstance(m.get('limiting'), bool), m)
    check('on a stereo pair, before anything is moved: not mono, the limiter idle', m['mono'] is False and m['limiterDb'] == 0 and m['limiting'] is False)
    check('every send of every mix has pan, mutedHere, stereo and level',
          all(all(k in s for k in ('pan', 'mutedHere', 'stereo', 'level')) for p in st['members'] for s in p['mix']['sends']))
    check('and starts at the centre and not muted in that mix',
          all(near(s['pan'], 0) and s['mutedHere'] is False for p in st['members'] for s in p['mix']['sends']))
    check('the Song (Studio channel) is still not among the sends', all(s['id'] != -2 for p in st['members'] for s in p['mix']['sends']))

    print('--- sendPan changes that one pan and nothing else')
    before = snapshot(fresh())
    lr.cmd(a='sendPan', owner=B, id=S, pan=-0.5); after = snapshot(fresh())
    only(before, after, [(B, S, 'pan')], 'sendPan B,S -0.5: only B\'s pan for S changed')
    check('   to -0.5', near(after[(B, S, 'pan')], -0.5), after[(B, S, 'pan')])
    lr.cmd(a='sendPan', owner=B, id=C, pan=0.25); a2 = snapshot(fresh())
    only(after, a2, [(B, C, 'pan')], 'another channel in the same mix is its own value')
    lr.cmd(a='sendPan', owner=C, id=S, pan=1); a3 = snapshot(fresh())
    only(a2, a3, [(C, S, 'pan')], 'the same channel in another player\'s mix is its own value')
    lr.cmd(a='sendPan', owner=S, id=S, pan=-1); a4 = snapshot(fresh())
    only(a3, a4, [(S, S, 'pan')], 'a player may place their own instrument in their own mix')
    lr.cmd(a='sendPan', owner=B, id=S, pan=5); check('a pan past the end is the end (+1)', near(send(fresh(), B, S)['pan'], 1))
    lr.cmd(a='sendPan', owner=B, id=S, pan=-9); check('on either side (-1)', near(send(fresh(), B, S)['pan'], -1))
    lr.cmd(a='sendPan', owner=B, id=S, pan='left'); check('a pan that is not a number is the centre', near(send(fresh(), B, S)['pan'], 0))
    before = snapshot(fresh())
    raw_cmd(b'{"a":"sendPan","owner":%d,"id":%d,"pan":1e999}' % (B, S)); st = fresh()
    check('a pan too large for a number is the end, not lost (%s)' % send(st, B, S)['pan'], near(send(st, B, S)['pan'], 1))
    lr.cmd(a='sendPan', owner=B, id=S, pan=0)
    check('the Main mix volume, mute and live of every instrument were never touched',
          all(before[k] == v for k, v in snapshot(fresh()).items() if k[0] == 'rig'))

    print('--- sendMute changes that one mute and nothing else')
    before = snapshot(fresh())
    lr.cmd(a='sendMute', owner=B, id=S, on=True); after = snapshot(fresh())
    only(before, after, [(B, S, 'mutedHere')], 'sendMute B,S on: only B\'s mute for S changed')
    check('   to on, and S is not muted for everyone', after[(B, S, 'mutedHere')] is True and after[('rig', S, 'muted')] is False)
    lr.cmd(a='mute', id=S, on=True); a2 = snapshot(fresh())
    only(after, a2, [('rig', S, 'muted')], 'the mute for everyone (mute) is a different value: mutedHere is left as it was')
    lr.cmd(a='mute', id=S, on=False); lr.cmd(a='sendMute', owner=B, id=S, on=False); a3 = snapshot(fresh())
    check('both off again: back to where it started', changes(before, a3) == [], changes(before, a3))
    lr.cmd(a='sendMute', owner=S, id=S, on=True); st = fresh()
    check('a player may mute their own instrument in their own mix ("Muted in my mix")', send(st, S, S)['mutedHere'] is True and send(st, B, S)['mutedHere'] is False and rig(st, S)['muted'] is False)
    lr.cmd(a='sendMute', owner=S, id=S, on=False)
    lr.cmd(a='sendMute', owner=B, id=S); check('sendMute with no "on" means off', send(fresh(), B, S)['mutedHere'] is False)

    print('--- who may change what (the rules of send)')
    lr.cmd(a='attach', owner=B, type='source', wait=0.8); st = fresh()
    X = next(r['id'] for r in person(st, B)['rig'] if r['id'] != B)
    before = snapshot(st)
    lr.cmd(a='sendPan', owner=X, id=S, pan=0.7); lr.cmd(a='sendMute', owner=X, id=S, on=True)
    lr.cmd(a='send', owner=X, id=S, db=-12)
    check('an instrument (B\'s audio source) as owner: pan, mute and level all ignored', changes(before, snapshot(fresh())) == [], changes(before, snapshot(fresh())))
    for what, c in (('an unknown owner', dict(owner=987654, id=S)), ('an unknown instrument', dict(owner=B, id=987654)),
                    ('no owner', dict(id=S)), ('no instrument', dict(owner=B)), ('the Song (-2), which has no pan', dict(owner=B, id=-2))):
        lr.cmd(a='sendPan', pan=0.6, **c); lr.cmd(a='sendMute', on=True, **c)
        check('%s: nothing changes' % what, changes(before, snapshot(fresh())) == [], changes(before, snapshot(fresh())))
    lr.cmd(a='sendPan', owner=B, id=X, pan=-0.3); lr.cmd(a='sendMute', owner=C, id=X, on=True); st = fresh()
    check('an attached instrument is a channel like any other (its pan in B\'s mix, its mute in C\'s)',
          near(send(st, B, X)['pan'], -0.3) and send(st, C, X)['mutedHere'] is True and near(send(st, C, X)['pan'], 0) and send(st, B, X)['mutedHere'] is False)
    lr.cmd(a='sendPan', owner=B, id=X, pan=0); lr.cmd(a='sendMute', owner=C, id=X, on=False)

    print('--- stereo: how the instrument is wired')
    st = fresh()
    check('a plain player (no plugin, one input) is not stereo', send(st, B, S)['stereo'] is False)
    check('an audio source with no pair chosen is not stereo', send(st, B, X)['stereo'] is False)
    lr.cmd(a='inputPair', id=X, left=0, right=1, wait=0.8); st = fresh()
    check('an audio source on a stereo pair of inputs is stereo', send(st, B, X)['stereo'] is True, rig(st, X))
    check('   in every mix', all(send(st, o, X)['stereo'] is True for o in new))
    lr.cmd(a='input', id=X, ch=-1, wait=0.5)
    # The built-in amp has two outputs; its two sides differ only while its Doubler is on (docs/nam-plan.md 5e 6), so
    # `stereo` is the Doubler's switch for it, and `doubled` says the same in every mix (step D6).
    had = set(r['id'] for m in state()['members'] for r in m['rig'])
    lr.cmd(a='addMember', type='Guitar', wait=0.5)
    G = next((r['id'] for m in state()['members'] for r in m['rig'] if r['id'] not in had), None)
    names = {}
    if G is not None:
        lr.cmd(a='input', id=G, ch=-1, wait=0.3)                  # (nothing of the device's inputs)
        lr.cmd(a='mute', id=G, on=True)                            # (and nothing heard of it: a check below needs B's mix quiet)
        lr.cmd(a='plugin', id=G, name=AMP, wait=0.5)
        for _ in range(120):
            r = rig(state(), G)
            if (r.get('plugin') or '') == AMP and not r.get('loading'): break
            time.sleep(0.25)
        try: names = {q['name']: q['i'] for q in lr.get('/params?id=%d' % G)['params']}
        except Exception: names = {}
    check('a guitar plays through %s, which lists a Doubler' % AMP, G is not None and rig(state(), G).get('plugin') == AMP and 'Doubler' in names, names)
    if 'Doubler' in names:
        st = fresh()
        check('the built-in amp with its Doubler off is not stereo, and not doubled, in every mix (its two outputs are the same)',
              all(send(st, o, G)['stereo'] is False and send(st, o, G)['doubled'] is False for o in new), [send(st, o, G) for o in new])
        before = snapshot(st)
        lr.cmd(a='param', id=G, i=names['Doubler'], v=1.0, wait=0.3); st = fresh()
        check('its Doubler on, set as a phone sets it: stereo and doubled in every mix', all(send(st, o, G)['stereo'] is True and send(st, o, G)['doubled'] is True for o in new), [send(st, o, G) for o in new])
        check('   and nothing a phone sets in a mix has changed with it', changes(before, snapshot(st)) == [], changes(before, snapshot(st)))
        lr.cmd(a='param', id=G, i=names['Doubler'], v=0.0, wait=0.3); st = fresh()
        check('off again: not stereo, not doubled', all(send(st, o, G)['stereo'] is False and send(st, o, G)['doubled'] is False for o in new))
    lr.cmd(a='detach', id=X, wait=0.8)

    print('--- sends[].level is before the Main mix volume')
    tone(S, 0.1); lr.cmd(a='volume', id=S, db=-60, wait=1.2); st = fresh()
    check('S turned right down in the Main mix: its Main mix meter (rig level) shows nothing (%.4f)' % rig(st, S)['level'], rig(st, S)['level'] < 0.001)
    check('   but B\'s mix still shows what B hears of it (%.3f)' % send(st, B, S)['level'], abs(send(st, B, S)['level'] - 0.1) < 0.01)
    check('   and the same in every mix (one meter per channel)', all(abs(send(st, o, S)['level'] - send(st, B, S)['level']) < 0.01 for o in new))
    lr.cmd(a='sendMute', owner=B, id=S, on=True, wait=0.6); st = fresh()
    check('muted in B\'s mix only, the meter keeps moving (the page dims it) (%.3f)' % send(st, B, S)['level'], send(st, B, S)['level'] > 0.05)
    lr.cmd(a='sendMute', owner=B, id=S, on=False)
    lr.cmd(a='mute', id=S, on=True, wait=1.2); st = fresh()
    check('muted for everyone it shows nothing: nobody hears it (%.4f)' % send(st, B, S)['level'], send(st, B, S)['level'] < 0.001)
    lr.cmd(a='mute', id=S, on=False); lr.cmd(a='volume', id=S, db=0, wait=0.8)

    print('--- mix.mono follows the mix\'s output')
    lr.cmd(a='sendPan', owner=B, id=S, pan=-1)
    lr.cmd(a='mixOutput', owner=B, code=single, wait=0.5); st = fresh()
    check('B\'s mix on a single output: mono, and nobody else\'s', mix(st, B)['mono'] is True and mix(st, C)['mono'] is False and mix(st, S)['mono'] is False)
    check('   B\'s pan is kept (-1) for when a pair is chosen again', near(send(st, B, S)['pan'], -1))
    lr.cmd(a='sendPan', owner=B, id=S, pan=0.5); st = fresh()
    check('   a pan set meanwhile is taken and kept', near(send(st, B, S)['pan'], 0.5))
    lr.cmd(a='mixOutput', owner=B, code=-1, wait=0.5); st = fresh()
    check('with no output at all it is not "mono" (nothing to explain)', mix(st, B)['mono'] is False)
    lr.cmd(a='mixOutput', owner=B, code=stereo, wait=0.5); st = fresh()
    check('back on a stereo pair: not mono, pan 0.5 as it was', mix(st, B)['mono'] is False and near(send(st, B, S)['pan'], 0.5))
    lr.cmd(a='sendPan', owner=B, id=S, pan=0)

    print('--- mix.hearsTwoSides and sends[].doubled (docs/nam-plan.md 5e, sections 6 and 9.5)')
    def engine_dump():
        f = DRIVE + '/engine.json'
        if os.path.exists(f): os.remove(f)
        run('do engine dump ' + f); return json.load(open(f))
    main_was = engine_dump()['mainOutput']
    st = fresh()
    check('every mix has hearsTwoSides and every send of every mix has doubled',
          all(isinstance(p['mix'].get('hearsTwoSides'), bool) for p in st['members']) and all(isinstance(s.get('doubled'), bool) for p in st['members'] for s in p['mix']['sends']))
    check('with no doubled amp in the band, no channel reads doubled', all(s['doubled'] is False for p in st['members'] for s in p['mix']['sends']))
    run('do engine mainoutput %d' % stereo); st = fresh()
    check('a mix on a stereo pair: its player hears two sides', all(mix(st, o)['hearsTwoSides'] is True for o in new), [(o, mix(st, o)['hearsTwoSides']) for o in new])
    lr.cmd(a='mixOutput', owner=B, code=single, wait=0.5); st = fresh()
    check('B\'s mix on a single output: B hears one side, the others still two', mix(st, B)['hearsTwoSides'] is False and mix(st, C)['hearsTwoSides'] is True and mix(st, S)['hearsTwoSides'] is True)
    lr.cmd(a='mixOutput', owner=B, code=-1, wait=0.5); st = fresh()
    check('B with no mix of their own hears the Main mix: on a stereo pair, two sides', mix(st, B)['hearsTwoSides'] is True and mix(st, B)['mono'] is False, mix(st, B))
    run('do engine mainoutput %d' % single); st = fresh()
    check('   and with the Main mix on a single output, one (mono stays false: hearsTwoSides is not its opposite)', mix(st, B)['hearsTwoSides'] is False and mix(st, B)['mono'] is False, mix(st, B))
    check('   the players whose own mix is on a pair are not changed by where the Main mix plays', mix(st, C)['hearsTwoSides'] is True and mix(st, S)['hearsTwoSides'] is True)
    run('do engine mainoutput %d' % main_was); lr.cmd(a='mixOutput', owner=B, code=stereo, wait=0.5)

    print('--- mix.hears and mix.freePair (docs/nam-plan.md 5e step D9; the Mac\'s MixerPanel::freePair)')
    pairs = [o for o in st['outputs'] if o['code'] >= 1000]
    short = lambda o: o['name'].split(' (')[0]
    spare = short(pairs[1]) if len(pairs) > 1 else ''   # S, C (and B) and the Main mix are on the first pair
    run('do engine mainoutput %d' % stereo); st = fresh()
    check('every mix has hears ("two", "one" or "none") and freePair (a string)',
          all(p['mix'].get('hears') in ('two', 'one', 'none') and isinstance(p['mix'].get('freePair'), str) for p in st['members']))
    check('on a pair, everyone hears "two", the same answer as hearsTwoSides',
          all(mix(st, o)['hears'] == 'two' and mix(st, o)['hearsTwoSides'] is True for o in new), [(o, mix(st, o)['hears']) for o in new])
    lr.cmd(a='mixOutput', owner=B, code=single, wait=0.5); st = fresh()
    check('B\'s mix on a single output: B "one", the others "two"', mix(st, B)['hears'] == 'one' and mix(st, C)['hears'] == 'two' and mix(st, S)['hears'] == 'two')
    check('   B\'s free pair is the first pair no other mix (nor the Main mix) plays from: %r' % mix(st, B)['freePair'], mix(st, B)['freePair'] == spare, spare)
    check('   C\'s own pair is shared with S and the Main mix, so C is offered the same spare one', mix(st, C)['freePair'] == spare, mix(st, C)['freePair'])
    lr.cmd(a='mixOutput', owner=B, code=-1, wait=0.5)
    run('do engine mainoutput %d' % single); st = fresh()
    check('B with no mix of their own, the Main mix on a single output: "one" (and mono false)', mix(st, B)['hears'] == 'one' and mix(st, B)['mono'] is False, mix(st, B))
    check('   their free pair is for the Main mix: the Main mix\'s own output does not take one (%r)' % mix(st, B)['freePair'], mix(st, B)['freePair'] == spare)
    run('do engine mainoutput off'); st = fresh()
    check('   and with the Main mix off too: "none"', mix(st, B)['hears'] == 'none' and mix(st, B)['hearsTwoSides'] is False, mix(st, B))
    print('   (%d pairs of outputs on this device)' % len(pairs))
    lr.cmd(a='mixOutput', owner=B, code=single); lr.cmd(a='mixOutput', owner=S, code=-1); lr.cmd(a='mixOutput', owner=C, code=-1, wait=0.5); st = fresh()
    check('nobody else on the first pair, the Main mix off: B (on its first single output, inside that pair) is offered it: %r' % mix(st, B)['freePair'],
          mix(st, B)['freePair'] == short(pairs[0]))
    lr.cmd(a='mixOutput', owner=S, code=single, wait=0.5); st = fresh()
    check('   S\'s mix on that single output too: the pair overlaps it, so it is not free for B: %r' % mix(st, B)['freePair'], mix(st, B)['freePair'] == spare)
    for o in (S, C): lr.cmd(a='mixOutput', owner=o, code=stereo)
    run('do engine mainoutput %d' % main_was); lr.cmd(a='mixOutput', owner=B, code=stereo, wait=0.5)
    # (the amp's own switch is tried in Tests/mix_doubler.py; here a channel is told to count as doubled: `do engine doubled`)
    lr.cmd(a='sendPan', owner=B, id=S, pan=-0.6); before = snapshot(fresh())
    run('do engine doubled %d on' % S); st = fresh(); after = snapshot(st)
    check('a doubled channel reads doubled in every mix, and no other channel does',
          all(send(st, o, S)['doubled'] is True for o in new) and all(s['doubled'] is False for p in st['members'] for s in p['mix']['sends'] if s['id'] != S))
    check('   nothing a phone can set has changed: its pan is still what is stored (-0.6), for the page to show as off', changes(before, after) == [] and near(send(st, B, S)['pan'], -0.6), changes(before, after))
    lr.cmd(a='sendPan', owner=B, id=S, pan=0.25); st = fresh()
    check('   sendPan still stores a pan for it', near(send(st, B, S)['pan'], 0.25) and send(st, B, S)['doubled'] is True)
    run('do engine doubled %d amp' % S); st = fresh()
    check('no longer doubled: false again, and the pan set meanwhile is kept', send(st, B, S)['doubled'] is False and near(send(st, B, S)['pan'], 0.25))
    lr.cmd(a='sendPan', owner=B, id=S, pan=0)

    print('--- mix.limiterDb and mix.limiting')
    lr.cmd(a='send', owner=C, id=S, db=-20, wait=0.5)   # (C's level down before the tone goes up: a ramp still at the top would hold C's words for 3 s)
    tone(S, 1.5); time.sleep(1.0); st = fresh()
    want = 20 * math.log10(1.5 / 0.891)
    check('a tone too loud for B\'s mix: limiterDb about %.1f (%.2f)' % (want, mix(st, B)['limiterDb']), abs(mix(st, B)['limiterDb'] - want) < 0.6)
    check('   and limiting (Too loud: lower Mix level), 3 dB or more', mix(st, B)['limiting'] is True)
    check('C, who has it 20 dB down, is idle and not limiting (%.2f)' % mix(st, C)['limiterDb'], mix(st, C)['limiterDb'] == 0 and mix(st, C)['limiting'] is False)
    # (asked every tenth of a second until it is so, then the time taken is checked: the read-out falls by a fifth at
    #  each meter tick and reads 0 under 0.05 dB, two thirds of a second from 4.5 dB; the words are held 3 s from the
    #  last tick at 3 dB or more, which is some time after the command, not from it)
    t0 = last_loud = time.time(); lr.cmd(a='mixLevel', owner=B, db=-10)
    idle_after = words_then = gone_at = None
    while time.time() - t0 < 8:
        x = state(); now = time.time(); m = mix(x, B)
        if m['limiterDb'] >= 3: last_loud = now
        if idle_after is None and m['limiterDb'] == 0: idle_after = now - t0; words_then = m['limiting']
        if idle_after is not None and m['limiting'] is False: gone_at = now; break
        time.sleep(0.1)
    check('B pulls the Mix level down: the limiter lets go within 1.5 s (%s)' % ('%.2f s' % idle_after if idle_after is not None else 'not idle after 8 s'),
          idle_after is not None and idle_after <= 1.5)
    check('   but the words are still there at that moment', words_then is True)
    gone = None if gone_at is None else gone_at - last_loud
    check('   and are gone between 3.0 and 4.5 s after the last read at 3 dB or more (%s)' % ('%.2f s' % gone if gone is not None else 'still there after 8 s'),
          gone is not None and 3.0 <= gone <= 4.5)
    tone(S, 1.06); lr.cmd(a='mixLevel', owner=B, db=0); time.sleep(1.0); st = fresh()   # (the tone down before the level up: the other way B is at 4.5 dB for a moment and the words are held 3 s)
    small = mix(st, B)['limiterDb']
    check('a little limiting (%.2f dB, under 3) shows in limiterDb but not as Too loud' % small, 0 < small < 3 and mix(st, B)['limiting'] is False)
    tone(S, 0.1); lr.cmd(a='send', owner=C, id=S, db=0); t0 = time.time()
    while time.time() - t0 < 3 and not all(mix(state(), o)['limiterDb'] == 0 for o in new): time.sleep(0.1)
    st = state()
    check('back to the quiet tone, every mix idle (asked until so: %.1f s)' % (time.time() - t0), all(mix(st, o)['limiterDb'] == 0 for o in new))

    print('--- while the band is recorded')
    lr.cmd(a='countIn', bars=0, wait=0.2)   # (a new band has 1 bar since 2026-12-23: this take starts at the press, as it was written)
    lr.cmd(a='bandRecord', tag=7001, wait=1.5); st = fresh()
    check('the band is being recorded', st['band']['recording'] is True, st['band'])
    if st['band']['recording']:
        before = snapshot(st)
        lr.cmd(a='sendPan', owner=B, id=S, pan=0.4); lr.cmd(a='sendMute', owner=C, id=S, on=True); lr.cmd(a='send', owner=B, id=S, db=-3)
        st = fresh()
        only(before, snapshot(st), [(B, S, 'pan'), (C, S, 'mutedHere'), (B, S, 'db')], 'sendPan, sendMute and send all work while recording (own mixes are not part of the take)')
        check('   and the recording goes on', st['band']['recording'] is True)
    lr.cmd(a='bandStop', wait=2.5); st = fresh()
    check('stopped', st['band']['recording'] is False)
    check('the pan and mute set while recording are kept', near(send(st, B, S)['pan'], 0.4) and send(st, C, S)['mutedHere'] is True)

    print('--- undo: like the faders, there is none')
    lr.studio('undo', wait=0.5); st = fresh()
    check('the Studio\'s undo does not take back a pan or a mute in a mix', near(send(st, B, S)['pan'], 0.4) and send(st, C, S)['mutedHere'] is True)
    lr.cmd(a='sendPan', owner=B, id=S, pan=0); lr.cmd(a='sendMute', owner=C, id=S, on=False); lr.cmd(a='send', owner=B, id=S, db=0)

    print('--- simultaneous changes, lost commands, a phone that was away')
    for v in (0.2, -0.4): lr.cmd(a='sendPan', owner=B, id=S, pan=v)   # two phones, one after the other within a few ms
    check('two phones move the same pan at once: the last to arrive wins (-0.4)', near(send(fresh(), B, S)['pan'], -0.4))
    lr.cmd(a='sendMute', owner=B, id=S, on=True); lr.cmd(a='sendMute', owner=B, id=S, on=False)
    check('mute on then off from two phones: off, the last', send(fresh(), B, S)['mutedHere'] is False)
    lr.cmd(a='sendPan', owner=B, id=S, pan=0.3); lr.cmd(a='send', owner=B, id=S, db=-6); lr.cmd(a='sendMute', owner=B, id=S, on=True)
    st = fresh(); s = send(st, B, S)
    check('pan, level and mute of one channel are separate values: one does not undo another', near(s['pan'], 0.3) and s['db'] == -6 and s['mutedHere'] is True, s)
    lr.cmd(a='sendMute', owner=B, id=S, on=False); lr.cmd(a='send', owner=B, id=S, db=0)
    run('do engine sendpan %d %d -0.8' % (B, S)); lr.cmd(a='sendPan', owner=B, id=S, pan=0.6)
    check('the Mac moves it, then a phone: the phone\'s value stands (0.6)', near(send(fresh(), B, S)['pan'], 0.6))
    lr.cmd(a='sendPan', owner=B, id=S, pan=-0.2); run('do engine sendpan %d %d 0.9' % (B, S))
    check('a phone moves it, then the Mac: the Mac\'s value stands and every phone reads it (0.9)', near(send(fresh(), B, S)['pan'], 0.9))
    for v in (0.1, 0.2, 0.3, 0.4, 0.5):   # a drag; the 2nd and 4th commands are lost on the Wi-Fi
        if v not in (0.2, 0.4): lr.cmd(a='sendPan', owner=B, id=S, pan=v)
    check('a drag whose middle commands were lost ends where the last one put it (0.5): every command is a whole value', near(send(fresh(), B, S)['pan'], 0.5))
    before = snapshot(fresh())
    for body in (b'{"a":"sendPan","owner":%d,"id":%d,"pan":' % (B, S), b'', b'not json', b'{"a":"sendMute","owner":%d' % B):
        try: raw_cmd(body)
        except Exception: pass
    check('a command cut short (a phone dropping off the Wi-Fi mid-send) changes nothing', changes(before, snapshot(fresh())) == [], changes(before, snapshot(fresh())))
    away = mix(fresh(), C)                         # phone C goes to sleep, holding what it last read
    lr.cmd(a='sendPan', owner=C, id=S, pan=-0.7); lr.cmd(a='sendMute', owner=C, id=B, on=True); run('do engine sendpan %d %d 0.35' % (C, B))
    back = mix(fresh(), C)                         # and wakes: its first /state has everything
    check('a phone that was away reads what changed while it slept (from a phone and from the Mac)',
          near(next(s for s in back['sends'] if s['id'] == S)['pan'], -0.7) and next(s for s in back['sends'] if s['id'] == B)['mutedHere'] is True
          and near(next(s for s in back['sends'] if s['id'] == B)['pan'], 0.35) and back != away)

    print('--- saved with the band')
    def saved_send(root, o, i):
        m = next((m for m in root.findall('Member') if m.get('id') == str(o)), None)
        return None if m is None else next((s for s in m.findall('Send') if s.get('to') == str(i)), None)
    ok = False
    for _ in range(50):
        try:
            r = ET.fromstring(lr.session_text()); x = saved_send(r, C, S); y = saved_send(r, C, B)
            ok = x is not None and y is not None and abs(float(x.get('pan', 0)) + 0.7) < 1e-6 and y.get('muted') in ('1', 'true')
        except ET.ParseError: pass
        if ok: break
        time.sleep(0.5)
    check('a pan and a mute set from a phone are written to session.xml', ok)
    tone(S, 0)
finally:
    lr.stop()

print('\n%d checks, %d failed' % (count[0], len(failures)))
for f in failures: print('  FAIL', f)
sys.exit(1 if failures else 0)
