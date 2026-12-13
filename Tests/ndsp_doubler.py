# What does a Neural DSP plugin's Doubler do (docs/nam-plan.md 5e, step D0)? Is one side the untouched sound, how far
# behind is the other, does that distance move, how loud is each side, what does Spread change, what do the two sides add
# up to, what latency is reported. Builds Tests/ndsp_doubler.cpp (JUCE's own plugin host classes, no audio device, no
# sound, no Live Room) and runs it on one installed VST3, offline, 48 kHz in pieces of 64 samples. Nothing is installed or
# downloaded and no licence is touched; if the plugin gives silence the run says so and stops.
#
#   python3 Tests/ndsp_doubler.py ["/Library/Audio/Plug-Ins/VST3/Archetype Nolly X.vst3"] [list | render <in.wav> | listen]
#
# Work goes to build-art/ndsp-doubler/ (not in git): results.json, and with `render` the given file's first channel
# through the plugin's Doubler alone (every section of the plugin off; off, and Spread at 20, 11.5, 6, 5 and 3 ms; stereo).
# `listen` does that for the made-up playing Tests/amp_doubler.py wrote into build-art/doubler-listen-2/
# (<playing>__0_source__left_channel_only.wav) and puts the results beside ours there as
# <playing>__spread_06.0ms__neural_dsp.wav, for the owner to hear the two side by side (5e step D2b). Nothing is played,
# and no recording is read but those made-up files. (With every section of the plugin off its Doubler looks for struck
# notes in the sound it is given, which here is already through the made-up amp: on the muted riff it then keeps one
# distance throughout, 5e section 13. Ours is given the bare strings to listen to, as it will be in the amp.)
import glob, json, os, shutil, subprocess, sys
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = REPO + '/build-art/ndsp-doubler'
PLUGIN = sys.argv[1] if len(sys.argv) > 1 else '/Library/Audio/Plug-Ins/VST3/Archetype Nolly X.vst3'

def build():
    d = WORK + '/host'; os.makedirs(d, exist_ok=True)
    open(d + '/CMakeLists.txt', 'w').write('''cmake_minimum_required(VERSION 3.22)
project(ndspdoubler VERSION 1.0 LANGUAGES C CXX OBJC OBJCXX)
set(CMAKE_CXX_STANDARD 20)
add_subdirectory(%s/third_party/JUCE JUCE)
juce_add_console_app(ndspdoubler PRODUCT_NAME ndspdoubler)
target_sources(ndspdoubler PRIVATE %s/Tests/ndsp_doubler.cpp)
target_compile_definitions(ndspdoubler PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(ndspdoubler PRIVATE juce::juce_audio_processors juce::juce_gui_basics juce::juce_audio_basics juce::juce_audio_formats juce::juce_recommended_config_flags)
''' % (REPO, REPO))
    subprocess.check_call(['cmake', '-S', d, '-B', d + '/b', '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release'], stdout=subprocess.DEVNULL)
    subprocess.check_call(['cmake', '--build', d + '/b'], stdout=subprocess.DEVNULL)
    return d + '/b/ndspdoubler_artefacts/Release/ndspdoubler'

def stats(v):
    return (min(v), sum(v) / len(v), max(v)) if v else (float('nan'),) * 3
def swings(v):
    """how often a moving figure crosses its own average, going up, in the time it was watched: its rate"""
    if len(v) < 3: return 0
    m = sum(v) / len(v); return sum(1 for a, b in zip(v, v[1:]) if a < m <= b)

if __name__ == '__main__':
    exe = build()
    if len(sys.argv) > 2 and sys.argv[2] == 'listen':
        folder = REPO + '/build-art/doubler-listen-2'
        sources = sorted(glob.glob(folder + '/*__0_source__left_channel_only.wav'))
        if not sources: sys.exit('nothing to render: run python3 Tests/amp_doubler.py first')
        for src in sources:
            done = subprocess.run([exe, PLUGIN, WORK, 'render', src], capture_output=True, text=True)
            if done.returncode != 0: sys.exit('the render failed: ' + src)
            reads = { x['at']: x.get('reads', '') for x in (json.loads(l) for l in done.stdout.splitlines() if l.startswith('{')) if x.get('kind') == 'rendered' }
            stem, what = os.path.basename(src)[:-4], os.path.basename(src).split('__')[0]
            for theirs, ours in (('off', '1_doubler_off__neural_dsp'), ('spread_0', 'spread_03.0ms__neural_dsp'), ('spread_5ms', 'spread_05.0ms__neural_dsp'), ('spread_6ms', 'spread_06.0ms__neural_dsp'),
                                 ('spread_50', 'spread_11.5ms__neural_dsp'), ('spread_100', 'spread_20.0ms__neural_dsp')):
                shutil.copyfile('%s/%s_ndsp_doubler_%s.wav' % (WORK, stem, theirs), '%s/%s__%s.wav' % (folder, what, ours))
                print('%s/%s__%s.wav   (the plugin reads its Spread as: %s)' % (folder, what, ours, reads.get(theirs, '?') if theirs != 'off' else 'off'))
        sys.exit(0)
    if len(sys.argv) > 2 and sys.argv[2] in ('list', 'render'):
        sys.exit(subprocess.call([exe, PLUGIN, WORK] + sys.argv[2:]))
    r = subprocess.run([exe, PLUGIN, WORK], capture_output=True, text=True)
    rows = [json.loads(l) for l in r.stdout.splitlines() if l.startswith('{')]
    if r.returncode != 0 or not rows: sys.exit('the program failed: ' + r.stderr[-800:] + r.stdout[-400:])
    json.dump(rows, open(WORK + '/results.json', 'w'))
    def of(kind, at=None, **more): return [x for x in rows if x['kind'] == kind and (at is None or x['at'] == at) and all(x.get(k) == v for k, v in more.items())]
    print('setup:', of('setup')[0])
    off = of('off')[0]; print('Doubler off: a click of 0.5 comes out at %.4f, %d samples later; reported latency %d' % (off['clickPeakOut'], off['clickDelaySamples'], off['latency']))
    print('             noise: %s' % of('offNoise')[0])
    names = [x['at'] for x in of('latency')]
    for at in names:
        print('\n== %s (the plugin reads: Doubler %s, Spread %s); reported latency %d samples' % (at, of('latency', at)[0]['activeText'], of('latency', at)[0]['spreadText'], of('latency', at)[0]['samples']))
        d = of('clicksAgainstOff', at)[0]; print('   clicks, against the Doubler off: largest difference left %.6f, right %.6f (of a click that comes out at %.3f)' % (d['largestDifferenceL'], d['largestDifferenceR'], off['clickPeakOut']))
        for c in of('clicks', at):
            print('   clicks, %s side%s: of 300 clicks %s came out as 0, 1, 2, 3 or more copies' % (c['side'], ', again from a reset' if c['pass'] else '', c['clicksWith0123Taps']))
            for i in range(3):
                lag, gain = c['lagMs%d' % i], c['gain%d' % i]
                if len(lag) < 30: continue
                print('      copy %d: %6.2f to %6.2f ms behind (average %6.2f), over and back %d times in 30 s; as loud as %.3f to %.3f of the plain click (average %.3f, %.1f dB)'
                      % (i + 1, *[stats(lag)[k] for k in (0, 2, 1)], swings(lag), *[stats(gain)[k] for k in (0, 2, 1)], 20 * __import__('math').log10(max(1e-9, abs(stats(gain)[1])))))
        n = of('noise', at)[0]
        print('   noise: left %+.2f dB, right %+.2f dB against the Doubler off; the two added and halved %+.2f dB, their difference halved %+.2f dB; alike %.3f; a block took %.1f us'
              % (n['dbL'], n['dbR'], n['dbSumHalved'], n['dbDifferenceHalved'], n['alike'], n['microsPerBlock']))
        print('          largest difference from the Doubler off: left %.6f, right %.6f' % (n['largestDifferenceL'], n['largestDifferenceR']))
        for s in of('sine', at):
            c, l = s['cents'], s['levelDb']
            print('   sine %4d Hz, %s: pitch %+6.2f to %+6.2f cents (average %+.3f), over and back %d times in 19 s; level %+.2f to %+.2f dB' % (s['hz'], s['side'], *[stats(c)[k] for k in (0, 2, 1)], swings(c), stats(l)[0], stats(l)[2]))
    print('\n== what makes the distance move')
    def few(v, n=16, f='%.2f'): return ' '.join(f % x for x in v[:n])
    for x in of('clicksEvery'):
        print('   %s, a click every %s ms (%d of them): %.2f to %.2f ms behind; the first: %s' % (x['at'], x['everyMs'], x['count'], min(x['lagMs']), max(x['lagMs']), few(x['lagMs'])))
        print('      as loud as %.3f to %.3f of the plain click; the first: %s' % (min(x['gain']), max(x['gain']), few(x['gain'])))
    for x in of('steadyNoise'):
        print('   %s, steady noise, every 100 ms: %.2f to %.2f ms behind, alike %.3f to %.3f, the right %+.2f to %+.2f dB against the left; the first: %s' % (x['at'], min(x['lagMs']), max(x['lagMs']), min(x['alike']), max(x['alike']), min(x['rightDb']), max(x['rightDb']), few(x['lagMs'])))
    for x in of('notes'):
        print('   %s, 60 notes of %s: %.2f to %.2f ms behind (average %.2f); the right %+.2f to %+.2f dB against the left (average %+.2f)%s' % (x['at'], x['of'], min(x['lagMs']), max(x['lagMs']), sum(x['lagMs']) / len(x['lagMs']),
              min(x['rightDb']), max(x['rightDb']), sum(x['rightDb']) / len(x['rightDb']), '; pitch %+.2f to %+.2f cents' % (min(x['cents']), max(x['cents'])) if x['cents'] else '; alike %.3f to %.3f' % (min(x['alike']), max(x['alike']))))
        print('      the first, ms: %s' % few(x['lagMs'])); print('      the first, dB: %s' % few(x['rightDb']))
    print('\nwith the sections on again (the amp in the chain):', of('sectionsOn')[0])
