cmake_minimum_required(VERSION 3.22)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(PitchPill VERSION 0.2.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(JUCE_SOURCE)
    add_subdirectory(${JUCE_SOURCE} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.18-security GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

set(PILL_FORMATS VST3)
if(APPLE)
    list(APPEND PILL_FORMATS AU)
endif()

juce_add_plugin(PitchPill
    COMPANY_NAME "panconocilla"
    PRODUCT_NAME "PITCH PILL"
    PLUGIN_MANUFACTURER_CODE Pcnc
    PLUGIN_CODE Ppil
    FORMATS ${PILL_FORMATS}
    BUNDLE_ID com.panconocilla.pitchpill
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Fx "Pitch Shift"
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(PitchPillAssets SOURCES Assets/sticker.png Assets/bezel.png Assets/PermanentMarker.ttf Assets/DejaVuSansMono-Bold.ttf)

set(PILL_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/PillScreen.cpp)
target_sources(PitchPill PRIVATE ${PILL_SOURCES})
set(PILL_INCLUDES Source ../common third_party/signalsmith-stretch/include third_party/signalsmith-linear/include)
target_include_directories(PitchPill PRIVATE ${PILL_INCLUDES})
if(MSVC)
    target_compile_options(PitchPill PRIVATE /bigobj)
endif()
target_compile_definitions(PitchPill PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(PitchPill PRIVATE PitchPillAssets juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

if(PILL_SNAPSHOT)
    juce_add_console_app(pill_snapshot)
    target_sources(pill_snapshot PRIVATE tests/ui_snapshot.cpp ${PILL_SOURCES})
    target_include_directories(pill_snapshot PRIVATE ${PILL_INCLUDES})
    target_compile_definitions(pill_snapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(pill_snapshot PRIVATE PitchPillAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()

# Exhaustive checks: drawing speed, and the plugin driven like a host does
if(PILL_TESTS)
    foreach(t paint_test full_test mouse_test)
        if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/${t}.cpp)
            juce_add_console_app(${t})
            target_sources(${t} PRIVATE tests/${t}.cpp ${PILL_SOURCES})
            target_include_directories(${t} PRIVATE ${PILL_INCLUDES})
            target_compile_definitions(${t} PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
            target_link_libraries(${t} PRIVATE PitchPillAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
        endif()
    endforeach()
    # the finished .vst3, loaded by a host
    juce_add_console_app(host_test)
    target_sources(host_test PRIVATE tests/host_test.cpp)
    target_compile_definitions(host_test PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(host_test PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
