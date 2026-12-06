cmake_minimum_required(VERSION 3.22)
project(MaqamTune VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(COPY_AFTER_BUILD "Copy plugin to system folder after build" ON)

include(FetchContent)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW ON)

# المكتبتين header-only: بنحمّلهم من غير ما نضيفهم كـ subdirectory
FetchContent_Declare(signalsmith_stretch
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git
    GIT_TAG main
    GIT_SHALLOW ON
    SOURCE_SUBDIR _none)

# تعتمد عليها نسخ Stretch القديمة. راجع README بتاع Stretch لو النسخة اللي نزلتها محتاجة مكتبات تانية.
FetchContent_Declare(signalsmith_dsp
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/dsp.git
    GIT_TAG main
    GIT_SHALLOW ON
    SOURCE_SUBDIR _none)

FetchContent_MakeAvailable(JUCE signalsmith_stretch signalsmith_dsp)

set(PLUGIN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PLUGIN_FORMATS AU)
endif()

juce_add_plugin(MaqamTune
    COMPANY_NAME "YourName"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    PLUGIN_MANUFACTURER_CODE Yrnm
    PLUGIN_CODE Mqtn
    FORMATS ${PLUGIN_FORMATS}
    PRODUCT_NAME "MaqamTune"
    COPY_PLUGIN_AFTER_BUILD ${COPY_AFTER_BUILD})

target_sources(MaqamTune PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(MaqamTune PRIVATE
    ${signalsmith_stretch_SOURCE_DIR}
    ${signalsmith_dsp_SOURCE_DIR})

target_compile_definitions(MaqamTune PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MaqamTune
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
