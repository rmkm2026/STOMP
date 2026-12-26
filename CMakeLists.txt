cmake_minimum_required(VERSION 3.22)

project(STOMP VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        7.0.12
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(STOMP
    COMPANY_NAME                "RMK Mykolaiv"
    COMPANY_COPYRIGHT           "RMK Mykolaiv"
    PLUGIN_MANUFACTURER_CODE    RMKm
    PLUGIN_CODE                 Stmp
    FORMATS                     VST3
    PRODUCT_NAME                "STOMP"
    BUNDLE_ID                   "com.rmkmykolaiv.stomp"
    VST3_CATEGORIES             Fx
    VST3_AUTO_MANIFEST          FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
)

juce_generate_juce_header(STOMP)

target_sources(STOMP
    PRIVATE
        Source/WahDsp.h
        Source/StompCommon.h
        Source/WahModuleView.h
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
)

target_include_directories(STOMP
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Source
)

target_compile_definitions(STOMP
    PUBLIC
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(STOMP
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)