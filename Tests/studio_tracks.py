# Studio: deleting a folder deletes what is in it (see the end). A track added in the Studio never goes into "Full Band Live Takes". The band's own tracks live in that folder;
# arming a player in the Studio makes (and arms) tracks of their own outside it, and the next band take leaves those
# where they are. A band take leaves out a kit that no MIDI device plays (no silent tracks for it).
# No hits are played; everyone is muted. Run: python3 Tests/studio_tracks.py
import lr, sys, time
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def st(): return get('/state')['studio']
def tracks(): return [t for t in st()['tracks'] if t['kind'] != 'folder']
def mine(inside=None):
    f = st().get('bandFolder', 0)
    return [t for t in tracks() if t.get('memberId') == lr.DRUMS and (inside is None or (f != 0 and t['parent'] == f) == inside)]
def band_take(seconds=1.5):
    cmd(a='bandRecord', wait=seconds + 1.0); cmd(a='bandStop', wait=2.5)

fresh_band(); start(); quiet_band()
try:
    cmd(a='mute', id=lr.DRUMS, on=True); cmd(a='countIn', bars=0, wait=0.3)

    # the kit has its plugin and no MIDI device chosen (the test band's): nothing plays it, so a band take leaves it out
    def kit(): return next(r for m in get('/state')['members'] for r in m['rig'] if r['id'] == lr.DRUMS)
    def takes(): return len(get('/state')['band']['takes'])
    without = 0
    if kit()['plugin'] and kit()['midiInput'] == '':
        band_take()
        check('a band take with no MIDI device chosen for the kit makes no track for the drummer', not mine(), mine())
        without = takes()   # (1: the rest of the band was recorded; 0: there was nobody else to record, and no take was made)
        print('        the take without the kit: %d take(s), tracks %s' % (without, [t['name'] for t in tracks()]))
        check('...and the rest of the band is one take in the folder, or with nobody else to record nothing is made',
              (without == 1 and st().get('bandFolder', 0) != 0 and len(tracks()) >= 2) or (without == 0 and not tracks()), (without, [t['name'] for t in tracks()]))
        cmd(a='midiInput', id=lr.DRUMS, device='*', wait=0.3)   # (every MIDI device; a test copy listens to no real one)

    band_take()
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

    # the kit's device taken away again: the next band take records nothing onto the tracks the kit already has in the folder
    def clips(ts): return sum(len(t['clips']) for t in ts)
    rest = lambda: [t for t in tracks() if t['parent'] == folder and t.get('memberId') != lr.DRUMS]
    had = (clips(mine(True)), clips(rest()), takes(), len(tracks()))
    cmd(a='midiInput', id=lr.DRUMS, device='', wait=0.3)
    band_take()
    now = (clips(mine(True)), clips(rest()), takes(), len(tracks()))
    again = now[2] - had[2]   # (1 if there was anyone else to record)
    check('with the kit\'s MIDI device taken away, the next band take puts nothing on the kit\'s tracks in the folder, and arms none of them',
          now[0] == had[0] and now[3] == had[3] and not any(t['armed'] for t in mine(True)), (had, now, mine(True)))
    check('...while the rest of the band is recorded as before', (again == 1 and now[1] > had[1]) or (again == 0 and not rest()), (had, now))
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
