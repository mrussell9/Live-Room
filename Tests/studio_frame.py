# The Studio's frame (step V1 of docs/stage4-plan.md; Design/05-studio.md section 1, 06-studio-lower.md section 1):
# one toolbar row, the corner block, the inspector and the browser, the lower zone with its three tabs, its keys,
# maximise, its heights, and what is kept in studio-view.xml through a restart. A silent test copy with its own data
# folder (Tests/lr.py); a made-up band and made-up tracks; nothing is played or recorded. The plugin's own view is a
# placeholder (LIVEROOM_PLUGIN_PLACEHOLDER).
#   python3 Tests/studio_frame.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/build-art/handoff/studio-frame'
DRIVE = lr.WORK + '/drive-frame'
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
def zone(): return frame()['zone']
def key(k): run('key ' + k, 'wait 300')
def shot(name): run('wait 300', 'shot %s/%s.png' % (SHOTS, name))
def bottom(r): return r['y'] + r['h']
def right(r): return r['x'] + r['w']
def effects():
    f = DRIVE + '/fx.json'
    if os.path.exists(f): os.remove(f)
    run('do effects dump ' + f); return json.load(open(f))
def tracks(): return lr.get('/state')['studio']['tracks']
def track(name): return next(t for t in tracks() if t['name'] == name)
def drag_divider(dy):
    z = zone(); x = z['bounds']['w'] // 3
    run('mouse zone down %d 2' % x, 'mouse zone drag %d %d' % (x, 2 + dy // 2), 'mouse zone drag %d %d' % (x, 2 + dy), 'mouse zone up %d %d' % (x, 2 + dy), 'wait 300')
def click_tab(name, shift=False):
    z = zone(); t = next(t for t in z['tabs'] if t['name'] == name)['rect']
    x, y = t['x'] - z['bounds']['x'] + 10, t['y'] - z['bounds']['y'] + 8
    run('mouse zone down %d %d%s' % (x, y, ' shift' if shift else ''), 'mouse zone up %d %d' % (x, y), 'wait 300')

def regions(label, width, height):
    f = frame(); size = f['size']; z = f['zone']
    # (Revision S1: the transport in the 52 px top bar, the song tabs and tools in the 44 px row under it)
    check('%s: the top bar and the toolbar row, 96 high, the song tabs in the row under the top bar' % label,
          f['transport']['y'] == 0 and f['transport']['h'] == 96 and f['songs']['y'] >= 52 and bottom(f['songs']) <= 96, (f['songs'], f['transport']))
    check('%s: the corner block and the ruler stand right under it' % label, f['corner']['y'] == 96 and f['ruler']['y'] == 96, (f['corner'], f['ruler']))
    check('%s: no status row: the lower zone reaches the foot of the Studio' % label, bottom(z['bounds']) == size['h'], (z['bounds'], size))
    check('%s: the lanes and their scroll bar end on the zone' % label, bottom(f['acrossBar']) == z['bounds']['y'] and bottom(f['lanes']) == f['acrossBar']['y'], (f['lanes'], f['acrossBar'], z['bounds']))
    left = f['inspector']['w'] if f['inspector'] else 0
    rightEdge = f['browser']['x'] if f['browser'] else size['w']
    check('%s: the middle column lies between the side panels' % label, f['headers']['x'] == left and z['bounds']['x'] == left and right(z['bounds']) == rightEdge and right(f['downBar']) == rightEdge, (left, rightEdge, f['headers'], z['bounds']))
    check('%s: the timeline is wide enough to work in' % label, f['lanes']['w'] >= 500, f['lanes'])
    for b in f['buttons']:
        if b['visible']: check('%s: %s lies inside the window' % (label, b['name']), b['rect']['x'] >= 0 and right(b['rect']) <= size['w'] and b['rect']['y'] >= 0, b['rect'])
    return f

os.makedirs(SHOTS, exist_ok=True)
lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml', apple_effects=True)   # (the made-up band: nothing of the real band's session is read)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ['LIVEROOM_PLUGIN_PLACEHOLDER'] = '1'
viewFile = os.path.join(lr.DATA, 'studio-view.xml')
if os.path.exists(viewFile): os.remove(viewFile)
lr.start(wait_for_kit=False); time.sleep(3)
try:
    run('do tab studio', 'size 1440 900', 'wait 800')
    def make_song():   # (a song that was never recorded is not kept through a restart: it is made again)
        for name in ('Rhythm guitar', 'Bass', 'Lead vocals', 'Organ pad'): lr.studio('addTrack', name=name, kind='audio', source='wet', wait=0.3)
        lr.studio('addTrack', name='Melody', kind='midi', wait=0.4)
        lr.studio('addMidiClip', track=track('Melody')['id'], start=0, length=lr.SR * 4, notes=[{'t': i * lr.SR // 2, 'len': lr.SR // 4, 'note': 60 + i, 'vel': 100} for i in range(8)], wait=0.4)
        lr.studio('addEffect', track=track('Lead vocals')['id'], plugin='AUDelay', wait=0.8)
        run('do fit', 'wait 300')
    make_song()

    print('== 1440 x 900, both panels closed')
    f = regions('1440', 1440, 900); z = f['zone']
    check('the zone starts closed: the divider and the bar, 27 high', z['tab'] == 'closed' and z['bounds']['h'] == 27, z)
    check('...its tabs: Song mixer, Editor, Effects', [t['name'] for t in z['tabs']] == ['Song mixer', 'Editor', 'Effects'], z['tabs'])
    check('...the Song mixer tab says what it is for', 'What the band hears live is on the Stage' in z['tabs'][0]['help'], z['tabs'][0]['help'])
    check('the corner counts the rows in view: the five tracks, not the Song master, no copies folded', f['count'] == '5 tracks' and f.get('foldedCopies') == 0, (f['count'], f.get('foldedCopies')))
    names = [b['name'] for b in f['buttons'] if b['visible']]
    check('the corner has + Track, track height and the markers; the toolbar zoom', all(n in names for n in ('Add track', 'Shorter tracks', 'Taller tracks', 'Previous marker', 'Add marker', 'Next marker', 'Zoom out', 'Fit', 'Zoom in')), names)
    corner = f['corner']
    check('...each inside the corner block', all(corner['x'] <= b['rect']['x'] and right(b['rect']) <= right(corner) and corner['y'] <= b['rect']['y'] and bottom(b['rect']) <= bottom(corner)
                                               for b in f['buttons'] if b['name'] in ('Add track', 'Shorter tracks', 'Taller tracks', 'Previous marker', 'Add marker', 'Next marker')), corner)
    check('no side panel is open at first', f['inspector'] is None and f['browser'] is None)
    shot('01-closed-1440')

    print('== the side panels')
    key('i'); f = frame()
    check('I opens the inspector at the left, 240 wide', f['inspector'] and f['inspector']['x'] == 0 and f['inspector']['w'] == 240 and f['inspectorShell']['visible'], f['inspector'])
    key('b'); f = regions('both panels', 1440, 900)
    check('B opens the browser at the right; at 1440 both stay', f['browser'] and right(f['browser']) == f['size']['w'] and f['browser']['w'] == 240 and f['inspector'], (f['inspector'], f['browser']))
    e = f['inspectorEdge']; run('mouse view down %d 300' % (e['x'] + 2), 'mouse view drag %d 300' % (e['x'] + 62), 'mouse view up %d 300' % (e['x'] + 62), 'wait 300')
    check('the inspector\'s edge dragged: 60 wider', frame()['inspectorWidth'] == 300, frame()['inspectorWidth'])
    run('mouse view down %d 300' % (e['x'] + 62), 'mouse view drag %d 300' % (e['x'] + 400), 'mouse view up %d 300' % (e['x'] + 400), 'wait 300')
    check('...never wider than 360', frame()['inspectorWidth'] == 360, frame()['inspectorWidth'])
    shot('02-panels-1440')
    key('b'); check('B again closes the browser', frame()['browser'] is None)

    print('== the lower zone')
    key('x'); z = zone()
    check('X: the Song mixer, at the larger of 258 and 40 % of the window', z['tab'] == 'Song mixer' and z['occupant'] == 'Song mixer' and z['bounds']['h'] == max(258, int(900 * 0.4)), (z['tab'], z['bounds']))
    check('...the mixer under the bar, filling the rest', z['occupantRect']['y'] == z['body']['y'] and bottom(z['occupantRect']) == bottom(z['bounds']), (z['occupantRect'], z['body']))
    shot('03-mixer-1440')
    key('e'); z = zone(); check('E swaps to the Editor; with no clip it says how to open one', z['tab'] == 'Editor' and z['hint'] != '' and z['occupant'] == '', (z['tab'], z['hint']))
    key('e'); check('E again closes the zone', zone()['tab'] == 'closed')
    clip = next(c['id'] for r in dump()['rows'] for c in r['clips'] if r['midi'])
    run('do piano %d' % clip, 'wait 400'); z = zone()
    check('a MIDI clip opened: the Editor tab, the piano roll in it', z['tab'] == 'Editor' and z['occupant'] == 'Editor' and dump()['piano'] is not None, z['tab'])
    piano = dump()['piano']; check('...its time area lines up with the lanes', z['occupantRect']['x'] == frame()['headers']['x'], (z['occupantRect'], frame()['headers']))
    shot('04-editor-1440')
    run('do deselect')
    key('d'); z = zone(); p = effects()
    check('D: the Effects tab, its panel open', z['tab'] == 'Effects' and p['open'], (z['tab'], p['open']))
    check('...the panel right under the zone\'s bar (no grip of its own since V9: the zone\'s divider is the one to drag)', z['occupantRect']['y'] == bottom(z['bar']), (z['occupantRect'], z['bar']))
    run('do effects open %d %d' % (track('Lead vocals')['id'], track('Lead vocals')['effects'][0]['id']), 'wait 500'); p = effects()
    check('...an effect open in it: its plugin has the place', p['placeShown'] and p['place']['live'], p['place'])
    shot('05-effects-1440')
    run('do effects press Bigger', 'wait 500'); f = frame(); p = effects()
    print('   (Bigger: %s; zone %s, lanes %s, tracks seen %s px)' % (p.get('bigger'), f['zone']['bounds'], f['lanes'], f.get('tracksHeight')))
    check('Bigger: the tracks keep at least a medium track\'s height (44 px) above the Song master, under the ruler',
          p.get('bigger') is True and f.get('tracksHeight', 0) >= 44 and f['lanes']['y'] >= 32 + 50, (p.get('bigger'), f.get('tracksHeight'), f['lanes']))
    shot('05b-effects-bigger-1440')
    run('do effects press Smaller', 'wait 500')
    key('x'); p = effects()
    check('X while Effects shows: the mixer takes the zone, the plugin is put away first', zone()['tab'] == 'Song mixer' and not p['open'] and not p['place']['effect'], (p['open'], p['place']['effect']))
    key('shift + d'); z = zone(); p = effects()
    check('Shift D: Effects, maximised', z['tab'] == 'Effects' and z['maximised'] and p['open'], z)
    key('shift + x'); z = zone(); p = effects()
    check('Shift X while Effects is maximised: the mixer, maximised, and no plugin left', z['tab'] == 'Song mixer' and z['maximised'] and not p['open'] and not p['place']['effect'], (z['tab'], z['maximised'], p['place']['effect']))
    f = frame(); z = f['zone']
    check('...maximised, it takes the whole column under the toolbar (the top bar and the toolbar row, 96 high since Revision S1)', z['bounds']['y'] == 96 and bottom(z['bounds']) == f['size']['h'], z['bounds'])
    shot('06-maximised-1440')
    key('shift + x'); z = zone(); check('Shift X again: back to its height', z['tab'] == 'Song mixer' and not z['maximised'] and z['bounds']['h'] == max(258, 360), z)
    key('shift + x'); key('escape'); z = zone(); check('Escape: first a maximised zone is put back', z['tab'] == 'Song mixer' and not z['maximised'], z)
    key('escape'); check('...then the zone closes', zone()['tab'] == 'closed')
    click_tab('Effects'); z = zone(); check('a click on a tab opens it', z['tab'] == 'Effects' and effects()['open'], z['tab'])
    click_tab('Effects'); check('...a click on the tab that shows closes it', zone()['tab'] == 'closed' and not effects()['open'])
    click_tab('Song mixer', shift=True); z = zone(); check('...Shift-click maximises', z['tab'] == 'Song mixer' and z['maximised'], z)
    key('escape')

    print('== heights')
    h = zone()['bounds']['h']; drag_divider(-100); z = zone()
    check('the divider dragged up 100: 100 taller', z['bounds']['h'] == h + 100, (h, z['bounds']['h']))
    key('e'); check('...the Editor keeps its own height', zone()['bounds']['h'] == h, zone()['bounds']['h'])
    key('x'); check('...and the Song mixer its own', zone()['bounds']['h'] == h + 100)
    drag_divider(1000); z = zone(); check('dragged far down below the smallest height: the zone closes', z['tab'] == 'closed', z)
    key('x'); check('...opened again: its usual height', zone()['bounds']['h'] == h)
    drag_divider(-150); run('mouse zone double %d 2' % (zone()['bounds']['w'] // 3), 'wait 300'); check('a double-click on the divider: its usual height again', zone()['bounds']['h'] == h, zone()['bounds']['h'])
    drag_divider(-80); kept = zone()['bounds']['h']
    check('kept in the data folder, never in the song', os.path.exists(viewFile) and 'mixerHeight="%d"' % kept in open(viewFile).read(), open(viewFile).read() if os.path.exists(viewFile) else 'no file')

    print('== a restart')
    lr.stop(); lr.start(wait_for_kit=False); time.sleep(3)
    run('do tab studio', 'size 1440 900', 'wait 800'); f = frame(); z = f['zone']
    check('after a restart: the Song mixer open again at the height it was dragged to', z['tab'] == 'Song mixer' and z['bounds']['h'] == kept, (z['tab'], z['bounds']['h'], kept))
    check('...the inspector open again, as wide as it was', f['inspector'] and f['inspectorWidth'] == 360, (f['inspector'], f['inspectorWidth']))
    key('d'); key('x'); key('x')
    lr.stop(); lr.start(wait_for_kit=False); time.sleep(3)
    run('do tab studio', 'size 1440 900', 'wait 800'); z = zone()
    check('closed, it starts closed', z['tab'] == 'closed', z['tab'])
    key('d'); key('d'); lr.stop(); lr.start(wait_for_kit=False); time.sleep(3)
    run('do tab studio', 'size 1440 900', 'wait 800'); z = zone(); p = effects()
    check('the Effects tab is not opened by a restart (no plugin is made at launch); D is its last tab', z['tab'] == 'closed' and z['last'] == 'Effects' and not p['open'], (z['tab'], z['last']))

    print('== the smallest window, 1240 x 660')
    make_song()
    run('size 1240 660', 'wait 700'); f = regions('1240', 1240, 660)
    check('...the inspector still open', f['inspector'] is not None)
    key('b'); f = frame(); check('...B: the browser, and the inspector gives way (one at a time under 1300)', f['browser'] and f['inspector'] is None, (f['inspector'], f['browser']))
    check('...zoom shows in the toolbar, or has gone into its overflow menu, which then shows (as Tests/studio_toolbar.py; keys and pinch still zoom)', f['toolbar']['zoomShown'] or next(c for c in f['toolbar']['controls'] if c['name'] == 'More')['visible'], f['toolbar'].get('zoomShown'))
    key('x'); run('mouse zone double %d 2' % (zone()['bounds']['w'] // 3), 'wait 300'); z = zone(); check('...X, at its usual height: 258 or 40 % of 660', z['bounds']['h'] == max(258, int(660 * 0.4)), z['bounds'])
    f = regions('1240 with the zone', 1240, 660); check('...and the lanes keep room', f['lanes']['h'] >= 100, f['lanes'])
    shot('07-mixer-1240')
    key('i'); f = frame(); check('...I: the inspector back, the browser gives way', f['inspector'] and f['browser'] is None, (f['inspector'], f['browser']))
    key('x'); shot('08-closed-1240')
    run('size 1440 900', 'wait 700'); key('b'); f = frame()
    check('wide again: B opens the browser beside the inspector', f['inspector'] and f['browser'], (f['inspector'], f['browser']))
    key('x'); shot('09-both-mixer-1440')

    print('== Bigger with many tracks and folders, in a short window (the view lane saw the tracks left 0 px high)')
    for name in ('Kick', 'Snare', 'Overheads', 'Room mic', 'Keys left', 'Keys right', 'Backing vocals', 'Tambourine'):
        lr.studio('addTrack', name=name, kind='audio', source='wet', wait=0.2)
    for folder, inside in (('Drums', ('Kick', 'Snare', 'Overheads', 'Room mic')), ('Keys', ('Keys left', 'Keys right'))):
        lr.studio('addFolder', name=folder, wait=0.3)
        for t in inside: lr.studio('setParent', track=track(t)['id'], folder=track(folder)['id'], wait=0.15)
    print('   (%d tracks)' % len(tracks()))
    for size, heights in (((1240, 660), 'medium'), ((1240, 660), 'large'), ((1440, 900), 'large')):
        run('size %d %d' % size, 'do heights %s' % heights, 'wait 600')
        key('d')
        if not effects()['open']: key('d')
        run('do effects open %d %d' % (track('Lead vocals')['id'], track('Lead vocals')['effects'][0]['id']), 'wait 500')
        if not effects().get('bigger'): run('do effects press Bigger', 'wait 500')
        f = frame(); p = effects()
        print('   (%dx%d, %s tracks: Bigger %s, zone %s, lanes %s, tracks seen %s px)' % (size[0], size[1], heights, p.get('bigger'), f['zone']['bounds'], f['lanes'], f.get('tracksHeight')))
        check('%dx%d, %s tracks, Bigger: at least a medium track seen above the Song master' % (size[0], size[1], heights), p.get('bigger') is True and f.get('tracksHeight', 0) >= 44, f.get('tracksHeight'))
        shot('10-bigger-%d-%s' % (size[0], heights))
        run('do effects press Smaller', 'wait 300'); key('d')
finally:
    lr.stop()
print('%d failed' % len(fails)); sys.exit(1 if fails else 0)
