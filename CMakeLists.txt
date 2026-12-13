cmake_minimum_required(VERSION 3.22)

project(DynaEQ VERSION 0.1.0 LANGUAGES C CXX)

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
# -DDYNAEQ_VST3_COPY_DIR="D:/path/to/VST3" if your host scans another folder.
if (WIN32 AND DEFINED ENV{LOCALAPPDATA})
    set(DYNAEQ_VST3_COPY_DIR
        "$ENV{LOCALAPPDATA}/Programs/Common/VST3"
        CACHE PATH "Directory where the built VST3 plugin is copied")

    set(DYNAEQ_VST3_COPY_ARG VST3_COPY_DIR "${DYNAEQ_VST3_COPY_DIR}")
else()
    set(DYNAEQ_VST3_COPY_ARG "")
endif()

juce_add_plugin(DynaEQ
    COMPANY_NAME              "Dani Apps"
    PLUGIN_MANUFACTURER_CODE  Dani
    PLUGIN_CODE               Dnaq
    FORMATS                   VST3 Standalone
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD   TRUE
    PRODUCT_NAME              "DynaEQ"
    ${DYNAEQ_VST3_COPY_ARG}
)

juce_generate_juce_header(DynaEQ)

target_include_directories(DynaEQ PRIVATE Source)

target_sources(DynaEQ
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
)

target_compile_definitions(DynaEQ
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
)

target_link_libraries(DynaEQ
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Optional offline DSP self-test: cmake -B build -DDYNAEQ_BUILD_TESTS=ON
option(DYNAEQ_BUILD_TESTS "Build the offline DynaEQ DSP self-test" OFF)

if (DYNAEQ_BUILD_TESTS)
    juce_add_console_app(DynaEQSelfTest PRODUCT_NAME "DynaEQSelfTest")

    target_include_directories(DynaEQSelfTest PRIVATE Source)

    target_sources(DynaEQSelfTest
        PRIVATE
            Tests/DynamicEQSelfTest.cpp
            Source/dsp/AnalogColor.cpp
            Source/dsp/BandProcessor.cpp
            Source/dsp/Compressor.cpp
            Source/dsp/DynamicEQ.cpp
            Source/dsp/SpectrumAnalyzer.cpp
            Source/dsp/LinearPhaseEngine.cpp
    )

    target_compile_definitions(DynaEQSelfTest
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
    )

    target_link_libraries(DynaEQSelfTest
        PRIVATE
            juce::juce_dsp
            juce::juce_audio_basics
            juce::juce_recommended_warning_flags
    )
endif()
