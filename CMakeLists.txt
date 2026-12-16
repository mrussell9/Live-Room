cmake_minimum_required(VERSION 3.22)

# By platform (docs/windows-port-plan.md 2.4). The Mac is the platform that is built and tested. The Windows halves
# below were configured, built and linked on Windows in step W1 (Visual Studio 17 2022, -T ClangCL, 2026-12-15); the
# program they make HAS NOT BEEN RUN there yet (step W2). Each list keeps the Mac's files, definitions and libraries in
# the order they had before it was split, so the Mac's build is the same build.
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")   # (the Mac's; means nothing elsewhere)
project(LiveRoom VERSION 0.1.0 LANGUAGES C CXX)

if(APPLE)
    enable_language(OBJCXX)   # (the .mm files, and JUCE's own)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)   # (Microsoft's compiler, and Clang with Microsoft's libraries: clang-cl)
    # Source files are read as UTF-8: about twenty hold letters beyond ASCII inside quoted text, which Microsoft's
    # compiler would otherwise read in the PC's own code page.
    add_compile_options(/utf-8)
    # The C++ runtime is linked in, so a friend needs no Microsoft runtime installer. Before JUCE's targets are made.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_subdirectory(third_party/JUCE)

juce_add_gui_app(LiveRoom
    PRODUCT_NAME                    "Live Room"
    BUNDLE_ID                       com.local.liveroom
    ICON_BIG                        "${CMAKE_CURRENT_SOURCE_DIR}/Assets/logo/liveroom-icon-1024.png"
    MICROPHONE_PERMISSION_ENABLED   TRUE
    MICROPHONE_PERMISSION_TEXT      "Live Room needs audio input so your guitar, bass and mics can be routed through your plugins."
    NEEDS_WEB_BROWSER               FALSE
    NEEDS_CURL                      FALSE)

juce_generate_juce_header(LiveRoom)

# The sources only one platform builds, each named where it stands in the list below. Source/Platform.h declares
# every function that has a body for each platform, and says which the shared code calls.
# Mac: a player's plugin window standing in the Stage (PluginScreen), the trial that came before it (PluginEmbedTrial),
# the room pictures composed with CoreGraphics (StageArt.cpp), the Objective-C++ files and Source/mac/PlatformMac.cpp.
# Windows: Source/win/ (the plan's 2.1 and 2.3, step W1): PlatformWin.cpp answers what Platform.h asks of every
# platform, StageArtWin.cpp is Windows' decoding and composing of the room pictures, PluginScreenWin.cpp and PluginEmbedTrialWin.cpp say "not
# here" so that the shared lines which ask for a plugin's place and for the trial link as they are.
if(APPLE)
    set(LIVEROOM_EMBED_TRIAL   Source/PluginEmbedTrial.cpp)
    set(LIVEROOM_PLUGIN_SCREEN Source/PluginScreen.cpp)
    set(LIVEROOM_STAGE_ART     Source/StageArt.cpp)
    set(LIVEROOM_NATIVE
        Source/PluginEmbedTrial.mm
        Source/PluginScreen.mm
        Source/Snapshot.mm
        Source/mac/PlatformMac.cpp)
elseif(WIN32)
    set(LIVEROOM_EMBED_TRIAL   Source/win/PluginEmbedTrialWin.cpp)   # (the trial is not here: wanted() answers no)
    set(LIVEROOM_PLUGIN_SCREEN Source/win/PluginScreenWin.cpp)       # (a place that answers no: a plugin opens in its own window)
    set(LIVEROOM_STAGE_ART     Source/win/StageArtWin.cpp Source/win/StagePixels.cpp Source/win/StageDecodeWin.cpp)   # (the rooms' pictures: step W6)
    set(LIVEROOM_NATIVE        Source/win/PlatformWin.cpp)
else()
    message(FATAL_ERROR "Live Room is built for macOS and (docs/windows-port-plan.md) for Windows only")
endif()

target_sources(LiveRoom PRIVATE
    Source/Main.cpp
    Source/Engine.cpp
    Source/PluginEditors.cpp
    ${LIVEROOM_EMBED_TRIAL}       # EMBED TRIAL (with the .mm below)
    Source/MainComponent.cpp
    Source/ChannelStrip.cpp
    Source/MixerPanel.cpp
    Source/StagePanel.cpp
    Source/StageCatalogue.cpp     # the rooms' catalogue and layouts, every system's (the plan's 2.3.1, step S3)
    Source/StageArtCommon.cpp     # the rooms' art: its shared rules (step S3); the decoding is the file LIVEROOM_STAGE_ART names
    Source/PlayerNeeds.cpp
    Source/PlayerScreen.cpp
    Source/GearRoom.cpp
    Source/GearSidebar.cpp
    Source/PluginPlace.cpp
    ${LIVEROOM_PLUGIN_SCREEN}
    Source/StagePlaces.cpp
    ${LIVEROOM_STAGE_ART}
    Source/StageTint.cpp          # (a pedal's paint, docs/room-pedals-plan.md section 6: shared, plain C++)
    Source/StageRoom.cpp
    Source/Credits.cpp
    Source/InspectorList.cpp
    Source/Remote.cpp
    Source/DrumNotes.cpp
    Source/DrumNotesPanel.cpp
    Source/Presets.cpp
    Source/SuperiorState.cpp
    Source/Amp.cpp
    Source/AmpPage.cpp
    Source/AmpTest.cpp
    Source/Looks.cpp
    Source/Studio/Project.cpp
    Source/Studio/Studio.cpp
    Source/Studio/Timeline.cpp
    Source/Studio/Arrange.cpp
    Source/Studio/Lanes.cpp
    Source/Studio/Peaks.cpp
    Source/Studio/PianoRoll.cpp
    Source/Studio/Ruler.cpp
    Source/Studio/SongTabs.cpp
    Source/Studio/StudioMixer.cpp
    Source/Studio/EffectsPanel.cpp
    Source/Studio/LowerZone.cpp
    Source/Studio/StudioBrowser.cpp
    Source/Studio/StudioEmpty.cpp
    Source/Studio/StudioInspector.cpp
    Source/Studio/StudioSheets.cpp
    Source/Studio/StudioTest.cpp
    Source/Studio/StudioView.cpp
    Source/Studio/TrackHeader.cpp
    Source/Studio/TransportBar.cpp
    Source/PlatformTest.cpp
    ${LIVEROOM_NATIVE})

# Artwork rendered by art/render.py
# The Stage's two picture sets (the stage-artist's) go into the bundle: Assets/stage/catalogue as Resources/stage (the
# live room) and Assets/stage/equipment as Resources/stage-equipment (the equipment room), where stage::artFolder looks.
# Each is MIRRORED (cmake/mirror_folder.cmake): the bundle's folder holds exactly what the source holds, so a set that
# was replaced leaves nothing behind in the app, and a build that changed no picture copies none. Neural Amp Modeler's
# page pictures (the stage-artist's, art/amp_page.py; Design/07 A16) go the same way: Assets/amp as Resources/amp, where
# amp::pageArtFolder looks. The folders are looked
# for when the app is linked, not when cmake is run; a set that is not there leaves its room plain.
# On Windows there is no bundle: the same three folders go into a Resources folder beside Live Room.exe (the plan's 7.3).
if(APPLE)
    set(LIVEROOM_RESOURCES "$<TARGET_BUNDLE_CONTENT_DIR:LiveRoom>/Resources")
else()
    set(LIVEROOM_RESOURCES "$<TARGET_FILE_DIR:LiveRoom>/Resources")
endif()
add_custom_command(TARGET LiveRoom POST_BUILD
    COMMAND ${CMAKE_COMMAND} -D "FROM=${CMAKE_CURRENT_SOURCE_DIR}/Assets/stage/catalogue"
            -D "TO=${LIVEROOM_RESOURCES}/stage"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/mirror_folder.cmake"
    COMMAND ${CMAKE_COMMAND} -D "FROM=${CMAKE_CURRENT_SOURCE_DIR}/Assets/stage/equipment"
            -D "TO=${LIVEROOM_RESOURCES}/stage-equipment"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/mirror_folder.cmake"
    COMMAND ${CMAKE_COMMAND} -D "FROM=${CMAKE_CURRENT_SOURCE_DIR}/Assets/amp"
            -D "TO=${LIVEROOM_RESOURCES}/amp"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/mirror_folder.cmake"
    COMMENT "The Stage's pictures in the bundle made the same as Assets/stage")

juce_add_binary_data(LiveRoomAssets SOURCES
    Assets/appicon.png
    Assets/remote.html
    Assets/stage/credits.json
    Assets/software_credits.json)

# Neural Amp Modeler, built in (docs/nam-plan.md): NeuralAmpModelerCore v0.6.2 (MIT) and the Eigen it pins (MPL-2.0,
# header files, used unchanged), both in third_party/ (not in git; how to fetch them is in docs/nam-plan.md 5a).
# Core's own sources are built as a library of their own, without warnings (they are not ours to tidy). Only
# Source/Amp.cpp sees Core's headers. NAM_SAMPLE_FLOAT (samples are floats, as the engine's are) and
# NAM_ENABLE_A2_FAST (Core's quick path for the current kind of amp sound) must be the same on both sides.
set(LIVEROOM_NAM "${CMAKE_CURRENT_SOURCE_DIR}/third_party/NeuralAmpModelerCore")
set(LIVEROOM_EIGEN "${CMAKE_CURRENT_SOURCE_DIR}/third_party/eigen")
if(NOT EXISTS "${LIVEROOM_NAM}/NAM/get_dsp.h" OR NOT EXISTS "${LIVEROOM_EIGEN}/Eigen/Dense")
    message(FATAL_ERROR "Neural Amp Modeler's sources are not in third_party/ (NeuralAmpModelerCore and eigen): see docs/nam-plan.md 5a")
endif()
# An OBJECT library, not a static one: Core registers each kind of amp sound from a static object in that kind's own
# source file, and a static library would leave out every file nothing else names ("No config parser registered").
add_library(LiveRoomNam OBJECT
    "${LIVEROOM_NAM}/NAM/activations.cpp"
    "${LIVEROOM_NAM}/NAM/container.cpp"
    "${LIVEROOM_NAM}/NAM/conv1d.cpp"
    "${LIVEROOM_NAM}/NAM/convnet.cpp"
    "${LIVEROOM_NAM}/NAM/dsp.cpp"
    "${LIVEROOM_NAM}/NAM/get_dsp.cpp"
    "${LIVEROOM_NAM}/NAM/linear.cpp"
    "${LIVEROOM_NAM}/NAM/lstm.cpp"
    "${LIVEROOM_NAM}/NAM/nam_file.cpp"
    "${LIVEROOM_NAM}/NAM/ring_buffer.cpp"
    "${LIVEROOM_NAM}/NAM/sequential.cpp"
    "${LIVEROOM_NAM}/NAM/util.cpp"
    "${LIVEROOM_NAM}/NAM/wav.cpp"
    "${LIVEROOM_NAM}/NAM/wavenet/a2_fast.cpp"
    "${LIVEROOM_NAM}/NAM/wavenet/model.cpp"
    "${LIVEROOM_NAM}/NAM/wavenet/slimmable.cpp")
target_include_directories(LiveRoomNam SYSTEM PRIVATE "${LIVEROOM_NAM}" "${LIVEROOM_NAM}/NAM" "${LIVEROOM_NAM}/Dependencies/nlohmann" "${LIVEROOM_EIGEN}")
target_compile_definitions(LiveRoomNam PRIVATE NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
# "No warnings" and "found as system headers" in each compiler's own spelling. Which processor the program is built
# for is not said here: on Windows it is said once, for the whole program, further down (LIVEROOM_ARCH); on the Mac
# nothing asks for more than the compiler gives by itself.
if(MSVC)
    set(LIVEROOM_NO_WARNINGS /w)
    target_compile_definitions(LiveRoomNam PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)   # (as Core's own CMakeLists.txt does on Windows)
    set(LIVEROOM_AMP_SEES "/external:W0;/external:I${LIVEROOM_NAM};/external:I${LIVEROOM_NAM}/NAM;/external:I${LIVEROOM_NAM}/Dependencies/nlohmann;/external:I${LIVEROOM_EIGEN}")
else()
    set(LIVEROOM_NO_WARNINGS -w)
    set(LIVEROOM_AMP_SEES "-isystem${LIVEROOM_NAM};-isystem${LIVEROOM_NAM}/NAM;-isystem${LIVEROOM_NAM}/Dependencies/nlohmann;-isystem${LIVEROOM_EIGEN}")
endif()
target_compile_options(LiveRoomNam PRIVATE ${LIVEROOM_NO_WARNINGS})
set_source_files_properties(Source/Amp.cpp PROPERTIES
    COMPILE_DEFINITIONS "NAM_SAMPLE_FLOAT;NAM_ENABLE_A2_FAST"
    COMPILE_OPTIONS "${LIVEROOM_AMP_SEES}")

# Windows: the whole program is built for a processor with AVX2, and one file is not (docs/windows-port-plan.md 2.5.1,
# the owner's decision of 2026-12-15; docs/realtime-rules.md 9.4). The Mac reads none of this.
#   - LIVEROOM_ARCH is the one place the switch is named. It is given to the two targets that hold code: LiveRoom (our
#     sources and JUCE's modules, which are compiled inside it) and LiveRoomNam (Core). Debug and Release alike.
#     With this compiler (clang-cl) /arch:AVX2 is "a processor of 2013's kind, whole": AVX2, FMA, BMI1 and 2, LZCNT,
#     MOVBE, POPCNT, F16C. Microsoft's own compiler means something else by the same words (no FMA): every file is
#     built by the one compiler.
#   - NEVER add_compile_options for it, and never on a single file. No code is built two ways in one program: files
#     built two ways share the inline functions of the headers they both read under one name, the linker keeps one,
#     and Eigen's types (16 bytes plain, 32 with the switch) would be laid out two ways with no word said.
#   - The one file that never has it is the start check, Source/win/StartCheck.c, in a target of its own
#     (LiveRoomStart) so that the two targets' switch cannot reach it. It is the program's entry point
#     (/ENTRY:LiveRoomStart): it asks the processor before Microsoft's runtime is set up and before any static
#     object of ours, of JUCE's or of Core's is made, and either goes on to the runtime's own entry
#     (WinMainCRTStartup) or says in one sentence that this computer's processor will not do. /GS-: it runs before
#     the runtime has set up the stack check. No link-time optimisation over it and no sanitizer in it, ever.
#   - What stops the build if any of this drifts: `#error` under __AVX__ in StartCheck.c; `#ifndef __AVX2__` / `#error`
#     and `static_assert (EIGEN_MAX_ALIGN_BYTES == 32)` in Source/Amp.cpp (which, as a file of LiveRoom, speaks for
#     all of LiveRoom) and in Source/win/NamBuiltAs.cpp (a file of ours in LiveRoomNam: Core's sources stay unchanged).
#   - LiveRoomAssets (data) and the icon's resource have no switch, which matters to nothing.
#   - Tests/start_check.py holds it: the built program's entry point is the start check, the start check's object
#     has no instruction beyond plain x86-64, and a test copy told to pretend ends with the start check's code.
#     (No linker's map is asked for: this toolset's linker, lld-link, is not given /MAP by the project CMake writes.)
#   - Tests/amp_hold.py reads the switch from the project CMake writes (as the setting EnableEnhancedInstructionSet);
#     Tests/win_tools.py's APP_RELEASE repeats it for the checks that compile Core themselves.
if(MSVC)
    set(LIVEROOM_ARCH /arch:AVX2)
    target_compile_options(LiveRoom PRIVATE ${LIVEROOM_ARCH})
    target_compile_options(LiveRoomNam PRIVATE ${LIVEROOM_ARCH})
    target_sources(LiveRoomNam PRIVATE Source/win/NamBuiltAs.cpp)

    add_library(LiveRoomStart OBJECT Source/win/StartCheck.c)   # (no LIVEROOM_ARCH here, ever)
    target_compile_options(LiveRoomStart PRIVATE /GS-)
    target_link_libraries(LiveRoom PRIVATE LiveRoomStart)
    target_link_options(LiveRoom PRIVATE /ENTRY:LiveRoomStart)
endif()

# Mac: Audio Units for the Studio's track effects. Windows: VST3 only there; ASIO beside Windows Audio, and no
# DirectSound (the plan's section 3.1). ASIO's headers are inside JUCE 9.0.5; a build with ASIO is not given to anyone
# until the owner has settled its licence (the plan's section 4 and the owner's answers in section 11).
if(APPLE)
    set(LIVEROOM_PLATFORM_DEFINITIONS JUCE_PLUGINHOST_AU=1)
    set(LIVEROOM_PLATFORM_LIBRARIES "-framework CoreImage" "-framework ImageIO" sqlite3)
else()
    set(LIVEROOM_PLATFORM_DEFINITIONS JUCE_ASIO=1 JUCE_DIRECTSOUND=0 NOMINMAX=)   # (NOMINMAX with no value, as JUCE's own headers define it)
    set(LIVEROOM_PLATFORM_LIBRARIES bcrypt winsqlite3 windowscodecs dxgi)   # (Windows' own SHA-256, Source/win/PlatformWin.cpp; Windows' own SQLite, SuperiorState.cpp: the plan's 2.2)
    # (windowscodecs: WIC, Windows' own picture decoder, the rooms' pictures, Source/win/StageDecodeWin.cpp; dxgi: the
    #  graphics card's memory this process holds, a test figure, PlatformWin.cpp: docs/windows-port-plan.md 2.3.1, W6)
endif()

target_compile_definitions(LiveRoom PRIVATE
    JUCE_PLUGINHOST_VST3=1
    ${LIVEROOM_PLATFORM_DEFINITIONS}
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:LiveRoom,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:LiveRoom,JUCE_VERSION>")

target_link_libraries(LiveRoom PRIVATE
    LiveRoomAssets
    LiveRoomNam
    juce::juce_audio_utils
    juce::juce_dsp   # (the built-in amp's cab: juce::dsp::Convolution)
    ${LIVEROOM_PLATFORM_LIBRARIES}
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
