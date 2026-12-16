# Amp picture on the Mac, and the rooms asking the rig (docs/amp-looks-plan.md Phase 1, step 1c; Design/03-stage.md
# revision V, V2 to V11; mockup Design/mockups/amp-looks.html). Only a picture; nothing here makes or records sound.
#
#  1. The rooms ask looks::rigOf (`do engine pieces`, on two small catalogues this test writes, stage.json only): any other
#     plugin stands with a generic stack and a picture-only board of three; the built-in amp with its stack and its real
#     board; a look-alike with its own board; a head chosen over a look-alike gives a generic stack and the picture-only
#     board; a room without the generic stacks (the live room today) falls back to the plain amp and draws no board.
#  2. Gear's Amp picture (the sidebar, `do stagetab screen gear ...`): the folded row's words for each kind of instrument
#     (V3's table), Change and Done, the picker's lit parts equal to what the room draws (V5), a head chosen while
#     following turns Matches off and stores head and cab, Matches empties both, the pedals' row by kind of board (V7)
#     and its line, Hide amp and the grey parts (V8), Tone King's Amp colour row while it follows, grey during a take
#     (V10), the Sound card's picture from the rig, the row folded again for another instrument.
#  3. The equipment room's picture-only board (V11), on a copy of the equipment room's pictures with the four boards
#     borrowed from the Nolly board (the generic boards are step 1d's, not rendered yet; nothing of this copy is kept):
#     pointing at it outlines the amp and says it is a picture; a click opens the plugin, never a pedals page.
#
# Screenshots of the sidebar are written to build-art/handoff/amp-picker (out of git) for a person to look at.
#
# A silent test copy with a made-up band in its own data folder (Tests/lr.py own_band); two made-up plugins that cannot be
# found ("Some Other Amp", "Tone King Imperial (made up)"), so no maker's plugin is needed. Never the real app, never port
# 8750, nothing of the real band's read.
#   python3 Tests/amp_picker.py
import json, os, shutil, sys, time
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import stage_leads as L

DRIVE = lr.WORK + '/drive-amppicker'
LIVE = lr.WORK + '/amppicker-live-art'
EQ = lr.WORK + '/amppicker-eq-art'
EQ_PICTURES = lr.WORK + '/amppicker-eq-pictures'
SHOTS = lr.REPO + '/build-art/handoff/amp-picker'
NAME = 'Neural Amp Modeler'
HEADS = ['plain', 'bright', 'dark', 'bass']
CABS = ['1x12', '2x12', '4x12', '4x10']
STACKS = ['nam_%s_%s' % (h, c) for h in HEADS for c in CABS]
BOARDS = ['nam_board_%d' % n for n in range(1, 5)]
DOT = ' · '
failures, count = [], [0]

def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
def say(text=''): print(text); sys.stdout.flush()

def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': say('   driver: ' + text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))
def places(*before):
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run(*['do engine ' + l for l in list(before) + ['places ' + f]]); return json.load(open(f))
def amp_of(i): return places()['amps'][str(i)]
def chosen(a): return (a['head'], a['cab'], a['board'])
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def settle(n=240):
    for _ in range(n):
        time.sleep(0.25)
        try:
            if all(not r.get('loading') for r in rigs().values()): return
        except Exception: pass
def add(kind, acoustic=False):
    had = set(rigs()); lr.cmd(a='addMember', type=kind, acoustic=acoustic, wait=0.3)
    for _ in range(40):
        new = [i for i in rigs() if i not in had]
        if new: return new[0]
        time.sleep(0.25)
    raise Exception('no %s was added' % kind)
def made_up_plugin(m, name):
    p = ET.SubElement(m, 'PLUGIN')
    for k, v in dict(name=name, format='VST3', category='Fx', manufacturer='Live Room tests', version='1.0', file='/nonexistent/%s.vst3' % name, uniqueId='0',
                     isInstrument='0', fileTime='0', infoUpdateTime='0', numInputs='2', numOutputs='2', isShell='0', hasARAExtension='0', uid='0').items(): p.set(k, v)
def start():
    for _ in range(900):
        if not lr.running_test_copies(): break
        time.sleep(1)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    os.environ['LIVEROOM_PLUGIN_PLACEHOLDER'] = '1'
    pid = lr.start(wait_for_kit=False); time.sleep(2); return pid

# --- the sidebar
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))
def screen(): return dump()['screen']
def gear(): return screen()['gear']
def items(g=None): return {i['key']: i for i in (g or gear())['items']}
def do(line, wait=400): return run('do stagetab ' + line, 'wait %d' % wait)
def press(key, wait=400): return do('screen gear press ' + key, wait)
def select(i): do('select none', 300); do('select %d' % i, 900)
def lit(k, prefix): return [key[len(prefix) + 1:] for key, v in k.items() if key.startswith(prefix + ' ') and v['on']]
def pointed(spot):
    """the equipment room as it is right after pointing at a spot, in the same go (a real pointer over the window may move it)"""
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab screen room point ' + spot, 'do stagetab dump ' + f); return json.load(open(f))['screen']['room']
def shot(name):
    os.makedirs(SHOTS, exist_ok=True); run('shot %s/%s.png' % (SHOTS, name)); return SHOTS + '/' + name + '.png'

# --- the catalogues
def live_catalogue(stacks):
    """the live room of Tests/stage_leads.py (the app's eight places), with or without the generic stacks and boards"""
    saved = L.ART
    L.ART = LIVE; L.write_catalogue(); L.ART = saved
    doc = json.load(open(LIVE + '/stage.json')); box = [10, 10, 20, 20]
    if stacks:
        for spot in doc['spots']:
            if spot['kind'] in ('amp', 'board', 'lead'):
                items = STACKS if spot['kind'] == 'amp' else BOARDS if spot['kind'] == 'board' else ['lead_nam']
                doc['layers'][spot['id']].update({i: {'box': box, 'shadowBox': box, 'hitScale': 4} for i in items})
        doc['leads'].update({s: 'lead_nam' for s in STACKS})
    json.dump(doc, open(LIVE + '/stage.json', 'w'), indent=1)
def eq_catalogue():
    """the equipment room's places (eq1, eq2, eq3), stage.json only, with the generic stacks, boards and leads"""
    shutil.rmtree(EQ, ignore_errors=True); os.makedirs(EQ); box = [10, 10, 20, 20]
    spots, layers = [], {}
    for n, place in enumerate(('eq1', 'eq2', 'eq3')):
        for k, kind in enumerate(('amp', 'lead', 'stand', 'board', 'mic', 'keys')):
            sid = '%s.%s' % (place, kind); spots.append({'id': sid, 'station': 'eq', 'kind': kind, 'order': n * 10 + k})
            layers[sid] = {i: {'box': box, 'shadowBox': box} for i in
                           {'amp': STACKS + L.TONEKING + ['plain_combo', 'plain_basscab'], 'lead': ['lead_nam', 'lead_toneking'], 'stand': L.STANDS,
                            'board': BOARDS + ['board_toneking'], 'mic': ['mic'], 'keys': ['keys']}[kind]}
    spots.append({'id': 'eq.kit', 'station': 'eq', 'kind': 'kit', 'order': 99}); layers['eq.kit'] = {'drums_blue': {'box': box, 'shadowBox': box}}
    leads = {s: 'lead_nam' for s in STACKS}; leads.update({t: 'lead_toneking' for t in L.TONEKING})
    doc = {'master': [600, 360], 'safe': [108, 89, 384, 182], 'plate': {'png': 'plate.png'}, 'stations': [{'id': 'eq', 'name': 'Equipment room'}],
           'spots': spots, 'layers': layers, 'leads': leads, 'standIn': {}, 'plain': {'amp': 'plain_combo', 'bassAmp': 'plain_basscab'}}
    json.dump(doc, open(EQ + '/stage.json', 'w'), indent=1)
def eq_pictures():
    """a copy of the equipment room's real pictures, with nam_board_1 to 4 borrowed from the Nolly board at every board
    spot and the Nolly leads named for every generic stack: only so that a board can be pointed at and clicked"""
    shutil.rmtree(EQ_PICTURES, ignore_errors=True); shutil.copytree(lr.REPO + '/Assets/stage/equipment', EQ_PICTURES)
    doc = json.load(open(EQ_PICTURES + '/stage.json'))
    for spot, items in doc['layers'].items():
        if spot.endswith('.board') and 'board_nolly' in items:
            for b in BOARDS:
                items[b] = dict(items['board_nolly'])
                for suffix in ('.png', '.shadow.png', '.hit.png'):
                    src = '%s/layers/%s/board_nolly%s' % (EQ_PICTURES, spot, suffix)
                    if os.path.exists(src): shutil.copy(src, '%s/layers/%s/%s%s' % (EQ_PICTURES, spot, b, suffix))
    doc['leads'].update({s: 'lead_nolly_crunch' for s in STACKS})
    json.dump(doc, open(EQ_PICTURES + '/stage.json', 'w'), indent=1)
def pieces(folder, *more):
    out = DRIVE + '/pieces.json'
    if os.path.exists(out): os.remove(out)
    run('do engine pieces %s %s %s' % (folder, out, ' '.join(str(m) for m in more)))
    d = json.load(open(out))
    if d.get('error'): raise Exception('catalogue refused: ' + d['error'])
    return d['pieces']
def rig_in(ps, member):   # {kind: item} of one instrument's rig, the leads with it (they belong to no instrument)
    mine = [p for p in ps if p['member'] == member and p.get('kind') in ('amp', 'board')]
    out = {p['kind']: p['item'] for p in mine}
    places_ = {p['place'] for p in mine} | {p['spot'].split('.')[0] for p in mine}
    for p in ps:
        if p.get('kind') == 'lead' and (p['place'] in places_ or p['spot'].split('.')[0] in places_) and p['member'] == 0 and out:
            if p['place'] != 'eq' or p['spot'].split('.')[0] in places_: out['lead'] = p['item']
    return out

def main():
    say('== the band: made up, in a test copy of its own')
    lr.own_band(); start()
    G = add('Guitar'); lr.cmd(a='plugin', id=G, name=NAME, wait=0.4); settle()
    O = add('Guitar'); T = add('Guitar'); A = add('Guitar', acoustic=True)
    owner = {i: m['id'] for m in lr.get('/state')['members'] for i in [r['id'] for r in m['rig']]}
    t0 = time.time(); lr.cmd(a='volume', id=G, db=-3.0); lr.cmd(a='volume', id=G, db=0.0)   # (the band saved now, then quit)
    for _ in range(80):
        time.sleep(0.5)
        if os.path.exists(lr.DATA + '/session.xml') and os.path.getmtime(lr.DATA + '/session.xml') > t0: break
    time.sleep(0.5); lr.stop(); time.sleep(1.0)
    tree = ET.parse(lr.DATA + '/session.xml'); root = tree.getroot(); by = {int(m.get('id')): m for m in root.findall('Member')}
    made_up_plugin(by[O], 'Some Other Amp'); made_up_plugin(by[T], 'Tone King Imperial (made up)'); by[T].set('toneKingColour', '3')
    tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
    eq_pictures(); os.environ['LIVEROOM_EQUIPMENT_ART'] = EQ_PICTURES
    start(); settle()
    r = rigs()
    check('the band: the built-in amp, two made-up plugins (failed), an acoustic on Direct',
          r[G].get('plugin') == NAME and r[O].get('plugin') == 'Some Other Amp' and r[T].get('plugin') == 'Tone King Imperial (made up)' and not r[A].get('plugin'),
          [(i, r[i].get('plugin')) for i in (G, O, T, A)])

    say('\n== 1. the rooms ask the rig')
    eq_catalogue(); live_catalogue(stacks=True)
    eq = lambda i: rig_in(pieces(EQ, 'equipment', owner[i], i), i)
    check('any other plugin, equipment room: plain 2 x 12, the picture-only board of three, its leads',
          eq(O) == dict(amp='nam_plain_2x12', board='nam_board_3', lead='lead_nam'), eq(O))
    check('the built-in amp (no amp sound yet): plain 2 x 12 and its real board of one (the Boost)', eq(G) == dict(amp='nam_plain_2x12', board='nam_board_1', lead='lead_nam'), eq(G))
    check('a look-alike, followed: its own amp and board', eq(T) == dict(amp='toneking_cream', board='board_toneking', lead='lead_toneking'), eq(T))
    places('look %d dark - -' % T)
    check('...a head chosen over it: a generic stack and the picture-only board', eq(T) == dict(amp='nam_dark_2x12', board='nam_board_3', lead='lead_nam'), eq(T))
    places('look %d - - -' % T)
    places('look %d - - 2' % O); check('two pedals chosen: the board of two', eq(O).get('board') == 'nam_board_2', eq(O))
    places('look %d - - none' % O); check('no pedals: the amp alone, no leads', eq(O) == dict(amp='nam_plain_2x12'), eq(O))
    places('look %d - - -' % O)
    places('ampshown %d off' % O); check('hidden: nothing of the rig', eq(O) == {}, eq(O))
    places('ampshown %d on' % O)
    check('the acoustic on Direct: no amp', eq(A) == {}, eq(A))
    lr.cmd(a='live', owner=owner[O], id=O, wait=0.6)
    live = lambda i: rig_in(pieces(LIVE), i)
    check('the live room with the generic pictures: the same stack and board as the equipment room', live(O) == dict(amp='nam_plain_2x12', board='nam_board_3', lead='lead_nam'), live(O))
    live_catalogue(stacks=False)
    check('the live room without them (as today): the plain amp, and no board or leads', live(O) == dict(amp='plain_combo'), live(O))
    check('...the built-in amp there too', live(G) == dict(amp='plain_combo'), live(G))
    check('...a look-alike keeps its own amp and board', live(T) == dict(amp='toneking_cream', board='board_toneking', lead='lead_toneking'), live(T))

    say('\n== 2. Amp picture in Gear')
    run('do tab stage', 'size 1440 900', 'wait 600')
    select(O); k = items()
    check('any other plugin, folded: "Plain · 2 x 12 · 3 pedals", with Change', k.get('amp picture', {}).get('text') == 'Plain' + DOT + '2 x 12' + DOT + '3 pedals' and not k['amp picture']['on'], k.get('amp picture'))
    check('...the old Amp shown row is gone, and nothing of the picker shows folded', 'amp' not in k and not any(x.startswith(('head ', 'cab ', 'pedals ')) for x in k), [x for x in k if x.startswith(('amp', 'head', 'cab', 'pedals'))])
    check('...the help says it is a picture and how to change it', 'Picture only: the sound is the same.' in k['amp picture']['help'] and k['amp picture']['help'].endswith('Click: change'), k['amp picture']['help'])
    check('...the Sound card shows the stack the room draws', 'pnam_plain_2x12' in gear()['text'])
    keys = [i['key'] for i in gear()['items']]
    check('...Input and Headphones are still under it, in that order', keys.index('headphones') == keys.index('input') + 1 and keys.index('amp picture') < keys.index('input'), keys)
    shots = [shot('01-other-plugin-folded')]
    press('amp picture'); g = gear(); k = items(g)
    check('Change opens the picker, and the field then reads Done', k['amp picture']['on'] and 'Click: done' in k['amp picture']['help'] and 'Picture only: the sound is the same.' in g['text'], k['amp picture'])
    check('...lit is what the room draws: Plain, 2 x 12, 3', lit(k, 'head') == ['plain'] and lit(k, 'cab') == ['2x12'] and lit(k, 'pedals') == ['3'], (lit(k, 'head'), lit(k, 'cab'), lit(k, 'pedals')))
    check('...no following choice for a plugin Live Room knows nothing about', 'matches' not in k)
    check('...the pedals: None, 1 to 4, and the line that they are only a picture', sorted(x for x in k if x.startswith('pedals ')) == ['pedals 1', 'pedals 2', 'pedals 3', 'pedals 4', 'pedals none']
          and 'Just a picture.' in g['text'] and 'Some Other Amp.' in g['text'], sorted(x for x in k if x.startswith('pedals')))
    check('...Hide amp, off', k.get('hide amp', {}).get('on') is False, k.get('hide amp'))
    shots.append(shot('02-other-plugin-open'))
    press('head dark'); a = amp_of(O); k = items()
    check('a head: stored with the cab as drawn now', chosen(a) == ('dark', '2x12', ''), chosen(a))
    check('...lit follows, the field says it, and the line that only the picture changed', lit(k, 'head') == ['dark'] and k['amp picture']['text'] == 'Dark' + DOT + '2 x 12' + DOT + '3 pedals'
          and 'Only the picture changed. The sound is the same.' in gear()['text'], (lit(k, 'head'), k['amp picture']['text']))
    p = places(); check('...one step to undo, named the amp picture', p['canUndo'] and p['undoName'].startswith('Undo amp picture of'), p['undoName'])
    press('head dark'); check('a click on the lit head changes nothing', chosen(amp_of(O)) == ('dark', '2x12', ''))
    press('pedals 2'); a = amp_of(O); k = items()
    check('two pedals: stored, lit, said', a['board'] == '2' and lit(k, 'pedals') == ['2'] and k['amp picture']['text'].endswith('2 pedals'), (a['board'], lit(k, 'pedals'), k['amp picture']['text']))
    press('pedals none'); k = items(); check('no pedals: "no pedals"', amp_of(O)['board'] == 'none' and k['amp picture']['text'].endswith('no pedals'), k['amp picture']['text'])
    press('hide amp'); k = items(); a = amp_of(O)
    check('Hide amp: hidden, lit, the field reads No amp', not a['shown'] and k['hide amp']['on'] and k['amp picture']['text'] == 'No amp', (a['shown'], k['hide amp'], k['amp picture']['text']))
    check('...the parts stay, grey, showing what was drawn, and say why', lit(k, 'head') == ['dark'] and k['head plain']['help'] == 'The amp is hidden. Click Hide amp to show it again.', k['head plain'])
    check('...the well reads No amp in the room', 'No amp in the room' in gear()['text'])
    shots.append(shot('03-hidden'))
    press('head plain'); check('...a grey part changes nothing', chosen(amp_of(O)) == ('dark', '2x12', 'none'))
    press('hide amp'); check('Hide amp again: shown, as it was', amp_of(O)['shown'] and chosen(amp_of(O)) == ('dark', '2x12', 'none'))

    say('        the built-in amp')
    select(G); k = items()
    check('folded: "Plain · 2 x 12 · 1 pedal" (no amp sound yet, the Boost on its board)', k['amp picture']['text'] == 'Plain' + DOT + '2 x 12' + DOT + '1 pedal' and not k['amp picture']['on'], k['amp picture']['text'])
    check('another instrument chosen: the picker folded again', not any(x.startswith('head ') for x in k))
    press('amp picture'); g = gear(); k = items(g)
    check('open: Matches the amp sound lit, Plain and 2 x 12 lit with it', k.get('matches', {}).get('text') == 'Matches the amp sound' and k['matches']['on'] and lit(k, 'head') == ['plain'] and lit(k, 'cab') == ['2x12'], (k.get('matches'), lit(k, 'head'), lit(k, 'cab')))
    check('...the pedals: Shown and None, Shown lit; the line names the real board and links the Pedals page',
          sorted(x for x in k if x.startswith('pedals ')) == ['pedals none', 'pedals shown'] and lit(k, 'pedals') == ['shown'] and 'Pedals page' in k and k['Pedals page']['enabled'], sorted(x for x in k if x.startswith('pedals') or x == 'Pedals page'))
    shots.append(shot('04-built-in-open'))
    press('cab 4x12'); a = amp_of(G); k = items()
    check('a cab while following: Matches turns off, both parts stored', chosen(a) == ('plain', '4x12', '') and not k['matches']['on'] and lit(k, 'cab') == ['4x12'], (chosen(a), k['matches']))
    press('pedals none'); check('None: the real board hidden', amp_of(G)['board'] == 'none' and items()['amp picture']['text'].endswith('no pedals'))
    press('pedals shown'); check('Shown: only clears the none', amp_of(G)['board'] == '')
    press('matches'); a = amp_of(G); k = items()
    check('Matches the amp sound: both parts not chosen again, lit', chosen(a) == ('', '', '') and k['matches']['on'], (chosen(a), k['matches']))

    say('        a look-alike (Tone King, made up)')
    select(T); k = items()
    check('folded: "Matches the plugin (Tone King)"', k['amp picture']['text'] == 'Matches the plugin (Tone King)', k['amp picture']['text'])
    press('amp picture'); g = gear(); k = items(g)
    check('open: no head or cab lit, Matches the plugin lit, the grey line says what is drawn',
          lit(k, 'head') == [] and lit(k, 'cab') == [] and k['matches']['text'] == 'Matches the plugin' and k['matches']['on'] and 'Now: Tone' in g['text'] and 'own amp,' in g['text'] and 'Cream combo.' in g['text'], (lit(k, 'head'), k['matches']))
    check('...Amp colour with today\'s menu, Cream combo', k.get('amp colour', {}).get('text') == 'Cream combo', k.get('amp colour'))
    check('...its pedals: Shown and None, no line', sorted(x for x in k if x.startswith('pedals ')) == ['pedals none', 'pedals shown'] and 'Pedals page' not in k)
    shots.append(shot('05-lookalike-open'))
    press('head bass'); a = amp_of(T); k = items()
    check('a head over it: the generic stack (the cab a guitar\'s 2 x 12), Matches off, Amp colour gone, the picture-only pedals',
          chosen(a) == ('bass', '2x12', '') and not k['matches']['on'] and 'amp colour' not in k and 'pedals 3' in k and lit(k, 'pedals') == ['3'], (chosen(a), sorted(k)))
    press('matches'); check('Matches the plugin brings the look-alike back', chosen(amp_of(T)) == ('', '', '') and items()['amp picture']['text'] == 'Matches the plugin (Tone King)')

    say('        Direct, and during a take')
    select(A); k = items()
    check('an acoustic on Direct: "none (no amp in this sound)", not a control, with its help', k.get('amp picture', {}).get('text') == 'none (no amp in this sound)'
          and 'How it looks (picture only)' in gear()['text'] and k['amp picture']['help'] == 'This sound has no amp, so no amp stands at this place.', k.get('amp picture'))
    shots.append(shot('06-direct'))
    select(O); press('amp picture')
    lr.cmd(a='pretendTake', on=True, wait=0.4); do('select %d' % O, 600); k = items()
    check('during a take: every part grey, saying why', not k['amp picture']['enabled'] and not k['head plain']['enabled'] and not k['hide amp']['enabled']
          and k['head plain']['help'] == 'Not while recording: press Stop first.', (k['amp picture']['enabled'], k['head plain']))
    shots.append(shot('07-during-a-take'))
    lr.cmd(a='pretendTake', on=False, wait=0.4)

    say('\n== 3. the equipment room\'s picture-only board (borrowed pictures)')
    places('look %d dark 2x12 3' % O); select(O); s = screen(); room = s['room']
    board = next((p for p in room['pieces'] if p['spot'].endswith('.board') and p['member'] == O), None)
    amp = next((p for p in room['pieces'] if p['spot'].endswith('.amp') and p['member'] == O), None)
    check('the board stands with the stack, marked a picture only', board is not None and amp is not None and board['picture'] and board['item'] == 'nam_board_3' and amp['item'] == 'nam_dark_2x12', (board, amp))
    if board and amp:
        room = pointed(board['spot'])
        check('pointing at it outlines the amp, not the board', room['pointedRing'] == amp['spot'], room['pointedRing'])
        check('...and the help says it is a picture and what a click does', room['helpName'].endswith("pedals (just a picture).") and room['help'] == 'Your real pedals are inside Some Other Amp.' + DOT + 'Click: open Some Other Amp', (room['helpName'], room['help']))
        shots.append(shot('08-board-pointed'))
        do('screen room click ' + board['spot'], 900); s = screen()
        check('a click opens the plugin, as a click on the amp does', s['view'] == 'sound' and s['plugin']['member'] == O, (s['view'], s['plugin'].get('member')))
        do('screen press back', 600)
    select(G); room = screen()['room']
    real = next((p for p in room['pieces'] if p['spot'].endswith('.board') and p['member'] == G), None)
    check('the built-in amp\'s board is not a picture only', real is not None and not real['picture'], real)
    if real:
        room = pointed(real['spot'])
        check('...pointing at it outlines the board itself, and says it opens the Pedals page', room['pointedRing'] == real['spot'] and room['help'].endswith('Click: open the Pedals page'), (room['pointedRing'], room['help']))
        shots.append(shot('09-real-board-pointed'))
    lr.stop()
    say('\nScreenshots, to be looked at:'); [say('  ' + f) for f in shots]

if __name__ == '__main__':
    try: main()
    finally: lr.stop()
    say('\n%d ok, %d failed' % (count[0] - len(failures), len(failures)))
    for f in failures: say('  FAILED: ' + f)
    sys.exit(1 if failures else 0)
