cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")
project(LiveRoom VERSION 0.1.0 LANGUAGES C CXX OBJCXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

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

target_sources(LiveRoom PRIVATE
    Source/Main.cpp
    Source/Engine.cpp
    Source/PluginPedals.cpp
    Source/PluginEditors.cpp
    Source/PluginEmbedTrial.cpp   # EMBED TRIAL (with the .mm below)
    Source/MainComponent.cpp
    Source/ChannelStrip.cpp
    Source/MixerPanel.cpp
    Source/StagePanel.cpp
    Source/PlayerNeeds.cpp
    Source/PlayerScreen.cpp
    Source/GearRoom.cpp
    Source/GearSidebar.cpp
    Source/PluginPlace.cpp
    Source/PluginScreen.cpp
    Source/StagePlaces.cpp
    Source/StageArt.cpp
    Source/StageRoom.cpp
    Source/Credits.cpp
    Source/InspectorList.cpp
    Source/Remote.cpp
    Source/DrumNotes.cpp
    Source/DrumNotesPanel.cpp
    Source/Presets.cpp
    Source/SuperiorState.cpp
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
    Source/Studio/StudioSheets.cpp
    Source/Studio/StudioTest.cpp
    Source/Studio/StudioView.cpp
    Source/Studio/TrackHeader.cpp
    Source/Studio/TransportBar.cpp
    Source/PluginEmbedTrial.mm
    Source/PluginScreen.mm
    Source/Snapshot.mm)

# Artwork rendered by art/render.py
# The Stage's two picture sets (the stage-artist's) go into the bundle: Assets/stage/catalogue as Resources/stage (the
# live room) and Assets/stage/equipment as Resources/stage-equipment (the equipment room), where stage::artFolder looks.
# Each is MIRRORED (cmake/mirror_folder.cmake): the bundle's folder holds exactly what the source holds, so a set that
# was replaced leaves nothing behind in the app, and a build that changed no picture copies none. The folders are looked
# for when the app is linked, not when cmake is run; a set that is not there leaves its room plain.
add_custom_command(TARGET LiveRoom POST_BUILD
    COMMAND ${CMAKE_COMMAND} -D "FROM=${CMAKE_CURRENT_SOURCE_DIR}/Assets/stage/catalogue"
            -D "TO=$<TARGET_BUNDLE_CONTENT_DIR:LiveRoom>/Resources/stage"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/mirror_folder.cmake"
    COMMAND ${CMAKE_COMMAND} -D "FROM=${CMAKE_CURRENT_SOURCE_DIR}/Assets/stage/equipment"
            -D "TO=$<TARGET_BUNDLE_CONTENT_DIR:LiveRoom>/Resources/stage-equipment"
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
    Assets/stage/credits.json)

# The live 3D room (docs/stage-photoreal-plan.md section 9; phase L0, a prototype). OFF unless asked for: the installed
# app is built without it. ON needs Filament unpacked in third_party/filament (not in git), and even then the room
# shows only in a test copy started with LIVEROOM_STAGE_LIVE=<folder>. Only Source/StageLive.mm sees the engine.
option(LIVEROOM_STAGE_LIVE "Build the prototype of the live 3D room (needs third_party/filament)" OFF)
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

target_compile_definitions(LiveRoom PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_AU=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:LiveRoom,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:LiveRoom,JUCE_VERSION>")

target_link_libraries(LiveRoom PRIVATE
    LiveRoomAssets
    juce::juce_audio_utils
    "-framework CoreImage"
    "-framework ImageIO"
    sqlite3
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
