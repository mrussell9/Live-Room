# The Song mixer (step V6 of docs/stage4-plan.md; Design/06-studio-lower.md section 2): the shared channel strip for each
# track as the timeline shows them, a folder as a strip of its own, no strip for a MIDI track, the buses and the Song master
# pinned at the right; from the top the source, the effects, the sends, the output (hidden until shown), pan, M and S, the
# fader with its signed scale, the read-outs and the plate ("Vocals \u00b7 Yash" where two share a name). The fader, pan,
# M and S go through setTrackMix: a drag is one undo step, and they work during a take, which washes the strip red.
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's
# session is read). A take of a quiet sine from a made-up source is recorded (the copy's output is muted). Pictures go
# to the folder given (default Design/build/stage4/song-mixer) to be looked at.
#   python3 Tests/studio_song_mixer.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/stage4/song-mixer'
DRIVE = lr.WORK + '/drive-mixer'
os.makedirs(SHOTS, exist_ok=True)
fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)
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
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('dump ' + f); return json.load(open(f))
def state(): return lr.get('/state')['studio']
def track(name): return next(t for t in state()['tracks'] if t['name'] == name)
def shot(name): run('wait 300', 'shot %s/%s.png' % (SHOTS, name))
def frame(): return dump()['frame']
def mixer():
    f = frame(); m = f['songMixer']; o = f['songMixerOrigin']
    for s in m['strips']: s['vx'], s['vy'] = s['x'] + o['x'], s['y'] + o['y']
    m['origin'] = o; return m
def strip(m, name): return next((s for s in m['strips'] if s['name'] == name), None)
def section(s, title): return next((x for x in s['sections'] if x['title'].split(' ')[0] == title), None)
def click_at(x, y, mods=''): run('mouse view down %d %d %s' % (x, y, mods), 'mouse view up %d %d %s' % (x, y, mods), 'wait 300')
def at(m, rect): o = m['origin']; return o['x'] + rect[0] + rect[2] // 2, o['y'] + rect[1] + rect[3] // 2

lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
viewFile = os.path.join(lr.DATA, 'studio-view.xml')
if os.path.exists(viewFile): os.remove(viewFile)
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    band = {m['name']: m['id'] for m in lr.get('/state')['members']}
    YASH, JOHN = band['Yash'], band['John']
    lr.studio('new', name='Mixer %d' % (time.time() % 100000), wait=1.0)
    run('do tab studio', 'size 1440 900', 'wait 800', 'do zone mixer', 'wait 500')

    print('== an empty song')
    m = mixer()
    check('the empty state shows, with Record take and New track', m['empty'], m['empty'])
    check('...and only the Song master, pinned', [(s['kind'], s['pinned']) for s in m['strips']] == [('master', True)], [(s['kind'], s['pinned']) for s in m['strips']])
    master = m['strips'][0]
    check('the Song master: M, its S disabled', [(l['letter'], l['enabled']) for l in master['letters']] == [('M', True), ('S', False)], master['letters'])
    check('...its source "Song master", its output "Main mix" (hidden until shown)', master['sections'][0]['title'] == 'Song master'
          and section(master, 'Output')['rows'][0]['text'] == 'Main mix' and not section(master, 'Output')['open'], master['sections'])
    shot('01-empty-1440')

    print('== a folder of two "Vocals", a MIDI track, a bus with a send, an effect')
    lr.studio('addFolder', name='Singers', wait=0.3)
    lr.studio('addTrack', name='Vocals', kind='audio', source='wet', member=YASH, wait=0.3)
    lr.studio('addTrack', name='Vocals', kind='audio', source='wet', member=JOHN, wait=0.3)
    lr.studio('addTrack', name='Keys', kind='midi', source='', member=band['Mason'], wait=0.3)
    lr.studio('addTrack', name='Room', kind='audio', source='dry', member=YASH, wait=0.3)
    lr.studio('addBus', name='Reverb', master=False, wait=0.3)
    tracks = state()['tracks']
    folder = next(t for t in tracks if t['name'] == 'Singers')
    vocals = [t for t in tracks if t['name'] == 'Vocals']
    room = track('Room'); bus = track('Reverb')
    for v in vocals: lr.studio('setParent', track=v['id'], folder=folder['id'], wait=0.2)
    lr.studio('send', track=vocals[0]['id'], bus=bus['id'], db=-12, on=True, wait=0.3)
    lr.studio('addEffect', track=room['id'], plugin='Delay', wait=2.0)
    run('wait 500')
    m = mixer(); kinds = [(s['kind'], s['name'], s['pinned']) for s in m['strips']]
    print('   (strips: %s)' % kinds)
    check('not empty now', not m['empty'])
    check('the folder strip first, then its tracks, then Room; Reverb and the Song master pinned at the right',
          [k[0] for k in kinds] == ['folder', 'track', 'track', 'track', 'bus', 'master'] and [k[2] for k in kinds] == [False] * 4 + [True] * 2, kinds)
    check('no strip for the MIDI track', strip(m, 'Keys') is None)
    check('the plates name the player where two share a name: "Vocals \u00b7 Yash", "Vocals \u00b7 John"',
          strip(m, 'Vocals \u00b7 Yash') is not None and strip(m, 'Vocals \u00b7 John') is not None, [k[1] for k in kinds])
    check('...no name cut', not any(s['nameCut'] for s in m['strips']), [(s['name'], s['nameCut']) for s in m['strips']])
    check('a plate that names the player already says the kind under it ("wet"), not the player again; Room says "Yash"',
          strip(m, 'Vocals \u00b7 Yash')['sub'] == 'wet' and strip(m, 'Vocals \u00b7 John')['sub'] == 'wet' and strip(m, 'Room')['sub'] == 'Yash',
          [(s['name'], s['sub']) for s in m['strips']])
    letterYs = set(s['letters'][0]['rect'][1] for s in m['strips'] if s['letters'])
    check('the folder strip\'s M and S stand in line with every other strip\'s', len(letterYs) == 1, [(s['name'], s['letters'][0]['rect'][1]) for s in m['strips'] if s['letters']])
    check('widths: 84 for tracks and folders, 100 for the bus and the Song master',
          all(s['w'] == (100 if s['kind'] in ('bus', 'master') else 84) for s in m['strips']), [(s['name'], s['w']) for s in m['strips']])
    tops = set(s['faderTop'] for s in m['strips'] if s['kind'] != 'folder')
    check('every fader starts at the same height', len(tops) == 1, tops)
    y = strip(m, 'Vocals \u00b7 Yash')
    check('a wet track\'s source reads "Wet", a dry one "Dry", the bus "Bus"', y['sections'][0]['title'] == 'Wet'
          and strip(m, 'Room')['sections'][0]['title'] == 'Dry' and strip(m, 'Reverb')['sections'][0]['title'] == 'Bus', [s['sections'][0]['title'] for s in m['strips'] if s['sections']])
    sends = section(y, 'Sends')
    check('its send to Reverb at -12 dB, then "+"', sends is not None and [(r['kind'], r['text']) for r in sends['rows']] == [('send', 'Reverb'), ('slot', '+')]
          and abs(sends['rows'][0]['value'] + 12) < 0.01, sends)
    check('the bus and the Song master have no sends', section(strip(m, 'Reverb'), 'Sends') is None and section(m['strips'][-1], 'Sends') is None)
    fx = section(strip(m, 'Room'), 'Effects')
    print('   (Room\'s effects: %s)' % [r['text'] for r in fx['rows']])
    check('Room\'s effects: the effect, lit, then "+"', len(fx['rows']) == 2 and fx['rows'][0]['on'] and fx['rows'][1]['text'] == '+', fx['rows'])
    out = section(y, 'Output')
    check('Output hidden by default, a menu reading "Song master"', not out['open'] and out['rows'][0]['text'] == 'Song master', out)
    shot('02-mixer-1440')

    print('== the fader: a drag is one undo step, through setTrackMix')
    fr = y['faderRect']; x, y0 = at(m, fr); 
    run('mouse view down %d %d' % (x, y0), 'mouse view drag %d %d' % (x, y0 - 10), 'mouse view drag %d %d' % (x, y0 - 25), 'mouse view drag %d %d' % (x, y0 - 40),
        'mouse view up %d %d' % (x, y0 - 40), 'wait 400')
    level = track('Vocals')['gainDb'] if 'gainDb' in track('Vocals') else strip(mixer(), 'Vocals \u00b7 Yash')['fader']
    after = strip(mixer(), 'Vocals \u00b7 Yash')['fader']
    check('dragged up: the level rose', after > 0.5, after)
    lr.studio('undo', wait=0.4)
    back = strip(mixer(), 'Vocals \u00b7 Yash')['fader']
    check('...one undo puts it back to 0 dB', abs(back) < 0.01, back)

    print('== M and S')
    m = mixer(); s = strip(m, 'Room'); mx, my = at(m, s['letters'][0]['rect'])
    click_at(mx, my)
    s = strip(mixer(), 'Room')
    check('M mutes: lit, and the strip quiet', s['letters'][0]['state'] == 'on' and s['quiet'], s['letters'])
    lr.studio('undo', wait=0.3)
    m = mixer(); s = strip(m, 'Room'); sx, sy = at(m, s['letters'][1]['rect'])
    click_at(sx, sy)
    m = mixer()
    check('S solos Room: the others muted by solo (a dim M)', strip(m, 'Room')['letters'][1]['state'] == 'on'
          and strip(m, 'Vocals \u00b7 Yash')['letters'][0]['state'] == 'implied', [(x['name'], [l['state'] for l in x['letters']]) for x in m['strips']])
    lr.studio('undo', wait=0.3)

    print('== sections open and close on every strip')
    m = mixer()
    print('   (at the zone\'s first height: effects open %s, sends open %s)' % (m['showEffects'], m['showSends']))
    check('the faders keep 120 px: at the zone\'s first height Effects has closed by itself', not m['showEffects'], (m['showEffects'], m['showSends']))
    run('do zone mixer max', 'wait 600')
    m = mixer()
    check('maximised (Shift X): Effects and Sends open again', m['showEffects'] and m['showSends'], (m['showEffects'], m['showSends']))
    shot('02b-maximised-1440')
    s = strip(m, 'Vocals \u00b7 Yash')
    # the section titles are 12 px lines over the rows: Sends' title is just above its first row
    r0 = section(s, 'Sends')['rows'][0]['rect']
    click_at(*at(m, [r0[0], r0[1] - 9, r0[2], 6]))
    m = mixer()
    check('a click on "Sends" closes Sends on every strip, "Sends 1" left', not m['showSends'] and section(strip(m, 'Vocals \u00b7 Yash'), 'Sends')['title'] == 'Sends 1',
          section(strip(m, 'Vocals \u00b7 Yash'), 'Sends'))
    check('...and the faders still line up', len(set(x['faderTop'] for x in m['strips'] if x['kind'] != 'folder')) == 1)
    shot('03-sends-closed-1440')
    click_at(*at(m, [r0[0], r0[1] - 9, r0[2], 6]))
    check('...the same title opens it again', mixer()['showSends'])
    run('do zone mixer max', 'wait 600')   # (back to the zone's own height)

    print('== the folder strip')
    m = mixer(); f = next(x for x in m['strips'] if x['kind'] == 'folder')
    check('the folder strip: M and S, no fader', [l['letter'] for l in f['letters']] == ['M', 'S'] and f['faderRect'][3] <= 0, f)
    run('do zone close', 'wait 200')   # (its arrow is the strip's top row)
    run('do zone mixer', 'wait 400')
    m = mixer(); f = next(x for x in m['strips'] if x['kind'] == 'folder')
    click_at(f['vx'] + 20, f['vy'] + 9)
    m = mixer()
    check('its arrow closes the folder: its tracks leave the mixer', strip(m, 'Vocals \u00b7 Yash') is None and len([x for x in m['strips'] if x['kind'] == 'track']) == 1,
          [(x['kind'], x['name']) for x in m['strips']])
    f = next(x for x in m['strips'] if x['kind'] == 'folder'); click_at(f['vx'] + 20, f['vy'] + 9)

    print('== the plate selects the track')
    m = mixer(); s = strip(m, 'Room')
    click_at(s['vx'] + s['w'] // 2, s['vy'] + s['h'] - 12)
    check('a click on Room\'s plate selects it', strip(mixer(), 'Room')['selected'])

    print('== during a take')
    lr.cmd(a='input', id=YASH, ch=0, wait=0.2)
    lr.studio('signal', member=YASH, mode='sine', level=0.05, frequency=330, period=1, delay=0, wait=0.2)
    lr.studio('countIn', bars=0, wait=0.2)
    lr.studio('arm', member=YASH, on=True, wait=0.3)
    lr.studio('recordTake', wait=0.8)
    check('a take is being recorded', state().get('recording'), state().get('message'))
    m = mixer(); washed = [x['name'] for x in m['strips'] if x['wash']]
    print('   (washed: %s)' % washed)
    check('the strips being recorded are washed red', len(washed) >= 1, washed)
    s = strip(m, 'Room'); x, y0 = at(m, s['faderRect'])
    run('mouse view down %d %d' % (x, y0), 'mouse view drag %d %d' % (x, y0 + 20), 'mouse view up %d %d' % (x, y0 + 20), 'wait 300')
    check('the fader still works while recording', strip(mixer(), 'Room')['fader'] < -0.5, strip(mixer(), 'Room')['fader'])
    check('...the effect and send rows are not', not any(r['enabled'] for r in section(strip(m, 'Room'), 'Effects')['rows']))
    shot('04-recording-1440')
    lr.studio('stop', wait=1.5)
    lr.studio('arm', member=YASH, on=False, wait=0.3)

    print('== 1240 x 660')
    run('size 1240 660', 'wait 800')
    if frame()['songMixer'] is None: run('do zone mixer', 'wait 400')
    m = mixer()
    pinned = [x for x in m['strips'] if x['pinned']]
    check('1240: the bus and the Song master still pinned and shown', len(pinned) == 2 and all(x['shown'] for x in pinned), pinned)
    check('...no plate cut', not any(x['nameCut'] for x in m['strips']))
    print('   (sections open: effects %s, sends %s; tight %s)' % (m['showEffects'], m['showSends'], m['tight']))
    heights = [x['faderRect'][3] for x in m['strips'] if x['kind'] != 'folder']
    check('...every fader keeps 70 px or more (the sections give way first; 77 is what a 660 px window leaves)', min(heights) >= 70, heights)
    run('do zone mixer max', 'wait 600'); m2 = mixer()
    check('...maximised, the sections are back', not m2['tight'] and m2['showEffects'], (m2['tight'], m2['showEffects']))
    run('do zone mixer max', 'wait 600')
    shot('05-mixer-1240')
finally:
    lr.stop()

print('%d failed' % len(fails))
for f in fails: print('   ', f)
sys.exit(1 if fails else 0)
