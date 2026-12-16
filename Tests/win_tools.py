# Windows only (docs/windows-port-plan.md 6.1 and 6.2, step W3): where the compilers are, for the checks that build a
# small program of their own (Tests/amp_bench.py, amp_doubler.py, amp_transpose.py, amp_hold.py). The Mac's checks
# call `clang++` by name and never read this file.
#
# The compilers are the ones Live Room itself is built with on Windows: Clang, as it comes with Visual Studio's
# Build Tools ("C++ Clang tools for Windows"). Two faces of the one compiler:
#   clang-cl.exe   takes Microsoft's options (/O2, /arch:AVX2): what CMake's ClangCL toolset runs for the app, so a
#                  program that must cost what the app costs is compiled through it, with the app's own options
#   clang++.exe    takes the options the Mac's checks already give (-O3, -Wall, -I): for the programs whose command
#                  line should stay the Mac's
# Both find Microsoft's headers and libraries, and Windows' own, by themselves: no prepared command prompt
# (VsDevCmd.bat, vcvars64.bat) is needed, and none is used.
#
# Nothing is installed or downloaded from here. If the tools are somewhere else, LIVEROOM_LLVM_BIN names their folder.
import os, sys

def llvm_bin():
    """the folder that holds clang-cl.exe and clang++.exe, or stops the check with a line that says what is missing"""
    tried = [os.environ.get('LIVEROOM_LLVM_BIN', '')]
    for root in (os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'), os.environ.get('ProgramFiles', r'C:\Program Files')):
        for edition in ('BuildTools', 'Community', 'Professional', 'Enterprise'):
            tried.append(os.path.join(root, 'Microsoft Visual Studio', '2022', edition, 'VC', 'Tools', 'Llvm', 'x64', 'bin'))
    for folder in tried:
        if folder and os.path.isfile(os.path.join(folder, 'clang-cl.exe')): return folder
    sys.exit('clang-cl.exe was not found (Visual Studio Build Tools 2022 with "C++ Clang tools for Windows"); LIVEROOM_LLVM_BIN can name its folder')

def clang_cl(): return os.path.join(llvm_bin(), 'clang-cl.exe')
def clangxx(): return os.path.join(llvm_bin(), 'clang++.exe')

# Which processor Live Room for Windows is built for: one with AVX2, the whole program (CMakeLists.txt, LIVEROOM_ARCH;
# docs/windows-port-plan.md 2.5.1). clang-cl reads /arch:AVX2 as "-target-cpu haswell", tuned for no processor in
# particular; APP_ARCH_CLANGXX is the same said to clang++.exe (asked of both with -###, 2026-12-15). A check that
# builds a program of its own builds it this way too: with the switch the compiler makes a multiply and an add one
# instruction, rounded once, so a plain program's last bits and its cost are not the app's.
APP_ARCH = '/arch:AVX2'
APP_ARCH_CLANGXX = ['-march=haswell', '-mtune=generic']

# What the app's Release build gives every file of Neural Amp Modeler's Core (build-drums/LiveRoomNam.vcxproj, the
# Release configuration, as CMake wrote it from CMakeLists.txt): optimised for speed, Microsoft's runtime linked
# in, C++ exceptions, C++20, sources read as UTF-8, built for a processor with AVX2. A program that is to cost what
# the app's amp costs starts from these.
APP_RELEASE = ['/nologo', '/std:c++20', '/O2', '/Ob2', '/EHsc', '/MT', '/GR', '/utf-8', '/DNDEBUG', '/DNOMINMAX', '/DWIN32_LEAN_AND_MEAN', APP_ARCH]
