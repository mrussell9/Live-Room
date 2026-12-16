# Windows only: the start check (docs/windows-port-plan.md 2.5.1, point 5; docs/realtime-rules.md 9.4).
#
# On Windows the whole program is built for a processor with AVX2, and one file is not: Source/win/StartCheck.c, the
# program's entry point. It asks the processor before Microsoft's runtime is set up and before any static object is
# made; on a processor that will not do it says so in one sentence and ends with the code 64, where the program would
# otherwise die on its first AVX instruction with no word said. This check holds what that rests on:
#
#  1. The object. build-drums' StartCheck.obj is of the source as it stands; it holds one function; it asks nothing
#     of the runtime but its entry (WinMainCRTStartup) and nothing else but the four functions of kernel32 and user32
#     it is allowed (the environment, the kept registers, the box, the end); and no
#     instruction in it names a ymm or zmm register, is coded the AVX way, or is one of the others the switch brings
#     (BMI, LZCNT, MOVBE, POPCNT and the like). So that "none found" means something, the same reading is made of two
#     objects that do have the switch (one of Core's, one of JUCE's): there it must find them.
#  2. The entry point. The built program's own header says where it starts, and the code that stands there is
#     StartCheck.obj's LiveRoomStart, instruction for instruction (only what the linker fills in is left out of the
#     comparison: where the calls and the two texts are). The project asks the linker for that entry by name. (Not
#     the linker's map: the toolset's linker, lld-link, is not handed /MAP by the project CMake writes.)
#  3. The door a test has. Started with LIVEROOM_DATA_DIR at an empty folder and LIVEROOM_OLD_PROCESSOR set, the
#     program ends inside two seconds with 64, prints nothing, shows no box (there is nobody to press OK: a box would
#     be the two seconds running out) and leaves the folder empty: nothing of the app ran.
#  4. Without the door it starts as before: a silent test copy with a made-up, empty band answers and is stopped.
#
# NOT checked here, and why:
#   - a processor without AVX2: the desktop has it. The door of 3 stands for it; what the processor is asked, bit by
#     bit, is read in StartCheck.c and in the object's disassembly (the masks), not met.
#   - the box and its sentence: looked at once by hand, from a build whose check was turned round for that one run
#     (the plan's 2.5.1, point 5), never through a door in the program.
#   - that LIVEROOM_OLD_PROCESSOR does nothing without LIVEROOM_DATA_DIR (so the installed app has no door): read in
#     StartCheck.c. Trying it would start a build with no data folder of its own, which no test may, and a failure
#     would be a box on the owner's screen.
#   - the Debug build's object (clang-cl does not act on /RTC1, so it asks for the same five; compiled by hand once).
#
# No sound, no window kept, never the real app, never port 8750. One test copy at a time, stopped by its process id.
# On a Mac there is nothing to check: the Mac has no such file and its build names no processor.
#
#   python Tests/start_check.py
import os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

if not lr.WIN:
    print('Tests/start_check.py is for Windows only (the start check is Source/win/StartCheck.c): nothing to check on a Mac')
    sys.exit(lr.SKIPPED)
import win_tools

BUILD = lr.REPO + '/build-drums'
SOURCE = lr.REPO + '/Source/win/StartCheck.c'
OBJECT = BUILD + '/LiveRoomStart.dir/Release/StartCheck.obj'
PROJECT = BUILD + '/LiveRoom.vcxproj'
WITH_THE_SWITCH = (('Core', BUILD + '/LiveRoomNam.dir/Release/conv1d.obj'), ('JUCE', BUILD + '/LiveRoom.dir/Release/juce_dsp.obj'))
FOLDER = lr.WORK + '/start-check'
ENDS_WITH = 64          # (StartCheck.c: endedForTheProcessor)
INSIDE = 2.0            # seconds
# What StartCheck.obj may ask the linker for: the runtime's entry, and from Windows the environment, the processor's
# kept registers, the box and the end. Anything else is a function of the runtime, which is not set up yet.
MAY_ASK_FOR = {'WinMainCRTStartup', '__imp_GetEnvironmentVariableW', '__imp_GetEnabledXStateFeatures', '__imp_MessageBoxW', '__imp_ExitProcess'}
# Instructions /arch:AVX2 lets this compiler use that are not coded the AVX way with a v in front (those are found by
# the v): BMI1, BMI2, LZCNT, MOVBE, POPCNT and what else "a processor of 2013's kind" has beyond plain x86-64.
BEYOND_PLAIN = {'andn', 'bextr', 'blsi', 'blsmsk', 'blsr', 'bzhi', 'mulx', 'pdep', 'pext', 'rorx', 'sarx', 'shlx', 'shrx', 'lzcnt', 'tzcnt', 'movbe', 'popcnt',
                'pshufb', 'palignr', 'pblendw', 'pblendvb', 'blendps', 'blendpd', 'blendvps', 'blendvpd', 'pmulld', 'pminsd', 'pmaxsd', 'pminud', 'pmaxud',
                'pextrd', 'pextrq', 'pinsrd', 'pinsrq', 'ptest', 'roundss', 'roundsd', 'roundps', 'roundpd', 'pcmpeqq', 'pcmpgtq', 'crc32', 'haddps', 'haddpd',
                'movddup', 'movshdup', 'movsldup', 'lddqu', 'insertps', 'extractps', 'dpps', 'pmovzxbw', 'pmovsxbw', 'pmovzxwd', 'pmovsxwd', 'pmovzxdq', 'pmovsxdq',
                'pabsb', 'pabsw', 'pabsd', 'phaddw', 'phaddd', 'pmaddubsw', 'pmulhrsw', 'psignb', 'psignw', 'psignd', 'xgetbv', 'cmpxchg16b'}

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

def tool(name, *args):
    done = subprocess.run([os.path.join(win_tools.llvm_bin(), name)] + list(args), capture_output=True, text=True)
    return done.stdout if done.returncode == 0 else ''

def instructions(obj):
    """every instruction of an object as (mnemonic without its size letter's guess, the whole line), as llvm-objdump writes them"""
    found = []
    for line in tool('llvm-objdump.exe', '-d', '--no-show-raw-insn', obj).splitlines():
        m = re.match(r'\s*[0-9a-f]+:\s+(\S+)(.*)$', line)
        if m: found.append((m.group(1).lower(), line.strip()))
    return found

def beyond_plain(found):
    """the instructions that need more than plain x86-64: (those naming a ymm or zmm register, those coded the AVX way, the others the switch brings)"""
    wide = [l for m, l in found if re.search(r'%[yz]mm\d', l)]
    vex = [l for m, l in found if m.startswith('v')]
    others = [l for m, l in found if m in BEYOND_PLAIN or re.sub(r'[bwlq]$', '', m) in BEYOND_PLAIN]
    return wide, vex, others

def the_object():
    say('1. The object: build-drums/LiveRoomStart.dir/Release/StartCheck.obj')
    there = os.path.exists(OBJECT) and os.path.getmtime(OBJECT) >= os.path.getmtime(SOURCE)
    check('it is there, and no older than Source/win/StartCheck.c', there, '' if there else 'build it first: cmake --build build-drums --config Release')
    if not os.path.exists(OBJECT): return
    source = open(SOURCE, encoding='utf-8').read()
    code = re.search(r'endedForTheProcessor\s*=\s*(\d+)', source)
    check('StartCheck.c ends the program with %d' % ENDS_WITH, code is not None and int(code.group(1)) == ENDS_WITH, code.group(0) if code else 'not found')
    check('StartCheck.c stops a build that gives it the switch (#error under __AVX__)', re.search(r'#if defined \(__AVX__\)\s*\n\s*#error', source) is not None)
    asked = set(re.findall(r'^\s+U\s+(\S+)\s*$', tool('llvm-nm.exe', '-u', OBJECT), re.M))
    check('it asks for the runtime\'s entry and for nothing else of the runtime: only what it may of kernel32 and user32',
          'WinMainCRTStartup' in asked and asked <= MAY_ASK_FOR, ', '.join(sorted(asked)))
    code_of_its_own = re.findall(r'^[0-9a-fA-F]+\s+[Tt]\s+(\S+)\s*$', tool('llvm-nm.exe', '--defined-only', OBJECT), re.M)
    check('it holds one function, LiveRoomStart: no inline function of a header that a file built the other way could be handed in its place, or hand it', code_of_its_own == ['LiveRoomStart'], code_of_its_own)
    found = instructions(OBJECT)
    wide, vex, others = beyond_plain(found)
    asks = sum(1 for m, _ in found if m == 'cpuid')
    check('it is the check: %d instructions, the processor asked %d times (leaves 0, 1, 7, 0x80000000 and 0x80000001)' % (len(found), asks), len(found) > 20 and asks == 5, asks)
    check('no instruction in it names a ymm or zmm register', not wide, wide[:3] or '')
    check('none is coded the AVX way', not vex, vex[:3] or '')
    check('none is one of the others the switch brings (BMI, LZCNT, MOVBE, POPCNT, SSE3 to SSE4.2)', not others, others[:3] or '')
    lines = '\n'.join(l for _, l in found)
    check('the bits it asks for are the rule\'s: leaf 1 ECX 0x38D83201 (SSE3, SSSE3, FMA, CMPXCHG16B, SSE4.1, SSE4.2, MOVBE, POPCNT, OSXSAVE, AVX, F16C), leaf 7 EBX 0x128 (BMI1, AVX2, BMI2), leaf 0x80000001 ECX 0x21 (LAHF, LZCNT), kept registers 0x6',
          all(re.search(p, lines, re.I) for p in (r'\$0x38d83201\b', r'\$0x128\b', r'\$0x21\b', r'\$0x6\b', r'\$0x80000001\b', r'cmpl\s+\$0x7\b')))
    for whose, obj in WITH_THE_SWITCH:
        if not os.path.exists(obj): check('the same reading of an object of %s\'s, built with the switch' % whose, False, obj + ' is not there'); continue
        w, v, o = beyond_plain(instructions(obj))
        check('the same reading of an object of %s\'s (%s) does find them: the reading can see, and that target has the switch' % (whose, os.path.basename(obj)),
              len(w) > 0 and len(v) > 0, '%d naming ymm, %d coded the AVX way, %d of the others' % (len(w), len(v), len(o)))

def as_linked(obj, start=None, count=None):
    """the instructions of LiveRoomStart as they read once what the linker fills in is taken out: in an object the
    whole function; in the program `count` instructions from the address `start`. A jump is kept as how far into the
    function it goes; a call's target and anything found from the instruction's own address (%rip) are left out."""
    if start is None:
        text = tool('llvm-objdump.exe', '-d', '--no-show-raw-insn', obj)
        m = re.search(r'^[0-9a-f]+ <LiveRoomStart>:\n(.*?)(?=^\s*$|^[0-9a-f]+ <|\Z)', text, re.M | re.S)
        lines, start = (m.group(1).splitlines() if m else []), 0
    else:
        text = tool('llvm-objdump.exe', '-d', '--no-show-raw-insn', '--start-address=0x%x' % start, '--stop-address=0x%x' % (start + 16 * count), obj)
        lines = [l for l in text.splitlines() if re.match(r'\s*[0-9a-f]+:\s', l)][:count]
    found = []
    for line in lines:
        m = re.match(r'\s*([0-9a-f]+):\s+(\S+)\s*(.*?)\s*(?:#.*)?$', line)
        if not m: continue
        at, what, operands = int(m.group(1), 16) - start, m.group(2), re.sub(r'\s*<[^>]*>', '', m.group(3))
        if what.startswith('call'): operands = '(a call)' if '%rip' in operands or re.match(r'0x[0-9a-f]+$', operands) else operands
        elif what.startswith('j') and re.match(r'0x[0-9a-f]+$', operands): operands = '+0x%x' % (int(operands, 16) - start)
        operands = re.sub(r'-?(?:0x)?[0-9a-f]*\(%rip\)', '(%rip)', operands)
        found.append('%x: %s %s' % (at, what, operands))
    return found

def the_entry_point():
    say('\n2. The entry point')
    under_build = os.path.realpath(lr.APP).lower().startswith(os.path.realpath(BUILD).lower())
    check('the program is build-drums\' own', under_build and os.path.exists(lr.APP), lr.APP)
    project = open(PROJECT, encoding='utf-8').read() if os.path.exists(PROJECT) else ''
    asked = re.findall(r'<EntryPointSymbol>(.*?)</EntryPointSymbol>', project)
    check('the project asks the linker for the entry point LiveRoomStart, in every configuration', len(asked) >= 2 and set(asked) == {'LiveRoomStart'}, asked)
    check('and gives the linker the start check\'s object', 'LiveRoomStart.dir\\$(Configuration)\\StartCheck.obj' in project)
    header = tool('llvm-readobj.exe', '--file-headers', lr.APP)
    at = re.search(r'AddressOfEntryPoint:\s*0x([0-9A-Fa-f]+)', header)
    base = re.search(r'ImageBase:\s*0x([0-9A-Fa-f]+)', header)
    check('the program\'s own header could be read', bool(at and base), '' if at and base else header[:200])
    if not (at and base): return
    entry = int(base.group(1), 16) + int(at.group(1), 16)
    ours = as_linked(OBJECT)
    theirs = as_linked(lr.APP, entry, len(ours))
    differ = [(a, b) for a, b in zip(ours, theirs) if a != b]
    check('the code at the program\'s entry point (0x%X) is StartCheck.obj\'s LiveRoomStart, instruction for instruction (%d of them)' % (entry, len(ours)),
          len(ours) > 20 and len(theirs) == len(ours) and not differ, differ[:3] if differ else '%d against %d' % (len(theirs), len(ours)))
    check('it is the check that stands there: the processor is asked %d times before anything else is called but the environment' % sum(1 for l in theirs if ' cpuid' in l),
          sum(1 for l in theirs if ' cpuid' in l) == 5 and sum(1 for l in theirs if '(a call)' in l) >= 5)
    elsewhere = as_linked(lr.APP, entry + 0x1000, len(ours))   # (so that "the same" means something: other code of the program is not)
    check('the same comparison with code from elsewhere in the program does not hold', elsewhere != ours)

def the_door():
    say('\n3. The door a test has: LIVEROOM_DATA_DIR at an empty folder, LIVEROOM_OLD_PROCESSOR set')
    folder = FOLDER + '/old-processor'
    shutil.rmtree(FOLDER, ignore_errors=True); os.makedirs(folder)
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=folder, LIVEROOM_OLD_PROCESSOR='1')
    env.pop('LIVEROOM_STUDIO_TEST', None)
    lr.refuse_if_another_copy()
    began = time.monotonic()
    p = subprocess.Popen([lr.APP], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    lr._procs[p.pid] = p
    try: said = p.communicate(timeout=INSIDE)[0]; took = time.monotonic() - began
    except subprocess.TimeoutExpired:
        lr._halt(p.pid)   # (by its process id; it had started as a test copy, or stood at a box)
        check('the program ends inside %g seconds' % INSIDE, False, 'it was still running, and was stopped by its process id (%d)' % p.pid)
        return
    check('the program ends inside %g seconds' % INSIDE, took < INSIDE, '%.2f s' % took)
    check('with the code %d' % ENDS_WITH, p.returncode == ENDS_WITH, p.returncode)
    check('it printed nothing', said.strip() == '', said.strip()[-200:])
    check('the folder is still empty: nothing of the app ran', os.listdir(folder) == [], os.listdir(folder)[:8])

def starts_as_before():
    say('\n4. Without the door it starts as before (a silent test copy, a made-up empty band)')
    lr.own_band()
    pid = lr.start(wait_for_kit=False)
    try:
        state = lr.get('/state')
        check('the copy started and answers on 127.0.0.1 (not 8750)', isinstance(state, dict) and 'members' in state and lr.BASE.startswith('http://127.0.0.1:') and not lr.BASE.endswith(':8750'), lr.BASE)
    finally:
        lr.stop()
    check('it wrote into its own data folder (the app ran)', len(os.listdir(lr.DATA)) > 0)
    check('and is stopped: no test copy is left', lr.running_test_copies() == [], pid)

if __name__ == '__main__':
    os.environ.pop('LIVEROOM_OLD_PROCESSOR', None)   # (the door is opened by this test, in step 3 only)
    assert os.path.exists(lr.APP), 'build it first: cmake --build build-drums --config Release'
    the_object()
    the_entry_point()
    the_door()
    if fails: say('\n(step 4 is not run: the program is not started as a test copy while a check above fails)')
    else: starts_as_before()
    say('\n' + ('ALL PASS' if not fails else 'FAILED: %d' % len(fails)))
    for f in fails: say('  ' + f)
    sys.exit(1 if fails else 0)
