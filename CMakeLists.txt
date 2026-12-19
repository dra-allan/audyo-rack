cmake_minimum_required(VERSION 3.22)

project(AudyoRack VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

option(AUDYO_COPY_PLUGIN "Copy the built plugin into the system plugin folder" ON)
option(AUDYO_BUILD_TESTS "Build the engine test runner" ON)
option(AUDYO_LOW_MEMORY_BUILD "Use lighter optimisation flags for machines short on RAM" OFF)

set(AUDYO_CONFIG_FLAGS_TARGET juce::juce_recommended_config_flags)
if(AUDYO_LOW_MEMORY_BUILD)
    add_library(audyo_low_memory_flags INTERFACE)
    target_compile_options(audyo_low_memory_flags INTERFACE $<$<CONFIG:Release>:-O1>)
    set(AUDYO_CONFIG_FLAGS_TARGET audyo_low_memory_flags)
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.9
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(AUDYO_FORMATS VST3)
if(APPLE)
    list(APPEND AUDYO_FORMATS AU)
endif()

# The HTML editor is embedded so the plugin has no runtime file dependencies.
juce_add_binary_data(AudyoRackAssets
    SOURCES
        Resources/DrenchVMR.final.html)

juce_add_plugin(AudyoRack
    PRODUCT_NAME "DRENCH Audyo Rack"
    COMPANY_NAME "Audyo Machine"
    BUNDLE_ID "com.audyomachine.audyorack"
    PLUGIN_MANUFACTURER_CODE Audm
    PLUGIN_CODE Audr
    FORMATS ${AUDYO_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD ${AUDYO_COPY_PLUGIN}
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect)

set(AUDYO_SOURCES
    Source/Drench/DrenchParameters.cpp
    Source/Drench/DrenchModules.cpp
    Source/Drench/DrenchEngine.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_sources(AudyoRack PRIVATE ${AUDYO_SOURCES})

if(APPLE)
    set(AUDYO_WEB_BROWSER_VALUE 1)
else()
    # Linux CI/headless builds use the headless editor fallback.
    set(AUDYO_WEB_BROWSER_VALUE 0)
endif()

target_compile_definitions(AudyoRack
    PUBLIC
        JUCE_WEB_BROWSER=${AUDYO_WEB_BROWSER_VALUE}
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        AUDYO_VERSION="1.0.0")

target_link_libraries(AudyoRack
    PRIVATE
        AudyoRackAssets
        juce::juce_audio_processors
        juce::juce_audio_basics
        juce::juce_dsp
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        ${AUDYO_CONFIG_FLAGS_TARGET})

if(AUDYO_BUILD_TESTS)
    juce_add_console_app(AudyoRackTests PRODUCT_NAME "AudyoRackTests")

    target_sources(AudyoRackTests PRIVATE
        ${AUDYO_SOURCES}
        Tests/DrenchTests.cpp)

    target_compile_definitions(AudyoRackTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_DISPLAY_SPLASH_SCREEN=0
            AUDYO_VERSION="1.0.0")

    target_link_libraries(AudyoRackTests
        PRIVATE
            juce::juce_audio_processors
            juce::juce_audio_basics
            juce::juce_dsp
            juce::juce_gui_basics
            juce::juce_gui_extra
            ${AUDYO_CONFIG_FLAGS_TARGET})

    enable_testing()
    add_test(NAME AudyoRackDrenchTests COMMAND AudyoRackTests)
endif()
