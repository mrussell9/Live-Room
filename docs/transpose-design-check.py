# The design check behind docs/nam-plan.md section 5c (Transpose). NOT the product and NOT a test: plain Python,
# no audio device, no sound, nothing of the app. It is the plan's rules written out so that they could be measured
# before anything was built, and so that the C++ (Source/AmpTranspose.h) can be held against them. Made-up signals
# only (sines, plucked strings by Karplus-Strong); nobody has listened to it. Delete it once Tests/amp_transpose.py
# holds the same figures from the real code.
#
#   python3 docs/transpose-design-check.py sine|pluck|chord|riff     (a minute or two each)
#
# One read tap on a ring of the input, moving at the pitch ratio. When it has fallen a whole repeat of the sound
# behind (down) or has caught the input up (up), it jumps by that repeat, found by correlation, under a short
# crossfade. At a picked attack it goes back to the shortest delay.
import math, sys, random
FS = 48000.0
RING = 8192; MASK = RING - 1

def shifter(x, st, LMAX=1200, X=192, NWIN=384, SGOOD=0.93, DEC=4, LFLOOR=96, GAP=96, QUIET=1e-3, RESET=False, log=None):
    r = 2.0 ** (st / 12.0)
    ring = [0.0] * RING
    up = r > 1.0
    dmin = 16.0 + (X * (r - 1.0) if up else 0.0)
    llo = int(max(LFLOOR, (X + GAP) * abs(1.0 - r)))
    d = dmin + (llo if up else 0.0)
    dB = 0.0; fade = 0     # fade: samples left of the crossfade to tap B
    want = llo
    out = []; delays = []; splices = []
    def rd(w, dd):
        pos = w - 1 - dd
        i = math.floor(pos); f = pos - i
        a = ring[(i - 1) & MASK]; b = ring[i & MASK]; c = ring[(i + 1) & MASK]; e = ring[(i + 2) & MASK]
        return b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - e + f * (3 * (b - c) + e - a)))
    def search(w, dd, lo, hi, forward, forced):
        # windows of NWIN samples ending at the tap's place p, and at p + L (down) or p - L (up).
        # Returns (lag, score, found): found is False when there is no peak inside the range that is good enough.
        p = w - 1 - int(dd)
        def dec(end, n):
            v = []
            s = end - n * DEC + 1
            for k in range(n):
                b = s + k * DEC
                v.append(ring[b & MASK] + ring[(b + 1) & MASK] + ring[(b + 2) & MASK] + ring[(b + 3) & MASK])
            return v
        nc = NWIN // DEC
        A = dec(p, nc); ea = sum(a * a for a in A)
        if ea < nc * 16 * QUIET * QUIET: return float(lo), 1.0, True      # quiet: any place will do, the nearest one
        ks = list(range(lo // DEC * DEC, hi + 1, DEC)); ks = [k for k in ks if k >= lo]
        sc = []
        for L in ks:
            B = dec(p + L if forward else p - L, nc)
            eb = sum(b * b for b in B)
            sc.append(sum(a * b for a, b in zip(A, B)) / math.sqrt(ea * eb + 1e-12))
        if not sc: return float(lo), 0.0, forced
        best = max(sc)
        pick = None
        for i in range(1, len(ks) - 1):
            if sc[i] >= best - 0.05 and sc[i] >= SGOOD - 0.1 and sc[i - 1] <= sc[i] >= sc[i + 1]:
                pick = i; break
        if pick is None:
            if not forced: return 0.0, best, False
            pick = sc.index(best)
        A = [ring[(p - NWIN + 1 + k) & MASK] for k in range(NWIN)]; ea = sum(a * a for a in A)
        def full(L):
            q = p + L if forward else p - L
            B = [ring[(q - NWIN + 1 + k) & MASK] for k in range(NWIN)]; eb = sum(b * b for b in B)
            return sum(a * b for a, b in zip(A, B)) / math.sqrt(ea * eb + 1e-12)
        cand = list(range(max(lo, ks[pick] - DEC), min(hi, ks[pick] + DEC) + 1))
        fs_ = [full(L) for L in cand]
        j = fs_.index(max(fs_)); L = float(cand[j]); sbest = fs_[j]
        if 0 < j < len(cand) - 1:
            a, b, c = fs_[j - 1], fs_[j], fs_[j + 1]; den = a - 2 * b + c
            if den < 0: L += 0.5 * (a - c) / den
        elif not forced:
            return 0.0, sbest, False      # the peak is at the edge of what can be reached yet: wait for it
        if sbest < SGOOD and not forced: return 0.0, sbest, False
        return L, sbest, True
    w = 0; searches = 0; lastOn = -10**9; resets = []
    DON = int(max(112, (dmin + llo) if up else 112)); XON = 96; xlen = X
    for n, v in enumerate(x):
        ring[w & MASK] = v; w += 1
        d += 1.0 - r
        if fade > 0:
            dB += 1.0 - r
            g = 0.5 - 0.5 * math.cos(math.pi * (1.0 - (fade - 1) / xlen))
            y = rd(w, d) * (1.0 - g) + rd(w, dB) * g
            fade -= 1
            if fade == 0: d = dB
        else:
            y = rd(w, d)
            fired = False
            if RESET and (n & 15) == 0 and n - lastOn > 1440 and d > DON + 96:
                en = sum(ring[(w - 1 - k) & MASK] ** 2 for k in range(64)) / 64.0
                eb = sum(ring[(w - 1 - 160 - k) & MASK] ** 2 for k in range(256)) / 256.0
                if en > 6.0 * eb + 1e-5:
                    dB = float(DON); fade = XON; xlen = XON; lastOn = n; resets.append(n); fired = True; want = llo
            if fired: pass
            elif not up and d - dmin >= want:
                avail = int(d - dmin); hi = min(avail, LMAX); forced = avail >= LMAX
                L, sc_, found = search(w, d, llo, hi, True, forced); searches += 1
                if found:
                    dB = d - L; fade = X; xlen = X; splices.append((n, L, sc_)); want = max(llo, int(L) + 8) if sc_ >= SGOOD else llo
                else:
                    want = avail + 48
            elif up and d <= dmin:
                L, sc_, found = search(w, d, llo, LMAX, False, True); searches += 1
                dB = d + L; fade = X; xlen = X; splices.append((n, L, sc_))
        out.append(y); delays.append(d)
    if log is not None: log.extend(resets)
    return out, delays, splices, searches

def sine(f, secs): return [0.5 * math.sin(2 * math.pi * f * n / FS) for n in range(int(secs * FS))]
def pluck(f, secs, seed=1):
    # a plucked string (Karplus-Strong with a fractional delay), then a little one-pole low-pass, as a DI would give
    rnd = random.Random(seed); n0 = int(FS / f)   # (so a few cents off f: the check compares against the input, measured the same way)
    buf = [rnd.uniform(-1, 1) for _ in range(n0 + 1)]
    out = []; i = 0
    for n in range(int(secs * FS)):
        a = buf[i]; b = buf[(i + 1) % (n0 + 1)]
        out.append(a)
        new = 0.996 * 0.5 * (a + b)
        buf[i] = new; i = (i + 1) % (n0 + 1)
    return [0.6 * v for v in out]
def mix(*sigs): return [sum(v) / len(sigs) for v in zip(*sigs)]

def peakfreq(y, f0, a, b):
    seg = y[a:b]; n = len(seg)
    win = [0.5 - 0.5 * math.cos(2 * math.pi * k / (n - 1)) for k in range(n)]
    best = (0, 0)
    for c in [x * 1.0 for x in range(-30, 31)]:
        f = f0 * 2 ** (c / 1200.0); wv = 2 * math.pi * f / FS
        re = sum(s * wn * math.cos(wv * k) for k, (s, wn) in enumerate(zip(seg, win)))
        im = sum(s * wn * math.sin(wv * k) for k, (s, wn) in enumerate(zip(seg, win)))
        m = re * re + im * im
        if m > best[0]: best = (m, c)
    c0 = best[1]; best = (0, c0)
    for c in [c0 + k * 0.05 for k in range(-20, 21)]:
        f = f0 * 2 ** (c / 1200.0); wv = 2 * math.pi * f / FS
        re = sum(s * wn * math.cos(wv * k) for k, (s, wn) in enumerate(zip(seg, win)))
        im = sum(s * wn * math.sin(wv * k) for k, (s, wn) in enumerate(zip(seg, win)))
        m = re * re + im * im
        if m > best[0]: best = (m, c)
    return best[1]

def purity(y, f, a, b):
    # a sine in: how far below the sine everything else is (least squares fit of one sine at f)
    seg = y[a:b]; n = len(seg); wv = 2 * math.pi * f / FS
    cc = sum(math.cos(wv * k) ** 2 for k in range(n)); ss = sum(math.sin(wv * k) ** 2 for k in range(n)); cs = sum(math.cos(wv * k) * math.sin(wv * k) for k in range(n))
    yc = sum(s * math.cos(wv * k) for k, s in enumerate(seg)); ys = sum(s * math.sin(wv * k) for k, s in enumerate(seg))
    det = cc * ss - cs * cs; A = (yc * ss - ys * cs) / det; B = (ys * cc - yc * cs) / det
    res = sum((s - A * math.cos(wv * k) - B * math.sin(wv * k)) ** 2 for k, s in enumerate(seg)); tot = sum(s * s for s in seg)
    return 10 * math.log10(tot / max(res, 1e-20))

if __name__ == '__main__':
    which = sys.argv[1]
    if which == 'sine':
        for f in (82.41, 110.0, 329.63):
            for st in (-12, -5, -2, -1, 2, 7, 12):
                x = sine(f, 1.2); y, d, sp, se = shifter(x, st)
                r = 2 ** (st / 12); a, b = int(0.5 * FS), int(1.1 * FS)
                c = peakfreq(y, f * r, a, b); dd = d[a:b]
                print('sine %6.1f Hz %+3d st: %+6.2f cents, clean %5.1f dB, delay %5.2f..%5.2f ms mean %5.2f, splices/s %5.1f, worst match %.3f, searches %d'
                      % (f, st, c, purity(y, f * r * 2 ** (c / 1200), a, b), min(dd) / 48, max(dd) / 48, sum(dd) / len(dd) / 48, len([s for s in sp if a <= s[0] < b]) / ((b - a) / FS), min([s[2] for s in sp if s[0] >= a] or [0]), se))
                sys.stdout.flush()
    if which == 'pluck':
        for f in (82.41, 146.83, 329.63):
            for st in (-12, -5, -2, -1, 2, 7, 12):
                x = pluck(f, 1.2); y, d, sp, se = shifter(x, st)
                r = 2 ** (st / 12); a, b = int(0.3 * FS), int(0.9 * FS)
                c = peakfreq(y, f * r, a, b) - peakfreq(x, f, a, b); dd = d[a:b]
                lags = sorted(set(s[1] for s in sp if s[0] >= a))
                print('pluck %6.1f Hz %+3d st: %+6.2f cents, delay %5.2f..%5.2f ms mean %5.2f, lags %s, worst match %.3f, forced %d of %d'
                      % (f, st, c, min(dd) / 48, max(dd) / 48, sum(dd) / len(dd) / 48, [round(l, 1) for l in sorted(set(round(s[1]) for s in sp if s[0] >= a))][:6], min([s[2] for s in sp if s[0] >= a] or [0]), len([s for s in sp if s[2] < 0.9 and s[0] >= a]), len([s for s in sp if s[0] >= a])))
                sys.stdout.flush()
    if which == 'chord':
        for name, fs_ in (('E5 (E2+B2+E3)', (82.41, 123.47, 164.81)), ('A5 (A2+E3+A3)', (110.0, 164.81, 220.0)), ('D5 (D3+A3+D4)', (146.83, 220.0, 293.66))):
            for lmax in (624, 1200):
                for st in (-5, -2, -1):
                    x = mix(*[pluck(f, 1.2, seed=k + 1) for k, f in enumerate(fs_)]); y, d, sp, se = shifter(x, st, LMAX=lmax)
                    a, b = int(0.3 * FS), int(0.9 * FS); dd = d[a:b]
                    spw = [s for s in sp if s[0] >= a]
                    print('%s, longest jump %4.1f ms, %+3d st: delay %5.2f..%5.2f ms mean %5.2f, jumps (ms) %s, match mean %.3f worst %.3f, forced %d of %d'
                          % (name, lmax / 48, st, min(dd) / 48, max(dd) / 48, sum(dd) / len(dd) / 48, sorted(set(round(s[1] / 48, 1) for s in spw))[:5],
                             sum(s[2] for s in spw) / max(1, len(spw)), min([s[2] for s in spw] or [0]), len([s for s in spw if s[2] < 0.9]), len(spw)))
                    sys.stdout.flush()

    if which == 'riff':
        # eight palm-muted hits a second: how late each attack comes out, with and without going back to the shortest delay at an attack
        def muted(f, n, seed):
            rnd = random.Random(seed); N = int(FS / f); buf = [rnd.uniform(-1, 1) for _ in range(N + 1)]; out = []; i = 0
            for _ in range(n):
                a = buf[i]; b = buf[(i + 1) % (N + 1)]; out.append(a); buf[i] = 0.97 * 0.5 * (a + b); i = (i + 1) % (N + 1)
            return out
        step = int(FS / 8); hits = 10
        for name, fs_ in (('E2 single', (82.41,)), ('E5 chord', (82.41, 123.47, 164.81))):
            x = [0.0] * (step * hits + 2400)
            for h in range(hits):
                for k, f in enumerate(fs_):
                    for j, v in enumerate(muted(f, step, 7 * h + k)):
                        x[h * step + j] += 0.5 * v / len(fs_)
            for st in (-2, -5, 2):
                for reset in (False, True):
                    lg = []; y, d, sp, se = shifter(x, st, LMAX=1200, RESET=reset, log=lg)
                    late = []
                    for h in range(1, hits):
                        t0 = h * step
                        pk = max(abs(v) for v in x[t0:t0 + 480]); 
                        # the output's level just before the hit, and when it first rises well past it
                        before = max(abs(v) for v in y[t0 - 240:t0]); thr = max(0.5 * pk, 2.0 * before)
                        t = next((j for j in range(t0, t0 + 2400) if abs(y[j]) > thr), None)
                        tin = next(j for j in range(t0, t0 + 480) if abs(x[j]) > 0.5 * pk)
                        late.append(None if t is None else (t - tin) / 48.0)
                    ok = [l for l in late if l is not None]
                    print('%s %+d st, back to the shortest delay at an attack: %s | attacks late by %s ms (worst %.1f) | forced %d of %d, resets %d'
                          % (name, st, 'yes' if reset else 'no ', ' '.join('%4.1f' % l if l is not None else '  ? ' for l in late), max(ok), len([q for q in sp if q[2] < 0.9]), len(sp), len(lg)))
                    sys.stdout.flush()
