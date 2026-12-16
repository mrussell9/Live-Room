# Neural Amp Modeler's Transpose alone (docs/nam-plan.md 5c.9.1): amp::Transposer, Source/AmpTranspose.h, in a small
# program of its own (Tests/amp_transpose.cpp) built here with clang++, as Tests/amp_heap.py builds its own. No test
# copy of Live Room, no audio device, NO SOUND: nothing is played. The program makes its signals (sines; plucked
# strings, chords and a muted riff by Karplus-Strong, the same ones the design check made, random
# numbers and all; the design check is no longer in docs/: `git show ce8bf06:docs/transpose-design-check.py`), runs them through the transposer in pieces of 1, 32, 64 and of every length from 1 to 64, and
# prints what it measured. This file holds what the figures must be, and the design check's own figures (kept below
# as that script printed them, 2026-12-12) to put beside them.
#
#   - pitch: within 3 cents of 2^(st/12) at -12, -5, -2, -1, +2, +7, +12, on sines and plucked strings
#   - clean: a sine comes out a sine; plucked strings and power chords at -1 to -5 with no forced splice
#   - the delay the tap adds, least, most and average, under the plan's bounds; the riff's attacks within 5 ms
#   - 0 is untouched: the same bits, and not active
#   - bad and awkward input: finite, no denormals, no larger than 1.5 times what went in
#   - no heap call on the processing thread; what a piece of 64 costs, on average and at worst
#   - no click when the shift is changed; no tap ever nearer the newest sample than the cubic needs
#   - the same bits however the samples are cut into pieces
#
# It also writes .wav files for the owner's ears into build-art/transpose-listen/ (not in git; another folder with
# --listen-to <folder>, none with --no-listen). They are made-up strings, not a guitar. With --take <file.wav> it makes
# the same renders from that one file (a dry guitar take, mono or its first channel, 48 kHz), which it only reads. It
# reads no other recording and nothing of the band's.
#
#   python3 Tests/amp_transpose.py [--no-listen] [--listen-to <folder>] [--take <file.wav>]
import json, os, random, re, struct, subprocess, sys, tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WIN = sys.platform == 'win32'   # (Windows: docs/windows-port-plan.md 6.2, step W3; every Windows form below is behind this, the Mac's lines are as they were)
# The bar for the worst piece (the least of three runs' worst, in microseconds). The Mac's is 40: 3 % of a block of 64. On Windows
# (step W5, 2026-12-16; the owner's Ryzen 5 3600X, clang 19.1.5 with /arch:AVX2, the app's Release options) that bar failed in
# 5 of 6 full runs, never in the same rows: one row of twelve (48.9 us) in the first run of step W3 and none in its rerun, then
# 1, 2, 4 and 5 rows in four runs of step W5. Then `transpose measure` six times over (72 rows of a shift that does work):
# the worst was 16 us at the median, 52 at the 90th percentile, 65 at the 99th and 65 at most (11 of 72 over 40), and with the
# measuring thread raised to THREAD_PRIORITY_HIGHEST and kept from a low clock, as amp_bench's is, 19, 47, 60 and 60 (16 of 72
# over 40): raising the thread changed nothing, so it is not scheduling that a program can ask away, and it was left as it was.
# In every one of those rows the 99.9th percentile of a piece stayed at 8 to 11 us and the average at 1 to 3.5 us (the bars
# for those are unchanged and passed): it is the odd piece of 15000 that meets something of Windows' and takes 40 to 66 us, and
# no row's work is slower. A piece of 100 us is 7.5 % of a block of 64 (1333 us). The Windows bar is the widest worst seen in
# any run (66.2) with half as much again.
WORST_BAR = 100 if sys.platform == 'win32' else 40
if WIN:
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import win_tools
    WORK = os.environ.get('LIVEROOM_TEST_DIR', os.path.join(tempfile.gettempdir(), 'liveroom-tests')) + '/amp-transpose'
else:
    WORK = os.environ.get('LIVEROOM_TEST_DIR', os.path.join(os.environ.get('TMPDIR', '/tmp'), 'liveroom-tests')) + '/amp-transpose'
LISTEN = REPO + '/build-art/transpose-listen'
SHIFTS = (-12, -5, -2, -1, 2, 7, 12)
PIECE_MICROS = 64 / 48000 * 1e6        # 1333 microseconds: the time a piece of 64 has
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def told(what, detail=''):
    print('  --    ' + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()

# What the design check printed (sine, pluck, chord, riff), 2026-12-12: the plan's figures come from it. The check
# itself (the method in plain Python) has left docs/ and is in git: `git show ce8bf06:docs/transpose-design-check.py`.
# DESIGN_CHECK holds what it printed, so nothing here needs it run again.
DESIGN_CHECK = '''
sine   82.4 Hz -12 st:  +0.00 cents, clean  83.8 dB, delay  2.49..14.62 ms mean  8.59, splices/s  41.7, worst match 1.000, searches 59
sine   82.4 Hz  -5 st:  +0.00 cents, clean  96.9 dB, delay  1.50..13.63 ms mean  7.54, splices/s  20.0, worst match 1.000, searches 35
sine   82.4 Hz  -2 st:  +0.00 cents, clean 109.8 dB, delay  0.93..13.06 ms mean  7.12, splices/s   8.3, worst match 1.000, searches 21
sine   82.4 Hz  -1 st:  +0.00 cents, clean 107.8 dB, delay  0.72..12.85 ms mean  7.11, splices/s   5.0, worst match 1.000, searches 16
sine   82.4 Hz  +2 st:  +0.00 cents, clean 109.2 dB, delay  0.33..12.47 ms mean  6.36, splices/s  10.0, worst match 1.000, searches 12
sine   82.4 Hz  +7 st:  +0.00 cents, clean  85.8 dB, delay  0.33..12.47 ms mean  6.39, splices/s  41.7, worst match 1.000, searches 51
sine   82.4 Hz +12 st:  +0.00 cents, clean  81.6 dB, delay  0.33..12.47 ms mean  6.40, splices/s  83.3, worst match 1.000, searches 100
sine  110.0 Hz -12 st:  +0.00 cents, clean  83.7 dB, delay  2.49..11.58 ms mean  7.04, splices/s  55.0, worst match 1.000, searches 72
sine  110.0 Hz  -5 st:  +0.00 cents, clean  89.8 dB, delay  1.50..10.59 ms mean  6.05, splices/s  28.3, worst match 1.000, searches 41
sine  110.0 Hz  -2 st:  +0.00 cents, clean 103.1 dB, delay  0.93..10.02 ms mean  5.44, splices/s  13.3, worst match 1.000, searches 22
sine  110.0 Hz  -1 st:  +0.00 cents, clean 104.8 dB, delay  0.72.. 9.81 ms mean  5.08, splices/s   5.0, worst match 1.000, searches 15
sine  110.0 Hz  +2 st:  +0.00 cents, clean 104.4 dB, delay  0.33.. 9.42 ms mean  4.88, splices/s  13.3, worst match 1.000, searches 16
sine  110.0 Hz  +7 st:  +0.00 cents, clean  79.4 dB, delay  0.33.. 9.42 ms mean  4.88, splices/s  55.0, worst match 1.000, searches 67
sine  110.0 Hz +12 st:  +0.00 cents, clean 103.9 dB, delay  0.33.. 9.42 ms mean  4.88, splices/s 110.0, worst match 1.000, searches 132
sine  329.6 Hz -12 st:  +0.00 cents, clean  59.7 dB, delay  2.50.. 8.56 ms mean  5.53, splices/s  83.3, worst match 1.000, searches 104
sine  329.6 Hz  -5 st:  +0.00 cents, clean  74.2 dB, delay  1.49.. 4.52 ms mean  3.00, splices/s  81.7, worst match 1.000, searches 101
sine  329.6 Hz  -2 st:  +0.00 cents, clean  93.5 dB, delay  0.92.. 3.96 ms mean  2.44, splices/s  36.7, worst match 1.000, searches 45
sine  329.6 Hz  -1 st:  +0.00 cents, clean  94.5 dB, delay  0.71.. 3.74 ms mean  2.22, splices/s  18.3, worst match 1.000, searches 24
sine  329.6 Hz  +2 st:  +0.00 cents, clean  93.6 dB, delay  0.33.. 3.37 ms mean  1.85, splices/s  40.0, worst match 1.000, searches 48
sine  329.6 Hz  +7 st:  +0.00 cents, clean  70.6 dB, delay  0.33.. 6.40 ms mean  3.37, splices/s  81.7, worst match 1.000, searches 100
sine  329.6 Hz +12 st:  +0.00 cents, clean  61.8 dB, delay  0.33.. 6.40 ms mean  3.37, splices/s 165.0, worst match 1.000, searches 197
pluck   82.4 Hz -12 st:  +0.00 cents, delay  2.50..14.62 ms mean  8.58, lags [583], worst match 0.989, forced 0 of 37
pluck   82.4 Hz  -5 st:  +0.00 cents, delay  1.49..13.63 ms mean  7.48, lags [582, 583], worst match 0.989, forced 0 of 18
pluck   82.4 Hz  -2 st:  +0.00 cents, delay  0.93..13.06 ms mean  7.20, lags [582, 583], worst match 0.991, forced 0 of 8
pluck   82.4 Hz  -1 st:  +0.00 cents, delay  0.71..12.85 ms mean  7.03, lags [582, 583], worst match 0.993, forced 0 of 4
pluck   82.4 Hz  +2 st:  +0.00 cents, delay  0.33..12.47 ms mean  6.36, lags [582, 583], worst match 0.989, forced 0 of 9
pluck   82.4 Hz  +7 st:  +0.00 cents, delay  0.33..12.47 ms mean  6.43, lags [582, 583], worst match 0.990, forced 0 of 36
pluck   82.4 Hz +12 st:  +0.00 cents, delay  0.34..12.46 ms mean  6.42, lags [582, 583], worst match 0.991, forced 0 of 74
pluck  146.8 Hz -12 st:  +0.00 cents, delay  2.49.. 9.28 ms mean  5.89, lags [326], worst match 0.994, forced 0 of 66
pluck  146.8 Hz  -5 st:  +0.00 cents, delay  1.49.. 8.30 ms mean  4.91, lags [326, 327], worst match 0.994, forced 0 of 33
pluck  146.8 Hz  -2 st:  +0.00 cents, delay  0.93.. 7.73 ms mean  4.32, lags [326, 327], worst match 0.994, forced 0 of 15
pluck  146.8 Hz  -1 st:  +0.00 cents, delay  0.71.. 7.52 ms mean  4.12, lags [326, 327], worst match 0.995, forced 0 of 7
pluck  146.8 Hz  +2 st:  +0.00 cents, delay  0.33.. 7.14 ms mean  3.77, lags [326, 327], worst match 0.995, forced 0 of 16
pluck  146.8 Hz  +7 st:  +0.00 cents, delay  0.33.. 7.14 ms mean  3.74, lags [326, 327], worst match 0.994, forced 0 of 65
pluck  146.8 Hz +12 st:  +0.00 cents, delay  0.34.. 7.13 ms mean  3.73, lags [326], worst match 0.995, forced 0 of 132
pluck  329.6 Hz -12 st:  +0.00 cents, delay  2.49.. 8.56 ms mean  5.54, lags [291], worst match 1.000, forced 0 of 74
pluck  329.6 Hz  -5 st:  +0.00 cents, delay  1.49.. 4.52 ms mean  3.01, lags [145, 146], worst match 0.998, forced 0 of 75
pluck  329.6 Hz  -2 st:  +0.00 cents, delay  0.93.. 3.96 ms mean  2.45, lags [145, 146], worst match 0.998, forced 0 of 33
pluck  329.6 Hz  -1 st:  +0.00 cents, delay  0.71.. 3.75 ms mean  2.23, lags [145, 146], worst match 0.998, forced 0 of 17
pluck  329.6 Hz  +2 st:  +0.00 cents, delay  0.33.. 3.36 ms mean  1.85, lags [145, 146], worst match 0.998, forced 0 of 36
pluck  329.6 Hz  +7 st:  +0.00 cents, delay  0.33.. 6.40 ms mean  3.36, lags [291], worst match 1.000, forced 0 of 74
pluck  329.6 Hz +12 st:  +0.00 cents, delay  0.34.. 6.39 ms mean  3.36, lags [291], worst match 1.000, forced 0 of 148
E5 (E2+B2+E3), longest jump 13.0 ms,  -5 st: delay  2.20..14.34 ms mean  8.17, jumps (ms) [12.1], match mean 0.661 worst 0.560, forced 18 of 18
E5 (E2+B2+E3), longest jump 13.0 ms,  -2 st: delay  1.63..13.77 ms mean  7.96, jumps (ms) [12.1], match mean 0.703 worst 0.583, forced 8 of 8
E5 (E2+B2+E3), longest jump 13.0 ms,  -1 st: delay  1.42..13.56 ms mean  7.80, jumps (ms) [12.1], match mean 0.736 worst 0.714, forced 4 of 4
E5 (E2+B2+E3), longest jump 25.0 ms,  -5 st: delay  1.50..25.77 ms mean 13.36, jumps (ms) [24.3], match mean 0.997 worst 0.994, forced 0 of 9
E5 (E2+B2+E3), longest jump 25.0 ms,  -2 st: delay  0.93..25.21 ms mean 13.97, jumps (ms) [24.3], match mean 0.998 worst 0.996, forced 0 of 4
E5 (E2+B2+E3), longest jump 25.0 ms,  -1 st: delay  0.72..25.56 ms mean 14.64, jumps (ms) [24.3], match mean 0.997 worst 0.996, forced 0 of 2
A5 (A2+E3+A3), longest jump 13.0 ms,  -5 st: delay  1.34..15.25 ms mean  9.97, jumps (ms) [5.1, 5.2, 6.1, 9.1, 13.0], match mean 0.554 worst 0.456, forced 25 of 25
A5 (A2+E3+A3), longest jump 13.0 ms,  -2 st: delay  0.96..14.73 ms mean  9.97, jumps (ms) [5.2, 6.2, 9.1, 13.0], match mean 0.540 worst 0.354, forced 10 of 10
A5 (A2+E3+A3), longest jump 13.0 ms,  -1 st: delay  4.57..14.06 ms mean 10.11, jumps (ms) [5.1, 9.1, 13.0], match mean 0.558 worst 0.434, forced 6 of 6
A5 (A2+E3+A3), longest jump 25.0 ms,  -5 st: delay  1.49..19.69 ms mean 10.42, jumps (ms) [18.2], match mean 0.993 worst 0.987, forced 0 of 12
A5 (A2+E3+A3), longest jump 25.0 ms,  -2 st: delay  0.93..19.12 ms mean  9.89, jumps (ms) [18.2], match mean 0.993 worst 0.987, forced 0 of 6
A5 (A2+E3+A3), longest jump 25.0 ms,  -1 st: delay  0.71..19.56 ms mean  9.68, jumps (ms) [18.2], match mean 0.991 worst 0.988, forced 0 of 3
D5 (D3+A3+D4), longest jump 13.0 ms,  -5 st: delay  5.10..15.32 ms mean 11.38, jumps (ms) [3.8, 4.0, 4.4, 4.5, 6.8], match mean 0.564 worst 0.458, forced 33 of 33
D5 (D3+A3+D4), longest jump 13.0 ms,  -2 st: delay  4.29..14.73 ms mean 11.01, jumps (ms) [4.0, 4.3, 4.4, 4.5, 6.8], match mean 0.575 worst 0.446, forced 16 of 16
D5 (D3+A3+D4), longest jump 13.0 ms,  -1 st: delay  3.90..14.39 ms mean 10.18, jumps (ms) [4.0, 4.2, 4.3, 6.8, 9.1], match mean 0.565 worst 0.460, forced 7 of 7
D5 (D3+A3+D4), longest jump 25.0 ms,  -5 st: delay  1.48..15.13 ms mean  8.30, jumps (ms) [13.6], match mean 0.991 worst 0.984, forced 0 of 17
D5 (D3+A3+D4), longest jump 25.0 ms,  -2 st: delay  0.92..14.56 ms mean  7.87, jumps (ms) [13.6], match mean 0.989 worst 0.977, forced 0 of 7
D5 (D3+A3+D4), longest jump 25.0 ms,  -1 st: delay  0.71..14.33 ms mean  7.37, jumps (ms) [13.6], match mean 0.991 worst 0.988, forced 0 of 3
E2 single -2 st, back to the shortest delay at an attack: no  | attacks late by   ?   8.1  7.5  7.4 10.3 10.5   ?  14.0  2.3 ms (worst 14.0) | forced 0 of 11, resets 0
E2 single -2 st, back to the shortest delay at an attack: yes | attacks late by   ?   8.1  4.6  4.5 10.2  4.2  4.5   ?    ?  ms (worst 10.2) | forced 0 of 10, resets 4
E2 single -5 st, back to the shortest delay at an attack: no  | attacks late by 11.9  4.0 13.6 22.5 15.8 27.2  2.0   ?  22.0 ms (worst 27.2) | forced 3 of 25, resets 0
E2 single -5 st, back to the shortest delay at an attack: yes | attacks late by  3.3  4.5  4.0  6.5  3.3  2.8  8.9   ?   5.1 ms (worst 8.9) | forced 0 of 18, resets 9
E2 single +2 st, back to the shortest delay at an attack: no  | attacks late by   ?    ?    ?   2.3  7.8  4.5 13.9 23.7   ?  ms (worst 23.7) | forced 3 of 8, resets 0
E2 single +2 st, back to the shortest delay at an attack: yes | attacks late by   ?    ?    ?   7.4  3.2  3.0  4.7  4.5 11.3 ms (worst 11.3) | forced 10 of 20, resets 9
E5 chord -2 st, back to the shortest delay at an attack: no  | attacks late by 15.8  3.9 19.2  8.0 22.4 10.5 26.0  3.2 18.4 ms (worst 26.0) | forced 1 of 6, resets 0
E5 chord -2 st, back to the shortest delay at an attack: yes | attacks late by  2.7  2.7  2.6  4.5  2.5  2.6  2.8  2.5  2.5 ms (worst 4.5) | forced 0 of 5, resets 9
E5 chord -5 st, back to the shortest delay at an attack: no  | attacks late by  9.9 19.6 17.7 23.1 15.3 24.8  3.5 11.5 20.7 ms (worst 24.8) | forced 7 of 19, resets 0
E5 chord -5 st, back to the shortest delay at an attack: yes | attacks late by  2.9  3.1  3.2  3.2  2.9  2.9  3.1  2.9  2.9 ms (worst 3.2) | forced 0 of 10, resets 9
E5 chord +2 st, back to the shortest delay at an attack: no  | attacks late by 21.3  7.7 15.9  2.2 18.1  4.4 12.9 20.9  6.7 ms (worst 21.3) | forced 3 of 8, resets 0
E5 chord +2 st, back to the shortest delay at an attack: yes | attacks late by  2.7  2.6  2.6  3.7  2.6  2.6  2.8  2.9  3.0 ms (worst 3.7) | forced 10 of 20, resets 9
'''
FREQ = {82.4: 82.41, 110.0: 110.0, 146.8: 146.83, 329.6: 329.63}

def design_check():
    """the design check's rows, keyed as the program's are: (test, what or f, st, longest jump, attack)"""
    rows = {}
    for line in DESIGN_CHECK.strip().splitlines():
        m = re.match(r'sine +([\d.]+) Hz +([-+]?\d+) st: +([-+\d.]+) cents, clean +([\d.]+) dB, delay +([\d.]+)\.\. *([\d.]+) ms mean +([\d.]+), .*worst match ([\d.]+), searches (\d+)', line)
        if m:
            rows[('sine', FREQ[float(m[1])], int(m[2]), 25, 0)] = dict(cents=float(m[3]), clean=float(m[4]), least=float(m[5]), most=float(m[6]), mean=float(m[7]), matchWorst=float(m[8]), searches=int(m[9])); continue
        m = re.match(r'pluck +([\d.]+) Hz +([-+]?\d+) st: +([-+\d.]+) cents, delay +([\d.]+)\.\. *([\d.]+) ms mean +([\d.]+), .*worst match ([\d.]+), forced (\d+) of (\d+)', line)
        if m:
            rows[('pluck', FREQ[float(m[1])], int(m[2]), 25, 0)] = dict(cents=float(m[3]), least=float(m[4]), most=float(m[5]), mean=float(m[6]), matchWorst=float(m[7]), under09=int(m[8]), splices=int(m[9])); continue
        m = re.match(r'(\w\d) .*longest jump +([\d.]+) ms, +([-+]?\d+) st: delay +([\d.]+)\.\. *([\d.]+) ms mean +([\d.]+), .*match mean ([\d.]+) worst ([\d.]+), forced (\d+) of (\d+)', line)
        if m:
            rows[('chord', m[1], int(m[3]), int(float(m[2])), 0)] = dict(least=float(m[4]), most=float(m[5]), mean=float(m[6]), matchMean=float(m[7]), matchWorst=float(m[8]), under09=int(m[9]), splices=int(m[10])); continue
        m = re.match(r'(E\d \w+) ([-+]?\d+) st, .*: (yes|no) +\| attacks late by (.*) ms \(worst ([\d.]+)\) \| forced (\d+) of (\d+), resets (\d+)', line)
        if m:
            late = [None if v == '?' else float(v) for v in m[4].split()]
            rows[('riff', m[1], int(m[2]), 25, int(m[3] == 'yes'))] = dict(late=late, worstLate=float(m[5]), under09=int(m[6]), splices=int(m[7]), attacks=int(m[8])); continue
        raise SystemExit('a line of the design check was not read: ' + line)
    return rows

def build():
    out = WORK + '/transpose'
    sources = [REPO + '/Tests/amp_transpose.cpp', REPO + '/Source/AmpTranspose.h']
    if WIN:
        # (the same compiler and the Mac's own options, through clang++.exe; Microsoft's runtime linked in, and its
        #  word about fopen, which is no warning of ours, switched off)
        out += '.exe'
        clang = [win_tools.clangxx(), '-std=c++20', '-D_CRT_SECURE_NO_WARNINGS', '-fms-runtime-lib=static'] + win_tools.APP_ARCH_CLANGXX   # (for AVX2, as the app is: the plan's 2.5.1)
    else:
        clang = ['clang++', '-std=c++20', '-mmacosx-version-min=12.0']
    if os.path.exists(out) and os.path.getmtime(out) > max(os.path.getmtime(s) for s in sources): return out
    # (as Tests/amp_heap.py compiles; warnings on, and none is expected)
    done = subprocess.run(clang + ['-O3', '-DNDEBUG', '-Wall', '-Wextra', '-Wshadow', '-Wconversion', '-Wno-sign-conversion',
                           '-I', REPO + '/Source', sources[0], '-o', out], capture_output=True, text=True)
    if done.returncode != 0: sys.exit('the program did not compile\n' + done.stderr[-3000:])
    check('the program compiles with no warning', done.stderr.strip() == '', done.stderr[-600:])
    return out

def wav_to_floats(path, out):
    """a .wav's first channel as raw 32-bit floats; 48 kHz only (the amp plays only there)"""
    data = open(path, 'rb').read()
    if data[:4] != b'RIFF' or data[8:12] != b'WAVE': sys.exit('--take: not a .wav file: ' + path)
    at, fmt, body = 12, None, None
    while at + 8 <= len(data):
        name, size = data[at:at + 4], struct.unpack('<I', data[at + 4:at + 8])[0]
        if name == b'fmt ': fmt = data[at + 8:at + 8 + size]
        if name == b'data': body = data[at + 8:at + 8 + size]
        at += 8 + size + (size & 1)
    if fmt is None or body is None: sys.exit('--take: no sound in ' + path)
    kind, channels, rate, _, frame, bits = struct.unpack('<HHIIHH', fmt[:16])
    if kind == 0xfffe and len(fmt) >= 26: kind = struct.unpack('<H', fmt[24:26])[0]
    if rate != 48000: sys.exit('--take: %s is at %d Hz; only 48 kHz is read' % (path, rate))
    n = len(body) // frame
    step = frame // channels
    if kind == 3 and bits == 32: values = [struct.unpack_from('<f', body, i * frame)[0] for i in range(n)]
    elif kind == 3 and bits == 64: values = [struct.unpack_from('<d', body, i * frame)[0] for i in range(n)]
    elif kind == 1 and bits in (16, 24, 32):
        full = float(1 << (bits - 1))
        values = [int.from_bytes(body[i * frame:i * frame + step], 'little', signed=True) / full for i in range(n)]
    else: sys.exit('--take: %s is a kind of .wav this does not read (format %d, %d bit)' % (path, kind, bits))
    open(out, 'wb').write(struct.pack('<%df' % n, *values))
    return n

if __name__ == '__main__':
    args = sys.argv[1:]
    listen_to = None if '--no-listen' in args else (args[args.index('--listen-to') + 1] if '--listen-to' in args else LISTEN)
    take = args[args.index('--take') + 1] if '--take' in args else None
    os.makedirs(WORK, exist_ok=True)
    program = build()
    out = subprocess.run([program, 'measure'], capture_output=True, text=True)
    rows = [json.loads(l) for l in out.stdout.splitlines() if l.startswith('{')]
    by = lambda t: [r for r in rows if r['test'] == t]
    check('the program ran to its end', out.returncode == 0 and len(by('done')) == 1, out.stderr[-600:])
    print('\nSource/AmpTranspose.h: longest jump %s; back to the shortest delay at an attack: %s'
          % (re.search(r'longestJumpMs = ([\d.]+)', open(REPO + '/Source/AmpTranspose.h').read())[1] + ' ms',
             re.search(r'backAtAnAttack = (\w+)', open(REPO + '/Source/AmpTranspose.h').read())[1]))

    print('\nThe signals are the design check\'s own')
    r1, r63 = random.Random(1), random.Random(63)
    rnd = by('random')[0]
    check('the made-up strings use Python\'s random numbers, number for number', rnd['seed1'] == [r1.uniform(-1, 1), r1.uniform(-1, 1)] and rnd['seed63'] == r63.uniform(-1, 1))

    measured = by('sine') + by('pluck') + by('every') + by('chord') + by('farthest') + by('riff')
    print('\n0 is untouched')
    z = by('zero')
    check('at 0 from the first piece: every sample the same bits, never active', z[0]['sameBits'] == 1 and z[0]['everActive'] == 0)
    for r in z[1:]:
        check('%s (pieces of %s): untouched again from 20 ms after, and not active' % (r['what'], r['pieces'] or '1 to 64'),
              r['shiftedBefore'] == 1 and r['lastTouched'] < 961 and r['inactiveBy'] <= 961 + 64 and r['activeAtEnd'] == 0,
              'last sample touched %d after the switch, not active by %d' % (r['lastTouched'], r['inactiveBy']))

    print('\nPitch (the rule: within 3 cents; design check 0.00)')
    for kind in ('sine', 'pluck'):
        for attack in (0, 1):
            these = [r for r in by(kind) if r['attack'] == attack]
            worst = max(these, key=lambda r: abs(r['cents']))
            check('%-5s x %d, step 8 %s: every one within 3 cents' % (kind, len(these), 'on ' if attack else 'off'), len(these) == 28 and abs(worst['cents']) <= 3.0,
                  'the worst %+.2f cents (%.2f Hz at %+d)' % (worst['cents'], worst['f'], worst['st']))

    these = by('every')
    worst, dirty = max(these, key=lambda r: abs(r['cents'])), min(these, key=lambda r: r['clean'])
    check('sine 110 Hz at every shift from -12 to +12 (%d): within 3 cents, everything else at least 40 dB below' % len(these), len(these) == 24 and abs(worst['cents']) <= 3.0 and dirty['clean'] >= 40.0,
          'the worst %+.2f cents (at %+d); the least clean %.1f dB (at %+d)' % (worst['cents'], worst['st'], dirty['clean'], dirty['st']))

    print('\nClean (a sine in: everything else at least 55 dB below it at -1 to -5, 40 dB at the other shifts)')
    for f in (82.41, 110.0, 329.63, 987.77):
        these = {r['st']: r for r in by('sine') if r['f'] == f and r['attack'] == 1}
        ok = all(these[st]['clean'] >= (55.0 if st in (-1, -2, -5) else 40.0) for st in SHIFTS)
        check('sine %7.2f Hz' % f, ok, '  '.join('%+d: %.1f' % (st, these[st]['clean']) for st in SHIFTS) + ' dB')
    for kind, name in (('pluck', 'plucked strings'), ('chord', 'power chords, jumps up to 25 ms')):
        these = [r for r in by(kind) if r['attack'] == 1 and r['st'] in (-1, -2, -5) and r['lmax'] == 25]
        worst = min(these, key=lambda r: r['matchWorst'])
        check('%s at -1 to -5 (%d cases): no forced splice, every match at least 0.9' % (name, len(these)),
              all(r['forced'] == 0 and r['under09'] == 0 and r['matchWorst'] >= 0.9 for r in these),
              'forced %d of %d; the worst match %.3f (%s %.2f Hz at %+d)' % (sum(r['forced'] for r in these), sum(r['splices'] for r in these), worst['matchWorst'], worst['what'], worst['f'], worst['st']))
    these = [r for r in by('pluck') if r['attack'] == 1 and r['st'] in (-12, 2, 7, 12)]
    told('plucked strings at -12, +2, +7, +12 (not ruled)', 'forced %d of %d; the worst match %.3f' % (sum(r['forced'] for r in these), sum(r['splices'] for r in these), min(r['matchWorst'] for r in these)))
    these = [r for r in by('chord') if r['attack'] == 1 and r['lmax'] == 13]
    told('power chords with jumps up to 13 ms, for comparison (not ruled)', 'forced %d of %d; match on average %.2f to %.2f, the worst %.2f'
         % (sum(r['forced'] for r in these), sum(r['splices'] for r in these), min(r['matchMean'] for r in these), max(r['matchMean'] for r in these), min(r['matchWorst'] for r in these)))

    print('\nThe delay the tap adds, in ms: least .. most (average), while the note rings (step 8 on, as the amp has it)')
    def span(r): return '%.2f..%.2f (%.2f)' % (r['least'], r['most'], r['mean'])
    for kind, f, name, most, most12 in (('pluck', 82.41, 'low E', 14.0, 15.0), ('pluck', 110.0, 'A string', None, None), ('pluck', 146.83, 'D string', None, None), ('pluck', 329.63, 'high E', None, None)):
        these = {r['st']: r for r in by(kind) if r['f'] == f and r['attack'] == 1}
        text = '  '.join('%+d: %s' % (st, span(these[st])) for st in SHIFTS)
        if most is None: told('%-8s plucked' % name, text)
        else: check('%-8s plucked: at most %g ms (%g at -12)' % (name, most, most12), all(these[st]['most'] <= (most12 if st == -12 else most) for st in SHIFTS), text)
    for name in ('E5', 'A5', 'D5'):
        these = {r['st']: r for r in by('chord') if r['what'] == name and r['attack'] == 1 and r['lmax'] == 25}
        text = '  '.join('%+d: %s' % (st, span(these[st])) for st in (-5, -2, -1))
        if name == 'E5': check('E5 chord ringing: at most 27 ms', all(r['most'] <= 27.0 for r in these.values()), text)
        else: told('%s chord ringing' % name, text)
        short = {r['st']: r for r in by('chord') if r['what'] == name and r['attack'] == 1 and r['lmax'] == 13}
        told('%s chord ringing, jumps up to 13 ms' % name, '  '.join('%+d: %s' % (st, span(short[st])) for st in (-5, -2, -1)))
    def ceiling(r):     # Dmin (r) + Lmax + 4 ms
        ratio = 2 ** (r['st'] / 12)
        return (16 + (192 * (ratio - 1) if ratio > 1 else 0) + r['lmax'] * 48 + 192) / 48
    far = max(measured, key=lambda r: r['most'] - ceiling(r))
    check('anything (%d cases, noise among them): never more than Dmin + the longest jump + 4 ms' % len(measured), all(r['most'] <= ceiling(r) for r in measured),
          'the nearest to it: %s at %+d, %.2f ms of %.2f' % (far['what'], far['st'], far['most'], ceiling(far)))
    noise = {r['st']: r for r in by('farthest') if r['what'] == 'noise'}
    told('noise (nothing repeats: every splice forced)', '  '.join('%+d: %s' % (st, span(noise[st])) for st in SHIFTS))
    quiet = {r['st']: r for r in by('farthest') if r['what'] == 'silence'}
    check('silence: nothing searched, the tap stays near (under 11 ms; under 6 ms shifting down)', all(r['quiet'] == r['splices'] and r['most'] <= (6.0 if r['st'] < 0 else 11.0) for r in quiet.values()),
          '  '.join('%+d: %.2f' % (st, quiet[st]['most']) for st in SHIFTS))

    print('\nThe riff, eight muted hits a second: how late each attack comes out, in ms (the rule: every chord attack within 5 ms)')
    def lates(r): return ' '.join('  ? ' if l is None else '%4.1f' % l for l in r['late'])
    for r in by('riff'):
        text = '%s | splices %d, forced %d, under 0.9: %d, back at an attack %d times' % (lates(r), r['splices'], r['forced'], r['under09'], r['attacks'])
        name = '%-9s %+d, step 8 %s' % (r['what'], r['st'], 'on ' if r['attack'] else 'off')
        if r['attack'] and 'chord' in r['what']: check(name, all(l is not None and l <= 5.0 for l in r['late']), text)
        else: told(name, text)

    print('\nThe same bits however the samples are cut (pieces of 1, of 32, of 64, of every length from 1 to 64), and no tap pinned')
    cut = measured + by('switching') + by('storm')
    check('%d cases: the same bits' % len(cut), all(r['samePieces'] == 1 for r in cut), [r['what'] for r in cut if r['samePieces'] != 1][:5])
    pins = measured + by('switching') + by('storm') + by('numbers') + by('rates')
    check('%d cases: no tap was ever held back from the newest sample (pinned 0)' % len(pins), all(r['pinned'] == 0 for r in pins), [r.get('what') for r in pins if r['pinned'] != 0][:5])
    near = min(r['nearest'] for r in measured + by('switching') + by('storm'))
    check('the nearest any tap stood to the newest sample between samples: at least 14 samples (the cubic needs 2)', near >= 14.0, '%.2f samples' % near)

    print('\nBad and awkward input, 10 s each at -12, -2 and +12 (denormals flushed, as the amp\'s block has them)')
    for name in dict.fromkeys(r['what'] for r in by('numbers')):
        these = [r for r in by('numbers') if r['what'] == name and r['flushed'] == 1]
        check(name, len(these) == 3 and all(r['notFinite'] == 0 and r['denormal'] == 0 and r['largest'] <= 1.5 * r['largestIn'] for r in these),
              'not finite %d, denormal %d, largest out %.3g of %.3g in' % (sum(r['notFinite'] for r in these), sum(r['denormal'] for r in these), max(r['largest'] for r in these), these[0]['largestIn']))
    bare = [r for r in by('numbers') if r['flushed'] == 0]
    told('the sine at 1e-39 with denormals NOT flushed (the amp never runs so)', 'denormal samples out: %s of 480000' % ', '.join(str(r['denormal']) for r in bare))

    print('\nNo click when the shift is changed (the largest step from one sample to the next, against the steady sound\'s thereabouts; the rule: at most twice)')
    for r in by('switching'):
        check(r['what'], r['worstStep'] <= 2.0 and r['worstStepWhole'] <= 2.0 and r['finite'] == 1,
              '%d changes: %.2f times (against the largest step anywhere in the steady sounds: %.2f); splices %d, forced %d, back at an attack %d' % (r['changes'], r['worstStep'], r['worstStepWhole'], r['splices'], r['forced'], r['attacks']))
    s = by('storm')[0]
    check('five minutes of bursts, the shift changed %d times, +12 and -12 most of all: finite, no tap pinned, never beyond 1.5' % s['changes'],
          s['notFinite'] == 0 and s['pinned'] == 0 and s['largest'] <= 1.5 and s['nearest'] >= 14.0,
          'nearest %.2f samples, farthest %.2f ms, largest %.3f; splices %d (forced %d, quiet %d), searches %d' % (s['nearest'], s['farthestMs'], s['largest'], s['splices'], s['forced'], s['quiet'], s['searches']))

    print('\nNo heap call on the processing thread')
    h = by('heap')[0]
    if WIN: check('the count sees a new and a delete on that thread (Windows: Source/win/HeapCount.h; a 0 below means nothing without it)', h['aNewAndDeleteCounts'] >= 1, h['aNewAndDeleteCounts'])
    check('prepare and clear: none', h['preparing'] == 0, h['preparing'])
    check('%d pieces (64, 32, 1 to 64) of sine, strings, chords, noise and silence, the shift changed every 50 ms: none' % h['pieces'], h['firstPiece'] == 0 and h['heapCalls'] == 0,
          'first piece %d, all %d; the object is %d bytes, all of it its own' % (h['firstPiece'], h['heapCalls'], h['objectBytes']))

    print('\nWhat a piece of 64 costs, in microseconds (a piece has %.0f). 20 s of each, three times: the average; the worst piece' % PIECE_MICROS)
    print('        (the least of the three runs\' worst, which is the work itself; then the worst of all three, with whatever else the computer did)')
    for r in by('cost'):
        name = '%-15s %+3d' % (r['what'], r['st'])
        text = 'average %.3f (%.3f %%), worst %.1f (%.2f %%), worst of all three %.1f, 999 in 1000 under %.1f; searches %d' % (r['mean'], 100 * r['mean'] / PIECE_MICROS, r['worst'], 100 * r['worst'] / PIECE_MICROS, r['worstOfThree'], r['in1000'], r['searches'])
        if r['st'] == 0: check(name + ': no more than the copy (under 0.1)', r['mean'] < 0.1, text)
        else: check(name + ': average under %d %%, worst under %d' % (2 if abs(r['st']) == 12 else 1, WORST_BAR), r['mean'] < (0.02 if abs(r['st']) == 12 else 0.01) * PIECE_MICROS and r['worst'] < WORST_BAR, text)

    print('\nAliasing going up (told, not a rule yet): below 12 kHz, what is not within 12 Hz of a partial of the note, against all of it')
    for r in by('aliasing'):
        told('%-34s %+3d' % (r['what'], r['st']), 'the first 0.68 s: %.1f dB; from 0.3 s: %.1f dB' % (r['early'], r['later']))

    print('\nOther rates (the amp plays only at 48 kHz: only that the constants scale and nothing breaks)')
    for r in by('rates'):
        check('%d Hz, sine 110 at %+d' % (r['rate'], r['st']), abs(r['cents']) <= 3.0 and r['finite'] == 1, '%+.2f cents, clean %.1f dB, nearest %.1f samples, farthest %.2f ms' % (r['cents'], r['clean'], r['nearest'], r['farthestMs']))

    print('\nBeside the design check (git show ce8bf06:docs/transpose-design-check.py, plain Python in doubles; what it printed is kept here; the same signals, step 8 as each row says)')
    mine = {}
    for r in measured:
        mine[(r['test'], r['what'] if r['test'] in ('chord', 'riff') else r['f'], r['st'], r['lmax'], r['attack'])] = r
    close = {'cents': 0.05, 'clean': 1.0, 'least': 0.02, 'most': 0.02, 'mean': 0.02, 'matchWorst': 0.002, 'matchMean': 0.002, 'searches': 0, 'under09': 0, 'splices': 0, 'attacks': 0, 'worstLate': 0.06}
    gaps, held, groups = [], 0, {}
    for key, want in design_check().items():
        got = mine.get((key[0], key[1], key[2], key[3], key[4]))
        if got is None: gaps.append('%s: not measured' % (key,)); continue
        for name, value in want.items():
            if name == 'late':
                same = len(value) == len(got['late']) and all((a is None) == (b is None) and (a is None or abs(a - b) <= 0.06) for a, b in zip(value, got['late']))
                (gaps.append('%s late: design check %s, here %s' % (key, value, got['late'])) if not same else None)
            elif abs(got[name] - value) > close[name] + 1e-9: gaps.append('%s %s: design check %s, here %s' % (key, name, value, got[name]))
            else: held += 1
        groups[key[0]] = groups.get(key[0], 0) + 1
    check('%d rows of the design check (%s): every figure the same to its last printed digit or nearly' % (sum(groups.values()), ', '.join('%d %s' % (n, k) for k, n in groups.items())),
          not gaps, '%d figures held' % held if not gaps else '%d differ: %s' % (len(gaps), '; '.join(gaps[:8])))

    if listen_to is not None:
        print('\nFor the owner\'s ears (nothing is played): %s' % listen_to)
        os.makedirs(listen_to, exist_ok=True)
        done = subprocess.run([program, 'listen', listen_to], capture_output=True, text=True)
        files = [json.loads(l) for l in done.stdout.splitlines() if l.startswith('{')]
        if take is not None:
            name = re.sub(r'[^A-Za-z0-9]+', '_', os.path.splitext(os.path.basename(take))[0]).strip('_') or 'take'
            n = wav_to_floats(take, WORK + '/take.f32')
            told('read (only read) %s' % take, '%.1f s' % (n / 48000))
            more = subprocess.run([program, 'take', listen_to, name, WORK + '/take.f32'], capture_output=True, text=True)
            files += [json.loads(l) for l in more.stdout.splitlines() if l.startswith('{')]
            os.remove(WORK + '/take.f32')
        check('%d files written, none clipped' % len(files), len(files) >= 51 and all('error' not in f and os.path.getsize(f['file']) > 44 and f['largest'] < 1.0 for f in files),
              [f for f in files if 'error' in f or f.get('largest', 0) >= 1.0][:3] or '%.0f s in all' % sum(f['seconds'] for f in files))
        for f in files:
            if 'file' in f: print('          ' + f['file'])

    print('\n' + ('ALL PASS' if not fails else 'FAILED: %d' % len(fails)))
    sys.exit(1 if fails else 0)
