# Neural Amp Modeler, built in: the hold of a playing board's switches and knobs (docs/nam-plan.md 5d 15, "The hold",
# P4a item 6). Builds Tests/amp_hold.cpp with Source/Amp.cpp as the test build compiles it, links them with Core's and
# JUCE's objects from build-drums (which is only read: nothing is built in it), and runs it. Two threads: one inside
# processBlock without a pause, one changing the board a thousand times. Before each change the playing board has a
# pedal at Level 10; the rule is that until the dip begins its level never falls under 0.9 of what it was (a switch
# or knob of the new board heard on the old one would take the whole 12 dB off).
#
# That the test finds the defect: on the amp as it was before the review's change (4f7f545, with --amp) the level
# fell before the dip in 287 changes of 300. A slow pedal stands before the watched one and the changing thread is
# kept awake before each change, for that reason: without the two, the same amp passed 1000 changes of 1000.
#
# No test copy is started, no device is opened, nothing makes a sound. It keeps one core busy for a minute or two.
# build-drums must have been configured and built once: its compile and link lines are read from it, and its objects
# of Core and JUCE are used as they are. This is not a sanitizer build, on purpose: the sanitizer sees nothing here
# (every value is an atomic), and slows the audio thread until the moment that matters is never met.
#
#   python3 Tests/amp_hold.py [--changes 1000] [--amp <Amp.cpp>]
#
# On Windows (docs/windows-port-plan.md 6.2, step W3) build-drums is Visual Studio's build and not Ninja's, and it
# keeps no list of its command lines. What Ninja would have said is read from build-drums/LiveRoom.vcxproj instead,
# the project CMake wrote: the Release settings every source of the app is compiled with, the ones Amp.cpp has
# beside them, and what the app is linked with (build_windows below). The rest is the same test.
#
# --amp: another copy of Amp.cpp in place of Source/Amp.cpp (to see that the test finds the defect in the amp as it was
# before the change: `git show c12f89a:Source/Amp.cpp > /some/where/Amp.cpp`). Then the run is expected to fail.
import os, re, shlex, shutil, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import amp_models

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = ROOT + '/build-drums'
WORK = os.path.join(tempfile.gettempdir(), 'liveroom-tests', 'amp-hold')

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

def ninja_command(target):
    out = subprocess.run(['ninja', '-C', BUILD, '-t', 'commands', target], capture_output=True, text=True).stdout.strip().splitlines()
    return out[-1] if out else ''

def build_windows(amp_source):
    """Windows: the program, in WORK, compiled by clang-cl as build-drums/LiveRoom.vcxproj says its Release build compiles
    Amp.cpp, and linked with that build's objects of JUCE and Core and with Source/win/PlatformWin.cpp's (what the
    amp asks of the system on Windows is in it); build-drums is read and not written"""
    import win_tools
    try: project = open(BUILD + '/LiveRoom.vcxproj', encoding='utf-8').read()
    except OSError: return None, 'build-drums has not been configured', ''
    release = re.search(r"<ItemDefinitionGroup Condition=\"'\$\(Configuration\)\|\$\(Platform\)'=='Release\|x64'\">(.*?)</ItemDefinitionGroup>", project, re.S)
    amp = re.search(r'<ClCompile Include="[^"]*\\Source\\Amp\.cpp">(.*?)</ClCompile>', project, re.S)
    if not release or not amp: return None, 'build-drums/LiveRoom.vcxproj is not as this test reads it (no Release settings, or no Amp.cpp)', ''
    compiling = re.search(r'<ClCompile>(.*?)</ClCompile>', release.group(1), re.S).group(1)
    linking = re.search(r'<Link>(.*?)</Link>', release.group(1), re.S).group(1)
    unescape = lambda t: t.replace('&quot;', '"').replace('&lt;', '<').replace('&gt;', '>').replace('&amp;', '&')
    def said(text, name, own=False):
        """one setting's words; own: Amp.cpp's own, which the project gives once for each configuration"""
        m = re.search((r"<%s Condition=\"[^\"]*Release\|x64'\">(.*?)</%s>" if own else r'<%s>(.*?)</%s>') % (name, name), text, re.S)
        return unescape(m.group(1)).strip() if m else ''
    # (the settings Visual Studio keeps as words, each as the option it stands for; a word not known here stops the
    #  test: it may not compile the amp another way than the app does without saying so)
    words = {'Optimization': {'Full': '/Ox', 'MaxSpeed': '/O2'}, 'InlineFunctionExpansion': {'AnySuitable': '/Ob2'}, 'RuntimeLibrary': {'MultiThreaded': '/MT'},
             'ExceptionHandling': {'Sync': '/EHsc'}, 'LanguageStandard': {'stdcpp20': '/std:c++20'}, 'WarningLevel': {'Level4': '/W4'}}
    options = ['/nologo']
    for name, known in words.items():
        if said(compiling, name) not in known: return None, 'build-drums compiles with %s "%s", which this test does not know' % (name, said(compiling, name)), ''
        options.append(known[said(compiling, name)])
    # Which processor the app is built for (docs/windows-port-plan.md 2.5.1, point 4). CMake's Visual Studio generator
    # does not write /arch:AVX2 as those words: it writes the setting EnableEnhancedInstructionSet. Read here, or this
    # test would compile its copy of Amp.cpp plain and link it to Core's and JUCE's objects built for AVX2, with no
    # word said: two layouts of Eigen's types in one program. The rule is the whole program one way, so the test
    # stops where the build is not: a file with a setting of its own, Core's project built another way than the
    # app's, the words /arch: or a -m option anywhere they are not read from, or a setting it does not know.
    arch_words = {'': [], 'NotSet': [], 'AdvancedVectorExtensions2': ['/arch:AVX2']}
    arch = said(compiling, 'EnableEnhancedInstructionSet')
    if arch not in arch_words: return None, 'build-drums compiles with EnableEnhancedInstructionSet "%s", which this test does not know' % arch, ''
    own_arch = [name for name, body in re.findall(r'<ClCompile Include="([^"]*)">(.*?)</ClCompile>', project, re.S) if 'EnableEnhancedInstructionSet' in body]
    if own_arch: return None, 'build-drums gives %s an instruction set of its own: the whole program is built one way or this test does not stand for it' % os.path.basename(own_arch[0].replace('\\', '/')), ''
    try: core = open(BUILD + '/LiveRoomNam.vcxproj', encoding='utf-8').read()
    except OSError: return None, 'build-drums has no LiveRoomNam.vcxproj', ''
    core_release = re.search(r"<ItemDefinitionGroup Condition=\"'\$\(Configuration\)\|\$\(Platform\)'=='Release\|x64'\">(.*?)</ItemDefinitionGroup>", core, re.S)
    core_arch = said(core_release.group(1), 'EnableEnhancedInstructionSet') if core_release else None
    if core_arch != arch: return None, 'build-drums builds Core with EnableEnhancedInstructionSet "%s" and the app with "%s": they must be the same' % (core_arch, arch), ''
    read_options = said(compiling, 'AdditionalOptions') + ' ' + said(amp.group(1), 'AdditionalOptions', own=True)
    for text, whose in ((project, 'LiveRoom'), (core, 'LiveRoomNam')):
        loose = [w for w in re.findall(r'/arch:\S+|/clang:-m\S+|(?<![\w/-])-m(?:avx|fma|bmi|sse|arch|cpu|tune)\S*', unescape(text)) if w not in read_options or whose != 'LiveRoom']
        if loose: return None, 'build-drums/%s.vcxproj gives some file "%s", which this test does not read' % (whose, loose[0]), ''
    options += arch_words[arch]
    say('  --    built for the processor the app is built for: %s' % (arch_words[arch][0] if arch_words[arch] else 'no instruction set named (plain)'))
    options += shlex.split(said(compiling, 'AdditionalOptions').replace('%(AdditionalOptions)', ''))
    options += shlex.split(said(amp.group(1), 'AdditionalOptions', own=True).replace('%(AdditionalOptions)', '')) + ['/external:W0']
    for d in (said(compiling, 'PreprocessorDefinitions') + ';' + said(amp.group(1), 'PreprocessorDefinitions', own=True)).split(';'):
        if d and not d.startswith('%('): options.append('/D' + d)
    for d in said(compiling, 'AdditionalIncludeDirectories').split(';'):
        if d and not d.startswith('%('): options.append('/I' + d)
    objects, warnings = [], ''
    for source in (amp_source, ROOT + '/Tests/amp_hold.cpp'):
        obj = WORK + '/' + os.path.basename(source) + '.obj'
        done = subprocess.run([win_tools.clang_cl()] + options + ['/I' + ROOT + '/Source', '/c', source, '/Fo' + obj], cwd=BUILD, capture_output=True, text=True)
        if done.returncode != 0: return None, source + ':\n' + (done.stderr + done.stdout)[-3000:], ''
        warnings += (done.stderr + done.stdout).replace('\\', '/')
        objects.append(obj)
    # what the app links, without the app's own sources: JUCE's objects (every source of the project that stands under
    # third_party), Core's, the one object of ours the amp calls into on Windows, and the project's libraries
    kept = [BUILD + '/LiveRoom.dir/Release/' + os.path.splitext(os.path.basename(s))[0] + '.obj'
            for s in re.findall(r'<ClCompile Include="([^"]*)"', project) if '\\third_party\\' in s or s.endswith('\\Source\\win\\PlatformWin.cpp')]
    kept += sorted(BUILD + '/LiveRoomNam.dir/Release/' + f for f in (os.listdir(BUILD + '/LiveRoomNam.dir/Release') if os.path.isdir(BUILD + '/LiveRoomNam.dir/Release') else []) if f.endswith('.obj'))
    missing = [o for o in kept if not os.path.exists(o)]
    if missing or len(kept) < 20: return None, 'build-drums has not been built: %d objects are not there (%s ...)' % (len(missing), (missing or ['none listed'])[0]), ''
    program = WORK + '/amp_hold.exe'
    libraries = [l for l in said(linking, 'AdditionalDependencies').split(';') if l and not l.startswith('%(')]
    folders = ['/LIBPATH:' + d.replace('$(Configuration)', 'Release') for d in said(linking, 'AdditionalLibraryDirectories').split(';') if d and not d.startswith('%(')]
    done = subprocess.run([win_tools.clang_cl(), '/nologo', '/MT'] + objects + kept + libraries + ['/Fe' + program, '/link', '/SUBSYSTEM:CONSOLE'] + folders, cwd=BUILD, capture_output=True, text=True)
    if done.returncode != 0: return None, 'link:\n' + (done.stderr + done.stdout)[-3000:], ''
    return program, '', warnings

def build(amp_source):
    """the program, in WORK; build-drums is read and not written"""
    if sys.platform == 'win32': return build_windows(amp_source)
    compile_line = ninja_command('CMakeFiles/LiveRoom.dir/Source/Amp.cpp.o')
    app = next((l.split(':')[0][len('build '):].replace('$ ', ' ') for l in open(BUILD + '/build.ninja') if l.startswith('build LiveRoom_artefacts') and 'MacOS/Live$ Room:' in l), '')
    link_line = ninja_command(app)
    if not compile_line or not link_line: return None, 'build-drums has not been configured', ''
    if '-fsanitize' in compile_line: return None, 'build-drums is a sanitizer build: this test is for a plain one', ''
    words = shlex.split(compile_line.split(' && ')[-1])
    objects, warnings = [], ''
    for source in (amp_source, ROOT + '/Tests/amp_hold.cpp'):
        obj = WORK + '/' + os.path.basename(source) + '.o'; w = list(words)
        w[w.index('-o') + 1] = obj; w[w.index('-c') + 1] = source
        if '-MF' in w: w[w.index('-MF') + 1] = obj + '.d'
        if '-MT' in w: w[w.index('-MT') + 1] = obj
        w += ['-I', ROOT + '/Source']      # (for a copy of Amp.cpp that stands somewhere else)
        done = subprocess.run(w, cwd=BUILD, capture_output=True, text=True)
        if done.returncode != 0: return None, source + ':\n' + done.stderr[-3000:], ''
        warnings += done.stderr
        objects.append(obj)
    first = link_line.split(' && ')[0]
    words = shlex.split(first if ' -o ' in first else next(p for p in link_line.split(' && ') if ' -o ' in p))
    program = WORK + '/amp_hold'
    kept = [w for w in words if not re.match(r'CMakeFiles/LiveRoom\.dir/Source/', w)]
    missing = [w for w in kept if w.endswith('.o') and not os.path.exists(BUILD + '/' + w)]
    if missing: return None, 'build-drums has not been built: %d objects are not there (%s ...)' % (len(missing), missing[0]), ''
    kept[kept.index('-o') + 1] = program
    done = subprocess.run(kept + objects, cwd=BUILD, capture_output=True, text=True)
    if done.returncode != 0: return None, 'link:\n' + done.stderr[-3000:], ''
    return program, '', warnings

def main():
    changes = sys.argv[sys.argv.index('--changes') + 1] if '--changes' in sys.argv else '1000'
    amp_source = os.path.abspath(sys.argv[sys.argv.index('--amp') + 1]) if '--amp' in sys.argv else ROOT + '/Source/Amp.cpp'
    shutil.rmtree(WORK, ignore_errors=True); os.makedirs(WORK + '/run'); os.makedirs(WORK + '/data')
    made = WORK + '/run/made'; amp_models.write_all(made); amp_models.write_pedals(made + '/pedals')
    program, problem, warnings = build(amp_source)
    check('the program is built from %s and Tests/amp_hold.cpp as the test build compiles them' % os.path.relpath(amp_source, ROOT), program is not None, problem)
    if program is None: return
    mine = [l for l in warnings.splitlines() if 'warning:' in l and ('/Source/Amp.cpp' in l or '/Source/Amp.h' in l or 'amp_hold.cpp' in l)]
    check('Amp.cpp, Amp.h and amp_hold.cpp compile with no warning', not mine, '\n'.join(mine[:8]))

    say('\n== Two threads: one inside processBlock, one changing the board %s times' % changes)
    env = dict(os.environ); env['LIVEROOM_DATA_DIR'] = WORK + '/data'   # (its own folder; nothing of the band's is read)
    done = subprocess.run([program, made, changes], capture_output=True, text=True, timeout=3600, env=env)
    line = next((l for l in done.stdout.splitlines() if l.startswith('HOLD changes')), '')
    say('        ' + (line or done.stdout[-400:] + done.stderr[-400:]))
    words = line.split(); got = {words[i]: words[i + 1] for i in range(1, len(words) - 1, 2)} if line else {}
    check('it ran to its end: %s changes counted, every board settled, every sample a number, no bad block' % changes,
          done.returncode == 0 and got.get('changes') == changes and got.get('unsettled') == '0' and got.get('notNumbers') == '0' and got.get('badBlocks') == '0', (done.returncode, line))
    if not got: return
    check('before each change the playing board was 12 dB up (a pedal at Level 10)', float(got['steady']) > 3.9 * float(got['atRest']) > 0, 'at rest %s, at Level 10 %s' % (got['atRest'], got['steady']))
    check('in no change did the playing board\'s level fall before the dip began (never under 0.9 of steady)', got['leaked'] == '0' and float(got['lowest']) >= 0.9,
          'it fell in %s of %s; the lowest level before a dip, against steady: %s' % (got['leaked'], got['changes'], got['lowest']))
    say('        (%s blocks played; %s dips, %s boards taken, %s handed back unplayed; %s changes not counted because the board was not yet at +12 dB)'
        % (got['blocks'], got['dips'], got['boards'], got['passedBy'], got['notSteady']))

main()
say('\n%s' % ('ALL PASS' if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)
