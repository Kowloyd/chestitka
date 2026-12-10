cmake_minimum_required(VERSION 3.22)

# macOS: universal binary (Apple Silicon M1–M5 + Intel). These must be set
# BEFORE project(), otherwise CMake ignores them. (No effect on Windows/Linux.)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project(CESTITKA VERSION 1.2.0 LANGUAGES C CXX)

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

juce_add_plugin(Cestitka
    COMPANY_NAME                "Cestitka Audio"
    # Ime u DAW listi mora biti ASCII: VST3 SDK alat koji pravi moduleinfo.json
    # pokvari "Č", pa ga host (Cubase, Bitwig, ...) ne bi mogao učitati.
    # Na samoj pedali (GUI) piše "Čestitka".
    PLUGIN_NAME                 "Cestitka"
    PRODUCT_NAME                "Cestitka"
    BUNDLE_ID                   "com.cestitka.cestitka"
    PLUGIN_MANUFACTURER_CODE    Cstk
    PLUGIN_CODE                 Ctk1
    DESCRIPTION                 "Granular delay and pitch shifter"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Delay Pitch Shift
    AU_MAIN_TYPE                kAudioUnitType_Effect
    FORMATS                     ${CESTITKA_FORMATS})

juce_generate_juce_header(Cestitka)

target_sources(Cestitka PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PedalLookAndFeel.cpp)

juce_add_binary_data(CestitkaData SOURCES
    Resources/InterDisplay-Light.otf
    Resources/Inter-Medium.otf
    Resources/Inter-SemiBold.otf
    Resources/Syne-Regular.ttf
    Resources/Syne-ExtraBold.ttf
    Resources/logo.png)
# Logo: Resources/logo.png (white print, transparent background). To change it,
# replace that file; without it the header simply shows fiftyONE³ + CHESTITKA!.

target_compile_definitions(Cestitka PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

if(MSVC)
    target_compile_options(Cestitka PRIVATE /utf-8)
endif()

target_link_libraries(Cestitka
    PRIVATE
        CestitkaData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ------------------------------------------------------------------------------
# DSP unit test (no JUCE):  ctest --test-dir build
# ------------------------------------------------------------------------------
enable_testing()
add_executable(CestitkaEngineTest tests/engine_test.cpp)
target_include_directories(CestitkaEngineTest PRIVATE Source)
add_test(NAME engine COMMAND CestitkaEngineTest)
