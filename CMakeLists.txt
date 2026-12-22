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

# Three lines of JUCE 9.0.5 are changed in third_party/JUCE before it is built, where they are not changed yet, so that its
# graph asks nothing of the heap on the audio thread (docs/realtime-rules.md 3.13). Nothing is written once they are made; a
# JUCE whose lines are neither the old nor the new ones stops the configure here.
include(cmake/juce_changes.cmake)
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
# Mac: a player's plugin window standing in the Stage (PluginScreen), the Objective-C++ files and
# Source/mac/PlatformMac.cpp.
# Windows: Source/win/ (the plan's 2.1 and 2.3, step W1): PlatformWin.cpp answers what Platform.h asks of every
# platform, PluginScreenWin.cpp says "not here" so that the shared lines which ask for a plugin's place link as they
# are. (The room pictures, StageArt.cpp and its Windows twin, went with the old Stage: docs/stage-tabs-plan.md c1.)
if(APPLE)
    set(LIVEROOM_PLUGIN_SCREEN Source/PluginScreen.cpp)
    set(LIVEROOM_NATIVE
        Source/PluginScreen.mm
        Source/Snapshot.mm
        Source/mac/PlatformMac.cpp)
elseif(WIN32)
    set(LIVEROOM_PLUGIN_SCREEN Source/win/PluginScreenWin.cpp)       # (a place that answers no: a plugin opens in its own window)
    set(LIVEROOM_NATIVE        Source/win/PlatformWin.cpp)
else()
    message(FATAL_ERROR "Live Room is built for macOS and (docs/windows-port-plan.md) for Windows only")
endif()

target_sources(LiveRoom PRIVATE
    Source/Main.cpp
    Source/Engine.cpp
    Source/PluginEditors.cpp
    Source/MainComponent.cpp
    Source/ChannelStrip.cpp
    Source/MixerPanel.cpp
    Source/StageTabs.cpp
    Source/PlayerNeeds.cpp
    Source/PlayerScreen.cpp
    Source/GearSidebar.cpp
    Source/PluginPlace.cpp
    ${LIVEROOM_PLUGIN_SCREEN}
    Source/Credits.cpp
    Source/Remote.cpp
    Source/DrumNotes.cpp
    Source/DrumNotesPanel.cpp
    Source/Presets.cpp
    Source/SuperiorState.cpp
    Source/Amp.cpp
    Source/AmpPage.cpp
    Source/AmpTest.cpp
    Source/Studio/Project.cpp
    Source/Studio/Studio.cpp
    Source/Studio/Separation.cpp
    Source/Studio/DrumChart.cpp
    Source/Studio/Timeline.cpp
    Source/Studio/Arrange.cpp
    Source/Studio/Lanes.cpp
    Source/Studio/Peaks.cpp
    Source/Studio/PianoRoll.cpp
    Source/Studio/Ruler.cpp
    Source/Studio/SongTabs.cpp
    Source/Studio/StudioMixer.cpp
    Source/Studio/EffectsPanel.cpp
    Source/Studio/TrackInput.cpp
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

# Neural Amp Modeler's page pictures (the stage-artist's, art/amp_page.py; Design/07 A16) go into the bundle:
# Assets/amp as Resources/amp, where amp::pageArtFolder looks. MIRRORED (cmake/mirror_folder.cmake): the bundle's
# folder holds exactly what the source holds, so a set that was replaced leaves nothing behind, and a build that
# changed no picture copies none. Looked for when the app is linked, not when cmake is run.
# The old Stage's rooms (Resources/stage, stage-small, stage-solo, stage-equipment) went with it (docs/stage-tabs-plan.md
# c1): a bundle built before that loses them here, so an old build folder makes the same app as a new one.
# On Windows there is no bundle: the same folder goes into a Resources folder beside Live Room.exe (the plan's 7.3).
if(APPLE)
    set(LIVEROOM_RESOURCES "$<TARGET_BUNDLE_CONTENT_DIR:LiveRoom>/Resources")
else()
    set(LIVEROOM_RESOURCES "$<TARGET_FILE_DIR:LiveRoom>/Resources")
endif()
add_custom_command(TARGET LiveRoom POST_BUILD
    COMMAND ${CMAKE_COMMAND} -D "FROM=${CMAKE_CURRENT_SOURCE_DIR}/Assets/amp"
            -D "TO=${LIVEROOM_RESOURCES}/amp"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/mirror_folder.cmake"
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${LIVEROOM_RESOURCES}/stage" "${LIVEROOM_RESOURCES}/stage-small"
            "${LIVEROOM_RESOURCES}/stage-solo" "${LIVEROOM_RESOURCES}/stage-equipment"
    COMMENT "Neural Amp Modeler's pictures in the bundle made the same as Assets/amp")

juce_add_binary_data(LiveRoomAssets SOURCES
    Assets/appicon.png
    Assets/remote.html
    Assets/credits.json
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
    set(LIVEROOM_PLATFORM_LIBRARIES bcrypt winsqlite3)   # (Windows' own SHA-256, Source/win/PlatformWin.cpp; Windows' own SQLite, SuperiorState.cpp: the plan's 2.2)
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

# liveroom-media, the helper program that imports a song and separates it into parts (docs/stem-split-plan.md,
# section 5 and appendix A 4.1; Source/Media/Media.h says what it is). A command-line program of its own: Live Room
# starts it and reads its lines, so that a damaged file or a model that runs out of memory can end only the helper.
# Nothing of it is compiled into Live Room, and Live Room's own target is not changed by it.
#
# On a Mac its models run on MLX (Apple's array library, MIT). The owner said yes to shipping it with Live Room
# (2026-12-22): it is pinned at third_party/mlx (version and source in third_party/mlx/VERSION; like the rest of
# third_party/ it is not in git) and used from there by every build, the installed one included. It must hold
# include/mlx/mlx.h, lib/libmlx.dylib, lib/mlx.metallib and share/cmake/MLX. LIVEROOM_MLX_DIR can point elsewhere
# (for example the `mlx` folder of a Python environment that has the mlx package); LIVEROOM_MEDIA=OFF leaves the
# helper out. Without a usable MLX the helper is left out and everything else is built exactly as before.
# Windows: not built yet (appendix A 11).
set(LIVEROOM_MLX_DIR "" CACHE PATH "MLX for liveroom-media, if not third_party/mlx: the folder holding include/, lib/libmlx.dylib and share/cmake/MLX")
option(LIVEROOM_MEDIA "Build liveroom-media, the helper that imports and separates songs (needs MLX)" ON)
set(LIVEROOM_MLX "${LIVEROOM_MLX_DIR}")
if(NOT LIVEROOM_MLX AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mlx/include/mlx/mlx.h")
    set(LIVEROOM_MLX "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mlx")
endif()
if(NOT LIVEROOM_MEDIA)
    set(LIVEROOM_MLX "")
endif()
set(LIVEROOM_MEDIA_BUILT FALSE)
if(APPLE AND LIVEROOM_MLX)
    if(EXISTS "${LIVEROOM_MLX}/share/cmake/MLX/MLXConfig.cmake" AND EXISTS "${LIVEROOM_MLX}/lib/libmlx.dylib"
            AND EXISTS "${LIVEROOM_MLX}/lib/mlx.metallib" AND EXISTS "${LIVEROOM_MLX}/include/mlx/mlx.h")
        find_package(MLX CONFIG QUIET PATHS "${LIVEROOM_MLX}" NO_DEFAULT_PATH)
    endif()
    if(MLX_FOUND AND TARGET mlx)
        juce_add_console_app(LiveRoomMedia PRODUCT_NAME "liveroom-media")
        juce_generate_juce_header(LiveRoomMedia)
        target_sources(LiveRoomMedia PRIVATE
            Source/Media/Main.cpp
            Source/Media/Protocol.cpp
            Source/Media/Files.cpp
            Source/Media/Loudness.cpp
            Source/Media/Stage.cpp
            Source/Media/TestFir.cpp
            Source/Media/MlxModels.cpp
            Source/Media/Pack.cpp
            Source/Media/Split.cpp
            Source/mac/MediaMac.cpp)
        target_compile_definitions(LiveRoomMedia PRIVATE
            DONT_SET_USING_JUCE_NAMESPACE=1   # (MLX's and CoreAudio's names stay their own)
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_USE_FLAC=1
            JUCE_USE_OGGVORBIS=1)
        target_link_libraries(LiveRoomMedia PRIVATE
            juce::juce_audio_formats
            mlx
            "-framework AudioToolbox" "-framework Accelerate"
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
        # (the build folder's helper looks for libmlx.dylib in MLX's own folder, where mlx.metallib is beside it)
        set_target_properties(LiveRoomMedia PROPERTIES OUTPUT_NAME "liveroom-media" BUILD_RPATH "${LIVEROOM_MLX}/lib")
        set(LIVEROOM_MEDIA_BUILT TRUE)
    endif()
endif()
if(LIVEROOM_MEDIA_BUILT)
    # Into the app's bundle (step H3: Live Room starts it from beside its own binary): Contents/MacOS/liveroom-media, with
    # MLX's library and its Metal kernels in Contents/Frameworks (MLX finds mlx.metallib beside libmlx.dylib) and the
    # copy's run path pointing there (and libjaccl.dylib, which libmlx.dylib needs, where MLX has it), signed again (ad hoc) after that change. Wherever the helper is built: the
    # installed app too (deploy.sh signs these with the app's own identity before it signs the app).
    set(LIVEROOM_MEDIA_STAMP "${CMAKE_CURRENT_BINARY_DIR}/liveroom-media-in-bundle.stamp")
    # (libmlx.dylib asks for libjaccl.dylib, MLX's own, beside it in newer versions)
    file(GLOB LIVEROOM_MLX_MORE "${LIVEROOM_MLX}/lib/libjaccl.dylib")
    set(LIVEROOM_BUNDLE "$<TARGET_BUNDLE_CONTENT_DIR:LiveRoom>")
    add_custom_command(OUTPUT "${LIVEROOM_MEDIA_STAMP}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${LIVEROOM_BUNDLE}/Frameworks"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${LIVEROOM_MLX}/lib/libmlx.dylib" "${LIVEROOM_MLX}/lib/mlx.metallib" ${LIVEROOM_MLX_MORE} "${LIVEROOM_BUNDLE}/Frameworks/"
        COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:LiveRoomMedia>" "${LIVEROOM_BUNDLE}/MacOS/liveroom-media"
        COMMAND install_name_tool -rpath "${LIVEROOM_MLX}/lib" "@executable_path/../Frameworks" "${LIVEROOM_BUNDLE}/MacOS/liveroom-media"
        COMMAND codesign --force --sign - "${LIVEROOM_BUNDLE}/MacOS/liveroom-media"
        COMMAND ${CMAKE_COMMAND} -E touch "${LIVEROOM_MEDIA_STAMP}"
        DEPENDS LiveRoomMedia "$<TARGET_FILE:LiveRoomMedia>" "$<TARGET_FILE:LiveRoom>"
        COMMENT "liveroom-media and MLX into the Live Room bundle")
    add_custom_target(LiveRoomMediaInBundle ALL DEPENDS "${LIVEROOM_MEDIA_STAMP}")
    add_dependencies(LiveRoomMediaInBundle LiveRoom LiveRoomMedia)
    message(STATUS "liveroom-media (imports and separates songs): built, with MLX from ${LIVEROOM_MLX}, and put in the bundle")
elseif(LIVEROOM_MLX)
    message(STATUS "liveroom-media (imports and separates songs): NOT built: no usable MLX in ${LIVEROOM_MLX}; it must hold include/mlx/mlx.h, lib/libmlx.dylib, lib/mlx.metallib and share/cmake/MLX. Live Room itself is built as before.")
else()
    message(STATUS "liveroom-media (imports and separates songs): NOT built: no MLX (third_party/mlx is missing and LIVEROOM_MLX_DIR is not set, or LIVEROOM_MEDIA is OFF). Live Room itself is built as before.")
endif()
