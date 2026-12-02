# What does it take to choke a cymbal in Superior Drummer? Plays a cymbal note, then sends polyphonic aftertouch
# in several forms, and measures how much of the cymbal is still ringing 1 to 2.5 s after the hit.
#   python3 Tests/choke_probe.py [hit note] [aftertouch note]        (defaults: 55 and 49, as the EFNOTE crash sends)
import sys, math, time, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
from lr import studio, get, SR

HIT = int(sys.argv[1]) if len(sys.argv) > 1 else 55
AT = int(sys.argv[2]) if len(sys.argv) > 2 else 49

def ring(messages, label):
    f = lr.WORK + '/choke.wav'; lead = SR // 2
    studio('locate', pos=0); studio('capture', seconds=4.5)
    studio('notes', member=lr.DRUMS, delay=0, notes=[dict(pos=lead, note=HIT, vel=100, len=3000)],
           messages=[dict(pos=lead + int(SR * t), bytes=b) for t, b in messages])
    studio('play'); time.sleep(4.2); studio('stop', wait=0.5); studio('capture', file=f, wait=0.8)
    studio('notes', member=lr.DRUMS, delay=0, notes=[])
    L = lr.readwav(f)[0]
    def rms(a, b):
        seg = L[lead + int(SR * a): lead + int(SR * b)]
        return 10 * math.log10(sum(x * x for x in seg) / max(1, len(seg)) + 1e-12)
    print('%-44s first 0.3 s %6.1f dB   1.0-2.5 s after %6.1f dB' % (label, rms(0, 0.3), rms(1.0, 2.5)))

lr.fresh_band(); lr.start(); lr.quiet_band()
for p in lr.drummap()['pieces']:
    if p.get('empty'): continue
    for a in p['pads']:
        if HIT in a['notes'] or AT in a['notes']: print('note map:', p['label'], '/', a['pad'], a['notes'])
ring([], 'no choke')
ring([(0.45, [0xA0, AT, 48])], 'aftertouch %d value 48 (as the EFNOTE)' % AT)
ring([(0.45, [0xA0, AT, 127])], 'aftertouch %d value 127' % AT)
ring([(0.45, [0xA0, AT, 127]), (0.50, [0xA0, AT, 0])], 'aftertouch %d value 127 then 0' % AT)
ring([(0.45, [0xA0, HIT, 48])], 'aftertouch %d (the note hit) value 48' % HIT)
ring([(0.45, [0xA0, HIT, 127])], 'aftertouch %d (the note hit) value 127' % HIT)
ring([(0.45, [0xA7, AT, 48])], 'aftertouch %d value 48 on channel 8' % AT)
lr.stop()
