"""A Clone Hero / Moonscraper drum chart (.chart, pro drums) to a drum MIDI file Superior Drummer 3 plays as it is,
lined up with your own copy of the song (owner, 2026-12-22: hear a song with different drum kits).

    python3 -I tools/chart-to-midi/chart_to_midi.py <notes.chart> <out.mid>
        [--difficulty Expert]            which chart: Expert (default), Hard, Medium, Easy
        [--offset SECONDS]               move every hit this much later (earlier if negative)
        [--align SONG]                   find the offset against your own recording of the song (needs numpy and
                                         soundfile, e.g. stem-trial's venv), and show it every 40 s (drift)
A Clone Hero folder with its own song.ogg needs none of this: Live Room's Import Clone Hero song... takes the folder.

What is written: one track, format 0, 960 ticks a beat at a steady 120 BPM, so a tick is exactly 1/1920 s and every
hit lands at its real time in the song (the chart's own tempo map, which follows the record, is used to work that
time out and is not written). Notes on MIDI channel 10, as General MIDI drums, which Superior Drummer's default map
reads:
    kick 36; snare 38; yellow cymbal: hi-hat closed 42 (a chart does not say open or closed); blue cymbal: ride 51;
    green cymbal: crash 49; yellow, blue and green toms: 48, 45, 43. 2x kick: 36 too.
    Velocity: 96; accented 120; ghost 50. Each hit 60 ms long.

The .chart format: [SyncTrack] holds "tick = B milliBPM" and "tick = TS n"; [<Difficulty>Drums] holds
"tick = N lane length": 0 kick, 1 red, 2 yellow, 3 blue, 4 green, 32 2x kick, 66/67/68 mark yellow/blue/green as
cymbals (pro drums; unmarked they are toms), 34-38 accent and 40-44 ghost of lanes 0-4. "S" lines are star power.
"""
import argparse, re, struct, sys

GREEN_TOM, BLUE_TOM, YELLOW_TOM = 43, 45, 48
NOTE = {'kick': 36, 'snare': 38, 'hihat': 42, 'ride': 51, 'crash': 49, 'tom_y': YELLOW_TOM, 'tom_b': BLUE_TOM, 'tom_g': GREEN_TOM}
VELOCITY = {'normal': 96, 'accent': 120, 'ghost': 50}
TICKS_PER_BEAT, BPM = 960, 120.0
LENGTH_S = 0.060


def sections(text):
    out, name, body = {}, None, []
    for line in text.replace('\ufeff', '').splitlines():
        line = line.strip()
        if line.startswith('[') and line.endswith(']'):
            name, body = line[1:-1], []
        elif line == '{':
            continue
        elif line == '}':
            if name is not None: out[name] = body
            name = None
        elif name is not None and line:
            body.append(line)
    return out


def read_chart(path, difficulty):
    s = sections(open(path, encoding='utf-8-sig').read())
    song = dict(re.match(r'(\w+)\s*=\s*"?(.*?)"?$', l).groups() for l in s.get('Song', []) if '=' in l)
    resolution = int(song.get('Resolution', 192))
    offset = float(song.get('Offset', 0) or 0)
    tempos = []
    for l in s.get('SyncTrack', []):
        m = re.match(r'(\d+)\s*=\s*B\s+(\d+)', l)
        if m: tempos.append((int(m.group(1)), int(m.group(2)) / 1000.0))
    tempos.sort()
    if not tempos or tempos[0][0] != 0: tempos.insert(0, (0, 120.0))
    lanes = {}
    for l in s.get(difficulty + 'Drums', []):
        m = re.match(r'(\d+)\s*=\s*N\s+(\d+)\s+\d+', l)
        if m: lanes.setdefault(int(m.group(1)), set()).add(int(m.group(2)))
    return resolution, offset, tempos, lanes


def seconds_of(tick, resolution, tempos):
    t, s = 0, 0.0
    for i, (at, bpm) in enumerate(tempos):
        end = tempos[i + 1][0] if i + 1 < len(tempos) else None
        if end is None or tick < end:
            return s + (tick - at) / resolution * 60.0 / bpm
        s += (end - at) / resolution * 60.0 / bpm


def hits(resolution, offset, tempos, lanes):
    """[(seconds, piece, how)] in time order"""
    out = []
    for tick, set_ in sorted(lanes.items()):
        t = seconds_of(tick, resolution, tempos) + offset
        def how(lane):
            return 'accent' if 34 + lane in set_ else 'ghost' if 40 + lane in set_ else 'normal'
        if 0 in set_ or 32 in set_: out.append((t, 'kick', how(0)))
        if 1 in set_: out.append((t, 'snare', how(1)))
        if 2 in set_: out.append((t, 'hihat' if 66 in set_ else 'tom_y', how(2)))
        if 3 in set_: out.append((t, 'ride' if 67 in set_ else 'tom_b', how(3)))
        if 4 in set_: out.append((t, 'crash' if 68 in set_ else 'tom_g', how(4)))
    return out


def write_midi(path, hits_, shift):
    per_second = TICKS_PER_BEAT * BPM / 60.0
    events = []   # (tick, order, bytes): note-offs before note-ons at the same tick
    for t, piece, how in hits_:
        t += shift
        if t < 0: continue
        on = round(t * per_second); off = round((t + LENGTH_S) * per_second)
        events.append((on, 1, bytes([0x99, NOTE[piece], VELOCITY[how]])))
        events.append((off, 0, bytes([0x89, NOTE[piece], 0])))
    events.sort(key=lambda e: (e[0], e[1]))

    def vlq(n):
        b = [n & 0x7f]; n >>= 7
        while n: b.insert(0, 0x80 | (n & 0x7f)); n >>= 7
        return bytes(b)

    track = bytearray()
    track += vlq(0) + b'\xff\x51\x03' + round(60e6 / BPM).to_bytes(3, 'big')
    track += vlq(0) + b'\xff\x58\x04\x04\x02\x18\x08'
    name = b'Drums'
    track += vlq(0) + b'\xff\x03' + vlq(len(name)) + name
    last = 0
    for tick, _, data in events:
        track += vlq(tick - last) + data; last = tick
    track += vlq(0) + b'\xff\x2f\x00'
    with open(path, 'wb') as f:
        f.write(b'MThd' + struct.pack('>IHHH', 6, 0, 1, TICKS_PER_BEAT))
        f.write(b'MTrk' + struct.pack('>I', len(track)) + bytes(track))
    return sum(1 for e in events if e[1] == 1)


def align(hits_, song_wav):
    """the shift (s) that lines the chart up with a recording of the song: the chart's kicks against the song's low-end
    onsets and its snares and cymbals against its high-end onsets (spectral flux, 10 ms frames), searched over +-5 s;
    then the best shift in each 40 s of the song, which shows any drift. (An earlier version matched against separated
    kick and snare parts with a loose threshold, and reported a false 0 s on a recording 3.73 s off.)"""
    import numpy as np, soundfile as sf
    x, sr = sf.read(song_wav, dtype='float64', always_2d=True); x = x.mean(1)
    hop, win = int(sr / 100), 2048
    n = (len(x) - win) // hop
    frames = np.lib.stride_tricks.sliding_window_view(x, win)[::hop][:n] * np.hanning(win)
    S = np.log1p(np.abs(np.fft.rfft(frames, axis=1)) * 10)
    f = np.fft.rfftfreq(win, 1 / sr)

    def flux(lo, hi):
        b = S[:, (f >= lo) & (f < hi)]
        d = np.maximum(0, np.diff(b, axis=0, prepend=b[:1])).sum(1)
        d = np.maximum(d - np.convolve(d, np.ones(50) / 50, 'same'), 0)
        return d / (d.std() + 1e-12)

    low, high = flux(30, 120), flux(1500, 5000)

    def train(pieces, mask=None):
        t = np.zeros(n)
        for s, p, _ in hits_:
            if p in pieces and 0 <= int(s * 100) < n and (mask is None or mask[0] <= int(s * 100) < mask[1]): t[int(s * 100)] = 1
        return t

    def score(L, mask=None):
        a, b = max(0, -L), n - max(0, L)
        return float(np.dot(train({'kick'}, mask)[a:b], low[a + L:b + L]) +
                     np.dot(train({'snare', 'hihat', 'crash', 'ride'}, mask)[a:b], high[a + L:b + L]))

    lags = range(-500, 501)
    scores = [score(L) for L in lags]
    best = list(lags)[int(np.argmax(scores))]
    sharp = max(scores) / (np.median(scores) + 1e-12)
    drift = []
    for a in range(0, n, 4000):
        near = range(best - 30, best + 31)
        drift.append((a / 100.0, list(near)[int(np.argmax([score(L, (a, a + 4000)) for L in near]))] / 100.0))
    return best / 100.0, sharp, drift


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('chart'); ap.add_argument('out')
    ap.add_argument('--difficulty', default='Expert')
    ap.add_argument('--offset', type=float, default=0.0)
    ap.add_argument('--align', metavar='SONG', help='a recording of the song (wav, ogg, flac) to line the chart up with')
    a = ap.parse_args()
    resolution, offset, tempos, lanes = read_chart(a.chart, a.difficulty)
    h = hits(resolution, offset, tempos, lanes)
    if not h: sys.exit('no %s drums in %s' % (a.difficulty, a.chart))
    counts = {}
    for _, piece, _ in h: counts[piece] = counts.get(piece, 0) + 1
    print('%d hits: %s' % (len(h), ', '.join('%s %d' % kv for kv in sorted(counts.items()))))
    print('first hit %.3f s, last %.3f s; %d tempo changes' % (h[0][0], h[-1][0], len(tempos)))
    shift = a.offset
    if a.align:
        whole, sharp, drift = align(h, a.align)
        print('lined up: the chart moves %+.2f s to meet the song (best match %.1f times the typical one; under 2 is a guess)' % (whole, sharp))
        print('best shift in each 40 s: ' + ', '.join('%d s %+.2f' % (t, d) for t, d in drift))
        shift += whole
    n = write_midi(a.out, h, shift)
    print('wrote %s: %d notes, shifted %+.3f s' % (a.out, n, shift))


if __name__ == '__main__':
    main()
