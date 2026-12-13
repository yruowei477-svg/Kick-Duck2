cmake_minimum_required(VERSION 3.22)

project(KickDuck VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Disable copying to system plugin folders on CI runners (e.g. GitHub Actions)
set(KICKDUCK_COPY_AFTER_BUILD TRUE)
if(DEFINED ENV{CI})
    set(KICKDUCK_COPY_AFTER_BUILD FALSE)
endif()

# Option 1: Use a local JUCE directory if provided via -DJUCE_PATH=/path/to/JUCE
# Option 2: Automatically fetch JUCE 8.0.4 via FetchContent
set(JUCE_PATH "" CACHE PATH "Path to local JUCE repository (optional)")

if(JUCE_PATH AND EXISTS "${JUCE_PATH}/CMakeLists.txt")
    message(STATUS "Using local JUCE from: ${JUCE_PATH}")
    add_subdirectory("${JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    include(FetchContent)
    message(STATUS "Fetching JUCE 8.0.4 via FetchContent...")
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

set(PLUGIN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PLUGIN_FORMATS AU)
endif()

juce_add_plugin(KickDuck
    COMPANY_NAME "KickDuckAudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${KICKDUCK_COPY_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE Kdck
    PLUGIN_CODE Kdk1
    FORMATS ${PLUGIN_FORMATS}
    PRODUCT_NAME "KickDuck"
    VST3_CATEGORIES "Fx" "Dynamics"
    AU_MAIN_TYPE "kAudioUnitType_MusicEffect"
)

target_sources(KickDuck
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/CurveEngine.h
        Source/ScopeCurveComponent.h
        Source/CustomLookAndFeel.h
)

target_compile_definitions(KickDuck
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(KickDuck
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
