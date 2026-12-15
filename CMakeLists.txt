cmake_minimum_required(VERSION 3.22)

# macOS: universal binary (Apple Silicon M1–M5 + Intel). These must be set
# BEFORE project(), otherwise CMake ignores them. (No effect on Windows/Linux.)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project(CESTITKA VERSION 1.4.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ------------------------------------------------------------------------------
# JUCE: use a local checkout if JUCE_DIR is given, otherwise download it.
#   cmake -B build -DJUCE_DIR=/path/to/JUCE
# ------------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# ------------------------------------------------------------------------------
set(CESTITKA_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND CESTITKA_FORMATS AU)
endif()

juce_add_binary_data(CestitkaData SOURCES
    Resources/Inter-Medium.otf
    Resources/Inter-SemiBold.otf
    Resources/Montserrat-Regular.ttf
    Resources/Montserrat-SemiBold.ttf
    Resources/Montserrat-ExtraBold.ttf
    Resources/logo.png)

# Shared settings for every CHESTITKA! plugin target
function(cestitka_setup target)
    target_sources(${target} PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PedalLookAndFeel.cpp
        Source/Presets.cpp)
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8)
    endif()
    target_link_libraries(${target}
        PRIVATE
            CestitkaData
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

# ------------------------------------------------------------------------------
# Main plugin: VST3 / AU (Audio FX) / Standalone.
# The DAW list name is ASCII ("Cestitka"): the VST3 SDK tool that writes
# moduleinfo.json breaks non-ASCII letters, and hosts would fail to load it.
juce_add_plugin(Cestitka
    COMPANY_NAME                "Cestitka Audio"
    PLUGIN_NAME                 "Cestitka"
    PRODUCT_NAME                "Cestitka"
    BUNDLE_ID                   "com.cestitka.cestitka"
    PLUGIN_MANUFACTURER_CODE    Cstk
    PLUGIN_CODE                 Ctk1
    DESCRIPTION                 "Granular delay and pitch shifter"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE      # VST3: MIDI in/out on the effect (MIDI learn, Program Change)
    NEEDS_MIDI_OUTPUT           TRUE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Delay Pitch Shift
    AU_MAIN_TYPE                kAudioUnitType_Effect        # Logic: insert in any Audio FX slot
    FORMATS                     ${CESTITKA_FORMATS})
juce_generate_juce_header(Cestitka)
cestitka_setup(Cestitka)

# ------------------------------------------------------------------------------
# macOS only: "Cestitka MIDI", the same plugin as an AU MIDI-controlled effect.
# Logic only sends MIDI to Audio Units of this type: load it on a software
# instrument track (AU MIDI-controlled Effects) and pick the guitar track in its
# Side Chain menu. Then the built-in MIDI LEARN, Program Change and MIDI OUT work.
if(APPLE)
    juce_add_plugin(CestitkaMidi
        COMPANY_NAME                "Cestitka Audio"
        PLUGIN_NAME                 "Cestitka MIDI"
        PRODUCT_NAME                "Cestitka MIDI"
        BUNDLE_ID                   "com.cestitka.cestitka.midi"
        PLUGIN_MANUFACTURER_CODE    Cstk
        PLUGIN_CODE                 Ctk2
        DESCRIPTION                 "Granular delay and pitch shifter (MIDI-controlled)"
        IS_SYNTH                    FALSE
        NEEDS_MIDI_INPUT            TRUE
        NEEDS_MIDI_OUTPUT           TRUE
        IS_MIDI_EFFECT              FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD     FALSE
        AU_MAIN_TYPE                kAudioUnitType_MusicEffect
        FORMATS                     AU)
    juce_generate_juce_header(CestitkaMidi)
    cestitka_setup(CestitkaMidi)
    target_compile_definitions(CestitkaMidi PUBLIC CESTITKA_SIDECHAIN_INPUT=1)
endif()

# ------------------------------------------------------------------------------
# DSP unit test (no JUCE):  ctest --test-dir build
# ------------------------------------------------------------------------------
enable_testing()
add_executable(CestitkaEngineTest tests/engine_test.cpp)
target_include_directories(CestitkaEngineTest PRIVATE Source)
add_test(NAME engine COMMAND CestitkaEngineTest)

# Plugin-level tests and the GUI snapshot tool (development only):
#   cmake -B build -DCESTITKA_PLUGIN_TESTS=ON
option(CESTITKA_PLUGIN_TESTS "Build plugin-level tests" OFF)
if(CESTITKA_PLUGIN_TESTS)
    foreach(t CestitkaPluginTest CestitkaSnapshot)
        add_executable(${t})
        set_target_properties(${t} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${t}_artefacts/$<CONFIG>")
        # compile against the plugin's own JUCE configuration and link its shared code
        target_include_directories(${t} PRIVATE $<TARGET_PROPERTY:Cestitka,INCLUDE_DIRECTORIES>)
        target_compile_definitions(${t} PRIVATE $<TARGET_PROPERTY:Cestitka,COMPILE_DEFINITIONS>)
        target_link_libraries(${t} PRIVATE Cestitka)
        if(MSVC)
            target_compile_options(${t} PRIVATE /utf-8)
        endif()
    endforeach()
    target_sources(CestitkaPluginTest PRIVATE tests/plugin_test.cpp)
    target_sources(CestitkaSnapshot PRIVATE tests/snapshot.cpp)
endif()
