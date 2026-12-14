cmake_minimum_required(VERSION 3.22)

# Universal binary on macOS. Must be set before project().
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "macOS deployment target")
endif()

project(Sporalia VERSION 1.0.1)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    # Static runtime so the VST3 runs without a redistributable installed.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# VST3 and Standalone everywhere; AU only on macOS; LV2 on Linux, where it is
# the format most free hosts actually load.
set(SPORALIA_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND SPORALIA_FORMATS AU)
elseif(UNIX AND NOT APPLE)
    list(APPEND SPORALIA_FORMATS LV2)
endif()

juce_add_plugin(Sporalia
    COMPANY_NAME             "trockenmoos"
    COMPANY_WEBSITE          "https://www.trockenmoos.com"
    BUNDLE_ID                "com.trockenmoos.sporalia"
    PLUGIN_MANUFACTURER_CODE Trkn
    PLUGIN_CODE              Spra
    LV2URI                   "https://www.trockenmoos.com/plugins/sporalia"
    FORMATS                  ${SPORALIA_FORMATS}
    PRODUCT_NAME             "Sporalia"
    IS_SYNTH                 TRUE
    NEEDS_MIDI_INPUT         TRUE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD  TRUE
    VST3_CATEGORIES          "Instrument" "Synth"
    AU_MAIN_TYPE             "kAudioUnitType_MusicDevice"
)

target_sources(Sporalia PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/GranularEngine.cpp
    Source/LookAndFeel.cpp
    Source/ToolColumn.cpp
    Source/DefaultTexture.cpp
    Source/Presets.cpp
    Source/UserPresets.cpp
)

target_compile_definitions(Sporalia PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    # Needed on Linux: the standalone build wants an audio backend.
    JUCE_JACK=1
    JUCE_ALSA=1
)

target_link_libraries(Sporalia PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# ---------------------------------------------------------------------------
# Offline render test: renders audio headlessly and checks levels, note
# gating, polyphony scaling and stability. Build with -DSPORALIA_BUILD_TESTS=ON
option(SPORALIA_BUILD_TESTS "Build the offline render test" OFF)

if(SPORALIA_BUILD_TESTS)
    juce_add_console_app(SporaliaRender PRODUCT_NAME "SporaliaRender")
    target_sources(SporaliaRender PRIVATE
        tests/RenderTest.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/GranularEngine.cpp
        Source/LookAndFeel.cpp
        Source/ToolColumn.cpp
        Source/DefaultTexture.cpp
        Source/Presets.cpp
        Source/UserPresets.cpp
    )
    target_compile_definitions(SporaliaRender PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Name="Sporalia"
        JucePlugin_IsSynth=1
        JucePlugin_VersionString="${PROJECT_VERSION}"
        JUCE_MODAL_LOOPS_PERMITTED=1
    )
    target_link_libraries(SporaliaRender PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
    )
endif()
