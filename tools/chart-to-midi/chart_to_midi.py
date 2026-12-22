"""A Clone Hero / Moonscraper drum chart (.chart, pro drums) to a drum MIDI file Superior Drummer 3 plays as it is,
lined up with your own copy of the song (owner, 2026-12-22: hear a song with different drum kits).

    python3 -I tools/chart-to-midi/chart_to_midi.py <notes.chart> <out.mid>
        [--difficulty Expert]            which chart: Expert (default), Hard, Medium, Easy
        [--offset SECONDS]               move every hit this much later (earlier if negative)
        [--align KICK.wav SNARE.wav]     find the offset: the chart's kick and snare against the song's own, as
                                         separated (needs numpy and soundfile, e.g. stem-trial's venv); reports how
                                         well they agree at the start, middle and end of the song (drift)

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


def align(hits_, kick_wav, snare_wav):
    """the shift (s) that lines the chart's kick and snare up with the separated ones; also the shift found in each third
    of the song, to show drift"""
    import numpy as np, soundfile as sf
    rate = 1000.0   # envelope frames a second (1 ms)

    def onset_strength(path):
        x, sr = sf.read(path, dtype='float64', always_2d=True); x = x.mean(1)
        hop = int(sr / rate); n = len(x) // hop
        e = np.sqrt(np.mean(x[:n * hop].reshape(n, hop) ** 2, axis=1))
        e = np.log1p(e * 1000.0)
        d = np.maximum(0.0, np.diff(e, prepend=e[0]))
        return d / (d.max() + 1e-12)

    k, s = onset_strength(kick_wav), onset_strength(snare_wav)
    n = min(len(k), len(s))
    heard = k[:n] + s[:n]
    chart = np.zeros(n)
    for t, piece, _ in hits_:
        if piece in ('kick', 'snare') and 0 <= t * rate < n: chart[int(t * rate)] = 1.0
    # (the chart's hits spread a little: what is measured is a moment, not a sample)
    w = np.hanning(9); chart = np.convolve(chart, w / w.sum(), mode='same')

    def best(lo, hi, search=2.0):
        lags = np.arange(-int(search * rate), int(search * rate) + 1)
        c = chart[lo:hi]; scores = []
        for L in lags:
            a, b = lo + L, hi + L
            if a < 0 or b > n: scores.append(-1); continue
            scores.append(float(np.dot(c, heard[a:b])))
        i = int(np.argmax(scores))
        return lags[i] / rate, scores[i]

    whole, _ = best(0, n)
    # how far each chart kick and snare hit is from the song's own nearest onset (within 40 ms) once shifted, by thirds
    # of the song: their median says whether the chart drifts against the record
    peaks = heard > 0.15
    errors = [[], [], []]; near = 0; total = 0
    for t, piece, _ in hits_:
        if piece not in ('kick', 'snare'): continue
        i = int((t + whole) * rate)
        if not 0 <= i < n: continue
        total += 1
        window = np.nonzero(peaks[max(0, i - 40):i + 41])[0]
        if len(window):
            d = (window + max(0, i - 40) - i)
            d = d[np.argmin(np.abs(d))] / rate
            errors[min(2, 3 * i // n)].append(d)
            near += abs(d) <= 0.020
    thirds = [float(np.median(e)) if e else float('nan') for e in errors]
    return whole, thirds, near, total


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('chart'); ap.add_argument('out')
    ap.add_argument('--difficulty', default='Expert')
    ap.add_argument('--offset', type=float, default=0.0)
    ap.add_argument('--align', nargs=2, metavar=('KICK', 'SNARE'))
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
        whole, thirds, near, total = align(h, *a.align)
        print('lined up: the chart is %+.3f s from the song; the song\'s onsets against the chart, median, start / middle / end: %s' %
              (whole, ' / '.join('%+.3f' % t for t in thirds)))
        print('%d of %d chart kick and snare hits have the song\'s own within 20 ms' % (near, total))
        shift += whole
    n = write_midi(a.out, h, shift)
    print('wrote %s: %d notes, shifted %+.3f s' % (a.out, n, shift))


if __name__ == '__main__':
    main()
