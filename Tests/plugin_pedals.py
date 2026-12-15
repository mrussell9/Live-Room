# The pedals inside the three amp plugins, as the plugins themselves report them (docs/plugin-pedals.md section 8,
# docs/stage-photoreal-plan.md 9.5). Every pedal control's parameter is there under the name the Stage looks it up
# by, is one Live Room may set, has the steps and the words written down, takes a value set from the host and reads
# it back in those words, and each on/off switch runs Off = 0, On = 1. No parameter is a tap-tempo button; the delay's
# tempo is one. A plugin update that renames or re-steps a parameter fails here first.
# A band of three is made from nothing (two guitars and a bass with no inputs, so nothing is heard) and thrown away.
# Needs Archetype Nolly X, Tone King Imperial MKII X and Darkglass Ultimate installed (VST3).
# Run: python3 Tests/plugin_pedals.py
#   --dump <folder>   also writes each plugin's parameters (as the phone is given them) as JSON
#   --every           also lists the parameters Live Room may not set (the app's --dump-params aid; three more starts)
#   --look <folder>   also opens each plugin's own window ON THE MAC'S SCREEN, sets parameters from the host and saves
#                     pictures of the window, to see that it follows; then presses each delay's tap-tempo footswitch
#                     in time and prints what the tempo parameter did. Pictures are to be looked at, nothing is asserted.
#                     The pages are turned by pressing in the window, and the press does not always land (on some
#                     runs none did; another app's window over the plugin's is suspected, not proven). The run then
#                     says "PAGE NOT TURNED" rather than save a picture of the wrong page, and its tap readings mean
#                     nothing. That check has so far only been run when the presses failed.
import lr, json, os, re, sys, time
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)

EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
BAND = [('Guitar', 'Archetype Nolly X'), ('Guitar', 'Tone King Imperial MKII X'), ('Bass', 'Darkglass Ultimate')]

# What each plugin reported on 2026-12-09 (Nolly X 1.0.2, Tone King Imperial MKII X 1.0.0, Darkglass Ultimate 1.0.1).
NOTES = ['1/64T', '1/64', '1/32T', '1/64D', '1/32', '1/16T', '1/32D', '1/16', '1/8T', '1/16D', '1/8', '1/4T', '1/8D', '1/4', '1/2T', '1/4D', '1/2', '1/1T', '1/2D', '1/1', '1/1D']
ONOFF = ['Off', 'On']
# a list: a switch or toggle, its words from step 0 up. A tuple: a knob, what it reads at its bottom, middle and top.
MAP = {
    'Archetype Nolly X': {
        'Active Pre FX Section': ONOFF, 'Active Post FX Section': ONOFF, 'Compressor Compression': ('0 %', '50 %', '100 %'),
        'Compressor Level': ('0 %', '50 %', '100 %'), 'Compressor Attack': ['Smooth', 'Snappy'], 'Compressor Active': ONOFF,
        'Overdrive-1 Drive': ('0 %', '50 %', '100 %'), 'Overdrive-1 Level': ('0 %', '50 %', '100 %'), 'Overdrive-1 Tone': ('0 %', '50 %', '100 %'),
        'Overdrive-1 Bright': ONOFF, 'Overdrive-1 Active': ONOFF, 'Delay-1 Mix': ('0 %', '50 %', '100 %'),
        'Delay-1 Feedback': ('0 %', '45 %', '90 %'), 'Delay-1 Time': ('50 ms', '525 ms', '1000 ms'), 'Delay-1 SyncNote': NOTES,
        'Delay-1 Tone': ('0 %', '50 %', '100 %'), 'Delay-1 Sync': ['Ms', 'Note'], 'Delay-1 Active': ONOFF,
        'Overdrive-2 Gain': ('0 %', '50 %', '100 %'), 'Overdrive-2 Level': ('0 %', '50 %', '100 %'), 'Overdrive-2 Bass': ('0 %', '50 %', '100 %'),
        'Overdrive-2 Treble': ('0 %', '50 %', '100 %'), 'Overdrive-2 Active': ONOFF, 'Delay-2 Mix': ('0 %', '50 %', '100 %'),
        'Delay-2 Feedback': ('0 %', '50 %', '100 %'), 'Delay-2 Low Cut': ('60 Hz', '280 Hz', '500 Hz'),
        'Delay-2 Time': ('21.00 ms', '1510.50 ms', '3000.00 ms'), 'Delay-2 Note': NOTES, 'Delay-2 Mod': ('0 %', '50 %', '100 %'),
        'Delay-2 High Cut': ('500 Hz', '2.75 kHz', '5.00 kHz'), 'Delay-2 Sync': ['Free', 'Daw', 'Tap'], 'Delay-2 Ping Pong': ONOFF,
        'Delay-2 Tempo': ('40.0 BPM', '140.0 BPM', '240.0 BPM'), 'Delay-2 Active': ONOFF, 'Reverb Mix': ('0 %', '50 %', '100 %'),
        'Reverb Decay': ('1.00s', '4.75s', '8.50s'), 'Reverb Low Cut': ('0 %', '50 %', '100 %'), 'Reverb High Cut': ('0 %', '50 %', '100 %'),
        'Reverb Active': ONOFF,
    },
    'Tone King Imperial MKII X': {
        'Wah Section Active': ONOFF, 'Pre FX Section Active': ONOFF, 'Post FX Section Active': ONOFF, 'Wah Position': ('0 %', '50 %', '100 %'),
        'Auto-Wah Active': ONOFF, 'Auto-Wah Attack': ('10.0 ms', '505.0 ms', '1000.0 ms'), 'Auto-Wah Release': ('10.0 ms', '505.0 ms', '1000.0 ms'),
        'Auto-Wah Sensitivity': ('0 %', '50 %', '100 %'), 'Compressor Compression': ('0 %', '50 %', '100 %'),
        'Compressor Volume': ('0 %', '50 %', '100 %'), 'Compressor Blend': ('0 %', '50 %', '100 %'), 'Compressor Speed': ['Slow', 'Fast'],
        'Compressor Active': ONOFF, 'Overdrive 1 Drive': ('0 %', '50 %', '100 %'), 'Overdrive 1 Level': ('0 %', '50 %', '100 %'),
        'Overdrive 1 Treble': ('0 %', '50 %', '100 %'), 'Overdrive 1 Bass': ('0 %', '50 %', '100 %'), 'Overdrive 1 Active': ONOFF,
        'Overdrive 2 Drive': ('0 %', '50 %', '100 %'), 'Overdrive 2 Level': ('0 %', '50 %', '100 %'), 'Overdrive 2 Treble': ('0 %', '50 %', '100 %'),
        'Overdrive 2 Bass': ('0 %', '50 %', '100 %'), 'Overdrive 2 Active': ONOFF, 'Chorus Mix': ('0 %', '50 %', '100 %'),
        'Chorus Rate': ('0 %', '50 %', '100 %'), 'Chorus Depth': ('0 %', '50 %', '100 %'), 'Chorus Active': ONOFF,
        'Delay Mix': ('0 %', '50 %', '100 %'), 'Delay Feedback': ('0 %', '50 %', '100 %'), 'Delay HPF': ('20 Hz', '266 Hz', '800 Hz'),
        'Delay Time L': ('100.0 ms', '600.0 ms', '1100.0 ms'), 'Delay Sync Note L': NOTES, 'Delay Time R': ('100.0 ms', '600.0 ms', '1100.0 ms'),
        'Delay Sync Note R': NOTES, 'Delay LPF': ('1.00 kHz', '4.32 kHz', '16.0 kHz'), 'Delay Sync': ['Free', 'DAW', 'Tap'],
        'Delay Stereo Mode': ['Single', 'Dual'], 'Delay Tempo': ('40.0 BPM', '140.0 BPM', '240.0 BPM'), 'Delay Active': ONOFF,
        'Reverb Mix': ('0 %', '50 %', '100 %'), 'Reverb Pre-Delay': ('1.0 ms', '63.7 ms', '200.0 ms'), 'Reverb Decay': ('0 %', '50 %', '100 %'),
        'Reverb Low Cut': ('20 Hz', '215 Hz', '800 Hz'), 'Reverb High Cut': ('800 Hz', '3.60 kHz', '12.0 kHz'), 'Reverb Active': ONOFF,
    },
    'Darkglass Ultimate': {
        'Pre-FX Section Active': ONOFF, 'Preamp Section Active': ONOFF, 'Post FX Section Active': ONOFF,
        'Compressor Compression': ('0 %', '50 %', '100 %'), 'Compressor Level': ('0 %', '50 %', '100 %'),
        'Compressor Blend': ('0 %', '50 %', '100 %'), 'Compressor Active': ONOFF, 'Auto-Wah Sensitivity': ('+18.0 dB', '+36.0 dB', '+54.0 dB'),
        'Auto-Wah Range': ('600 Hz', '1.15 kHz', '1.70 kHz'), 'Auto-Wah Attack': ('100.00 ms', '550.00 ms', '1000.00 ms'),
        'Auto-Wah Decay': ('100.00 ms', '550.00 ms', '1000.00 ms'), 'Auto-Wah Active': ONOFF, 'Octaver Octave 1': ('0 %', '50 %', '100 %'),
        'Octaver Octave 2': ('0 %', '50 %', '100 %'), 'Octaver Level': ('0 %', '50 %', '100 %'), 'Octaver Active': ONOFF,
        'Fuzz Gain': ('0 %', '50 %', '100 %'), 'Fuzz Level': ('0 %', '50 %', '100 %'), 'Fuzz Tone': ('0 %', '50 %', '100 %'),
        'Fuzz Mix': ('0 %', '50 %', '100 %'), 'Fuzz Active': ONOFF, 'Preamp Model': ['B7K', 'VDU'], 'Preamp Master': ('0 %', '50 %', '100 %'),
        'Preamp Blend': ('0 %', '50 %', '100 %'), 'Preamp Level': ('0 %', '50 %', '100 %'), 'Preamp Drive': ('0 %', '50 %', '100 %'),
        'Preamp Bass': ('0 %', '50 %', '100 %'), 'Preamp Low-Mids': ('0 %', '50 %', '100 %'), 'Preamp High-Mids': ('0 %', '50 %', '100 %'),
        'Preamp Treble': ('0 %', '50 %', '100 %'), 'Preamp Attack': ['Cut', 'Boost', 'Neutral'],
        'Preamp Low-Mid Frequency': ['250 Hz', '1 kHz', '500 Hz'], 'Preamp Grunt': ['Neutral', 'Cut', 'Boost'],
        'Preamp High-Mid Frequency': ['750 Hz', '3 kHz', '1.5 kHz'], 'Preamp Distortion': ONOFF, 'Preamp EQ Link': ONOFF,
        'Chorus Rate': ('0.32 Hz', '1.44 Hz', '3.85 Hz'), 'Chorus Depth': ('0 %', '50 %', '100 %'), 'Chorus Mix': ('0 %', '50 %', '100 %'),
        'Chorus Stereo': ONOFF, 'Chorus Active': ONOFF, 'Delay Mix': ('0 %', '50 %', '100 %'), 'Delay Feedback': ('0 %', '50 %', '100 %'),
        'Delay Tone': ('0 %', '50 %', '100 %'), 'Delay Time': ('7.0 ms', '1894.7 ms', '6000.0 ms'), 'Delay Sync Note': NOTES,
        'Delay Tape Saturation': ('0 %', '50 %', '100 %'), 'Delay Modulation': ('0 %', '50 %', '100 %'), 'Delay Sync': ['Free', 'App', 'Tap'],
        'Delay Ping Pong': ONOFF, 'Delay Tempo': ('40.0 BPM', '140.0 BPM', '240.0 BPM'), 'Delay Active': ONOFF,
        # the second set of tone controls, which the pedal's own knobs and toggles turn while its EQ link is off
        'Preamp Unlinked Bass': ('0 %', '50 %', '100 %'), 'Preamp Unlinked Low-Mids': ('0 %', '50 %', '100 %'), 'Preamp Unlinked High-Mids': ('0 %', '50 %', '100 %'),
        'Preamp Unlinked Treble': ('0 %', '50 %', '100 %'), 'Preamp Unlinked Low-Mid Frequency': ['250 Hz', '1 kHz', '500 Hz'],
        'Preamp Unlinked High-Mid Frequency': ['750 Hz', '3 kHz', '1.5 kHz'],
    },
}

# each plugin's tap-tempo delay: (the sync toggle, the tempo the plugin's own tap footswitch writes)
TAP = {'Archetype Nolly X': ('Delay-2 Sync', 'Delay-2 Tempo'), 'Tone King Imperial MKII X': ('Delay Sync', 'Delay Tempo'), 'Darkglass Ultimate': ('Delay Sync', 'Delay Tempo')}

def rigs(): return [r for m in get('/state')['members'] for r in m['rig']]

def make_band():
    """three players, each with their plugin loaded and no input; returns {plugin name: instrument id}"""
    f = lr.WORK + '/empty_session.xml'; open(f, 'w', encoding='utf-8').write(EMPTY)
    fixture_band(f, real_plugins=True)
    start(wait_for_kit=False)
    ids = {}
    for kind, plugin in BAND:
        before = {r['id'] for r in rigs()}
        cmd(a='addMember', type=kind, wait=0.3)
        for _ in range(40):   # (the copy may still be starting up when the first is asked for)
            new = [r['id'] for r in rigs() if r['id'] not in before]
            if new: break
            time.sleep(0.25)
        assert len(new) == 1, new
        cmd(a='plugin', id=new[0], name=plugin, wait=0.5)
        cmd(a='input', id=new[0], ch=-1, wait=0.2)
        ids[plugin] = new[0]
    for _ in range(120):
        time.sleep(0.5)
        now = {r['id']: r for r in rigs()}
        if all((now[i].get('plugin') or '') == p and not now[i].get('loading') for p, i in ids.items()): break
    for i in ids.values(): cmd(a='input', id=i, ch=-1, wait=0.1)   # (a plugin chosen by a person starts on the first input)
    return ids

class Plugin:
    """one loaded plugin's parameters, by name"""
    def __init__(self, i):
        self.id = i; self.full = get('/params?id=%d' % i); self.params = self.full['params']
        self.place = {p['name']: k for k, p in enumerate(self.params)}; self.by = {p['name']: p for p in self.params}
    def read(self, name):
        now = get('/values?id=%d' % self.id); k = self.place[name]
        return now['v'][k], now['t'][k]
    def set(self, name, value): cmd(a='param', id=self.id, i=self.by[name]['i'], v=value)
    def set_and_read(self, name, value, want=None):
        """sets it from the host and gives what the plugin then says it is (waiting a moment for it to say `want`)"""
        self.set(name, value)
        for _ in range(20):
            v, t = self.read(name)
            if abs(v - value) < 0.02 and (want is None or t == want): break
            time.sleep(0.05)
        return v, t

def check_plugin(plugin, i):
    print(plugin); p = Plugin(i); want = MAP[plugin]
    missing = [n for n in want if n not in p.by]
    check('every pedal parameter is there by name, and may be set', not missing, missing)
    wrong = []
    for name, words in want.items():
        if name in missing: continue
        q = p.by[name]
        if isinstance(words, list):
            if q.get('options') != words: wrong.append((name, q.get('options') or q.get('reads')))
        elif tuple(q.get('reads') or ()) != words: wrong.append((name, q.get('reads') or q.get('options')))
    check('each has the steps, words and range written down', not wrong, wrong)
    wrong = []; switches = 0
    for name, words in want.items():
        if name in missing: continue
        before = p.read(name)[0]
        if isinstance(words, list):
            for k, word in enumerate(words):
                v, t = p.set_and_read(name, k / (len(words) - 1), word)
                if t != word: wrong.append((name, k, t))
            switches += words == ONOFF
        else:
            for value, word in ((0.0, words[0]), (1.0, words[2])):
                v, t = p.set_and_read(name, value, word)
                if t != word: wrong.append((name, value, t))
        p.set_and_read(name, before)
    check('set from the host, each reads back in those words: the %d on/off switches are Off at 0 and On at 1' % switches, not wrong, wrong)
    taps = [q['name'] for q in p.params if re.search(r'\btap\b', q['name'], re.I)]
    check('no parameter is a tap-tempo button', not taps, taps)
    sync, tempo = TAP[plugin]
    check('the delay has a Tap setting and a tempo of 40 to 240 BPM to write', want[sync][-1] == 'Tap' and want[tempo] == ('40.0 BPM', '140.0 BPM', '240.0 BPM'), (want[sync], want[tempo]))
    return p

def every_parameter(ids):
    """each plugin's whole parameter list, the ones Live Room may not set included (the app's own --dump-params aid, one
    run per plugin on the band as saved): {plugin: [(index, name, text)...]}. Leaves no copy running."""
    for _ in range(60):   # until the band of three has been written
        if session_text().count('<PLUGIN') >= len(ids): break
        time.sleep(0.5)
    stop(); time.sleep(0.5)
    assert session_text().count('<PLUGIN') >= len(ids), 'the band was not saved'
    out = {}
    for plugin, i in ids.items():
        pid = start(wait_for_kit=False, args=['--dump-params', str(i)])
        for _ in range(120):
            try: os.kill(pid, 0)
            except ProcessLookupError: break
            try:
                if os.waitpid(pid, os.WNOHANG)[0] == pid: break
            except ChildProcessError: pass
            time.sleep(0.5)
        stop()
        rows = []
        for line in open(lr.WORK + '/app.log', encoding='utf-8', errors='replace'):
            if line.startswith('PARAM '):
                index, rest = line[6:].split(' [', 1); name, text = rest.split('] = ', 1)
                rows.append((int(index), name, text.strip()))
        out[plugin] = rows
    return out

# ---- looking at the plugins' own windows. Places in a window are fractions of its width and height.
PAGE_Y = 0.049
PAGES = {'Archetype Nolly X': dict(pre=0.391, post=0.609), 'Tone King Imperial MKII X': dict(wah=0.363, pre=0.418, post=0.636), 'Darkglass Ultimate': dict(pre=0.391, preamp=0.445, post=0.609)}
TAP_SWITCH = {'Archetype Nolly X': (0.493, 0.697), 'Tone King Imperial MKII X': (0.624, 0.655), 'Darkglass Ultimate': (0.774, 0.708)}
# [(page, {parameter: value}, picture name, what to see)...]
LOOK = {
    'Archetype Nolly X': [
        ('pre', {}, 'pre_as_loaded', 'four pedals, every lamp dark'),
        ('pre', {'Compressor Active': 1, 'Compressor Attack': 1, 'Overdrive-1 Active': 1, 'Overdrive-1 Drive': 1, 'Overdrive-1 Bright': 0, 'Delay-1 Sync': 0, 'Delay-1 Time': 1, 'Overdrive-2 Treble': 0},
         'pre_set', 'compressor and overdrive 1 lit; ATTACK to the right; DRIVE full; bright toggle down; delay 1 toggle down and its read-out 1000 MS; overdrive 2 TREBLE at its bottom'),
        ('post', {'Delay-2 Active': 1, 'Delay-2 Sync': 1, 'Delay-2 Tempo': 0.75, 'Delay-2 Ping Pong': 1, 'Reverb Mix': 1, 'Reverb Low Cut': 0},
         'post_set', 'delay 2 lit, SYNC and PING-PONG to the right, read-out TAP, ON and 190.0 BPM; reverb MIX full, low cut at its bottom, lamp dark')],
    'Tone King Imperial MKII X': [
        ('wah', {}, 'wah_as_loaded', 'the treadle heel down, WAH off'),
        ('wah', {'Wah Section Active': 1, 'Wah Position': 1, 'Auto-Wah Active': 1}, 'wah_set', 'WAH and AUTO-WAH on, POSITION 100 %, the treadle toe down'),
        ('pre', {}, 'pre_as_loaded', 'three pedals, every lamp dark, the toggle up (FAST)'),
        ('pre', {'Compressor Active': 1, 'Compressor Speed': 0, 'Compressor Blend': 0, 'Overdrive 1 Active': 1, 'Overdrive 1 Drive': 1, 'Overdrive 2 Bass': 0},
         'pre_set', 'compressor and overdrive 1 lit; toggle down (SLOW); BLEND at its bottom; DRIVE full; overdrive 2 BASS at its bottom'),
        ('post', {}, 'post_as_loaded', 'delay and reverb lit; read-out TAP, SINGLE, 1/4, 120.0 BPM; TIME R dark; the tap footswitch chrome'),
        ('post', {'Chorus Active': 1, 'Chorus Rate': 1, 'Delay Stereo Mode': 1, 'Delay Sync': 0, 'Delay Time L': 1, 'Reverb Active': 0, 'Reverb Pre-Delay': 1},
         'post_set', 'chorus lit, RATE full; SYNC left, MODE right, read-out FREE, DUAL, 1100 MS; the tap footswitch black; reverb dark, PRE DELAY full')],
    'Darkglass Ultimate': [
        ('pre', {}, 'pre_as_loaded', 'four pedals, every lamp dark'),
        ('pre', {'Compressor Active': 1, 'Compressor Compression': 1, 'Auto-Wah Sensitivity': 0, 'Octaver Octave 2': 1, 'Fuzz Active': 1, 'Fuzz Mix': 0},
         'pre_set', 'compressor and fuzz lit; COMP full; SENSITIVITY at its bottom; OCTAVE 2 full; fuzz MIX at its bottom'),
        ('preamp', {'Preamp Attack': 0, 'Preamp Grunt': 0, 'Preamp Low-Mid Frequency': 0, 'Preamp High-Mid Frequency': 0, 'Preamp Distortion': 0}, 'preamp_step_0', 'four toggles down; left lamp dark, right lamp lit'),
        ('preamp', {'Preamp Attack': 0.5, 'Preamp Grunt': 0.5, 'Preamp Low-Mid Frequency': 0.5, 'Preamp High-Mid Frequency': 0.5, 'Preamp Distortion': 1, 'Preamp Section Active': 0},
         'preamp_step_1', 'four toggles in the middle; left lamp lit, right lamp dark and the whole pedal dimmed'),
        ('preamp', {'Preamp Attack': 1, 'Preamp Grunt': 1, 'Preamp Low-Mid Frequency': 1, 'Preamp High-Mid Frequency': 1, 'Preamp Section Active': 1, 'Preamp Master': 1}, 'preamp_step_2', 'four toggles up; both lamps lit; MASTER full'),
        ('preamp', {'Preamp Model': 1}, 'preamp_other_model', 'the silver pedal, the same controls in the same places'),
        ('post', {'Chorus Active': 1, 'Chorus Stereo': 1, 'Chorus Rate': 1, 'Delay Active': 1, 'Delay Sync': 1, 'Delay Tempo': 0.75, 'Delay Ping Pong': 1, 'Delay Tape Saturation': 1},
         'post_set', 'both lit; STEREO up, RATE full; SYNC and PING PONG right, read-out TAP, ON and 190.0 BPM; TAPE SAT full')],
}

def shot(i, file=None):
    """a picture of that instrument's open plugin window, as it is on the screen now (JPEG bytes; saved if a file is given)"""
    import urllib.request
    with urllib.request.urlopen(lr.BASE + '/shot?id=%d' % i, timeout=30) as r: data = r.read()
    if file: open(file, 'wb').write(data)
    return data

def look(plugins, folder):
    os.makedirs(folder, exist_ok=True)
    for plugin, p in plugins.items():
        print(plugin, '(pictures in %s)' % folder)
        cmd(a='window', id=p.id, wait=5.0)
        page = None; turned = True
        def turn_to(name):
            """presses that page's sign at the top of the window; False if the picture of the window did not change"""
            before = shot(p.id)
            for _ in range(2):   # (the first press after the window opens is sometimes lost)
                cmd(a='click', id=p.id, x=PAGES[plugin][name], y=PAGE_Y, wait=1.5)
                if abs(len(shot(p.id)) - len(before)) > len(before) // 50: return True
            return False
        for name, values, picture, see in LOOK[plugin]:
            if name != page: turned = turn_to(name); page = name
            if not turned:
                print('  PAGE NOT TURNED to %s (is another window over the plugin\'s?): no picture %s' % (name, picture)); sys.stdout.flush(); continue
            for parameter, value in values.items(): p.set(parameter, value)
            time.sleep(1.2); file = plugin.replace(' ', '_') + '_' + picture + '.jpg'; shot(p.id, os.path.join(folder, file))
            print('  %-42s %s' % (file, see)); sys.stdout.flush()
        if not turned:
            cmd(a='windowClose', id=p.id, wait=0.5); continue
        # the plugin's own tap-tempo footswitch, pressed five times 0.4 s apart (150 BPM, less the time a press takes to arrive)
        sync, tempo = TAP[plugin]; x, y = TAP_SWITCH[plugin]
        for word, value in (('Tap', 1.0), ('Free', 0.0)):
            p.set_and_read(tempo, 0.4, '120.0 BPM'); p.set_and_read(sync, value, word)
            for _ in range(5): cmd(a='click', id=p.id, x=x, y=y); time.sleep(0.4)
            time.sleep(0.8)
            print('  tap footswitch pressed in the window with %s reading %s: %s reads %s (it was 120.0 BPM)' % (sync, word, tempo, p.read(tempo)[1])); sys.stdout.flush()
        cmd(a='windowClose', id=p.id, wait=0.5)

if __name__ == '__main__':
    dump = sys.argv[sys.argv.index('--dump') + 1] if '--dump' in sys.argv else None
    try:
        ids = make_band()
        loaded = {r['id']: r for r in rigs()}
        check('the three plugins loaded', all((loaded[i].get('plugin') or '') == plugin and not loaded[i].get('loading') for plugin, i in ids.items()), {i: loaded[i].get('plugin') for i in ids.values()})
        plugins = {}
        for plugin, i in ids.items():
            if dump:
                os.makedirs(dump, exist_ok=True)
                json.dump(dict(id=i, params=get('/params?id=%d' % i), values=get('/values?id=%d' % i)), open(os.path.join(dump, plugin.replace(' ', '_') + '.json'), 'w'), indent=1)
            plugins[plugin] = check_plugin(plugin, i)
        if '--look' in sys.argv: look(plugins, sys.argv[sys.argv.index('--look') + 1])
        if '--every' in sys.argv:
            for plugin, rows in every_parameter(ids).items():
                shown = set(plugins[plugin].by)
                hidden = [r for r in rows if r[1] not in shown and not r[1].startswith('MIDI CC')]
                print('%s: %d parameters in all, %d of them "MIDI CC", %d others Live Room may not set %s' % (plugin, len(rows), sum(r[1].startswith('MIDI CC') for r in rows), len(hidden), hidden))
                check('no hidden tap-tempo parameter either', not [r for r in rows if re.search(r'\btap\b', r[1], re.I)])
    finally:
        stop()
    print('FAILED: %s' % fails if fails else 'all passed')
    sys.exit(1 if fails else 0)
