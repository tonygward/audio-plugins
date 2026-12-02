cmake_minimum_required(VERSION 3.22)

# The one version number for every Songsmith plugin lives in ../VERSION (x.y.z).
set(SONGSMITH_VERSION_FILE "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION")
if(NOT EXISTS "${SONGSMITH_VERSION_FILE}")
    message(FATAL_ERROR "Missing ${SONGSMITH_VERSION_FILE}: the one-line x.y.z version file in the repository root.")
endif()
file(STRINGS "${SONGSMITH_VERSION_FILE}" SONGSMITH_VERSION LIMIT_COUNT 1)
if(NOT SONGSMITH_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "${SONGSMITH_VERSION_FILE} must hold one version as x.y.z (found '${SONGSMITH_VERSION}').")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SONGSMITH_VERSION_FILE}")

project(SongsmithAnalogCompressor VERSION ${SONGSMITH_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Path to the local JUCE checkout (override with -DJUCE_DIR=...)
set(JUCE_DIR "C:/dev/JUCE" CACHE PATH "Path to JUCE source")
add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)

option(FET_COPY_PLUGIN "Copy the VST3 to the system VST3 folder after build (needs admin)" OFF)
option(FET_BUILD_TESTS "Build the AnalogCompressorTests console app (DSP tests + benchmark)" ON)

set(FET_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/FETEngine.cpp
    Source/FETPresets.cpp)

set(FET_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

# --- Names and identity ------------------------------------------------------
# Second plugin of the Songsmith family (see eq/CMakeLists.txt). Code uses
# JucePlugin_Manufacturer / JucePlugin_Name, never literals.
set(FET_COMPANY_NAME "Songsmith Studio")
set(FET_PRODUCT_NAME "Songsmith Analog Compressor")
set(FET_BUNDLE_ID    com.songsmithstudio.songsmithanalogcompressor)

# NEVER CHANGE THESE TWO once released. JUCE builds the VST3 class ID and the AU identity
# (aufx Sfc1 Tnyw) from them, so they are what lets saved sessions find the plugin again.
# The manufacturer code is shared with Songsmith EQ (Tnyw); the plugin code must differ from
# the EQ's (Eq3b). AnalogCompressorTests pins both values.
set(FET_MANUFACTURER_CODE Tnyw)
set(FET_PLUGIN_CODE       Sfc1)

# AU only exists on Apple platforms; Windows stays VST3 + Standalone.
set(FET_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FET_FORMATS AU)
endif()

juce_add_plugin(SongsmithAnalogCompressor
    COMPANY_NAME                "${FET_COMPANY_NAME}"
    PRODUCT_NAME                "${FET_PRODUCT_NAME}"
    PLUGIN_MANUFACTURER_CODE    ${FET_MANUFACTURER_CODE}
    PLUGIN_CODE                 ${FET_PLUGIN_CODE}
    FORMATS                     ${FET_FORMATS}
    BUNDLE_ID                   ${FET_BUNDLE_ID}
    VERSION                     ${PROJECT_VERSION}
    AU_MAIN_TYPE                kAudioUnitType_Effect
    AU_SANDBOX_SAFE             TRUE
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Fx Dynamics
    COPY_PLUGIN_AFTER_BUILD     ${FET_COPY_PLUGIN})

# Shared Songsmith UI library: the embedded Inter font (SIL OFL 1.1, shared/Resources/Fonts), the
# type scale, the title and the base look-and-feel. See docs/style-guide.md.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../shared ${CMAKE_BINARY_DIR}/shared)

target_sources(SongsmithAnalogCompressor PRIVATE ${FET_SOURCES})
target_include_directories(SongsmithAnalogCompressor PRIVATE Source)
target_compile_definitions(SongsmithAnalogCompressor PUBLIC ${FET_DEFINITIONS})

target_link_libraries(SongsmithAnalogCompressor
    PRIVATE
        songsmith_ui
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# --- Tests & benchmark -------------------------------------------------------
if(FET_BUILD_TESTS)
    juce_add_console_app(AnalogCompressorTests PRODUCT_NAME "AnalogCompressorTests")

    target_sources(AnalogCompressorTests PRIVATE Tests/ReferenceTests.cpp Tests/AnalogCompressorTests.cpp Tests/EngineTests.cpp Tests/ColourTests.cpp Tests/AllButtonsEditorTests.cpp Tests/PresetTests.cpp ${FET_SOURCES})
    target_include_directories(AnalogCompressorTests PRIVATE Source)
    target_compile_definitions(AnalogCompressorTests PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1   # the menu picture test mode runs the message loop for a moment (audio-plugins#430)
        "SONGSMITH_REFERENCE_FILE=\"${CMAKE_CURRENT_SOURCE_DIR}/../shared/reference-measurements/analog-compressor.json\""   # audio-plugins#397
        ${FET_DEFINITIONS}
        "JucePlugin_Name=\"${FET_PRODUCT_NAME}\""
        "JucePlugin_Manufacturer=\"${FET_COMPANY_NAME}\""
        # The footer shows the one product version (the console app has no JucePlugin_VersionString of its own).
        "JucePlugin_VersionString=\"${PROJECT_VERSION}\""
        "FET_MANUFACTURER_CODE=\"${FET_MANUFACTURER_CODE}\""
        "FET_PLUGIN_CODE=\"${FET_PLUGIN_CODE}\"")

    target_link_libraries(AnalogCompressorTests
        PRIVATE
            songsmith_ui
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_dsp
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()

# audio-plugins#397: line coverage of the tests (off unless -DSONGSMITH_COVERAGE=ON; see shared/cmake/SongsmithCoverage.cmake).
include(${CMAKE_CURRENT_SOURCE_DIR}/../shared/cmake/SongsmithCoverage.cmake)
songsmith_enable_coverage(AnalogCompressorTests)
