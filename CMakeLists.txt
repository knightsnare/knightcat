cmake_minimum_required(VERSION 3.22)
project(Knightcat VERSION 2.4.1)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

# ---- JUCE: use ./JUCE or ../JUCE if present, otherwise download JUCE 8.0.10
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE/CMakeLists.txt")
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../JUCE ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(KC_FORMATS AU VST3 Standalone)
if(NOT APPLE)
    set(KC_FORMATS VST3 Standalone)
endif()

juce_add_plugin(Knightcat
    COMPANY_NAME "Knightsnare"
    COMPANY_WEBSITE "https://knightsnare.gumroad.com"
    BUNDLE_ID "com.knightsnare.knightcat"
    PLUGIN_MANUFACTURER_CODE Knsn
    PLUGIN_CODE Kcat
    FORMATS ${KC_FORMATS}
    PRODUCT_NAME "Knightcat"
    DESCRIPTION "Tape echo modelled on the WEM Copicat IC300, with reverb"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Delay
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(Knightcat)

file(GLOB KC_RESOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Resources/*)
juce_add_binary_data(KnightcatBinaryData SOURCES ${KC_RESOURCES})

target_sources(Knightcat PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(Knightcat PRIVATE Source Source/ui)

target_compile_definitions(Knightcat PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Knightcat
    PRIVATE
        KnightcatBinaryData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---- offline DSP checks (delay times, levels, runaway feedback, 20 s stress test): -DKC_BUILD_TESTS=ON
option(KC_BUILD_TESTS "Build the offline DSP test" OFF)
if(KC_BUILD_TESTS)
    add_executable(KnightcatDspTest tests/dsp_test.cpp)
    target_include_directories(KnightcatDspTest PRIVATE Source)
    if(MSVC)
        target_compile_definitions(KnightcatDspTest PRIVATE _USE_MATH_DEFINES)
    endif()
endif()
