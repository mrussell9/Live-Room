# The effect chooser in the window (owner, 2026-12-18: "When you click the + let's do that plugin addition in the plugin
# window itself in a more stylized manner"; Design/10-player-tabs.md, Revision F, "The effect chooser"). + (or an
# effect's Change...) shows the effect plugins as tiles in the window at the right of the chain, with a search field;
# the chain shows + (or that effect) as the chosen block; a tile chosen: the chooser goes at once and the new effect's
# window says it is loading (Engine::addEffect makes the plugin 60 ms later); Escape, Cancel or another block: back to
# what was shown; the arrows and Return; closed when a take starts. Pictures at 1440 x 900 and 1240 x 760 of the chooser
# from +, as Change..., and right after a choice. A silent test copy (Tests/lr.py) of the made-up band of
# Tests/fixtures/stage_tabs_band.xml, NO_PLUGINS: the effects offered are the test copy's own (Source/TestEffect.h).
#   python3 Tests/effect_chooser.py [picture folder]      (default Design/build/effect-chooser)
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/effect-chooser'
DRIVE = lr.WORK + '/drive-effect-chooser'
fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text)
            return text
    raise Exception('the driver did not finish: %r' % (lines,))
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))
def do(line, wait=300): return run('do stagetab ' + line, 'wait %d' % wait)
def shot(name, *before):
    f = '%s/%s.png' % (SHOTS, name)
    run(*(list(before) + ['shot ' + f]))
    print('picture', f); sys.stdout.flush()
def state(): time.sleep(0.3); return lr.get('/state')
def fx(i):
    return next(r for m in state()['members'] for r in m['rig'] if r['id'] == i).get('effects', [])
def settle(i):
    for _ in range(40):
        if not any(e['loading'] for e in fx(i)): return
        time.sleep(0.15)
def joined(d, rect):   # the window's join, as the chain reports it, for a block's rectangle
    return d['chain']['join'] == '%d %d' % (rect['y'] - d['chain']['rect']['y'], rect['y'] - d['chain']['rect']['y'] + rect['h'])

os.makedirs(SHOTS, exist_ok=True)
lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_tabs_band.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ['LIVEROOM_PLUGIN_PLACEHOLDER'] = '1'
pid = lr.start(wait_for_kit=False); time.sleep(3)
MIKE, SAM = 1, 3
PLAIN, LATE, LATE_HARD = 'Test effect', 'Late test effect', 'Late test effect, no bypass'
try:
    for size in ('1440 900', '1240 760'):
        tag = size.replace(' ', 'x')
        run('do tab stage', 'size ' + size, 'wait 1000')
        do('tab %d' % MIKE, 400); do('block amp', 1200)
        for e in fx(MIKE): do('chain fx 0', 300); do('fx remove', 400)

        print('== %s: + opens the chooser in the window' % tag)
        do('chain add', 600)
        d = dump(); ch = d['chooser']
        check('+ clicked: the effects are tiles in the window at the right (no menu)', d['panel'] == 'chooser' and ch['visible'] and all(n in ch['tiles'] for n in (PLAIN, LATE, LATE_HARD)), (d['panel'], ch))
        check('...it fills the window as the amp did', ch['well']['w'] >= d['window']['w'] - 40 and ch['well']['h'] >= d['window']['h'] - 90, (ch['well'], d['window']))
        check('...+ is the chosen block, joined to the window', joined(d, d['chain']['add']), (d['chain']['join'], d['chain']['add']))
        check('...it says what it is for: "Add an effect after the amp"', ch['title'] == 'Add an effect after the amp', ch['title'])
        # (the field asks for the keyboard when it shows; a test copy's window in the background is never given it, so this is said, not checked)
        print('        its search field has the keyboard: %s (only when the copy\'s window is in front)' % ch['focused'])
        shot('01-chooser-from-plus-' + tag, 'wait 400')

        do('fx search late', 300); ch = dump()['chooser']
        check('typing narrows it, the first lit: the two late ones', ch['tiles'] == [LATE, LATE_HARD] and ch['lit'] == LATE, ch)
        do('fx key down', 200)
        lit = dump()['chooser']['lit']
        check('...Down lights the next (below, or the next when the tiles share a row)', lit in (LATE, LATE_HARD), lit)
        do('fx search', 200); do('fx search zzz', 300); ch = dump()['chooser']
        check('...none by that name: no tiles, and it says so', ch['tiles'] == [], ch)
        do('fx search', 300)
        do('fx key escape', 400); d = dump()
        check('Escape: the chooser goes, the AMP is shown again', d['panel'] == 'amp' and not d['chooser']['visible'], d['panel'])
        do('chain add', 400); do('chain input', 400); d = dump()
        check('another block clicked while it is open: that block, and it goes', d['panel'] == 'input' and not d['chooser']['visible'], d['panel'])
        do('chain amp', 400)

        print('== %s: a tile chosen' % tag)
        do('chain add', 500)
        shot('02-right-after-a-choice-' + tag, 'do stagetab fx pick ' + PLAIN)
        d = dump()
        check('a tile chosen: the chooser goes at once, the new effect\'s window is shown, saying it is loading',
              not d['chooser']['visible'] and d['panel'] == 'effect' and d['chooser']['afterPick'] == 'loading', (d['panel'], d['chooser']))
        settle(MIKE)
        e = fx(MIKE)
        check('...the engine has it, on, after the amp', [(x['name'], x['on']) for x in e] == [(PLAIN, True)], e)
        shot('03-the-effect-loaded-' + tag, 'wait 500')

        print('== %s: Change...' % tag)
        do('fx change', 500); d = dump(); ch = d['chooser']
        check('Change... opens the chooser for that effect, the effect\'s row joined to it', d['panel'] == 'chooser' and ch['changing'] == e[0]['id'] and joined(d, d['chain']['effects'][0]['rect']), (d['panel'], ch.get('changing'), d['chain']['join']))
        check('...it says what it changes', ch['title'] == 'Change %s to' % PLAIN, ch['title'])
        shot('04-chooser-as-change-' + tag, 'wait 400')
        do('fx pick ' + PLAIN, 400); d = dump()
        check('...the one in use chosen again: nothing changes, its window back', [x['id'] for x in fx(MIKE)] == [e[0]['id']] and d['panel'] == 'effect' and d['effectPanel']['id'] == e[0]['id'], (fx(MIKE), d['panel']))
        do('fx change', 400); do('fx search late test effect,', 300); do('fx key return', 400); settle(MIKE)
        e2 = fx(MIKE); d = dump()
        check('...Return on the lit tile: the new effect in its place, shown', [x['name'] for x in e2] == [LATE_HARD] and d['effectPanel'].get('id') == e2[0]['id'], (e2, d['effectPanel'].get('id')))

        print('== %s: a take starts while it is open' % tag)
        do('chain add', 400)
        lr.cmd(a='pretendTake', on=True, wait=0.4); d = dump()
        check('the chooser goes, and the line says why', not d['chooser']['visible'] and 'Not while recording' in d['said'], (d['chooser']['visible'], d['said']))
        out = do('chain add', 300); d = dump()
        check('...+ does not open it again during the take', not d['chooser']['visible'], out)
        lr.cmd(a='pretendTake', on=False, wait=0.4)
        do('fx menu', 300)
        check('fx menu (the test verb) still reads the choices, and closes it', all(n in dump()['menu'].split('|') for n in (PLAIN, LATE, LATE_HARD)) and not dump()['chooser']['visible'], dump()['menu'])
finally:
    lr.stop()

print('no test copy is left running', lr.running_test_copies())
print('%d failed' % len(fails) if fails else 'all good')
sys.exit(1 if fails else 0)
