# A player's real plugin inside Live Room's window (Source/PluginScreen.h; the screen around it is PlayerScreen,
# Tests/stage_screen.py). A silent test copy with its own data folder and a band made here: two guitars (Tone King,
# Nolly), a bass (Darkglass), drums (Superior Drummer 3) and a third guitar (Tone King), so that five plugins want
# the two kept views. Never the real app, no input, nothing heard.
#   python3 Tests/plugin_screen.py [--out folder] [--only a,b,...]
#     parts: show,players,sizes,cover,back,kept,window,change (run unless --only), and, only when named: keys (keys put
#     into the copy's own event queue for its window, which is not brought to the front; a take that R starts is
#     stopped at once; Command shortcuts cannot be sent this way and are not checked), pictry (the stand-in picture
#     asked for 126 times, against the older way through a PNG), settings (gone with revision T)
#   Pictures go to build-art/handoff/plugin-screen-native (they show makers' names: kept out of git).
# The plugins keep the size of their own window in files every program shares: they are compared before and after.
import glob, json, os, subprocess, sys, time, urllib.request, urllib.error
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

def option(name, default):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default
OUT = option('--out', lr.REPO + '/build-art/handoff/plugin-screen-native')
ALL = ['show', 'players', 'sizes', 'cover', 'back', 'kept', 'window', 'change']   # ('settings', Player settings beside the plugin, went with revision T: only when named)
PARTS = option('--only', ','.join(ALL)).split(',')
DRIVE = lr.WORK + '/drive-pluginscreen'
HOME = os.path.expanduser('~')
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
TK, NO, DG, SD = 'Tone King Imperial MKII X', 'Archetype Nolly X', 'Darkglass Ultimate', 'Superior Drummer 3'
BAND = [('Guitar', TK), ('Guitar', NO), ('Bass', DG), ('Drums', SD), ('Guitar', TK)]

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()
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
def plug(): return screen()['plugin']
def words(w, wait=300): return do('screen plugin ' + w, wait)
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def settle(n=240):
    for _ in range(n):
        time.sleep(0.5)
        try:
            if all(not r.get('loading') for r in rigs().values()): return
        except Exception: pass
def live(wanted=True, seconds=6.0):
    """waits until the plugin's own view is in the window (or out of it), and gives what the place says then"""
    end = time.time() + seconds
    while True:
        p = plug()
        if bool(p.get('live')) == wanted or time.time() > end: return p
        time.sleep(0.15)
def R(d): return '%dx%d at %d,%d' % (d['w'], d['h'], d['x'], d['y'])
def phone_shot(i):
    try: return urllib.request.urlopen(lr.BASE + '/shot?id=%d' % i, timeout=10).read()
    except urllib.error.HTTPError as e: return e.code
def picture(name, verb='windowshot'):
    f = '%s/%s.png' % (OUT, name); words('%s %s' % (verb, f), 500); return os.path.exists(f) and os.path.getsize(f)
def watched():
    files = glob.glob(HOME + '/Library/Application Support/Neural DSP/*/*.settings') + [HOME + '/Library/Preferences/com.toontrack.superior3.plist', HOME + '/Library/Preferences/com.toontrack.common.plist', HOME + '/Library/Application Support/Toontrack/Superior3/DefaultProject']   # (not BoxState: Superior Drummer writes it when a copy is unloaded; left alone and reported, 2026-12-11)
    return {f: open(f, 'rb').read() for f in files if os.path.exists(f)}
def alive(pid): return subprocess.run(['ps', '-o', 'stat=', '-p', str(pid)], capture_output=True, text=True).stdout.strip()[:1] not in ('', 'Z')
def locked(): return '<true/>' in subprocess.run('ioreg -n Root -d1 -a | grep -A1 CGSSessionScreenIsLocked', shell=True, capture_output=True, text=True).stdout
def centred(p):
    b, a = p['bounds'], p['area']
    return abs((b['x'] * 2 + b['w']) - a['w']) <= 1 and (abs((b['y'] * 2 + b['h']) - a['h']) <= 1 or b['y'] == 0)

os.makedirs(OUT, exist_ok=True)
files_before = watched()
box_before = open(HOME + '/Library/Application Support/Toontrack/Superior3/BoxState', 'rb').read() if os.path.exists(HOME + '/Library/Application Support/Toontrack/Superior3/BoxState') else None
f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
lr.fixture_band(f, real_plugins=True)
import shutil
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ.pop('LIVEROOM_EMBED_TRIAL', None); os.environ.pop('LIVEROOM_PLUGIN_PLACEHOLDER', None)
pid = lr.start(wait_for_kit=False); time.sleep(2)
# What else ran on the Mac meanwhile: another test copy or a build makes this copy's sound figures worthless.
import threading
seen_others, watching = set(), [True]
def watch_others():
    while watching[0]:
        out = subprocess.run('ps -axo pid,command | grep -v grep | grep -E "build-drums/LiveRoom_artefacts|ninja|/clang|Blender"', shell=True, capture_output=True, text=True).stdout
        for l in out.splitlines():
            if l.split()[0] != str(pid): seen_others.add('another test copy' if 'LiveRoom_artefacts' in l else 'a build' if ('ninja' in l or 'clang' in l) else 'Blender')
        time.sleep(2)
threading.Thread(target=watch_others, daemon=True).start()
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
    settle()
    G1, G2, B, D, G3 = ids
    check('the band: five players, each with a plugin running', all(r.get('plugin') and not r.get('error') for r in rigs().values()) and len(rigs()) == 5, {i: r.get('plugin') for i, r in rigs().items()})
    run('do tab stage', 'size 1440 900', 'wait 600')
    say('the Mac is at its lock screen: %s. The copy is silent and has no inputs.' % locked())
    check('the live room: no plugin anywhere in the window', not screen()['visible'] and phone_shot(G1) == 404)

    if 'show' in PARTS:
        say('\n== a player opened: the real plugin under the header')
        do('activate %d' % G1, 200); p = live()
        s = screen()
        check('Tone King\'s own view is in the window, at rest, nothing covering it', p['live'] and p['state'] == 'ready' and p['atRest'] and p['covers'] == '' and p['hostShowing'], p)
        check('...the view of its own lies exactly over the plugin\'s place (%s in the window)' % R(p['inWindow']), p['host'] == p['inWindow'] and p['inWindow']['w'] == s['body']['w'] and p['inWindow']['h'] == s['body']['h'], (p['host'], p['inWindow'], s['body']))
        check('...asked for the area, it took %s of %dx%d: its shape kept, as tall as the area, centred' % (R(p['bounds']), p['area']['w'], p['area']['h']),
              p['bounds']['h'] == p['area']['h'] and abs(p['bounds']['w'] / p['bounds']['h'] - 1024 / 782) < 0.01 and centred(p) and p['wholeFits'] and p['scale'] == 1, p['bounds'])
        say('        made in %.0f ms, shown %.0f ms after being asked' % (p['makeMs'], p['showMs']))
        time.sleep(1.0); jpg = phone_shot(G1)
        check('...a phone\'s picture of it comes from where it stands (%s bytes)' % (len(jpg) if isinstance(jpg, bytes) else jpg), isinstance(jpg, bytes) and len(jpg) > 30000)
        check('...the screen says plugin, with no words over it', s['state'] == 'plugin', s['state'])
        picture('01-toneking-1440x900'); picture('01-toneking-area', 'shot')

    if 'settings' in PARTS:
        say('\n== Player settings opens beside it')
        do('activate %d' % G1, 200); live()
        do('screen press settings', 100); p0 = plug(); p = live(seconds=4)
        check('while its place changes the picture stands in, then the plugin is fitted once (%s in %dx%d)' % (R(p['bounds']), p['area']['w'], p['area']['h']),
              p['live'] and p['area']['w'] == 1140 and centred(p) and p['host'] == p['inWindow'], (p0.get('live'), p['bounds'], p['area']))
        picture('02-toneking-settings-1440x900')
        do('screen press settings', 100); p = live(seconds=4)
        check('...closed again: the whole width, fitted and centred', p['live'] and p['area']['w'] == 1440 and centred(p), (p['bounds'], p['area']))

    if 'players' in PARTS:
        say('\n== player to player')
        for name, i in (('Nolly', G2), ('Darkglass', B), ('Superior Drummer', D)):
            do('activate %d' % i, 100); p0 = plug(); p = live()
            check('%s: its own view is in the window (%s), kept %d' % (name, R(p['bounds']), len(p['kept'])), p['live'] and p['member'] == i and p['atRest'], p)
            say('        made in %.0f ms, shown %.0f ms after being asked; whole: %s; the picture before it: %s' % (p['makeMs'], p['showMs'], p['wholeFits'], p0['state']))
            time.sleep(1.2); picture('03-%s-1440x900' % name.split()[0].lower())
        p = plug(); b = p['bounds']
        # (the sidebar stands beside the plugin since U, 2026-12-11: at 1440 the place is 1120 wide, so Superior Drummer's
        #  1190 is cut off at the right as well as below, and scrolls)
        check('Superior Drummer stands at its own size, top left in view, cut off below and at the right: wholeFits false, scale 1 (%s in %dx%d)' % (R(b), p['area']['w'], p['area']['h']),
              not p['wholeFits'] and p['scale'] == 1 and b['y'] == 0 and b['h'] == p['area']['h'] and b['w'] == min(1190, p['area']['w']), (b, p['kept']))
        pics = {x['member']: x['pixels'] for x in plug()['pictures']}
        log = plug().get('pictureLog') or ''
        say('        pictures asked for: %s' % log)
        blankAwake = [e for e in log.split('; ') if ' blank' in e and 'asleep' not in e]
        check('each plugin left behind has its picture kept for the next visit (none comes back blank while the display is awake)', not blankAwake and (all(i in pics for i in (G1, G2, B)) or 'asleep' in log), (pics, blankAwake))
        check('...and no kept picture is blank, at half its size either', not any(x.get('blank') for x in plug()['pictures']), plug()['pictures'])
        do('activate %d' % G1, 100); p0 = plug(); p = live()
        check('back to Tone King: its picture at once (%s), then its view, made again since only two are kept (%.0f ms; made %d in all)' % (p0['state'], p['showMs'], p['made']), p0['state'] == 'ready' and p['live'] and p['makeMs'] > 0, (p0['state'], p['makeMs'], p['made']))

    if 'sizes' in PARTS:
        say('\n== the window made smaller and larger')
        do('activate %d' % G1, 200); live()
        run('size 1240 660', 'wait 200'); p = live(seconds=4)
        check('1240 x 660: Tone King fitted to %dx%d (%s)' % (p['area']['w'], p['area']['h'], R(p['bounds'])), p['live'] and p['bounds']['h'] == p['area']['h'] and centred(p) and p['host'] == p['inWindow'], (p['bounds'], p['area']))
        picture('04-toneking-1240x660')
        do('activate %d' % D, 200); p = live()
        check('...Superior Drummer: cut off at %s of 1190x805' % R(p['bounds']), p['live'] and not p['wholeFits'], p['bounds'])
        picture('04-sd3-1240x660')
        run('size 1920 1080', 'wait 200'); p = live(seconds=4)
        check('1920 x 1080: Superior Drummer whole, at its own size, centred (%s in %dx%d)' % (R(p['bounds']), p['area']['w'], p['area']['h']), p['live'] and p['wholeFits'] and (p['bounds']['w'], p['bounds']['h']) == (1190, 805) and centred(p), (p['bounds'], p['area']))
        picture('04-sd3-1920x1080')
        run('size 1440 900', 'wait 200'); live(seconds=4)

    if 'cover' in PARTS:
        say('\n== covered')
        do('activate %d' % G1, 200); live()
        words('cover test', 100); p = plug()
        check('covered: the view is out of the window in the same call, its picture stands where it stood', not p['live'] and not p['hostShowing'] and p['covers'] == 'test' and any(x['member'] == G1 for x in p['pictures']) and p['bounds']['w'] > 0, p)
        say('        the picture took %.0f ms; pictures kept: %s' % (p['pictureMs'], [(x['member'], x['pixels']) for x in p['pictures']]))
        check('...taking it holds the app for less than a fifth of a second (%s)' % p.get('lastPicture'), p['pictureMs'] < 200, p['pictureMs'])
        picture('05-covered-area', 'shot')
        words('cover other', 100); words('uncover test', 300)
        check('...two reasons: one taken away, still covered', not plug()['live'] and plug()['covers'] == 'other')
        words('uncover other', 100); p = live()
        check('...uncovered: the plugin is back, not made again', p['live'] and p['makeMs'] == 0, p)
        do('remove %d' % G1, 500); p = plug()
        check('a question about removing the player: covered by the screen, the picture under it', p['covers'] == 'question' and not p['live'], (p['covers'], p['live']))
        run('shot %s/05-question-over-picture.png' % OUT)
        do('answer 0', 300); p = live()
        check('...Cancel: the plugin is back and the player still there', p['live'] and G1 in rigs())
        check('the net was never needed', p['netCovers'] == 0, p['netCovers'])

    if 'back' in PARTS:
        say('\n== back to the live room, and in again')
        do('activate %d' % G2, 200); live()
        run('do stagetab key escape', 'wait 600', 'do stagetab key escape', 'wait 900'); d = dump(); p = d['screen']['plugin']   # (the plugin, then the gear: one level each, U2)
        check('the live room: no plugin view in the window, nobody shown, the views kept hidden (%d)' % len(p['kept']), not d['screen']['visible'] and not p['live'] and not p['hostShowing'] and p['member'] == 0 and all(not k['visible'] for k in p['kept']), p)
        check('...a phone finds no plugin showing', phone_shot(G2) == 404)
        do('activate %d' % G2, 60); p0 = plug(); p = live()
        check('in again: the picture slides in (%s, not live), then the kept view (%.0f ms, not made again)' % (p0['state'], p['showMs']), p0['state'] == 'ready' and p['live'] and p['makeMs'] == 0, (p0['live'], p['makeMs']))
        run('do tab mixer', 'wait 500'); gone = phone_shot(G2)   # (asking the Stage for its state would bring the Stage back: a phone's picture says whether the view shows)
        check('another tab: the plugin\'s view is out of the window', gone == 404, gone if not isinstance(gone, bytes) else len(gone))
        run('do tab stage', 'wait 300'); p = live()
        check('...and back on the Stage it returns', p['live'], p)

    if 'kept' in PARTS:
        say('\n== five plugins, two kept')
        def memory():   # (the copy's memory as Activity Monitor counts it, and what it has resident)
            t = subprocess.run(['top', '-l', '1', '-pid', str(pid), '-stats', 'mem'], capture_output=True, text=True).stdout.strip().split('\n')[-1].strip()
            return '%s (resident %d MB)' % (t, int(subprocess.run(['ps', '-o', 'rss=', '-p', str(pid)], capture_output=True, text=True).stdout or 0) // 1024)
        say('        memory before, with %d views made: %s' % (len(plug()['kept']), memory()))
        most = 0
        for i in (G1, G2, B, D, G3, G1, D, G3):
            do('activate %d' % i, 100); p = live(); most = max(most, len(p['kept']))
            say('        %-26s shown in %4.0f ms (made %4.0f ms); kept %s; memory %s' % (rigs()[i]['plugin'], p['showMs'], p['makeMs'], [k['member'] for k in p['kept']], memory()))
        p = plug()
        check('never more than two views kept (the one shown and the one before it), the one used longest ago let go (made %d, let go %d)' % (p['made'], p['letGo']), most == 2 and p['letGo'] >= 1 and all(k['alive'] for k in p['kept']), (most, p['kept']))
        check('only the shown one is visible', [k['member'] for k in p['kept'] if k['visible']] == [p['member']], p['kept'])

    if 'window' in PARTS:
        say('\n== its own window, there and back')
        do('activate %d' % G1, 200); live()
        lr.cmd(a='window', id=G1, wait=0.8); p = plug()
        check('a phone asking for the window while the plugin shows on the Stage changes nothing', p['live'] and not lr.get('/values?id=%d' % G1)['windowOpen'], (p['live'], screen()['state']))
        do('screen press window', 1500); s = screen(); p = s['plugin']
        check('Own window: the view leaves the Stage, the screen says where it is', s['state'] == 'ownWindow' and not p['live'] and not p['hostShowing'] and all(k['member'] != G1 for k in p['kept']) and lr.get('/values?id=%d' % G1)['windowOpen'], (s['state'], p['kept']))
        jpg = phone_shot(G1); check('...a phone\'s picture comes from the own window', isinstance(jpg, bytes) and len(jpg) > 30000)
        do('screen press second', 300); p = live()
        check('Show it here: the window closes and the plugin is back on the Stage, fitted', p['live'] and screen()['state'] == 'plugin' and p['bounds']['h'] == p['area']['h'] and not lr.get('/values?id=%d' % G1)['windowOpen'], p['bounds'])
        do('activate %d' % D, 200); live(); do('screen press window', 1500); do('screen press second', 300); p = live()
        check('the same for Superior Drummer', p['live'] and p['member'] == D, p)

    if 'change' in PARTS:
        say('\n== the plugin changed, and the player removed, while it shows')
        do('activate %d' % G3, 200); live()
        lr.cmd(a='plugin', id=G3, name=NO, wait=0.5); settle(); time.sleep(0.5); p = live()
        check('another plugin chosen from a phone: the old view went first, the new one shows', alive(pid) and p['live'] and rigs()[G3]['plugin'] == NO and abs(p['bounds']['w'] / p['bounds']['h'] - 1024 / 782) < 0.01, (rigs()[G3]['plugin'], p['bounds']))
        lr.cmd(a='plugin', id=G3, name='', wait=0.8); s = screen()
        check('No plugin: the view is gone and the screen shows the player without one', alive(pid) and not s['plugin']['live'] and s['state'] in ('noPlugin', 'plain'), s['state'])   # ('plain' before revision T)
        do('activate %d' % B, 200); live()
        do('remove %d' % B, 400); do('answer 1', 900)
        check('the player removed while their plugin shows: the copy lives, no view left for them', alive(pid) and B not in rigs() and all(k['member'] != B for k in plug()['kept']), plug()['kept'])

    if 'pictry' in PARTS:   # (only when named: is a blank picture of a plugin's view a moment's thing, or lasting?)
        import io, contextlib
        def tries(n, gap, how='newfirst', label='x'):
            out = []
            for _ in range(n):
                buf = io.StringIO()
                with contextlib.redirect_stdout(buf): words('pictry %s %s' % (how, OUT + '/pictry-%s.png' % label if len(out) == 0 else ''), 0)
                out.append(buf.getvalue().strip().replace('driver: pictry: ', '')); time.sleep(gap)
            return out
        say('\n== pictures asked of a plugin\'s view, again and again')
        for name, i in (('Tone King', G1), ('Nolly (made now)', G2), ('Darkglass (made now)', B), ('Nolly (kept)', G2), ('Tone King (kept)', G1), ('Darkglass (kept)', B)):
            do('activate %d' % i, 100); live()
            say('        %s, from the moment it shows, every 0.15 s:' % name)
            got = tries(4, 0.15, 'newfirst', name.split()[0].lower()) + tries(3, 0.15, 'wholefirst', name.split()[0].lower() + '-b')
            for t in got: say('            ' + t)
            check('%s: none of %d pictures taken the new way is blank' % (name, 3 * len(got)), not any('new blank' in t or 'new again blank' in t or 'new after it blank' in t for t in got))

    if 'keys' in PARTS:
        # The keys are put into the copy's own event queue, addressed to its window, and the keyboard is put into the
        # plugin's view as a click does: the copy is not brought to the front (somebody may be working at the Mac).
        say('\n== keys (sent to the copy\'s own window, which is not brought to the front; Mac locked: %s)' % locked())
        def keyboard(): return plug()['keyboard']
        def playing(): return lr.get('/state')['studio']['playing']
        def recording(): st = lr.get('/state')['studio']; return st['recording'] or st['recordingBand']
        do('activate %d' % G1, 200); live()
        tab = lambda: dump()['tab'] if 'tab' in dump() else None
        words('clearkeys', 100); words('key 2 cmd', 700); d = dump()
        say('        Cmd 2 with the keyboard in Live Room: plugin live %s, the screen visible %s' % (d['screen']['plugin']['live'], d['screen'].get('visible')))
        cmdWorksHere = not d['screen']['plugin']['live']
        words('key 1 cmd', 700); live()
        say('        before: %s; Live Room\'s focus: %r' % (keyboard(), plug()['focused']))
        ok = words('keyboard', 300); k = keyboard()
        check('the keyboard is in the plugin, as after a click on it (%s)' % k, ok and k.endswith('plugin'), k)
        words('clearkeys', 100); was = playing()
        words('key space', 500); p = plug()
        asleep = not (lr.get('/state').get('studio') or {}).get('blocks')   # (no audio block yet: the Mac's audio is asleep, and play cannot start)
        if asleep and playing() == was: say('        NOT CHECKED: that play starts. The audio device is not running (the Mac asleep); the key was handed on all the same')
        check('Space, which Tone King has no use for, comes up and is handed on: play starts', 'spacebar' in p['keysHandedOn'] and (playing() != was or asleep), (p['keysHandedOn'], p['keysDropped'], playing()))
        words('key space', 500); check('...and again: it stops', playing() == was)
        say('        the keyboard after Space: %s' % keyboard())
        words('keyboard', 200); words('key backspace', 500); p = plug()
        check('Backspace is dropped: nothing asked, the player still there', 'backspace' in p['keysDropped'] and p['covers'] == '' and G1 in rigs() and p['live'], (p['keysDropped'], p['covers']))
        for name in ('return', 'm', 'left'):
            words('key ' + name, 300); p = plug(); say('        after %-6s handed on [%s], dropped [%s], keyboard: %s' % (name + ':', p['keysHandedOn'], p['keysDropped'], p['keyboard']))
        check('Return, M and an arrow are dropped too', not rigs()[G1]['muted'] and p['member'] == G1 and len(p['keysDropped'].split(',')) >= 4, p['keysDropped'])
        words('key k', 400); p = plug(); say('        K handed on: %s' % p['keysHandedOn'])
        words('key k', 400)
        words('key r', 700); rec = recording(); st = lr.get('/state')['studio']
        say('        after R: %s; the screen: %s' % ({k: v for k, v in st.items() if isinstance(v, (bool, str, int)) and v not in (False, '', 0)}, {k: v for k, v in dump()['screen'].items() if k != 'plugin'}))
        lr.cmd(a='bandStop', tag=9, wait=1.0)
        check('R is handed on to Record take, which starts a take (stopped at once) or says why it cannot (a copy without inputs; a Mac whose audio is asleep)',
              'R' in plug()['keysHandedOn'].upper() and (rec or 'Nothing can be recorded yet' in str(st.get('notice')) or 'audio device is not running' in str(st.get('notice'))), (rec, plug()['keysHandedOn'], st.get('notice')))
        words('keyboard', 200); words('clearkeys', 100); words('key 2 cmd', 700); d = dump()
        say('        after Cmd 2: handed on %r, dropped %r, live %s, showing %s' % (d['screen']['plugin']['keysHandedOn'], d['screen']['plugin']['keysDropped'], d['screen']['plugin']['live'], d['screen']['plugin']['showing']))
        if cmdWorksHere:
            check('Cmd 2 goes to the Mixes tab; the plugin\'s view leaves and the keyboard is Live Room\'s again (%s)' % d['screen']['plugin']['keyboard'], not d['screen']['plugin']['live'] and d['screen']['plugin']['keyboard'].endswith('live room'), d['screen']['plugin']['keyboard'])
            words('key 1 cmd', 700); p = live(); check('...Cmd 1: back on the Stage with the plugin', p['live'])
            # Cmd Z, of which the Stage has one of its own (it takes back the last move or picture), with the keyboard
            # in the plugin: the main window may not act on it before the plugin has had it (MainComponent::keyPressed
            # answers no while a plugin has the keyboard), and the menu bar gets it once at most. Two picture steps
            # are made first: if Live Room acted on the key twice, both would be gone.
            def engine(*lines):
                f = DRIVE + '/places.json'
                if os.path.exists(f): os.remove(f)
                run(*(['do engine ' + l for l in lines] + ['do engine places ' + f])); return json.load(open(f))
            first = engine()['pictures'][str(G1)]; others = [m for m in (0, 1, 2, 3) if m != first]; steps = []
            for m in others:
                if len(steps) < 2 and engine('picture %d %d' % (G1, m))['lastMove'] == 'changed': steps.append(m)
            if len(steps) == 2:
                do('activate %d' % G1, 200); live(); words('keyboard', 300); k = keyboard(); words('clearkeys', 100)
                words('key z cmd', 800); e = engine(); p = plug(); now = e['pictures'][str(G1)]
                say('        Cmd Z with the keyboard in the plugin (%s): the guitar\'s picture %d, then %d, then %d, now %d; Undo is %r; the host component handed on %r and dropped %r'
                    % (k, first, steps[0], steps[1], now, e['undoName'], p['keysHandedOn'], p['keysDropped']))
                check('Cmd Z with the keyboard in a plugin is acted on by Live Room once at most (the picture is the last one, or the one before if the plugin left the key to the menu bar; never the first), and the host component neither hands it on nor swallows it',
                      k.endswith('plugin') and now in (steps[1], steps[0]) and p['keysHandedOn'] == '' and p['keysDropped'] == '', (k, now, steps, p['keysHandedOn'], p['keysDropped']))
                say('        %s' % ('Tone King took Cmd Z itself, or nobody did: Live Room\'s picture step is still there' if now == steps[1] else 'Tone King left Cmd Z alone and the menu bar\'s Undo took back one picture step'))
                do('select none', 400); do('activate %d' % G1, 200); live()
            else:
                say('        NOT CHECKED: Cmd Z with the keyboard in a plugin (two picture steps could not be made: %s)' % steps)
        else:
            say('        NOT CHECKED: Command shortcuts with the keyboard in a plugin (Cmd 2 to another tab, Cmd Z once at most). A Command key sent this way reaches the app only while the copy is the app in front (not when the Mac is locked, and not behind another app: this test never brings its copy to the front by itself); run this part with the copy in front, and press Cmd 2 and Cmd Z by hand with a plugin clicked.')
        words('keyboard', 200); words('key escape', 600); words('key escape', 900); d = dump(); k = d['screen']['plugin']['keyboard']
        check('Escape, which Tone King leaves alone, goes back to the live room; the keyboard is Live Room\'s (%s)' % k, not d['screen']['visible'] and k.endswith('live room'), (d['screen']['visible'], k))
        # (each of the two is a check only if the keyboard really was in the plugin just before)
        # (the view may leave for a moment after it first shows, while its place settles: asked again until it has the keyboard)
        do('activate %d' % G1, 200)
        for _ in range(4):
            p1 = live(); time.sleep(0.4); p1 = live(); into = words('keyboard', 200); k1 = keyboard()
            if into and k1.endswith('plugin'): break
        do('activate %d' % G2, 200); p = live()
        check('player to player with the keyboard in the plugin (%s): it is given back before the view is hidden (%s)' % (k1, p['keyboard']),
              bool(p1['live']) and into and k1.endswith('plugin') and p['keyboard'].endswith('live room'), (p1['live'], p1['state'] if 'state' in p1 else '', into, k1, p['keyboard']))
        into = words('keyboard', 200); k1 = keyboard(); words('cover test', 200); k = keyboard(); words('uncover test', 200); live()
        check('...and before it is covered (%s, then %s)' % (k1, k), into and k1.endswith('plugin') and k.endswith('live room'), (into, k1, k))

    run('do stagetab select none', 'wait 600')
    check('the copy is alive at the end', alive(pid))
    watching[0] = False; st = lr.get('/state')['studio']
    say('        sound while this ran (muted, the Mac\'s own speakers): %s blocks, %s late, slowest %.1f ms, mean %.2f ms; device underruns %s. Meanwhile on the Mac: %s'
        % (st.get('blocks'), st.get('lateBlocks'), (st.get('slowestBlockMicros') or 0) / 1000.0, (st.get('blockMicros') or 0) / 1000.0 / max(1, st.get('blocks') or 1), st.get('deviceXruns'), ', '.join(sorted(seen_others)) or 'nothing else seen'))
    if not seen_others: check('no late block while nothing else ran', (st.get('lateBlocks') or 0) == 0, st.get('lateBlocks'))
finally:
    lr.stop()

time.sleep(1.0)
after = watched()
BOXFILE = HOME + '/Library/Application Support/Toontrack/Superior3/BoxState'
if os.path.exists(BOXFILE) and open(BOXFILE, 'rb').read() != box_before: say('        BoxState (reported only): written by Superior Drummer during this run, %d bytes' % os.path.getsize(BOXFILE))
changed = [f.replace(HOME, '~') for f in files_before if after.get(f) != files_before[f]]
check('the plugins\' own settings files are as they were (%d files)' % len(files_before), not changed, changed)
print('\nall passed' if not fails else '\n%d FAILED:\n  %s' % (len(fails), '\n  '.join(fails)))
sys.exit(1 if fails else 0)
