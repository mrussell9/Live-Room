# Edited settings kept before a preset is loaded over them, and put back (Member::edited, Engine::keepEdited,
# Engine::putEditedBack; the phones' `preset` in Remote.cpp). The review's finding: loading a preset over an edited
# one dropped the edits without a word. The copy is silent and has no inputs; nothing of the owner's is touched.
# Every preset here is loaded by a phone's `preset`; the Stage's own menu (PlayerScreen::loadPreset) is the
# ux-designer's and has its own test.
#   1. Tone King: a preset over an unchanged preset keeps nothing; over a changed one keeps it, with the name of the
#      preset it came from; put back value for value and, in the band's file, byte for byte; a second time: nothing
#   2. put back with the settings there now changed too: they are kept in turn, and come back as well; the name
#      taken from the kept set itself (the string that is moved from)
#   3. during a take (pretended), an amp: a phone's preset is loaded and keeps the changed one, and it is put back
#      (Engine::presetLoadAllowed: the one rule for the Mac's menu, the phones and put back)
#   4. the set goes with the plugin, and nothing of it is written with the band
#   4b. a scene that leaves the settings as they are leaves the set; one that hands over other settings takes it
#   5. Superior Drummer: the kit it arrives with, which the plugin itself marks as changed, is not kept (nobody
#      changed it: Member::arrivedState); a kit with a drum's level changed, another kit preset loaded over it, put
#      back; during a take a kit preset, put back and another drum are refused, a level is not
#   6. a second Superior Drummer, newly arrived, with a drum turned down before its first kit preset: kept
#   7. a scene that would give Superior Drummer another kit, or another drum in one place, is refused whole during a
#      take with its reason (Engine::sceneRefusedNow; docs/architecture.md section 5); the same kit with another
#      level is recalled; outside a take all of them are. Through the test copy's `scene`, which is
#      Engine::recallScene as the keys and the setlist's buttons are (those are Tests/plugin_edges.py's)
# Needs Tone King Imperial MKII X (with its preset files), Archetype Nolly X and Superior Drummer 3 (VST3).
# Run: python3 Tests/plugin_edited.py
import lr, json, os, shutil, subprocess, sys, time
import xml.etree.ElementTree as ET

EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
TK, NO, SD = 'Tone King Imperial MKII X', 'Archetype Nolly X', 'Superior Drummer 3'
REVERB = 37                        # Tone King's Reverb knob: the edit that has to come back
DRIVE = lr.WORK + '/drive-pluginedited'

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()
def start_when_free():
    """somebody else's copy may be running: waited for, never stopped"""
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
def engine(line):
    """one engine verb of the test driver; what the engine answered (lastMove)"""
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run('do engine ' + line, 'do engine places ' + f); time.sleep(0.4); return json.load(open(f))['lastMove']
def places():
    """the engine's own account (the test driver's places dump): `notice` is what it last said to the band"""
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run('do engine places ' + f); return json.load(open(f))
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def kept(i): r = rigs()[i]; return (r.get('edited'), r.get('editedName'))
def values(i): return lr.get('/values?id=%d' % i)
def same(a, b): return len(a) == len(b) and all(abs(x - y) < 0.002 for x, y in zip(a, b))
def choose(i, name):
    lr.cmd(a='plugin', id=i, name=name, wait=0.4)
    for _ in range(240):
        r = rigs()[i]
        if (r.get('plugin') or '') == name and not r.get('loading'): break
        time.sleep(0.25)
    time.sleep(0.5); return rigs()[i]
def preset(i, n, wait=20):
    """a phone's `preset`; waits until the plugin says it has that one"""
    lr.cmd(a='preset', id=i, n=n, wait=0.3)
    for _ in range(wait * 4):
        v = values(i)
        if v.get('preset') == n: break
        time.sleep(0.25)
    time.sleep(0.3); return values(i)
def turn(i, v):
    lr.cmd(a='param', id=i, i=REVERB, v=v, wait=0.5); return values(i)
def saved():
    """the band's file as it is after a save made now"""
    t0 = time.time(); i = next(iter(rigs())); lr.cmd(a='volume', id=i, db=-3.0); lr.cmd(a='volume', id=i, db=0.0)
    for _ in range(80):
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > t0: break
    time.sleep(0.3)
    return ET.fromstring(open(lr.DATA + '/session.xml', encoding='utf-8').read())
def member(root, i): return {int(m.get('id')): m for m in root.findall('Member')}[i]

# The plugins' own files, which every host on this Mac shares: read at the start and compared at the end. BoxState
# is left as Superior Drummer writes it and only reported (decided 2026-12-11); the others may not change.
import glob, plistlib
HOME = os.path.expanduser('~')
SHARED = [f for f in sorted(glob.glob(HOME + '/Library/Application Support/Neural DSP/*/*.settings')) + [HOME + '/Library/Preferences/com.toontrack.superior3.plist', HOME + '/Library/Preferences/com.toontrack.common.plist']
          + [HOME + '/Library/Application Support/Toontrack/Superior3/' + n for n in ('DefaultProject', 'BoxState')] if os.path.exists(f)]
def meaning(f, data):
    try: return plistlib.loads(data) if f.endswith('.plist') else data
    except Exception: return data
shared_before = {f: open(f, 'rb').read() for f in SHARED}

try:
    f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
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
    for _ in range(240):
        time.sleep(0.5)
        if all(r.get('plugin') and not r.get('loading') for r in rigs().values()): break
    G, D = ids[TK], ids[SD]
    check('the band: a guitarist with Tone King and a drummer with Superior Drummer, both running, nothing to put back',
          all(r.get('plugin') and not r.get('error') and r.get('edited') is False and r.get('editedName') == '' for r in rigs().values()),
          {i: (r.get('plugin'), r.get('error'), r.get('edited'), r.get('editedName')) for i, r in rigs().items()})
    names = [p['name'] for p in lr.get('/params?id=%d' % G).get('presets', [])]

    if len(names) < 3:
        say('\n        NOT CHECKED: Tone King has %d preset files on this Mac; parts 1 to 4 need three' % len(names))
    else:
        A, B, C = 0, 1, 2
        say('\n== 1. Tone King: kept before a preset is loaded over changed settings, and put back')
        v = values(G); say('        as it arrives: preset %s, changed %s' % (v.get('preset'), v.get('presetEdited')))
        v = preset(G, A); first = kept(G)
        check('a phone loads "%s"' % names[A], v.get('preset') == A and v.get('presetEdited') is False, (v.get('preset'), v.get('presetEdited')))
        say('        the settings the plugin arrived with %s' % ('matched no preset: kept, with no name %r' % (first,) if first[0] else 'were a preset as its file has it: nothing kept'))
        choose(G, NO); r = choose(G, TK); v = values(G)
        check('to Nolly and back: Tone King has "%s" again (its kept settings), and nothing to put back' % names[A], r.get('plugin') == TK and v.get('preset') == A and kept(G) == (False, ''), (r.get('plugin'), v.get('preset'), kept(G)))
        v = preset(G, B)
        check('"%s" loaded over an unchanged "%s": nothing is kept, nothing would have been lost' % (names[B], names[A]), v.get('preset') == B and kept(G) == (False, ''), (v.get('preset'), kept(G)))
        to = 0.73 if abs(v['v'][REVERB] - 0.73) > 0.1 else 0.31
        v1 = turn(G, to); V1 = v1['v']
        check('Reverb turned to %.2f: the plugin has "%s", changed' % (to, names[B]), v1.get('preset') == B and v1.get('presetEdited') is True and abs(V1[REVERB] - to) < 0.01, (v1.get('preset'), v1.get('presetEdited'), V1[REVERB]))
        S1 = member(saved(), G).get('state')
        v = preset(G, C)
        check('a phone loads "%s" over it: it is loaded, and the changed "%s" is kept by its name' % (names[C], names[B]),
              v.get('preset') == C and v.get('presetEdited') is False and kept(G) == (True, names[B]) and not same(v['v'], V1), (v.get('preset'), v.get('presetEdited'), kept(G)))
        m = member(saved(), G)
        check('nothing of it is written with the band (the member has its plugin, its settings and no more than before)',
              not any('dited' in k for k in m.attrib) and not any('dited' in c.tag for c in m.iter()), ([k for k in m.attrib if 'dited' in k], [c.tag for c in m.iter() if 'dited' in c.tag]))
        move = engine('editedback %d' % G); v = values(G)
        check('put back (%s): every value as it was, "%s" changed again, and nothing more to put back' % (move, names[B]),
              move == 'back' and same(v['v'], V1) and v.get('preset') == B and v.get('presetEdited') is True and kept(G) == (False, ''),
              (move, v.get('preset'), v.get('presetEdited'), kept(G), [(i, a, b) for i, (a, b) in enumerate(zip(v['v'], V1)) if abs(a - b) >= 0.002][:6]))
        S = member(saved(), G).get('state')
        check('and in the band\'s file the settings are byte for byte the ones from before the preset (%d characters)' % len(S1 or ''), bool(S1) and S == S1, (len(S or ''), len(S1 or '')))
        move = engine('editedback %d' % G); v = values(G)
        check('put back a second time: nothing, and nothing changes', move == 'nothing' and same(v['v'], V1), move)

        say('\n== 2. put back over settings that are changed too: kept in turn')
        v = preset(G, C); to2 = 0.22 if abs(v['v'][REVERB] - 0.22) > 0.1 else 0.55
        v2 = turn(G, to2); V2 = v2['v']
        check('"%s" loaded again (the changed "%s" kept again) and its Reverb turned to %.2f' % (names[C], names[B], to2),
              v2.get('preset') == C and v2.get('presetEdited') is True and kept(G) == (True, names[B]) and not same(V1, V2), (v2.get('preset'), v2.get('presetEdited'), kept(G)))
        move = engine('editedback %d as %s' % (G, names[C])); v = values(G)
        check('put back, saying what is there now is a changed "%s": "%s" is back as it was, and "%s" is the one kept' % (names[C], names[B], names[C]),
              move == 'back' and same(v['v'], V1) and v.get('preset') == B and kept(G) == (True, names[C]), (move, v.get('preset'), kept(G)))
        move = engine('editedback %d' % G); v = values(G)
        check('and put back once more: the changed "%s" with its Reverb at %.2f, nothing kept' % (names[C], to2),
              move == 'back' and same(v['v'], V2) and v.get('preset') == C and v.get('presetEdited') is True and kept(G) == (False, ''), (move, v.get('preset'), v.get('presetEdited'), kept(G)))
        move = engine('keepedited %d My own name' % G)
        check('kept by hand under a name (%s)' % move, move == 'kept' and kept(G) == (True, 'My own name'), kept(G))
        move = engine('editedback %d as same' % G); v = values(G)
        check('put back with the name taken from the kept set itself: the name survives (it is copied before the set is moved)',
              move == 'back' and kept(G) == (True, 'My own name') and same(v['v'], V2), (move, kept(G)))

        say('\n== 3. during a take (pretended): an amp\'s presets and its edited set are not held back')
        lr.cmd(a='pretendTake', on=True, wait=0.3)
        try:
            v3 = turn(G, to); V3 = v3['v']
            v = preset(G, B)
            check('a phone loads "%s" over the changed "%s" during the take: loaded, and the changed one kept (the set kept by hand gives way)' % (names[B], names[C]),
                  v.get('preset') == B and v.get('presetEdited') is False and kept(G) == (True, names[C]) and not same(v['v'], V3), (v.get('preset'), v.get('presetEdited'), kept(G)))
            move = engine('editedback %d' % G); v = values(G)
            check('put back during the take (%s): the changed "%s" with Reverb %.2f is there again, nothing more to put back' % (move, names[C], to),
                  move == 'back' and same(v['v'], V3) and v.get('preset') == C and v.get('presetEdited') is True and kept(G) == (False, ''), (move, v.get('preset'), v.get('presetEdited'), kept(G)))
            move = engine('keepedited %d In the take' % G)
            check('keeping by hand during the take (it only reads)', move == 'kept' and kept(G) == (True, 'In the take') and same(values(G)['v'], V3), (move, kept(G)))
        finally:
            lr.cmd(a='pretendTake', on=False, wait=0.3)
        move = engine('editedback %d' % G); v = turn(G, to2)
        check('after Stop: put back once more, and Reverb turned to %.2f again for the parts below' % to2, move == 'back' and kept(G) == (False, '') and same(v['v'], V2), (move, kept(G)))

        say('\n== 4. the set goes with the plugin')
        move = engine('keepedited %d Before Nolly' % G); had = kept(G)
        r = choose(G, NO); gone = kept(G); move2 = engine('editedback %d' % G)
        check('Nolly chosen: Tone King\'s set is gone, and put back does nothing', had == (True, 'Before Nolly') and r.get('plugin') == NO and gone == (False, '') and move2 == 'nothing', (had, r.get('plugin'), gone, move2))
        r = choose(G, TK); v = values(G)
        check('Tone King chosen again: its settings come back as kept with the instrument (Reverb %.2f), still nothing to put back' % to2, r.get('plugin') == TK and same(v['v'], V2) and kept(G) == (False, ''), (r.get('plugin'), kept(G)))

        say('\n== 4b. a scene: the set stays while the scene leaves the settings as they are, and goes when it hands over others')
        lr.cmd(a='scene', n=-1, wait=0.8)   # (the band kept as scene 1, Tone King as it is now)
        move = engine('keepedited %d Before the scene' % G)
        lr.cmd(a='scene', n=0, wait=1.0); v = values(G)
        check('the scene recalled with the settings it would bring already there: the set stays', move == 'kept' and kept(G) == (True, 'Before the scene') and same(v['v'], V2), (move, kept(G)))
        turn(G, to); move = engine('keepedited %d Two steps back' % G); had = kept(G)
        lr.cmd(a='scene', n=0, wait=1.0); v = values(G); gone = kept(G); move2 = engine('editedback %d' % G)
        check('Reverb turned, a set kept, the scene recalled: the scene\'s settings are there (Reverb %.2f), the set is gone and put back does nothing' % to2,
              had == (True, 'Two steps back') and same(v['v'], V2) and gone == (False, '') and move2 == 'nothing' and same(values(G)['v'], V2), (had, gone, move2, v['v'][REVERB]))

    say('\n== 5. Superior Drummer: a changed kit, another kit preset over it, put back')
    for _ in range(120):
        v = values(D)
        if (v.get('presetCount') or 0) >= 2 and v.get('kitValid'): break
        time.sleep(0.5)
    if (v.get('presetCount') or 0) < 2 or not v.get('kitValid'):
        say('        NOT CHECKED: Superior Drummer shows %s kit presets (kit readable: %s)' % (v.get('presetCount'), v.get('kitValid')))
    else:
        kits = [p['name'] for p in lr.get('/params?id=%d' % D).get('presets', [])]
        say('        as it arrives: kit "%s" (preset %s of %d), changed %s' % (v.get('presetName'), v.get('preset'), v.get('presetCount'), v.get('presetEdited'))); arrived = v
        K1 = 0 if v.get('preset') != 0 else 1; K2 = next(n for n in range(len(kits)) if n != K1 and kits[n] != kits[K1])
        t0 = time.time(); v = preset(D, K1, wait=60); first = kept(D)
        check('a phone loads the kit "%s" (%.1f s)' % (kits[K1], time.time() - t0), v.get('preset') == K1 and v.get('presetName') == kits[K1], (v.get('preset'), v.get('presetName'), v.get('presetEdited')))
        check('the kit the plugin arrived with ("%s", marked as changed by the plugin itself) is not kept: nobody changed it' % arrived.get('presetName'), first == (False, ''), first)
        piece = next((p for p in v.get('kit', []) if not p.get('empty') and p.get('db') is not None), None)
        if piece is None:
            say('        NOT CHECKED: no drum in the kit to change the level of')
        else:
            to = piece['db'] - 4.0
            lr.cmd(a='kitLevel', id=D, box=piece['box'], db=to, wait=2.5); v1 = values(D)
            now = next(p for p in v1['kit'] if p['box'] == piece['box'])
            check('%s turned down by 4 dB: the kit is "%s", changed' % (piece.get('label') or piece['box'], kits[K1]), abs(now['db'] - to) < 0.15 and v1.get('presetName') == kits[K1] and v1.get('presetEdited') is True, (piece['db'], now['db'], v1.get('presetName'), v1.get('presetEdited')))
            L1 = {p['box']: p['db'] for p in v1['kit']}
            t0 = time.time(); v = preset(D, K2, wait=60)
            check('a phone loads the kit "%s" over it (%.1f s): it is loaded, and the changed "%s" is kept by its name' % (kits[K2], time.time() - t0, kits[K1]),
                  v.get('preset') == K2 and kept(D) == (True, kits[K1]), (v.get('preset'), v.get('presetName'), kept(D)))
            lr.cmd(a='pretendTake', on=True, wait=0.3)
            try:
                lr.cmd(a='preset', id=D, n=K1, wait=3.0); v = values(D)
                check('during a take (pretended) a phone\'s kit preset does nothing: the kit is still "%s", the set still kept' % kits[K2], v.get('preset') == K2 and v.get('presetName') == kits[K2] and kept(D) == (True, kits[K1]), (v.get('preset'), v.get('presetName'), kept(D)))
                move = engine('editedback %d' % D); time.sleep(1.0); v = values(D)
                check('and the kit kept is not put back (%s): still "%s", the set still kept' % (move, kits[K2]), move == 'nothing' and v.get('presetName') == kits[K2] and kept(D) == (True, kits[K1]), (move, v.get('presetName'), kept(D)))
                here = next(p for p in v['kit'] if p['box'] == piece['box'])
                other = [c for c in lr.get('/kitchoices?id=%d&box=%d' % (D, piece['box'])).get('choices', []) if not c.get('current')]
                if other:
                    lr.cmd(a='kitDrum', id=D, box=piece['box'], drum=other[0]['drum'], wait=3.0); after = next(p for p in values(D)['kit'] if p['box'] == piece['box'])
                    check('another drum for %s ("%s") from a phone does nothing either: it is still "%s"' % (here.get('label') or piece['box'], other[0].get('name'), here.get('name')), after.get('name') == here.get('name') and after.get('maker') == here.get('maker'), (here.get('name'), after.get('name')))
                else:
                    say('        NOT CHECKED: Superior Drummer offers no other drum for %s' % (here.get('label') or piece['box']))
                lr.cmd(a='kitLevel', id=D, box=piece['box'], db=here['db'] - 2.0, wait=2.5); after = next(p for p in values(D)['kit'] if p['box'] == piece['box'])
                check('a drum\'s level from a phone is still allowed during the take (%.1f to %.1f dB)' % (here['db'], after['db']), abs(after['db'] - (here['db'] - 2.0)) < 0.15, (here['db'], after['db']))
            finally:
                lr.cmd(a='pretendTake', on=False, wait=0.3)
            t0 = time.time(); move = engine('editedback %d' % D); took = time.time() - t0; time.sleep(1.5); v = values(D)
            L = {p['box']: p['db'] for p in v.get('kit', [])}
            check('put back (%s, %.1f s with the driver\'s wait): the kit is "%s", changed, every drum at the level it had, nothing more to put back' % (move, took, kits[K1]),
                  move == 'back' and v.get('presetName') == kits[K1] and v.get('presetEdited') is True and L == L1 and kept(D) == (False, ''),
                  (move, v.get('presetName'), v.get('presetEdited'), kept(D), [(b, L.get(b), L1[b]) for b in L1 if L.get(b) != L1[b]][:6]))
        say('\n== 6. a second Superior Drummer, newly arrived, changed before its first kit preset')
        r = choose(D, ''); had = set(rigs())
        lr.cmd(a='addMember', type='Drums', wait=0.3)
        for _ in range(40):
            new = [i for i in rigs() if i not in had]
            if new: break
            time.sleep(0.25)
        D2 = new[0]; r2 = choose(D2, SD)
        for _ in range(120):
            v0 = values(D2)
            if (v0.get('presetCount') or 0) >= 2 and v0.get('kitValid'): break
            time.sleep(0.5)
        piece = next((p for p in v0.get('kit', []) if not p.get('empty') and p.get('db') is not None), None)
        if r.get('plugin') or r2.get('plugin') != SD or not v0.get('kitValid') or piece is None:
            say('        NOT CHECKED: the second drummer\'s Superior Drummer did not arrive with a readable kit (%s, %s)' % (r2.get('plugin'), v0.get('kitValid')))
        else:
            lr.cmd(a='kitLevel', id=D2, box=piece['box'], db=piece['db'] - 4.0, wait=2.5)
            K = 0 if v0.get('preset') != 0 else 1; v = preset(D2, K, wait=60)
            want = (True, v0.get('presetName') if v0.get('preset', -1) >= 0 else '')
            check('the kit it arrived with ("%s"), with %s turned down by 4 dB, then "%s" from a phone: this time it is kept' % (v0.get('presetName'), piece.get('label') or piece['box'], kits[K]),
                  v.get('preset') == K and kept(D2) == want, (v.get('preset'), kept(D2), want))
            move = engine('editedback %d' % D2); time.sleep(1.5); v = values(D2); now = next((p for p in v.get('kit', []) if p['box'] == piece['box']), {})
            check('and put back (%s): "%s" with that drum at %.1f dB' % (move, v0.get('presetName'), piece['db'] - 4.0), move == 'back' and v.get('presetName') == v0.get('presetName') and abs((now.get('db') or 99) - (piece['db'] - 4.0)) < 0.15, (move, v.get('presetName'), now.get('db')))

            say('\n== 7. a scene that would give Superior Drummer another kit')
            who = next(m['name'] for m in lr.get('/state')['members'] if any(r['id'] == D2 for r in m['rig']))
            words = "This scene changes %s's drum kit. Press Stop first." % who
            def kit_now():
                v = values(D2); q = next((q for q in v.get('kit', []) if q['box'] == piece['box']), {})
                return (v.get('presetName'), q.get('name'), q.get('db'))
            def like(a, b): return a[0] == b[0] and a[1] == b[1] and abs((a[2] if a[2] is not None else 99) - b[2]) < 0.15
            def recall(n, wait=3.0): lr.cmd(a='scene', n=n, wait=wait); return places()['notice']
            n0 = len(saved().findall('Scene')); base = kit_now(); quieter = (base[0], base[1], base[2] - 3.0)
            lr.cmd(a='scene', n=-1, wait=0.8); A = n0                                                    # the kit as it is
            lr.cmd(a='kitLevel', id=D2, box=piece['box'], db=quieter[2], wait=2.5); lr.cmd(a='scene', n=-1, wait=0.8); B = n0 + 1   # the same kit, a level changed
            lr.cmd(a='kitLevel', id=D2, box=piece['box'], db=base[2], wait=2.5)
            other = [c for c in lr.get('/kitchoices?id=%d&box=%d' % (D2, piece['box'])).get('choices', []) if not c.get('current')]
            C = swapped = None
            if other:
                lr.cmd(a='kitDrum', id=D2, box=piece['box'], drum=other[0]['drum'], wait=4.0); swapped = kit_now()
                if swapped[1] != base[1]: lr.cmd(a='scene', n=-1, wait=0.8); C = n0 + 2                  # one drum swapped
            Kx = next(n for n in range(len(kits)) if kits[n] != base[0] and n != K)
            preset(D2, Kx, wait=60); lr.cmd(a='scene', n=-1, wait=0.8); Dn = n0 + (3 if C is not None else 2)   # another kit
            made = len(saved().findall('Scene'))
            check('four scenes kept: the kit as it is, the same kit with %s 3 dB down, %s, and the kit "%s"' % (piece.get('label') or piece['box'], 'one with "%s" there' % swapped[1] if C is not None else '(no other drum could be put there: NOT CHECKED)', kits[Kx]),
                  made == Dn + 1 and kit_now()[0] == kits[Kx], (n0, made, kit_now()))
            a = (recall(A), kit_now()); b = (recall(B), kit_now()); c = (recall(C), kit_now()) if C is not None else None; d = (recall(Dn, wait=4.0), kit_now()); back = (recall(A, wait=4.0), kit_now())
            check('outside a take every one of them is recalled: the kit as it was, the level, the other drum, the other kit, and back',
                  like(a[1], base) and like(b[1], quieter) and (c is None or c[1][1] == swapped[1]) and d[1][0] == kits[Kx] and like(back[1], base) and not any(x is not None and x[0] == words for x in (a, b, c, d, back)), (a, b, c, d, back))
            lr.cmd(a='pretendTake', on=True, wait=0.3)
            try:
                n = recall(Dn); k = kit_now()
                check('during a take (pretended) the scene with the kit "%s" is refused with "%s", and the kit is as it was' % (kits[Kx], words), n == words and like(k, base), (n, k))
                if C is not None:
                    n = recall(C); k = kit_now()
                    check('the scene with one drum swapped is refused with the same words, the kit as it was', n == words and like(k, base), (n, k))
                n = recall(B); k = kit_now()
                check('the scene with the same kit and another level is recalled during the take (%.1f dB)' % quieter[2], like(k, quieter), (n, k))
                n = recall(A); k = kit_now()
                check('and the scene of the kit as it was, too', like(k, base), (n, k))
            finally:
                lr.cmd(a='pretendTake', on=False, wait=0.3)
            def taking(): return lr.get('/state')['band'].get('recordingBand') is True
            lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=41, wait=1.0)
            if not taking():
                say('        NOT CHECKED with a real take: none could start (%s)' % (lr.get('/state')['band'].get('result') or {}).get('message'))
            else:
                n = recall(Dn, wait=1.5); still = taking(); k = kit_now()
                if still: check('with a real take running: refused with the same words, the kit as it was, the take running on', n == words and like(k, base), (n, k))
                else:     say('        NOT CHECKED with a real take: it ended by itself before the scene was recalled')
                lr.cmd(a='bandStop', tag=42, wait=1.5)
    check('the copy is alive at the end', subprocess.run(['ps', '-o', 'stat=', '-p', str(pid)], capture_output=True, text=True).stdout.strip()[:1] not in ('', 'Z'))
finally:
    lr.stop()

time.sleep(0.5)
changed = [f for f in SHARED if meaning(f, open(f, 'rb').read()) != meaning(f, shared_before[f])]
box = [f for f in changed if f.endswith('/BoxState')]
for f in box:
    say('        Superior Drummer wrote %s (%d bytes, was %d): left as the plugin wrote it' % (f.replace(HOME + '/Library/', ''), os.path.getsize(f), len(shared_before[f])))
check('the plugins\' own files are as they were (%d files; and BoxState, which is only reported)' % (len(SHARED) - 1), [f for f in changed if f not in box] == [], [f.replace(HOME + '/Library/', '') for f in changed if f not in box])

say('\n%s' % ('all passed' if not fails else '%d FAILED:\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)
