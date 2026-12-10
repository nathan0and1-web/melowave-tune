cmake_minimum_required(VERSION 3.22)

project(MeloWaveTune VERSION 1.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: use the local copy when present, otherwise fetch it (CI friendly).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/JUCE/CMakeLists.txt")
    add_subdirectory(libs/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(MeloWaveTune
    COMPANY_NAME "MeloWave Studio"
    COMPANY_WEBSITE "https://melowawestudio.netlify.app"
    BUNDLE_ID "com.melowavestudio.melowavetune"
    PLUGIN_MANUFACTURER_CODE Mlwv
    PLUGIN_CODE MlTn
    FORMATS VST3 Standalone AU
    PRODUCT_NAME "MeloWave Tune"
    DESCRIPTION "Real-time vocal pitch correction (autotune-style) with scale quantization and formant control"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx" "Pitch Shift"
    AU_MAIN_TYPE "kAudioUnitType_Effect")

target_sources(MeloWaveTune
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/LicenseManager.cpp)

target_include_directories(MeloWaveTune PRIVATE Source)

# Licence verification is fully offline (Ed25519 signatures): no network, no curl.
target_compile_definitions(MeloWaveTune
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(MeloWaveTune
    PRIVATE
        juce::juce_audio_utils
        juce::juce_data_structures
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# --- Standalone DSP tests and offline demo renderer (no JUCE needed) --------
option(MELOWAVE_TUNE_BUILD_TESTS "Build the standalone DSP tests, licence tests and demo renderer" ON)
if(MELOWAVE_TUNE_BUILD_TESTS)
    add_executable(engine_test tests/engine_test.cpp)
    target_include_directories(engine_test PRIVATE Source)

    add_executable(offline_render tools/offline_render.cpp)
    target_include_directories(offline_render PRIVATE Source)

    juce_add_console_app(LicenseTest PRODUCT_NAME "MeloWave Tune License Test")
    target_sources(LicenseTest PRIVATE tests/license_test.cpp)
    target_include_directories(LicenseTest PRIVATE Source)
    target_compile_definitions(LicenseTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(LicenseTest PRIVATE juce::juce_core
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    juce_generate_juce_header(LicenseTest)
endif()
