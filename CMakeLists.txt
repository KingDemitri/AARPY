cmake_minimum_required(VERSION 3.22)
set(PLUGIN_VERSION "0.1.0" CACHE STRING "Set by GitHub Actions: goes up with every build")
project(AARPY VERSION ${PLUGIN_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(AARPY_BUILD_TESTS "Build the headless test app" OFF)
option(AARPY_MINIMAL_X11 "Build without Xrandr/Xinerama/Xcursor headers (local Linux only)" OFF)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

# Never change PLUGIN_CODE or PLUGIN_MANUFACTURER_CODE: saved projects find the plugin by them.
juce_add_plugin(AARPY
    COMPANY_NAME "KingDemitri"
    PRODUCT_NAME "AARPY"
    PLUGIN_MANUFACTURER_CODE Kdmt
    PLUGIN_CODE Arpy
    FORMATS VST3 AU Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Modulation
    AU_MAIN_TYPE kAudioUnitType_Effect)

set(AARPY_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_sources(AARPY PRIVATE ${AARPY_SOURCES})
target_include_directories(AARPY PRIVATE Source engine)

set(AARPY_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_ALSA=0
    JUCE_JACK=0)
if(AARPY_BUILD_TESTS)
    list(APPEND AARPY_DEFS JUCE_MODAL_LOOPS_PERMITTED=1)
endif()
if(AARPY_MINIMAL_X11)
    list(APPEND AARPY_DEFS JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
endif()
target_compile_definitions(AARPY PUBLIC ${AARPY_DEFS})

target_link_libraries(AARPY
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(NOT WIN32)
    target_link_libraries(AARPY PUBLIC juce::juce_recommended_lto_flags)
endif()

if(AARPY_BUILD_TESTS)
    juce_add_console_app(AARPYTests PRODUCT_NAME "AARPYTests")
    target_sources(AARPYTests PRIVATE Tests/TestMain.cpp)
    target_include_directories(AARPYTests PRIVATE Source engine ${juce_SOURCE_DIR}/modules)
    target_compile_definitions(AARPYTests PRIVATE ${AARPY_DEFS} JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
        JUCE_MODULE_AVAILABLE_juce_core=1 JUCE_MODULE_AVAILABLE_juce_events=1 JUCE_MODULE_AVAILABLE_juce_data_structures=1
        JUCE_MODULE_AVAILABLE_juce_graphics=1 JUCE_MODULE_AVAILABLE_juce_gui_basics=1 JUCE_MODULE_AVAILABLE_juce_gui_extra=1
        JUCE_MODULE_AVAILABLE_juce_audio_basics=1 JUCE_MODULE_AVAILABLE_juce_audio_processors=1 JUCE_MODULE_AVAILABLE_juce_audio_formats=1
        JUCE_MODULE_AVAILABLE_juce_audio_devices=1 JUCE_MODULE_AVAILABLE_juce_audio_utils=1 JUCE_MODULE_AVAILABLE_juce_dsp=1)
    target_link_libraries(AARPYTests PRIVATE AARPY juce::juce_recommended_config_flags)
    if(UNIX AND NOT APPLE)
        target_link_libraries(AARPYTests PRIVATE X11)
    endif()
endif()
