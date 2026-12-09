cmake_minimum_required(VERSION 3.22)

project(MUSARTReverb VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

include(FetchContent)

FetchContent_Declare(
  JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.4
  GIT_SHALLOW TRUE)

FetchContent_MakeAvailable(JUCE)

# AU is only buildable on macOS.
if(APPLE)
  set(REVERBX_FORMATS VST3 AU)
else()
  set(REVERBX_FORMATS VST3)
endif()

juce_add_plugin(MUSARTReverb
  COMPANY_NAME "MUSART"
  BUNDLE_ID "com.musart.musartreverb"
  PLUGIN_MANUFACTURER_CODE Msrt
  PLUGIN_CODE Mrvb
  FORMATS ${REVERBX_FORMATS}
  PRODUCT_NAME "MUSART REVERB"
  DESCRIPTION "Deep cinematic algorithmic reverb with ducking, shimmer, sidechain and air"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  AU_MAIN_TYPE "kAudioUnitType_Effect")

target_sources(MUSARTReverb
  PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(MUSARTReverb PRIVATE Source)

target_compile_definitions(MUSARTReverb
  PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(MUSARTReverb
  PRIVATE
    juce::juce_audio_utils
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
