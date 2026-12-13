# How much delay does a Neural DSP plugin's Transpose add, and is it fixed or does it move while a note rings?
# Builds Tests/ndsp_transpose.cpp (JUCE's own plugin host classes, no audio device, no sound, no Live Room) and runs it on
# one installed VST3, offline, 48 kHz in pieces of 64 samples. Nothing is installed or downloaded and no licence is touched;
# if the plugin gives silence the run says so and stops.
#
#   python3 Tests/ndsp_transpose.py ["/Library/Audio/Plug-Ins/VST3/Archetype Nolly X.vst3"] [list]
#
# Work and the listening files go to build-art/ndsp-transpose/ (not in git): the riff, dry and through Transpose at 0, -2, -5.
import json, os, subprocess, sys
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = REPO + '/build-art/ndsp-transpose'
PLUGIN = sys.argv[1] if len(sys.argv) > 1 else '/Library/Audio/Plug-Ins/VST3/Archetype Nolly X.vst3'

def build():
    d = WORK + '/host'; os.makedirs(d, exist_ok=True)
    open(d + '/CMakeLists.txt', 'w').write('''cmake_minimum_required(VERSION 3.22)
project(ndsp VERSION 1.0 LANGUAGES C CXX OBJC OBJCXX)
set(CMAKE_CXX_STANDARD 20)
add_subdirectory(%s/third_party/JUCE JUCE)
juce_add_console_app(ndsp PRODUCT_NAME ndsp)
target_sources(ndsp PRIVATE %s/Tests/ndsp_transpose.cpp)
target_compile_definitions(ndsp PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(ndsp PRIVATE juce::juce_audio_processors juce::juce_gui_basics juce::juce_audio_basics juce::juce_audio_formats juce::juce_recommended_config_flags)
''' % (REPO, REPO))
    subprocess.check_call(['cmake', '-S', d, '-B', d + '/b', '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release'], stdout=subprocess.DEVNULL)
    subprocess.check_call(['cmake', '--build', d + '/b'], stdout=subprocess.DEVNULL)
    return d + '/b/ndsp_artefacts/Release/ndsp'

def stats(v):
    v = [x for x in v if x is not None]
    return (min(v), sum(v) / len(v), max(v)) if v else (float('nan'),) * 3

if __name__ == '__main__':
    exe = build()
    if len(sys.argv) > 2 and sys.argv[2] == 'list':
        sys.exit(subprocess.call([exe, PLUGIN, WORK, 'list']))
    r = subprocess.run([exe, PLUGIN, WORK], capture_output=True, text=True)
    rows = [json.loads(l) for l in r.stdout.splitlines() if l.startswith('{')]
    if r.returncode != 0 or not rows: sys.exit('the program failed: ' + r.stderr[-800:] + r.stdout[-400:])
    by = {}
    for x in rows: by.setdefault(x['kind'], {})[x['st']] = x
    print('setup:', by['setup'][0])
    n = by['neutral'][0]
    print('at Transpose 0: a click of 0.5 comes out at %.3f, %.2f ms later' % (n['clickPeakOut'], n['clickDelayMs']))
    if abs(n['clickPeakOut']) < 0.01: sys.exit('SILENT output: the plugin gives nothing (licence or a nag?). Stopped.')
    sts = sorted(by['latency'], key=lambda s: (abs(s), s))
    print('\nTranspose            ' + ''.join('%8d' % s for s in sts))
    def line(label, f): print('%-20s ' % label + ''.join('%8s' % f(s) for s in sts))
    line('reported latency', lambda s: by['latency'][s]['samples'])
    line('click, vs 0 (ms)', lambda s: '%.2f' % by['click'][s]['vsZeroMs'])
    line('pluck E2 onset (ms)', lambda s: '%.2f' % by['pluckE2'][s]['vsZeroMs'])
    line('pluck E5 onset (ms)', lambda s: '%.2f' % by['pluckE5'][s]['vsZeroMs'])
    for k, name in (('ringE2', 'E2 ringing'), ('ringE5', 'E5 ringing')):
        lo = lambda s: stats(by[k][s]['vsZeroMs'])
        line(name + ' min', lambda s: '%.2f' % lo(s)[0]); line(name + ' mean', lambda s: '%.2f' % lo(s)[1]); line(name + ' max', lambda s: '%.2f' % lo(s)[2])
        line(name + ' found/160', lambda s: by[k][s]['found'])
        line(name + ' drops>3ms', lambda s: sum(1 for a, b in zip(by[k][s]['vsZeroMs'], by[k][s]['vsZeroMs'][1:]) if b < a - 3))
    for k, name in (('sine110', 'sine 110 Hz'), ('sine330', 'sine 330 Hz')):
        line(name + ' cents', lambda s: '%.2f' % by[k][s]['cents'])
        line(name + ' rest dB', lambda s: '%.1f' % by[k][s]['restDb'])
        line(name + ' side Hz', lambda s: '%.1f' % by[k][s]['sideHz'])
        line(name + ' side dB', lambda s: '%.1f' % by[k][s]['sideDb'])
        line(name + ' dips/s', lambda s: '%.1f' % by[k][s]['dipsPerS'])
        line(name + ' worst dB', lambda s: '%.1f' % by[k][s]['worstDipDb'])
    line('riff attack mean', lambda s: '%.2f' % stats(by['riff'][s]['vsZeroMs'])[1])
    line('riff attack max', lambda s: '%.2f' % stats(by['riff'][s]['vsZeroMs'])[2])
    print('\nringing delay against Transpose 0, ms, every 12.5 ms for 2 s (the plugin\'s own chain is out; ~1.75 ms is the chain):')
    for k in ('ringE2', 'ringE5'):
        for s in sts:
            if s: print('%s %+3d:' % (k, s), ' '.join('%.0f' % v for v in by[k][s]['vsZeroMs']))
    print('\nriff attack lateness, each hit, ms (first column is the figure itself; "vs 0" removes the chain):')
    for s in sts: print('%+3d:' % s, ' '.join('%.1f' % v for v in by['riff'][s]['lateMs']), '| vs 0:', ' '.join('%.1f' % v for v in by['riff'][s]['vsZeroMs']))
    json.dump(rows, open(WORK + '/results.json', 'w'))
