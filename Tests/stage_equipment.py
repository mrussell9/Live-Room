# The equipment room's pictures (Design/03-stage.md revision T3; Source/StageArt.h, stage::layoutEquipment and
# Catalogue::read with Room::equipment): one player's own gear on the front spots of a second catalogue, and the two
# rooms' catalogues told apart, so that reading an equipment room does not weaken the check on the live room.
#
# No picture is needed: the test writes two small catalogues of its own (stage.json only), the live room's with the
# app's eight places (Tests/stage_leads.py) and an equipment room's with the one place "eq", and asks the test copy what
# stands on the spots (`do engine pieces <catalogue> <file.json> [equipment <player> <instrument>]`).
# The band is made with the phone's commands; a part whose plugin is not on this Mac says so and is not counted as passed.
#   python3 Tests/stage_equipment.py
# Silent test copy with its own data folder (Tests/lr.py); never the real app. One copy at a time: it waits for another.
import functools, json, os, shutil, sys, time
print = functools.partial(print, flush=True)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import stage_leads as L

EQ = lr.WORK + '/equipment-art'
OUT = L.DRIVE + '/eq.json'
check = L.check

def write_equipment(without=()):
    """an equipment room's stage.json: one place, the ten spots of revision T9 (less those in `without`)"""
    shutil.rmtree(EQ, ignore_errors=True); os.makedirs(EQ)
    box = [10, 10, 20, 20]
    items = {'eq.amp': L.TONEKING + L.NOLLYS + L.DARKGLASS + ['plain_combo', 'plain_basscab'], 'eq.lead': ['lead_toneking', 'lead_nolly', 'lead_darkglass'],
             'eq.kit': ['drums_blue', 'drums_black'], 'eq.keys': ['keys'], 'eq.stand': L.STANDS, 'eq.board': L.BOARDS,
             'eq.stand2': L.STANDS, 'eq.stand3': L.STANDS, 'eq.mic': ['mic'], 'eq.mic2': ['mic']}
    kinds = {'eq.stand2': 'stand', 'eq.stand3': 'stand', 'eq.mic2': 'mic'}
    spots = [{'id': s, 'station': 'eq', 'kind': kinds.get(s, s.split('.')[1]), 'order': n} for n, s in enumerate(items) if s not in without]
    leads = {a: 'lead_toneking' for a in L.TONEKING}
    leads.update({a: 'lead_nolly' for a in L.NOLLYS}); leads.update({a: 'lead_darkglass' for a in L.DARKGLASS})
    doc = {'master': [600, 360], 'safe': [108, 89, 384, 182], 'plate': {'png': 'plate.png'}, 'stations': [{'id': 'eq', 'name': 'Equipment room'}],
           'spots': spots, 'layers': {s['id']: {i: {'box': box, 'shadowBox': box} for i in items[s['id']]} for s in spots},
           'leads': leads, 'standIn': {'strat': ['lespaul'], 'pbass': ['pjbass']}, 'plain': {'amp': 'plain_combo', 'bassAmp': 'plain_basscab'}}
    json.dump(doc, open(EQ + '/stage.json', 'w'), indent=1)

def read(folder, *more):
    if os.path.exists(OUT): os.remove(OUT)
    L.run('do engine pieces %s %s %s' % (folder, OUT, ' '.join(str(m) for m in more)))
    return json.load(open(OUT))

def gear(player, shown=0):
    d = read(EQ, 'equipment', player, shown)
    if d.get('error'): raise Exception('the equipment catalogue was refused: ' + d['error'])
    return {p['spot']: p for p in d['pieces']}

def names(g): return {spot: p['item'] for spot, p in g.items()}

if __name__ == '__main__':
    L.write_catalogue(); write_equipment()
    for _ in range(240):   # (another check's copy is waited for, never stopped; and its data folder is not touched meanwhile)
        if not lr.running_test_copies(): break
        time.sleep(5)
    shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
    if os.path.exists(lr.REAL + '/plugins.xml'): shutil.copy(lr.REAL + '/plugins.xml', lr.DATA + '/plugins.xml')
    shutil.rmtree(L.DRIVE, ignore_errors=True); os.makedirs(L.DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = L.DRIVE
    lr.start(wait_for_kit=False)
    try:
        time.sleep(2)
        # --- the two rooms are told apart, either way
        check('the live room\'s catalogue is read as a live room', not read(L.ART).get('error'))
        check('the equipment room\'s catalogue is read as an equipment room', not read(EQ, 'equipment', 0, 0).get('error'))
        e = read(EQ).get('error', '')
        check('an equipment room is refused as the live room (the check on the app\'s places stands)', bool(e), e)
        e = read(L.ART, 'equipment', 0, 0).get('error', '')
        check('the live room is refused as an equipment room', 'equipment' in e, e)
        doc = json.load(open(L.ART + '/stage.json')); doc['stations'][0]['name'] = 'Front lefft'
        os.makedirs(lr.WORK + '/wrong-art', exist_ok=True); json.dump(doc, open(lr.WORK + '/wrong-art/stage.json', 'w'))
        e = read(lr.WORK + '/wrong-art').get('error', '')
        check('a live room with one place\'s name wrong is still refused', 'not the app\'s table' in e, e)
        check('nobody: nothing at the front', gear(0) == {} and gear(12345) == {})

        # --- a guitarist with a rig, a second guitar, a bass and a microphone
        tk, tk_g = L.add('Guitar', 'Tone King')
        g = names(gear(tk))
        if tk_g:
            check('a Tone King guitarist: guitar, amp, board and leads in the centre',
                  g.get('eq.stand') in L.STANDS and g.get('eq.amp') in L.TONEKING and g.get('eq.board') == 'board_toneking' and g.get('eq.lead') == 'lead_toneking' and len(g) == 4, g)
        else:
            check('a guitarist with no plugin: the guitar alone', set(g) == {'eq.stand'}, g)
        ac = L.attach(tk, 'Guitar', acoustic=True)
        bass = L.attach(tk, 'Bass')
        lr.cmd(a='attach', owner=tk, type='Vocals', wait=0.6)
        mic = next(r['id'] for r in L.player(tk)['rig'] if r.get('mic'))
        lr.cmd(a='live', owner=tk, id=tk_g or L.player(tk)['rig'][0]['id'], wait=0.8)
        full = gear(tk); g = names(full)
        check('...with a second guitar, a bass and a microphone: those to the right and the left',
              g.get('eq.stand2') in L.STANDS and g.get('eq.stand3') in L.STANDS and g.get('eq.mic2') == 'mic'
              and full['eq.stand2']['member'] == ac and full['eq.stand3']['member'] == bass and full['eq.mic2']['member'] == mic, g)
        check('...the leads belong to the player and to no instrument', 'eq.lead' not in full or full['eq.lead']['member'] == 0)
        orders = [p['order'] for p in read(EQ, 'equipment', tk, 0)['pieces']]
        check('...far to near, by the catalogue\'s order', orders == sorted(orders), orders)

        shown = gear(tk, ac); g = names(shown)
        check('the acoustic shown: it is in the centre with no amp, board or leads; it does not go live',
              shown['eq.stand']['member'] == ac and not {'eq.amp', 'eq.board', 'eq.lead'} & set(g)
              and not next(r for r in L.player(tk)['rig'] if r['id'] == ac)['live'], g)
        check('...the Tone King guitar is then one of the others, without its rig',
              (tk_g or 0) in (shown['eq.stand2']['member'], shown['eq.stand3']['member']) or not tk_g, g)
        shown = gear(tk, mic); g = names(shown)
        check('the microphone shown: it is in the centre, and not on the left as well', g.get('eq.mic') == 'mic' and 'eq.mic2' not in g and 'eq.stand' not in g, g)

        if tk_g:
            lr.cmd(a='amp', id=tk_g, choice=-1, wait=1.0)
            g = names(gear(tk, tk_g))
            check('the amp hidden: no amp, no board, no leads, as in the live room', not {'eq.amp', 'eq.board', 'eq.lead'} & set(g) and 'eq.stand' in g, g)
            lr.cmd(a='amp', id=tk_g, choice=2, wait=1.0)
            g = names(gear(tk, tk_g))
            check('...shown again in another colour: the rig whole', g.get('eq.amp') == 'toneking_brown' and g.get('eq.board') == 'board_toneking' and g.get('eq.lead') == 'lead_toneking', g)

        # --- the other kinds of player
        dr, dr_k = L.add('Drums')
        g = names(gear(dr))
        check('a drummer: the kit alone', set(g) == {'eq.kit'} and g['eq.kit'] in ('drums_blue', 'drums_black'), g)
        ke, _ = L.add('Keys')
        check('a keyboard player: the keyboard alone', names(gear(ke)) == {'eq.keys': 'keys'}, names(gear(ke)))
        si, _ = L.add('Vocals')
        check('a singer: the microphone in the centre, none on the left', names(gear(si)) == {'eq.mic': 'mic'}, names(gear(si)))
        dg, dg_b = L.add('Bass', 'Darkglass')
        if dg_b:
            g = names(gear(dg))
            check('a Darkglass bassist: bass, cab, the pedal\'s board and leads',
                  g.get('eq.amp') in L.DARKGLASS and g.get('eq.board', '').startswith('board_darkglass') and g.get('eq.lead') == 'lead_darkglass' and 'eq.stand' in g, g)

        # --- what the catalogue lacks is not drawn, and takes the leads with it
        if tk_g:
            write_equipment(without=('eq.board',))
            g = names(gear(tk, tk_g))
            check('an equipment room with no board spot: guitar and amp, no leads running to a board that is not drawn',
                  'eq.stand' in g and 'eq.amp' in g and 'eq.board' not in g and 'eq.lead' not in g, g)
            write_equipment(without=('eq.stand2', 'eq.mic2'))
            g = names(gear(tk, tk_g))
            check('...with no second stand and no left microphone: the rest as it was',
                  'eq.stand2' not in g and 'eq.mic2' not in g and g.get('eq.stand3') in L.STANDS and g.get('eq.board') == 'board_toneking', g)
    finally:
        lr.stop()
    for n in sorted(set(L.not_run)): print('NOT RUN: ' + n)
    print('%d checks, %d failed%s' % (L.count[0], len(L.failures), '' if not L.not_run else '; %d parts not run' % len(set(L.not_run))))
    sys.exit(1 if L.failures else 0)
