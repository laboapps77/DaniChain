cmake_minimum_required(VERSION 3.22)

project(DaniChain VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.6
    GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(JUCE)

# On Windows the default VST3 copy destination is
# "C:\Program Files\Common Files\VST3", which needs administrator rights.
# Copy to the per-user VST3 folder instead. Override with
# -DDANICHAIN_VST3_COPY_DIR="D:/path/to/VST3" if your host scans another folder.
if (WIN32 AND DEFINED ENV{LOCALAPPDATA})
    set(DANICHAIN_VST3_COPY_DIR
        "$ENV{LOCALAPPDATA}/Programs/Common/VST3"
        CACHE PATH "Directory where the built VST3 plugin is copied")

    set(DANICHAIN_VST3_COPY_ARG VST3_COPY_DIR "${DANICHAIN_VST3_COPY_DIR}")
else()
    set(DANICHAIN_VST3_COPY_ARG "")
endif()

juce_add_plugin(DaniChain
    COMPANY_NAME              "Dani Apps"
    PLUGIN_MANUFACTURER_CODE  Dani
    PLUGIN_CODE               DnCh
    FORMATS                   VST3 Standalone
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD   TRUE
    PRODUCT_NAME              "DaniChain"
    BUNDLE_ID                 "com.daniapps.danichain"
    ${DANICHAIN_VST3_COPY_ARG}
)

juce_generate_juce_header(DaniChain)

target_include_directories(DaniChain PRIVATE Source)

target_sources(DaniChain
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/dsp/AnalogColor.cpp
        Source/dsp/BandProcessor.cpp
        Source/dsp/Compressor.cpp
        Source/dsp/DynamicEQ.cpp
        Source/dsp/SpectrumAnalyzer.cpp
        Source/dsp/LinearPhaseEngine.cpp
        Source/gui/EQCurveComponent.cpp
        Source/gui/BandControlPanel.cpp
        Source/gui/CompressorPanel.cpp
        Source/gui/ChainTabButton.cpp
)

target_compile_definitions(DaniChain
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
)

target_link_libraries(DaniChain
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Optional offline DSP self-test: cmake -B build -DDANICHAIN_BUILD_TESTS=ON
option(DANICHAIN_BUILD_TESTS "Build the offline DaniChain DSP self-test" OFF)

if (DANICHAIN_BUILD_TESTS)
    juce_add_console_app(DaniChainSelfTest PRODUCT_NAME "DaniChainSelfTest")

    target_include_directories(DaniChainSelfTest PRIVATE Source)

    target_sources(DaniChainSelfTest
        PRIVATE
            Tests/DaniChainSelfTest.cpp
            Source/dsp/AnalogColor.cpp
            Source/dsp/BandProcessor.cpp
            Source/dsp/Compressor.cpp
            Source/dsp/DynamicEQ.cpp
            Source/dsp/SpectrumAnalyzer.cpp
            Source/dsp/LinearPhaseEngine.cpp
    )

    target_compile_definitions(DaniChainSelfTest
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
    )

    target_link_libraries(DaniChainSelfTest
        PRIVATE
            juce::juce_dsp
            juce::juce_audio_basics
            juce::juce_recommended_warning_flags
    )
endif()
