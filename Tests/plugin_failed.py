# A plugin that is not on this Mac, and one that is there but will not load (Engine: LoadFailure, loadPluginAgain).
# The copy is silent and has no inputs. Nothing of the owner's is touched: the band's own session file is made to
# name a plugin file that does not exist (missing) and an empty folder called a plugin (failed), both in the test's
# own work folder. The missing one also has an identity no plugin here has; "there again" gives it Tone King's own
# identity back with the file still gone, and Load it again finds Tone King where this Mac has it.
#   1. each is told from the other, at the moment the load failed (the row's errorKind)
#   2. "Load it again" (the loadAgain action) fails again and keeps the settings; so does saving, and reading the
#      song again; then the plugin is there, and loads with the settings it had before it went missing
#   3. what a band take holds for players whose plugins failed: the song's own file and the sound files it names.
#      The guitarist: a wet track that is silent and a dry track; the drummer: a wet track that is silent and
#      the notes played. (With no input there is nothing to hear on the dry track either: that it holds what was
#      played is not shown here.)
#   4. Load it again during a take is refused (a plugin arriving mid-take would put the rest of the take out of time
#      for everybody); the take goes on, and after Stop it loads. Choosing a plugin from a phone is refused the same way
# Needs Tone King Imperial MKII X and Superior Drummer 3 (VST3).   Run: python3 Tests/plugin_failed.py
import lr, glob, json, os, sys, time, wave
import xml.etree.ElementTree as ET

EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
TONEKING, SUPERIOR = 'Tone King Imperial MKII X', 'Superior Drummer 3'
REVERB, SET_TO = 37, 0.73          # Tone King's Reverb knob: the setting that has to come back
GONE = lr.WORK + '/failed/Gone Amp.vst3'            # not there (until the link is made)
BROKEN = lr.WORK + '/failed/Broken Drums.vst3'      # there, and not a plugin: an empty folder

def start_when_free():
    """the copy is started four times here; a copy of somebody else's may be running in between: waited for, never stopped"""
    import subprocess
    for _ in range(600):
        if not subprocess.run('ps -axo command | grep "MacOS/Live Room" | grep -v grep | grep build-drums', shell=True, capture_output=True, text=True).stdout.strip(): break
        time.sleep(1)
    return lr.start(wait_for_kit=False)

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def settle(n=120):
    for _ in range(n):
        time.sleep(0.5)
        try:
            if all(not r.get('loading') for r in rigs().values()): return
        except Exception: pass
def session(): return ET.fromstring(open(lr.DATA + '/session.xml', encoding='utf-8').read())
def players(root): return {int(m.get('id')): m for m in root.findall('Member')}
def kinds(): return {i: (r.get('errorKind'), r.get('error'), r.get('plugin')) for i, r in rigs().items()}
def song():
    files = glob.glob(lr.DATA + '/Projects/*/project.xml')
    return (ET.fromstring(open(files[0], encoding='utf-8').read()), os.path.dirname(files[0])) if len(files) == 1 else (None, files)
def sound(path):
    w = wave.open(path); data = w.readframes(w.getnframes()); width = w.getsampwidth()
    peak = max((abs(int.from_bytes(data[i:i + width], 'little', signed=True)) for i in range(0, len(data), width)), default=0)
    return {'channels': w.getnchannels(), 'seconds': round(w.getnframes() / w.getframerate(), 2), 'peak': peak}
def saved_after(t0, n=60):
    for _ in range(n):
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > t0: return True
    return False

try:
    import shutil
    shutil.rmtree(lr.WORK + '/failed', ignore_errors=True); os.makedirs(BROKEN)
    f = lr.WORK + '/empty_session.xml'; open(f, 'w', encoding='utf-8').write(EMPTY)
    lr.fixture_band(f, real_plugins=True)
    pid = start_when_free(); time.sleep(2); ids = {}
    for kind, plugin in (('Guitar', TONEKING), ('Drums', SUPERIOR)):
        had = set(rigs())
        lr.cmd(a='addMember', type=kind, wait=0.3)
        for _ in range(40):
            new = [i for i in rigs() if i not in had]
            if new: break
            time.sleep(0.25)
        lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); ids[plugin] = new[0]
    settle(240)
    for _ in range(240):   # (a load may not have begun when settle looked: wait until both name their plugin and neither is loading)
        if all(r.get('plugin') and not r.get('loading') for r in rigs().values()): break
        time.sleep(0.5)
    G, D = ids[TONEKING], ids[SUPERIOR]
    check('the band: a guitarist with Tone King and a drummer with Superior Drummer, both running', all(r.get('plugin') and not r.get('error') for r in rigs().values()), kinds())
    lr.cmd(a='param', id=G, i=REVERB, v=SET_TO, wait=0.5)
    before = lr.get('/values?id=%d' % G)['v'][REVERB]
    check('Tone King\'s Reverb set to %.2f' % SET_TO, abs(before - SET_TO) < 0.01, before)
    t0 = time.time(); lr.cmd(a='volume', id=G, db=-3.0); lr.cmd(a='volume', id=G, db=0.0)
    saved_after(t0); lr.stop(); time.sleep(1.0)

    root = session(); was = players(root)
    check('the band was saved with both plugins', set(was) == {G, D} and all(m.find('PLUGIN') is not None for m in was.values()), list(was))
    real = {i: m.find('PLUGIN').get('file') for i, m in was.items()}
    kept = {i: m.get('state') for i, m in was.items()}
    say('        the settings saved: Tone King %d characters, Superior Drummer %d' % (len(kept[G]), len(kept[D])))
    # Missing: a file that is not there, and an identity no plugin on this Mac has (Load it again looks for the
    # same plugin elsewhere on the Mac when the band's file is gone: with Tone King's own identity it would find it).
    realIdentity = {a: was[G].find('PLUGIN').get(a) for a in ('uniqueId', 'uid')}
    was[G].find('PLUGIN').set('file', GONE); was[D].find('PLUGIN').set('file', BROKEN)
    for a, v in realIdentity.items():
        if v is not None: was[G].find('PLUGIN').set(a, '7f0a0b0c')
    ET.ElementTree(root).write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)

    say('\n== 1. missing, and failed')
    pid = start_when_free(); settle()
    k = kinds(); say('        %s' % k)
    check('the plugin whose file is not there: missing', k[G][0] == 'missing' and k[G][1] != '' and k[G][2] == TONEKING, k[G])
    check('the plugin whose file is there and will not load: failed', k[D][0] == 'failed' and k[D][1] != '' and k[D][2] == SUPERIOR, k[D])

    say('\n== 2. load it again: a second failure, a save, and the song read again keep the settings')
    lr.cmd(a='loadAgain', id=G, wait=0.3); lr.cmd(a='loadAgain', id=D, wait=0.3); settle()
    k = kinds(); check('tried again, both fail as before', k[G][0] == 'missing' and k[D][0] == 'failed', k)
    lr.cmd(a='loadAgain', id=G, wait=0.3); settle()
    t0 = time.time(); lr.cmd(a='volume', id=G, db=-2.0); lr.cmd(a='volume', id=G, db=0.0)
    check('the band was saved meanwhile', saved_after(t0))
    now = players(session())
    check('saved after failing three times and twice: the settings are the ones the band had', now[G].get('state') == kept[G] and now[D].get('state') == kept[D], (len(now[G].get('state') or ''), len(now[D].get('state') or '')))
    check('and the players still name their plugins', all(m.find('PLUGIN') is not None for m in now.values()))

    say('\n== 3. a band take with both plugins failed')
    lr.cmd(a='input', id=G, ch=0, wait=0.2); lr.cmd(a='midiInput', id=D, device='Test Kit', wait=0.2)
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=1, wait=1.0)
    band = lr.get('/state')['band']; say('        recording: %s, the band: %s, message: %r, result: %s' % (band.get('recording'), band.get('recordingBand'), band.get('message'), band.get('result')))
    check('the take starts with both players in it', band.get('recordingBand') is True, band.get('result'))
    for n in range(8):
        lr.cmd(a='midiFrom', device='Test Kit', note=[36, 38, 42, 38][n % 4], vel=100, wait=0.25)
    time.sleep(0.5); lr.cmd(a='bandStop', tag=2, wait=1.5)
    st = lr.get('/state'); band = st['band']
    say('        takes: %s' % band.get('takes'))
    check('one take, the chosen one', len(band.get('takes') or []) == 1 and band['takes'][0].get('chosen'), band.get('takes'))
    lr.cmd(a='volume', id=G, db=-1.0, wait=1.5)   # (anything that has the song written)
    project, folder = song()
    check('the song is written', project is not None, folder)
    if project is not None:
        uid = {i: m.get('uid') for i, m in players(session()).items()}
        tracks = {(t.get('member'), t.get('kind'), t.get('source')): t for t in project.findall('TRACK')}
        say('        tracks: %s' % [(t.get('name'), t.get('kind'), t.get('source'), 'muted' if t.get('mute') == '1' else 'heard', len(t.findall('CLIP'))) for t in project.findall('TRACK')])
        def clip(who, kind, source):
            t = tracks.get((uid[who], kind, source)); return t.find('CLIP') if t is not None else None
        def file_of(c): return sound(folder + '/media/' + c.get('file')) if c is not None and c.get('file') else None
        wet, dry, drums, notes = clip(G, 'audio', 'wet'), clip(G, 'audio', 'dry'), clip(D, 'audio', 'wet'), clip(D, 'midi', '')
        check('the guitarist (plugin missing) has a wet clip and a dry clip in the take', wet is not None and dry is not None)
        check('the drummer (plugin failed) has a wet clip and a clip of notes in the take', drums is not None and notes is not None)
        w, d, k = file_of(wet), file_of(dry), file_of(drums)
        say('        the files: wet %s, dry %s, drums %s' % (w, d, k))
        check('the guitarist\'s wet track is silent, and as long as the take', w is not None and w['peak'] == 0 and w['channels'] == 2 and abs(w['seconds'] - band['takes'][0]['seconds']) < 0.2, w)
        check('the guitarist\'s dry track was recorded: one channel, as long as the take', d is not None and d['channels'] == 1 and abs(d['seconds'] - band['takes'][0]['seconds']) < 0.2, d)
        check('the drummer\'s wet track is silent, and as long as the take', k is not None and k['peak'] == 0 and abs(k['seconds'] - band['takes'][0]['seconds']) < 0.2, k)
        played = [int(n.get('note')) for n in notes.findall('NOTE')] if notes is not None else []
        check('what the drummer played is kept: the eight notes, in order', played == [36, 38, 42, 38] * 2, played)

    say('\n== 2 again. the song read again, then the plugin is there')
    lr.stop(); time.sleep(1.0)
    now = players(session())
    check('saved on closing: the settings are still the ones the band had', now[G].get('state') == kept[G] and now[D].get('state') == kept[D])
    # The plugin has been installed since, but not where the band's file says: its own identity again, the file
    # still one that is not there. Reading the song does not go looking; Load it again does.
    root = session(); again = players(root)
    for a, v in realIdentity.items():
        if v is not None: again[G].find('PLUGIN').set(a, v)
    ET.ElementTree(root).write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
    pid = start_when_free(); settle()
    k = kinds(); check('read again: missing and failed as before', k[G][0] == 'missing' and k[D][0] == 'failed', k)
    say('\n== 4. the plugin is on this Mac again (elsewhere than the band\'s file says), and Load it again is pressed during a take')
    lr.cmd(a='bandRecord', tag=3, wait=1.0)
    check('a second take is being recorded', lr.get('/state')['band'].get('recordingBand') is True, lr.get('/state')['band'].get('result'))
    lr.cmd(a='loadAgain', id=G, wait=0.5); settle()
    k = kinds(); check('during the take Load it again is refused: still missing, nothing loading', k[G][0] == 'missing' and not rigs()[G].get('loading'), k[G])
    lr.cmd(a='plugin', id=G, name='Archetype Nolly X', wait=0.5); settle()
    k = kinds(); check('...and so is another plugin chosen from a phone', k[G][2] == TONEKING and k[G][0] == 'missing', k[G])
    lr.cmd(a='plugin', id=G, name='', wait=0.5)
    k = kinds(); check('...and No plugin', k[G][2] == TONEKING, k[G])
    band = lr.get('/state')['band']
    check('the take goes on', band.get('recordingBand') is True, (band.get('recording'), band.get('message')))
    time.sleep(1.0); lr.cmd(a='bandStop', tag=4, wait=1.5)
    band = lr.get('/state')['band']
    check('stopped: two takes, the new one chosen', len(band.get('takes') or []) == 2 and [t['name'] for t in band['takes'] if t.get('chosen')] == ['Take 2'], band.get('takes'))
    lr.cmd(a='loadAgain', id=G, wait=0.5); settle()
    for _ in range(40):   # (the row is read a moment after the plugin arrives)
        if kinds()[G][0] == '' and not rigs()[G].get('loading'): break
        time.sleep(0.5)
    k = kinds(); check('after Stop, Load it again finds the same plugin where this Mac has it, and loads it', k[G][0] == '' and k[G][1] == '', k[G])
    try: back = lr.get('/values?id=%d' % G)['v'][REVERB]
    except Exception as e: back = repr(e)
    check('and it has the settings it had before it went missing (Reverb %.2f)' % SET_TO, isinstance(back, float) and abs(back - before) < 0.01, back)
    lr.cmd(a='loadAgain', id=G, wait=0.5); settle()
    check('Load it again does nothing to a plugin that is running', abs(lr.get('/values?id=%d' % G)['v'][REVERB] - before) < 0.01 and kinds()[G][0] == '')
    k = kinds(); check('the other one is still failed, with its plugin named', k[D][0] == 'failed' and k[D][2] == SUPERIOR, k[D])
finally:
    lr.stop()
    if os.path.islink(GONE): os.remove(GONE)

print('\nall passed' if not fails else '\n%d FAILED:\n  %s' % (len(fails), '\n  '.join(fails)))
sys.exit(1 if fails else 0)
