cmake_minimum_required(VERSION 3.22)

project(Minamo VERSION 0.6.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE 9.0.5 を取得する
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.5
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# 4文字コードは hazebox (Hzbx) などと別のものにしてあります
juce_add_plugin(Minamo
    COMPANY_NAME               "BedroomLab"
    PRODUCT_NAME               "MINAMO"
    PLUGIN_MANUFACTURER_CODE   Blab
    PLUGIN_CODE                Mnmo
    FORMATS                    VST3 Standalone
    IS_SYNTH                   TRUE
    NEEDS_MIDI_INPUT           TRUE
    NEEDS_MIDI_OUTPUT          FALSE
    IS_MIDI_EFFECT             FALSE
    VST3_CATEGORIES            Instrument Synth
    COPY_PLUGIN_AFTER_BUILD    FALSE)

juce_add_binary_data(MinamoAssets SOURCES assets/bg.jpg)

target_sources(Minamo PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/EditView.cpp Source/MixView.cpp)

target_compile_definitions(Minamo PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Minamo
    PRIVATE
        MinamoAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

target_compile_options(Minamo PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

add_executable(MinamoSoundTest tests/render.cpp)
target_compile_options(MinamoSoundTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
