cmake_minimum_required(VERSION 3.22)

project(HITT VERSION 0.5.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(HITT_BUILD_TESTS "Build the DSP unit tests" ON)
set(JUCE_SOURCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout. Leave empty to download JUCE 8 automatically.")

if(JUCE_SOURCE_DIR)
    add_subdirectory(${JUCE_SOURCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(HITT_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND HITT_FORMATS AU)
endif()

juce_add_plugin(HITT
    PRODUCT_NAME "HITT"
    COMPANY_NAME "McEastlandAudio"
    BUNDLE_ID com.mceastlandmedia.hitt
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon/hitt-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon/hitt-icon.png"
    PLUGIN_MANUFACTURER_CODE McEm
    PLUGIN_CODE Hitt
    FORMATS ${HITT_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Dynamics Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Inter typeface (SIL Open Font License, see Resources/fonts/OFL.txt), embedded so HITT looks the same on every computer.
juce_add_binary_data(HittFonts SOURCES
    Resources/fonts/Inter-Light.otf
    Resources/fonts/Inter-Regular.otf
    Resources/fonts/Inter-Medium.otf
    Resources/fonts/Inter-Bold.otf
    Resources/fonts/Inter-ExtraBold.otf
    Resources/fonts/InterDisplay-Black.otf)

set(HITT_DSP_SOURCES
    Source/dsp/Engine.cpp)

target_sources(HITT PRIVATE
    ${HITT_DSP_SOURCES}
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/gui/HittLookAndFeel.cpp
    Source/gui/Widgets.cpp
    Source/gui/TopDisplay.cpp
    Source/gui/PresetBar.cpp
    Source/gui/MasterStrip.cpp
    Source/gui/SimplePage.cpp
    Source/gui/AboutSplash.cpp)

target_include_directories(HITT PRIVATE Source)

target_compile_definitions(HITT PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(HITT
    PRIVATE
        HittFonts
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(HITT_BUILD_TESTS)
    enable_testing()
    juce_add_console_app(HittDspTests PRODUCT_NAME "HittDspTests")
    target_sources(HittDspTests PRIVATE Tests/DspTests.cpp ${HITT_DSP_SOURCES})
    target_include_directories(HittDspTests PRIVATE Source)
    target_compile_definitions(HittDspTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(HittDspTests PRIVATE juce::juce_dsp juce::juce_audio_basics
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_test(NAME HittDspTests COMMAND HittDspTests)
endif()

if(HITT_BUILD_TESTS)
    # Loads the built VST3 the way a DAW does (scan, instantiate, process, automate, save/restore, open editor).
    juce_add_console_app(HittHostTest PRODUCT_NAME "HittHostTest")
    target_sources(HittHostTest PRIVATE Tests/HostTest.cpp)
    target_compile_definitions(HittHostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(HittHostTest PRIVATE juce::juce_audio_processors juce::juce_gui_basics
        juce::juce_recommended_config_flags)

    # Drives HITT's processor directly, for MIDI learn: a learned CC moves its knob and is saved with the set.
    # Linux only: the Mac and Windows jobs just build the installers.
    if(NOT APPLE AND NOT WIN32)
        juce_add_console_app(HittMidiTest PRODUCT_NAME "HittMidiTest")
        target_sources(HittMidiTest PRIVATE Tests/MidiTest.cpp)
        target_include_directories(HittMidiTest PRIVATE Source $<TARGET_PROPERTY:HITT,INCLUDE_DIRECTORIES>)
        target_compile_definitions(HittMidiTest PRIVATE $<TARGET_PROPERTY:HITT,COMPILE_DEFINITIONS>)
        target_link_libraries(HittMidiTest PRIVATE HITT HittFonts juce::juce_recommended_config_flags)

        # Opens HITT's own window and checks the About splash: the logo opens it, Esc or a click closes it.
        juce_add_console_app(HittAboutTest PRODUCT_NAME "HittAboutTest")
        target_sources(HittAboutTest PRIVATE Tests/AboutTest.cpp)
        target_include_directories(HittAboutTest PRIVATE Source $<TARGET_PROPERTY:HITT,INCLUDE_DIRECTORIES>)
        target_compile_definitions(HittAboutTest PRIVATE $<TARGET_PROPERTY:HITT,COMPILE_DEFINITIONS> ABOUT_PROCESSOR=HittAudioProcessor)
        target_link_libraries(HittAboutTest PRIVATE HITT HittFonts juce::juce_recommended_config_flags)
    endif()

    # Opens HITT in a window with a drum loop playing, to look at the analyser and meters without a DAW.
    juce_add_console_app(HittUiPreview PRODUCT_NAME "HittUiPreview")
    target_sources(HittUiPreview PRIVATE Tests/UiPreview.cpp)
    target_compile_definitions(HittUiPreview PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(HittUiPreview PRIVATE juce::juce_audio_processors juce::juce_gui_basics
        juce::juce_recommended_config_flags)
endif()
