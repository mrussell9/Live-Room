# Studio: deleting a folder deletes what is in it (see the end). A track added in the Studio never goes into "Full band takes". The band's own tracks live in that folder;
# arming a player in the Studio makes (and arms) tracks of their own outside it, and the next band take leaves those
# where they are. A band take leaves out a kit that no MIDI device plays, and an amp with no input chosen (no silent
# tracks for either).
# No hits are played; everyone is muted (the copy's output too, as the helpers make it). Run: python3 Tests/studio_tracks.py
import lr, sys, time
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def st(): return get('/state')['studio']
def tracks(): return [t for t in st()['tracks'] if t['kind'] != 'folder' and not t.get('master')]   # (not the Song master every song has)
def mine(inside=None):
    f = st().get('bandFolder', 0)
    return [t for t in tracks() if t.get('memberId') == lr.DRUMS and (inside is None or (f != 0 and t['parent'] == f) == inside)]
def of(member, inside=None):
    f = st().get('bandFolder', 0)
    return [t for t in tracks() if t.get('memberId') == member and (inside is None or (f != 0 and t['parent'] == f) == inside)]
def band_take(seconds=1.5):
    cmd(a='bandRecord', wait=seconds + 1.0); cmd(a='bandStop', wait=2.5)

# A made-up band (Tests/fixtures/studio_tracks_band.xml), never the real one: a drummer on Superior Drummer 3 and a
# guitarist on the built-in amp with an input, both as their plugins come (no settings). The drummer's plugin description
# is this Mac's own, from the tests' own plugin scan; without Superior Drummer installed the test says so.
import os, re
fixture_band(lr.REPO + '/Tests/fixtures/studio_tracks_band.xml', real_plugins=True)   # (the tests' own plugin scan; skipped, 77, without it)
known = open(lr.DATA + '/plugins.xml', encoding='utf-8').read() if os.path.exists(lr.DATA + '/plugins.xml') else ''
found = [m for m in re.findall(r'<PLUGIN [^>]*/>', known) if 'Superior Drummer' in m and 'isInstrument="1"' in m]
found.sort(key=lambda m: 'format="VST3"' not in m)   # (the VST3 if there is one)
if not found:
    print('skipped: Superior Drummer 3 is not in this Mac\'s plugin list'); sys.exit(0)
write_session(session_text().replace('<!-- DRUMMER-PLUGIN -->', found[0]))
start(); quiet_band()
try:
    cmd(a='mute', id=lr.DRUMS, on=True); cmd(a='countIn', bars=0, wait=0.3)

    # the kit has its plugin and no MIDI device chosen (the test band's): nothing plays it, so a band take leaves it out.
    # An amp with nothing plugged into it is left out the same way: a live instrument with its amp or effect plugin and
    # no input chosen (taken away here) gets no silent wet and dry tracks; with an input it is recorded.
    def kit(): return next(r for m in get('/state')['members'] for r in m['rig'] if r['id'] == lr.DRUMS)
    def rig(i): return next(r for m in get('/state')['members'] for r in m['rig'] if r['id'] == i)
    def takes(): return len(get('/state')['band']['takes'])
    amp = next((r for m in get('/state')['members'] for r in m['rig']
                if r['id'] != lr.DRUMS and r['plugin'] and r['live'] and r['type'] != 'Drums' and not r['mic'] and r['input'] >= 0 and r['midiInput'] == ''), None)
    A = amp['id'] if amp is not None else None
    if A is None: print('        (no live amp with an input in this band: the no-input rule is not checked here)')
    else:
        print('        the amp: %s on %s, input %d' % (amp['label'], amp['plugin'], amp['input']))
        cmd(a='input', id=A, ch=-1, wait=0.4)
        check('the amp is on No input, still live with its plugin', rig(A)['input'] == -1 and rig(A)['live'] and rig(A)['plugin'] == amp['plugin'], rig(A))
    kit_out = bool(kit()['plugin']) and kit()['midiInput'] == ''
    without = 0
    if kit_out or A is not None:
        band_take()
        without = takes()   # (1: the rest of the band was recorded; 0: there was nobody else to record, and no take was made)
        print('        the take without them: %d take(s), tracks %s' % (without, [t['name'] for t in tracks()]))
        if kit_out: check('a band take with no MIDI device chosen for the kit makes no track for the drummer', not mine(), mine())
        if A is not None: check('a band take with no input chosen for an amp makes no track for it', not of(A), of(A))
        if kit_out:
            check('...and the rest of the band is one take in the folder, or with nobody else to record nothing is made',
                  (without == 1 and st().get('bandFolder', 0) != 0 and len(tracks()) >= 2) or (without == 0 and not tracks()), (without, [t['name'] for t in tracks()]))
            cmd(a='midiInput', id=lr.DRUMS, device='*', wait=0.3)   # (every MIDI device; a test copy listens to no real one)
        if A is not None:
            cmd(a='input', id=A, ch=amp['input'], wait=0.4)   # (the copy's device may have fewer inputs than the band's: it gives the nearest it has)
            print('        the amp\'s input again: %d' % rig(A)['input'])

    band_take()
    if A is not None:
        got = of(A, True)
        check('with an input chosen the next band take records the amp: its wet and dry tracks in the folder, a clip on each',
              rig(A)['input'] >= 0 and len(got) == 2 and not of(A, False) and all(len(t['clips']) == 1 for t in got), got)
    folder = st().get('bandFolder', 0)
    check('a band take makes the folder, with the drummer\'s tracks in it', folder != 0 and len(mine(True)) == 2 and not mine(False), (folder, mine()))
    everyone = len(tracks())

    studio('addTrack', name='Audio', kind='audio', source='wet', wait=0.4)
    new = [t for t in tracks() if t['name'] == 'Audio']
    check('an empty track is added outside the folder', len(new) == 1 and new[0]['parent'] == 0, new)

    studio('arm', member=lr.DRUMS, on=True, wait=0.5)
    out = mine(False)
    check('adding the drummer in the Studio makes tracks of their own, outside the folder', len(out) == 2 and all(t['parent'] == 0 for t in out), mine())
    check('those are the armed ones; the folder\'s are not', all(t['armed'] for t in out) and not any(t['armed'] for t in mine(True)), mine())
    check('the folder still holds just the band\'s tracks', len([t for t in tracks() if t['parent'] == folder]) == everyone)

    studio('arm', member=lr.DRUMS, on=True, wait=0.5)
    check('adding them again makes nothing more', len(mine()) == 4, mine())

    ids = sorted(t['id'] for t in out)
    band_take()
    check('the next band take leaves the Studio tracks outside', sorted(t['id'] for t in mine(False)) == ids and len(mine(True)) == 2, mine())
    check('and makes no more tracks', len(tracks()) == everyone + 3, [t['name'] for t in tracks()])

    # the kit's device taken away again (and the amp's input): the next band take records nothing onto the tracks they already have in the folder
    def clips(ts): return sum(len(t['clips']) for t in ts)
    rest = lambda: [t for t in tracks() if t['parent'] == folder and t.get('memberId') not in (lr.DRUMS, A)]
    had = (clips(mine(True)), clips(rest()), takes(), len(tracks()))
    had_amp = clips(of(A, True)) if A is not None else 0
    cmd(a='midiInput', id=lr.DRUMS, device='', wait=0.3)
    if A is not None: cmd(a='input', id=A, ch=-1, wait=0.4)
    band_take()
    now = (clips(mine(True)), clips(rest()), takes(), len(tracks()))
    again = now[2] - had[2]   # (1 if there was anyone else to record)
    check('with the kit\'s MIDI device taken away, the next band take puts nothing on the kit\'s tracks in the folder, and arms none of them',
          now[0] == had[0] and now[3] == had[3] and not any(t['armed'] for t in mine(True)), (had, now, mine(True)))
    check('...while the rest of the band is recorded as before', (again == 1 and now[1] > had[1]) or (again == 0 and not rest()), (had, now))
    if A is not None:
        check('with the amp\'s input taken away, that take puts nothing on the amp\'s tracks in the folder, makes none, and arms none of them',
              rig(A)['input'] == -1 and clips(of(A, True)) == had_amp and len(of(A)) == 2 and not any(t['armed'] for t in of(A)), (had_amp, of(A)))
        cmd(a='input', id=A, ch=amp['input'], wait=0.4)
    cmd(a='midiInput', id=lr.DRUMS, device='*', wait=0.3)

    # deleting the folder takes its tracks and the band's takes with it, and nothing else; one undo puts it all back
    before = (len(tracks()), takes())
    studio('removeFolder', track=folder, wait=0.6)
    check('deleting the folder takes its tracks with it', st().get('bandFolder', 0) == 0 and len(tracks()) == 3 and not any(t['kind'] == 'folder' for t in st()['tracks']), [t['name'] for t in st()['tracks']])
    check('the tracks outside it stay', sorted(t['id'] for t in mine()) == ids, mine())
    check('the band\'s takes go from the list', before[1] == 2 + without + again and takes() == 0, (before, takes()))
    studio('undo', wait=0.6)
    check('one undo puts the folder, its tracks and the takes back', st().get('bandFolder', 0) == folder and (len(tracks()), takes()) == before, (len(tracks()), takes()))
    studio('removeFolder', track=ids[0], wait=0.4)
    check('a track is not a folder: nothing is deleted', len(tracks()) == before[0])
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
