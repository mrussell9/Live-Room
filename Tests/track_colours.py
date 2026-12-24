# Studio: colour coding. Tracks are coloured by instrument (read from the track's name, else what its player plays),
# by player, or each by its own colour, in a colour scheme chosen in the Studio's settings; the choice is kept when
# Live Room is started again. Nothing is played. Run: python3 Tests/track_colours.py [folder for pictures]
import lr, sys, os, time
from lr import *
SHOTS = sys.argv[1] if len(sys.argv) > 1 else None
if SHOTS: os.environ['LIVEROOM_STUDIO_TEST'] = SHOTS
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def colours(): return {t['name']: t['colour'] for t in get('/state')['studio']['tracks']}
def run(script):
    if not SHOTS: return
    done = SHOTS + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(SHOTS + '/run.txt', 'w').write(script)
    for _ in range(100):
        if os.path.exists(done): break
        time.sleep(0.1)

DRUM, GUITAR, BASS, KEYS, VOCALS, OTHER = range(6)
LIVEROOM = ['e8d24a', 'f7a64f', '4fd3d9', 'b58cf2', '5fd38d', '8a94a6', 'f28cc8', 'c9a36b']
BOLD = ['e53e3e', 'f6921e', '2f7fe6', '9b51e0', '27ae60', '7f8794', '00b8c4', 'f2c81d']
NAMES = { 'Lead Guitar': GUITAR, 'Electric (dry)': GUITAR, 'Gtr 2': GUITAR, 'Bass': BASS, 'Bass DI': BASS, 'Bass drum': DRUM,
          'Snare top': DRUM, 'Hi-hat': DRUM, 'Lead vocals': VOCALS, 'Vox double': VOCALS, 'Piano': KEYS, 'That thing': OTHER }

made_up_band(); start(); quiet_band()
try:
    for name in NAMES: studio('addTrack', name=name, kind='audio', source='wet', wait=0.15)
    studio('addTrack', name='Take 3', kind='audio', source='wet', member=lr.DRUMS, wait=0.15)
    studio('addTrack', name='Take 3 again', kind='audio', source='dry', member=lr.DRUMS, wait=0.3)

    studio('colours', by=0, scheme=0, wait=0.3); c = colours()
    wrong = {n: c[n] for n, i in NAMES.items() if c[n] != LIVEROOM[i]}
    check('by instrument: each track takes the colour its name speaks of', not wrong, wrong)
    check('a name that says nothing takes what its player plays', c['Take 3'] == LIVEROOM[DRUM] == c['Take 3 again'], c)
    studio('set', track=next(t['id'] for t in get('/state')['studio']['tracks'] if t['name'] == 'That thing'), name='name', value='Organ', wait=0.3)
    check('renaming a track changes its colour', colours()['Organ'] == LIVEROOM[KEYS], colours())
    run('do tab studio\nwait 500\ndo fit\nwait 300\nshot %s/by-instrument.png\ndo settings\nwait 300\nshot %s/settings.png\nkey escape\n' % (SHOTS, SHOTS))

    studio('colours', by=0, scheme=1, wait=0.3); c = colours()
    check('another scheme changes every colour', c['Bass'] == BOLD[BASS] and c['Lead vocals'] == BOLD[VOCALS] and c['Take 3'] == BOLD[DRUM], c)
    run('wait 300\nshot %s/bold.png\n' % SHOTS)

    studio('colours', by=1, scheme=0, wait=0.3); c = colours()
    check('by player: a player\'s tracks share one colour', c['Take 3'] == c['Take 3 again'] == LIVEROOM[0], c)
    check('and a track of no one is neutral', c['Bass'] == LIVEROOM[OTHER] == c['Lead Guitar'], c)

    studio('colours', by=2, scheme=0, wait=0.3); c = colours()
    check('each track\'s own: the colours tracks were given, not the scheme\'s', len(set(c.values())) > 4 and c['Take 3'] == c['Take 3 again'], c)

    studio('colours', by=0, scheme=3, wait=0.3); want = colours()
    check('saved', saved()); time.sleep(3.0); stop(); start()
    for _ in range(40):   # (the song opens a moment after the copy starts)
        if colours(): break
        time.sleep(0.25)
    check('the choice is kept when Live Room starts again', colours() == want, (want, colours()))
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
