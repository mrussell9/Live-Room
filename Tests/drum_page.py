# The phone's Superior Drummer screen is one view around the piece chosen on the picture of the kit.
# Driven in WebKit with injected taps; what it changes is read back from Live Room. Run (after building wk, see README):
#   python3 Tests/drum_page.py
import lr, sys, time, json
from lr import *
from page import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else ''))
    if not ok: fails.append(what)
def has(lines, what, wanted): check(what, any(wanted in l for l in lines), '' if any(wanted in l for l in lines) else 'wanted "%s"' % wanted)
W = 1.8
tile = lambda t: js("[...document.querySelectorAll('.tile')].find(b => b.textContent === %r).click();" % t) + wait(W)
hit = lambda n, v: js("post({a: 'drumHit', note: %d, vel: %d});" % (n, v))
# what the page shows under the picture, as one line of facts
FACTS = """JSON.stringify({ sel: view.sd.sel, title: (document.querySelector('.sd-pch h3') || {}).textContent || '', tabs: document.querySelectorAll('.chips button').length,
  parts: [...document.querySelectorAll('.sd3 .panel > .sec.fold h3')].map(h => h.textContent), change: (document.querySelector('.sd-act span') || {}).textContent || '',
  fader: document.querySelectorAll('.sd-lvr .sd-f').length, handles: document.querySelectorAll('.sd-h').length, tiles: document.querySelectorAll('.tile').length,
  arts: document.querySelectorAll('.sd-art:not(.ctl)').length, controls: [...document.querySelectorAll('.sd-art.ctl')].map(b => b.innerText.replace(/\\n+/g, ' ')),
  reset: [...document.querySelectorAll('.sd-reset')].filter(b => b.style.display !== 'none').map(b => b.textContent), ring: [...document.querySelectorAll('.sd-stage')][0].querySelectorAll('.rg.sel').length,
  pickers: document.querySelectorAll('.sd-pick, .two').length, over: document.documentElement.scrollWidth - innerWidth })"""
def facts(lines, label): return json.loads(next(l for l in lines if l.strip().startswith(label + ': ')).split(': ', 1)[1])
def curves(): return {p['label']: p['curve'] for p in drummap()['pieces'] if not p['empty'] and p['curve']}
def levels(): return {k['label']: k['db'] for k in get('/values?id=%d' % lr.DRUMS)['kit']}
def padnotes(): return {p['label'] + '/' + a['pad']: a['notes'] for p in drummap()['pieces'] if not p['empty'] for a in p['pads']}
STRAIGHT = [[0.0, 0.0], [1.0, 1.0]]; HARDER = [[0.0, 0.0], [0.3, 0.5], [0.65, 0.84], [1.0, 1.0]]

fresh_band(); start(); quiet_band(); load_kit(next(x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets'] if 'Dry Yamaha Rock' in x['name']))
change(a='padDefaults', what='curve', box=-1)
labels = [p['label'] for p in drummap()['pieces'] if not p['empty']]
kinds = ['Kick', 'Snare', 'Hi-hat', next(l for l in labels if 'tom' in l), next(l for l in labels if l.startswith('Cymbal')), 'Ride']
empty = next((p['label'] for p in drummap()['pieces'] if p['empty']), None)
free = [n for n in range(1, 127) if not any(n in v for v in padnotes().values())][:3]

print('--- each kind of piece: everything about it is under the picture, and acts on it alone')
for label in kinds:
    c0, l0, n0 = curves(), levels(), padnotes()
    first = "document.querySelector('.sd-art:not(.ctl)')"
    lines = run(open_drums() + wait(1.5) + pick(label) + say('facts', FACTS) + tile('Harder')
        + js("[...document.querySelectorAll('.sd-lvr button')][1].click(); [...document.querySelectorAll('.sd-lvr button')][1].click();") + wait(5.0)
        + js(first + ".click();") + wait(0.8) + say('sheet', "document.querySelector('.sheettitle').innerText.replace(/\\n+/g, ' ') + ' | ' + [...document.querySelectorAll('.sheet button')].map(b => b.textContent).join(',')")
        + js("const row = [...document.querySelectorAll('.sdn-row')].pop(); window.__added = parseInt(row.querySelector('b').textContent); row.querySelector('.add').click();") + wait(0.3)
        + tap('Save', 0.3) + wait(0.6) + js("const m = [...document.querySelectorAll('.sd-msg button')].find(b => b.textContent === 'Move it here'); if (m) m.click();") + wait(2.2)
        + say('added', "window.__added + ' | sheet open ' + !!sheet"))
    f = facts(lines, 'facts'); c1, l1, n1 = curves(), levels(), padnotes(); added = int(next(l for l in lines if l.strip().startswith('added: ')).split(': ')[1].split(' ')[0])
    check('%s: chosen on the picture, named, with its drum choice, level, curve, notes and reset; no tabs, no second chooser' % label,
          f['title'] == label and f['ring'] == 1 and f['change'].startswith('Change') and f['parts'][:1] == ['Level'] and f['parts'][-2:] == ['Velocity curve', 'Notes'] and set(f['parts'][1:-2]) <= {'Level of each hit', 'Hi-hat levels', 'Pedal'} and f['fader'] >= 1 and f['handles'] >= 2 and f['tiles'] == 4
          and f['arts'] > 0 and 'Reset this drum to a straight line' in f['reset'] and f['tabs'] == 0 and f['pickers'] == 0 and f['over'] == 0, f)
    mine = set(notes_of(label))
    changed = [k for k in c1 if c1[k] != c0.get(k)]; shared = [k for k in changed if k != label and mine & set(notes_of(k))]
    check('%s: its curve changed, no other piece\'s' % label, c1.get(label) == HARDER and all(k == label or k in shared for k in changed), changed)
    check('%s: its level went up 1 dB, no other piece\'s' % label, abs(l1[label] - l0[label] - 1.0) < 0.06 and all(abs(l1[k] - l0[k]) < 0.06 for k in l1 if k != label), '%.1f -> %.1f' % (l0[label], l1[label]))
    grew = [k for k in n1 if set(n1[k]) - set(n0.get(k, []))]
    has(lines, '%s: the note sheet is that piece\'s, with Learn and add by number' % label, 'sheet: ' + label.upper())
    check('%s: a note added there landed on that piece only' % label, len(grew) == 1 and grew[0].startswith(label + '/') and added in n1[grew[0]], '%s got %d' % (grew, added))
    if label == 'Hi-hat': check('Hi-hat: its pedal is shown, and why nothing is set on it', any('Follows a pedal or sensor' in c for c in f['controls']), f['controls'])
    if 'Cymbal' in label or label == 'Ride': has(lines, '%s: Learn choke is offered' % label, 'Learn choke')
    change(a='padDefaults', what='notes')   # (so the next piece has a spare note to be given)
change(a='padDefaults', what='curve', box=-1); change(a='padDefaults', what='notes')

if empty:
    lines = run(open_drums() + wait(1.5) + pick(empty) + say('facts', FACTS) + say('says', "[...document.querySelectorAll('.sd3 > p.hint')].map(p => p.textContent).join(' ')"))
    f = facts(lines, 'facts'); check('an empty place (%s) offers to add something and says why the rest is not there' % empty, f['change'].startswith('Add') and f['parts'] == [] and any('no level, curve or notes yet' in l for l in lines), f['change'])

print('--- the whole kit')
lines = run(open_drums() + wait(1.5) + pick('Snare') + whole_kit() + say('facts', FACTS)
    + say('levels', "document.querySelectorAll('.sd-row').length + ' rows, ' + document.querySelectorAll('.sd-macros > *').length + ' macros'") + shot('drum_whole_kit_390')
    + tile('Softer') + say('asks', "document.querySelector('.sd-ask').style.display !== 'none'") + tap('Discard')
    + js("[...document.querySelectorAll('.sd-rl.go')].find(b => b.textContent === 'Ride').click();") + wait(1.5) + say('after tapping a name', "view.sd.sel + ' ' + document.querySelector('.sd-pch h3').textContent + ' scroll ' + scrollY")
    + js("document.querySelector('.sd-stage svg .rug').dispatchEvent(new MouseEvent('click', { bubbles: true }));") + wait(1.2) + say('after tapping the floor of the picture', "String(view.sd.sel)"))
f = facts(lines, 'facts')
check('whole kit: all levels, the kit\'s curve, the note reset and the macros, with nothing chosen on the picture', f['sel'] is None and f['parts'] == ['All levels', 'Velocity curve', 'Notes', 'Macros'] and f['ring'] == 0
      and 'Reset every drum to a straight line' in f['reset'] and 'Reset every note to this kit’s own' in f['reset'] and f['tabs'] == 0 and f['over'] == 0, f)
has(lines, 'a row for every piece, and a page of macros', 'levels: %d rows, 20 macros' % len(get('/values?id=%d' % lr.DRUMS)['kit']))
has(lines, 'a whole-kit curve asks before it is applied', 'asks: true'); check('and nothing was changed by it', all(c == STRAIGHT for c in curves().values()))
has(lines, 'a name in the levels goes to that piece', 'Ride scroll 0'); has(lines, 'the floor of the picture goes to the whole kit', 'after tapping the floor of the picture: null')

print('--- hits from the kit: the piece flashes, the curve is marked, and the kit can be followed')
kick, snare = notes_of('Kick')[0], 38
# (the off-screen page's timers run about once a second, so a flash of half a second is caught as it is put on, not only by looking now and then)
WATCH = "const seen = new Set(); let said = ''; const ob = new MutationObserver(ms => { for (const m of ms) if (m.target.matches && m.target.matches('.sd-stage .rg.hit')) seen.add(m.target.getAttribute('data-ring')); }); document.querySelectorAll('.sd-stage').forEach(s => ob.observe(s, { attributes: true, attributeFilter: ['class'], subtree: true })); for (let i = 0; i < 60; i++) { document.querySelectorAll('.sd-stage .rg.hit').forEach(g => seen.add(g.getAttribute('data-ring'))); const t = document.querySelector('.sd-read').innerText; if (/another drum/.test(t)) said = ' said: ' + t.replace(/\\n+/g, ' '); await new Promise(r => setTimeout(r, 50)); } ob.disconnect(); return %s + ': ' + [...seen].sort().join(',') + ' sel ' + view.sd.sel + said;"
kb, sb = piece('Kick')['box'], piece('Snare')['box']
lines = run(open_drums() + wait(1.5) + pick('Snare') + wait(1.2) + hit(kick, 90) + js(WATCH % "'kick hit'") + say('snare still shown', "document.querySelector('.sd-pch h3').textContent + ' | ' + document.querySelector('.sd-read').innerText.replace(/\\n+/g, ' ')")
    + hit(snare, 96) + js(WATCH % "'snare hit'") + say('marked', "document.querySelector('.hitmark').getAttribute('visibility') + ' ' + document.querySelector('.hx').textContent + ' | ' + document.querySelector('.sd-read').innerText.replace(/\\n+/g, ' ')")
    + tap('Follow the kit', 0.3) + hit(kick, 80) + wait(2.6) + say('following', "document.querySelector('.sd-pch h3').textContent")
    + tap('Follow the kit', 0.3) + hit(snare, 80) + wait(2.6) + say('not following', "document.querySelector('.sd-pch h3').textContent"))
has(lines, 'a hit on the kick flashes the kick on both pictures and nothing else', 'kick hit: %d sel %d' % (kb, sb)); has(lines, 'and the snare\'s page says another drum was hit', '90 on another drum')
has(lines, 'a hit on the snare flashes the snare', 'snare hit: %d sel' % sb); has(lines, 'and marks its curve with what it plays as', 'marked: visible 96 | LAST HIT 38 · D196 plays as 96')
has(lines, 'follow the kit: the piece hit is shown', 'following: Kick'); has(lines, 'off again: a hit leaves the page where it is', 'not following: Kick')

print('--- another piece tapped while a handle is held, and while a note is being learned')
c0 = curves()
lines = run(open_drums() + wait(1.5) + pick('Snare') + tile('Harder') + js('''
  const fire = (node, type, id, x, y) => node.dispatchEvent(new PointerEvent(type, { bubbles: true, cancelable: true, pointerId: id, pointerType: 'touch', clientX: x, clientY: y, button: 0, buttons: 1 }));
  const h = document.querySelectorAll('.sd-h')[1], r = h.getBoundingClientRect(), x = r.left + 22, y = r.top + 22, was = view.sd.sel;
  fire(h, 'pointerdown', 1, x, y); fire(h, 'pointermove', 1, x + 10, y + 30);
  document.querySelector('.sd-stage .pc[data-box="%d"]').dispatchEvent(new MouseEvent('click', { bubbles: true }));     // a second finger on the kick
  document.querySelector('.sd-stage svg .rug').dispatchEvent(new MouseEvent('click', { bubbles: true }));               // and on the floor
  const during = view.sd.sel === was && document.body.contains(h);
  fire(h, 'pointermove', 1, x + 20, y + 40); fire(h, 'pointerup', 1, x + 20, y + 40);
  return 'held: piece unchanged ' + during + ', after lifting dragging=' + dragging + ' piece ' + view.sd.sel;''' % kb) + wait(W)
    + tap('Follow the kit', 0.3) + js("document.querySelector('.sd-art:not(.ctl)').click();") + wait(0.8) + tap('Learn', 1.5) + hit(free[0], 70) + wait(3.5)
    + say('learned', "document.querySelector('.sdn-heard').textContent + ' | piece ' + view.sd.sel + ' | sheet ' + document.querySelector('.sheettitle').innerText.replace(/\\n+/g, ' ')") + tap('Cancel') + tap('Follow the kit', 0.3))
has(lines, 'a tap on another piece while a handle is held changes nothing, and the drag ends cleanly', 'held: piece unchanged true, after lifting dragging=0 piece %d' % sb)
c1 = curves(); check('the drag went to the snare only', c1['Snare'] != HARDER and c1['Snare'] != STRAIGHT and all(c1[k] == c0[k] for k in c1 if k != 'Snare' and not set(notes_of(k)) & set(notes_of('Snare'))), c1['Snare'])
n1 = padnotes(); got = [k for k in n1 if free[0] in n1[k]]
has(lines, 'a hit while learning is learned, and does not move the page even with follow on', '| piece %d | sheet SNARE' % sb); check('and went to the snare pad that was open', len(got) == 1 and got[0].startswith('Snare/'), got)
change(a='padDefaults', what='curve', box=-1); change(a='padDefaults', what='notes')

print('--- the small picture pinned once the big one has scrolled away; sections fold; all of it is remembered')
lines = run(open_drums() + wait(1.5) + pick('Snare') + shot('drum_selected_top_390') + say('pinned at the top', "document.querySelector('.sd-pin').classList.contains('show')")
    + js("scrollTo(0, 900)") + wait(0.5) + shot('drum_selected_scrolled_390') + say('pinned when scrolled', "document.querySelector('.sd-pin').classList.contains('show') + ' ' + document.querySelector('.sd-pin .who').textContent + ' ring ' + document.querySelector('.sd-pin .rg.sel').getAttribute('data-ring')")
    + js("document.querySelector('.sd-pin .pc[data-box=\"%d\"]').dispatchEvent(new MouseEvent('click', { bubbles: true }));" % kb) + wait(1.5)
    + say('chosen from the pinned picture', "document.querySelector('.sd-pch h3').textContent + ' | ' + document.querySelector('.sd-pin .who').textContent + ' | still scrolled ' + (scrollY > 300)")
    + js("scrollTo(0, 0); [...document.querySelectorAll('.sec.fold')].find(h => h.textContent.startsWith('Level')).click();") + wait(1.0) + pick('Ride')
    + say('folded', "[...document.querySelectorAll('.sd3 .panel.shut .sec h3')].map(h => h.textContent).join() + ' | level control showing ' + (document.querySelector('.sd-lvr').offsetParent !== null)")
    + js("closePlugin();") + wait(1.0) + js("openPlugin(%d);" % lr.DRUMS) + wait(2.5)
    + say('after leaving and coming back', "document.querySelector('.sd-pch h3').textContent + ' | folded ' + [...document.querySelectorAll('.sd3 .panel.shut .sec h3')].map(h => h.textContent).join()")
    + js("[...document.querySelectorAll('.sec.fold')].find(h => h.textContent.startsWith('Level')).click();") + wait(0.8))
has(lines, 'not pinned while the picture is in view', 'pinned at the top: false'); has(lines, 'pinned once it has scrolled away, showing the piece chosen', 'pinned when scrolled: true Snare ring %d' % sb)
has(lines, 'another piece can be chosen from it without scrolling back', 'chosen from the pinned picture: Kick | Kick | still scrolled true')
check('a folded section stays folded on the next piece', any(l.strip().startswith('folded: Level') and l.strip().endswith('| level control showing false') for l in lines)); has(lines, 'the piece and what is folded are remembered for the member', 'after leaving and coming back: Ride | folded Level')
has(lines, 'no page errors', 'page errors: []')

print('--- 320 wide')
lines = run(open_drums() + wait(1.5) + OVER + shot('drum_whole_kit_320') + pick('Snare') + OVER + shot('drum_selected_320') + js('scrollTo(0, 700)') + wait(0.5) + OVER + shot('drum_selected_scrolled_320')
    + js("scrollTo(0, 5000)") + wait(0.4) + OVER + pick('Hi-hat') + OVER
    + say('targets', "Math.min(...[...document.querySelectorAll('.sd3 button, .sd-h, .sd-f')].filter(e => e.offsetParent && !e.closest('.sd-pin')).map(e => Math.round(e.getBoundingClientRect().height)))"), 320, 693)
check('no sideways scroll at 320 anywhere', sum(1 for l in lines if 'overflow px: 0' in l) == 5); has(lines, 'no page errors', 'page errors: []')
print('  smallest control height at 320:', [l for l in lines if 'targets' in l])
stop()
print('pictures in', SHOTS)
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
