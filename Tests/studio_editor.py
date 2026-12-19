# The Editor tab (step V9 of docs/stage4-plan.md; Design/06-studio-lower.md section 3): the piano roll in the lower zone
# with no title and no close of its own (the zone's bar has the tabs and Close), a 15 px bar ruler over the notes, its
# notes under their clip at any width of the track headers, and down the left the clip's details and the selection's
# typed fields: Pitch, Start, Length, Velocity ("multiple" where the selected notes differ), each a single undo step.
# Also the Effects tab's panel without its own grip and close (section 4: the zone's divider and Close).
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's
# session is read). Nothing is recorded. Pictures go to the folder given (default Design/build/stage4/editor).
#   python3 Tests/studio_editor.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/stage4/editor'
DRIVE = lr.WORK + '/drive-editor'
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
def piano(): return dump()['piano']
def field(p, name): return p['fields'][name]
def notes(name): return sorted((n for c in track(name)['clips'] for n in c.get('noteList', [])), key=lambda n: n['t'])
def fx():
    f = DRIVE + '/fx.json'
    if os.path.exists(f): os.remove(f)
    run('do effects dump ' + f); return json.load(open(f))
def aligned():
    d = dump(); p = d['piano']; z = d['frame']['zone']
    return z['occupantRect']['x'] + p['gridX'], d['frame']['lanes']['x']

SR = 48000
lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml', apple_effects=True)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
viewFile = os.path.join(lr.DATA, 'studio-view.xml')
if os.path.exists(viewFile): os.remove(viewFile)
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    band = {m['name']: m['id'] for m in lr.get('/state')['members']}
    lr.studio('new', name='Editor %d' % (time.time() % 100000), wait=1.0)
    run('do tab studio', 'size 1440 900', 'wait 800')
    lr.studio('addTrack', name='Melody', kind='midi', wait=0.4)
    lr.studio('addMidiClip', track=track('Melody')['id'], start=0, length=SR * 4,
              notes=[{'t': i * SR // 2, 'len': SR // 4, 'note': 60 + i, 'vel': 100 - i} for i in range(8)], wait=0.4)
    lr.studio('addTrack', name='Guitar', kind='audio', source='wet', member=band['Yash'], wait=0.3)
    lr.studio('addEffect', track=track('Guitar')['id'], plugin='AUDelay', wait=0.8)
    run('do fit', 'wait 300')
    clip = next(c['id'] for r in dump()['rows'] for c in r['clips'] if r['midi'])

    print('== the Editor tab')
    run('do piano %d' % clip, 'wait 500'); p = piano()
    check('a MIDI clip opens in the Editor tab', p is not None and p['clip'] == clip, p and p['clip'])
    check('...with no close of its own (the zone has Close)', p['closeButton'] is False)
    check('...its bar ruler right under the tool bar, the notes under it', p['rulerY'] == 40 and p['gridY'] == 40 + 15, (p['rulerY'], p['gridY']))
    x, lanes = aligned()
    check('its notes line up with the lanes (the default header width, 268)', x == lanes and p['left'] == 268, (x, lanes, p['left']))
    f = p['fields']
    check('down the left: Clip, Track, Plays through, Selected and the typed fields', all(k in f for k in ('Clip', 'Track', 'Plays through', 'Selected', 'Pitch', 'Start', 'Length', 'Velocity')), list(f))
    check('...with nothing selected: "none", the fields empty and closed', f['Selected']['text'] == 'none' and not f['Pitch']['enabled'] and f['Pitch']['text'] == '', (f['Selected'], f['Pitch']))
    check('...the track named', f['Track']['text'] == 'Melody', f['Track'])
    check('...a track with no player plays through nothing: the header\'s words, on two lines, not cut',
          f['Plays through']['text'] == 'No plugin: it has no player, so it is silent' and f['Plays through']['rect'][3] >= 28, f['Plays through'])
    hm = next(h for h in dump()['frame']['headerList']['headers'] if h['name'] == 'Melody')
    check('...the same words as the track\'s header', hm['reading'] == f['Plays through']['text'], (hm['reading'], f['Plays through']['text']))

    print('== typed fields')
    run('key cmd + a', 'wait 400'); f = piano()['fields']
    check('all selected: "8 notes"; pitch, length and velocity differ or agree as they do', f['Selected']['text'] == '8 notes' and f['Pitch']['text'] == 'multiple'
          and f['Length']['text'] == '0.0.2' and f['Velocity']['text'] == 'multiple' and f['Start']['text'] == '1.1.1', {k: f[k]['text'] for k in f})
    run('do notefield velocity 64', 'wait 500'); ns = piano()['notes']
    check('Velocity 64 sets every selected note', all(n['velocity'] == 64 for n in ns), [n['velocity'] for n in ns])
    run('do notefield length 0.1.0', 'wait 500'); ns = piano()['notes']
    check('Length 0.1.0 (one beat) sets every selected note', all(n['length'] == SR // 2 for n in ns), [n['length'] for n in ns])
    run('do notefield start 2.1.1', 'wait 500'); ns = piano()['notes']
    check('Start 2.1.1 moves the first to bar 2, the others with it', ns[0]['t'] == 4 * SR // 2 and ns[1]['t'] - ns[0]['t'] == SR // 2, [n['t'] for n in ns[:3]])
    check('...and the field reads it back', piano()['fields']['Start']['text'] == '2.1.1', piano()['fields']['Start'])
    run('do notefield pitch A#3', 'wait 500'); ns = piano()['notes']
    check('Pitch A#3 sets every selected note (60 is C3, as the keyboard says)', all(n['note'] == 70 for n in ns), [n['note'] for n in ns])
    check('...and reads "A#3"', piano()['fields']['Pitch']['text'] == 'A#3', piano()['fields']['Pitch'])
    lr.studio('undo', wait=0.5); ns = piano()['notes']
    check('one undo takes back only the pitch', sorted(n['note'] for n in ns) == list(range(60, 68)) and ns[0]['t'] == 4 * SR // 2, [n['note'] for n in ns])
    for _ in range(3): lr.studio('undo', wait=0.4)
    ns = piano()['notes']
    check('...three more: the start, the length, the velocity, each its own step', ns[0]['t'] == 0 and ns[0]['length'] == SR // 4 and ns[0]['velocity'] == 100, ns[0])
    run('do notefield velocity 300', 'wait 400')
    check('a velocity out of range changes nothing', all(n['velocity'] != 300 for n in piano()['notes']))
    run('do notefield start 0.1.1', 'wait 400')
    check('...nor a start before bar 1', piano()['notes'][0]['t'] == 0, piano()['notes'][0])
    run('do notefield clip Verse riff', 'wait 500')
    check('the clip renamed from its field', piano()['fields']['Clip']['text'] == 'Verse riff', piano()['fields']['Clip'])
    run('key cmd + a', 'wait 300')
    shot('01-editor-1440')

    print('== the Studio\'s keys still work beside fields that are always shown')
    run('key b', 'wait 400'); check('the browser opened (its search field showing)', dump()['frame']['browserShell']['tab'] == 'effects' and dump()['frame'].get('browser'))
    run('key x', 'wait 400'); check('...X still swaps the zone to the Song mixer', dump()['frame']['zone']['tab'] == 'Song mixer', dump()['frame']['zone']['tab'])
    run('key b', 'wait 300', 'do piano %d' % clip, 'wait 500', 'key cmd + a', 'wait 300')
    check('...and back in the Editor, Cmd A still selects every note', piano()['fields']['Selected']['text'] == '8 notes', piano()['fields']['Selected'])

    print('== Escape in a maximised Editor (Design/06: the zone is put back first)')
    run('key escape', 'wait 300')
    check('Escape with notes selected: none selected, the Editor stays', piano()['fields']['Selected']['text'] == 'none' and dump()['frame']['zone']['tab'] == 'Editor',
          (piano()['fields']['Selected'], dump()['frame']['zone']['tab']))
    run('do zone editor max', 'wait 500'); z = dump()['frame']['zone']
    check('...maximised', z['tab'] == 'Editor' and z['maximised'], (z['tab'], z['maximised']))
    run('key escape', 'wait 500'); z = dump()['frame']['zone']
    check('Escape with none selected: the zone put back, still the Editor', z['tab'] == 'Editor' and not z['maximised'], (z['tab'], z['maximised']))
    run('key escape', 'wait 500'); z = dump()['frame']['zone']
    check('...Escape again: the zone closes', z['tab'] == 'closed', z['tab'])
    run('do piano %d' % clip, 'wait 500')

    print('== wider track headers')
    e = dump()['frame']['headerEdge']; y = e['y'] + 40
    run('mouse view down %d %d' % (e['x'] + 2, y), 'mouse view drag %d %d' % (e['x'] + 62, y), 'mouse view up %d %d' % (e['x'] + 62, y), 'wait 500')
    x, lanes = aligned()
    check('headers 60 wider: the notes still line up with the lanes', x == lanes and piano()['left'] == 328, (x, lanes, piano()['left']))
    shot('02-editor-wide-headers')
    run('mouse view double %d %d' % (dump()['frame']['headerEdge']['x'] + 2, y), 'wait 400')

    print('== a drummer\'s clip')
    drummer = next((m for m in lr.get('/state')['members'] for r in m.get('rig', []) if r.get('type') == 'Drums'), None)
    if drummer:
        lr.studio('addTrack', name='Drums', kind='midi', member=drummer['id'], wait=0.4)
        lr.studio('addMidiClip', track=track('Drums')['id'], start=SR * 4, length=SR * 4,
                  notes=[{'t': i * SR // 4, 'len': SR // 8, 'note': 36 if i % 2 == 0 else 38, 'vel': 90} for i in range(8)], wait=0.4)
        d = track('Drums')['clips'][0]['id']
        run('do piano %d' % d, 'wait 600', 'key cmd + a', 'wait 300'); p = piano()
        if p['drums']:
            f = p['fields']
            check('a kit: Selected in hits, the Piece, no "Plays through"', f['Selected']['text'] == '8 hits' and 'Piece' in f and 'Plays through' not in f, {k: f[k]['text'] for k in f})
            check('...the narrow column (104 px) leaves the names their room', p['infoWidth'] == 104, p['infoWidth'])
            shot('03-drums-1440')
        else:
            print('   (the made-up drummer has no kit in this copy: the drum column is not checked)')
    else:
        print('   (no drummer in the made-up band: the drum column is not checked)')

    print('== the Effects tab: no grip, no close of its own')
    g = track('Guitar'); run('do effects open %d %d' % (g['id'], g['effects'][0]['id']), 'wait 800'); p = fx()
    names = [b['text'] for b in p.get('buttons', [])]
    print('   (panel buttons: %s)' % names)
    check('the effects panel has no Close of its own', 'Close' not in names, names)
    z = dump()['frame']['zone']
    check('...and stands right under the zone\'s bar (no grip above it)', z['occupantRect']['y'] == z['body']['y'], (z['occupantRect'], z['body']))
    shot('04-effects-1440')

    print('== 1240 x 660')
    run('size 1240 660', 'wait 800', 'do piano %d' % clip, 'wait 500', 'key cmd + a', 'wait 300'); p = piano()
    shown = [k for k, v in p['fields'].items() if v['shown']]
    print('   (shown at 660: %s)' % shown)
    check('660 high: the selection\'s fields still show', all(k in shown for k in ('Selected', 'Pitch', 'Start')), shown)
    x, lanes = aligned(); check('...and the notes line up with the lanes', x == lanes, (x, lanes))
    shot('05-editor-1240')
finally:
    lr.stop()

print('%d failed' % len(fails))
