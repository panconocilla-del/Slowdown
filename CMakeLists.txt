cmake_minimum_required(VERSION 3.22)

# Static MSVC runtime: the .vst3 works without installing the Visual C++ redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

project(ReelXSpeed VERSION 1.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: a local checkout (-DJUCE_SOURCE=...) or downloaded at configure time
if(JUCE_SOURCE)
    add_subdirectory(${JUCE_SOURCE} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.18-security
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

set(REELX_FORMATS VST3)
if(APPLE)
    list(APPEND REELX_FORMATS AU)
endif()

juce_add_plugin(ReelXSpeed
    COMPANY_NAME "panconocilla"
    PRODUCT_NAME "REEL-X Speed"
    PLUGIN_MANUFACTURER_CODE Rexl
    PLUGIN_CODE Rxsp
    FORMATS ${REELX_FORMATS}
    BUNDLE_ID com.panconocilla.reelxspeed
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Fx "Pitch Shift"
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(ReelXSpeedAssets SOURCES Assets/case.png Assets/knob_strip.png Assets/DejaVuSansMono-Bold.ttf)

target_sources(ReelXSpeed PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/TurtleScene.cpp)

target_include_directories(ReelXSpeed PRIVATE Source common)

target_compile_definitions(ReelXSpeed PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(ReelXSpeed
    PRIVATE
        ReelXSpeedAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline test of the varispeed engine (no host needed)
option(REELX_TESTS "Build the DSP test" OFF)
if(REELX_TESTS)
    add_executable(varispeed_test tests/varispeed_test.cpp)
    target_include_directories(varispeed_test PRIVATE Source)
    add_executable(turbo_test tests/turbo_test.cpp)
    target_include_directories(turbo_test PRIVATE Source)
endif()

if(REELX_SNAPSHOT)
    juce_add_console_app(ui_snapshot)
    target_sources(ui_snapshot PRIVATE tests/ui_snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/TurtleScene.cpp)
    target_include_directories(ui_snapshot PRIVATE Source common)
    target_compile_definitions(ui_snapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Build_Standalone=0)
    target_link_libraries(ui_snapshot PRIVATE ReelXSpeedAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()

# The real processor driven like a host does
if(REELX_HOST_TEST)
    juce_add_console_app(host_test)
    target_sources(host_test PRIVATE tests/host_test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/TurtleScene.cpp)
    target_include_directories(host_test PRIVATE Source common)
    target_compile_definitions(host_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Build_Standalone=0)
    target_link_libraries(host_test PRIVATE ReelXSpeedAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
