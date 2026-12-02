cmake_minimum_required(VERSION 3.22)
project(UnofficialBladesPlugin VERSION 0.2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  # The GitHub workflow passes -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" for a universal build.
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
endif()

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.6
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

option(BLADES_BUILD_PLUGIN "Build the AU/VST3 plugin" ON)
option(BLADES_BUILD_CHECK  "Build BladesCheck, the host-less test of the plugin layer and the panel" OFF)

# The panel's fonts (built into the plugin so it looks and measures the same on every Mac and in the check).
juce_add_binary_data(BladesFonts
  HEADER_NAME BldFontData.h
  NAMESPACE BldFontData
  SOURCES
    Fonts/SpaceGrotesk-Regular.ttf
    Fonts/SpaceGrotesk-Medium.ttf
    Fonts/Marcellus-Regular.ttf)

if(BLADES_BUILD_PLUGIN)

set(FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FORMATS AU)
endif()

juce_add_plugin(UnofficialBlades
  COMPANY_NAME "particledots"
  PLUGIN_MANUFACTURER_CODE Ptdt
  PLUGIN_CODE UBld
  FORMATS ${FORMATS}
  PRODUCT_NAME "Diptych Kerf"       # was "Unofficial Blades"; the plugin and manufacturer codes are unchanged
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  AU_MAIN_TYPE kAudioUnitType_Effect
  COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(UnofficialBlades PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp src/Controls.cpp)
target_include_directories(UnofficialBlades PRIVATE src)
target_compile_definitions(UnofficialBlades PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(UnofficialBlades PRIVATE
  BladesFonts
  juce::juce_audio_utils
  juce::juce_recommended_config_flags
  juce::juce_recommended_warning_flags)

endif()

# --- Test of the filter model (no JUCE):  cmake --build build --target blades_test && build/blades_test ---
add_executable(blades_test EXCLUDE_FROM_ALL tests/blades_test.cpp)
target_include_directories(blades_test PRIVATE src)

if(BLADES_BUILD_CHECK)
# --- BladesCheck: a console program that runs the plugin layer (controls, saved state, the panel) without a host.
# It compiles the plugin's own source files, so what it checks is what Logic gets. Not part of the plugin.
#   cmake --build build --target BladesCheck && build/BladesCheck            (--snapshot <folder> writes pictures of the panel)
juce_add_console_app(BladesCheck PRODUCT_NAME "BladesCheck")
set_target_properties(BladesCheck PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(BladesCheck PRIVATE
  check/Check.cpp src/PluginProcessor.cpp src/PluginEditor.cpp src/Controls.cpp)
target_include_directories(BladesCheck PRIVATE src)
target_compile_definitions(BladesCheck PRIVATE
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_MODAL_LOOPS_PERMITTED=0
  BLADES_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/check/golden"
  JucePlugin_Name="Diptych Kerf"
  JucePlugin_VersionString="${PROJECT_VERSION}")
target_link_libraries(BladesCheck PRIVATE
  BladesFonts
  juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
