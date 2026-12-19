# Studio: heap calls on the device's own thread of a whole test copy, with a track's input heard and recorded
# (docs/realtime-rules.md 3.12; the whole-app heap check the review asked for; amp_heap.py covers the amp alone).
#
# Builds Tests/heap_audio_thread.c into the work folder (a library for DYLD_INSERT_LIBRARIES that counts the heap calls of the thread
# named "com.apple.audio.IOThread..." and keeps where they came from), then runs the checks that hear and record a track's input
# (default: track_input_monitor, track_input_record, track_input_shared, track_input_target) one after the other, each in its own
# muted test copy with the library in it, and reads what each copy's last report holds. The checks run as they are; this only
# adds the count. A copy is found by its program's path as everywhere (LIVEROOM_TEST_APP names another build, as the thread-sanitizer one).
#   python3 Tests/track_input_heap.py [check ...]
# Exit 0 when every check passed and the device's thread made no heap call from any place of ours. Known and left alone (the first
# review round, 2026-12-19; what they are: docs/realtime-rules.md 3.13): the calls JUCE's graph makes for itself, the same with an
# empty song as with a track heard and recorded, so not the track input's. Two kinds, counted and printed apart: a malloc and a free
# in every block for each node of 32 channels or more (`NodeOp::process`: the master stage asks for 408 bytes, the Studio's node
# for 328, a drum plugin's outputs for 264), and a free and a malloc whenever a block is cut to a length the one before it did not
# have (`HeapBlock::allocate` under `GraphRenderSequence::perform`: play, stop, a loop's turn, a take's two ends). Any other place
# under one of ours (a frame naming studio::, Engine, MemberFeed, MasterProcessor before the graph's) is printed in full, for the
# owning agent.
import glob, os, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

here = os.path.dirname(os.path.abspath(__file__))
work = lr.WORK; os.makedirs(work, exist_ok=True)
lib = work + '/heap_audio_thread.dylib'
built = subprocess.run(['clang', '-O1', '-g', '-dynamiclib', '-o', lib, here + '/heap_audio_thread.c'], capture_output=True, text=True)
if built.returncode != 0: print('the library did not build:\n' + built.stderr); sys.exit(1)
tests = sys.argv[1:] or ['track_input_monitor', 'track_input_record', 'track_input_shared', 'track_input_target']
bad = False
for name in tests:
    prefix = work + '/heap-' + name
    for old in glob.glob(prefix + '.*'): os.remove(old)
    env = dict(os.environ, LIVEROOM_TEST_INSERT=lib, LIVEROOM_HEAP_REPORT=prefix)
    done = subprocess.run([sys.executable, here + '/' + name + '.py'], env=env, capture_output=True, text=True)
    last = [l for l in done.stdout.splitlines() if l.startswith(('ALL PASS', 'FAILED', 'SKIPPED'))]
    print('== %s: exit %d, %s' % (name, done.returncode, last[-1] if last else done.stdout[-200:])); sys.stdout.flush()
    if done.returncode not in (0, lr.SKIPPED): bad = True
    reports = sorted(r for r in glob.glob(prefix + '.[0-9]*') if not r.endswith('.tmp'))
    if not reports: print('   NO REPORT: the library was not loaded into the copy (DYLD_INSERT_LIBRARIES refused?)'); bad = True; continue
    for r in reports:
        lines = open(r).read().splitlines()
        print('   copy %s: %s; %s; %s' % (r.rsplit('.', 1)[1], lines[0], lines[1], lines[2]))
        if lines[1].split()[-1] == '0': print('   (the device thread was never seen: nothing was counted)'); bad = True
        sites, cur = [], None
        for l in lines[3:]:
            if l.startswith('site'): cur = [int(l.split()[3]), [], int(l.split()[5])]; sites.append(cur)
            elif l.strip() and cur is not None: cur[1].append(l.split(None, 2)[2] if len(l.split(None, 2)) > 2 else l)
        # Known, and not ours (docs/realtime-rules.md 3.13): the graph's own calls, with or without a track in the song, and a few
        # from CoreAudio and the Objective-C runtime in its first blocks. A site is the graph's own when, read from the caller of
        # malloc or free outwards, a frame of JUCE's GraphRenderSequence comes before any frame of ours: `NodeOp::process` (each
        # block, for each node of 32 channels or more) or `HeapBlock::allocate` straight under `perform` (a block of another
        # length). Any other site with a frame in our code (`studio::`, Engine, MemberFeed...) is new.
        def is_ours(f): return '6studio' in f or 'StudioMix' in f or '6Engine' in f or 'MemberFeed' in f or 'MasterProcessor' in f
        def graphs_own(fr):
            for f in fr:
                if is_ours(f): return False
                if 'GraphRenderSequence' in f: return True
            return False
        nodes = sum(c for c, fr, size in sites if graphs_own(fr) and 'NodeOp' in fr[0])
        asked = sorted(set(size for c, fr, size in sites if graphs_own(fr) and 'NodeOp' in fr[0] and size))
        graph = sum(c for c, fr, size in sites if graphs_own(fr))
        ours = [(c, fr, size) for c, fr, size in sites if not graphs_own(fr) and any(is_ours(f) for f in fr)]
        print('   the graph\'s own (known): %d for its wide nodes each block (bytes asked for: %s), %d for blocks of another length; %d elsewhere; %d sites with our own frames'
              % (nodes, ', '.join(map(str, asked)) or 'none', graph - nodes, int(lines[0].split()[1]) - graph, len(ours)))
        for c, fr, size in ours:
            bad = True; print('   NEW site, %d calls, %d bytes asked for:' % (c, size)); print('\n'.join('      ' + f for f in fr))
sys.exit(1 if bad else 0)
