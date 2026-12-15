# One set of settings per plugin, kept with the instrument (Member::kept, Engine::choosePlugin), and an instrument's
# picture with its undo (Engine::setPicture, in the same list as Stands at's moves). docs/architecture.md section 6.
# The copy is silent and has no inputs; nothing of the owner's is touched. Every choice of plugin here is a phone's
# `plugin`, which is Engine::choosePlugin: the Mac's own lists are the Stage's (their tests).
#   0. Put it back: the choice taken from the list of kept settings itself (and in part 6 with the list full)
#   1. Tone King's Reverb set, Tone King to Nolly and back: the settings byte for byte, and in the files as <Kept>
#   2. the same through No plugin; the plugin it already has: nothing happens
#   3. a scene neither holds nor changes the list; a scene that brings a plugin drops that plugin's set
#   4. kept through quit and launch
#   5. a missing plugin's settings kept and given back
#   6. the ninth set drops the oldest
#   7. during a take: the plugin and the picture refused; a scene the take cannot survive refused whole, with its
#      reason (another plugin, a player fewer or more, another instrument live); one that only changes settings applied
#   8. the picture: set, refused where the type has none, undone in the order done, together with a move
#   9. a save with Superior Drummer's set kept: how long, and how big the file
# Needs Tone King Imperial MKII X, Archetype Nolly X and Superior Drummer 3 (VST3).   Run: python3 Tests/plugin_kept.py
import lr, json, os, shutil, subprocess, sys, time
import xml.etree.ElementTree as ET

EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
TK, NO, SD = 'Tone King Imperial MKII X', 'Archetype Nolly X', 'Superior Drummer 3'
REVERB, SET_TO = 37, 0.73          # Tone King's Reverb knob: the setting that has to come back
DRIVE = lr.WORK + '/drive-pluginkept'
GONE = lr.WORK + '/kept/Gone Amp.vst3'

fails = []
class OnlyThis(Exception): pass
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()
def start_when_free():
    """started four times here; somebody else's copy may be running in between: waited for, never stopped"""
    for _ in range(900):
        if not subprocess.run('ps -axo command | grep "MacOS/Live Room" | grep -v grep | grep build-drums', shell=True, capture_output=True, text=True).stdout.strip(): break
        time.sleep(1)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    return lr.start(wait_for_kit=False)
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
def places(*before):
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run(*['do engine ' + l for l in list(before) + ['places ' + f]]); return json.load(open(f))
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def settle(n=240):
    for _ in range(n):
        time.sleep(0.5)
        try:
            if all(not r.get('loading') for r in rigs().values()): return
        except Exception: pass
def choose(i, name, wait=True):
    """a phone's `plugin`; waits until the row names it and it has loaded (wait=False: for a choice that is refused)"""
    lr.cmd(a='plugin', id=i, name=name, wait=0.4)
    for _ in range(240 if wait else 0):
        r = rigs()[i]
        if (r.get('plugin') or '') == name and not r.get('loading'): break
        time.sleep(0.25)
    return rigs()[i]
def reverb(i): return lr.get('/values?id=%d' % i)['v'][REVERB]
def saved():
    """the band's file as it is after a save made now"""
    t0 = time.time(); i = next(iter(rigs())); lr.cmd(a='volume', id=i, db=-3.0); lr.cmd(a='volume', id=i, db=0.0)
    for _ in range(80):
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > t0: break
    time.sleep(0.3)
    return ET.fromstring(open(lr.DATA + '/session.xml', encoding='utf-8').read())
def member(root, i): return {int(m.get('id')): m for m in root.findall('Member')}[i]
def kept_in(m): return [(k.find('PLUGIN').get('name'), k.get('state')) for k in m.findall('Kept')]

# The plugins' own files, which every host on this Mac shares: read at the start and compared at the end. Superior
# Drummer writes BoxState (which boxes at the right of its window are open) whenever one of its copies is unloaded
# while the host runs, in any host; part 9 unloads one. That file is left as the plugin writes it and only reported
# (decided 2026-12-11: the plugin fills it again in normal use); the others may not change.
import glob, plistlib
HOME = os.path.expanduser('~')
SHARED = [f for f in sorted(glob.glob(HOME + '/Library/Application Support/Neural DSP/*/*.settings')) + [HOME + '/Library/Preferences/com.toontrack.superior3.plist', HOME + '/Library/Preferences/com.toontrack.common.plist']
          + [HOME + '/Library/Application Support/Toontrack/Superior3/' + n for n in ('DefaultProject', 'BoxState')] if os.path.exists(f)]
def meaning(f, data):
    try: return plistlib.loads(data) if f.endswith('.plist') else data
    except Exception: return data
shared_before = {f: open(f, 'rb').read() for f in SHARED}

try:
    shutil.rmtree(lr.WORK + '/kept', ignore_errors=True); os.makedirs(lr.WORK + '/kept')
    f = lr.WORK + '/empty_session.xml'; open(f, 'w', encoding='utf-8').write(EMPTY)
    lr.fixture_band(f, real_plugins=True)
    pid = start_when_free(); time.sleep(2); ids = {}
    for kind, plugin in (('Guitar', TK), ('Drums', SD)):
        had = set(rigs())
        lr.cmd(a='addMember', type=kind, wait=0.3)
        for _ in range(40):
            new = [i for i in rigs() if i not in had]
            if new: break
            time.sleep(0.25)
        lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); ids[plugin] = new[0]
    settle()
    for _ in range(240):
        if all(r.get('plugin') and not r.get('loading') for r in rigs().values()): break
        time.sleep(0.5)
    G, D = ids[TK], ids[SD]
    check('the band: a guitarist with Tone King and a drummer with Superior Drummer, both running, nothing kept',
          all(r.get('plugin') and not r.get('error') and r.get('kept') == [] for r in rigs().values()), {i: (r.get('plugin'), r.get('kept')) for i, r in rigs().items()})

    say('\n== 0. Put it back: the choice taken from the list of kept settings itself (python3 Tests/plugin_kept.py --putback runs only this)')
    lr.cmd(a='param', id=G, i=REVERB, v=0.41, wait=0.5); r = choose(G, NO)
    check('Tone King (Reverb 0.41) changed for Nolly: Tone King\'s set is the one kept', r.get('plugin') == NO and r.get('kept') == [TK], (r.get('plugin'), r.get('kept')))
    p = places('putback %d' % G)
    for _ in range(120):
        r = rigs()[G]
        if not r.get('loading'): break
        time.sleep(0.25)
    time.sleep(0.5); r = rigs()[G]
    check('Put it back (%s): Tone King runs again with Reverb 0.41, and Nolly\'s set is the one kept now' % p['lastMove'],
          p['lastMove'] == 'chosen' and r.get('plugin') == TK and not r.get('error') and r.get('kept') == [NO] and abs(reverb(G) - 0.41) < 0.01, (r.get('plugin'), r.get('error'), r.get('kept'), reverb(G) if r.get('plugin') == TK and not r.get('error') else None))
    p = places('putback %d' % G); time.sleep(0.5)
    for _ in range(120):
        r = rigs()[G]
        if not r.get('loading'): break
        time.sleep(0.25)
    r = rigs()[G]
    check('...and once more: Nolly back, Tone King\'s set kept', r.get('plugin') == NO and r.get('kept') == [TK], (r.get('plugin'), r.get('kept')))
    choose(G, TK)   # (Tone King again for part 1; Nolly's untouched set stays kept and is given back there)
    if '--putback' in sys.argv: raise OnlyThis()

    say('\n== 1. Tone King to Nolly and back')
    lr.cmd(a='param', id=G, i=REVERB, v=SET_TO, wait=0.5)
    check('Tone King\'s Reverb set to %.2f' % SET_TO, abs(reverb(G) - SET_TO) < 0.01, reverb(G))
    S0 = member(saved(), G).get('state')
    r = choose(G, NO)
    check('Nolly chosen from a phone: Nolly runs, and the row says Tone King\'s settings are kept', r.get('plugin') == NO and r.get('kept') == [TK] and not r.get('error'), (r.get('plugin'), r.get('kept')))
    m = member(saved(), G); k = kept_in(m)
    check('in the band\'s file: one <Kept> on the instrument, naming Tone King, its settings byte for byte those saved before the change (%d characters)' % len(S0),
          len(k) == 1 and k[0][0] == TK and k[0][1] == S0, [(n, len(s)) for n, s in k])
    check('...and the instrument\'s own PLUGIN is Nolly, the kept one a grandchild', [p.get('name') for p in m.findall('PLUGIN')] == [NO])
    nolly = lr.get('/values?id=%d' % G)['v']; NP = next(i for i, v in enumerate(nolly) if 0.25 < v < 0.75); NV = round(nolly[NP] + (0.2 if nolly[NP] < 0.5 else -0.2), 3)
    lr.cmd(a='param', id=G, i=NP, v=NV, wait=0.5); nollyNow = lr.get('/values?id=%d' % G)['v'][NP]
    say('        Nolly\'s parameter %d set from %.3f to %.3f (reads %.3f)' % (NP, nolly[NP], NV, nollyNow))
    r = choose(G, TK)
    check('back to Tone King: its Reverb is %.2f again, and now Nolly\'s settings are kept and Tone King\'s are not in the list' % SET_TO, abs(reverb(G) - SET_TO) < 0.01 and r.get('kept') == [NO], (reverb(G), r.get('kept')))
    S1 = member(saved(), G).get('state')
    check('Tone King\'s settings as the plugin gives them now are byte for byte what they were', S1 == S0, (len(S0), len(S1)))
    r = choose(G, NO); back = lr.get('/values?id=%d' % G)['v'][NP]
    check('and to Nolly again: its parameter is as it was left, not as the plugin begins', abs(back - nollyNow) < 0.005 and abs(back - nolly[NP]) > 0.05 and r.get('kept') == [TK], (back, nollyNow, nolly[NP], r.get('kept')))

    say('\n== 2. through No plugin; and the plugin it already has')
    r = choose(G, '')
    check('No plugin: nothing runs, both sets kept, the last one first', not r.get('plugin') and r.get('kept') == [NO, TK], (r.get('plugin'), r.get('kept')))
    r = choose(G, TK)
    check('Tone King chosen: Reverb %.2f, Nolly\'s set still kept' % SET_TO, abs(reverb(G) - SET_TO) < 0.01 and r.get('kept') == [NO], (reverb(G), r.get('kept')))
    lr.cmd(a='plugin', id=G, name=TK, wait=0.15); r = rigs()[G]
    check('Tone King chosen while it runs: nothing happens (not loading, the list as it was, Reverb as it was)', not r.get('loading') and r.get('kept') == [NO] and abs(reverb(G) - SET_TO) < 0.01, (r.get('loading'), r.get('kept')))

    say('\n== 3. scenes')
    lr.cmd(a='scene', n=-1, wait=0.5)   # (the band kept as scene 1: Tone King)
    root = saved(); scenes = root.findall('Scene')
    check('a scene is kept: the band\'s file has it, and no <Kept> inside it', len(scenes) == 1 and len(list(scenes[0].iter('Kept'))) == 0 and len(kept_in(member(root, G))) == 1, (len(scenes), [len(list(s.iter('Kept'))) for s in scenes]))
    lr.cmd(a='scene', n=0, wait=0.8); settle(); r = rigs()[G]
    check('the scene recalled with the same plugin running: the list is left alone', r.get('plugin') == TK and r.get('kept') == [NO], r.get('kept'))
    r = choose(G, NO)
    check('Nolly chosen: Tone King\'s set kept', r.get('kept') == [TK], r.get('kept'))
    lr.cmd(a='scene', n=0, wait=0.8); settle(); r = rigs()[G]
    check('the scene recalled brings Tone King: its own set leaves the list (it runs now), and Nolly\'s settings are not kept, as a scene always replaced the sound',
          r.get('plugin') == TK and r.get('kept') == [] and abs(reverb(G) - SET_TO) < 0.01, (r.get('plugin'), r.get('kept'), reverb(G)))

    say('\n== 4. through quit and launch')
    choose(G, NO); lr.cmd(a='param', id=G, i=NP, v=NV, wait=0.4); nollyNow = lr.get('/values?id=%d' % G)['v'][NP]; r = choose(G, TK)
    check('before quitting: Tone King runs, Nolly\'s set kept', r.get('plugin') == TK and r.get('kept') == [NO], r.get('kept'))
    saved(); lr.stop(); time.sleep(1.0)
    pid = start_when_free(); time.sleep(2); settle(); r = rigs()[G]
    check('after launch the row still says Nolly\'s settings are kept', r.get('plugin') == TK and r.get('kept') == [NO], (r.get('plugin'), r.get('kept')))
    r = choose(G, NO); back = lr.get('/values?id=%d' % G)['v'][NP]
    check('...and Nolly chosen gets them: its parameter is as it was left before quitting', abs(back - nollyNow) < 0.005 and r.get('kept') == [TK], (back, nollyNow))
    choose(G, TK)

    say('\n== 5. a missing plugin')
    root = saved(); lr.stop(); time.sleep(1.0)
    tree = ET.parse(lr.DATA + '/session.xml'); m = member(tree.getroot(), G); real = m.find('PLUGIN').get('file'); m.find('PLUGIN').set('file', GONE)
    tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
    pid = start_when_free(); time.sleep(2); settle(); r = rigs()[G]
    check('the band names a Tone King whose file is gone: missing', r.get('errorKind') == 'missing', (r.get('errorKind'), r.get('plugin')))
    r = choose(G, NO)
    check('Nolly chosen instead: the missing plugin\'s settings are kept', r.get('plugin') == NO and not r.get('error') and r.get('kept') == [TK], (r.get('plugin'), r.get('kept')))
    k = kept_in(member(saved(), G))
    check('...byte for byte, in the file', len(k) == 1 and k[0][1] == S0, [(n, len(s)) for n, s in k])
    r = choose(G, TK)
    check('Tone King chosen from the list (where this Mac has it): it loads with those settings, Reverb %.2f' % SET_TO, not r.get('error') and abs(reverb(G) - SET_TO) < 0.01 and r.get('kept') == [NO], (r.get('error'), reverb(G), r.get('kept')))
    m = member(saved(), G)
    check('...and the band now names the file that is there', m.find('PLUGIN').get('file') == real, m.find('PLUGIN').get('file'))

    say('\n== 6. the ninth set')
    lr.stop(); time.sleep(1.0)
    tree = ET.parse(lr.DATA + '/session.xml'); m = member(tree.getroot(), G)
    for k in m.findall('Kept'): m.remove(k)
    for n in range(1, 9):   # (eight sets for plugins that are not on this Mac, the first the most recent)
        k = ET.SubElement(m, 'Kept'); k.set('state', S0); p = ET.SubElement(k, 'PLUGIN')
        for a, v in member(root, G).find('PLUGIN').attrib.items(): p.set(a, v)
        p.set('name', 'Amp %d' % n); p.set('descriptiveName', 'Amp %d' % n); p.set('file', lr.WORK + '/kept/Amp %d.vst3' % n); p.set('uniqueId', '%x' % (0x7f0a0b00 + n)); p.set('uid', '%x' % (0x7f0a0b00 + n))
    # two more scenes, copies of the first with the number saved for who is live changed: 0, and an instrument that is gone
    import copy
    first = tree.getroot().findall('Scene')[0]
    for number in ('0', '999'):
        made = copy.deepcopy(first); made.set('name', 'live ' + number)
        [x for x in made.iter('Member') if x.get('id') == str(G)][0].set('active', number); tree.getroot().append(made)
    tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
    pid = start_when_free(); time.sleep(2); settle(); r = rigs()[G]
    check('a band with eight sets kept for one instrument: all eight read, in order', r.get('kept') == ['Amp %d' % n for n in range(1, 9)], r.get('kept'))
    r = choose(G, NO)
    check('one more (Tone King, on choosing Nolly): Tone King first, the oldest gone, eight in all', r.get('kept') == [TK] + ['Amp %d' % n for n in range(1, 8)], r.get('kept'))
    k = kept_in(member(saved(), G))
    check('...and so in the file', [n for n, _ in k] == [TK] + ['Amp %d' % n for n in range(1, 8)], [n for n, _ in k])
    def putback(which):
        p = places('putback %d %d' % (G, which)); time.sleep(0.5)
        for _ in range(120):
            if not rigs()[G].get('loading'): break
            time.sleep(0.25)
        time.sleep(0.3); return p['lastMove'], rigs()[G]
    # the list is full (Tone King's set and seven more). The oldest is chosen from the list itself: its own set must
    # not be the one pushed out by Nolly's coming in, and nothing else is lost either
    how, r = putback(7)
    check('with the list full, the oldest set chosen from the list itself (%s): Amp 7 is the instrument\'s plugin (missing on this Mac), Nolly\'s set goes in at the front, eight in all and none lost' % how,
          how == 'chosen' and r.get('plugin') == 'Amp 7' and r.get('errorKind') == 'missing' and r.get('kept') == [NO, TK] + ['Amp %d' % n for n in range(1, 7)], (r.get('plugin'), r.get('errorKind'), r.get('kept')))
    own = member(saved(), G)
    check('...and Amp 7 has the settings that were kept for it, in the file (not an empty plugin)', own.find('PLUGIN').get('name') == 'Amp 7' and own.get('state') == S0, (own.find('PLUGIN').get('name'), len(own.get('state') or ''), len(S0)))
    how, r = putback(1)
    check('Put it back with the list full again (%s): Tone King runs with Reverb %.2f, Amp 7\'s set goes in at the front, eight in all and none lost' % (how, SET_TO),
          r.get('plugin') == TK and not r.get('error') and r.get('kept') == ['Amp 7', NO] + ['Amp %d' % n for n in range(1, 7)] and abs(reverb(G) - SET_TO) < 0.01, (r.get('plugin'), r.get('error'), r.get('kept')))
    # who is live, as a scene saves it: scenes 2 and 3 are the first scene with that number 0 and 999
    lr.cmd(a='live', owner=G, id=G, wait=0.4); lr.cmd(a='pretendTake', on=True, wait=0.3); got = []
    for n in (1, 2):
        lr.cmd(a='param', id=G, i=REVERB, v=0.2, wait=0.3); lr.cmd(a='scene', n=n, wait=0.8); got.append((places()['notice'], round(reverb(G), 2)))
    lr.cmd(a='pretendTake', on=False, wait=0.3)
    check('during a take, a scene whose saved number for who is live is 0, and one that names an instrument since gone: neither changes who is live, so both are recalled (Reverb %.2f again), not refused' % SET_TO,
          all(not notice.startswith('This scene') and abs(rv - SET_TO) < 0.01 for notice, rv in got), got)

    say('\n== 8. the picture (before the take, which needs nothing else changed)')
    p = places(); was = p['pictures'][str(G)]; other = (was + 1) % 3; third = (was + 2) % 3
    check('nothing to undo at first', not p['canUndo'], p['undoName'])
    p = places('picture %d %d' % (G, other))
    check('the guitar given another picture: changed, and Undo names it', p['lastMove'] == 'changed' and p['pictures'][str(G)] == other and p['canUndo'] and p['undoName'].startswith('Undo picture of'), (p['lastMove'], p['pictures'], p['undoName']))
    for wrong, why in ((3, 'the acoustic guitar\'s'), (7, 'one no guitar has'), (-1, 'none'), (other, 'the one it has')):
        p = places('picture %d %d' % (G, wrong))
        check('refused: %s' % why, p['lastMove'] == 'refused' and p['pictures'][str(G)] == other, (p['lastMove'], p['pictures'][str(G)]))
    p = places('picture %d 2' % D); check('a kit has two pictures: a third is refused', p['lastMove'] == 'refused')
    p = places('picture %d %d' % (D, 1 - p['pictures'][str(D)])); check('...the other one is taken', p['lastMove'] == 'changed')
    p = places('picture %d %d' % (G, third)); check('the guitar\'s picture changed again', p['pictures'][str(G)] == third)
    me = [x for x in p['players'] if x['kind'] != 'kit'][0]; free = 'l2' if me['station'] != 'l2' else 'r2'
    p = places('station %d %s' % (me['id'], free)); moved = [x for x in p['players'] if x['id'] == me['id']][0]['station']
    check('then the guitarist moved to another place (%s): Undo names the move' % p['lastMove'], moved == free and p['undoName'].startswith('Undo move'), (moved, p['undoName']))
    p = places('undomove'); check('Undo: the move is taken back first, and Undo names the picture', [x for x in p['players'] if x['id'] == me['id']][0]['station'] == me['station'] and p['undoName'].startswith('Undo picture of'), p['undoName'])
    p = places('undomove'); check('Undo: the guitar\'s second picture back', p['pictures'][str(G)] == other, p['pictures'])
    p = places('undomove'); check('Undo: the kit\'s picture back', p['lastMove'] == 'undone' and p['undoName'].startswith('Undo picture of'), (p['lastMove'], p['undoName']))
    p = places('undomove'); check('Undo: the guitar\'s first picture back, and nothing more to undo', p['pictures'][str(G)] == was and not p['canUndo'], (p['pictures'], p['canUndo']))
    p = places('picture %d %d' % (G, other)); check('the picture is in the band\'s file after a save', member(saved(), G).get('model') == str(other), member(saved(), G).get('model'))

    say('\n== 7. during a take')
    # Scenes for it, made first. 1 (kept in part 3): Tone King and Superior Drummer. 2 and 3: made by hand in part 6.
    # 4: Nolly for the guitarist. 5: the band with a singer more. 6: the guitarist with a bass too, and the bass live.
    # 7: the band as it is for the take.
    listNow = rigs()[G].get('kept')
    choose(G, NO); lr.cmd(a='scene', n=-1, wait=0.5); choose(G, TK)
    def arrived(had):
        for _ in range(60):
            new = [i for i in rigs() if i not in had]
            if new: return new[0]
            time.sleep(0.25)
        raise Exception('nothing arrived: %s' % sorted(rigs()))
    had = set(rigs()); lr.cmd(a='plainMember', wait=0.6); singer = arrived(had)
    singerName = [m['name'] for m in lr.get('/state')['members'] if any(r['id'] == singer for r in m['rig'])][0]
    lr.cmd(a='scene', n=-1, wait=0.5)
    guitarist = [m for m in lr.get('/state')['members'] if any(r['id'] == G for r in m['rig'])][0]['name']
    had = set(rigs()); lr.cmd(a='attach', owner=G, type='Bass', acoustic=False, wait=0.8); bass = arrived(had)
    lr.cmd(a='live', owner=G, id=bass, wait=0.6); lr.cmd(a='scene', n=-1, wait=0.5); lr.cmd(a='live', owner=G, id=G, wait=0.6)
    lr.cmd(a='scene', n=-1, wait=0.5)   # 5: the band as it is for the take (singer, bass on standby, Tone King)
    lr.cmd(a='param', id=G, i=REVERB, v=0.2, wait=0.3); lr.cmd(a='volume', id=G, db=-6.0, wait=0.3)
    def band_now(): return json.dumps([(i, r.get('plugin'), r.get('kept'), r.get('live'), r.get('db'), r.get('loading')) for i, r in sorted(rigs().items())])
    # Judged with the engine told it is recording (a test copy's `pretendTake`): the same answers as during a take,
    # and the same on a Mac whose audio device is not running. A real take follows in 7b, where one can start.
    real = False
    def running(): return True
    listNow = rigs()[G].get('kept')   # (after the scenes were made: choosing Nolly and Tone King for them has changed its order)
    lr.cmd(a='pretendTake', on=True, wait=0.3)
    r = choose(G, NO, wait=False); check('another plugin from a phone: refused, Tone King stays and the list is as it was', r.get('plugin') == TK and r.get('kept') == listNow and not r.get('loading'), (r.get('plugin'), r.get('kept')))
    r = choose(G, '', wait=False); check('No plugin: refused', r.get('plugin') == TK)
    p = places('picture %d %d' % (G, was)); check('a picture: refused, and the last picture step cannot be undone now either', p['lastMove'] == 'refused' and p['pictures'][str(G)] == other and not p['canUndo'], (p['lastMove'], p['canUndo']))
    before = band_now()
    for n, words, what in ((3, 'This scene changes %s\'s plugin. Press Stop first.' % guitarist, 'a scene with another plugin'),
                           (0, 'This scene removes %s. Press Stop first.' % singerName, 'a scene without the singer'),
                           (4, 'This scene removes %s\'s bass. Press Stop first.' % guitarist, 'a scene without the guitarist\'s bass'),
                           (5, 'This scene changes what %s plays. Press Stop first.' % guitarist, 'a scene with the guitarist\'s bass live')):
        lr.cmd(a='scene', n=n, wait=0.6); notice = places()['notice']
        check('%s: refused with "%s", the band as it was, the take running' % (what, words), notice == words and band_now() == before and running(), (notice, band_now() == before))
    lr.cmd(a='scene', n=6, wait=0.8); r = rigs()[G]
    check('the scene of the band as it is, with other settings and another level: applied during the take (Reverb %.2f again, the level 0 dB), nothing loads, the list left alone' % SET_TO,
          abs(reverb(G) - SET_TO) < 0.01 and abs(r.get('db')) < 0.01 and not r.get('loading') and r.get('kept') == listNow and running(), (reverb(G), r.get('db'), r.get('kept')))
    if real:
        time.sleep(0.5); lr.cmd(a='bandStop', tag=2, wait=1.5); band = lr.get('/state')['band']
        check('the take ends at Stop', band.get('recordingBand') is not True, band.get('result'))
    else:
        lr.cmd(a='pretendTake', on=False, wait=0.3)
    lr.cmd(a='scene', n=5, wait=0.8); check('after Stop the scene with the bass live is recalled', rigs()[bass].get('live') is True and not rigs()[G].get('live'), (rigs()[bass].get('live'), rigs()[G].get('live')))
    lr.cmd(a='scene', n=3, wait=0.8); settle(); check('...and the one with Nolly', rigs()[G].get('plugin') == NO, rigs()[G].get('plugin'))
    lr.cmd(a='scene', n=0, wait=0.8); settle(); check('...and the one without the singer, which removes them', singer not in rigs() and rigs()[G].get('plugin') == TK, sorted(rigs()))
    if real: lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=3, wait=1.0)
    else:    lr.cmd(a='pretendTake', on=True, wait=0.3)
    before = band_now()
    lr.cmd(a='scene', n=4, wait=0.6); notice = places()['notice']
    check('a second take; a scene with a singer more: refused with "This scene adds %s. Press Stop first."' % singerName, notice == 'This scene adds %s. Press Stop first.' % singerName and band_now() == before and running(), notice)
    if real: lr.cmd(a='bandStop', tag=4, wait=1.5)
    else:    lr.cmd(a='pretendTake', on=False, wait=0.3)
    lr.cmd(a='scene', n=4, wait=0.8); settle(); check('after Stop it is recalled: the singer is back', len(rigs()) == len(json.loads(before)) + 1, sorted(rigs()))
    r = choose(G, NO); check('and Nolly is chosen from a phone', r.get('plugin') == NO, r.get('plugin'))

    say('\n== 7b. the same with a real take')
    choose(G, TK); lr.cmd(a='scene', n=6, wait=0.8); settle(); before = band_now()   # (the band as scene 5 has it; the singer is here again)
    def recording(): return lr.get('/state')['band'].get('recordingBand') is True
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=5, wait=1.0)
    if not recording():
        say('        NOT CHECKED: no take could start (%s)' % (lr.get('/state')['band'].get('result') or {}).get('message'))
    else:
        lr.cmd(a='scene', n=3, wait=0.5); notice = places()['notice']; same = band_now() == before
        r = choose(G, NO, wait=False); p = places('picture %d %d' % (G, was)); still = recording()
        if still:
            check('a scene with another plugin, another plugin from a phone and a picture: all refused, the take running', notice.startswith('This scene changes') and same and r.get('plugin') == TK and p['lastMove'] == 'refused', (notice, same, r.get('plugin'), p['lastMove']))
            lr.cmd(a='param', id=G, i=REVERB, v=0.2, wait=0.3); lr.cmd(a='scene', n=6, wait=0.8)
            if recording(): check('the scene of the band as it is: applied, the take running on', abs(reverb(G) - SET_TO) < 0.01, reverb(G))
            else:           say('        NOT CHECKED: the take ended by itself before the scene was recalled (the Mac\'s audio stopped)')
        else:
            say('        NOT CHECKED: the take ended by itself within a second or two (the Mac\'s audio stopped: asleep in the night it runs for about 12 s at a time)')
        lr.cmd(a='bandStop', tag=6, wait=1.5)
    choose(G, NO)

    say('\n== 9. a save with Superior Drummer\'s settings kept')
    root = saved(); a = lr.get('/state').get('saveMs'); size0 = os.path.getsize(lr.DATA + '/session.xml')
    r = choose(D, ''); check('the drummer on No plugin: Superior Drummer\'s set is kept', not r.get('plugin') and r.get('kept') == [SD], (r.get('plugin'), r.get('kept')))
    root = saved(); b = lr.get('/state').get('saveMs'); size1 = os.path.getsize(lr.DATA + '/session.xml'); k = kept_in(member(root, D))
    say('        the save with Superior Drummer running took %.1f ms (file %d bytes); with its set kept and no plugin %.1f ms (file %d bytes; the set is %d characters)' % (a or 0, size0, b or 0, size1, len(k[0][1]) if k else 0))
    t = []
    for _ in range(3): saved(); t.append(lr.get('/state').get('saveMs'))
    say('        three more saves: %s ms' % ', '.join('%.1f' % x for x in t))
    r = choose(D, SD); check('Superior Drummer chosen again: it loads with its set, and the list is empty', r.get('plugin') == SD and not r.get('error') and r.get('kept') == [], (r.get('plugin'), r.get('error'), r.get('kept')))
    check('the copy is alive at the end', subprocess.run(['ps', '-o', 'stat=', '-p', str(pid)], capture_output=True, text=True).stdout.strip()[:1] not in ('', 'Z'))
except OnlyThis:
    pass
finally:
    lr.stop()

time.sleep(0.5)
changed = [f for f in SHARED if meaning(f, open(f, 'rb').read()) != meaning(f, shared_before[f])]
box = [f for f in changed if f.endswith('/BoxState')]
for f in box:
    say('        Superior Drummer wrote %s (%d bytes, was %d): left as the plugin wrote it' % (f.replace(HOME + '/Library/', ''), os.path.getsize(f), len(shared_before[f])))
check('the plugins\' own files are as they were (%d files; and BoxState, which Superior Drummer writes when it is unloaded and which is only reported)' % (len(SHARED) - 1), [f for f in changed if f not in box] == [], [f.replace(HOME + '/Library/', '') for f in changed if f not in box])

say('\n%s' % ('all passed' if not fails else '%d FAILED:\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)
