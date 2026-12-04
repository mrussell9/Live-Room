# Drums: switching between the plugin and the kit module's own sound (its stereo input pair) from the phone. The plugin
# stays loaded; the choice is kept with the band. No hits are played. Run: python3 Tests/drum_sound.py
import lr, sys, time
from lr import *
from page import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else ' | %s' % (detail,))); sys.stdout.flush()
    if not ok: fails.append(what)
def drums(): return next(r for m in get('/state')['members'] for r in m['rig'] if r['id'] == lr.DRUMS)
SEG = "[...document.querySelectorAll('.card .seg')].find(s => /USB/.test(s.textContent))"
def seg(label): return say(label, "(s => s && s.offsetParent ? [...s.querySelectorAll('button')].map(b => b.textContent + (b.classList.contains('on') ? '*' : '') + (b.disabled ? ' (off)' : '')).join(' | ') : 'hidden')(%s)" % SEG)

fresh_band(); start(); quiet_band()
try:
    owner = next(m['id'] for m in get('/state')['members'] if any(r['id'] == lr.DRUMS for r in m['rig']))
    me = js("me = %d; shape = ''; render();" % owner) + wait(1.5)
    d = drums(); check('starts on the plugin', d['plugin'] and not d['moduleSound'], d)
    lines = run(me + seg('no pair'))
    check('without a stereo input the kit\'s own sound cannot be chosen', any('no pair: Superior Drummer* | Kit’s own sound (USB) (off)' in l for l in lines), lines)
    cmd(a='inputPair', id=lr.DRUMS, left=0, right=1, wait=0.5)
    lines = run(me + seg('before') + tap('Kit’s own sound (USB)', 1.5) + seg('after') + shot('drum_sound_390'))
    check('the switch is on the drums card', any('before: Superior Drummer* | Kit’s own sound (USB)' in l for l in lines), lines)
    check('tapping it chooses the kit\'s own sound', any('after: Superior Drummer | Kit’s own sound (USB)*' in l for l in lines), lines)
    d = drums(); check('Live Room has it, and the plugin is still loaded', d['moduleSound'] and d['plugin'] and not d.get('loading'), d)
    check('the kit can still be read from the plugin', len(get('/params?id=%d' % lr.DRUMS).get('kit', [])) > 0)
    check('saved', saved()); check('kept with the band', 'moduleSound="1"' in session_text()); stop(); start()
    check('still chosen after starting again', drums()['moduleSound'])
    lines = run(me + tap('Superior Drummer', 1.5) + seg('back'))
    check('and back to the plugin', any('back: Superior Drummer* |' in l for l in lines) and not drums()['moduleSound'], lines)
finally:
    stop()
print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)
