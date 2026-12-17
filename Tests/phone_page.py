# The phone page itself, drawn in WebKit (docs/nam-plan.md 5d section 15d point 3, 5e section 17 "Before the deploy" 3).
# Tests/phone_pan.py and phone_pedals.py talk to Live Room as the page would, through Python; this one loads the real
# Assets/remote.html from a muted test copy in WebKit (Tests/wk.swift, the engine of every iPhone browser) at 390 x 844,
# walks the states below, reads what the page draws, and fails on any JavaScript error, any console.error and any step
# that throws. A picture of every state is saved (LIVEROOM_PHONE_SHOTS, else the work folder's phone-page-shots).
#
#  1. My mix on a pair: every channel's pan beside its name ("Centre"), "Hears through", no one-output note; a player's
#     own channel opened: pan bar, its read-out, M; a pan drag and an M tap on another channel send sendPan (the
#     last value) and sendMute, and Live Room has them; the row then says "Muted in my mix";
#  2. the Doubler off: the grey line under it on Levels ("Sounds like two guitarists playing your part...");
#  3. the Doubler on, the mix on a pair: the own channel reads "doubled" closed and open, the pan bar off, and the
#     line "Doubled: plays on both sides. Turn off your Doubler to pan it."; another player's mix says the name;
#     Levels has no one-output line, and Spread reads "6 ms · tight";
#  4. the mix on one output: every pan reads "off", the note names a free pair or "a pair", mono wins over doubled;
#     Levels: "Not heard in your headphones: one output. Choose ... in Hears through.";
#  5. no mix of their own and the Main mix on one output: "Not heard on the room's speakers: one output. Choose ...
#     in the Main mix's Output, on the computer."; My mix asks for an output;
#  6. players who are not amp players (drums with no plugin, vocals): My mix draws, their own channel opens;
#  7. Pedals: the Boost, two pedals of one name and one named "Boost": a card each, in the board's order, each with
#     its own switch and knobs; a board change while the page is open (a new `shape`): the page asks /params again
#     and draws the new card; a pedal at its limit (dimmed, working), one whose file could not be read, and one not
#     on this computer (name and reason only);
#  8. a narrow phone (320 x 568): My mix opened and Levels, nothing wider than the screen;
#  9. the Tone King and Nolly Amp pages with no picture: the rooms' pictures they showed went with the rooms
#     (docs/stage-tabs-plan.md c1); the page still opens and fits (a stand-in description of each plugin, which a test
#     copy does not have).
#
# A band of the check's own (lr.own_band): three players made here; the pedals are made-up files (Tests/amp_models.py).
# Silent test copy, its own data folder; never the real app.   python3 Tests/phone_page.py
import json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models
import page as pg

AMP = 'Neural Amp Modeler'
DRIVE = lr.WORK + '/drive-phone-page'
MADE = lr.WORK + '/phone-page-made'
pg.SHOTS = os.environ.get('LIVEROOM_PHONE_SHOTS', lr.WORK + '/phone-page-shots')
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def drive(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done): return open(done).read().strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def state(): return lr.get('/state')
def fresh(wait=0.4): time.sleep(wait); return state()
def person(st, o): return next(m for m in st['members'] if m['id'] == o)
def send(st, o, i): return next(s for s in person(st, o)['mix']['sends'] if s['id'] == i)
def rigs(): return {r['id']: r for m in state()['members'] for r in m['rig']}
def params(): return lr.get('/params?id=%d' % G)
def values(): return lr.get('/values?id=%d' % G)
def settled(n=100):
    for _ in range(n):
        v = values()
        if 'loading' not in v.get('states', []): return v
        time.sleep(0.05)
    return values()
def board(*ids): lr.cmd(a='board', id=G, ids=','.join(ids), wait=0.3); return settled()
def add_pedal(path, **look):
    before = lr.get('/amps?id=0')['pedalAdds']; lr.cmd(a='pedalAdd', file=path, wait=0.1, **look)
    for _ in range(200):
        a = lr.get('/amps?id=0')
        if a['pedalAdds'] > before: return a['lastPedal']
        time.sleep(0.05)
    raise Exception('nothing was said about ' + path)
def doubler(on):
    d = next(q['i'] for q in params()['params'] if q['name'] == 'Doubler')
    lr.cmd(a='param', id=G, i=d, v=1 if on else 0, wait=0.6)

# ---- the page, in WebKit -----------------------------------------------------------------------------------------
def probe(tag, expr): return pg.js('return "P " + %s + " " + JSON.stringify(%s);' % (json.dumps(tag), expr))
def shot(name): return pg.shot(name)
def wait(s): return pg.wait(s)
def js(code): return pg.js(code)

# Before every run (Tests/wk.swift keeps page errors and console.error from the start): no transitions (an off-screen
# WebKit window never ends them), every fetch and every command the page sends kept, the band waited for, the player chosen.
def prelude(who):
    return js('''
const q = document.createElement('style'); q.textContent = '*, *::before, *::after { transition:none !important; }'; document.head.append(q);
window.__asked = []; const f = window.fetch; window.fetch = function (u, o) { window.__asked.push(String(u)); return f.call(this, u, o); };
window.__sent = []; const p = post; post = c => { window.__sent.push(JSON.parse(JSON.stringify(c))); p(c); };
window.__row = who => [...document.querySelectorAll('.fader .t.opens')].find(t => t.querySelector('em') && t.querySelector('em').textContent === who);
window.__sleep = ms => new Promise(r => setTimeout(r, ms));
for (let n = 0; n < 80 && !band; n++) await __sleep(100);
if (!band) return 'NO BAND';
me = %d; keep('me', String(me)); openSend = null; view = null; desc = null; shape = ''; render(); window.scrollTo(0, 0);
''' % who) + wait(0.6)

MIX = '''(() => {
  const vis = n => !!n && n.offsetParent !== null && n.style.display !== 'none';
  const one = [...document.querySelectorAll('#app .note')].find(n => n.textContent.startsWith('One output'));
  const warn = [...document.querySelectorAll('#app .note')].find(n => n.textContent.startsWith('Choose the output'));
  const shared = [...document.querySelectorAll('#app .note')].find(n => n.textContent.startsWith('Shared with'));
  return { rows: [...document.querySelectorAll('.fader .t.opens')].map(t => t.textContent),
           heads: [...document.querySelectorAll('#app h2')].map(h => h.textContent),
           labels: [...document.querySelectorAll('#app .field label')].map(l => l.textContent),
           one: vis(one) ? one.textContent : '', warn: vis(warn) ? warn.textContent : '', shared: vis(shared) ? shared.textContent : '',
           over: document.documentElement.scrollWidth - innerWidth };
})()'''
PAN = '''(() => {
  const r = document.querySelector('.panrow'); if (!r) return null;
  const why = r.nextElementSibling, mm = r.querySelector('.mm');
  return { ro: r.querySelector('.ro').textContent, disabled: r.querySelector('input').disabled, m: mm ? mm.textContent : null,
           mOn: !!mm && mm.classList.contains('on'), why: why && why.style.display !== 'none' ? why.textContent : '',
           h: Math.round(r.getBoundingClientRect().height), over: document.documentElement.scrollWidth - innerWidth };
})()'''
PLUGIN = '''(() => {
  const vis = n => n.offsetParent !== null && n.style.display !== 'none';
  return { h1: (document.querySelector('#app h1') || {}).textContent, section, chips: [...document.querySelectorAll('.chips button')].map(b => b.textContent),
           notes: [...document.querySelectorAll('#app .note')].filter(vis).map(n => n.textContent),
           spread: (document.getElementById('app').innerText.match(/\\d+(\\.\\d)? ms · \\w+/) || [''])[0],
           hint: [...document.querySelectorAll('#app p.hint')].map(h => h.textContent),
           cards: [...document.querySelectorAll('#app .card')].map(c => {
             const controls = c.querySelector(':scope > div:not(.top):not(.why)'), why = c.querySelector(':scope > .why');
             return { title: (c.querySelector(':scope > .top .name') || {}).textContent || '', off: c.classList.contains('off'),
                      why: why && why.style.display !== 'none' ? why.textContent : '',
                      whyUnderName: !!why && !!why.previousElementSibling && why.previousElementSibling.classList.contains('top'),
                      controls: controls ? controls.children.length : 0, shown: !!controls && controls.style.display !== 'none' };
           }),
           over: document.documentElement.scrollWidth - innerWidth };
})()'''
def open_row(who): return js('const t = __row(%s); if (!t) return "NO ROW " + %s; t.click();' % (json.dumps(who), json.dumps(who))) + wait(0.5)
def scroll_to(text):
    return js('''const e = [...document.querySelectorAll('#app *')].filter(x => x.children.length === 0 && x.textContent.includes(%s) && x.offsetParent).shift();
if (!e) return "NOT FOUND " + %s; e.scrollIntoView({ block: 'center' });''' % (json.dumps(text), json.dumps(text))) + wait(0.4)
def open_amp(sec):
    return js('openPlugin(%d);' % G) + wait(2.5) + js('section = %s; shape = ""; render(); window.scrollTo(0, 0);' % json.dumps(sec)) + wait(1.2)

def page(label, steps, width=390, height=844):
    """one WebKit run; what the probes said, by tag. Any page error, console.error or step that threw fails it."""
    say('--- page: ' + label)
    lines = pg.run(steps + probe('warn', 'window.__warn'), width, height)
    got, bad, errs = {}, [], None
    for l in lines:
        l = l.strip()
        if l.startswith('P '):
            tag, _, j = l[2:].partition(' ')
            got[tag] = json.loads(j) if j and j != 'undefined' else None
        elif l.startswith('page errors: '): errs = json.loads(l[len('page errors: '):])
        elif l.startswith(('JS ERROR', 'TIMEOUT', 'LOAD FAILED', 'PICTURE FAILED', 'NO ', 'NOT FOUND')): bad.append(l)
    if got.get('warn'): say('   console.warn (not a failure): %s' % got['warn'])
    check('%s: no JavaScript error, no console.error, every step ran' % label, errs == [] and not bad, (errs, bad))
    return got

# ---- the band -----------------------------------------------------------------------------------------------------
lr.own_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
shutil.rmtree(pg.SHOTS, ignore_errors=True); os.makedirs(pg.SHOTS)
made = amp_models.write_pedals(MADE)
src = lr.REPO + '/Tests/wk.swift'
if not os.path.exists(pg.WK) or os.path.getmtime(pg.WK) < os.path.getmtime(src):
    built = subprocess.run(['swiftc', '-O', src, '-o', pg.WK], capture_output=True, text=True)
    check('Tests/wk.swift builds', built.returncode == 0, built.stderr[-2000:])
lr.start(wait_for_kit=False)
try:
    # The band's limit as this copy was built (amp::Library::bandRoom), read here and put back where the pedal at the
    # computer's limit has moved it. No number is written: docs/nam-plan.md 5e section 18 (22 until P7, which may raise it).
    LIMIT = lr.get('/amps?id=0')['room']['limit']
    lr.cmd(a='addMember', type='Guitar', wait=0.5); lr.cmd(a='addMember', type='Drums', wait=0.5); lr.cmd(a='addMember', type='Vocals', wait=0.5)
    for _ in range(40):
        if len(state()['members']) >= 3: break
        time.sleep(0.25)
    st = state()
    A, B, C = [m['id'] for m in st['members']][:3]
    for who, name in ((A, 'Ana'), (B, 'Ben'), (C, 'Cleo')): lr.cmd(a='renameMember', owner=who, name=name)
    G = A
    lr.cmd(a='input', id=G, ch=-1, wait=0.2)
    lr.cmd(a='plugin', id=G, name=AMP, wait=0.5)
    for _ in range(120):
        r = rigs()[G]
        if (r.get('plugin') or '') == AMP and not r.get('loading'): break
        time.sleep(0.25)
    st = fresh()
    stereo = [o['code'] for o in st['outputs'] if o['code'] >= 1000]
    single = [o['code'] for o in st['outputs'] if o['code'] < 1000]
    check('three players of the check\'s own (guitar through %s, drums, vocals), and the device has a pair and a single output' % AMP,
          rigs()[G].get('plugin') == AMP and len(st['members']) == 3 and stereo and single, (rigs()[G], [o['name'] for o in st['outputs']]))
    say('   Ana\'s input as Live Room says it: %s' % rigs()[G].get('input'))
    say('   outputs of the device the copy opened: %s' % [o['name'] for o in st['outputs']])
    for who in (A, B, C): lr.cmd(a='mixOutput', owner=who, code=stereo[0])
    f = DRIVE + '/dump.json'; drive('do engine dump ' + f); main_was = json.load(open(f))['mainOutput']
    st = fresh()
    check('each has a mix of their own on the first pair', all(person(st, o)['mix']['available'] and person(st, o)['mix']['output'] == stereo[0] for o in (A, B, C)))

    # ---- 1 and 2: on a pair, the Doubler off
    got = page('My mix on a pair; the own channel opened; a pan drag and an M tap; Levels with the Doubler off', prelude(A)
        + probe('mix', MIX) + shot('01-my-mix-pair') + scroll_to('What I hear') + shot('02-my-mix-pair-rows')
        + open_row('Me') + probe('own', PAN) + scroll_to('Pan') + shot('03-own-channel-open')
        + open_row('Ben') + probe('ben', PAN)
        + js('''const r = document.querySelector('.panrow input');
r.dispatchEvent(new PointerEvent('pointerdown', { bubbles: true, pointerType: 'touch' }));
for (const v of [-0.2, -0.35, -0.5, -0.6]) { r.value = v; r.dispatchEvent(new Event('input', { bubbles: true })); await __sleep(45); }
r.dispatchEvent(new PointerEvent('pointerup', { bubbles: true, pointerType: 'touch' }));''') + wait(0.4)
        + js('document.querySelector(".panrow .mm").click();') + wait(2.6)
        + probe('sent', 'window.__sent') + probe('benAfter', PAN)
        + probe('benNote', '(() => { const n = [...document.querySelectorAll(".sendnote")].find(x => x.style.display !== "none" && x.textContent); return n ? n.textContent : ""; })()')
        + scroll_to('Muted in my mix') + shot('04-pan-dragged-and-muted')
        + open_amp('Levels') + probe('amp', PLUGIN) + scroll_to('Sounds like') + shot('05-levels-doubler-off'))
    m = got.get('mix') or {}
    check('My mix: "What I hear", "Hears through" and every channel with "Centre" beside its name (%s)' % m.get('rows'),
          'What I hear' in m.get('heads', []) and 'Hears through' in m.get('labels', []) and len(m.get('rows', [])) == 3
          and all(r.endswith('Centre') for r in m['rows']) and m['rows'][0].startswith('Me · '), m)
    check('   no one-output note and nothing wider than the screen', m.get('one') == '' and m.get('over') == 0, m)
    check('   the mix shared with the Main mix and the others says "the Main mix", as the glossary writes it (%r)' % m.get('shared'),
          m.get('shared') == 'Shared with the Main mix, Ben, Cleo: you will hear both mixes added together.', m.get('shared'))
    o = got.get('own') or {}
    check('own channel opened: pan bar working, "Centre", M, no line under it', o.get('ro') == 'Centre' and o.get('disabled') is False and o.get('m') == 'M' and o.get('why') == '', o)
    sent = got.get('sent') or []
    pans = [c for c in sent if c.get('a') == 'sendPan']; mutes = [c for c in sent if c.get('a') == 'sendMute']
    check('the drag sent sendPan for Ben in Ana\'s mix, the last at -0.6 (%d sent)' % len(pans),
          pans and all(c['owner'] == A and c['id'] == B for c in pans) and abs(pans[-1]['pan'] + 0.6) < 1e-6, pans)
    check('the M tap sent sendMute on for Ben in Ana\'s mix, once', mutes == [{'a': 'sendMute', 'owner': A, 'id': B, 'on': True}], mutes)
    st = fresh()
    check('   Live Room has them: Ben at L60 and muted in Ana\'s mix only, not for everyone',
          abs(send(st, A, B)['pan'] + 0.6) < 1e-4 and send(st, A, B)['mutedHere'] is True and send(st, C, B)['mutedHere'] is False and rigs()[B]['muted'] is False, send(st, A, B))
    ba = got.get('benAfter') or {}
    check('   and the page reads them back: "L60", M lit, "Muted in my mix" under the row', ba.get('ro') == 'L60' and ba.get('mOn') is True and got.get('benNote') == 'Muted in my mix', (ba, got.get('benNote')))
    a = got.get('amp') or {}
    check('Levels, the Doubler off: "Sounds like two guitarists playing your part, one left, one right."',
          a.get('h1') == AMP and a.get('section') == 'Levels' and 'Sounds like two guitarists playing your part, one left, one right.' in a.get('notes', []), a)
    check('   Spread reads "6 ms · tight" (%r)' % a.get('spread'), a.get('spread') == '6 ms · tight', a.get('spread'))
    lr.cmd(a='sendPan', owner=A, id=B, pan=0); lr.cmd(a='sendMute', owner=A, id=B, on=False)

    # ---- 3: the Doubler on, the mix on a pair
    doubler(True); st = fresh()
    check('the Doubler on: Ana\'s channel reads doubled in every mix', all(send(st, o, A)['doubled'] for o in (A, B, C)), [send(st, o, A) for o in (A, B, C)])
    got = page('the Doubler on, the mix on a pair', prelude(A)
        + scroll_to('What I hear') + probe('mix', MIX) + open_row('Me') + probe('own', PAN) + scroll_to('Pan') + shot('06-own-channel-doubled')
        + open_amp('Levels') + probe('amp', PLUGIN) + shot('07-levels-doubler-on-pair')
        + js('me = %d; keep("me", String(me)); view = null; desc = null; openSend = null; shape = ""; render();' % B) + wait(0.8)
        + open_row('Ana') + probe('ben', PAN) + scroll_to('Pan') + shot('08-ben-sees-ana-doubled'))
    m = got.get('mix') or {}
    check('My mix: Ana\'s own channel reads "doubled" beside its name, the others "Centre" (%s)' % m.get('rows'),
          m.get('rows') and m['rows'][0].endswith('doubled') and all(r.endswith('Centre') for r in m['rows'][1:]), m)
    o = got.get('own') or {}
    check('own channel opened: pan bar off, "doubled", M still there, "Doubled: plays on both sides. Turn off your Doubler to pan it."',
          o.get('ro') == 'doubled' and o.get('disabled') is True and o.get('m') == 'M' and o.get('why') == 'Doubled: plays on both sides. Turn off your Doubler to pan it.', o)
    a = got.get('amp') or {}
    check('Levels, the Doubler on, the mix on a pair: no line under it', not any(n.startswith(('Not heard', 'Sounds like')) for n in a.get('notes', [])), a.get('notes'))
    b = got.get('ben') or {}
    check('in Ben\'s mix Ana\'s channel: "Turn off Ana\'s Doubler to pan it."', b.get('ro') == 'doubled' and b.get('why') == 'Doubled: plays on both sides. Turn off Ana\'s Doubler to pan it.', b)

    # ---- 4: the mix on one output
    lr.cmd(a='mixOutput', owner=A, code=single[0]); st = fresh()
    pair = person(st, A)['mix'].get('freePair') or 'a pair'
    check('Ana\'s mix on one output: hears "one", free pair %r' % pair, person(st, A)['mix']['hears'] == 'one' and person(st, A)['mix']['mono'] is True, person(st, A)['mix'])
    got = page('the mix on one output, the Doubler on', prelude(A)
        + scroll_to('What I hear') + probe('mix', MIX) + shot('09-my-mix-one-output')
        + open_row('Me') + probe('own', PAN) + scroll_to('Pan') + shot('10-own-channel-one-output')
        + open_amp('Levels') + probe('amp', PLUGIN) + scroll_to('Not heard') + shot('11-levels-one-output'))
    m = got.get('mix') or {}
    check('My mix: every channel reads "off" beside its name, mono winning over doubled (%s)' % m.get('rows'), m.get('rows') and all(r.endswith('off') for r in m['rows']), m)
    check('   "One output: pan is off. Choose %s in Hears through."' % pair, m.get('one') == 'One output: pan is off. Choose %s in Hears through.' % pair, m.get('one'))
    o = got.get('own') or {}
    check('own channel opened: "off", pan bar off, no doubled line (one output wins)', o.get('ro') == 'off' and o.get('disabled') is True and o.get('why') == '', o)
    a = got.get('amp') or {}
    check('Levels: "Not heard in your headphones: one output. Choose %s in Hears through."' % pair,
          'Not heard in your headphones: one output. Choose %s in Hears through.' % pair in a.get('notes', []), a.get('notes'))

    # ---- 5: no mix of their own, the Main mix on one output
    lr.cmd(a='mixOutput', owner=A, code=-1); drive('do engine mainoutput %d' % single[0]); st = fresh()
    pair = person(st, A)['mix'].get('freePair') or 'a pair'
    check('Ana with no output of her own, the Main mix on one output: hears "one"', person(st, A)['mix']['hears'] == 'one' and person(st, A)['mix']['output'] < 0, person(st, A)['mix'])
    got = page('no mix of her own, the Main mix on one output', prelude(A)
        + scroll_to('What I hear') + probe('mix', MIX) + shot('12-my-mix-no-output')
        + open_amp('Levels') + probe('amp', PLUGIN) + scroll_to('Not heard') + shot('13-levels-room-speakers'))
    m = got.get('mix') or {}
    check('My mix asks for an output: "Choose the output your headphones or monitor are plugged into."', m.get('warn') == 'Choose the output your headphones or monitor are plugged into.', m)
    a = got.get('amp') or {}
    check('Levels: "Not heard on the room\'s speakers: one output. Choose %s in the Main mix\'s Output, on the computer."' % pair,
          'Not heard on the room\'s speakers: one output. Choose %s in the Main mix\'s Output, on the computer.' % pair in a.get('notes', []), a.get('notes'))
    drive('do engine mainoutput %d' % main_was if main_was >= 0 else 'do engine mainoutput off')
    lr.cmd(a='mixOutput', owner=A, code=stereo[0]); doubler(False)

    # ---- 6: players who are not amp players
    got = page('the drummer (no plugin) and the singer', prelude(B)
        + probe('drumsTop', MIX) + shot('14-drums-my-sound')
        + scroll_to('What I hear') + open_row('Me') + probe('drums', PAN) + probe('drumsMix', MIX) + scroll_to('Pan') + shot('15-drums-my-mix-open')
        + js('me = %d; keep("me", String(me)); openSend = null; shape = ""; render();' % C) + wait(0.8)
        + probe('vocalsTop', MIX) + shot('16-vocals-my-sound')
        + scroll_to('What I hear') + open_row('Me') + probe('vocals', PAN) + probe('vocalsMix', MIX) + scroll_to('Pan') + shot('17-vocals-my-mix-open'))
    for who, key in (('drums', 'drums'), ('vocals', 'vocals')):
        m, o = got.get(key + 'Mix') or {}, got.get(key) or {}
        check('%s: My mix draws its three channels, own first, and the own channel opens: pan bar, "Centre", M' % who,
              len(m.get('rows', [])) == 3 and m['rows'][0].startswith('Me · ') and o.get('ro') == 'Centre' and o.get('disabled') is False and o.get('m') == 'M' and m.get('over') == 0, (m, o))

    # ---- 7: pedals
    green = add_pedal(made['drive_a'], name='Green Drive', knobs='drive,tone', paint='racing-green', knobStyle='black', light='green')
    red = add_pedal(made['drive_b'], name='Red Fuzz', knobs='drive,tone', paint='signal-red', knobStyle='cream', light='green')
    twin = add_pedal(made['late'], name='Red Fuzz', knobs='drive,tone', paint='signal-red', knobStyle='cream', light='green')
    called = add_pedal(made['a1_1'], name='Boost', knobs='drive', paint='racing-green', knobStyle='black', light='green')
    check('four made-up pedals saved, two called Red Fuzz and one called Boost', all(x.get('ok') for x in (green, red, twin, called)), [x.get('error') for x in (green, red, twin, called)])
    GREEN, RED, TWIN, CALLED = green['id'], red['id'], twin['id'], called['id']
    v = board('boost', RED, TWIN, CALLED)
    check('on Ana\'s board: Boost, Red Fuzz, Red Fuzz, Boost, all playing', v.get('states') == ['playing'] * 4, v.get('states'))
    got = page('Pedals: two of one name and one called Boost; then the board changed while the page is open', prelude(A)
        + open_amp('Pedals') + probe('four', PLUGIN) + shot('18-pedals-four') + scroll_to('Adding and moving') + shot('19-pedals-four-end')
        + js('window.__asked.length = 0; post({ a: "board", id: %d, ids: "boost,%s" });' % (G, GREEN)) + wait(3.5)
        + probe('asked', 'window.__asked') + probe('after', PLUGIN) + js('window.scrollTo(0, 0);') + wait(0.3) + shot('20-pedals-after-board-change'))
    a = got.get('four') or {}
    cards = [c for c in a.get('cards', []) if c['title']]
    check('a card for each entry, in the board\'s order: Boost, Red Fuzz, Red Fuzz, Boost (%s)' % [c['title'] for c in cards],
          [c['title'] for c in cards] == ['Boost', 'Red Fuzz', 'Red Fuzz', 'Boost'], a.get('cards'))
    check('   each with its own controls: the Boost 3, each Red Fuzz 4 (switch, Drive, Tone, Level), the pedal called Boost 3 (%s)' % [c['controls'] for c in cards],
          [c['controls'] for c in cards] == [3, 4, 4, 3] and all(c['shown'] and not c['off'] and not c['why'] for c in cards), cards)
    check('   the hint: "Adding and moving pedals is on the computer: Ana\'s gear › %s › Pedals › Edit pedals."' % AMP,
          'Adding and moving pedals is on the computer: Ana\'s gear › %s › Pedals › Edit pedals.' % AMP in a.get('hint', []), a.get('hint'))
    asked = got.get('asked') or []
    check('the board changed on the computer while the page was open: it asked /params again (%s)' % [u for u in asked if 'params' in u],
          any(u.startswith('/params?id=%d' % G) for u in asked), asked)
    af = got.get('after') or {}
    check('   and drew the new board: Boost, Green Drive', [c['title'] for c in af.get('cards', []) if c['title']] == ['Boost', 'Green Drive'], af.get('cards'))

    # at its limit: a scene that holds Green Drive, recalled with no room for it (as Tests/phone_pedals.py 6)
    board('boost', GREEN); lr.cmd(a='scene', n=-1, wait=1.0); board('boost')
    lr.cmd(a='bandRoom', limit=0.001, wait=0.2); lr.cmd(a='scene', n=0, wait=1.0); v = settled()
    check('Green Drive brought back with no room: noRoom', v.get('states') == ['playing', 'noRoom'], v.get('states'))
    got = page('Pedals: one at the computer\'s limit', prelude(A) + open_amp('Pedals') + probe('p', PLUGIN) + scroll_to('Green Drive') + shot('21-pedal-no-room'))
    c = next((c for c in (got.get('p') or {}).get('cards', []) if c['title'] == 'Green Drive'), {})
    check('   its card dimmed, its controls still there, "Not playing: computer at its limit. Try again on the computer."',
          c.get('off') is True and c.get('shown') is True and c.get('controls') == 4 and c.get('why') == 'Not playing: computer at its limit. Try again on the computer.', c)
    check('   the reason under its name, above the dimmed knobs', c.get('whyUnderName') is True, c)
    lr.cmd(a='bandRoom', limit=LIMIT, wait=0.2); lr.cmd(a='boardAgain', id=G, wait=0.3); settled()

    # unreadable: junk over Red Fuzz's copy, then put on again (as Tests/amp_page.py)
    copy = lr.DATA + '/Pedals/' + RED + '.nam'
    check('Red Fuzz\'s copy is in the band\'s folder', os.path.exists(copy), os.listdir(lr.DATA + '/Pedals') if os.path.isdir(lr.DATA + '/Pedals') else 'no Pedals folder')
    board('boost')
    with open(copy, 'w') as fh: fh.write('{ this is not a pedal ' + 'x' * 4000)
    lr.cmd(a='board', id=G, ids='boost,' + RED, wait=0.3)
    for _ in range(100):
        v = values()
        if len(v.get('states', [])) == 2 and v['states'][1] not in ('loading', 'playing'): break
        time.sleep(0.1)
    check('Red Fuzz\'s file damaged: unreadable', v.get('states') == ['playing', 'unreadable'], v.get('states'))
    got = page('Pedals: one whose file could not be read', prelude(A) + open_amp('Pedals') + probe('p', PLUGIN) + scroll_to('Red Fuzz') + shot('22-pedal-unreadable'))
    c = next((c for c in (got.get('p') or {}).get('cards', []) if c['title'] == 'Red Fuzz'), {})
    check('   its name and the reason only: "Not playing: its file could not be read. Fix it on the computer: Ana\'s gear › %s › Pedals."' % AMP,
          c.get('shown') is False and c.get('why') == 'Not playing: its file could not be read. Fix it on the computer: Ana\'s gear › %s › Pedals.' % AMP, c)

    # not on this computer: Green Drive deleted from the saved pedals, then the scene that holds it
    lr.cmd(a='pedalRemove', pedal=GREEN, wait=0.6); lr.cmd(a='scene', n=0, wait=1.0); v = settled()
    check('Green Drive deleted, the scene recalled: missing', v.get('states') == ['playing', 'missing'], v.get('states'))
    got = page('Pedals: one not on this computer', prelude(A) + open_amp('Pedals') + probe('p', PLUGIN) + scroll_to('Green Drive') + shot('23-pedal-missing'))
    c = next((c for c in (got.get('p') or {}).get('cards', []) if c['title'] == 'Green Drive'), {})
    check('   its name and the reason only: "Not playing: not on this computer. Fix it on the computer: Ana\'s gear › %s › Pedals."' % AMP,
          c.get('controls') == 0 and c.get('why') == 'Not playing: not on this computer. Fix it on the computer: Ana\'s gear › %s › Pedals.' % AMP, c)

    # ---- 8: a narrow phone
    doubler(True); lr.cmd(a='mixOutput', owner=A, code=single[0]); st = fresh()
    got = page('a narrow phone (320 x 568), one output, the Doubler on', prelude(A)
        + scroll_to('What I hear') + open_row('Me') + probe('mix', MIX) + probe('own', PAN) + scroll_to('Pan') + shot('24-narrow-my-mix')
        + open_amp('Levels') + probe('amp', PLUGIN) + scroll_to('Not heard') + shot('25-narrow-levels'), 320, 568)
    m, a = got.get('mix') or {}, got.get('amp') or {}
    check('nothing wider than a 320 px screen on My mix or Levels (%s, %s)' % (m.get('over'), a.get('over')), m.get('over') == 0 and a.get('over') == 0, (m.get('over'), a.get('over')))
    check('   and the one-output lines are still there', m.get('one', '').startswith('One output: pan is off.') and any(n.startswith('Not heard in your headphones') for n in a.get('notes', [])), (m.get('one'), a.get('notes')))

    # ---- 9: the Tone King and Nolly Amp pages: no picture since the rooms went (docs/stage-tabs-plan.md c1; they were the rooms' own, /art/look/)
    # Those plugins are not in a test copy (made-up bands, no real plugins), so the page is handed a stand-in description
    # of each, holding only the controls the picture follows, in place of /params and /values. The picture is Live Room's.
    # (A picture just arrived is not painted in an off-screen WebKit until something asks for a paint: the first snapshot
    # does, and is taken again half a second later, so the saved picture shows it. Seen 2026-12-15: one shot, a blank.)
    def stand_in(plugin, params, v):
        d = dict(id=G, plugin=plugin, params=[dict(i=i, group='Amp', unit='', default=0, **q) for i, q in enumerate(params)], v=v, t=[''] * len(v), count=len(v))
        return js('const d = %s; const f = window.fetch; window.fetch = function (u, o) { const s = String(u);'
                  ' if (s.startsWith("/params?") || s.startsWith("/values?")) return Promise.resolve(new Response(JSON.stringify(d), { headers: { "Content-Type": "application/json" } }));'
                  ' return f.call(this, u, o); };' % json.dumps(d))
    PICTURE = '''(() => { const i = document.querySelector(%s); if (!i) return null; const r = i.getBoundingClientRect();
      return { src: i.getAttribute('src') || '', shown: i.style.display !== 'none' && r.width > 0, loaded: i.complete && i.naturalWidth > 0,
               w: Math.round(r.width), h: Math.round(r.height), over: document.documentElement.scrollWidth - innerWidth }; })()'''
    NOLLY = ['Clean', 'Crunch', 'Rhythm', 'Lead']
    nolly = [dict(name='Amp Type', kind='choice', options=NOLLY), dict(name='Cab Type (Unlinked)', kind='choice', options=NOLLY), dict(name='Amp/Cab Linked', kind='switch')]
    was = rigs()[G].get('amp'); colour = ['turquoise', 'red', 'brown', 'cream'][was if was in (0, 1, 2, 3) else 0]   # (the page's rule: AMP_COLOURS)
    for label, steps, tag, want in (
            ('Tone King Imperial: the amp page\'s picture', stand_in('Tone King Imperial MKII', [dict(name='Bypass', kind='switch')], [0]) + prelude(A) + open_amp('Amp') + wait(2.0)
             + probe('pic', PICTURE % json.dumps('.amp-head img')) + shot('26-toneking-amp') + wait(0.5) + shot('26-toneking-amp'), 'toneking', '/art/look/toneking_%s.png' % colour),
            ('Archetype Nolly, the Lead amp on the Rhythm cab (unlinked): the page\'s picture', stand_in('Archetype Nolly', nolly, [1.0, 2 / 3, 1.0]) + prelude(A) + open_amp('Amp') + wait(2.0)
             + probe('pic', PICTURE % json.dumps('.namp-stage img')) + shot('27-nolly-lead-rhythm') + wait(0.5) + shot('27-nolly-lead-rhythm'), 'nolly', '/art/look/nolly_lead_rhythm.png'),
            ('Archetype Nolly, Crunch on its own cab (linked): the page\'s picture', stand_in('Archetype Nolly', nolly, [1 / 3, 0.0, 0.0]) + prelude(A) + open_amp('Amp') + wait(2.0)
             + probe('pic', PICTURE % json.dumps('.namp-stage img')) + shot('28-nolly-crunch-linked') + wait(0.5) + shot('28-nolly-crunch-linked'), 'nolly', '/art/look/nolly_crunch_crunch.png')):
        got = page(label, steps)
        pic = got.get('pic') or {}
        check('   no picture is asked for or shown (it was %s), and nothing is wider than the screen' % want,
              pic.get('src', '') == '' and not pic.get('shown') and pic.get('over') == 0, pic)

    say('pictures: ' + pg.SHOTS)
finally:
    lr.stop()

print('\n%d checks, %d failed' % (count[0], len(failures)))
for f in failures: print('  FAIL', f)
print('ALL PASS' if not failures else 'FAILED')
sys.exit(1 if failures else 0)
