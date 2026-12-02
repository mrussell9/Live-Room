# After a cymbal has been choked, does the next hit ring normally? Hits a cymbal, grabs it, hits it again 1.5 s
# later, and measures how the second hit rings (it must ring as if never grabbed), then grabs it again (the
# second hit must be silenced too). The EFNOTE sends a grab once, at 48, and never says the cymbal was let go.
#   python3 Tests/choke_after.py [hit note] [aftertouch note]        (defaults: 59 and 51, as the EFNOTE ride sends)
import sys, math, time, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
from lr import studio, SR

HIT = int(sys.argv[1]) if len(sys.argv) > 1 else 59
AT = int(sys.argv[2]) if len(sys.argv) > 2 else 51

def ring(messages, label):
    f = lr.WORK + '/choke.wav'; lead = SR // 2
    studio('locate', pos=0); studio('capture', seconds=5.5)
    studio('notes', member=lr.DRUMS, delay=0,
           notes=[dict(pos=lead, note=HIT, vel=100, len=3000), dict(pos=lead + int(SR * 1.5), note=HIT, vel=100, len=3000)],
           messages=[dict(pos=lead + int(SR * t), bytes=b) for t, b in messages])
    studio('play'); time.sleep(5.2); studio('stop', wait=0.5); studio('capture', file=f, wait=0.8)
    studio('notes', member=lr.DRUMS, delay=0, notes=[])
    L = lr.readwav(f)[0]
    def rms(a, b):
        seg = L[lead + int(SR * a): lead + int(SR * b)]
        return 10 * math.log10(sum(x * x for x in seg) / max(1, len(seg)) + 1e-12)
    print('%-40s 1st hit rings on %6.1f dB | 2nd hit: first 0.3 s %6.1f dB, 1.0-2.5 s after %6.1f dB'
          % (label, rms(0.8, 1.4), rms(1.5, 1.8), rms(2.5, 4.0)))

lr.fresh_band(); lr.start(); lr.quiet_band()
ring([], 'no grab')
ring([(0.45, [0xA0, AT, 48])], 'grab as the EFNOTE sends it (48)')
ring([(0.45, [0xA0, AT, 48]), (1.95, [0xA0, AT, 48])], 'grabbed again after the 2nd hit')
lr.stop()
