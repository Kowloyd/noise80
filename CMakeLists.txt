cmake_minimum_required(VERSION 3.22)

# These must be set before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest supported macOS")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary: Apple Silicon and Intel")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # no redistributable needed on Windows

project(NOISE80 VERSION 1.0.0 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJC OBJCXX)
endif()

option(NOISE80_BUILD_PLUGIN "Build VST3, AU and Standalone (downloads JUCE)" ON)
option(NOISE80_BUILD_TESTS "Build tests and demo renderers" ON)
option(NOISE80_INSTALL_AFTER_BUILD "Copy the plugin into the user's plugin folders after building" OFF)
set(NOISE80_JUCE_PATH "" CACHE PATH "Use this JUCE folder instead of downloading it")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---- DSP core, parameter list, factory bank and Random: plain C++17, no JUCE ----
add_library(noise80_dsp STATIC
  Source/DSP/NoiseGenerator.cpp
  Source/DSP/NoiseColor.cpp
  Source/DSP/NoiseSculpting.cpp
  Source/DSP/TonalNoiseEngine.cpp
  Source/DSP/Oversampler.cpp
  Source/DSP/ResonantFilter.cpp
  Source/DSP/AmplitudeEnvelope.cpp
  Source/DSP/FilterEnvelope.cpp
  Source/DSP/LFO.cpp
  Source/DSP/ModulationMatrix.cpp
  Source/DSP/EngineParams.cpp
  Source/DSP/RingModulator.cpp
  Source/DSP/Layer.cpp
  Source/DSP/Voice.cpp
  Source/DSP/VoiceManager.cpp
  Source/DSP/Effects.cpp
  Source/DSP/Engine.cpp
  Source/Parameters/ParameterDefinitions.cpp
  Source/Presets/FactoryPresets.cpp
  Source/Presets/Randomizer.cpp)
target_include_directories(noise80_dsp PUBLIC Source/DSP Source)
if(MSVC)
  target_compile_options(noise80_dsp PRIVATE /W4)
else()
  # -O3 is needed for the vectorised resonator bank with GCC. No -ffast-math: NaN checks must stay valid.
  target_compile_options(noise80_dsp PRIVATE -Wall -Wextra -Wshadow $<$<CONFIG:Release>:-O3 -fno-math-errno -fno-trapping-math>)
endif()

# ---- Plugin ----
if(NOISE80_BUILD_PLUGIN)
  if(NOISE80_JUCE_PATH)
    add_subdirectory("${NOISE80_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
  else()
    include(FetchContent)
    FetchContent_Declare(JUCE
      GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
      GIT_TAG ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a   # 9.0.7
    )
    FetchContent_MakeAvailable(JUCE)
  endif()

  set(NOISE80_FORMATS VST3 Standalone)
  if(APPLE)
    list(APPEND NOISE80_FORMATS AU)
  endif()

  juce_add_plugin(NOISE80
    PRODUCT_NAME "NOISE-80"
    COMPANY_NAME "Noise80"
    BUNDLE_ID "com.noise80.synth"
    # Hosts identify the plugin by these codes. They must never change.
    PLUGIN_MANUFACTURER_CODE Nsei
    PLUGIN_CODE Ns80
    FORMATS ${NOISE80_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD ${NOISE80_INSTALL_AFTER_BUILD})

  set(NOISE80_JUCE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)
  set(NOISE80_PLUGIN_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/PluginProcessor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/PluginEditor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/GUI/Theme.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/GUI/Controls.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/GUI/HorizonDisplay.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/GUI/PresetBrowser.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/GUI/MainInterface.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Parameters/ParameterState.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Presets/PresetSerializer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Presets/UserPresetManager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Presets/PresetManager.cpp)

  target_sources(NOISE80 PRIVATE ${NOISE80_PLUGIN_SOURCES})
  target_compile_definitions(NOISE80 PUBLIC ${NOISE80_JUCE_DEFINITIONS})
  target_link_libraries(NOISE80
    PRIVATE noise80_dsp juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

if(NOISE80_BUILD_TESTS)
  enable_testing()
  add_subdirectory(Tests)
endif()
