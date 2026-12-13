# Studio: the song's model for the Studio's new rows (docs/stage4-plan.md 1.5 and step M4).
#
#   Song master   Every song has one: a new song is made with it (not an undo step), a song opened without one is
#                 given one (and saves it), it cannot be removed and there is never a second. At 0 dB, the centre and
#                 no effects the Main mix is the same samples with it as without it (the test word dropMaster takes it
#                 away to hear that).
#   Copies        A band take's dry copy is folded under its wet track: not a row of its own until shown. The Song
#                 master is not one of the rows either (it is pinned at the foot: Arrange::masterRow).
#   Hear dry      Hear dry and Hear wet are one undo step each, muting one and unmuting the other.
#   Solo          S on the wet track lets its copy through: with Hear dry on, the dry is heard. A solo elsewhere still
#                 silences it.
#   Not in Take n A player left out of a band take (no input chosen) has their row say so, with the reason the take
#                 kept (LEFTOUT), in the saved song and after a restart.
#
# One silent test copy with a band of its own: three plain players (A plays a made-up tone in place of its input; B and
# C play silence). The songs are made here. Nothing of the real band is read. What is heard is the Studio's test
# capture of the Main mix, with the players' live sound muted there.
#   python3 Tests/studio_song_model.py
import json, math, os, random, shutil, struct, sys, time, wave, xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-studio-song-model'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
NO_PLUGINS = '''<?xml version="1.0" encoding="UTF-8"?>

<KNOWNPLUGINS>
  <PLUGIN name="No plugin (Tests/studio_song_model.py)" format="VST3" category="Fx" manufacturer="Tests" version="1"
          file="/nowhere/studio_song_model.vst3" uniqueId="1" isInstrument="0" fileTime="0" infoUpdateTime="0" numInputs="2"
          numOutputs="2" isShell="0" hasARAExtension="0" uid="1"/>
</KNOWNPLUGINS>
'''
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def own_folder(path, session):
    shutil.rmtree(path, ignore_errors=True); os.makedirs(path)
    open(path + '/plugins.xml', 'w', encoding='utf-8').write(NO_PLUGINS)
    open(path + '/audio-units-scanned', 'w', encoding='utf-8').write('Audio Units have been looked for.')
    open(path + '/session.xml', 'w', encoding='utf-8').write(session)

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
def engine(*words): return run(*['do engine ' + w for w in words])
def dump():
    f = DRIVE + '/engine.json'
    if os.path.exists(f): os.remove(f)
    run('do engine dump ' + f); return json.load(open(f))

PERIOD = 100
TONE = 0.05
def db(x): return 20 * math.log10(abs(x) + 1e-12)
def near(a, b, t=1e-3): return a is not None and abs(a - b) <= t

def state():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def by_id(st, i): return next((t for t in st['tracks'] if t['id'] == i), None)
def masters(st): return [t for t in st['tracks'] if t['master']]
def band_track(st, who, source):
    return next((t for t in st['tracks'] if t['member'] == who and t['source'] == source and t['kind'] == 'audio'
                 and st['bandFolder'] != 0 and t['parent'] == st['bandFolder']), None)
def arrange(verb, **c):
    lr.studio('arrange', verb=verb, wait=0.2, **c)
    return state()['arrange']
def row(a, i): return next((r for r in a['rows'] if r['id'] == i), None)

def capture(name, seconds=1.5, at=0):
    f = lr.WORK + '/model-' + name + '.wav'
    lr.studio('locate', pos=at); lr.studio('capture', seconds=seconds + 2)
    lr.studio('play'); time.sleep(seconds); lr.studio('stop', wait=0.4)
    lr.studio('capture', file=f, wait=0.6)
    return lr.readwav(f)[:2]
def size(side):
    a, b = len(side) // 4, 3 * len(side) // 4
    return math.sqrt(2 * sum(v * v for v in side[a:b]) / max(1, b - a))

def band_take(seconds=2.0):
    lr.studio('recordBand', wait=0.2)
    ok = state()['recording']
    time.sleep(seconds); lr.studio('stop', wait=1.2)
    return state(), ok

def start_copy():
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False)
    time.sleep(3)

own_folder(lr.DATA, EMPTY)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
start_copy()
try:
    for _ in range(3): lr.cmd(a='plainMember', wait=0.3)
    for _ in range(40):
        if len(lr.get('/state')['members']) >= 3: break
        time.sleep(0.25)
    d = dump()
    check('three plain players in a band of the check\'s own', len(d['channels']) == 3, [c['id'] for c in d['channels']])
    A, B, C = [c['id'] for c in d['channels']]
    uid = {c['id']: c['uid'] for c in d['channels']}
    pair = next((c for c in d['outputChoices'] if c >= 1000), None)
    engine('mainoutput %d' % pair)
    for who in (A, B, C): lr.cmd(a='input', id=who, ch=0, wait=0.2)
    for who in (A, B, C): lr.cmd(a='mute', id=who, on=True, wait=0.1)

    # ---------------------------------------------------------------------------------------------------------
    say('--- a new song has its Song master')
    song = 'Model %d' % (time.time() % 100000)
    lr.studio('new', name=song, wait=1.0)
    lr.studio('countIn', bars=0)
    st = state()
    R = int(st.get('deviceRate') or 48000)
    m = masters(st)
    check('one Song master, a bus, at 0 dB and the centre with no effects', len(m) == 1 and m[0]['name'] == 'Song master' and m[0]['bus']
          and near(m[0]['gainDb'], 0) and near(m[0]['pan'], 0) and m[0]['effects'] == [], m)
    check('and nothing to undo: it was made with the song', not st['canUndo'], st['undo'])
    master = m[0]['id']
    lr.studio('removeTrack', track=master, wait=0.3)
    lr.studio('addBus', name='Second master', master=True, wait=0.3)
    st = state()
    check('it cannot be removed, and there is never a second', [t['id'] for t in masters(st)] == [master] and not any(t['name'] == 'Second master' for t in st['tracks']))
    lr.studio('addFolder', name='Somewhere', wait=0.3)
    st = state()
    folder = next(t['id'] for t in st['tracks'] if t['name'] == 'Somewhere')
    lr.studio('setParent', track=master, folder=folder, wait=0.3)
    check('nor put in a folder', by_id(state(), master)['parent'] == 0)
    a = arrange('rows')
    check('it is not one of the rows; the arrange view gives it apart, to pin at the foot',
          row(a, master) is None and a['master'] is not None and a['master']['id'] == master, (a['master'], [r['id'] for r in a['rows']]))

    # ---------------------------------------------------------------------------------------------------------
    say('--- a song from before: given a master when opened; at rest the master changes no sample')
    lr.studio('save', wait=0.5)
    old = lr.DATA + '/Projects/Older model'
    os.makedirs(old + '/media')
    rnd = random.Random(7)
    w = wave.open(old + '/media/noise.wav', 'wb'); w.setnchannels(1); w.setsampwidth(3); w.setframerate(R)
    w.writeframes(b''.join(struct.pack('<i', int(8388607 * 0.1 * (rnd.random() * 2 - 1)))[:3] for i in range(R * 3))); w.close()
    open(old + '/project.xml', 'w', encoding='utf-8').write('''<?xml version="1.0" encoding="UTF-8"?>

<PROJECT name="Older model" sampleRate="%d.0" bpm="120.0" beatsPerBar="4" loopStart="0" loopEnd="0" loopOn="0" nextId="20">
  <TRACK id="2" name="Noise" kind="audio" colour="ff4a90d9" member="" source="wet" gainDb="-3.0" pan="0.2"
         mute="0" solo="0" armed="0" height="64">
    <CLIP id="4" name="noise" start="%d" length="%d" file="noise.wav" offset="0" gainDb="0.0" fadeIn="0" fadeOut="0" mute="0" take="5"/>
  </TRACK>
</PROJECT>
''' % (R, R // 4, R * 3))
    lr.studio('open', name='Older model', wait=1.5)
    st = state()
    check('it opened with a Song master given to it, last of its tracks, and wants saving', st['project'] == 'Older model' and len(masters(st)) == 1
          and st['tracks'][-1]['master'] and st['dirty'] and not st['canUndo'], ([t['name'] for t in st['tracks']], st['dirty'], st['canUndo']))
    lr.studio('save', wait=0.8)
    root = ET.parse(old + '/project.xml').getroot()
    check('saved, the file has it', any(t.get('master') == '1' and t.get('bus') == '1' for t in root.findall('TRACK')), [t.attrib.get('name') for t in root.findall('TRACK')])
    withm = capture('with-master')
    lr.studio('dropMaster', wait=0.4)
    check('(the test word takes the master away)', masters(state()) == [])
    without = capture('without-master')
    def onset(x): return next((i for i, v in enumerate(x) if abs(v) > 1e-4), -1)
    o1, o2 = onset(withm[0]), onset(without[0])
    n = int(R * 0.8)
    same = o1 >= 0 and o2 >= 0 and len(withm[0]) >= o1 + n and len(without[0]) >= o2 + n
    worst = max(max(abs(withm[s][o1 + i] - without[s][o2 + i]) for i in range(n)) for s in (0, 1)) if same else None
    check('the Main mix is the same samples with the master at rest as without it (0.8 s of noise from its start, both sides; largest difference %s)' % worst,
          same and worst == 0.0, (o1, o2, len(withm[0]), len(without[0])))

    # ---------------------------------------------------------------------------------------------------------
    say('--- two band takes; C left out of the second')
    lr.studio('switchSong', name=song, wait=1.0)
    lr.studio('signal', member=A, mode='sine', level=TONE, frequency=R / PERIOD, period=1, delay=0, wait=0.3)
    for who in (B, C): lr.studio('signal', member=who, mode='silence', wait=0.2)
    st, ok = band_take()
    check('take 1 recorded A, B and C', ok and len(st['bandTakes']) == 1 and None not in [band_track(st, uid[x], 'wet') for x in (A, B, C)])
    folder_name = by_id(st, st['bandFolder'])['name']
    names = sorted(t['name'] for t in st['tracks'] if t['parent'] == st['bandFolder'] and st['bandFolder'] != 0)
    check('the band\'s folder is "Full band takes" and its tracks are named by the instrument alone ("%s"; the kind line says the player)' % ', '.join(names),
          folder_name == 'Full band takes' and names and not any(' - ' in n for n in names), (folder_name, names))
    lr.cmd(a='input', id=C, ch=-1, wait=0.3)
    st, ok = band_take()
    check('take 2 recorded, without C', ok and len(st['bandTakes']) == 2)
    takes = st['bandTakes']
    check('take 2 keeps who it left out and why: C, "No input chosen"; take 1 left out nobody',
          takes[0]['leftOut'] == [] and [(l['member'], l['why']) for l in takes[1]['leftOut']] == [(uid[C], 'No input chosen')] and "'s " in takes[1]['leftOut'][0]['name'],
          [t['leftOut'] for t in takes])
    wetA, dryA, wetB, wetC = band_track(st, uid[A], 'wet'), band_track(st, uid[A], 'dry'), band_track(st, uid[B], 'wet'), band_track(st, uid[C], 'wet')
    lr.studio('set', track=st['bandFolder'], name='open', value=True, wait=0.3)   # (the band's folder is made closed)
    a = arrange('rows')
    ids = [r['id'] for r in a['rows']]
    dries = [t['id'] for t in st['tracks'] if t['source'] == 'dry' and t['kind'] == 'audio']
    check('the dry copies are folded: no row of their own', not any(i in ids for i in dries) and all(r['wetId'] == 0 for r in a['rows']), ids)
    check('the wet rows know their copies, folded and not playing', row(a, wetA['id'])['copyId'] == dryA['id'] and not row(a, wetA['id'])['copyShown']
          and not row(a, wetA['id'])['copyPlaying'], row(a, wetA['id']))
    check('C\'s row says "Not in Take 2", why "No input chosen"; A\'s and B\'s rows say nothing',
          row(a, wetC['id'])['notIn'] == 'Take 2' and row(a, wetC['id'])['notInWhy'] == 'No input chosen' and row(a, wetA['id'])['notIn'] == '' and row(a, wetB['id'])['notIn'] == '',
          (row(a, wetC['id']), row(a, wetA['id'])['notIn']))
    lr.studio('chooseBandTake', take=takes[0]['id'], wait=0.4)
    a = arrange('rows')
    check('with take 1 chosen, C\'s row says nothing', row(a, wetC['id'])['notIn'] == '', row(a, wetC['id']))
    lr.studio('chooseBandTake', take=takes[1]['id'], wait=0.4)

    say('--- shown and folded')
    a = arrange('showCopy', track=wetA['id'], on=True)
    ids = [r['id'] for r in a['rows']]
    check('shown: A\'s dry copy has a row right under A\'s wet row', dryA['id'] in ids and ids.index(dryA['id']) == ids.index(wetA['id']) + 1
          and row(a, dryA['id'])['wetId'] == wetA['id'] and row(a, wetA['id'])['copyShown'], ids)
    lr.studio('undo', wait=0.3)
    a = arrange('rows')
    check('one undo folds it again', dryA['id'] not in [r['id'] for r in a['rows']])

    say('--- Hear dry, Hear wet')
    a = arrange('hearCopy', track=wetA['id'], on=True)
    st = state()
    check('Hear dry: the wet track muted, the dry one playing, one undo step ("%s")' % st['undo'],
          by_id(st, wetA['id'])['mute'] and not by_id(st, dryA['id'])['mute'] and row(a, wetA['id'])['copyPlaying'] and st['undo'] == 'Hear dry')
    lr.studio('undo', wait=0.3)
    st = state()
    check('one undo: wet again', not by_id(st, wetA['id'])['mute'] and by_id(st, dryA['id'])['mute'])
    arrange('hearCopy', track=dryA['id'], on=True)   # (asked of the copy itself)
    a = arrange('hearCopy', track=wetA['id'], on=False)
    st = state()
    check('Hear dry then Hear wet: wet again, the last step "Hear wet"', not by_id(st, wetA['id'])['mute'] and by_id(st, dryA['id'])['mute'] and st['undo'] == 'Hear wet', st['undo'])
    lr.studio('undo', wait=0.3)
    st = state()
    check('and its undo is dry playing again', by_id(st, wetA['id'])['mute'] and not by_id(st, dryA['id'])['mute'])

    say('--- S on the wet row with the dry playing')
    lr.studio('set', track=wetA['id'], name='solo', value=True, wait=0.4)
    h = capture('solo-wet', at=R // 4)
    check('A\'s wet track soloed: the dry it stands for is heard, at 0 dB (%.2f dB; the tone is %.2f dB)' % (db(size(h[0])), db(TONE)), abs(db(size(h[0])) - db(TONE)) < 0.5)
    lr.studio('set', track=wetA['id'], name='solo', value=False, wait=0.2)
    lr.studio('set', track=wetB['id'], name='solo', value=True, wait=0.4)
    h = capture('solo-other', at=R // 4)
    check('B\'s soloed instead: A\'s dry is silenced (%.1f dB)' % db(size(h[0])), size(h[0]) < 1e-4)
    lr.studio('set', track=wetB['id'], name='solo', value=False, wait=0.2)

    say('--- kept')
    lr.studio('save', wait=0.8)
    st = state()
    root = ET.parse(st['folder'] + '/project.xml').getroot()
    bt = root.findall('BANDTAKE')
    check('the saved song has take 2\'s LEFTOUT for C', len(bt) == 2 and [(l.get('member'), l.get('why')) for l in bt[1].findall('LEFTOUT')] == [(uid[C], 'No input chosen')]
          and bt[0].findall('LEFTOUT') == [])
    lr.stop()
    start_copy()
    st = state()
    a = arrange('rows')
    check('after a restart: the same song, C\'s row "Not in Take 2", why "No input chosen", A\'s copy still folded',
          st['project'] == song and row(a, wetC['id']) is not None and row(a, wetC['id'])['notIn'] == 'Take 2' and row(a, wetC['id'])['notInWhy'] == 'No input chosen'
          and dryA['id'] not in [r['id'] for r in a['rows']], (st['project'], row(a, wetC['id'])))
finally:
    lr.stop()

say()
say('ALL PASS %d' % count[0] if not failures else '%d of %d FAILED:\n  ' % (len(failures), count[0]) + '\n  '.join(failures))
sys.exit(1 if failures else 0)
