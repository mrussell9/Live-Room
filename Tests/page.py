# Runs steps against the phone page of the running test copy, in WebKit (wk.swift, built into the work folder).
import json, subprocess, os, lr
WK = lr.WORK + '/wk'
SHOTS = lr.WORK + '/shots'
def js(code): return [{'js': code}]
def wait(s): return [{'wait': s}]
def shot(name): return [{'shot': SHOTS + '/' + name + '.png'}]
def say(label, expr): return js("return %s + ': ' + (%s)" % (json.dumps(label), expr))
def tap(text, w=0.7): return js("const e = [...document.querySelectorAll('button')].filter(b => b.offsetParent && b.textContent.trim() === %s).pop(); if (!e) return 'NO BUTTON ' + %s; e.click();" % (json.dumps(text), json.dumps(text))) + wait(w)
def tab(name): return js("[...document.querySelectorAll('.chips button')].find(b => b.textContent === %s).click();" % json.dumps(name)) + wait(1.4)
# The Superior Drummer screen is one view: a piece is chosen by tapping it on the picture of the kit, the whole kit with its button.
def pick(label, w=1.6): return js("const p = view.sd.map.pieces.find(p => p.label === %s); if (!p) return 'NO PIECE ' + %s; document.querySelector('.sd-stage .pc[data-box=\"' + p.box + '\"]').dispatchEvent(new MouseEvent('click', { bubbles: true }));" % (json.dumps(label), json.dumps(label))) + wait(w)
def whole_kit(w=1.6): return tap('Whole kit', w)
OVER = say('overflow px', "document.documentElement.scrollWidth - innerWidth")
def open_drums():
    """as the drummer, on the Superior Drummer screen. (An off-screen WebKit window never finishes CSS transitions, so they are off for the pictures;
    and the page there believes it is hidden, so it asks Live Room once a second, not five times: waits allow for that.)"""
    owner = next(m['id'] for m in lr.get('/state')['members'] if any(r['id'] == lr.DRUMS for r in m['rig']))
    return js("const q = document.createElement('style'); q.textContent = '*, *::before, *::after { transition:none !important; }'; document.head.append(q); me = %d; openPlugin(%d);" % (owner, lr.DRUMS)) + wait(2.0)
def run(steps, width=390, height=844):
    assert os.path.exists(WK), 'build it first: swiftc -O Tests/wk.swift -o "%s"' % WK
    os.makedirs(SHOTS, exist_ok=True)
    f = lr.WORK + '/steps.json'; json.dump([{'size': [width, height]}] + steps + js("return 'page errors: ' + JSON.stringify(window.__errors)"), open(f, 'w'))
    out = subprocess.run([WK, lr.BASE + '/', f], capture_output=True, text=True, timeout=200).stdout
    lines = [l for l in out.split('\n') if l.strip() and l.strip() != 'nil']
    for l in lines: print('   ' + l)
    return lines
