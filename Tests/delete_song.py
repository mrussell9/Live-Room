# Delete song... in the Studio's song menu (owner, 2026-12-23: "When the songs in the studio were tabs we had the option
# to delete them. Now that it's a drop-down, we do not seem to."; Studio::deleteSong, SongTabs::askToDelete).
#
#   Three made-up songs, Alpha, Bravo and Charlie, each with a track and saved; the window at 1240 x 660, where the song
#   tabs give way to one drop-down menu (Design/05-studio.md section 2).
#     1. the drop-down offers Delete song... (a picture of it open);
#     2. Delete song... for Bravo (not open), answered Cancel: nothing changes;
#     3. answered Delete: Bravo's folder leaves the songs (in a test copy it goes to <data>/Deleted songs, not the Trash)
#        and its tab goes; Charlie stays open;
#     4. Charlie, the open song: Alpha, the tab beside it, opens in its place;
#     5. Alpha, the last song: a new empty song opens in its place.
#   Pictures of the menu and the questions go to the folder given (default Design/build/delete-song) to be looked at.
#
# A silent test copy with a band of its own; every song is made up here.  python3 Tests/delete_song.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/delete-song'
DRIVE = lr.WORK + '/drive-delete-song'
os.makedirs(SHOTS, exist_ok=True)
failures = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok else '   ' + repr(detail)[:500])); sys.stdout.flush()
    if not ok: failures.append(what)
def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))
def studio(): return lr.get('/state')['studio']
def on_disk(): return sorted(n for n in os.listdir(lr.DATA + '/Projects') if os.path.isfile(lr.DATA + '/Projects/%s/project.xml' % n))
def binned(): return sorted(os.listdir(lr.DATA + '/Deleted songs')) if os.path.isdir(lr.DATA + '/Deleted songs') else []
def shot(name): return SHOTS + '/' + name + '.png'

lr.own_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False, args=('--size', '1240', '660'))
try:
    time.sleep(2)
    lr.studio('new', name='Alpha', wait=1.0)
    for name in ('Bravo', 'Charlie'): lr.studio('newSong', name=name, wait=1.0)
    for name in ('Alpha', 'Bravo', 'Charlie'):
        lr.studio('switchSong', name=name, wait=0.8)
        lr.studio('addTrack', name='Guitar ' + name, kind='audio', wait=0.3)
        lr.studio('save', wait=0.5)
    run('do tab studio', 'size 1240 660', 'wait 800')
    st = studio()
    check('three songs, Charlie open', st['songs'] == ['Alpha', 'Bravo', 'Charlie'] and st['song'] == 'Charlie' and on_disk() == ['Alpha', 'Bravo', 'Charlie'],
          (st['songs'], st['song'], on_disk()))
    d = DRIVE + '/out.json'; run('dump ' + d)
    check('at 1240 x 660 the songs are one drop-down', json.load(open(d))['songs']['compact'], json.load(open(d))['songs'])

    print('== 1. the drop-down')
    check('the drop-down opens (a picture of it)', run('songmenu ' + shot('01-song-menu')) and os.path.exists(shot('01-song-menu')))

    print('== 2. Bravo, Cancel')
    check('the question shows', run('songask Bravo', 'wait 500', 'songanswer Cancel ' + shot('02-ask-bravo'), 'wait 500'))
    st = studio()
    check('Cancel: nothing changes', st['songs'] == ['Alpha', 'Bravo', 'Charlie'] and on_disk() == ['Alpha', 'Bravo', 'Charlie'] and binned() == [],
          (st['songs'], on_disk(), binned()))

    print('== 3. Bravo, Delete')
    run('songask Bravo', 'wait 500', 'songanswer Delete ' + shot('03-ask-bravo'), 'wait 800')
    st = studio()
    check('Bravo is gone from the songs and its tab', st['songs'] == ['Alpha', 'Charlie'] and on_disk() == ['Alpha', 'Charlie'], (st['songs'], on_disk()))
    check('...its folder is in Deleted songs (a test copy\'s Trash), recordings folder and all', binned() == ['Bravo'], binned())
    check('...Charlie is still open, its track there', st['song'] == 'Charlie' and any(t['name'] == 'Guitar Charlie' for t in st['tracks']),
          (st['song'], [t['name'] for t in st['tracks']]))

    print('== 4. Charlie, the open song')
    run('songask', 'wait 500', 'songanswer Delete ' + shot('04-ask-open-song'), 'wait 1200')
    st = studio()
    check('Charlie is deleted; Alpha, the tab beside it, opens', st['song'] == 'Alpha' and st['songs'] == ['Alpha'] and on_disk() == ['Alpha']
          and any(t['name'] == 'Guitar Alpha' for t in st['tracks']), (st['song'], st['songs'], on_disk()))
    check('...Charlie is in Deleted songs', binned() == ['Bravo', 'Charlie'], binned())

    print('== 5. Alpha, the last song')
    run('songask', 'wait 500', 'songanswer Delete ' + shot('05-ask-last-song'), 'wait 1200')
    st = studio()
    check('Alpha is deleted; a new empty song opens', st['song'] == 'Song 1' and st['songs'] == ['Song 1'] and 'Alpha' not in on_disk()
          and not any(t['name'].startswith('Guitar') for t in st['tracks']), (st['song'], st['songs'], on_disk(), [t['name'] for t in st['tracks']]))
    check('...Alpha is in Deleted songs', binned() == ['Alpha', 'Bravo', 'Charlie'], binned())
    check('nothing left for the user to see in the notice', not st.get('notice'), st.get('notice'))
    run('shot ' + shot('06-after'))
finally:
    lr.stop()

print('\n%d failed' % len(failures) if failures else '\nall passed')
print('pictures:', SHOTS)
sys.exit(1 if failures else 0)
