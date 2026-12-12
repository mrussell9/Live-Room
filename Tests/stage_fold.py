# The gear sidebar folded beside a plugin that does not fit beside it (Design/03-stage.md U3; PlayerScreen.h):
# Superior Drummer (1190 wide, not resizable) at 1440 x 900, the owner's MacBook Air. Every Neural DSP plugin keeps
# the sidebar beside it; nothing folds on a larger screen. A silent test copy with its own data folder and real
# plugins (the same way as Tests/plugin_screen.py): never the real app, no input, nothing heard.
#   python3 Tests/stage_fold.py
#   Pictures go to build-art/handoff/fold (they show makers' names: kept out of git).
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

OUT = lr.REPO + '/build-art/handoff/fold'
DRIVE = lr.WORK + '/drive-fold'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
BAND = [('Guitar', 'Tone King Imperial MKII X'), ('Guitar', 'Archetype Nolly X'), ('Bass', 'Darkglass Ultimate'), ('Drums', 'Superior Drummer 3')]

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def run(*lines, timeout=120):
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
def do(line, wait=400): return run('do stagetab ' + line, 'wait %d' % wait)
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))
def screen(): return dump()['screen']
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def live(seconds=8.0):
    end = time.time() + seconds
    while True:
        s = screen()
        if (s['plugin'].get('live') and s['plugin'].get('atRest')) or time.time() > end: return s
        time.sleep(0.2)
def picture(name):
    time.sleep(1.0); f = '%s/%s.png' % (OUT, name); do('screen plugin windowshot %s' % f, 500); return f
def R(d): return '%dx%d at %d,%d' % (d['w'], d['h'], d['x'], d['y']) if d else '-'

os.makedirs(OUT, exist_ok=True)
f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
lr.fixture_band(f)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ.pop('LIVEROOM_EMBED_TRIAL', None); os.environ.pop('LIVEROOM_PLUGIN_PLACEHOLDER', None)
pid = lr.start(wait_for_kit=False); time.sleep(2)
try:
    ids = []
    for kind, plugin in BAND:
        had = set(rigs())
        lr.cmd(a='addMember', type=kind, wait=0.3)
        for _ in range(40):
            new = [i for i in rigs() if i not in had]
            if new: break
            time.sleep(0.25)
        lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); lr.cmd(a='input', id=new[0], ch=-1, wait=0.2); ids.append(new[0])
    for _ in range(240):
        time.sleep(0.5)
        if all(not r.get('loading') for r in rigs().values()): break
    G1, G2, B, D = ids
    check('the band: four players, each with a plugin running', all(r.get('plugin') and not r.get('error') for r in rigs().values()), {i: r.get('plugin') for i, r in rigs().items()})
    run('do tab stage', 'size 1440 900', 'wait 600')

    print('\n== at 1440 x 900, every Neural DSP plugin keeps the sidebar beside it')
    for name, i in (('toneking', G1), ('nolly', G2), ('darkglass', B)):
        do('activate %d' % i, 300); s = live(); p = s['plugin']
        check('%s: the sidebar beside it, not folded (the plugin %s in %dx%d)' % (name, R(p['bounds']), p['area']['w'], p['area']['h']),
              s['view'] == 'sound' and not s['gearFolded'] and s['gearShown'] and s['fold'] is None and p['area']['w'] == 1440 - 320 and p['wholeFits'], (s['gearFolded'], s['gearShown'], p['area']))
        picture('01-%s-beside' % name)

    print('\n== Superior Drummer at 1440 x 900: the sidebar folds, and it fits side to side')
    do('activate %d' % D, 300); s = live(); p = s['plugin']; d = dump()
    check('folded to a strip of 40 at the right, "Mason\'s gear" (%s)' % R(s['fold']), s['gearFolded'] and not s['gearOut'] and not s['gearShown'] and s['fold'] and s['fold']['w'] == 40 and s['fold']['x'] + 40 == 1440 and s['foldName'] == s['back'], (s['gearFolded'], s['fold'], s['foldName']))
    check('...the plugin has the width: %s in %dx%d, nothing of it cut at the right' % (R(p['bounds']), p['area']['w'], p['area']['h']),
          p['area']['w'] == 1400 and p['bounds']['w'] == 1190 and p['bounds']['x'] >= 0 and p['live'], p)
    check('...the help line says why, once: %r' % d['said'], d['said'] == '%s is folded at the right so Superior Drummer 3 fits. Click %s to open it.' % (s['back'], s['back']), d['said'])
    check('...the back button is unchanged', s['back'].endswith("'s gear"), s['back'])
    picture('02-superior-folded')

    do('screen press fold', 600); s = screen(); p = s['plugin']; d = dump()
    check('the strip clicked: the sidebar out over the plugin\'s right side (%s), the plugin covered by its picture, not moved' % R(s['sidebarAt']),
          s['gearOut'] and s['gearShown'] and s['sidebarAt']['x'] + 320 == 1400 and 'gear' in p.get('covers', '') and p['area']['w'] == 1400, (s['gearOut'], s['sidebarAt'], p.get('covers')))
    check('...Mason\'s preset and sound are in it, as beside any plugin', s['gear']['text'] != '' and 'Close Superior Drummer 3' in [it.get('text') for it in s['gear']['items']], [it.get('text') for it in s['gear']['items']][:20])
    picture('03-superior-gear-out')
    do('screen press fold', 600); s = screen()
    check('the strip again folds it, and the plugin is live again', not s['gearOut'] and not s['gearShown'] and 'gear' not in live()['plugin'].get('covers', ''), (s['gearOut'], s['plugin'].get('covers')))
    do('screen press fold', 400); do('screen press shade', 600); s = screen()
    check('a click on the plugin folds it', not s['gearOut'] and not s['gearShown'], s['gearOut'])
    do('screen press fold', 400); do('key escape', 600); s = screen()
    check('Escape folds it, and stays with the plugin', not s['gearOut'] and s['view'] == 'sound', (s['gearOut'], s['view']))
    do('key escape', 800); s = screen()
    check('Escape again: the gear, the sidebar beside the equipment room', s['view'] == 'gear' and s['gearShown'] and not s['gearFolded'], (s['view'], s['gearShown'], s['gearFolded']))
    do('screen gear press open', 300); s = live()
    check('back to the plugin: folded again, not out (nothing remembered)', s['gearFolded'] and not s['gearOut'], (s['gearFolded'], s['gearOut']))

    print('\n== the orange dot on the strip')
    s = screen()   # (the band here has no inputs and no headphones chosen: the drummer has warnings)
    check('with something of the drummer\'s orange, the strip has the dot', s['foldWarns'], s.get('foldWarns'))

    print('\n== a larger screen: nothing folds')
    run('size 1920 1080', 'wait 800'); do('activate %d' % G1, 300); do('activate %d' % D, 300); s = live(); p = s['plugin']
    check('at 1920 x 1080 the sidebar stays beside Superior Drummer (%s in %dx%d)' % (R(p['bounds']), p['area']['w'], p['area']['h']), not s['gearFolded'] and s['gearShown'] and p['area']['w'] == 1600, (s['gearFolded'], p['area']))
    picture('04-superior-1920-beside')
    run('size 1440 900', 'wait 600')
finally:
    lr.stop()

print('\n%d FAILED:' % len(fails) if fails else '\nall passed')
for x in fails: print('  ' + x)
sys.exit(1 if fails else 0)
