cmake_minimum_required(VERSION 3.24)
project(Pronto
        VERSION 1.0.0
        LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Use a local JUCE checkout if supplied; otherwise fetch a pinned release.
set(PRONTO_JUCE_PATH "" CACHE PATH "Path to a JUCE source checkout")
if(PRONTO_JUCE_PATH)
    add_subdirectory("${PRONTO_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.1
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

option(PRONTO_INSTALL_LOCAL "Copy plug-ins after building" ON)
set(PRONTO_FORMATS VST3)
if(APPLE)
    list(APPEND PRONTO_FORMATS AU)
endif()

juce_add_plugin(Pronto
    COMPANY_NAME "Simone De Angelis"
    BUNDLE_ID "com.simonedeangelis.pronto"
    PLUGIN_MANUFACTURER_CODE Smon
    PLUGIN_CODE Prnt
    FORMATS ${PRONTO_FORMATS}
    PRODUCT_NAME "Pronto"
    VST3_CATEGORIES Fx Distortion Filter
    AU_MAIN_TYPE kAudioUnitType_Effect
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${PRONTO_INSTALL_LOCAL})

juce_add_binary_data(ProntoAssets SOURCES
    Assets/Backgrounds/telephone.png Assets/Backgrounds/walkie-talkie.png Assets/Backgrounds/megaphone.png
    Assets/Filmstrips/knob-256-128.png Assets/Filmstrips/knob-192-128.png
    Assets/Buttons/mode-telephone.png Assets/Buttons/mode-walkie-talkie.png Assets/Buttons/mode-megaphone.png
    Assets/Buttons/on-active.png Assets/Buttons/on-inactive.png
    Assets/Buttons/off-active.png Assets/Buttons/off-inactive.png)

target_sources(Pronto PRIVATE
    Source/DSP/AnalogDegrader.h Source/DSP/AnalogDegrader.cpp
    Source/DSP/EnvelopeFollower.h Source/DSP/EnvelopeFollower.cpp
    Source/DSP/Compressor.h Source/DSP/Compressor.cpp
    Source/DSP/Saturator.h Source/DSP/Saturator.cpp
    Source/DSP/SquelchFX.h Source/DSP/SquelchFX.cpp
    Source/DSP/HornSimulator.h Source/DSP/HornSimulator.cpp
    Source/DSP/BellFilter.h Source/DSP/BellFilter.cpp
    Source/DSP/BiquadFilter.h Source/DSP/BiquadFilter.cpp Source/DSP/LowPassFilter.h Source/DSP/LowPassFilter.cpp Source/DSP/HighPassFilter.h Source/DSP/HighPassFilter.cpp
    Source/Engines/EngineParameters.h
    Source/Engines/TelephoneEngine.h Source/Engines/TelephoneEngine.cpp
    Source/Engines/WalkieTalkieEngine.h Source/Engines/WalkieTalkieEngine.cpp
    Source/Engines/MegaphoneEngine.h Source/Engines/MegaphoneEngine.cpp
    Source/FilmstripSlider.h
    Source/PresetManager.h Source/PresetManager.cpp
    Source/PluginProcessor.h Source/PluginProcessor.cpp
    Source/PluginEditor.h Source/PluginEditor.cpp)

target_compile_definitions(Pronto PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Pronto
    PRIVATE ProntoAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)

option(PRONTO_BUILD_TESTS "Build parameter and editor smoke test" OFF)
if(PRONTO_BUILD_TESTS)
    add_executable(ProntoSmokeTest)
    target_sources(ProntoSmokeTest PRIVATE Tests/EditorSmokeTest.cpp)
    target_include_directories(ProntoSmokeTest PRIVATE Source)
    target_link_libraries(ProntoSmokeTest PRIVATE Pronto juce::juce_audio_utils)
    enable_testing()
    add_test(NAME ProntoSmokeTest COMMAND ProntoSmokeTest)
endif()
