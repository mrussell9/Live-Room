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
# platform, StageArtWin.cpp is the room with no pictures, PluginScreenWin.cpp and PluginEmbedTrialWin.cpp say "not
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
    set(LIVEROOM_STAGE_ART     Source/win/StageArtWin.cpp)
    set(LIVEROOM_NATIVE        Source/win/PlatformWin.cpp)
else()
    message(FATAL_ERROR "Live Room is built for macOS and (docs/windows-port-plan.md) for Windows only")
endif()

target_sources(LiveRoom PRIVATE
    Source/Main.cpp
    Source/Engine.cpp
    Source/PluginPedals.cpp
    Source/PluginEditors.cpp
    ${LIVEROOM_EMBED_TRIAL}       # EMBED TRIAL (with the .mm below)
    Source/MainComponent.cpp
    Source/ChannelStrip.cpp
    Source/MixerPanel.cpp
    Source/StagePanel.cpp
    Source/PlayerNeeds.cpp
    Source/PlayerScreen.cpp
    Source/GearRoom.cpp
    Source/GearSidebar.cpp
    Source/PluginPlace.cpp
    ${LIVEROOM_PLUGIN_SCREEN}
    Source/StagePlaces.cpp
    ${LIVEROOM_STAGE_ART}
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
    Assets/room.jpg
    Assets/appicon.png
    Assets/drums_blue.png
    Assets/drums_black.png
    Assets/toneking_turquoise.png
    Assets/toneking_red.png
    Assets/toneking_brown.png
    Assets/toneking_cream.png
    Assets/nolly_head_clean.png
    Assets/nolly_cab_clean.png
    Assets/nolly_head_crunch.png
    Assets/nolly_cab_crunch.png
    Assets/nolly_head_rhythm.png
    Assets/nolly_cab_rhythm.png
    Assets/nolly_head_lead.png
    Assets/nolly_cab_lead.png
    Assets/darkglass_cab_2x10.png
    Assets/darkglass_cab_8x10.png
    Assets/darkglass_pedal_b7k.png
    Assets/darkglass_pedal_vdu.png
    Assets/guitar_strat.png
    Assets/guitar_lespaul.png
    Assets/guitar_es335.png
    Assets/guitar_acoustic.png
    Assets/bass_pbass.png
    Assets/bass_pjbass.png
    Assets/bass_ric4001.png
    Assets/keys.png
    Assets/vocals.png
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
# "No warnings" and "found as system headers" in each compiler's own spelling. Nothing here asks for AVX2 or the
# like: if Windows ever does, on LiveRoomNam and Amp.cpp together or on neither (the plan's 2.5).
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

# The live 3D room (docs/stage-photoreal-plan.md section 9; phase L0, a prototype). OFF unless asked for: the installed
# app is built without it. ON needs Filament unpacked in third_party/filament (not in git), and even then the room
# shows only in a test copy started with LIVEROOM_STAGE_LIVE=<folder>. Only Source/StageLive.mm sees the engine.
option(LIVEROOM_STAGE_LIVE "Build the prototype of the live 3D room (needs third_party/filament)" OFF)
if(LIVEROOM_STAGE_LIVE AND NOT APPLE)
    message(FATAL_ERROR "LIVEROOM_STAGE_LIVE is the Mac's only: the live 3D room is written for Metal and was dropped (docs/windows-port-plan.md 2.1)")
endif()
if(LIVEROOM_STAGE_LIVE)
    set(LIVEROOM_FILAMENT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/filament/v1.81.1/filament")
    if(NOT EXISTS "${LIVEROOM_FILAMENT}/lib/arm64/libfilament.a")
        message(FATAL_ERROR "LIVEROOM_STAGE_LIVE is ON but Filament is not in ${LIVEROOM_FILAMENT}")
    endif()
    target_sources(LiveRoom PRIVATE Source/StageLive.mm Source/StageLiveView.cpp)
    # Filament is built without run-time type information, and its tone curve is subclassed in StageLive.mm
    set_source_files_properties(Source/StageLive.mm PROPERTIES
        COMPILE_OPTIONS "-fno-rtti"
        INCLUDE_DIRECTORIES "${LIVEROOM_FILAMENT}/include")
    target_compile_definitions(LiveRoom PRIVATE LIVEROOM_STAGE_LIVE=1)
    file(STRINGS Tests/stage_live_libs.txt LIVEROOM_FILAMENT_LIBS)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS Tests/stage_live_libs.txt)
    separate_arguments(LIVEROOM_FILAMENT_LIBS)
    target_link_directories(LiveRoom PRIVATE "${LIVEROOM_FILAMENT}/lib/arm64")
    target_link_libraries(LiveRoom PRIVATE ${LIVEROOM_FILAMENT_LIBS}
        "-framework Metal" "-framework QuartzCore" "-framework CoreVideo" "-framework IOKit"
        "-framework UniformTypeIdentifiers" "-framework OpenGL" "-framework IOSurface")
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
