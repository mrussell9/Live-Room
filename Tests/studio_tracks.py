# Studio: deleting a folder deletes what is in it (see the end). A track added in the Studio never goes into "Full Band Live Takes". The band's own tracks live in that folder;
# arming a player in the Studio makes (and arms) tracks of their own outside it, and the next band take leaves those
# where they are. No hits are played; everyone is muted. Run: python3 Tests/studio_tracks.py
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

    # deleting the folder takes its tracks and the band's takes with it, and nothing else; one undo puts it all back
    def takes(): return len(get('/state')['band']['takes'])
    before = (len(tracks()), takes())
    studio('removeFolder', track=folder, wait=0.6)
    check('deleting the folder takes its tracks with it', st().get('bandFolder', 0) == 0 and len(tracks()) == 3 and not any(t['kind'] == 'folder' for t in st()['tracks']), [t['name'] for t in st()['tracks']])
    check('the tracks outside it stay', sorted(t['id'] for t in mine()) == ids, mine())
    check('the band\'s takes go from the list', before[1] == 2 and takes() == 0, (before, takes()))
    studio('undo', wait=0.6)
    check('one undo puts the folder, its tracks and the takes back', st().get('bandFolder', 0) == folder and (len(tracks()), takes()) == before, (len(tracks()), takes()))
    studio('removeFolder', track=ids[0], wait=0.4)
    check('a track is not a folder: nothing is deleted', len(tracks()) == before[0])
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
