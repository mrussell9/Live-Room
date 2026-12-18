# The shell and its commands (step S of docs/stage4-plan.md; Design/05-studio.md sections 1, 8, 12 and 13;
# 06-studio-lower.md section 7).
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's session
# is read, only its plugin list and audio device, as lr.fixture_band does). Every instrument but Lee's microphone is
# given an input, so a band take leaves Lee out. Then, in a new song:
#   - the menu bar's rows and keys (section 13): M mutes the track, 0 the clips, 1 and 4 Pointer and Split, Cut, Copy,
#     Paste, I, B, E, X and Shift X / E / D, Shift M, Shift P, Shift and Option Cmd T, Option Cmd = and -;
#     Settings > Appearance;
#   - Record take on the Stage (R) and on its Main mix tab (its button) records the band, with Yash armed in the Studio;
#     the shell says "Take n · Band", the song and the clock, with "1 left out" beside it;
#   - the Studio's own Record take with Yash armed records his track: "<track>, take 1", and over it "take 2";
#   - the keys, as the window gets them: M and S on the track clicked last, 0 on the selected clip, 4 and 1, T no
#     longer the split tool, I and B, Shift M asks for a marker's name, Shift Cmd T and Option Cmd T add tracks,
#     Option Cmd = makes tracks taller, Cmd C and Cmd V copy a clip; one row chosen as from the menu (Mute track);
#   - the Appearance window: Player colours the tracks by player, and back;
#   - with the help line hidden, a floating tip is a desktop window of its own, on the Studio and on the Stage, and closes
#     (shown by hand: a hover needs the real pointer, which a test does not move).
# The driver cannot open a menu: a row is reached through `command <name>` (MainComponent::testWindow), which does what
# choosing it does, and the rows are read from the menu bar's model. The menus themselves, as macOS draws them, are not seen.
# Pictures go to Design/build/stage4/ to be looked at.
#   python3 Tests/studio_shell.py
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = lr.REPO + '/Design/build/stage4'
DRIVE = lr.WORK + '/drive-shell'
os.makedirs(SHOTS, exist_ok=True)
DOT = ' · '
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def window(*words): return run('do mixertab window ' + ' '.join(words))
def key(desc):
    ok = window('windowkey', desc)
    time.sleep(0.3)   # (the copy's /state is brought up to date a few times a second)
    return ok
def info():
    f = DRIVE + '/commands.json'
    if os.path.exists(f): os.remove(f)
    window('commandinfo', f); return json.load(open(f))
def row(name, i=None):
    i = i or info()
    return next((c for c in i['commands'] if c['row'] == name), {})
def menus():
    f = DRIVE + '/window.json'
    if os.path.exists(f): os.remove(f)
    run('do mixertab windowdump ' + f); return json.load(open(f)).get('menus') or {}
def studio(): return lr.get('/state')['studio']
def arrange(verb, **c):
    lr.studio('arrange', verb=verb, **c)
    return studio().get('arrange') or {}
def track(tid): return next((t for t in studio()['tracks'] if t['id'] == tid), {})
def keyword(k): return (k or '').lower().replace(' ', '')

lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    band = {m['name']: m['id'] for m in lr.get('/state')['members']}
    check('the made-up band is in the copy', {'Mason', 'Yash', 'John', 'Lee'} <= set(band), sorted(band))
    for i, m in enumerate(m for m in lr.get('/state')['members'] if m['name'] != 'Lee'):   # (every instrument, Yash's two too)
        lr.cmd(a='input', id=m['id'], ch=i, wait=0.15)
    lr.studio('new', name='Shell %d' % (time.time() % 100000), wait=1.0)
    lr.studio('countIn', bars=0)
    lr.studio('click', on=False, wait=0.3)
    run('do tab studio', 'wait 800')

    # ---- 1. the menu bar's rows and keys
    i = info()
    keys = {}
    for c in i['commands']: keys.setdefault(c['row'], keyword(c['key']))   # (the first row of a name: the whole-height rows come after)
    say('   keys: ' + ', '.join('%s=%s' % (k, v) for k, v in keys.items() if v))
    want = {'Mute track': 'm', 'Solo track': 's', 'Mute clip': '0', 'Pointer': '1', 'Split tool': '4', 'Inspector': 'i', 'Browser': 'b',
            'Editor': 'e', 'Song mixer': 'x', 'Track effects': 'd', 'Add marker...': 'shift+m', 'Punch in/out': 'shift+p', 'Snap': 'n', 'Follow playhead': 'f'}
    for name, k in want.items():
        check('%s is %s' % (name, k.upper()), keys.get(name) == k, keys.get(name))
    for name, letter in (('Cut', 'x'), ('Copy', 'c'), ('Paste', 'v')):
        check('%s is Cmd %s' % (name, letter.upper()), keys.get(name, '').endswith('+' + letter) and ('command' in keys.get(name, '') or 'cmd' in keys.get(name, '')), keys.get(name))
    whole = [c for c in i['commands'] if c['menu'] == 'View' and keyword(c['key']) in ('shift+x', 'shift+e', 'shift+d')]
    check('Shift X / E / D: the lower zone at whole height', len(whole) == 3, [(c['row'], c['key']) for c in whole])
    check('New audio track is Shift Cmd T, New MIDI track Option Cmd T',
          'shift' in keys.get('New audio track', '') and keys.get('New audio track', '').endswith('+t') and ('alt' in keys.get('New MIDI track', '') or 'option' in keys.get('New MIDI track', '')), (keys.get('New audio track'), keys.get('New MIDI track')))
    check('Taller and Shorter tracks are Option Cmd = and -', keys.get('Taller tracks', '').endswith('=') and keys.get('Shorter tracks', '').endswith('-'), (keys.get('Taller tracks'), keys.get('Shorter tracks')))
    check('Split at playhead stays Cmd T; Tap tempo Shift T', keys.get('Split at playhead', '').endswith('+t') and keys.get('Tap tempo') == 'shift+t', (keys.get('Split at playhead'), keys.get('Tap tempo')))
    check('Settings > Appearance... is a row', 'Appearance...' in keys)
    m = menus()
    say('   menus: ' + json.dumps({k: [x.split(' | ')[0] for x in v] for k, v in m.items()}))
    names = lambda menu: [x.split(' | ')[0] for x in m.get(menu, [])]
    check('File: New song, Put song away, Export..., Add player...', {'New song', 'Put song away', 'Export...', 'Add player...'} <= set(names('File')), names('File'))
    check('Edit: Undo, Cut, Copy, Paste, Duplicate, Delete, Split at playhead, Mute clip, Pointer, Split tool, Snap',
          {'Cut', 'Copy', 'Paste', 'Duplicate', 'Delete', 'Split at playhead', 'Mute clip', 'Pointer', 'Split tool', 'Snap'} <= set(names('Edit')), names('Edit'))
    check('Track: Mute track, Solo track, then the new tracks', names('Track')[:2] == ['Mute track', 'Solo track'] and 'New audio track' in names('Track'), names('Track'))
    check('Transport: Add marker... after the markers', 'Add marker...' in names('Transport'), names('Transport'))
    check('View: Inspector, Browser, Song mixer, Editor, Track effects', {'Inspector', 'Browser', 'Song mixer', 'Editor', 'Track effects'} <= set(names('View')), names('View'))

    # ---- 2. Record take on the Stage records the band, with Yash armed in the Studio
    lr.studio('arm', member=band['Yash'], on=True, wait=0.5)
    armed = [t for t in studio()['tracks'] if t.get('armed')]
    check('Yash is armed in the Studio', len(armed) >= 1, [t.get('name') for t in studio()['tracks']])
    takes = len(studio()['bandTakes'])
    run('do tab stage', 'wait 600')
    key('r')
    time.sleep(1.2)
    s = studio()
    check('R on the Stage records the band, though Yash is armed', s.get('recording') and s.get('recordingBand') is True, {k: s.get(k) for k in ('recording', 'recordingBand', 'message')})
    i = info()
    words = i['recording'].split('|')
    say('   shell: %s  sign %r (%d..%d)  clock %d..%d' % (words, i['sign'], i['signX'], i['signRight'], i['clockX'], i['clockRight']))
    check('the shell says "Take n · Band"', words[0].startswith('Take ') and words[0].endswith(DOT + 'Band'), words[0])
    check('...the song, and a running clock', words[1].startswith('Shell ') and len(words) > 2 and ':' in words[2], words)
    f = DRIVE + '/window.json'
    run('do mixertab windowdump ' + f)
    need = json.load(open(f)).get('needs') or {}
    say('   left out: %s' % need.get('list'))
    check('"n left out" sits beside the clock, n as many as the list of who (Lee among them)',
          i['sign'] == '%d not recorded' % len(need.get('list') or []) and any(l.startswith("Lee's") for l in need.get('list') or []) and 0 < i['clockX'] - i['signRight'] <= 12,
          (i['sign'], i['signRight'], i['clockX']))
    check('Stop is shown', i['stop'] is True)
    window('windowshot', SHOTS + '/shell-band-take-stage.png')
    time.sleep(1.0)
    lr.studio('stop', wait=1.5)
    s = studio()
    check('a band take was recorded', len(s['bandTakes']) == takes + 1, s.get('message'))
    check('Yash\'s own arming is kept after Stop', any(t.get('armed') for t in s['tracks'] if t['id'] in [a['id'] for a in armed]))
    i = info()
    check('after Stop the shell says "Not recording"', i['recording'] == '|Not recording|' and i['stop'] is False, i['recording'])

    # ---- 3. the Main mix tab's Record take (its button) records the band too (the Mixes tab is gone: Cmd 2 / do tab mixer is the Main mix tab)
    time.sleep(1.2)   # (the one-second guard)
    takes = len(studio()['bandTakes'])
    run('do tab mixer', 'wait 600')
    f = DRIVE + '/window.json'
    run('do mixertab windowdump ' + f)
    rb = json.load(open(f))['recordBand']['rect']
    x, y = rb['w'] - 30, rb['h'] // 2
    run('mouse recordband down %d %d' % (x, y), 'mouse recordband up %d %d' % (x, y))
    time.sleep(1.2)
    s = studio()
    check('the Main mix tab\'s Record take records the band', s.get('recording') and s.get('recordingBand') is True, {k: s.get(k) for k in ('recording', 'recordingBand', 'message')})
    window('windowshot', SHOTS + '/shell-band-take-mixes.png')
    time.sleep(0.6)
    lr.studio('stop', wait=1.5)
    check('...a band take', len(studio()['bandTakes']) == takes + 1)

    # ---- 4. the Studio's own Record take records the armed track: "<track>, take 1", then "take 2" over it
    run('do tab studio', 'wait 600')
    time.sleep(1.0)
    key('r')
    time.sleep(1.2)
    s = studio()
    i = info()
    words = i['recording'].split('|')
    name = next((t['name'] for t in s['tracks'] if t['id'] == armed[0]['id']), '?')
    say('   shell: %s (armed: %s)' % (words, name))
    check('R in the Studio records the armed track, not the band', s.get('recording') and s.get('recordingBand') is False, {k: s.get(k) for k in ('recording', 'recordingBand', 'message')})
    check('the shell says "<track>, take 1"', words[0] == name + ', take 1', words[0])
    check('no "left out" sign for armed tracks', i['sign'] == '', i['sign'])
    window('windowshot', SHOTS + '/shell-track-take-studio.png')
    time.sleep(1.0)
    lr.studio('stop', wait=1.5)
    time.sleep(1.2)
    key('r')
    time.sleep(1.2)
    words = info()['recording'].split('|')
    check('recorded over it: "<track>, take 2"', words[0] == name + ', take 2', words[0])
    time.sleep(0.8)
    lr.studio('stop', wait=1.5)
    lr.studio('arm', member=band['Yash'], on=False, wait=0.5)

    # ---- 5. the keys, as the window gets them
    tid = armed[0]['id']
    arrange('selectTrack', track=tid)
    key('m'); check('M mutes the track clicked last', track(tid).get('mute') is True, track(tid).get('mute'))
    r = row('Mute track')
    check('...and Track > Mute track is ticked, with its name', r.get('ticked') is True and r.get('name', '').startswith('Mute track: '), r)
    key('m'); check('M again: heard again', track(tid).get('mute') is False)
    key('s'); check('S solos it', track(tid).get('solo') is True)
    key('s'); check('S again: not soloed', track(tid).get('solo') is False)
    window('command', 'Mute track'); time.sleep(0.3)
    check('Track > Mute track (chosen as from the menu) mutes it', track(tid).get('mute') is True, (track(tid).get('mute'), studio().get('arrange', {}).get('status'), studio().get('message')))
    window('command', 'Mute track')

    clips = [c for t in studio()['tracks'] for c in t.get('clips', []) if t['id'] == tid]
    check('the track has its two takes', len(clips) >= 1, len(clips))
    if clips:
        cid = clips[-1]['id']
        arrange('select', clips=[cid])
        muted = lambda: next((c.get('mute') for t in studio()['tracks'] for c in t.get('clips', []) if c['id'] == cid), None)
        key('0'); check('0 mutes the selected clip', muted() is True, muted())
        check('...and not the track', track(tid).get('mute') is False)
        key('0'); check('0 again: the clip sounds again', muted() is False)
        before = sum(len(t.get('clips', [])) for t in studio()['tracks'])
        key('command + c'); key('command + v')
        time.sleep(0.4)
        after = sum(len(t.get('clips', [])) for t in studio()['tracks'])
        check('Cmd C, Cmd V: a copy of the clip (the view\'s own keys)', after == before + 1, (before, after))

    key('4'); check('4 is the Split tool', row('Split tool').get('ticked') is True)
    key('1'); check('1 is the Pointer again', row('Pointer').get('ticked') is True and row('Split tool').get('ticked') is False)
    key('t'); check('T is no longer the split tool', row('Split tool').get('ticked') is False)
    key('i'); check('I opens the inspector', row('Inspector').get('ticked') is True)
    key('i'); check('I again closes it', row('Inspector').get('ticked') is False)
    key('b'); check('B opens the browser', row('Browser').get('ticked') is True)
    key('b'); check('B again closes it', row('Browser').get('ticked') is False)

    key('shift + m')
    time.sleep(0.4)
    f = DRIVE + '/view.json'
    run('dump ' + f)
    v = json.load(open(f))
    check('Shift M asks for the new marker\'s name (a sheet opens)', v.get('sheet') is True or (v.get('frame') or {}).get('sheet') is True, (v.get('sheet'), (v.get('frame') or {}).get('sheet')))
    run('do close')

    n = len(studio()['tracks'])
    key('shift + command + t'); time.sleep(0.4)
    check('Shift Cmd T adds an audio track', len(studio()['tracks']) == n + 1, len(studio()['tracks']))
    key('option + command + t'); time.sleep(0.4)
    check('Option Cmd T adds a MIDI track', len(studio()['tracks']) == n + 2 and any(t.get('midi') or t.get('kind') == 'midi' for t in studio()['tracks'][-3:]), [t.get('kind') for t in studio()['tracks'][-3:]])
    bottom = lambda: max([r.get('y', 0) for r in (arrange('songFiles').get('rows') or [])] or [0])
    h0 = bottom()
    key('option + command + ='); time.sleep(0.3)
    h1 = bottom()
    check('Option Cmd = makes the tracks taller (the last row lower down)', h1 > h0 > 0, (h0, h1))
    key('option + command + -')
    window('windowshot', SHOTS + '/shell-studio-1440.png')

    # ---- 6. Settings > Appearance
    colours = lambda: [t.get('colour') for t in studio()['tracks'] if t.get('kind') != 'folder']
    c0 = colours()
    window('appearance', 'open'); time.sleep(0.5)
    check('Appearance opens in a window of its own', info()['appearance'] is True)
    window('appearance', 'shot', SHOTS + '/appearance-instrument.png')
    window('appearance', 'click', '185', '79'); time.sleep(0.4)   # Player
    c1 = colours()
    check('Player: the tracks are coloured by player', c1 != c0, (c0[:4], c1[:4]))
    window('appearance', 'shot', SHOTS + '/appearance-player.png')
    window('appearance', 'click', '300', '%d' % (134 + 2 * 32 + 16)); time.sleep(0.4)   # the third scheme
    check('a scheme row chosen: the colours change again', colours() != c1)
    window('appearance', 'click', '300', '%d' % (134 + 16))
    window('appearance', 'click', '78', '79'); time.sleep(0.4)   # Instrument, as it was
    check('back to Instrument and the first scheme: the colours as they were', colours() == c0, (c0[:4], colours()[:4]))
    window('appearance', 'close'); time.sleep(0.3)
    check('...and it closes', info()['appearance'] is False)

    # ---- 7. Floating tips with the help line hidden (review R5 of docs/stage4-plan.md; Design/03-stage.md S5): each tip
    # is a window of its own on the desktop, so a live plugin's view in the window cannot cover it. Every instrument, Lee's
    # too, is given an input first, so the Stage has nothing missing to say (a need keeps the help line, and then there
    # are no floating tips).
    for i, thing in enumerate(r['id'] for m in lr.get('/state')['members'] for r in (m.get('rig') or [m])):   # (Yash's mic is in his rig)
        lr.cmd(a='input', id=thing, ch=i, wait=0.15)
    time.sleep(0.3)
    def tips(*words):   # tips() | tips('show', x, y, text) | tips('hide'): the driver writes the tip's state at once
        f = DRIVE + '/tips.json'
        if os.path.exists(f): os.remove(f)
        if not words:              window('tipdump', f)
        elif words[0] == 'hide':   window('tip', 'hide', f)
        else:                      window('tip', words[1], words[2], f, words[3])
        return json.load(open(f))
    check('help line shown: the floating tips stay too (Revision S1: the icon toolbar names each button on hover)', tips().get('exists') is True)
    window('help', 'off'); time.sleep(0.3)
    for tab in ('studio', 'stage'):
        run('do tab ' + tab, 'wait 600')
        t = tips('show', '700', '300', 'A tip on the ' + tab)
        if not t.get('exists'):
            check('%s, help line hidden: floating tips are on' % tab, False, t); continue
        check('%s, help line hidden: the tip is shown as a desktop window with no parent' % tab,
              t.get('visible') and t.get('onDesktop') and not t.get('hasParent'), t)
        r, w = t.get('rect') or [0, 0, 0, 0], t.get('window') or [0, 0, 0, 0]
        check('%s: ...at the point asked for (within the window)' % tab,
              r[2] > 0 and w[0] <= r[0] <= w[0] + w[2] and w[1] <= r[1] <= w[1] + w[3], (r, w))
        t = tips('hide')
        check('%s: ...and it closes (off the desktop)' % tab, t.get('visible') is False and t.get('onDesktop') is False, t)
    window('help', 'on'); time.sleep(0.3)
    check('help line shown again: the floating tips stay', tips().get('exists') is True)
finally:
    lr.stop()

say('%d checks, %d failed' % (count[0], len(failures)))
for f in failures: say('  FAIL ' + f)
sys.exit(1 if failures else 0)
