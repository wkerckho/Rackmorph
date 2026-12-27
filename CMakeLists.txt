cmake_minimum_required(VERSION 3.22)
# without this a macOS build only runs on the OS version of the build machine
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
project(RackMorph VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# static runtime: the released Windows binaries must not need the Visual C++ redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.17-security
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(RM_FORMATS VST3 AU Standalone)
else()
    set(RM_FORMATS VST3 Standalone)
endif()

juce_add_plugin(RackMorph
    COMPANY_NAME "Achtpoot Audio"
    BUNDLE_ID com.achtpootaudio.rackmorph
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    PLUGIN_MANUFACTURER_CODE Acht
    PLUGIN_CODE Rkmo
    FORMATS ${RM_FORMATS}
    PRODUCT_NAME "RackMorph"
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(RackMorph PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(RackMorph PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(RackMorph
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Headless DSP/state self-test
juce_add_console_app(RackMorphSelfTest PRODUCT_NAME "RackMorphSelfTest")
target_sources(RackMorphSelfTest PRIVATE Tests/SelfTest.cpp)
target_compile_definitions(RackMorphSelfTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(RackMorphSelfTest PRIVATE RackMorph juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

# Renders the editor with a demo project to PNG files (the manual's screenshots)
juce_add_console_app(RackMorphSnapshot PRODUCT_NAME "RackMorphSnapshot")
target_sources(RackMorphSnapshot PRIVATE Tools/Snapshot.cpp)
target_compile_definitions(RackMorphSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(RackMorphSnapshot PRIVATE RackMorph juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

enable_testing()
add_test(NAME selftest COMMAND RackMorphSelfTest)
