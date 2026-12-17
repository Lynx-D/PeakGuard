cmake_minimum_required(VERSION 3.22)

project(PeakGuard
    VERSION 1.0.0
    DESCRIPTION "Transparent brickwall limiter for Elgato Wave Link 3"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE
    GIT_PROGRESS TRUE)
FetchContent_MakeAvailable(JUCE)

option(PEAKGUARD_BUILD_TESTS "Build the Catch2 test executable" ON)

if(PEAKGUARD_BUILD_TESTS)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.16.1
        GIT_SHALLOW TRUE
        GIT_PROGRESS TRUE)
    FetchContent_MakeAvailable(Catch2)
endif()

set(PEAKGUARD_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/dsp/Oversampler.cpp
    src/dsp/PeakDetector.cpp
    src/dsp/LookaheadBuffer.cpp
    src/dsp/GainEnvelope.cpp
    src/dsp/Limiter.cpp
    src/parameters/PluginParameters.cpp)

juce_add_plugin(PeakGuard
    COMPANY_NAME "PeakGuard"
    BUNDLE_ID com.peakguard.peakguard
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE PkGd
    PLUGIN_CODE PgLm
    FORMATS VST3
    PRODUCT_NAME "PeakGuard"
    VST3_CATEGORIES "Fx Dynamics"
    VST3_AUTO_MANIFEST TRUE)

target_sources(PeakGuard PRIVATE ${PEAKGUARD_SOURCES})

target_include_directories(PeakGuard PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_definitions(PeakGuard
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1)

target_link_libraries(PeakGuard
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(PeakGuard PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(PeakGuard PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(PEAKGUARD_BUILD_TESTS)
    enable_testing()

    add_executable(PeakGuardTests
        tests/LimiterTests.cpp
        tests/ParameterTests.cpp
        ${PEAKGUARD_SOURCES})

    target_include_directories(PeakGuardTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/tests)

    target_compile_definitions(PeakGuardTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1)

    target_link_libraries(PeakGuardTests
        PRIVATE
            Catch2::Catch2WithMain
            juce::juce_audio_utils
            juce::juce_dsp
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    if(MSVC)
        target_compile_options(PeakGuardTests PRIVATE /W4 /permissive- /utf-8)
        # juce_gui_basics requests the Windows subsystem. Keep the test runner a console app.
        target_link_options(PeakGuardTests PRIVATE "/SUBSYSTEM:CONSOLE" "/ENTRY:mainCRTStartup")
    else()
        target_compile_options(PeakGuardTests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    include(CTest)
    include(Catch)
    catch_discover_tests(PeakGuardTests)
endif()
