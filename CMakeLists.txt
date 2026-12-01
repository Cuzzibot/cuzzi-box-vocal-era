cmake_minimum_required(VERSION 3.22)

project(CuzziBoxVocalEra VERSION 0.1.0 LANGUAGES C CXX)

# Windows: link the MSVC runtime statically so the plug-in loads on machines
# without the Visual C++ Redistributable (no MSVCP140/VCRUNTIME140 dependency).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(APPLE)
    # Universal binary (Apple silicon + Intel) unless the caller overrides it.
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

option(CUZZI_BUILD_SNAPSHOT "Build the dev tools: GUI snapshot + offline DSP checks" OFF)

# ---------------------------------------------------------------------------
# JUCE (fetched at configure time). For offline/local builds you can point
# FETCHCONTENT_SOURCE_DIR_JUCE at an existing checkout of the same tag.
# ---------------------------------------------------------------------------
include(FetchContent)
set(CUZZI_JUCE_TAG "9.0.6" CACHE STRING "JUCE git tag")
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        ${CUZZI_JUCE_TAG}
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(CUZZI_FORMATS AU VST3 Standalone)
else()
    set(CUZZI_FORMATS VST3 Standalone)
endif()

juce_add_plugin(CuzziBoxVocalEra
    COMPANY_NAME                "Cuzzi Box"
    COMPANY_WEBSITE             ""
    BUNDLE_ID                   "com.cuzzibox.vocalera"
    PLUGIN_MANUFACTURER_CODE    Czbx
    PLUGIN_CODE                 CbVe
    PRODUCT_NAME                "Cuzzi Box Vocal Era"
    DESCRIPTION                 "All-in-one era vocal chain"
    FORMATS                     ${CUZZI_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Dynamics EQ
    AU_MAIN_TYPE                kAudioUnitType_MusicEffect)

set(CUZZI_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/Eras.cpp
    Source/Presets.cpp
    Source/PresetManager.cpp
    Source/VocalChain.cpp
    Source/gui/CuzziLookAndFeel.cpp
    Source/gui/AdvancedPanel.cpp
    Source/gui/DialScreens.cpp
    Source/gui/Screens.cpp
    Source/gui/EasyScreen.cpp
    Source/gui/Render.cpp
    Source/gui/RadioSkin.cpp)

# Embedded fonts (Barlow Semi Condensed: SIL OFL 1.1, Yellowtail: Apache 2.0)
juce_add_binary_data(CuzziFonts SOURCES
    Resources/fonts/BarlowSemiCondensed-SemiBold.ttf
    Resources/fonts/BarlowSemiCondensed-Bold.ttf
    Resources/fonts/Yellowtail-Regular.ttf)
set_target_properties(CuzziFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(CuzziBoxVocalEra PRIVATE ${CUZZI_SOURCES})
target_include_directories(CuzziBoxVocalEra PRIVATE Source)

set(CUZZI_DEFINES
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    CUZZI_VERSION_STRING="${PROJECT_VERSION}")

target_compile_definitions(CuzziBoxVocalEra PUBLIC ${CUZZI_DEFINES})

target_link_libraries(CuzziBoxVocalEra
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        CuzziFonts
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(CUZZI_BUILD_SNAPSHOT)
    juce_add_console_app(CuzziSnapshot PRODUCT_NAME "CuzziSnapshot")
    target_sources(CuzziSnapshot PRIVATE tools/snapshot/main.cpp ${CUZZI_SOURCES})
    target_include_directories(CuzziSnapshot PRIVATE Source)
    target_compile_definitions(CuzziSnapshot PRIVATE ${CUZZI_DEFINES}
        CUZZI_SNAPSHOT_BUILD=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(CuzziSnapshot PRIVATE
        juce::juce_audio_utils juce::juce_dsp CuzziFonts
        juce::juce_recommended_config_flags)

    juce_add_console_app(CuzziRender PRODUCT_NAME "CuzziRender")
    target_sources(CuzziRender PRIVATE tools/render/main.cpp ${CUZZI_SOURCES})
    target_include_directories(CuzziRender PRIVATE Source)
    target_compile_definitions(CuzziRender PRIVATE ${CUZZI_DEFINES} CUZZI_SNAPSHOT_BUILD=1)
    target_link_libraries(CuzziRender PRIVATE
        juce::juce_audio_utils juce::juce_dsp CuzziFonts
        juce::juce_recommended_config_flags)

    juce_add_console_app(CuzziDspCheck PRODUCT_NAME "CuzziDspCheck")
    target_sources(CuzziDspCheck PRIVATE tools/dsp-check/main.cpp ${CUZZI_SOURCES})
    target_include_directories(CuzziDspCheck PRIVATE Source)
    target_compile_definitions(CuzziDspCheck PRIVATE ${CUZZI_DEFINES}
        CUZZI_SNAPSHOT_BUILD=1)
    target_link_libraries(CuzziDspCheck PRIVATE
        juce::juce_audio_utils juce::juce_dsp CuzziFonts
        juce::juce_recommended_config_flags)
endif()
