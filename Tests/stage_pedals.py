# The Stage's pedal calls on the three amp plugins (docs/stage-photoreal-plan.md 9.5, docs/plugin-pedals.md section 9;
# Source/PluginPedals.cpp): Engine::controlValue, beginControl, setControl, endControl, cancelControl, resetControl,
# canUndoControl, undoControl, pedalLamps and followPluginPedals, driven through a test copy's "pedal" command and
# read through its /pedals.
#   - every knob and switch of the three plugins (the 142 of plugin_pedals.py) is read, turned to each of its steps
#     or to its ends and middle, read back in the plugin's own words, and agrees with what a phone is given
#   - a gesture: held, saved once, undone as one; cancel; the plugin's default; a value rounded to the nearest step
#   - undo: named, taken back, and no longer offered once a phone has moved the control, once it has been undone,
#     or once its plugin has gone; one list with Stands at's moves
#   - the delays' Time knobs set the note while the delay is synced; Tone King's Time R is idle in Single; the bass
#     preamp's tone controls set its second EQ while EQ link and Distortion are both off
#   - lamps: every pedal in signal order, lit, off, and "on, but its whole row is off"; a change by another hand is
#     noticed by the app's own timer; switching a row changes no other parameter
#   - followPluginAmps still reads Nolly's head and Darkglass's preamp pedal
#   - a plugin that goes in the middle of a drag (changed for another, taken away, its player removed): the drag ends,
#     the rest of it does nothing, its gestures are gone from what can be undone, the copy lives. A scene of the same
#     plugin recalled in the middle of a drag does not unload it: the drag carries on
#   - a plugin that could not be loaded: nothing known, nothing turns, its board's lamps all "not known"
# A band of three is made from nothing (two guitars and a bass with no inputs: nothing is heard) and thrown away.
# Needs Archetype Nolly X, Tone King Imperial MKII X and Darkglass Ultimate installed (VST3).
# Run: python3 Tests/stage_pedals.py
#   --answers   also measures what the plugins do, for the questions of Design/03-stage.md R16 (prints; nothing more is
#               asserted): what the plugin makes of a typed value, the wah's treadle while auto-wah is on, the bass
#               preamp's Attack and Grunt positions and which of its two EQs is heard. A tone is put in place of one
#               player's input inside the copy; the copy's output stays muted, so nothing is heard in the room.
import lr, json, math, os, re, sys, time
from lr import *
import plugin_pedals as pp

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)

NOLLY, TONEKING, DARKGLASS = 'Archetype Nolly X', 'Tone King Imperial MKII X', 'Darkglass Ultimate'
TAG = [0]

def look(i):
    """everything the Stage's calls give for one instrument: {controls by name, lamps, undo, result of the last call}"""
    d = get('/pedals?id=%d' % i); d['by'] = {c['name']: c for c in d.get('controls', [])}; return d

def pedal(do, i, **c):
    """one of the Stage's pedal calls on instrument i; returns the look after it, with ['ok']"""
    TAG[0] += 1; cmd(a='pedal', do=do, id=i, tag=TAG[0], **c)
    for _ in range(100):
        d = look(i)
        if (d.get('result') or {}).get('tag') == TAG[0]: d['ok'] = d['result']['ok']; return d
        time.sleep(0.05)
    raise Exception('no answer to %s %r' % (do, c))

def turn(i, name, v, undo=''): return pedal('turn', i, name=name, v=v, undo=undo)
def near(a, b, by=2e-4): return abs(a - b) <= by

# every control doing its first job, none idle: the delays on their own time, both of Tone King's times live, one EQ on the bass preamp
NEUTRAL = {NOLLY: {'Delay-1 Sync': 0, 'Delay-2 Sync': 0}, TONEKING: {'Delay Sync': 0, 'Delay Stereo Mode': 1}, DARKGLASS: {'Delay Sync': 0, 'Preamp EQ Link': 1}}

# each plugin's pedals in signal order: (the pedal's own switch, the switch over its row, which row)
LAMPS = {
    NOLLY: [('Compressor Active', 'Active Pre FX Section', 'before'), ('Overdrive-1 Active', 'Active Pre FX Section', 'before'),
            ('Delay-1 Active', 'Active Pre FX Section', 'before'), ('Overdrive-2 Active', 'Active Pre FX Section', 'before'),
            ('Delay-2 Active', 'Active Post FX Section', 'after'), ('Reverb Active', 'Active Post FX Section', 'after')],
    TONEKING: [('Wah Section Active', '', 'none'), ('Compressor Active', 'Pre FX Section Active', 'before'),
               ('Overdrive 1 Active', 'Pre FX Section Active', 'before'), ('Overdrive 2 Active', 'Pre FX Section Active', 'before'),
               ('Chorus Active', 'Post FX Section Active', 'after'), ('Delay Active', 'Post FX Section Active', 'after'),
               ('Reverb Active', 'Post FX Section Active', 'after')],
    DARKGLASS: [('Compressor Active', 'Pre-FX Section Active', 'before'), ('Auto-Wah Active', 'Pre-FX Section Active', 'before'),
                ('Octaver Active', 'Pre-FX Section Active', 'before'), ('Fuzz Active', 'Pre-FX Section Active', 'before'),
                ('Preamp Distortion', 'Preamp Section Active', 'pedal'), ('Preamp Section Active', '', 'none'),
                ('Chorus Active', 'Post FX Section Active', 'after'), ('Delay Active', 'Post FX Section Active', 'after')],
}

# the Time knobs: (plugin, the knob's name, the note it sets instead, the Sync toggle, the Sync values at which it does)
TIMES = [(NOLLY, 'Delay-1 Time', 'Delay-1 SyncNote', 'Delay-1 Sync', [1.0]), (NOLLY, 'Delay-2 Time', 'Delay-2 Note', 'Delay-2 Sync', [0.5, 1.0]),
         (TONEKING, 'Delay Time L', 'Delay Sync Note L', 'Delay Sync', [0.5, 1.0]), (TONEKING, 'Delay Time R', 'Delay Sync Note R', 'Delay Sync', [0.5, 1.0]),
         (DARKGLASS, 'Delay Time', 'Delay Sync Note', 'Delay Sync', [0.5, 1.0])]
TONE = ['Bass', 'Low-Mids', 'High-Mids', 'Treble', 'Low-Mid Frequency', 'High-Mid Frequency']   # the bass preamp's tone controls: "Preamp X" and "Preamp Unlinked X"

def neutral(plugin, i):
    for name, v in NEUTRAL[plugin].items(): turn(i, name, v)

def every_control(plugin, i):
    """each of the plugin's pedal controls: read, turned to every step (a knob: its ends and middle) through the Stage's
    calls, read back in the plugin's words, and the same as a phone is told"""
    print(plugin + ': every knob and switch'); neutral(plugin, i)
    want = pp.MAP[plugin]; p = pp.Plugin(i); d = look(i)
    missing = [n for n in want if n not in d['by'] or not d['by'][n]['known']]
    check('all %d controls are known by name' % len(want), not missing, missing)
    wrong = [(n, d['by'][n]['steps']) for n, words in want.items() if n not in missing and d['by'][n]['steps'] != (len(words) if isinstance(words, list) else 0)]
    check('each has the number of positions written down (a knob none)', not wrong, wrong)
    wrong = [n for n in want if n not in missing and (d['by'][n]['parameter'] != n or d['by'][n]['second'] or d['by'][n]['idle'])]
    check('with the delays free and one EQ, each is its own parameter, none doing a second job, none idle', not wrong, wrong)
    wrong = []; turns = 0
    for name, words in want.items():
        if name in missing: continue
        before = d['by'][name]['value']
        steps = [(k / (len(words) - 1), w) for k, w in enumerate(words)] if isinstance(words, list) else [(0.0, words[0]), (1.0, words[2]), (0.5, words[1])]
        for v, word in steps:
            d = turn(i, name, v); c = d['by'][name]; turns += 1
            if not d['ok'] or not near(c['value'], v) or c['text'] != word: wrong.append((name, v, d['ok'], c['value'], c['text'])); continue
            pv, pt = p.read(name)   # (the phone's way)
            if not near(pv, v) or pt != word: wrong.append((name, v, 'phone', pv, pt))
        d = turn(i, name, before)
        if not near(d['by'][name]['value'], before, 0.03 if isinstance(words, list) else 2e-4): wrong.append((name, 'back to', before, d['by'][name]['value']))
    check('turned through the Stage\'s calls (%d turns), each reads back in the plugin\'s words, and a phone is told the same' % turns, not wrong, wrong[:12])

def gestures(i):
    print('a gesture (Tone King, Overdrive 1 Drive)')
    name = 'Overdrive 1 Drive'; turn(i, name, 0.5); start = look(i)['by'][name]['value']
    stamp = os.path.getmtime(lr.DATA + '/session.xml')
    d = pedal('set', i, name=name, v=0.9); check('setControl before beginControl does nothing', not d['ok'] and near(d['by'][name]['value'], start))
    d = pedal('end', i, name=name); check('endControl without a gesture does nothing', not d['ok'])
    d = pedal('begin', i, name=name, undo='Drive, this time'); check('beginControl takes hold of it', d['ok'] and d['by'][name]['held'])
    d = pedal('begin', i, name=name, undo='Drive, this time'); check('a second beginControl on it is the same gesture', d['ok'] and d['by'][name]['held'])
    for v in (0.55, 0.62, 0.71):
        d = pedal('set', i, name=name, v=v)
        check('setControl %.2f: reads %s' % (v, d['by'][name]['text']), d['ok'] and near(d['by'][name]['value'], v) and d['by'][name]['text'] == '%d %%' % round(v * 100))
    kept = d['undo']['kept']
    check('nothing is offered to undo while it is held (%d earlier gestures are kept)' % kept, not d['undo']['control'] and not d['undo']['stage'], d['undo'])
    u = pedal('undo', i); check('and undoControl then does nothing and forgets nothing', not u['ok'] and u['undo']['kept'] == kept and near(u['by'][name]['value'], 0.71) and u['by'][name]['held'])
    d = pedal('end', i, name=name); kept = d['undo']['kept']
    check('endControl lets go; the gesture is one thing to undo, by the name it was given', d['ok'] and not d['by'][name]['held'] and d['undo']['control'] and d['undo']['controlName'] == 'Undo Drive, this time', d['undo'])
    d = pedal('set', i, name=name, v=0.2); check('after its end, setControl does nothing', not d['ok'] and near(d['by'][name]['value'], 0.71))
    wrote = False
    for _ in range(80):   # (the band is saved a few seconds after a change)
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > stamp: wrote = True; break
    check('the band is saved after the gesture', wrote)
    d = pedal('undo', i); check('undoControl puts it back where the gesture began (%s)' % d['by'][name]['text'], d['ok'] and near(d['by'][name]['value'], start))
    check('and it is no longer offered: one fewer is kept, and what is offered now is an earlier gesture', d['undo']['controlName'] != 'Undo Drive, this time' and d['undo']['kept'] == kept - 1, d['undo'])

    print('cancel, a press that moves nothing, steps and the default')
    kept = look(i)['undo']['kept']
    pedal('begin', i, name=name); pedal('set', i, name=name, v=0.05); d = pedal('cancel', i, name=name)
    check('cancelControl puts back what the gesture began with and leaves nothing to undo', d['ok'] and near(d['by'][name]['value'], start) and not d['by'][name]['held'] and d['undo']['kept'] == kept, (d['by'][name]['value'], d['undo']))
    pedal('begin', i, name=name); d = pedal('end', i, name=name)
    check('a gesture that moved nothing leaves nothing to undo', d['ok'] and d['undo']['kept'] == kept)
    d = turn(i, name, 1.7); check('a value past the end is the end', d['ok'] and near(d['by'][name]['value'], 1.0)); pedal('undo', i)
    d = turn(i, 'Delay Sync', 0.4); check('a three-position switch asked for 0.4 goes to its middle (%s)' % d['by']['Delay Sync']['text'], near(d['by']['Delay Sync']['value'], 0.5) and d['by']['Delay Sync']['text'] == 'DAW')
    d = turn(i, 'Delay Sync Note L', 0.33); c = d['by']['Delay Sync Note L']
    check('a note asked for 0.33 goes to the nearest of its 21 (%s)' % c['text'], near(c['value'], 0.35) and c['text'] == pp.NOTES[7])
    turn(i, 'Delay Sync', 0.0)
    turn(i, name, 0.83); c = look(i)['by'][name]
    check('the plugin gives a default (%s, %s)' % (c['default'], c['defaultText']), near(c['default'], 0.5) and c['defaultText'] == '50 %')
    d = pedal('reset', i, name=name, undo='Drive'); c = d['by'][name]
    check('resetControl goes to it as one gesture, which can be undone', d['ok'] and near(c['value'], c['default']) and c['text'] == c['defaultText'] and d['undo']['controlName'] == 'Undo Drive')
    d = pedal('undo', i); check('...and undone, it is back at 83 %', d['ok'] and d['by'][name]['text'] == '83 %')
    c = look(i)['by']['Compressor Speed']; check('a switch has a default too (%s)' % c['defaultText'], c['defaultText'] in ('Slow', 'Fast') and c['default'] in (0, 1))
    turn(i, name, start)

    print('a name the plugin has not got')
    pedal('watch', i, names=['No Such Knob'])
    d = look(i); check('it reads as not known', 'No Such Knob' in d['by'] and not d['by']['No Such Knob']['known'])
    d = pedal('begin', i, name='No Such Knob'); check('and cannot be taken hold of', not d['ok'] and not d['by']['No Such Knob']['held'])
    d = pedal('reset', i, name='No Such Knob'); check('nor reset', not d['ok'])
    pedal('watch', i, names=[])

def undo_rules(ids):
    print('undo: only the last thing, and only while the control still reads what the gesture left')
    i = ids[TONEKING]; p = pp.Plugin(i); a, b = 'Overdrive 1 Level', 'Overdrive 2 Level'
    turn(i, a, 0.5); turn(i, b, 0.5)
    turn(i, a, 0.3, undo='Level'); d = turn(i, b, 0.8, undo='Overdrive 2 level')
    check('the later of two gestures is the one offered', d['undo']['control'] and d['undo']['controlName'] == 'Undo Overdrive 2 level')
    p.set(b, 0.81); time.sleep(0.3); d = look(i)
    check('a phone moves that knob: the undo is no longer offered, nor the one before it', not d['undo']['control'] and d['undo']['controlName'] == '' and not d['undo']['stage'])
    p.set(b, 0.8); time.sleep(0.3); d = look(i)
    check('the phone puts it back exactly: it is offered again', d['undo']['control'])
    p.set(b, 0.6); time.sleep(0.3); kept = look(i)['undo']['kept']
    d = pedal('undo', i); check('undoing what can no longer be undone changes nothing and forgets it', not d['ok'] and near(d['by'][b]['value'], 0.6) and d['undo']['kept'] == kept - 1)
    check('then the gesture before it is offered', d['undo']['control'] and d['undo']['controlName'] == 'Undo Level')
    d = pedal('undo', i); check('and taken back', d['ok'] and near(d['by'][a]['value'], 0.5))
    d = turn(i, 'Overdrive 1 Active', 1.0, undo='Overdrive 1 on/off'); was = d['by']['Overdrive 1 Active']['text']
    d2 = pedal('undo', i); check('a footswitch press is undone the same way (%s, then %s)' % (was, d2['by']['Overdrive 1 Active']['text']), d['undo']['controlName'] == 'Undo Overdrive 1 on/off' and was == 'On' and d2['ok'] and d2['by']['Overdrive 1 Active']['text'] == 'Off')
    d = turn(i, a, 0.4); check('with no name given, Undo is called by the parameter\'s own', d['undo']['controlName'] == 'Undo ' + a); pedal('undo', i)
    turn(i, b, 0.5)

    print('one list with Stands at\'s moves')
    was = look(i)['station']; moved = None
    for station in ('r4', 'r3', 'l3', 'r2', 'l1', 'l2'):
        if station != was and pedal('move', i, station=station)['ok']: moved = station; break
    d = look(i); check('the player was moved to another place (%s to %s), and Undo offers the move' % (was, moved), moved is not None and d['station'] == moved and d['undo']['move'] and d['undo']['stageName'].startswith('Undo move') and not d['undo']['control'], d['undo'])
    d = turn(i, a, 0.25, undo='Level')
    check('a knob turned after it: Undo offers the knob, not the move', d['undo']['control'] and d['undo']['stageName'] == 'Undo Level' and not d['undo']['move'], d['undo'])
    d = pedal('undoStage', i); check('undone: the knob is back, the player has not moved', d['ok'] and near(d['by'][a]['value'], 0.5) and d['station'] == moved)
    check('now Undo offers the move', d['undo']['move'] and d['undo']['stageName'].startswith('Undo move') and not d['undo']['control'])
    turn(i, a, 0.25, undo='Level'); p.set(a, 0.9); time.sleep(0.3); d = look(i)
    check('a knob turned and then moved by a phone: nothing is offered, the move under it neither', not d['undo']['stage'] and not d['undo']['move'] and not d['undo']['control'], d['undo'])
    d = pedal('undoStage', i); check('one Undo forgets that gesture and moves nobody', not d['ok'] and d['station'] == moved and near(d['by'][a]['value'], 0.9))
    d = pedal('undoStage', i); check('the next puts the player back (%s)' % d['station'], d['ok'] and d['station'] == was)
    turn(i, a, 0.5)

def second_jobs(ids):
    print('the Time knobs: the time, or the note while the delay is synced')
    for plugin, time_name, note_name, sync, synced in TIMES:
        i = ids[plugin]; p = pp.Plugin(i); neutral(plugin, i)
        turn(i, time_name, 0.25); turn(i, note_name, 0.5)
        c = look(i)['by'][time_name]
        ok = c['parameter'] == time_name and not c['second'] and c['steps'] == 0 and near(c['value'], 0.25)
        for v in synced:
            d = turn(i, sync, v); c = d['by'][time_name]; word = d['by'][sync]['text']
            ok = ok and c['second'] and c['parameter'] == note_name and c['steps'] == 21 and near(c['value'], 0.5) and c['text'] == '1/8'
            d = turn(i, time_name, 0.61); c = d['by'][time_name]   # (0.61 of the way is the 13th note of 21)
            ok = ok and d['ok'] and near(c['value'], 0.6) and c['text'] == '1/8D' and near(d['by'][note_name]['value'], 0.6)
            ok = ok and near(p.read(time_name)[0], 0.25) and p.read(note_name)[1] == '1/8D'   # (the phone's way: the time itself has not moved)
            ok = ok and d['undo']['control']; d = pedal('undo', i); ok = ok and d['ok'] and near(d['by'][note_name]['value'], 0.5)
            if not ok: print('        at %s %s: %s' % (sync, word, c)); break
        d = turn(i, sync, 0.0); c = d['by'][time_name]
        ok = ok and not c['second'] and c['parameter'] == time_name and near(c['value'], 0.25)
        d = turn(i, time_name, 0.4); ok = ok and near(p.read(time_name)[0], 0.4) and near(p.read(note_name)[0], 0.5)
        check('%s, %s: the time while %s is at its lowest, %s otherwise; the other is left alone' % (plugin, time_name, sync, note_name), ok)

    print('Tone King\'s Time R while Stereo mode reads Single')
    i = ids[TONEKING]; neutral(TONEKING, i)
    d = turn(i, 'Delay Stereo Mode', 0.0); c = d['by']['Delay Time R']; before = c['value']
    check('it is idle (and still reads %s)' % c['text'], c['known'] and c['idle'] and d['by']['Delay Stereo Mode']['text'] == 'Single')
    d = pedal('begin', i, name='Delay Time R'); check('and cannot be taken hold of', not d['ok'] and not d['by']['Delay Time R']['held'])
    d = turn(i, 'Delay Time R', 0.9); check('nor turned', not d['ok'] and near(d['by']['Delay Time R']['value'], before))
    check('Time L is not idle', not d['by']['Delay Time L']['idle'])
    d = turn(i, 'Delay Stereo Mode', 1.0); check('in Dual it is live again', not d['by']['Delay Time R']['idle'] and turn(i, 'Delay Time R', before)['ok'])

    print('the bass preamp\'s tone controls and its second EQ')
    i = ids[DARKGLASS]; p = pp.Plugin(i); neutral(DARKGLASS, i)
    for stem, v in (('Preamp ', 0.5), ('Preamp Unlinked ', 0.5)):
        for t in TONE: turn(i, stem + t, v)
    for link, dist, second in ((1, 1, False), (1, 0, False), (0, 1, False), (0, 0, True)):
        turn(i, 'Preamp EQ Link', link); d = turn(i, 'Preamp Distortion', dist); ok = True; bad = []
        for k, t in enumerate(TONE):
            face, other = 'Preamp ' + t, 'Preamp Unlinked ' + t; c = d['by'][face]; target = 0.0 if k % 2 else 1.0
            ok1 = c['second'] == second and c['parameter'] == (other if second else face)
            d = turn(i, face, target)
            moved, stayed = (other, face) if second else (face, other)
            ok1 = ok1 and d['ok'] and near(p.read(moved)[0], target) and near(p.read(stayed)[0], 0.5)
            d = pedal('undo', i); ok1 = ok1 and d['ok'] and near(p.read(moved)[0], 0.5)
            if not ok1: bad.append((face, c['parameter'], c['second'], p.read(face)[0], p.read(other)[0]))
            ok = ok and ok1
        check('EQ link %s, Distortion %s: the six tone controls set %s' % ('on' if link else 'off', 'on' if dist else 'off', 'the second EQ ("Unlinked")' if second else 'the first'), ok, bad)
    turn(i, 'Preamp EQ Link', 1); turn(i, 'Preamp Distortion', 1)

def lamps(ids):
    for plugin, i in ids.items():
        print(plugin + ': lamps'); p = pp.Plugin(i); want = LAMPS[plugin]
        d = look(i); got = [(l['parameter'], l['rowParameter'], l['row']) for l in d['lamps']]
        check('its pedals in signal order, each with its row\'s switch', got == want, got)
        check('all known', all(l['known'] for l in d['lamps']))
        rows = sorted({r for _, r, _ in want if r}); bad = []   # (on the bass preamp one footswitch stands over the other: it is a pedal's switch and a row's)
        for name, row, kind in want:
            if name not in rows: turn(i, name, 0)
        for row in rows: turn(i, row, 1)
        d = look(i); check('every pedal off and every row on: no pedal\'s lamp is lit, none "on, not heard"', not any((l['lit'] or l['notHeard'] or l['on']) != (l['parameter'] in rows) for l in d['lamps']), d['lamps'])
        for name, row, kind in want:
            if name in rows:   # the preamp's own switch: its lamp alone
                d = turn(i, name, 0); l = next(x for x in d['lamps'] if x['parameter'] == name)
                if l['on'] or l['lit'] or l['notHeard']: bad.append((name, 'off', l))
                d = turn(i, name, 1); l = next(x for x in d['lamps'] if x['parameter'] == name)
                if not l['lit']: bad.append((name, 'on', l))
                continue
            d = turn(i, name, 1); l = next(x for x in d['lamps'] if x['parameter'] == name)
            if not (l['on'] and l['lit'] and not l['notHeard'] and l['rowOn']): bad.append((name, 'on', l))
            others = [x['parameter'] for x in d['lamps'] if x['parameter'] != name and x['parameter'] not in rows and x['lit']]
            if others: bad.append((name, 'also lit', others))
            if row:
                d = turn(i, row, 0); l = next(x for x in d['lamps'] if x['parameter'] == name)
                if not (l['on'] and not l['lit'] and l['notHeard'] and not l['rowOn']): bad.append((name, 'row off', l))
                d = turn(i, row, 1)
            d = turn(i, name, 0); l = next(x for x in d['lamps'] if x['parameter'] == name)
            if l['on'] or l['lit'] or l['notHeard']: bad.append((name, 'off', l))
        check('each pedal: lit when it and its row are on; "on, not heard" with its row off; dark when off; no other lamp follows', not bad, bad)
        one = pedal('lamp', i, name=want[1][0])['result']['lamp']
        check('one lamp asked for by its switch\'s name says the same', one['parameter'] == want[1][0] and one['rowParameter'] == want[1][1] and one['known'] and not one['lit'])

        # another hand: a phone presses a footswitch, then its row's switch. The app's own timer has to notice.
        time.sleep(0.6); n0 = look(i)['lampChanges']
        name, row, _ = want[1]
        p.set(name, 1.0); time.sleep(0.8); d = look(i)
        check('a phone switches a pedal on: the lamp is lit, and the app noticed by itself, once', next(x for x in d['lamps'] if x['parameter'] == name)['lit'] and d['lampChanges'] == n0 + 1, d['lampChanges'] - n0)
        p.set(row, 0.0); time.sleep(0.8); d = look(i)
        check('a phone switches its row off: "on, not heard", noticed once', next(x for x in d['lamps'] if x['parameter'] == name)['notHeard'] and d['lampChanges'] == n0 + 2, d['lampChanges'] - n0)
        turn(i, row, 1); turn(i, name, 0); time.sleep(0.8); d = look(i)
        check('switched from the Stage: no second notice follows the gesture\'s own', d['lampChanges'] == n0 + 2, d['lampChanges'] - n0)

        # R16, question 1: does switching a row do anything else?
        names = [q['name'] for q in p.params]; changed = []
        for sw in rows:
            for target in (0.0, 1.0):
                before = get('/values?id=%d' % i)['v']; turn(i, sw, target); time.sleep(0.4); after = get('/values?id=%d' % i)['v']
                changed += [(sw, target, names[k]) for k in range(len(names)) if abs(before[k] - after[k]) > 1e-4 and names[k] != sw]
        check('switching a row off and on changes no other of the plugin\'s %d parameters' % len(names), not changed, changed)

def amps(ids):
    print('followPluginAmps still follows')
    i = ids[NOLLY]; p = pp.Plugin(i); was = p.read('Amp Type')[0]; seen = []
    for v in (0.0, 1.0, 1 / 3):
        p.set('Amp Type', v); time.sleep(0.2); seen.append(pedal('follow', i)['amp']['nollyHead'])
    check('Nolly\'s head follows the plugin\'s Amp Type (%s)' % seen, seen == [0, 3, 1]); p.set('Amp Type', was)
    i = ids[DARKGLASS]; p = pp.Plugin(i); seen = []
    for v in (1.0, 0.0):
        p.set('Preamp Model', v); time.sleep(0.2); seen.append(pedal('follow', i)['amp']['darkglassPedal'])
    check('Darkglass\'s preamp pedal follows Preamp Model (%s)' % seen, seen == [1, 0])

def wait_loaded(ids, seconds=90):
    for _ in range(seconds * 2):
        time.sleep(0.5)
        now = {r['id']: r for r in pp.rigs()}
        if all(i in now and (now[i].get('plugin') or '') == plugin and not now[i].get('loading') for plugin, i in ids.items()): return True
    return False

def mid_drag(ids):
    print('a scene of the same plugin recalled in the middle of a drag (the plugin stays loaded and is handed the scene\'s settings)')
    # (waits: what a plugin gives as its settings is some tenths of a second behind a knob, and a scene is kept and compared by those)
    i = ids[TONEKING]; name, other = 'Overdrive 1 Drive', 'Overdrive 2 Drive'
    turn(i, name, 0.5); turn(i, other, 0.4); time.sleep(2.0)
    cmd(a='scene', n=-1, wait=1.0)
    turn(i, other, 0.7, undo='Other drive')
    pedal('begin', i, name=name, undo='Drive, mid-scene'); d = pedal('set', i, name=name, v=0.9); time.sleep(2.0)
    check('a drag is under way', d['ok'] and d['by'][name]['held'] and near(d['by'][name]['value'], 0.9))
    cmd(a='scene', n=0, wait=1.0); d = look(i)
    check('the scene is recalled: the plugin was not unloaded, the knob is still held, and both knobs read the scene\'s (%s, %s)' % (d['by'][name]['text'], d['by'][other]['text']),
          d['loaded'] and not d['loading'] and d['by'][name]['held'] and near(d['by'][name]['value'], 0.5) and near(d['by'][other]['value'], 0.4))
    d = pedal('set', i, name=name, v=0.95); check('the drag carries on: the hand\'s next movement stays', d['ok'] and d['by'][name]['held'] and near(d['by'][name]['value'], 0.95))
    d = pedal('end', i, name=name); check('and ends as ever', d['ok'] and not d['by'][name]['held'] and d['undo']['controlName'] == 'Undo Drive, mid-scene')
    d = pedal('undo', i); check('undone, it is where the drag began (%s)' % d['by'][name]['text'], d['ok'] and near(d['by'][name]['value'], 0.5))
    check('the gesture before the scene is not offered: the scene moved that knob', not d['undo']['control'] and d['undo']['controlName'] != 'Undo Other drive', d['undo'])
    pedal('undo', i)   # (forgets it)

    print('the plugin goes in the middle of a drag')
    # the plugin changed for another
    i = ids[NOLLY]; name = 'Overdrive-1 Drive'
    turn(i, name, 0.3, undo='Nolly drive'); kept = look(i)['undo']['kept']
    pedal('begin', i, name=name, undo='Nolly drive'); d = pedal('set', i, name=name, v=0.8)
    check('a drag is under way on Nolly, whose last gesture is offered once the drag ends', d['ok'] and d['by'][name]['held'] and kept >= 1)
    cmd(a='plugin', id=i, name=TONEKING)
    d = pedal('set', i, name=name, v=0.85)
    check('the plugin is changed for another: the next setControl of the drag does nothing', not d['ok'])
    check('nothing is held, and that plugin\'s gestures are gone from what can be undone', not any(c['held'] for c in d['controls']) and d['undo']['kept'] == kept - 1 and d['undo']['controlName'] != 'Undo Nolly drive', d['undo'])
    if d['loading'] or not d['loaded']:
        check('while the new one loads nothing is known, and its board\'s lamps are there but not known', not any(c['known'] for c in d['controls']) and len(d['lamps']) == len(LAMPS[TONEKING]) and not any(l['known'] or l['lit'] for l in d['lamps']), (len(d['controls']), d['lamps'][:1]))
        b = pedal('begin', i, name='Overdrive 1 Drive'); check('and nothing can be taken hold of until it has loaded', not b['ok'] or b['loaded'])
        if b['ok']: pedal('cancel', i, name='Overdrive 1 Drive')   # (it loaded between the two looks)
    else: print('        (the new plugin was loaded before the next look: "loading" was not seen)')
    e = pedal('end', i, name=name); check('endControl for the drag does nothing either', not e['ok'])
    check('the new plugin loads', wait_loaded({TONEKING: i}))
    cmd(a='input', id=i, ch=-1, wait=0.2)   # (a plugin chosen by a person starts on the first input)
    d = look(i); check('its own controls are known, the old plugin\'s are not', d['by'].get('Overdrive 1 Drive', {}).get('known') and name not in d['by'])
    check('its lamps are Tone King\'s', [l['parameter'] for l in d['lamps']] == [x[0] for x in LAMPS[TONEKING]] and all(l['known'] for l in d['lamps']))
    d = pedal('begin', i, name=name); check('the old name cannot be taken hold of', not d['ok'])
    d = turn(i, 'Overdrive 1 Drive', 0.6, undo='New drive'); check('the new plugin\'s knob turns, and that can be undone', d['ok'] and d['undo']['controlName'] == 'Undo New drive'); pedal('undo', i)

    # the plugin taken away
    i = ids[TONEKING]; name = 'Overdrive 1 Drive'
    pedal('begin', i, name=name); pedal('set', i, name=name, v=0.8)
    cmd(a='plugin', id=i, name='')
    d = pedal('set', i, name=name, v=0.85); e = pedal('end', i, name=name)
    check('the plugin is taken away: the rest of the drag does nothing, nothing is known, there is no board', not d['ok'] and not e['ok'] and not e['loaded'] and not e['controls'] and not e['lamps'], (e['controls'], e['lamps']))
    cmd(a='plugin', id=i, name=TONEKING); check('put back, it loads', wait_loaded({TONEKING: i})); cmd(a='input', id=i, ch=-1, wait=0.2)

    # the player removed
    i = ids[DARKGLASS]; name = 'Fuzz Gain'
    turn(i, name, 0.2, undo='Bass fuzz'); kept = look(i)['undo']['kept']
    pedal('begin', i, name=name); pedal('set', i, name=name, v=0.7)
    cmd(a='removeMember', owner=i)
    d = pedal('set', i, name=name, v=0.75); e = pedal('end', i, name=name)
    check('the player is removed: the rest of the drag does nothing, and their gestures are gone', not d['ok'] and not e['ok'] and not e['there'] and e['undo']['kept'] <= kept - 1 and e['undo']['controlName'] != 'Undo Bass fuzz', e['undo'])
    for _ in range(20):
        state = get('/state')
        if len(state['members']) == 2: break
        time.sleep(0.25)
    check('the copy is still running, with two players', len(state['members']) == 2, len(state['members']))

def failed_plugin(ids):
    print('a plugin that could not be loaded')
    import xml.etree.ElementTree as ET
    i = ids[TONEKING]
    cmd(a='volume', id=i, db=-3.0); cmd(a='volume', id=i, db=0.0)
    def band(): return ET.fromstring(session_text()).findall('Member')   # (the players themselves: a scene's are deeper)
    for _ in range(80):   # until the band of two is written
        time.sleep(0.5)
        try:
            if len(band()) == 2 and all(m.find('PLUGIN') is not None for m in band()): break
        except ET.ParseError: pass
    stop(); time.sleep(0.5)
    tree = ET.ElementTree(ET.fromstring(session_text())); players = tree.getroot().findall('Member')
    check('the band of two was saved, each with Tone King', len(players) == 2 and all(m.find('PLUGIN') is not None and 'Tone King' in m.find('PLUGIN').get('name') for m in players), [m.get('id') for m in players])
    if len(players) != 2: return
    # one player's plugin file is not where the band says it is
    players[0].find('PLUGIN').set('file', lr.WORK + '/Not Here.vst3')
    tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
    start(wait_for_kit=False)
    rig = {}
    for _ in range(120):
        time.sleep(0.5)
        try: rig = {r['id']: r for r in pp.rigs()}
        except Exception: continue
        if len(rig) == 2 and all(not r.get('loading') for r in rig.values()): break
    bad = [k for k, r in rig.items() if r.get('error')]; good = [k for k, r in rig.items() if not r.get('error')]
    check('one of the two could not be loaded (%s), the other is loaded' % [rig[k].get('error') for k in bad], len(bad) == 1 and len(good) == 1, rig)
    if len(bad) != 1 or len(good) != 1: return
    b, g = bad[0], good[0]
    d = pedal('undo', g); check('in a copy just started there is nothing to undo, and undoControl does nothing', not d['ok'] and not d['undo']['control'] and not d['undo']['stage'] and d['undo']['kept'] == 0, d['undo'])
    pedal('watch', b, names=['Overdrive 1 Drive', 'Compressor Active', 'Pre FX Section Active'])
    d = look(b)
    check('its controls read as not known', len(d['controls']) == 3 and not any(c['known'] for c in d['controls']), d['controls'])
    check('its board\'s lamps are all there, none known, none lit', [l['parameter'] for l in d['lamps']] == [x[0] for x in LAMPS[TONEKING]] and not any(l['known'] or l['lit'] or l['notHeard'] for l in d['lamps']))
    d = pedal('begin', b, name='Overdrive 1 Drive'); e = turn(b, 'Compressor Active', 1.0); f = pedal('reset', b, name='Overdrive 1 Drive')
    check('nothing can be taken hold of, turned or reset, and nothing is left to undo', not d['ok'] and not e['ok'] and not f['ok'] and not any(c['held'] for c in f['controls']) and f['undo']['kept'] == 0)
    d = pedal('follow', b); check('following it does no harm', d['ok'])
    pedal('watch', b, names=[])
    d = turn(g, 'Overdrive 1 Drive', 0.37, undo='Drive')
    check('the other player\'s pedals work as ever (%s)' % d['by']['Overdrive 1 Drive']['text'], d['ok'] and d['by']['Overdrive 1 Drive']['text'] == '37 %' and d['undo']['controlName'] == 'Undo Drive')

# ---- what the plugins do, measured (for Design/03-stage.md R16's questions). Nothing here is asserted beyond what is printed.
def heard(seconds=1.0, frequency=None):
    """what the Main mix carries now, the copy's output muted as ever: (rms, the level at `frequency`), of the left side"""
    f = lr.WORK + '/pedal.wav'
    if os.path.exists(f): os.remove(f)
    lr.studio('capture', always=True, seconds=seconds + 1.0); time.sleep(seconds + 0.3); lr.studio('capture', file=f, wait=0.5)
    try: x = list(lr.readwav(f)[0])
    except Exception: return (0.0, 0.0)
    x = x[len(x) // 4:]   # (after the change has settled)
    if not x: return (0.0, 0.0)
    rms = math.sqrt(sum(v * v for v in x) / len(x)); at = 0.0
    if frequency:
        w = 2 * math.pi * frequency / lr.SR
        s = sum(v * math.sin(w * n) for n, v in enumerate(x)); c = sum(v * math.cos(w * n) for n, v in enumerate(x))
        at = 2 * math.sqrt(s * s + c * c) / len(x)
    return (rms, at)
def db(x): return 20 * math.log10(x + 1e-12)

def answers(ids):
    print('\n==== measured, for the questions (nothing below is asserted)')
    tk, dg = ids[TONEKING], ids[DARKGLASS]

    print('-- what the plugin makes of a typed value (getValueForText)')
    for i, name, texts in ((tk, 'Overdrive 1 Drive', ['75 %', '75', '0.75', 'loud']), (tk, 'Delay Time L', ['250 ms', '250', '0.25 s']), (tk, 'Delay Sync Note L', ['1/8D', '1/8 D']),
                           (tk, 'Compressor Speed', ['Fast', 'fast', '1']), (tk, 'Reverb High Cut', ['2.94 kHz', '2940 Hz', '2940']), (dg, 'Auto-Wah Sensitivity', ['+36.0 dB', '36', '36 dB']),
                           (dg, 'Chorus Rate', ['1.44 Hz', '1.44']), (ids[NOLLY], 'Reverb Decay', ['4.75s', '4.75', '4.75 s']), (ids[NOLLY], 'Delay-2 Tempo', ['140.0 BPM', '140'])):
        for text in texts:
            r = pedal('textValue', i, name=name, text=text)['result']
            print('   %-22s "%s" -> %s, which reads %s' % (name, text, ('%.4f' % r['value']) if r.get('ok') else 'refused', r.get('reads')))

    print('-- Tone King: the wah\'s treadle while auto-wah is on (a 220 Hz tone in place of the input, swelling and falling)')
    for m in get('/state')['members']:
        for r in m['rig']: cmd(a='mute', id=r['id'], on=r['id'] != tk)
    turn(tk, 'Wah Section Active', 1); turn(tk, 'Wah Position', 0.3)
    for auto in (0, 1):
        turn(tk, 'Auto-Wah Active', auto); seen = set(); levels = []
        for level in (0.0, 0.02, 0.3, 0.02, 0.3, 0.0):
            lr.studio('signal', member=tk, mode='sine', level=level, frequency=220, period=1, delay=0, wait=0.5)
            seen.add(look(tk)['by']['Wah Position']['text']); levels.append(db(heard(0.4)[0]))
        print('   auto-wah %s: Wah Position read %s throughout; the output went %s dB' % ('on' if auto else 'off', sorted(seen), ' '.join('%.0f' % l for l in levels)))
    # is the treadle still in charge of anything while auto-wah is on?
    lr.studio('signal', member=tk, mode='sine', level=0.1, frequency=880, period=1, delay=0, wait=0.4)
    for auto in (0, 1):
        turn(tk, 'Auto-Wah Active', auto); out = []
        for pos in (0.0, 0.5, 1.0):
            turn(tk, 'Wah Position', pos); time.sleep(0.3); out.append(db(heard(0.6, 880)[1]))
        print('   auto-wah %s: an 880 Hz tone comes out at %s dB with the treadle at 0, 50 and 100 %%' % ('on' if auto else 'off', ' '.join('%.1f' % o for o in out)))
    turn(tk, 'Auto-Wah Active', 0); turn(tk, 'Wah Section Active', 0)
    lr.studio('signal', member=tk, mode='off', period=1, delay=0, wait=0.2)

    print('-- Darkglass: the preamp alone (other pedals, cab and EQ off), a tone in place of the input')
    for m in get('/state')['members']:
        for r in m['rig']: cmd(a='mute', id=r['id'], on=r['id'] != dg)
    neutral(DARKGLASS, dg)
    for name, v in (('Pre-FX Section Active', 0), ('Post FX Section Active', 0), ('Cab Section Active', 0), ('EQ Section Active', 0), ('Preamp Section Active', 1),
                    ('Preamp Distortion', 1), ('Preamp EQ Link', 1), ('Preamp Drive', 0.3), ('Preamp Blend', 1.0), ('Preamp Level', 0.5), ('Preamp Master', 0.5),
                    ('Preamp Attack', 1.0), ('Preamp Grunt', 0.0)) + tuple(('Preamp ' + t, 0.5) for t in TONE) + tuple(('Preamp Unlinked ' + t, 0.5) for t in TONE):
        if not turn(dg, name, v)['ok']: print('   (could not set %s)' % name)
    def tone(f, level=0.02): lr.studio('signal', member=dg, mode='sine', level=level, frequency=f, period=1, delay=0, wait=0.4)
    for toggle, rest in (('Preamp Attack', 1.0), ('Preamp Grunt', 0.0)):
        for f in (80, 250, 1000, 3000, 6000):
            tone(f); row = []
            for v in (0.0, 0.5, 1.0):
                d = turn(dg, toggle, v); time.sleep(0.3); rms, at = heard(0.6, f); row.append('%s %6.1f dB (all %6.1f)' % (d['by'][toggle]['text'], db(at), db(rms)))
            print('   %-14s %5d Hz in: %s' % (toggle, f, ' | '.join(row)))
        turn(dg, toggle, rest)

    print('-- Darkglass: which of the two EQs is heard (a 60 Hz tone; Bass of each set turned from 0 to 100 %, the other left at 50 %)')
    tone(60)
    for link, dist in ((1, 1), (1, 0), (0, 1), (0, 0)):
        turn(dg, 'Preamp EQ Link', link); turn(dg, 'Preamp Distortion', dist); row = []
        for which in ('Preamp Bass', 'Preamp Unlinked Bass'):
            p = pp.Plugin(dg); out = []
            for v in (0.0, 1.0):
                p.set(which, v); time.sleep(0.4); out.append(db(heard(0.6, 60)[1]))
            p.set(which, 0.5); row.append('%s moves the tone by %+.1f dB' % (which, out[1] - out[0]))
        face = look(dg)['by']['Preamp Bass']
        print('   EQ link %-3s Distortion %-3s: %s | the Stage\'s Bass knob is %s' % ('on' if link else 'off', 'on' if dist else 'off', '; '.join(row), face['parameter']))
    tone(60, 0.0); lr.studio('signal', member=dg, mode='off', period=1, delay=0, wait=0.2)

def recorded(steps, seconds):
    """the Main mix (left side) while the made-up signal is stepped: steps = [(a function to call, seconds to wait after it)...]"""
    f = lr.WORK + '/pedal.wav'
    if os.path.exists(f): os.remove(f)
    lr.studio('capture', always=True, seconds=seconds + 1.5, wait=0.3)
    for act, wait in steps: act(); time.sleep(wait)
    lr.studio('capture', file=f, wait=0.6)
    try: return list(lr.readwav(f)[0])
    except Exception: return []

def envelope(x, ms=4.0):
    """the highest sample of each `ms` of x"""
    n = max(1, int(lr.SR * ms / 1000.0))
    return [max(abs(v) for v in x[k:k + n]) for k in range(0, len(x) - n, n)], ms

def only(plugin, i, keep):
    """every row and pedal of this plugin off but the parameters named in `keep` (set to 1); the names that could not be set"""
    names = [q['name'] for q in pp.Plugin(i).params]; missed = []
    for name in names:
        if name.endswith(' Active') or name.startswith('Active ') or name.endswith('Section Active'):
            if not turn(i, name, 1 if name in keep else 0)['ok']: missed.append(name)
    return missed

def solo(i):
    for m in get('/state')['members']:
        for r in m['rig']: cmd(a='mute', id=r['id'], on=r['id'] != i)

def stepped(i, name, wanted):
    """sets a stepped parameter to the position whose text is one of `wanted`; the text it then reads, or None"""
    c = look(i)['by'].get(name)
    if not c or not c.get('known') or c.get('steps', 0) < 2: return None
    for k in range(c['steps']):
        d = turn(i, name, k / (c['steps'] - 1.0)); text = d['by'][name]['text']
        if text in wanted: return text
    return None

def answers_more(ids):
    nolly, tk, dg = ids[NOLLY], ids[TONEKING], ids[DARKGLASS]
    def sine(i, f, level, wait=0.4): lr.studio('signal', member=i, mode='sine', level=level, frequency=f, period=1, delay=0, wait=wait)
    def off(i): lr.studio('signal', member=i, mode='off', period=1, delay=0, wait=0.2)

    print('-- Darkglass: which of the preamp\'s knobs are heard, Distortion on and off (the preamp alone, EQ link on; a 250 Hz tone; how far the output moves, in dB)')
    solo(dg); neutral(DARKGLASS, dg)
    for name, v in (('Pre-FX Section Active', 0), ('Post FX Section Active', 0), ('Cab Section Active', 0), ('EQ Section Active', 0), ('Preamp Section Active', 1), ('Preamp EQ Link', 1),
                    ('Preamp Drive', 0.5), ('Preamp Blend', 0.5), ('Preamp Level', 0.5), ('Preamp Master', 0.5), ('Preamp Attack', 1.0), ('Preamp Grunt', 0.0)) + tuple(('Preamp ' + t, 0.5) for t in TONE):
        turn(dg, name, v)
    sine(dg, 250, 0.05)
    rests = {'Preamp Master': 0.5, 'Preamp Blend': 0.5, 'Preamp Level': 0.5, 'Preamp Drive': 0.5, 'Preamp Bass': 0.5, 'Preamp Low-Mids': 0.5, 'Preamp Attack': 1.0, 'Preamp Grunt': 0.0}
    for dist in (1, 0):
        turn(dg, 'Preamp Distortion', dist); row = []
        for name, (a, b) in (('Preamp Master', (0.25, 0.75)), ('Preamp Blend', (0.0, 1.0)), ('Preamp Level', (0.25, 0.75)), ('Preamp Drive', (0.25, 0.75)), ('Preamp Low-Mids', (0.25, 0.75)),
                             ('Preamp Attack', (0.0, 0.5)), ('Preamp Grunt', (0.5, 1.0))):
            out = []
            for v in (a, b): turn(dg, name, v); time.sleep(0.3); out.append(db(heard(0.5, 250)[0]))
            turn(dg, name, rests[name]); row.append('%s %+.1f' % (name[7:], out[1] - out[0]))
        print('   Distortion %-3s: %s' % ('on' if dist else 'off', ', '.join(row)))
    turn(dg, 'Preamp Distortion', 1)
    for blend in (0.0, 1.0):
        turn(dg, 'Preamp Blend', blend); out = {}
        for name in ('Preamp Level', 'Preamp Master', 'Preamp Drive'):
            o = []
            for v in (0.25, 0.75): turn(dg, name, v); time.sleep(0.3); o.append(db(heard(0.5, 250)[0]))
            turn(dg, name, 0.5); out[name] = o[1] - o[0]
        print('   Distortion on, Blend at %s: %s' % (look(dg)['by']['Preamp Blend']['text'], ', '.join('%s %+.1f' % (k[7:], v) for k, v in out.items())))
    turn(dg, 'Preamp Blend', 0.5); off(dg)

    print('-- Tone, Treble and Bright: which way is brighter (the pedal alone where the plugin lets it be; a 3 kHz and a 150 Hz tone; output with the knob at 0, 50 and 100 %)')
    for plugin, i, name, keep, also in ((NOLLY, nolly, 'Overdrive-1 Tone', ['Active Pre FX Section', 'Overdrive-1 Active'], {}),
                                        (DARKGLASS, dg, 'Fuzz Tone', ['Pre-FX Section Active', 'Fuzz Active'], {'Fuzz Mix': 1.0}),
                                        (NOLLY, nolly, 'Delay-1 Tone', ['Active Pre FX Section', 'Delay-1 Active'], {'Delay-1 Mix': 1.0, 'Delay-1 Feedback': 0.0}),
                                        (DARKGLASS, dg, 'Delay Tone', ['Post FX Section Active', 'Delay Active'], {'Delay Mix': 1.0, 'Delay Feedback': 0.0})):
        solo(i); neutral(plugin, i); missed = only(plugin, i, keep)
        for k, v in also.items(): turn(i, k, v)
        row = []
        for f in (3000, 150):
            sine(i, f, 0.03); out = []
            for v in (0.0, 0.5, 1.0): turn(i, name, v); time.sleep(0.4); out.append(db(heard(0.6, f)[1]))
            row.append('%d Hz: %s dB' % (f, ' '.join('%.1f' % o for o in out)))
        turn(i, name, 0.5); off(i)
        print('   %-18s %-18s %s%s' % (plugin.split()[0], name, ' | '.join(row), ('   (could not switch off: %s)' % missed) if missed else ''))

    print('-- the compressors\' switches: a 1 kHz tone stepped from quiet to loud and back (the compressor alone where the plugin lets it be); the output\'s level, in dB, so long after each step')
    for plugin, i, name, keep, also in ((NOLLY, nolly, 'Compressor Attack', ['Active Pre FX Section', 'Compressor Active'], {'Compressor Compression': 1.0}),
                                        (TONEKING, tk, 'Compressor Speed', ['Pre FX Section Active', 'Compressor Active'], {'Compressor Compression': 1.0, 'Compressor Blend': 1.0}),
                                        (TONEKING, tk, 'Compressor Speed', ['Pre FX Section Active', 'Compressor Active'], {'Compressor Compression': 0.5, 'Compressor Blend': 1.0})):
        solo(i); neutral(plugin, i); only(plugin, i, keep)
        for k, v in also.items(): turn(i, k, v)
        for v in (0.0, 1.0):
            word = turn(i, name, v)['by'][name]['text']; sine(i, 1000, 0.004, 0.8)
            x = recorded([(lambda: sine(i, 1000, 0.25, 0.0), 1.0), (lambda: sine(i, 1000, 0.004, 0.0), 1.2)], 2.4)
            env, ms = envelope(x, 4.0)
            if not env or max(env) <= 0: print('   %s %s %s: nothing recorded' % (plugin.split()[0], name, word)); continue
            quiet = sorted(env[:int(200 / ms)])[len(env[:int(200 / ms)]) // 2]
            up = next((k for k, e in enumerate(env) if e > quiet * 4), None)
            if up is None: print('   %s %s %s: the step was not found' % (plugin.split()[0], name, word)); continue
            loud = env[up + int(700 / ms)]
            down = next((k for k in range(up + int(800 / ms), len(env)) if env[k] < loud * 0.5), None)
            def at(k0, t): k = k0 + int(t / ms); return ('%.1f' % db(env[k])) if k0 is not None and k < len(env) else '?'
            print('   %-9s %-17s %-7s (Compression %s) quiet %.1f | after the step up, at 4, 12, 40, 120, 400, 700 ms: %s | after the step down, at 12, 60, 200, 500, 900 ms: %s'
                  % (plugin.split()[0], name, word, look(i)['by']['Compressor Compression']['text'], db(quiet), ' '.join(at(up, t) for t in (4, 12, 40, 120, 400, 700)), ' '.join(at(down, t) for t in (12, 60, 200, 500, 900))))
        off(i)

    print('-- the echo and the band\'s tempo (Engine::setBpm, which the toolbar\'s Tap and its tempo box both call): a short 1 kHz burst, and how long after it the first echo starts')
    for plugin, i, keep, sync, note, also in ((NOLLY, nolly, ['Active Post FX Section', 'Delay-2 Active'], 'Delay-2 Sync', 'Delay-2 Note', {'Delay-2 Mix': 0.5, 'Delay-2 Feedback': 0.0}),
                                              (NOLLY, nolly, ['Active Pre FX Section', 'Delay-1 Active'], 'Delay-1 Sync', 'Delay-1 SyncNote', {'Delay-1 Mix': 0.5, 'Delay-1 Feedback': 0.0}),
                                              (TONEKING, tk, ['Post FX Section Active', 'Delay Active'], 'Delay Sync', 'Delay Sync Note L', {'Delay Mix': 0.5, 'Delay Feedback': 0.0, 'Delay Stereo Mode': 0.0}),
                                              (DARKGLASS, dg, ['Post FX Section Active', 'Delay Active'], 'Delay Sync', 'Delay Sync Note', {'Delay Mix': 0.5, 'Delay Feedback': 0.0})):
        solo(i); neutral(plugin, i); only(plugin, i, keep)
        for k, v in also.items(): turn(i, k, v)
        mode = stepped(i, sync, ('Daw', 'DAW', 'App', 'Note', 'NOTE', 'On')); quarter = stepped(i, note, ('1/4',))
        for rolling in (False, True):
            lr.studio('click', on=False); lr.studio('bandPlay', on=rolling, wait=0.5); row = []
            for bpm in (120, 80, 150):
                lr.studio('bandTempo', bpm=bpm, wait=0.6); sine(i, 1000, 0.0, 0.5)
                x = recorded([(lambda: sine(i, 1000, 0.2, 0.0), 0.06), (lambda: sine(i, 1000, 0.0, 0.0), 1.9)], 2.2)
                env, ms = envelope(x, 2.0)
                if not env or max(env) <= 0: row.append('%d: nothing recorded' % bpm); continue
                top = max(env); first = next(k for k, e in enumerate(env) if e > top * 0.25)
                end = next((k for k in range(first, len(env)) if max(env[k:k + int(60 / ms)] or [0]) < top * 0.05), None)
                echo = next((k for k in range(end, len(env)) if env[k] > top * 0.05), None) if end is not None else None
                row.append('%d in the minute: %s (a quarter note is %.0f ms)' % (bpm, ('%.0f ms' % ((echo - first) * ms)) if echo is not None else 'no echo found', 60000.0 / bpm))
            print('   %-9s %-13s on %s, %s at %s, the band %s: %s' % (plugin.split()[0], sync, mode, note, quarter, 'playing (Play pressed, click off)' if rolling else 'stopped', '; '.join(row)))
        lr.studio('bandPlay', on=False, wait=0.3); off(i)
    lr.studio('bandTempo', bpm=120, wait=0.3); lr.studio('click', on=True)

if __name__ == '__main__':
    try:
        ids = pp.make_band()
        loaded = {r['id']: r for r in pp.rigs()}
        check('the three plugins loaded', all((loaded[i].get('plugin') or '') == plugin and not loaded[i].get('loading') for plugin, i in ids.items()), {i: loaded[i].get('plugin') for i in ids.values()})
        if '--answers' in sys.argv:
            if '--more' not in sys.argv: answers(ids)
            if '--less' not in sys.argv: answers_more(ids)
        else:
            for plugin, i in ids.items(): every_control(plugin, i)
            gestures(ids[TONEKING])
            undo_rules(ids)
            second_jobs(ids)
            lamps(ids)
            amps(ids)
            mid_drag(ids)
            failed_plugin({TONEKING: ids[TONEKING]})
    finally:
        stop()
    print('FAILED: %s' % fails if fails else 'all passed')
    sys.exit(1 if fails else 0)
