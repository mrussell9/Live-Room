# Live Room's three changes to JUCE 9.0.5, made in third_party/JUCE where they are not yet made (docs/realtime-rules.md 3.13;
# the owner's yes, 2026-12-21). CMakeLists.txt includes this before add_subdirectory(third_party/JUCE), so every build folder on
# every machine compiles the same JUCE: third_party/ is not in git, and a change made there by hand would be in one clone only.
#
# Why: JUCE's graph asked the heap on the audio thread, a malloc and a free in every block for each node of 32 channels or more
# (the master stage, the Studio's node, a drum plugin's outputs) and a free and a malloc whenever a block had another length
# than the one before (play, stop, a loop's turn, a take's two ends). With the three lines below it asks for nothing.
#
# How it behaves:
#   - A line already changed is left alone and its file is not written, so configuring again rebuilds nothing.
#   - A file is written only when its line is changed, once, and keeps its line ends (CR LF as JUCE has them, or LF) and every
#     other byte: the new file is made beside the old one, measured and read back, and only then put in its place.
#   - A file that holds neither the line as JUCE 9.0.5 has it nor the changed line, or more than one of them, stops the
#     configure and says which file and which line. Nothing is written then.
#
# Alone, on any JUCE folder (how Tests and a release check it):  cmake -D JUCE=<folder> -P cmake/juce_changes.cmake
cmake_minimum_required(VERSION 3.22)

if(NOT DEFINED JUCE)
    set(JUCE "${CMAKE_CURRENT_LIST_DIR}/../third_party/JUCE")
endif()

# how often `needle` stands in `text`
function(liveroom_count text needle out)
    set(found 0)
    string(LENGTH "${needle}" step)

    while(TRUE)
        string(FIND "${text}" "${needle}" at)

        if(at EQUAL -1)
            break()
        endif()

        math(EXPR found "${found} + 1")
        math(EXPR from "${at} + ${step}")
        string(SUBSTRING "${text}" ${from} -1 text)
    endwhile()

    set(${out} ${found} PARENT_SCOPE)
endfunction()

# CRLF or LF: how the file at `path` ends its lines, read from its bytes (a text read on Windows hides the CR)
function(liveroom_line_ends path out)
    file(READ "${path}" bytes HEX)
    set(style LF)

    while(TRUE)
        string(FIND "${bytes}" "0d0a" at)

        if(at EQUAL -1)
            break()
        endif()

        math(EXPR odd "${at} % 2")

        if(NOT odd)   # (two whole bytes, not the halves of their neighbours)
            set(style CRLF)
            break()
        endif()

        math(EXPR from "${at} + 1")
        string(SUBSTRING "${bytes}" ${from} -1 bytes)
    endwhile()

    set(${out} ${style} PARENT_SCOPE)
endfunction()

function(liveroom_juce_change file was becomes)
    set(path "${JUCE}/modules/${file}")
    file(TO_CMAKE_PATH "${path}" said)
    get_filename_component(said "${said}" ABSOLUTE)

    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "cmake/juce_changes.cmake: ${path} is not there. JUCE 9.0.5 belongs in third_party/JUCE (README.md says how to fetch it).")
    endif()

    file(READ "${path}" text)
    liveroom_count("${text}" "${was}" asJuceHasIt)
    liveroom_count("${text}" "${becomes}" changed)

    if(asJuceHasIt EQUAL 0 AND changed EQUAL 1)
        return()   # already made: the file is not touched
    endif()

    if(NOT (asJuceHasIt EQUAL 1 AND changed EQUAL 0))
        message(FATAL_ERROR
            "cmake/juce_changes.cmake: ${said} is not as expected, and it was not written.\n"
            "  It should hold exactly one of these two lines:\n"
            "    as JUCE 9.0.5 has it (found ${asJuceHasIt} times):  ${was}\n"
            "    as Live Room changes it (found ${changed} times):  ${becomes}\n"
            "  If third_party/JUCE is not JUCE 9.0.5, or the file was edited by hand, fetch JUCE 9.0.5 afresh (README.md).\n"
            "  If JUCE is being moved to another version: docs/realtime-rules.md 3.13 says what the three changes are for;\n"
            "  find their lines in the new version and bring this file up to date before building.")
    endif()

    liveroom_line_ends("${path}" ends)
    file(SIZE "${path}" sizeBefore)
    string(LENGTH "${was}" lengthBefore)
    string(LENGTH "${becomes}" lengthAfter)
    math(EXPR sizeWanted "${sizeBefore} + ${lengthAfter} - ${lengthBefore}")
    string(REPLACE "${was}" "${becomes}" changedText "${text}")

    # Written beside the file with the line ends it had (file(CONFIGURE) writes bytes with the ends it is told, on Windows too,
    # where file(WRITE) would decide for itself; @ONLY and nothing between two @ in these files, so the text passes as it is).
    set(beside "${path}.liveroom-new")
    file(CONFIGURE OUTPUT "${beside}" CONTENT "${changedText}" @ONLY NEWLINE_STYLE ${ends})

    file(SIZE "${beside}" sizeAfter)
    file(READ "${beside}" readBack)
    liveroom_line_ends("${beside}" endsAfter)

    if(NOT sizeAfter EQUAL sizeWanted OR NOT readBack STREQUAL changedText OR NOT endsAfter STREQUAL ends)
        file(REMOVE "${beside}")
        message(FATAL_ERROR
            "cmake/juce_changes.cmake: ${said} could not be written with only its one line changed "
            "(${sizeAfter} bytes where ${sizeWanted} were expected, line ends ${endsAfter} where they were ${ends}). "
            "The file is as it was. The line\n    ${was}\n  has to become\n    ${becomes}")
    endif()

    file(RENAME "${beside}" "${path}")
    message(STATUS "JUCE changed for Live Room (docs/realtime-rules.md 3.13): ${said}")
endfunction()

# 1. An AudioBuffer over someone else's samples keeps its list of channels inside itself up to 63 channels, where it was 31:
#    the graph builds one for every node in every block, and from 32 channels on that was a malloc and a free.
liveroom_juce_change("juce_audio_basics/buffers/juce_AudioSampleBuffer.h"
    "    Type* preallocatedChannelSpace[32];"
    "    Type* preallocatedChannelSpace[64];")

# 2. Needed by 1 and nothing more: the convolution's loader hands a whole AudioBuffer over inside a function object of fixed
#    size, which is now 32 pointers larger. Without this JUCE does not compile.
liveroom_juce_change("juce_dsp/frequency/juce_Convolution.cpp"
    "    using IncomingCommand = FixedSizeFunction<400, void()>;"
    "    using IncomingCommand = FixedSizeFunction<400 + 32 * sizeof (void*), void()>;")

# 3. The graph's own output buffer keeps the memory it was prepared with when a block has another length (avoidReallocating),
#    where it gave it back and asked again.
liveroom_juce_change("juce_audio_processors_headless/processors/juce_AudioProcessorGraph.cpp"
    "        currentAudioOutputBuffer.setSize (jmax (1, buffer.getNumChannels()), numSamples);"
    "        currentAudioOutputBuffer.setSize (jmax (1, buffer.getNumChannels()), numSamples, false, false, true);")
