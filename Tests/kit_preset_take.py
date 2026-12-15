# Superior Drummer's kit preset as a phone reads it, before, during and after a real take, with nobody changing anything.
# The ux-designer saw "Not a saved preset" during a take and "Dry Seventies, edited" after Stop with no edit made. Asked here:
# is the phone's reading stale (the same settings read two ways) or do the settings really change; and does the row say
# edited (so "Put my edited ... back" can appear) for an edit nobody made. Reads /drummap (preset, presetName, presetEdited,
# kitValid), the drummer's rig row in /state (edited, editedName) and a hash of the plugin's own settings text (/drumstate).
# Nothing is changed in the band; a silent test copy with its own data folder.   Run: python3 Tests/kit_preset_take.py
import hashlib, json, os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SECONDS = 8.0
def reading(tag):
    text = lr.drumstate(); m = lr.drummap(); v = lr.get('/values?id=%d' % lr.DRUMS); st = lr.get('/state'); row = next(r for mem in st['members'] for r in mem['rig'] if r['id'] == lr.DRUMS)
    return {'t': tag, 'name': m.get('preset'), 'index': v.get('preset'), 'edited': v.get('presetEdited'), 'valid': m.get('valid'), 'known': m.get('presetKnown'), 'text': text,
            'rowEdited': row.get('edited'), 'rowEditedName': row.get('editedName'), 'recording': st['band'].get('recordingBand') is True,
            'hash': hashlib.md5(text.encode()).hexdigest()[:8], 'len': len(text)}
def watch(tag, seconds):
    out = []; end = time.time() + seconds
    while time.time() < end:
        out.append(reading(tag)); time.sleep(0.5)
    return out
def key(r): return (r['name'], r['index'], r['edited'], r['valid'], r['known'], r['rowEdited'], r['rowEditedName'])
def show(rows):
    last = None
    for r in rows:
        k = (key(r), r['hash'], r['recording'])
        if k != last: print('   %-7s rec=%-5s preset=%r index=%s edited=%s valid=%s | row edited=%s %r | settings %s (%d chars)' % (r['t'], r['recording'], r['name'], r['index'], r['edited'], r['valid'], r['rowEdited'], r['rowEditedName'], r['hash'], r['len'])); sys.stdout.flush()
        last = k

lr.drum_band(); lr.start()
fails = []
try:
    for _ in range(60):   # (the made-up kit starts as the plugin comes, with no saved settings: its preset is known a moment after it loads)
        if lr.get('/values?id=%d' % lr.DRUMS).get('preset', -1) >= 0: break
        time.sleep(0.5)
    before = watch('before', SECONDS); show(before)
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=41, wait=1.0)
    took = lr.get('/state')['band'].get('recordingBand') is True
    if took:
        during = watch('during', SECONDS); lr.cmd(a='bandStop', tag=42, wait=1.5)
    else:
        print('   NOT A REAL TAKE: %s; a pretended one is used (the engine told it is recording)' % (lr.get('/state')['band'].get('result') or {}).get('message'))
        lr.cmd(a='pretendTake', on=True, wait=0.3); during = watch('pretend', SECONDS); lr.cmd(a='pretendTake', on=False, wait=0.5)
    show(during)
    after = watch('after', SECONDS); show(after)
    kb, kd, ka = {key(r) for r in before}, {key(r) for r in during}, {key(r) for r in after}
    hb, hd, ha = {r['hash'] for r in before}, {r['hash'] for r in during}, {r['hash'] for r in after}
    def check(what, ok, detail=''):
        print(('  ok    ' if ok else '  FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' else '')); sys.stdout.flush()
        if not ok: fails.append(what)
    check('the take was a real one' if took else 'a take (pretended: the real one could not start)', took, 'pretended' if not took else '')
    import difflib
    a, b = during[0]['text'], during[min(3, len(during) - 1)]['text']
    ops = [(t, a[i1:i2][:90], b[j1:j2][:90]) for t, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes() if t != 'equal'] if len(a) < 200000 else []
    print('   what differs between two reads during the take (first %d of %d changes): %s' % (min(6, len(ops)), len(ops), ops[:6]))
    c, d = before[0]['text'], after[-1]['text']
    ops2 = [(t, c[i1:i2][:90], d[j1:j2][:90]) for t, i1, i2, j1, j2 in difflib.SequenceMatcher(None, c, d, autojunk=False).get_opcodes() if t != 'equal']
    print('   what differs between before and after (first %d of %d changes): %s' % (min(6, len(ops2)), len(ops2), ops2[:6]))
    import re
    shape = lambda rows: {re.sub(r'[0-9.]', '', r['text']) for r in rows}
    print('   the settings text is not byte for byte the same between reads (a number in it moves: %d readings during the take, %d hashes); with the digits taken out it is: %s' % (len(during), len(hd), 'one text' if len(shape(before + during + after)) == 1 else 'DIFFERENT texts'))
    check('nothing was edited, so the kit\'s settings text differs between reads only in digits and decimal points (a drifting number, which is not an edit)', len(shape(before + during + after)) == 1, len(shape(before + during + after)))
    check('the phone\'s reading of the preset is one reading before, during and after', kb == kd == ka, (kb, kd, ka))
    check('no edited set is offered for an edit nobody made (the row\'s edited is false throughout)', not any(r['rowEdited'] for r in before + during + after), sorted({(r['t'], r['rowEdited'], r['rowEditedName']) for r in before + during + after if r['rowEdited']}))
finally:
    lr.stop()
print('\nall passed' if not fails else '\n%d FAILED:\n  %s' % (len(fails), '\n  '.join(fails)))
sys.exit(1 if fails else 0)
