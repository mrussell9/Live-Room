# The phone's How it looks (docs/amp-looks-plan.md section 9, step 1e; Design/04-mixer-and-phone.md 2.6; docs/protocol.md):
# which amp and pedals stand in the room for an instrument, read and set from a phone. Only a picture; nothing here
# makes or records sound.
#
#  1. /state: `ampLooks` (the heads, cabs and boards, ids and words) and each `rig` row's ampCan, ampHead, ampCab,
#     ampBoard, ampItem, ampBoardItem, ampBoardKind, ampFollows, ampIfShown and ampColour, for the built-in amp, Direct
#     and keys;
#  2. `ampLook`: all three words; each refusal (a word that is not a choice, a word missing, keys, no change); `amp`
#     through the Mac's setter (hide, show, shown twice), what a hidden amp still says;
#  3. during a take (a test copy's pretendTake): both refused; after it, both work again;
#  4. two phones at once: several commands in a row, the last to arrive stands; two sent at the same moment, one of
#     them stands whole (never a mix of the two) and every read agrees; a command lost on the Wi-Fi changes nothing;
#  5. after a quit and a launch with two made-up plugins that cannot be found: a look-alike by its plugin's name (Tone
#     King: followed, its own board, the colour row; the colour kept while hidden and back when shown again) and any
#     other plugin (a picture-only board, three pedals, each size, none);
#  6. GET /art/look/: a stack's cut-out; the items the amp pages ask (Tone King, Nolly: a cut-out or the middle place's
#     layer); every other name refused; /art/ has the icon and no longer the first room's pictures;
#  7. the page, in WebKit at 390 and 320 wide: the card's row, the sheet, a tap on a head, a cab, Matches, pedals,
#     Tone King's colour, Hide amp and back (its colour kept), grey during a take with taps doing nothing, a lost
#     command, a change made elsewhere, and a phone that slept across a change. Pictures in <work>/shots/looks-*.png.
#
# Silent test copy, its own data folder with a made-up band (Tests/lr.py own_band); never the real app, never port 8750,
# nothing of the real band's read.
#   python3 Tests/phone_looks.py
import json, os, shutil, subprocess, sys, threading, time, urllib.error, urllib.request
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, page

NAME = 'Neural Amp Modeler'
TONEKING = 'Tone King Imperial (made up)'
OTHER = 'Some Other Amp'
DRIVE = lr.WORK + '/drive-phone-looks'
FIELDS = ('ampCan', 'ampHead', 'ampCab', 'ampBoard', 'ampItem', 'ampBoardItem', 'ampBoardKind', 'ampFollows', 'ampIfShown', 'ampColour')
failures = []
count = [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def owner_of(i): return next(m['id'] for m in lr.get('/state')['members'] if any(r['id'] == i for r in m['rig']))
def looks(i, r=None):
    r = (r or rigs())[i]; return {k: r.get(k) for k in FIELDS}
def chosen(i): r = rigs()[i]; return (r['ampHead'], r['ampCab'], r['ampBoard'])
def shown_as(item='', stack='', board='', kind=''): return dict(item=item, stack=stack, boardItem=board, boardKind=kind)
def look(i, head, cab, board, wait=0.4): lr.cmd(a='ampLook', id=i, head=head, cab=cab, board=board, wait=wait)
def settle(n=240):
    for _ in range(n):
        time.sleep(0.25)
        try:
            if all(not r.get('loading') for r in rigs().values()): return
        except Exception: pass
def add(kind):
    had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
    for _ in range(40):
        new = [i for i in rigs() if i not in had]
        if new: return new[0]
        time.sleep(0.25)
    raise Exception('no %s was added' % kind)
def start():
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    pid = lr.start(wait_for_kit=False); time.sleep(1.5); return pid
def art(path):
    try:
        with urllib.request.urlopen(lr.BASE + path, timeout=10) as r: return r.status, r.headers.get('Content-Type'), r.read()
    except urllib.error.HTTPError as e: return e.code, None, b''
def made_up_plugin(m, name):
    """a plugin that cannot be found: the instrument has a plugin, which fails (as Tests/amp_looks.py)"""
    p = ET.SubElement(m, 'PLUGIN')
    for k, v in dict(name=name, format='VST3', category='Fx', manufacturer='Live Room tests', version='1.0', file='/nonexistent/%s.vst3' % name, uniqueId='0',
                     isInstrument='0', fileTime='0', infoUpdateTime='0', numInputs='2', numOutputs='2', isShell='0', hasARAExtension='0', uid='0').items(): p.set(k, v)

lr.own_band()
start()
try:
    say('== 1. /state')
    G = add('Guitar'); lr.cmd(a='input', id=G, ch=-1); lr.cmd(a='plugin', id=G, name=NAME, wait=0.5)
    B = add('Bass'); K = add('Keys'); settle()
    st = lr.get('/state'); al = st.get('ampLooks') or {}
    check('ampLooks: the four heads, the four cabs, the five boards, ids with the Mac\'s words',
          al.get('heads') == [dict(id='plain', name='Plain'), dict(id='bright', name='Bright'), dict(id='dark', name='Dark'), dict(id='bass', name='Bass')]
          and al.get('cabs') == [dict(id=c, name=c.replace('x', ' x ')) for c in ('1x12', '2x12', '4x12', '4x10')]
          and al.get('boards') == [dict(id='none', name='None')] + [dict(id=n, name=n) for n in '1234'], al)
    g = looks(G)
    check('the built-in amp, nothing chosen: plain 2 x 12, its one pedal (the Boost), following the amp sound',
          g == dict(ampCan=True, ampHead='', ampCab='', ampBoard='', ampItem='nam_plain_2x12', ampBoardItem='nam_board_1', ampBoardKind='real', ampFollows='sound',
                    ampIfShown=shown_as('nam_plain_2x12', 'nam_plain_2x12', 'nam_board_1', 'real'), ampColour=g['ampColour']) and rigs()[G]['amp'] == 0, g)
    for who, i in (('a bass on Direct', B), ('keys', K)):
        x = looks(i)
        check('%s: no block (ampCan false), nothing drawn' % who, x['ampCan'] is False and x['ampItem'] == '' and x['ampBoardKind'] == '' and x['ampIfShown'] == shown_as(), x)
    check('the fields that were there stay: ampKind and amp', all(k in rigs()[G] for k in ('ampKind', 'amp')))

    say('== 2. ampLook and amp')
    look(G, 'dark', '4x12', '')
    g = looks(G); check('dark, 4 x 12: stored and drawn, the board still the real one', (g['ampHead'], g['ampCab'], g['ampBoard'], g['ampItem'], g['ampBoardItem'], g['ampBoardKind']) == ('dark', '4x12', '', 'nam_dark_4x12', 'nam_board_1', 'real'), g)
    for why, c in (('a head there is not', dict(head='purple', cab='4x12', board='')), ('a board of five', dict(head='dark', cab='4x12', board='5')),
                   ('the word as the Mac shows it, not its id', dict(head='Dark', cab='4x12', board='')),
                   ('a word missing (it would empty that part)', dict(head='bright', cab='1x12')), ('a number, not a word', dict(head='bright', cab='1x12', board=3))):
        lr.cmd(a='ampLook', id=G, wait=0.4, **c); check('refused: ' + why, chosen(G) == ('dark', '4x12', ''), chosen(G))
    look(K, 'dark', '', ''); check('refused: keys have no amp picture', looks(K)['ampHead'] == '', looks(K))
    look(G, '', '4x12', 'none')
    g = looks(G); check('a head not chosen follows again for that part; no board', (g['ampItem'], g['ampBoardItem'], g['ampBoard']) == ('nam_plain_4x12', '', 'none'), g)
    lr.cmd(a='amp', id=G, choice=-1, wait=0.4); r = rigs()[G]; g = looks(G, {G: r})
    check('amp -1: hidden; nothing drawn now, what Hide amp would bring back still said', r['amp'] == -1 and g['ampItem'] == '' and g['ampBoardKind'] == ''
          and g['ampFollows'] == 'sound' and g['ampIfShown'] == shown_as('nam_plain_4x12', 'nam_plain_4x12', '', 'real'), (r['amp'], g))
    look(G, 'bright', '', '', wait=0.4); check('a look can be set while hidden (the picker stays, grey on the page, but the Mac allows it)', chosen(G) == ('bright', '', ''), chosen(G))
    lr.cmd(a='amp', id=G, choice=0, wait=0.4); g = looks(G)
    check('amp 0: shown again, as chosen (the cab not chosen: the amp sound\'s, plain 2 x 12)', rigs()[G]['amp'] == 0 and g['ampItem'] == 'nam_bright_2x12' and g['ampBoardItem'] == 'nam_board_1', g)
    lr.cmd(a='amp', id=G, choice=0, wait=0.4); check('shown twice: still shown, nothing else changed', rigs()[G]['amp'] == 0 and looks(G)['ampItem'] == 'nam_bright_2x12')
    lr.cmd(a='amp', id=K, choice=-1, wait=0.4); check('amp on keys: nothing (they have no amp)', rigs()[K]['amp'] == 0, rigs()[K]['amp'])

    say('== 3. during a take')
    lr.cmd(a='pretendTake', on=True, wait=0.3)
    look(G, 'dark', '1x12', '2'); check('ampLook refused', chosen(G) == ('bright', '', ''), chosen(G))
    lr.cmd(a='amp', id=G, choice=-1, wait=0.4); check('amp -1 refused (a change for the band: it worked during a take before)', rigs()[G]['amp'] == 0)
    lr.cmd(a='pretendTake', on=False, wait=0.3)
    look(G, 'dark', '1x12', ''); check('after the take: ampLook works', chosen(G) == ('dark', '1x12', ''), chosen(G))

    say('== 4. several phones, lost commands')
    for h in ('plain', 'bright', 'dark', 'bass', 'bright'): lr.cmd(a='ampLook', id=G, head=h, cab='2x12', board='')
    time.sleep(0.6); check('five sent in a row from two phones, no wait: the last to arrive stands', chosen(G) == ('bright', '2x12', ''), chosen(G))
    for attempt in range(5):
        a, b = dict(head='dark', cab='4x12', board='3'), dict(head='bass', cab='4x10', board='none')
        ts = [threading.Thread(target=lr.cmd, kwargs=dict(a='ampLook', id=G, **x)) for x in (a, b)]
        for t in ts: t.start()
        for t in ts: t.join()
        time.sleep(0.5); now = chosen(G); again = chosen(G)
        if not (now in ((a['head'], a['cab'], a['board']), (b['head'], b['cab'], b['board'])) and now == again): break
    check('two at the same moment, five times: one stands whole, never a mix, every read agrees', now in (('dark', '4x12', '3'), ('bass', '4x10', 'none')) and now == again, (now, again))
    before = chosen(G)
    # a command lost on the Wi-Fi is one never received: a request cut off before its body, and nothing sent at all
    import socket
    s = socket.create_connection(('127.0.0.1', int(lr.BASE.rsplit(':', 1)[1])), timeout=5)
    s.sendall(b'POST /cmd HTTP/1.1\r\nHost: x\r\nContent-Length: 90\r\n\r\n{"a":"ampLook","id":%d,"head":"pl' % G); s.close(); time.sleep(3.2)
    check('a command cut off on the way: nothing changed', chosen(G) == before, (before, chosen(G)))
    look(G, 'plain', '1x12', '1'); check('the next one is done as usual', chosen(G) == ('plain', '1x12', '1'), chosen(G))

    say('== 6. /art/look/')
    code, kind, data = art('/art/look/nam_dark_4x12.png')
    check('a stack\'s cut-out: a PNG', code == 200 and kind == 'image/png' and data[:8] == b'\x89PNG\r\n\x1a\n', (code, kind, len(data)))
    # the phone's amp pages ask for the rooms' own pictures (docs/cleanup-old-stage.md 5.1 A): a cut-out, else the middle place's layer
    for item in ('toneking_cream', 'nolly_crunch_crunch', 'nolly_lead_rhythm', 'darkglass_8x10'):
        code, kind, data = art('/art/look/%s.png' % item)
        check('an item the rooms ask for: %s, a PNG' % item, code == 200 and kind == 'image/png' and data[:8] == b'\x89PNG\r\n\x1a\n', (code, kind, len(data)))
    for bad in ('/art/look/toneking_mauve.png', '/art/look/nolly_lead_lead.hit.png', '/art/look/nam_../../stage.json.png', '/art/look/nam_dark_4x12x.png',
                '/art/look/..%2Fstage.png', '/art/look/nam_DARK_4x12.png', '/art/look/.png', '/art/look/nam_dark_4x12.json', '/art/look/board_nolly.png'):
        code, _, _ = art(bad); check('refused: %s (%s)' % (bad, code), code == 404, code)
    code, kind, data = art('/art/appicon.png'); check('/art/: the icon built into the app', code == 200 and data[:4] == b'\x89PNG', code)
    for gone in ('/art/toneking_cream.png', '/art/nolly_head_lead.png', '/art/room.jpg'):
        code, _, _ = art(gone); check('/art/: the first room\'s picture is gone: %s (%s)' % (gone, code), code == 404, code)

    say('== 5. after a quit and a launch: a look-alike and any other plugin')
    T = add('Guitar'); O = add('Guitar'); settle()
    t0 = time.time(); lr.cmd(a='volume', id=T, db=-3.0); lr.cmd(a='volume', id=T, db=0.0)   # (saved, as the band is after a change)
    for _ in range(80):
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > t0: break
    time.sleep(0.3); lr.stop(); time.sleep(1.0)
    tree = ET.parse(lr.DATA + '/session.xml'); root = tree.getroot()
    members = {int(m.get('id')): m for m in root.findall('Member')}
    made_up_plugin(members[T], TONEKING); made_up_plugin(members[O], OTHER)
    members[T].set('toneKingColour', '3')
    tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
    start(); settle()
    r = rigs(); t = looks(T, r)
    check('back: Tone King (made up) named and failed', r[T].get('plugin') == TONEKING and bool(r[T].get('error')), (r[T].get('plugin'), r[T].get('error')))
    check('Tone King, nothing chosen: its look-alike (no generic item drawn), its own board, the generic stack behind it, following the plugin',
          r[T]['ampKind'] == 'toneking' and (t['ampItem'], t['ampBoardItem'], t['ampBoardKind'], t['ampFollows']) == ('', '', 'own', 'plugin')
          and t['ampIfShown'] == shown_as('', 'nam_plain_2x12', '', 'own') and t['ampColour'] == 3 and r[T]['amp'] == 3, (r[T]['amp'], t))
    lr.cmd(a='amp', id=T, choice=1, wait=0.4); check('amp 1: the colour red (as today)', rigs()[T]['amp'] == 1 and looks(T)['ampColour'] == 1)
    lr.cmd(a='amp', id=T, choice=-1, wait=0.4); r = rigs()[T]
    check('hidden: amp -1, the colour kept in ampColour', r['amp'] == -1 and r['ampColour'] == 1 and r['ampFollows'] == 'plugin', (r['amp'], r['ampColour']))
    lr.cmd(a='amp', id=T, choice=rigs()[T]['ampColour'], wait=0.4); check('shown again with ampColour: red, not turquoise', rigs()[T]['amp'] == 1)
    look(T, 'dark', '', ''); t = looks(T)
    check('a head chosen over the look-alike: a generic stack and the picture-only board', (t['ampItem'], t['ampBoardItem'], t['ampBoardKind']) == ('nam_dark_2x12', 'nam_board_3', 'picture'), t)
    look(T, '', '', ''); check('following again: the look-alike', looks(T)['ampBoardKind'] == 'own' and looks(T)['ampItem'] == '')
    o = looks(O)
    check('any other plugin: plain 2 x 12, three pedals as a picture only, nothing to follow',
          (o['ampCan'], o['ampItem'], o['ampBoardItem'], o['ampBoardKind'], o['ampFollows']) == (True, 'nam_plain_2x12', 'nam_board_3', 'picture', ''), o)
    for n in ('1', '2', '4'):
        look(O, '', '', n); check('%s pedal%s' % (n, '' if n == '1' else 's'), looks(O)['ampBoardItem'] == 'nam_board_' + n, looks(O))
    look(O, '', '', 'none'); check('no pedals', looks(O)['ampBoardItem'] == '' and looks(O)['ampBoardKind'] == 'picture', looks(O))
    look(O, '', '', '')

    say('== 7. the page')
    if not os.path.exists(page.WK):
        subprocess.run(['swiftc', '-O', lr.REPO + '/Tests/wk.swift', '-o', page.WK], check=True)
    for f in os.listdir(page.SHOTS) if os.path.exists(page.SHOTS) else []:
        if f.startswith('looks-'): os.remove(os.path.join(page.SHOTS, f))
    js, wait, shot = page.js, page.wait, page.shot
    def as_player(i): return js("const q = document.createElement('style'); q.textContent = '*, *::before, *::after { transition:none !important; }'; document.head.append(q); me = %d; shape = ''; render(); window.scrollTo(0, 0);" % owner_of(i)) + wait(1.2)
    def row_words(i): return js("const t = [...document.querySelectorAll('.field.looks')].filter(r => r.offsetParent).map(r => r.querySelector('.lookwell span').textContent); return 'rows %d: ' + JSON.stringify(t);" % i)
    lit = "return 'lit: ' + JSON.stringify([...document.querySelectorAll('.looksheet .sheetlist button.on')].filter(b => b.offsetParent).map(b => b.textContent)) + ' | ' + JSON.stringify([...document.querySelectorAll('.looksheet .lookpic span, .looksheet .looksub, .looksheet p.hint')].filter(e => e.offsetParent).map(e => e.textContent)) + ' | grey ' + !!document.querySelector('.looksheet > .sheetlist > div.dis') + ' | picture ' + (i => i && i.style.display !== 'none' && i.getAttribute('src') ? i.getAttribute('src') + (i.complete && i.naturalWidth ? ' drawn' : ' not loaded') : 'none')(document.querySelector('.looksheet .lookpic img'))"
    def tap_in_sheet(text, w=1.6): return js("const e = [...document.querySelectorAll('.looksheet button')].filter(b => b.offsetParent && b.textContent.trim() === %s).pop(); if (!e) return 'NO BUTTON ' + %s; e.click();" % (json.dumps(text), json.dumps(text))) + wait(w)
    # (an off-screen WebKit window paints a picture only once it is decoded: asked for before a shot, or the shot shows an empty well)
    decoded = js("for (const i of document.querySelectorAll('img')) if (i.offsetParent && i.getAttribute('src')) await i.decode().catch(() => {}); return null") + wait(0.3)
    def open_sheet(i): return js("openLook(%d);" % i) + wait(1.5) + decoded

    look(G, '', '', '')   # the guitar on the built-in amp, nothing chosen
    out = page.run(as_player(G) + row_words(G) + decoded + shot('looks-card-builtin') + open_sheet(G) + js(lit) + shot('looks-sheet-builtin')
                   + tap_in_sheet('Dark') + js(lit) + js("return 'after Dark: ' + JSON.stringify((thing(%d)||{}).ampHead) + ' ' + JSON.stringify((thing(%d)||{}).ampCab)" % (G, G))
                   + tap_in_sheet('4 x 10') + decoded + shot('looks-sheet-builtin-dark') + tap_in_sheet('None') + tap_in_sheet('Matches the amp sound') + js(lit))
    text = '\n'.join(out)
    check('the card\'s row, as the Mac\'s: "Plain · 2 x 12 · 1 pedal"', 'rows %d: ["Plain · 2 x 12 · 1 pedal"]' % G in text, text)
    check('the sheet, built-in amp: Matches the amp sound, Plain and 2 x 12 lit, Shown, the real board\'s line',
          'lit: ["Matches the amp sound","Plain","2 x 12","Shown"] | ["Picture only: the sound is the same.","The pedals on your board, as on the amp’s Pedals page."] | grey false' in text, text)
    check('a tap on Dark while following: Dark and the cab drawn then (2 x 12) stored, Matches off',
          'lit: ["Dark","2 x 12","Shown"]' in text and 'after Dark: "dark" "2x12"' in text, text)
    check('then 4 x 10, None, Matches: following again, the board turned off kept', chosen(G) == ('', '', 'none'), chosen(G))
    check('no page errors', 'page errors: []' in text, text)

    look(O, 'bright', '4x12', '')
    out = page.run(as_player(O) + row_words(O) + open_sheet(O) + js(lit) + shot('looks-sheet-other') + tap_in_sheet('2') + js(lit)
                   + js("kitLocked = () => true; render(); return 'locked'") + wait(0.3) + js(lit) + decoded + shot('looks-sheet-take')
                   + tap_in_sheet('Plain') + tap_in_sheet('Hide amp') + js("return 'during: ' + JSON.stringify([(thing(%d)||{}).ampHead, (thing(%d)||{}).amp])" % (O, O)), width=320, height=640)
    text = '\n'.join(out)
    check('any other plugin at 320 wide: "Bright · 4 x 12 · 3 pedals"; no Matches; 3 lit; the picture-only line',
          'rows %d: ["Bright · 4 x 12 · 3 pedals"]' % O in text and 'lit: ["Bright","4 x 12","3"] | ["Picture only: the sound is the same.","Just a picture. Your pedals are inside Some Other Amp."]' in text, text)
    check('a tap on 2: two pedals', chosen(O) == ('bright', '4x12', '2') and 'lit: ["Bright","4 x 12","2"]' in text, (chosen(O), text))
    check('during a take: grey, "Not while recording: press Stop first.", and a tap on Plain or Hide amp does nothing',
          '"Not while recording: press Stop first."' in text and 'grey true' in text and 'during: ["bright",0]' in text and chosen(O)[0] == 'bright' and rigs()[O]['amp'] == 0, text)
    check('no page errors (320 wide)', 'page errors: []' in text, text)
    out = page.run(as_player(O) + js("return 'overflow ' + (document.documentElement.scrollWidth - innerWidth)") + open_sheet(O)
                   + js("const s = document.querySelector('.looksheet .sheetlist'); return 'sheet overflow ' + (s.scrollWidth - s.clientWidth) + ' buttons cut ' + [...document.querySelectorAll('.looksheet .seg button')].filter(b => b.offsetParent && b.scrollWidth > b.clientWidth).length"),
                   width=320, height=640)
    text = '\n'.join(out)
    check('320 wide: nothing runs off the page or the sheet, no button\'s words cut', 'overflow 0' in text and 'sheet overflow 0 buttons cut 0' in text, text)

    lr.cmd(a='amp', id=T, choice=3, wait=0.3)
    out = page.run(as_player(T) + row_words(T) + open_sheet(T) + js(lit) + shot('looks-sheet-toneking') + tap_in_sheet('Red') + tap_in_sheet('Hide amp') + js(lit) + shot('looks-sheet-hidden')
                   + js("return 'hidden: ' + JSON.stringify([(thing(%d)||{}).amp, (thing(%d)||{}).ampColour])" % (T, T)) + tap_in_sheet('Hide amp') + js(lit)
                   + js("return 'shown: ' + (thing(%d)||{}).amp" % T))
    text = '\n'.join(out)
    check('Tone King: the card says "Matches the plugin (Tone King)"', 'rows %d: ["Matches the plugin (Tone King)"]' % T in text, text)
    check('its sheet: Matches the plugin and Cream lit, no head or cab lit, Shown, and the "Now:" line',
          'lit: ["Matches the plugin","Cream","Shown"] | ["Picture only: the sound is the same.","Now: %s’s own amp, Cream combo. Choose a head or cab to use one of ours."]' % TONEKING in text, text)
    check('Red, then Hide amp: "No amp in the room", Hide amp lit, the parts grey; the colour kept', 'hidden: [-1,1]' in text and '"No amp in the room"' in text, text)
    check('Hide amp again: shown, red (not turquoise)', 'shown: 1' in text and rigs()[T]['amp'] == 1, text)

    # a lost command, a change made elsewhere, a phone that slept
    look(O, 'bright', '4x12', '3')
    out = page.run(as_player(O) + open_sheet(O)
                   + js("window.__api = api; api = (u, o) => u === '/cmd' ? Promise.reject(new Error('lost')) : window.__api(u, o); return 'cut'") + tap_in_sheet('Bass', 0.4)
                   + js("return 'toast: ' + document.getElementById('toast').textContent") + wait(1.2) + js(lit)
                   + js("api = window.__api; return 'mended'"), )
    text = '\n'.join(out)
    check('a command lost: "Live Room did not answer, so nothing was changed.", and the sheet shows the Mac\'s value again',
          'toast: Live Room did not answer, so nothing was changed.' in text and 'lit: ["Bright","4 x 12","3"]' in text and chosen(O) == ('bright', '4x12', '3'), text)
    # another phone is another HTTP client: the page itself sends its commands, so the steps keep their order
    def other_phone(head, cab, board): return js("fetch('/cmd', { method: 'POST', body: JSON.stringify({ a: 'ampLook', id: %d, head: %s, cab: %s, board: %s }) }); return 'sent'" % (O, json.dumps(head), json.dumps(cab), json.dumps(board)))
    out = page.run(as_player(O) + open_sheet(O) + other_phone('dark', '1x12', '4') + wait(2.0) + js(lit)
                   + js("window.__poll = poll; poll = () => {}; return 'asleep'") + wait(1.5) + other_phone('bass', '4x10', '1') + wait(3.0) + js(lit)
                   + js("poll = window.__poll; poll(); return 'awake'") + wait(1.5) + js(lit))
    text = '\n'.join(out); lits = [l for l in out if 'lit:' in l]
    check('a change from another phone shows on the open sheet', len(lits) == 3 and '["Dark","1 x 12","4"]' in lits[0], lits)
    check('a phone asleep across a change still shows the old value, and once awake the new one',
          len(lits) == 3 and '["Dark","1 x 12","4"]' in lits[1] and '["Bass","4 x 10","1"]' in lits[2], lits)
    check('no page errors (the last runs)', 'page errors: []' in text, text)
    say('   pictures: ' + page.SHOTS + '/looks-*.png')
finally:
    lr.stop()

say('\n%d checks, %d failed' % (count[0], len(failures)))
for f in failures: say('  FAIL ' + f)
sys.exit(1 if failures else 0)
