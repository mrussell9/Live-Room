# What a file counts when the Mac is slowed while it measures (docs/nam-plan.md 5d sections 15b and 15c, steps P4b
# and P4c).
#
# A Mac on battery in Low Power Mode runs every thread but the audio thread's at half speed. A file added there read
# twice its cost and kept it for good. Since P4b the measurement times the app's fixed reference work beside the file,
# and what counts is the file's figure times this Mac's reference over the reference's figure beside it. Since P4c
# the figure kept beside a file is the file's lowest window over the middle of the sixteen windows' own ratios, and
# this Mac's reference is lowered only by a figure the reference was timed at.
#
# No setting of the Mac is touched here. The app's own measurement is run with no audio device, no window, no band
# and no sound (`--test-amp` with LIVEROOM_AMP_MEASURE: Source/AmpTest.cpp, measureFiles), three times on one data
# folder:
#   1. as it comes: the files are added, the index written, this Mac's reference found
#   2. held to the slow cores (`taskpolicy -b`, which acts on that one program): each file's own figure at least
#      twice as high, what counts within the bar of what it was; the index not written, the reference not moved
#   3. as it comes again: how far two plain runs agree
# and once more on a folder of its own, held from the start (a Mac that has never measured anything unslowed), then as
# it comes: the counts come down by themselves when the reference is first timed unslowed, with no file measured again.
#
# The files are made here by Tests/amp_models.py: random numbers, nothing downloaded, nothing captured. Nothing of the
# band's is read (the data folder is this test's own and empty).
#
# `taskpolicy -b` is not Low Power Mode: it puts the program on the slow cores, where the kinds of file do not all slow
# by one factor. Held, the older kind's wide shapes and the LSTMs count about a tenth low and its nano shape and a
# Linear a twentieth to a tenth high, each kind by its own amount to within a few hundredths from run to run: that,
# and not a wandering measurement, is what the bars below leave room for. Low Power Mode slowed every kind alike;
# by hand, on battery, it is the owner's to try.
#
# The bars were set from ten runs of both parts (2026-12-13, this Mac on mains), five points outside the widest seen
# at each end (5d 15c, 4). Part 1, eleven files, ten runs: 0.861 (the smallest LSTM, 2 us a piece) to 1.113 (the
# Linear); no file moved by more than 1.052 times from its lowest run to its highest. Part 2, the nine to eleven
# files a held Mac lets in: 0.840 to 1.084, no file by more than 1.051 times. A file that falls outside has the
# sixteen windows of both its measurements printed (LIVEROOM_AMP_COST_TELL=0.12 prints them for every file
# further than that from 1; LIVEROOM_AMP_COST_KEEP=<file> keeps every run's report as the app wrote it).
#
#   python3 Tests/amp_cost.py
#
# ON WINDOWS (docs/windows-port-plan.md 2.2 and 6.2, step W3) there is no `taskpolicy`, and what stands nearest to it
# does another thing. "Held" is there Windows' own efficiency mode (what Task Manager's leaf switches on for a
# program: it may be run at a lower clock and on the slow cores) together with the idle priority class, both asked
# for this one copy alone, through Python; no setting of the PC is touched. But the amp's measurement takes its own
# thread OUT of that (platform::MeasuringPriority, Source/win/PlatformWin.cpp: raised, and never throttled, which a
# thread may say for itself whatever its program was told), where a Mac's `taskpolicy -b` holds it whatever it says.
# So on Windows the held run is expected NOT to be slower, and part 1 asks:
#   - as it comes, and as it comes again: the same checks as on a Mac
#   - a plain program of Python's, started the same two ways, says whether "held" slows anything on this PC at all
#   - held: what every file counts stays inside the Mac's bar (true whether the thread escapes or the reference
#     carries it); and, only if the plain program was slowed by half or more, that the files' own figures were not
# Part 2 (a computer that has only ever measured while slowed) is not run there: nothing on Windows holds the
# measurement itself slow, so there is no such computer to make. Said, not passed.
import json, os, shutil, subprocess, sys
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models
lr.need_full_speed()   # (a Mac in Low Power Mode times the reference at about twice its figure: not a failure of the code)

FOLDER = lr.WORK + '/amp-cost'
WIN = sys.platform == 'win32'   # (every Windows form below is behind this; the Mac's lines are as they were)

def hold_windows(p):
    """Windows: efficiency mode for that one process (SetProcessInformation, ProcessPowerThrottling: 'throttle its speed');
    it was started in the idle priority class. Returns whether Windows accepted."""
    import ctypes
    from ctypes import wintypes
    class State(ctypes.Structure): _fields_ = [('Version', wintypes.ULONG), ('ControlMask', wintypes.ULONG), ('StateMask', wintypes.ULONG)]
    state = State(1, 1, 1)
    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    kernel.SetProcessInformation.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD]
    return bool(kernel.SetProcessInformation(int(p._handle), 4, ctypes.byref(state), ctypes.sizeof(state)))

def plain_program_windows(held):
    """Windows: the quickest of twelve runs of a fixed sum in a Python of its own, started plainly or held as the copy is: seconds"""
    busy = 'import time\nbest = 9e9\nfor r in range(12):\n t = time.perf_counter(); x = 0\n for i in range(3000000): x += i * i\n best = min(best, time.perf_counter() - t)\nprint(best)'
    p = subprocess.Popen([sys.executable, '-c', busy], stdout=subprocess.PIPE, text=True, creationflags=subprocess.IDLE_PRIORITY_CLASS if held else 0)
    if held: hold_windows(p)
    return float(p.communicate(timeout=300)[0])
PIECE_US = 64 / 48000 * 1e6 / 100   # (one percent of a piece of 64 at 48 kHz, in microseconds)
# The bars (docs/nam-plan.md 5d 15c, 4): set from ten runs of both parts, five points outside the widest seen at each end.
BAR_HELD = (0.81, 1.16)         # part 1: files known unslowed, measured held, against what they count unslowed
BAR_ADDED_HELD = (0.79, 1.13)   # part 2: files added held from the start, once the reference has been timed unslowed
def inside(v, bar): return bar[0] <= v <= bar[1]
TELL = float(os.environ.get('LIVEROOM_AMP_COST_TELL', '1'))   # (a file further out than this has its windows printed, inside the bar or not)
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

def make(folder):
    os.makedirs(folder, exist_ok=True)
    models = [('a2', amp_models.a2(seed=1, name='Cost A2')),
              ('a1_standard', amp_models.a1('standard', seed=3, name='Cost A1 standard')),
              ('a1_lite', amp_models.a1('lite', seed=3, name='Cost A1 lite')),
              ('a1_feather', amp_models.a1('feather', seed=3, name='Cost A1 feather')),
              ('a1_nano', amp_models.a1('nano', seed=3, name='Cost A1 nano')),
              ('lstm_2x24', amp_models.lstm(seed=12, layers=2, hidden=24)),
              ('lstm_1x16', amp_models.lstm(seed=11)),
              ('lstm_1x8', amp_models.lstm(seed=21, hidden=8)),
              ('a1_nano_two', amp_models.a1('nano', seed=5, name='Cost A1 nano two')),
              ('linear_4096', amp_models.linear(seed=15, taps=4096, bias=True)),
              ('chain_lstm_a2', amp_models.sequential([amp_models.lstm(seed=19, hidden=8), amp_models.a2_submodel(__import__('random').Random(20), 3)]))]
    return [(name, amp_models.write_nam(folder + '/' + name + '.nam', model)) for name, model in models]

def run(folder, files, held=False, alone=False):
    """the app's measurement, once; one copy at a time, with a data folder of its own that holds nothing"""
    assert os.path.exists(lr.APP), 'build it first: cmake --build build-drums'
    data = folder + '/data'; shutil.rmtree(data, ignore_errors=True); os.makedirs(data)
    report = folder + '/report.json'
    if os.path.exists(report): os.remove(report)
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=data,
               LIVEROOM_AMP_MEASURE='|'.join(path for _, path in files) or 'none')
    env.pop('LIVEROOM_STUDIO_TEST', None); env.pop('LIVEROOM_AMP_MEASURE_ALONE', None)
    if alone: env['LIVEROOM_AMP_MEASURE_ALONE'] = '1'
    lr.refuse_if_another_copy()
    if WIN:
        p = subprocess.Popen([lr.APP, '--test-amp', folder, report], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, creationflags=subprocess.IDLE_PRIORITY_CLASS if held else 0)
        if held: assert hold_windows(p), 'Windows refused efficiency mode for the copy'
    else:
        p = subprocess.Popen((['/usr/sbin/taskpolicy', '-b'] if held else []) + [lr.APP, '--test-amp', folder, report], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    try: out = p.communicate(timeout=300)[0]
    except subprocess.TimeoutExpired:
        p.kill(); raise
    assert 'AMP done' in out and os.path.exists(report), out[-2000:]
    return json.load(open(report, encoding='utf-8'))

def table(title, r):
    """each file's two measurements in this run: the one made when it was handed over, which is what the index holds
    if this run listed it (a later run finds it listed and the index keeps the first run's), and the one made again
    straight after it, which is this run's own figure"""
    say('    ' + title + ': this Mac\'s reference %.3f %% (%.1f us a piece of 64)' % (r['reference'], r['reference'] * PIECE_US))
    say('      %-18s %-37s  %-48s  %s' % ('', 'the index holds (timed, beside, counts)', 'measured again (timed, beside, the reference\'s own lowest window, counts)', ''))
    for f in r['files']:
        listed = '%7.3f %% %7.3f %%  counts %7.3f' % (f['listedTimed'], f['listedBeside'], f['listedCounts']) if 'listedTimed' in f \
                 else 'not listed: %7.3f %% %7.3f %%' % (f.get('addedTimed', 0), f.get('addedBeside', 0))
        say('      %-18s %-37s  %7.3f %% (%6.1f us) %7.3f %% (%6.1f us) %7.3f %%  counts %7.3f   in %.2f s'
            % (f['file'], listed, f['timed'], f['timed'] * PIECE_US, f['beside'], f['beside'] * PIECE_US, f.get('referenceTimed', 0), f['counts'], f['seconds']))

def windows(title, rows):
    """the sixteen windows of one measurement: the file's figure, the reference's beside it, and their ratio"""
    if not rows: say('        %s: no windows kept' % title); return
    ratios = sorted(a / b for a, b in rows if b > 0)
    middle = (ratios[len(ratios) // 2 - 1] + ratios[len(ratios) // 2]) / 2 if len(ratios) >= 2 and len(ratios) % 2 == 0 else (ratios[len(ratios) // 2] if ratios else 0)
    say('        %s: the file\'s lowest window %.3f %%, the reference\'s lowest %.3f %%, the middle ratio %.4f (lowest %.4f, highest %.4f)'
        % (title, min(a for a, _ in rows), min(b for _, b in rows), middle, ratios[0] if ratios else 0, ratios[-1] if ratios else 0))
    say('          ' + '  '.join('%.3f/%.3f=%.3f' % (a, b, a / b if b > 0 else 0) for a, b in rows))

def tell_outside(values, bar, pairs):
    """for every file outside `bar`, or further from 1 than TELL: the windows of the measurements its figure was made from"""
    for n, v in values.items():
        if not inside(v, bar) or abs(v - 1.0) > TELL:
            say('      %s stands at %.3f:' % (n, v))
            for title, rows in pairs(n): windows(title, rows)

def main():
    shutil.rmtree(FOLDER, ignore_errors=True); os.makedirs(FOLDER)
    files = make(FOLDER + '/made')
    names = [n + '.nam' for n, _ in files]

    say('== 1. As it comes, held to the slow cores, and as it comes again, on one data folder' if not WIN else
        '== 1. As it comes, held (Windows\' efficiency mode and the idle priority class), and as it comes again, on one data folder')
    one = FOLDER + '/one'; os.makedirs(one)
    plain = run(one, files); index_plain = open(one + '/library/index.xml', encoding='utf-8').read()
    held = run(one, files, held=True); index_held = open(one + '/library/index.xml', encoding='utf-8').read()
    again = run(one, files)
    kept = {'plain': plain, 'held': held, 'again': again}
    table('as it comes', plain); table('held (taskpolicy -b)' if not WIN else 'held (efficiency mode, idle priority)', held); table('as it comes again', again)
    P, H, A = ({f['file']: f for f in r['files']} for r in (plain, held, again))
    check('every file is measured and added, each time in a third of a second or less unslowed', all(P[n]['ok'] and P[n]['added'] and P[n]['seconds'] < 0.45 and A[n]['seconds'] < 0.45 for n in names),
          [(n, P[n]['error'], round(P[n]['seconds'], 2)) for n in names])
    ref = plain['reference']
    if WIN:   # (the Mac's bar is Apple silicon's. A PC of 2019, a Ryzen 5 3600X, takes 76 us for the same work built for AVX2 as the app is there, and took 82 us built plain; both measured in step W3: three times a Mac's)
        check('the reference work costs 5 to 250 us a piece of 64 on this PC (%.1f us)' % (ref * PIECE_US), 5.0 <= ref * PIECE_US <= 250.0, ref)
    else:
      check('the reference work costs 5 to 50 us a piece of 64 on this Mac (%.1f us)' % (ref * PIECE_US), 5.0 <= ref * PIECE_US <= 50.0, ref)
    x = ET.fromstring(index_plain)
    check('the index is marked measured="3" with this Mac\'s model and reference, and each sound has its figure and the reference\'s beside it',
          x.get('measured') == '3' and x.get('mac') == plain['mac'] and abs(float(x.get('reference')) - held['referenceAtStart']) < 1e-9
          and len(x.findall('Sound')) == len(files) and all(float(e.get('cost')) > 0 and float(e.get('beside')) > 0 for e in x.findall('Sound')), x.attrib)
    slow = {n: H[n]['timed'] / P[n]['timed'] for n in names}
    if WIN:
        # (the other way round from a Mac: the measurement is expected to get out of the hold. Whether the hold slows
        #  anything on this PC is asked of a plain program first; without that the figures below show nothing)
        a, b = plain_program_windows(False), plain_program_windows(True)
        a = min(a, plain_program_windows(False))   # (plain before and after: the quicker; a first start has been seen a quarter slower)
        say('    held, a plain program takes %.2f times as long on this PC (%.3f s against %.3f s)' % (b / a, b, a))
        say('    held, every file\'s own figure is %.2f to %.2f times what it was' % (min(slow.values()), max(slow.values())))
        if b / a >= 1.5:
            check('held slows a plain program by half or more, and the measurement gets out of it: no file\'s own figure is more than 1.25 times what it was', max(slow.values()) <= 1.25,
                  {n: round(v, 2) for n, v in slow.items()})
        else:
            say('  --    NOT SHOWN on this PC: held does not slow a plain program by half, so that the measurement gets out of the hold cannot be seen here')
    else:
      check('held, every file\'s own figure is at least twice what it was (%.1f to %.1f times)' % (min(slow.values()), max(slow.values())), min(slow.values()) >= 2.0,
          {n: round(v, 2) for n, v in slow.items()})
    counts = {n: H[n]['counts'] / P[n]['counts'] for n in names}
    check('held, what every file counts is %.2f to %.2f of what it was (%.3f to %.3f of it)' % (BAR_HELD + (min(counts.values()), max(counts.values()))), all(inside(v, BAR_HELD) for v in counts.values()),
          {n: round(v, 3) for n, v in counts.items()})
    tell_outside(counts, BAR_HELD, lambda n: [('as it comes', P[n]['windows']), ('held', H[n]['windows'])])
    if WIN:   # (a held run that is no slower may time the reference lower, and then rightly writes it down: not a Mac's held run)
        say('  --    not asked on Windows: "held, the reference is not moved and the index is not written" (%.3f then, %.3f after the held run)' % (held['referenceAtStart'], held['reference']))
    else:
      check('held, the reference is not moved and the index is not written: the same bytes', held['reference'] == held['referenceAtStart'] and index_held == index_plain, (held['referenceAtStart'], held['reference']))
      check('held, the files already listed keep the counts they had', all(abs(H[n]['listedCounts'] - P[n]['listedCounts']) <= 0.02 * P[n]['listedCounts'] + 1e-9 for n in names),
          [(n, P[n]['listedCounts'], H[n]['listedCounts']) for n in names])
    # (ten runs: 0.945 to 1.049, both ends the smallest LSTM, whose own figure stands at 0.164 or at 0.171 %
    #  through a whole measurement; every other file 0.97 to 1.01)
    steady = {n: A[n]['counts'] / P[n]['counts'] for n in names}
    check('as it comes again, what every file counts is within 10 %% of the first run (%.3f to %.3f of it)' % (min(steady.values()), max(steady.values())), all(abs(v - 1.0) <= 0.10 for v in steady.values()),
          {n: round(v, 3) for n, v in steady.items()})
    check('the reference only ever goes down: %.3f, %.3f, %.3f' % (plain['reference'], held['reference'], again['reference']), again['reference'] <= held['reference'] <= plain['reference'])

    if WIN:
        say('\n== 2. NOT RUN on Windows: a computer that has only ever measured while slowed cannot be made there (the measurement takes itself out of the hold)')
        say('\n' + ('PART 1 PASSES, %d; part 2 not run' % ok_count() if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
        return 1 if fails else 0
    say('\n== 2. A Mac that has only ever measured while slowed, then unslowed')
    two = FOLDER + '/two'; os.makedirs(two)
    first = run(two, files, held=True); table('held from the start', first)
    kept['first'] = first
    F = {f['file']: f for f in first['files']}
    listed_slow = {n: F[n]['listedCounts'] for n in names if F[n]['added']}
    say('      (with no reference from an unslowed moment a file counts as it was timed, or near it; a file over the bar of 12 alone is refused: %s)'
        % ', '.join('%s %s' % (n, 'added' if F[n]['added'] else 'refused') for n in names))
    index_slow = open(two + '/library/index.xml', encoding='utf-8').read()
    later = run(two, [], alone=True)   # (the next launch, unslowed: the reference timed by itself, no file measured)
    kept['later'] = later
    if os.environ.get('LIVEROOM_AMP_COST_KEEP'):   # (every run's report as the app wrote it, for reading afterwards)
        json.dump(kept, open(os.environ['LIVEROOM_AMP_COST_KEEP'], 'w', encoding='utf-8'))
    index_later = open(two + '/library/index.xml', encoding='utf-8').read()
    xs, xl = ET.fromstring(index_slow), ET.fromstring(index_later)
    say('      the reference by itself, unslowed: %.3f %% where the slowed Mac had kept %.3f %%' % (later['referenceAlone'], later['referenceAtStart']))
    check('timed by itself unslowed, the reference comes down to within 10 %% of the first folder\'s (%.3f against %.3f)' % (later['reference'], ref),
          later['reference'] < later['referenceAtStart'] and abs(later['reference'] / ref - 1.0) <= 0.10, (later['referenceAtStart'], later['reference'], ref))
    sounds = lambda x: [(e.get('id'), e.get('cost'), e.get('beside')) for e in x.findall('Sound')]
    check('nothing is measured again and only the one number is written: every sound\'s two figures are the same text', sounds(xs) == sounds(xl) and len(sounds(xs)) == len(listed_slow) and xs.get('reference') != xl.get('reference'),
          (xs.get('reference'), xl.get('reference')))
    # (read the index as the app does: what counts is the figure times the reference over the reference beside it)
    now = {}
    ids = {}
    for n, path in files:
        import hashlib
        ids[hashlib.sha256(open(path, 'rb').read()).hexdigest()] = n + '.nam'
    for e in xl.findall('Sound'):
        n = ids.get(e.get('id'))
        if n: now[n] = max(0.01, float(e.get('cost')) * min(1.0, float(xl.get('reference')) / float(e.get('beside'))))
    back = {n: now[n] / P[n]['listedCounts'] for n in now}
    check('and every file added while slowed now counts %.2f to %.2f of what it counts measured unslowed (%.3f to %.3f of it), where it stood at %.1f to %.1f times'
          % (BAR_ADDED_HELD + (min(back.values()), max(back.values()), min(listed_slow[n] / P[n]['listedCounts'] for n in now), max(listed_slow[n] / P[n]['listedCounts'] for n in now))),
          len(now) == len(listed_slow) >= 3 and all(inside(v, BAR_ADDED_HELD) for v in back.values()), {n: round(v, 3) for n, v in back.items()})
    tell_outside(back, BAR_ADDED_HELD, lambda n: [('as it comes, when it was listed', P[n]['addedWindows']), ('held from the start, when it was listed', F[n]['addedWindows'])])

    say('\n' + ('ALL PASS, %d' % ok_count() if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
    return 1 if fails else 0

_ok = [0]
_check = check
def check(what, ok, detail=''):
    if ok: _ok[0] += 1
    _check(what, ok, detail)
def ok_count(): return _ok[0]

if __name__ == '__main__':
    sys.exit(main())
