cmake_minimum_required(VERSION 3.22)

# Compatible macOS 11 Big Sur
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(BETAMultibandVUFader VERSION 0.2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE est téléchargé par le workflow GitHub dans le dossier JUCE/
add_subdirectory(JUCE)

juce_add_plugin(BETAMultibandVUFader
    COMPANY_NAME "ARP"
    PLUGIN_MANUFACTURER_CODE Arpp
    PLUGIN_CODE Bmvf
    FORMATS VST3
    PRODUCT_NAME "BETA Multiband VU Fader"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx Dynamics")

juce_generate_juce_header(BETAMultibandVUFader)

target_sources(BETAMultibandVUFader PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ModuleViews.cpp)

target_compile_definitions(BETAMultibandVUFader PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(BETAMultibandVUFader
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
