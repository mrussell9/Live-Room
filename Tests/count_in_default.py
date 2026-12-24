#!/usr/bin/env python3
# The count-in a band starts with, and Studio::bandTakeCount (docs/first-run-plan.md B2, G3).
#   - A new band (no studio.xml in its data folder) starts with 1 bar of count-in (owner, 2026-12-23; Design/11-first-run.md
#     10.6), and keeps it: studio.xml is written at that first start and names it.
#   - A band that has a studio.xml keeps what it saved: countInBars="0" stays 0, "3" stays 3; a studio.xml that names no
#     count-in (no version ever wrote one, but it is what "nothing saved" would be) reads 0, as before.
#   - bandTakeCount: 0 in a new song, one more for each band take recorded and stopped, the same as the bandTakes list.
# Made-up bands only (lr.own_band, lr.made_up_band); the copy is muted. Run: python3 Tests/count_in_default.py
import os, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

failures = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)

def studio(): return lr.get('/state')['studio']
def settings(): return open(lr.DATA + '/studio.xml', encoding='utf-8').read() if os.path.exists(lr.DATA + '/studio.xml') else ''

def opened_with(studio_xml):
    """a new made-up band whose data folder holds `studio_xml` as studio.xml (None: none at all); the copy started"""
    lr.own_band()
    if studio_xml is not None: open(lr.DATA + '/studio.xml', 'w', encoding='utf-8').write(studio_xml)
    lr.start(wait_for_kit=False); time.sleep(2.0)

try:
    print('== a new band: no studio.xml')
    opened_with(None)
    check('1 bar of count-in', studio()['countInBars'] == 1, studio()['countInBars'])
    check('...written to studio.xml at this first start', 'countInBars="1"' in settings(), settings())
    lr.stop()
    lr.start(wait_for_kit=False); time.sleep(2.0)
    check('...and read back: still 1', studio()['countInBars'] == 1, studio()['countInBars'])
    lr.stop()

    for saved, want in (('countInBars="0"', 0), ('countInBars="3"', 3), ('', 0)):
        print('== a band with a studio.xml: <Studio project="" %s/>' % saved)
        opened_with('<?xml version="1.0" encoding="UTF-8"?>\n\n<Studio project="" %s/>\n' % saved)
        check('count-in %d, as saved%s' % (want, '' if saved else ' (none named: 0, as before)'), studio()['countInBars'] == want, studio()['countInBars'])
        lr.stop()

    print('== bandTakeCount')
    lr.made_up_band()
    lr.start(wait_for_kit=False); time.sleep(3.0)
    for m in lr.get('/state')['members']:
        for r in m['rig']: lr.cmd(a='input', id=r['id'], ch=0, wait=0.1)   # (a real take needs an input)
    lr.studio('new', name='Takes %d' % (time.time() % 100000), wait=1.0)
    st = studio()
    check('a new song: 0', st['bandTakeCount'] == 0 and st['bandTakes'] == [], (st['bandTakeCount'], len(st['bandTakes'])))
    took = 0
    for tag in (1, 3):
        lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=tag, wait=1.2)
        if lr.get('/state')['band'].get('recordingBand') is not True:
            print('NOT CHECKED: no band take could start (%s)' % (lr.get('/state')['band'].get('result') or {}).get('message')); break
        check('while take %d is being recorded it is not counted yet' % (took + 1), studio()['bandTakeCount'] == took, studio()['bandTakeCount'])
        lr.cmd(a='bandStop', tag=tag + 1, wait=1.8); took += 1
        st = studio()
        check('after Stop: %d, as many as bandTakes lists' % took, st['bandTakeCount'] == took == len(st['bandTakes']), (st['bandTakeCount'], len(st['bandTakes'])))
    if took:
        lr.studio('removeBandTake', take=studio()['bandTakes'][0]['id'], wait=0.5); st = studio()
        check('a take removed: one fewer', st['bandTakeCount'] == took - 1 == len(st['bandTakes']), (st['bandTakeCount'], len(st['bandTakes'])))
finally:
    lr.stop()

print('%d failed' % len(failures))
sys.exit(1 if failures else 0)
