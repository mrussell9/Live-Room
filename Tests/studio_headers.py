# The Studio's track headers (step V3 of docs/stage4-plan.md; Design/05-studio.md section 4): the three heights and what
# each shows, the kind line as plain text, R M S in the same columns on every header, the level (drag, one undo step a
# gesture, typed, the floor read as silent), M and S through Arrange::setTrackMix and live during a take while R and the
# rest lock, a MIDI track's "plays through", the folded Dry copy of a band take and "Not in Take n", the Song master
# pinned at the foot, the column's width dragged (200 to 400; the number hides under 232) and Small / Medium / Large.
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's
# session is read: lr.fixture_band). Made-up tones stand in for Yash's and John's inputs. Pictures go to the folder
# given (default Design/build/stage4/headers) to be looked at.
#   python3 Tests/studio_headers.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/stage4/headers'
DRIVE = lr.WORK + '/drive-headers'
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
def frame(): return dump()['frame']
def column(): return frame()['headerList']
def header(name):
    c = column()
    if c['master'] and c['master']['name'] == name: return c['master']
    return next((h for h in c['headers'] if h['name'] == name), None)
def studio(): return lr.get('/state')['studio']
def track(name): return next(t for t in studio()['tracks'] if t['name'] == name)
def tid(name): return track(name)['id']
def right(r): return r['x'] + r['w']
def bottom(r): return r['y'] + r['h']
def centre(r): return r['x'] + r['w'] // 2, r['y'] + r['h'] // 2
def at(r):
    # a rect in the header column's coordinates, in the view's
    o = frame()['headers']; x, y = centre(r); return x + o['x'], y + o['y']
def click(r, mods=''):
    x, y = at(r); run('mouse view down %d %d %s' % (x, y, mods), 'mouse view up %d %d %s' % (x, y, mods), 'wait 300')
def shot(name): run('wait 300', 'shot %s/%s.png' % (SHOTS, name))
def choose(name):
    # (Revision S1: take lanes, automation and Dry show on the chosen or pointed-at header) a click on its name chooses it
    r = header(name)['rect']; click({'x': r['x'] + 60, 'y': r['y'] + 6, 'w': 2, 'h': 2})
def set_height(name, h): lr.studio('set', track=tid(name), name='height', value=h, wait=0.4)

lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
viewFile = os.path.join(lr.DATA, 'studio-view.xml')
if os.path.exists(viewFile): os.remove(viewFile)
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    band = {m['name']: m['id'] for m in lr.get('/state')['members']}
    YASH, JOHN, ANA = band['Yash'], band['John'], band['Ana']
    lr.studio('new', name='Headers %d' % (time.time() % 100000), wait=1.0)
    run('do tab studio', 'size 1440 900', 'wait 800')
    lr.studio('addTrack', name='Electric solo', kind='audio', source='wet', member=YASH, wait=0.3)
    lr.studio('addTrack', name='Keys part', kind='midi', source='wet', member=ANA, wait=0.3)
    lr.studio('addTrack', name='Spare idea', kind='audio', source='wet', wait=0.3)
    for name in ('Electric solo', 'Keys part', 'Spare idea'): set_height(name, 44)
    run('do fit', 'wait 300')

    print('== medium, the column at 1440')
    f = frame(); c = f['headerList']
    check('the column is 268 wide', c['width'] == 268 and f['headers']['w'] == 268, (c['width'], f['headers']))
    e = header('Electric solo')
    check('44 px: medium', e['size'] == 'medium' and e['rect']['h'] == 44, (e['size'], e['rect']))
    check('the kind line is plain text: "Yash · wet"', e['kind'] == 'Yash · wet', e['kind'])
    check('R M S shown, the level a slim line along the foot (Revision S1: its number in its help and while dragged)', all(e[k]['visible'] for k in 'RMS') and e['level']['visible']
          and not e['level']['showValue'] and e['level']['text'] == '0.0' and e['level']['rect']['h'] <= 8, (e['level'], [e[k]['visible'] for k in 'RMS']))
    check('row 2 not crowded: no take lanes or automation buttons until it is chosen or pointed at', not e['takes']['visible'] and not e['automation']['visible'])
    choose('Electric solo'); e = header('Electric solo')
    check('...chosen: automation shows; no Dry before a band take (take lanes only with more than one take)', e['automation']['visible'] and not e['copy']['visible'], (e['takes'], e['automation']))
    k = header('Keys part')
    # (the made-up Ana has no plugin: her MIDI track is silent, and says so in the words the Editor uses)
    check('a MIDI track: "Ana · MIDI", no level, row 2 says SILENT (why in its help) as she has no plugin',
          k['kind'] == 'Ana · MIDI' and not k['level']['visible'] and k['reading'] == 'Ana: no plugin, so it is silent' and k['status'] == 'Silent', (k['kind'], k['reading'], k['status']))
    lr.studio('addTrack', name='Loose notes', kind='midi', wait=0.3); set_height('Loose notes', 44)
    n = header('Loose notes')
    check('a MIDI track with no player: SILENT, "No plugin: it has no player, so it is silent" its reason',
          n['reading'] == 'No plugin: it has no player, so it is silent' and n['status'] == 'Silent', (n['reading'], n['status']))
    lr.studio('removeTrack', track=track('Loose notes')['id'], wait=0.3)
    s = header('Spare idea')
    check('a track with no player: "audio", R not usable', s['kind'] == 'audio' and not s['R']['enabled'], (s['kind'], s['R']))
    columns = {(h['R']['rect']['x'], h['M']['rect']['x'], h['S']['rect']['x']) for h in (e, k, s)}
    check('R M S stand in the same columns on every header', len(columns) == 1, columns)
    check('...before the meter, all inside the header', all(right(h['S']['rect']) <= h['meter']['x'] and right(h['meter']) <= right(h['rect']) for h in (e, k, s)))
    m = c['master']
    check('the Song master is pinned at the foot of the column', m is not None and bottom(m['rect']) == f['headers']['h'], (m and m['rect'], f['headers']))
    check('...it says where it goes, has M and its level, no R or S', m and m['kind'] == 'to Main mix' and m['M']['visible'] and not m['R']['visible'] and not m['S']['visible']
          and m['level']['visible'], m)
    check('...and is not among the rows', all(h['name'] != m['name'] for h in c['headers']))
    shot('01-medium-1440')

    print('== the level')
    fad = e['level']['fader']
    x, y = at(fad)
    run('mouse view down %d %d' % (x, y), 'mouse view drag %d %d' % (x - 20, y), 'mouse view drag %d %d' % (x - 40, y), 'mouse view up %d %d' % (x - 40, y), 'wait 300')
    after = track('Electric solo')['gainDb']
    check('dragged left: the level comes down', after < -1.0, after)
    check('...the header shows it', header('Electric solo')['level']['text'] == '%.1f' % after, (header('Electric solo')['level']['text'], after))
    lr.studio('undo', wait=0.4)
    check('one undo puts the whole drag back', abs(track('Electric solo')['gainDb']) < 0.01, track('Electric solo')['gainDb'])
    x, y = at(header('Electric solo')['level']['fader'])
    run('mouse view double %d %d' % (x, y), 'wait 300', 'type -7.5', 'editkey return', 'wait 400')
    check('the level double-clicked, -7.5 typed: the level is -7.5', abs(track('Electric solo')['gainDb'] + 7.5) < 0.01, track('Electric solo')['gainDb'])
    lr.studio('set', track=tid('Electric solo'), name='gainDb', value=-144, wait=0.4)
    text = header('Electric solo')['level']['text']
    check('at the song\'s floor the level does not read -144', '144' not in text and text != '', text)
    lr.studio('set', track=tid('Electric solo'), name='gainDb', value=0, wait=0.4)

    print('== M and S')
    click(header('Electric solo')['M']['rect'])
    check('M mutes the track', track('Electric solo')['mute'] and header('Electric solo')['M']['on'])
    lr.studio('undo', wait=0.4); check('...one undo unmutes it', not track('Electric solo')['mute'])
    click(header('Spare idea')['S']['rect'])
    check('S solos it; the others read as muted by it (dim M)', track('Spare idea')['solo'] and header('Electric solo')['Mimplied'], header('Electric solo'))
    click(header('Electric solo')['S']['rect'], 'cmd')
    check('Cmd-click S: only this one soloed', track('Electric solo')['solo'] and not track('Spare idea')['solo'])
    click(header('Electric solo')['S']['rect'], 'alt')
    check('Opt-click S: every solo cleared', not any(t['solo'] for t in studio()['tracks']))
    click(header('Electric solo')['M']['rect'], 'alt')
    check('Opt-click M: every track muted', all(t['mute'] for t in studio()['tracks'] if t['kind'] != 'folder'), [(t['name'], t['mute']) for t in studio()['tracks']])
    lr.studio('undo', wait=0.4)
    check('...one undo unmutes them all', not any(t['mute'] for t in studio()['tracks']))

    print('== heights')
    set_height('Electric solo', 66)
    e = header('Electric solo')
    check('66 px: large, row 3 reads where the sound comes from', e['size'] == 'large' and e['reading'] != '', (e['size'], e['reading']))
    set_height('Electric solo', 24)
    e = header('Electric solo')
    shot('00-small-24px-1440')   # (its 300 ms wait matters: the header hides its level on its next refresh, and a dump taken at once reported it visible at y=56, outside the 24 px row; looked at, nothing is drawn there)
    check('small: one row, no level, no take lanes; R M S kept', e['size'] == 'small' and not e['level']['visible'] and not e['takes']['visible'] and e['M']['visible'], e)
    check('...R M S in the same columns as at medium', (e['R']['rect']['x'], e['M']['rect']['x'], e['S']['rect']['x']) == list(columns)[0])
    print('   (small asks 24 px, the row is %d)' % e['rect']['h'])
    set_height('Electric solo', 44)
    run('do heights large', 'wait 300')
    check('Large for all tracks: every header large', all(h['size'] == 'large' for h in column()['headers'] if h['kind'] and not h['kind'].startswith('folder')),
          [(h['name'], h['size']) for h in column()['headers']])
    run('do heights medium', 'wait 300')
    check('Medium for all tracks: back to medium', all(h['size'] == 'medium' for h in column()['headers']), [(h['name'], h['size']) for h in column()['headers']])

    print('== the column\'s width')
    f = frame(); edge = f['headerEdge']
    x, y = centre(edge)
    run('mouse view down %d %d' % (x, y), 'mouse view drag %d %d' % (x - 48, y), 'mouse view up %d %d' % (x - 48, y), 'wait 300')
    c = column()
    check('dragged to 220: the column follows', c['width'] == 220, c['width'])
    check('...under 232 the level\'s number hides, the fader stays', not header('Electric solo')['level']['showValue'] and header('Electric solo')['level']['visible'])
    shot('02-narrow-1440')
    edge = frame()['headerEdge']; x, y = centre(edge)
    run('mouse view down %d %d' % (x, y), 'mouse view drag %d %d' % (x + 400, y), 'mouse view up %d %d' % (x + 400, y), 'wait 300')
    check('dragged far right: stops at 400', column()['width'] == 400, column()['width'])
    run('mouse view double %d %d' % centre(frame()['headerEdge']), 'wait 300')
    check('double-click the edge: back to 268', column()['width'] == 268, column()['width'])

    print('== a band take')
    for who in (YASH, JOHN):
        lr.cmd(a='input', id=who, ch=0, wait=0.2)
        lr.studio('signal', member=who, mode='sine', level=0.05, frequency=440, period=1, delay=0, wait=0.2)
    lr.studio('countIn', bars=0, wait=0.2)
    lr.studio('recordBand', wait=0.6)
    check('a band take is recording', studio().get('recording'), studio().get('message'))
    time.sleep(1.5)
    c = column()
    rows = [h for h in c['headers'] if h['name'] != 'Electric solo' and h['kind'].startswith('Yash')]
    print('   (rows while recording: %s)' % [(h['name'], h['kind']) for h in c['headers']])
    e = header('Electric solo')
    check('recording: R locked', not e['R']['enabled'])
    check('...M, S and the level still usable', e['M']['enabled'] and e['S']['enabled'] and e['level']['enabled'])
    fad = e['level']['fader']; x, y = at(fad)
    run('mouse view down %d %d' % (x, y), 'mouse view drag %d %d' % (x - 30, y), 'mouse view up %d %d' % (x - 30, y), 'wait 300')
    check('...the level dragged during the take changes it', track('Electric solo')['gainDb'] < -1.0, track('Electric solo')['gainDb'])
    click(header('Electric solo')['M']['rect'])
    check('...M during the take mutes it', track('Electric solo')['mute'])
    shot('03-recording-1440')
    click(header('Electric solo')['M']['rect'])
    lr.studio('stop', wait=1.5)
    check('stopped', not studio().get('recording'))

    folder = next(t for t in studio()['tracks'] if t['kind'] == 'folder')
    if not folder['open']:
        click(header(folder['name'])['open']['rect'])
    check('the band\'s folder opened by its triangle', next(t for t in studio()['tracks'] if t['id'] == folder['id'])['open'])
    c = column()
    wet = [h for h in c['headers'] if h['copy']['label'].startswith('\u25b8 Dry')]
    print('   (rows after the take: %s)' % [(h['name'], h['kind'], h['copy']['label']) for h in c['headers']])
    check('the take\'s wet tracks carry the folded Dry', len(wet) >= 2, [(h['name'], h['copy']) for h in c['headers']])
    if wet:
        w = wet[0]
        check('...it reads "▸ Dry", not shown', w['copy']['label'].startswith('▸ Dry') and not w['copy']['on'], w['copy'])
        count = len(c['headers'])
        choose(w['name']); w = header(w['name'])
        click(w['copy']['rect'])
        w2 = header(w['name'])
        check('clicked: "▾ Dry", the dry row shown under it', w2['copy']['on'] and w2['copy']['label'].startswith('▾') and len(column()['headers']) == count + 1,
              (w2['copy'], len(column()['headers'])))
        click(w2['copy']['rect'])
        check('...clicked again: folded', len(column()['headers']) == count)
        shot('04-band-take-1440')

    # a second take without John: his rows have nothing of it
    lr.cmd(a='input', id=JOHN, ch=-1, wait=0.3)
    lr.studio('recordBand', wait=0.6); time.sleep(1.2); lr.studio('stop', wait=1.5)
    c = column()
    john = [h for h in c['headers'] if h['kind'].startswith('John')]
    print('   (John\'s rows: %s)' % [(h['name'], h['kind'], h['copy']) for h in john])
    check('John left out of the second take: his row\'s Dry is greyed', john and all(not h['copy']['enabled'] for h in john if h['copy']['label']),
          [(h['name'], h['copy']) for h in john])
    check('...its help says what is missing', john and any('Nothing of' in h['copy']['help'] for h in john if h['copy']['label']), [h['copy']['help'] for h in john])
    shot('05-not-in-take-1440')

    print('== 1240 x 660')
    run('size 1240 660', 'wait 800')
    f = frame(); c = f['headerList']
    check('1240: the column stays 268', c['width'] == 268, c['width'])
    check('...the Song master still at the foot', c['master'] and bottom(c['master']['rect']) == f['headers']['h'], (c['master'] and c['master']['rect'], f['headers']))
    shot('06-headers-1240')
finally:
    lr.stop()

print('%d failed' % len(fails))
for f in fails: print('   ', f)
sys.exit(1 if fails else 0)
