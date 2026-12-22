# The parts of an imported song on the phones (docs/stem-split-plan.md steps C1 and P1; docs/protocol.md 5 and 6, "The
# song's channels in a player's mix"; Design/04-mixer-and-phone.md, Revision 2026-12-21). Everything is driven over
# /cmd and read from /state, as a phone would, except where the Mac's side of a crossing change is needed (the Studio's
# own test aid `partSend`, as the Mac's Mix page will make it).
#
#   1. a song with no parts: every player's mix.backing has six rows, none in the song; no band.backing; mix.song.db;
#   2. a made-up song whose made-up import has four parts (drums, bass, guitar, vocals) and an ordinary track:
#      band.backing names the import and its parts; each player's phone sees its own rows: the right ones in the song,
#      its own part off by the rule ("auto", byRule), Vocals never off by itself; the same as the engine's partMixes;
#   3. a change from a phone (Hear <song>'s drums, a level, the Song channel's level) reaches only that player's mix;
#   4. what is refused: a pan on any song channel, M and Reset on the Song channel, a part the song has not got, an
#      owner that is not a person or no owner; another player's phone (its own owner) changes its own mix only;
#   5. kept with the song: saved into project.xml, there again after another song was open (which is automatic);
#   6. Reset: back to automatic, the rule's mute again;
#   7. crossing changes, the Mac's and a phone's: the last to arrive stays; a drag whose middle commands are lost ends
#      where the last put it; Reset and a level crossing; Hear and M are one value;
#   8. reconnects: a phone that was away reads what changed meanwhile, a song switched meanwhile included;
#   9. during a take: the commands work and the take goes on;
#  10. the job line: band.job as the stand-in (jobTest) says it, gone again with it;
#  11. the page itself in WebKit (Tests/wk.swift, 390 x 844): the drummer's My mix (the switch first, the Song group,
#      Our takes · and tracks, the divider under the song's name, a row per part, "Off: you play drums · auto"), the
#      switch and Reset sending their commands, the bass player's "set by you · Reset", the Record screen's job line and
#      "The backing song is not."; no JavaScript error; pictures saved (LIVEROOM_PHONE_SHOTS, else the work folder's
#      phone-parts-shots).
#
# A band of the check's own (lr.own_band) and a song written here with made-up tones; nothing of the real band is read.
# Silent test copy, its own data folder; never the real app.   python3 Tests/phone_parts.py
import json, math, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import page as pg

pg.SHOTS = os.environ.get('LIVEROOM_PHONE_SHOTS', lr.WORK + '/phone-parts-shots')
SONG_NAME = 'Slow Lights'    # the made-up imported song
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

PARTS = ['drums', 'bass', 'guitar', 'keys', 'vocals', 'other']
ID = {p: -10 - n for n, p in enumerate(PARTS)}
IN_SONG = ['drums', 'bass', 'guitar', 'vocals']

def state(): return lr.get('/state')
def fresh(wait=0.35): time.sleep(wait); return state()   # (/state is rebuilt 10 times a second)
def person(st, o): return next(m for m in st['members'] if m['id'] == o)
def rows(st, o): return {r['part']: r for r in person(st, o)['mix']['backing']}
def values(st):
    """every value of the song's channels a phone can set, in every mix"""
    out = {}
    for m in st['members']:
        out[(m['id'], 'song', 'db')] = m['mix']['song']['db']
        for r in m['mix']['backing']:
            for k in ('db', 'mutedHere', 'auto'): out[(m['id'], r['part'], k)] = r[k]
    return out
def changes(before, after): return sorted((k, before.get(k), after.get(k)) for k in set(before) | set(after) if before.get(k) != after.get(k))
def only(before, after, keys, what):
    """before and after: two /state answers, or their values()"""
    v = lambda x: values(x) if 'members' in x else x
    got = changes(v(before), v(after))
    check(what, [k for k, _, _ in got] == sorted(keys), got)
def studio():
    first = state()['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = state()['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def engine_rows(o): return {r['part']: r for r in studio()['partMixes'] if r['owner'] == o}

def tone(path, seconds, rate, turns):
    import wave, struct
    n = int(rate * seconds)
    with wave.open(path, 'wb') as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes(b''.join(struct.pack('<hh', v, v) for v in (int(1000 * math.sin(2 * math.pi * turns * i / 4800)) for i in range(n))))

def write_song(name, rate, with_parts=True):
    """a song folder written by hand (as Tests/backing_parts.py does): four part tracks of a made-up import and an
    ordinary track, made-up tones; the copy mends ids and the rest when it opens it"""
    folder = lr.DATA + '/Projects/' + name; os.makedirs(folder + '/media', exist_ok=True)
    tracks = [('Drums', 'drums'), ('Bass', 'bass'), ('Guitar', 'guitar'), ('Vocals', 'vocals'), ('Our take', '')] if with_parts else [('Our take', '')]
    n = int(rate * 3.0); text = ''
    for k, (track, part) in enumerate(tracks):
        f = '%s.wav' % track; tone(folder + '/media/' + f, 3.0, rate, 5 + 2 * k)
        backing = ' backing="90" part="%s" stem="%s"' % (part, part) if part else ''
        text += ('<TRACK id="%d" name="%s" kind="audio" member="" source="wet" gainDb="0" pan="0"%s>'
                 '<CLIP id="%d" name="%s" start="0" length="%d" file="%s" offset="0" gainDb="0" fadeIn="0" fadeOut="0"/></TRACK>'
                 % (k + 1, track, backing, 40 + k, track, n, f))
    if with_parts:
        text += '<IMPORT id="90" name="%s" file="%s.wav" sourceName="%s.mp3" gainDb="0"/>' % (SONG_NAME, SONG_NAME, SONG_NAME)
    open(folder + '/project.xml', 'w', encoding='utf-8').write(
        '<?xml version="1.0" encoding="UTF-8"?>\n<PROJECT name="%s" sampleRate="%d" bpm="120" beatsPerBar="4" nextId="200">%s</PROJECT>' % (name, rate, text))

# ---- the page, in WebKit (as Tests/phone_page.py) ------------------------------------------------------------------
def probe(tag, expr): return pg.js('return "P " + %s + " " + JSON.stringify(%s);' % (json.dumps(tag), expr))
def prelude(who):
    return pg.js('''
const q = document.createElement('style'); q.textContent = '*, *::before, *::after { transition:none !important; }'; document.head.append(q);
window.__sent = []; const p = post; post = c => { window.__sent.push(JSON.parse(JSON.stringify(c))); p(c); };
window.__sleep = ms => new Promise(r => setTimeout(r, ms));
for (let n = 0; n < 80 && !band; n++) await __sleep(100);
if (!band) return 'NO BAND';
me = %d; keep('me', String(me)); openSend = null; view = null; desc = null; recView = false; shape = ''; render(); window.scrollTo(0, 0);
''' % who) + pg.wait(0.8)
MIX = '''(() => {
  const vis = n => !!n && n.offsetParent !== null && n.style.display !== 'none';
  const hear = [...document.querySelectorAll('.hearrow')].map(r => ({ text: r.querySelector('span').textContent, on: r.querySelector('.switch').classList.contains('on'),
                                                                     h: Math.round(r.getBoundingClientRect().height) }));
  const card = [...document.querySelectorAll('#app .card')].find(c => c.querySelector('.grouphead'));
  const parts = card ? [...card.querySelectorAll('.fader')].map(f => ({ t: f.querySelector('.t').textContent, v: f.querySelector('.labels b').textContent,
                       dim: f.classList.contains('dim'), note: f.nextElementSibling && f.nextElementSibling.classList.contains('partnote') ? f.nextElementSibling.innerText.replace(/\\s+/g, ' ').trim() : null,
                       noteOff: !!f.nextElementSibling && f.nextElementSibling.classList.contains('off') })) : [];
  const firstRowOfSends = (() => { const c = document.querySelector('.hearrow'); return c ? c.parentElement.firstElementChild === c : null; })();
  const resets = [...document.querySelectorAll('.partnote button.reset')].filter(vis).map(b => Math.round(b.getBoundingClientRect().height));
  return { hear, head: card ? card.querySelector('.grouphead').textContent : null, sub: card && card.querySelector('.subhead') ? card.querySelector('.subhead').textContent : null,
           parts, firstRowOfSends, resets, over: document.documentElement.scrollWidth - innerWidth };
})()'''
def scroll_to(text):
    return pg.js('''const e = [...document.querySelectorAll('#app *')].filter(x => x.children.length === 0 && x.textContent.includes(%s) && x.offsetParent).shift();
if (!e) return "NOT FOUND " + %s; e.scrollIntoView({ block: 'center' });''' % (json.dumps(text), json.dumps(text))) + pg.wait(0.4)
def page(label, steps, width=390, height=844):
    say('--- page: ' + label)
    lines = pg.run(steps, width, height)
    got, bad, errs = {}, [], None
    for l in lines:
        l = l.strip()
        if l.startswith('P '):
            tag, _, j = l[2:].partition(' ')
            got[tag] = json.loads(j) if j and j != 'undefined' else None
        elif l.startswith('page errors: '): errs = json.loads(l[len('page errors: '):])
        elif l.startswith(('JS ERROR', 'TIMEOUT', 'LOAD FAILED', 'PICTURE FAILED', 'NO ', 'NOT FOUND')): bad.append(l)
    check('%s: no JavaScript error, no console.error, every step ran' % label, errs == [] and not bad, (errs, bad))
    return got

# ---- the band -----------------------------------------------------------------------------------------------------
lr.own_band()
shutil.rmtree(pg.SHOTS, ignore_errors=True); os.makedirs(pg.SHOTS)
src = lr.REPO + '/Tests/wk.swift'
if not os.path.exists(pg.WK) or os.path.getmtime(pg.WK) < os.path.getmtime(src):
    built = subprocess.run(['swiftc', '-O', src, '-o', pg.WK], capture_output=True, text=True)
    check('Tests/wk.swift builds', built.returncode == 0, built.stderr[-2000:])
lr.start(wait_for_kit=False)
time.sleep(2.0)
try:
    say('== the band: drums, bass, guitar and a singer, each with a mix')
    for kind in ('Drums', 'Bass', 'Guitar', 'Vocals'): lr.cmd(a='addMember', type=kind, wait=0.5)
    for _ in range(40):
        if len(state()['members']) >= 4: break
        time.sleep(0.25)
    who = {m['what']: m['id'] for m in state()['members']}
    check('four players: drums, bass, guitar, vocals', sorted(who) == ['Bass', 'Drums', 'Guitar', 'Vocals'], who)
    D, B, G, V = who['Drums'], who['Bass'], who['Guitar'], who['Vocals']
    for o, n in ((D, 'Mason'), (B, 'John'), (G, 'Yash'), (V, 'Lee')): lr.cmd(a='renameMember', owner=o, name=n, wait=0.1)
    st = state()
    pair = next(o['code'] for o in st['outputs'] if o['code'] >= 1000)
    for o in (D, B, G, V): lr.cmd(a='mixOutput', owner=o, code=pair, wait=0.1)
    for m in st['members']:
        for r in m['rig']: lr.studio('signal', member=r['id'], mode='silence', wait=0.05)   # (nothing of the Mac's own microphone)

    say('== 1. a song with no parts')
    lr.studio('new', name='Rate', wait=1.0); rate = int(studio()['sampleRate'])
    write_song('Plain', rate, with_parts=False); lr.studio('switchSong', name='Plain', wait=1.5)
    st = fresh()
    check('every mix has six part rows, in order, none in the song', all([r['part'] for r in person(st, o)['mix']['backing']] == PARTS
          and [r['id'] for r in person(st, o)['mix']['backing']] == [ID[p] for p in PARTS]
          and not any(r['inSong'] for r in person(st, o)['mix']['backing']) for o in (D, B, G, V)))
    check('no band.backing, no band.job', 'backing' not in st['band'] and 'job' not in st['band'], st['band'].keys())
    check('each mix has the Song channel\'s level (0 dB)', all(person(st, o)['mix']['song'] == {'db': 0} for o in (D, B, G, V)), [person(st, o)['mix']['song'] for o in (D, B, G, V)])
    check('...and sends has no song channel (an older page meets no id it does not know)', all(s['id'] >= 0 for o in (D, B, G, V) for s in person(st, o)['mix']['sends']))
    before = values(st)
    lr.cmd(a='send', owner=D, id=ID['drums'], db=-6, wait=0.1); lr.cmd(a='sendMute', owner=D, id=ID['bass'], on=True, wait=0.3)
    only(before, fresh(), [], 'a part this song has not got is refused')

    say('== 2. a song with four parts of "%s"' % SONG_NAME)
    write_song('Parts', rate); lr.studio('switchSong', name='Parts', wait=1.5); lr.studio('countIn', bars=0)
    st = fresh()
    check('band.backing names the import and its parts', st['band'].get('backing') == {'name': SONG_NAME, 'parts': IN_SONG}, st['band'].get('backing'))
    own = {D: 'drums', B: 'bass', G: 'guitar', V: None}
    for o in (D, B, G, V):
        r = rows(st, o)
        check('%s\'s phone: drums, bass, guitar and vocals in the song, keys and other not' % person(st, o)['name'],
              [p for p in PARTS if r[p]['inSong']] == IN_SONG, [p for p in PARTS if r[p]['inSong']])
        check('...every part auto; off by the rule only the own part (%s)' % own[o],
              all(r[p]['auto'] for p in PARTS) and all(r[p]['mutedHere'] == r[p]['byRule'] == (p == own[o]) for p in PARTS) and all(r[p]['db'] == 0 for p in PARTS),
              {p: (r[p]['mutedHere'], r[p]['byRule'], r[p]['auto'], r[p]['db']) for p in PARTS})
        e = engine_rows(o)
        check('...the same as the engine has in force', all(e[p]['muted'] == r[p]['mutedHere'] and e[p]['auto'] == r[p]['auto'] and e[p]['byRule'] == r[p]['byRule']
              and abs(e[p]['db'] - r[p]['db']) < 1e-6 for p in PARTS))
    check('the singer: Vocals not off by themselves', not rows(st, V)['vocals']['mutedHere'] and not rows(st, V)['vocals']['byRule'])
    check('Labels for showing: Drums ... Other', [r['label'] for r in person(st, D)['mix']['backing']] == ['Drums', 'Bass', 'Guitar', 'Keys', 'Vocals', 'Other'])

    say('== 3. a phone\'s change reaches its own player\'s mix only')
    before = values(st)
    lr.cmd(a='sendMute', owner=D, id=ID['drums'], on=False, wait=0.35)   # Hear Slow Lights' drums
    after = fresh(); only(before, after, [(D, 'drums', 'auto'), (D, 'drums', 'mutedHere')], 'Mason hears the song\'s drums: his drums row only, now set by him')
    check('...the engine gives Mason\'s mix the drums, nobody else\'s mix changed', engine_rows(D)['drums']['left'] > 0.5 and engine_rows(B)['drums']['left'] > 0.5 and engine_rows(G)['guitar']['left'] == 0)
    before = after
    lr.cmd(a='send', owner=B, id=ID['bass'], db=-6, wait=0.35)
    after = fresh(); only(before, after, [(B, 'bass', 'auto'), (B, 'bass', 'db')], 'John\'s bass level: his row only; it stays off (the rule\'s M is kept)')
    check('...-6 dB, muted, set by him', rows(after, B)['bass']['db'] == -6 and rows(after, B)['bass']['mutedHere'] and not rows(after, B)['bass']['auto'], rows(after, B)['bass'])
    before = after
    lr.cmd(a='send', owner=G, id=-2, db=-8, wait=0.35)
    after = fresh(); only(before, after, [(G, 'song', 'db')], 'Yash\'s Song channel (Our takes and tracks): his mix only')

    say('== 4. what is refused')
    before = after
    for c in (dict(a='sendPan', owner=D, id=ID['bass'], pan=-1), dict(a='sendPan', owner=D, id=-2, pan=1), dict(a='sendMute', owner=D, id=-2, on=True),
              dict(a='sendReset', owner=G, id=-2), dict(a='send', owner=D, id=ID['keys'], db=-12), dict(a='sendMute', owner=D, id=ID['other'], on=True),
              dict(a='sendReset', owner=D, id=ID['keys']), dict(a='send', owner=99999, id=ID['drums'], db=-20), dict(a='send', id=ID['drums'], db=-20),
              dict(a='sendMute', id=ID['vocals'], on=True), dict(a='send', owner=D, id=-16, db=-20), dict(a='send', owner=D, id=-3, db=-20)):
        lr.cmd(wait=0.05, **c)
    after = fresh(); only(before, after, [], 'nothing changed: pans, the Song\'s M and Reset, parts not in the song, no owner or not a person, ids that are no channel')
    lr.cmd(a='attach', owner=V, type='Keys', wait=0.8)
    VK = next(r['id'] for r in person(state(), V)['rig'] if r['type'] == 'Keys')
    before = fresh()
    lr.cmd(a='send', owner=VK, id=ID['vocals'], db=-20, wait=0.35)
    only(values(before), values(fresh()), [], 'an attached instrument as owner is refused')
    before = values(fresh())
    lr.cmd(a='sendMute', owner=G, id=ID['drums'], on=True, wait=0.35)   # Yash's phone: drums out of his mix
    after = values(fresh()); only(before, after, [(G, 'drums', 'auto'), (G, 'drums', 'mutedHere')], 'Yash\'s phone mutes drums: Yash\'s mix only; Mason\'s drums untouched')
    check('...Mason still hears the drums he put back', after[(D, 'drums', 'mutedHere')] is False and after[(D, 'drums', 'auto')] is False)

    say('== 5. kept with the song')
    lr.studio('save', wait=0.8)
    text = open(lr.DATA + '/Projects/Parts/project.xml', encoding='utf-8').read()
    check('project.xml holds the players\' part settings (PARTSENDS)', 'PARTSENDS' in text.upper(), text[-600:])
    lr.studio('switchSong', name='Plain', wait=1.5)
    st = fresh()
    check('another song: no parts, band.backing gone', not any(r['inSong'] for r in person(st, D)['mix']['backing']) and 'backing' not in st['band'])
    write_song('Second', rate); lr.studio('switchSong', name='Second', wait=1.5)
    st = fresh()
    check('another song with parts starts automatic for everyone', all(r['auto'] for o in (D, B, G, V) for r in person(st, o)['mix']['backing']),
          {o: [(r['part'], r['auto']) for r in person(st, o)['mix']['backing']] for o in (D, B, G, V)})
    check('...the Song channel\'s level is the player\'s, in every song (Yash -8)', person(st, G)['mix']['song']['db'] == -8)
    lr.studio('switchSong', name='Parts', wait=1.5)
    st = fresh()
    check('back in the song: Mason hears the drums, John\'s bass at -6 (off), Yash\'s drums off',
          not rows(st, D)['drums']['mutedHere'] and not rows(st, D)['drums']['auto'] and rows(st, B)['bass']['db'] == -6 and rows(st, B)['bass']['mutedHere']
          and rows(st, G)['drums']['mutedHere'] and not rows(st, G)['drums']['auto'], (rows(st, D)['drums'], rows(st, B)['bass'], rows(st, G)['drums']))

    say('== 6. Reset')
    before = values(st)
    lr.cmd(a='sendReset', owner=D, id=ID['drums'], wait=0.35)
    after = fresh(); only(before, after, [(D, 'drums', 'auto'), (D, 'drums', 'mutedHere')], 'Mason\'s Reset: drums automatic, off by the rule again, nothing else')
    before = after
    lr.cmd(a='sendReset', owner=B, id=ID['bass'], wait=0.35)
    after = fresh(); only(before, after, [(B, 'bass', 'auto'), (B, 'bass', 'db')], 'John\'s Reset: bass back to 0 dB, automatic (still off by the rule)')
    lr.cmd(a='sendReset', owner=D, id=ID['drums'], wait=0.35)
    only(after, fresh(), [], 'Reset of a part already automatic changes nothing')

    say('== 7. crossing changes')
    lr.cmd(a='send', owner=G, id=ID['bass'], db=-3); lr.studio('partSend', owner=G, part='bass', db=-9, wait=0.4)
    check('a phone, then the Mac: the Mac\'s -9 stays', rows(fresh(), G)['bass']['db'] == -9, rows(state(), G)['bass'])
    lr.studio('partSend', owner=G, part='bass', db=-12, wait=0.0); lr.cmd(a='send', owner=G, id=ID['bass'], db=-4, wait=0.4)
    check('the Mac, then a phone: the phone\'s -4 stays', rows(fresh(), G)['bass']['db'] == -4, rows(state(), G)['bass'])
    for v in (-5, -7.5, -10, -15):   # a drag: only some of its commands arrive, the last always does
        if v in (-5, -15): lr.cmd(a='send', owner=G, id=ID['bass'], db=v)
    check('a drag whose middle commands were lost ends where the last one put it', rows(fresh(0.4), G)['bass']['db'] == -15)
    lr.cmd(a='sendReset', owner=G, id=ID['bass']); lr.cmd(a='send', owner=G, id=ID['bass'], db=-2, wait=0.4)
    r = rows(fresh(), G)['bass']
    check('Reset, then a level: set by him at -2, its M as the rule had it (on)', r['db'] == -2 and not r['auto'] and not r['mutedHere'], r)
    lr.cmd(a='send', owner=G, id=ID['bass'], db=-6); lr.cmd(a='sendReset', owner=G, id=ID['bass'], wait=0.4)
    r = rows(fresh(), G)['bass']
    check('a level, then Reset: automatic at 0 dB', r['db'] == 0 and r['auto'], r)
    lr.cmd(a='sendMute', owner=D, id=ID['drums'], on=False); lr.studio('partSend', owner=D, part='drums', muted=True, wait=0.4)
    r = rows(fresh(), D)['drums']
    check('Hear the drums from the phone, then M on the Mac: one value, muted (the Mac last)', r['mutedHere'] and not r['auto'], r)
    lr.cmd(a='sendReset', owner=D, id=ID['drums'], wait=0.3)

    say('== 8. a phone that was away')
    away = state()
    lr.studio('partSend', owner=B, part='guitar', db=-10, muted=True, wait=0.1); lr.cmd(a='send', owner=B, id=-2, db=-5, wait=0.4)
    back = fresh()
    only(values(away), values(back), [(B, 'guitar', 'auto'), (B, 'guitar', 'db'), (B, 'guitar', 'mutedHere'), (B, 'song', 'db')], 'its first /state back has what changed meanwhile, all of it')
    lr.studio('switchSong', name='Plain', wait=1.5)
    st = fresh()
    check('a song switched while it was away: no part rows in the song, no band.backing', not any(r['inSong'] for r in person(st, B)['mix']['backing']) and 'backing' not in st['band'])
    lr.studio('switchSong', name='Parts', wait=1.5)
    st = fresh()
    check('...and back: John\'s guitar setting is there', rows(st, B)['guitar']['db'] == -10 and rows(st, B)['guitar']['mutedHere'])
    lr.cmd(a='sendReset', owner=B, id=ID['guitar'], wait=0.2)

    say('== 9. during a take')
    lr.cmd(a='input', id=V, ch=0, wait=0.3); lr.studio('countIn', bars=0)
    lr.cmd(a='bandRecord', tag=7, wait=2.0)
    st = state()
    recording = st['band']['recording']
    check('the band is being recorded', recording, st['band'].get('result'))
    if recording:
        lr.cmd(a='sendMute', owner=D, id=ID['drums'], on=False); lr.cmd(a='send', owner=V, id=ID['vocals'], db=-7, wait=0.4)
        st = fresh()
        check('a part changed from the phone during the take', not rows(st, D)['drums']['mutedHere'] and rows(st, V)['vocals']['db'] == -7)
        check('...and the take goes on', st['band']['recording'])
        lr.cmd(a='bandStop', wait=1.8)
        lr.studio('undo', wait=0.8)
        lr.cmd(a='sendReset', owner=D, id=ID['drums']); lr.cmd(a='sendReset', owner=V, id=ID['vocals'], wait=0.3)

    say('== 10. the job line')
    lr.cmd(a='jobTest', active=True, percent=60, state='stopped', name=SONG_NAME, message='', wait=0.35)
    job = state()['band'].get('job')
    check('band.job as the job runner gives it', job == {'name': SONG_NAME, 'percent': 60, 'state': 'stopped', 'message': ''}, job)
    lr.cmd(a='jobTest', active=True, percent=140, state='running', name=SONG_NAME, wait=0.35)
    check('...percent kept within 0-100', state()['band']['job']['percent'] == 100)
    lr.cmd(a='jobTest', active=False, wait=0.35)
    check('...and gone with no job', 'job' not in state()['band'])

    say('== 11. the page')
    lr.cmd(a='sendMute', owner=B, id=ID['vocals'], on=True); lr.cmd(a='send', owner=B, id=ID['vocals'], db=-4, wait=0.4)
    got = page('Mason\'s My mix: the switch, the Song group', prelude(D)
        + probe('mix', MIX) + scroll_to('What I hear') + pg.shot('01-mason-my-mix') + scroll_to('Our takes') + pg.shot('02-mason-song-group')
        + pg.js("document.querySelector('.hearrow .switch').click();") + pg.wait(2.6) + probe('afterSwitch', MIX) + probe('sent', 'window.__sent')
        + scroll_to('Our takes') + pg.shot('03-mason-drums-back')
        + pg.js("[...document.querySelectorAll('.partnote button.reset')].find(b => b.offsetParent).click();") + pg.wait(2.6) + probe('afterReset', MIX)
        + probe('sent2', 'window.__sent')
        + pg.js("[...document.querySelectorAll('.fader .t.opens')].find(t => t.textContent.startsWith('Bass')).click();") + pg.wait(0.6)
        + probe('mrow', '(() => { const r = [...document.querySelectorAll(".panrow")].find(x => x.querySelector(".mm")); return r ? { cap: r.querySelector(".cap").textContent, m: r.querySelector(".mm").textContent, pan: !!r.querySelector("input") } : null; })()')
        + scroll_to('Mute in my mix') + pg.shot('04-mason-bass-opened'))
    m = got.get('mix') or {}
    owns = SONG_NAME + ("'" if SONG_NAME.lower().endswith('s') else "'s")   # (Source/Possessive.h: "Slow Lights' drums")
    check('the switch "Hear %s drums", off, first in the channel list, 56 px' % owns,
          m.get('hear') == [{'text': "Hear %s drums" % owns, 'on': False, 'h': 56}] and m.get('firstRowOfSends') is True, m.get('hear'))
    check('the Song group: head "Song", the divider under "%s"' % SONG_NAME, m.get('head') == 'Song' and (m.get('sub') or '').strip() == SONG_NAME, (m.get('head'), m.get('sub')))
    p = m.get('parts') or []
    check('Our takes · and tracks, then Drums, Bass, Guitar, Vocals', [x['t'] for x in p] == ['Our takes · and tracks', 'Drums', 'Bass', 'Guitar', 'Vocals'], [x['t'] for x in p])
    if len(p) == 5:
        check('Drums: "off", dimmed, "Off: you play drums · auto" in mute blue', p[1]['v'] == 'off' and p[1]['dim'] and p[1]['note'] == 'Off: you play drums · auto' and p[1]['noteOff'], p[1])
        check('Bass, Guitar, Vocals: "auto", 0.0 dB', all(x['note'] == 'auto' and x['v'] == '0.0 dB' and not x['dim'] for x in p[2:]), p[2:])
    check('nothing wider than the screen', m.get('over') == 0, m.get('over'))
    sent = got.get('sent') or []
    check('the switch sends sendMute off for the drums, Mason\'s own', {'a': 'sendMute', 'owner': D, 'id': ID['drums'], 'on': False} in sent, sent)
    a = got.get('afterSwitch') or {}
    ap = a.get('parts') or []
    check('...the switch on; Drums "set by you · Reset", its level shown again', a.get('hear', [{}])[0].get('on') is True and len(ap) == 5
          and ap[1]['note'] == 'set by you · Reset' and ap[1]['v'] == '0.0 dB' and not ap[1]['dim'], (a.get('hear'), ap[1:2]))
    check('...Reset is a 44 px target', (a.get('resets') or [0])[0] >= 44, a.get('resets'))
    check('Reset sends sendReset; the drums are off by the rule again', {'a': 'sendReset', 'owner': D, 'id': ID['drums']} in (got.get('sent2') or [])
          and ((got.get('afterReset') or {}).get('parts') or [{}, {}])[1].get('note') == 'Off: you play drums · auto', got.get('afterReset'))
    check('a part opened: "Mute in my mix" and M, no pan', got.get('mrow') == {'cap': 'Mute in my mix', 'm': 'M', 'pan': False}, got.get('mrow'))
    check('Mason\'s Live Room has the drums automatic again', rows(state(), D)['drums']['auto'])

    got = page('John\'s My mix: a part set by him, muted', prelude(B) + scroll_to('Our takes') + probe('mix', MIX) + pg.shot('05-john-song-group'))
    p = (got.get('mix') or {}).get('parts') or []
    vocals = next((x for x in p if x['t'] == 'Vocals'), {})
    check('John\'s Vocals: "off", "set by you · Reset"; his Bass off by the rule', vocals.get('v') == 'off' and vocals.get('note') == 'set by you · Reset'
          and next((x for x in p if x['t'] == 'Bass'), {}).get('note') == 'Off: you play bass · auto', p)
    got = page('Lee\'s My mix: no switch (nothing of the singer\'s is off by the rule)', prelude(V) + probe('mix', MIX))
    check('the singer has no switch, and the Song group', (got.get('mix') or {}).get('hear') == [] and (got.get('mix') or {}).get('head') == 'Song', got.get('mix'))

    lr.cmd(a='jobTest', active=True, percent=60, state='stopped', name=SONG_NAME, wait=0.3)
    REC = '''(() => { const j = document.querySelector('.job'); const a = document.querySelector('.rec-also');
      return { job: j && j.style.display !== 'none' ? j.innerText.trim().split('\\n') : null, also: a && a.style.display !== 'none' ? a.textContent : null,
               jobAboveButton: !!j && !!document.querySelector('.rec-main') && (j.compareDocumentPosition(document.querySelector('.rec-main')) & 4) !== 0 }; })()'''
    got = page('the Record screen: the job line', prelude(D) + pg.js('openRecord();') + pg.wait(0.8) + probe('rec', REC) + pg.shot('06-record-job-stopped')
               + pg.js("post({ a: 'jobTest', active: true, percent: 42, state: 'paused', name: %s });" % json.dumps(SONG_NAME)) + pg.wait(2.6) + probe('rec2', REC)
               + pg.shot('07-record-job-paused')
               + sum((pg.js("post({ a: 'jobTest', active: true, percent: 0, state: %s, name: %s, message: %s });" % (json.dumps(st), json.dumps(SONG_NAME), json.dumps(msg)))
                         + pg.wait(2.6) + probe('rec-' + st, REC)
                         for st, msg in (('reading', ''), ('queued', ''), ('takeQueued', ''), ('waiting', 'Song 2'), ('memory', ''))), []))
    check('"Separating stopped at 60 % · finish it on the Mac", the song\'s name under it, above the record button',
          (got.get('rec') or {}).get('job') == ['Separating stopped at 60 % · finish it on the Mac', SONG_NAME] and (got.get('rec') or {}).get('jobAboveButton'), got.get('rec'))
    check('"The backing song is not." under the record button', (got.get('rec') or {}).get('also') == 'The backing song is not.', got.get('rec'))
    check('paused: "Paused while you play · Separating %s · 42 %%"' % SONG_NAME, (got.get('rec2') or {}).get('job') == ['Paused while you play · Separating %s · 42 %%' % SONG_NAME], got.get('rec2'))
    sep = 'Separating %s' % SONG_NAME
    for st, words in (('reading', ['Reading %s\u2026' % SONG_NAME]), ('queued', ['Starts in a moment', sep]), ('takeQueued', ['Starts when the take ends', sep]),
                      ('waiting', ['Waiting: Song 2 first', sep]), ('memory', ['Paused: this Mac is short of memory \u00b7 close other programs', sep + ' \u00b7 0 %'])):
        check('%s: %r' % (st, words), (got.get('rec-' + st) or {}).get('job') == words, got.get('rec-' + st))
    lr.cmd(a='jobTest', active=False, wait=0.3)
    say('   pictures: %s' % pg.SHOTS)
finally:
    lr.stop()

say()
say('%d checks, %d failed' % (count[0], len(failures)))
for f in failures: say('  FAILED: ' + f)
sys.exit(1 if failures else 0)
