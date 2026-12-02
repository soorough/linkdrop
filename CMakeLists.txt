# LinkDrop - grab audio from a link into your DAW.
# Copyright (C) 2026 LinkDrop contributors. Licensed under AGPL-3.0 (see LICENSE).

cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(LinkDrop VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(LINKDROP_COPY_PLUGINS "Copy the built AU/VST3 into ~/Library/Audio/Plug-Ins" ON)
option(LINKDROP_BUILD_TESTS "Build the unit tests" ON)
option(LINKDROP_BUILD_TOOLS "Build dev tools (README screenshot renderer)" OFF)
option(LINKDROP_SMALL_BINARIES "Optimise the plug-ins for size and strip unused code" ON)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    message(FATAL_ERROR "JUCE submodule missing. Run: git submodule update --init --recursive")
endif()

add_subdirectory(JUCE)

# Pure logic shared by the plugin and the tests. Compiled into each target
# (JUCE modules are interface libraries, so a static lib would duplicate them).
set(LINKDROP_CORE_SOURCES
    Source/Core/UrlValidator.cpp
    Source/Core/GrabCommand.cpp
    Source/Core/ToolLocator.cpp
    Source/Core/ProgressParser.cpp
    Source/Core/ProcessRunner.cpp
    Source/Core/LinkDropState.cpp
    Source/Core/LinkFileParser.cpp)

set(LINKDROP_COMMON_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

# Optimisation and link flags for the plug-in. LinkDrop does no DSP (audio is a
# passthrough), so a small download beats a few percent of UI speed.
add_library(linkdrop_build_flags INTERFACE)

if(MSVC)
    target_compile_options(linkdrop_build_flags INTERFACE
        /EHsc /MP
        $<$<CONFIG:Debug>:/Od /Zi>
        $<$<CONFIG:Release>:$<IF:$<BOOL:${LINKDROP_SMALL_BINARIES}>,/O1,/Ox>>)

    if(LINKDROP_SMALL_BINARIES)
        target_link_options(linkdrop_build_flags INTERFACE $<$<CONFIG:Release>:/OPT:REF /OPT:ICF>)
    endif()
else()
    target_compile_options(linkdrop_build_flags INTERFACE
        $<$<CONFIG:Debug>:-g -O0>
        $<$<CONFIG:Release>:$<IF:$<BOOL:${LINKDROP_SMALL_BINARIES}>,-Os,-O3>>)

    if(LINKDROP_SMALL_BINARIES)
        if(APPLE)
            # Drop unreferenced code and local symbols.
            target_link_options(linkdrop_build_flags INTERFACE $<$<CONFIG:Release>:-Wl,-dead_strip -Wl,-x>)
        else()
            target_compile_options(linkdrop_build_flags INTERFACE $<$<CONFIG:Release>:-ffunction-sections -fdata-sections>)
            target_link_options(linkdrop_build_flags INTERFACE $<$<CONFIG:Release>:-Wl,--gc-sections -s>)
        endif()
    endif()
endif()

#==============================================================================
juce_add_plugin(LinkDrop
    COMPANY_NAME "LinkDrop"
    BUNDLE_ID com.linkdrop.LinkDrop
    DESCRIPTION "Grab audio from a link and drag it onto a track"
    PLUGIN_MANUFACTURER_CODE Lnkd
    PLUGIN_CODE Ldrp
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "LinkDrop"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Tools
    COPY_PLUGIN_AFTER_BUILD ${LINKDROP_COPY_PLUGINS})

target_sources(LinkDrop
    PRIVATE
        ${LINKDROP_CORE_SOURCES}
        Source/GlobalSettings.cpp
        Source/Grabber.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/App/LinkDropApp.cpp)

target_include_directories(LinkDrop PRIVATE Source)

target_compile_definitions(LinkDrop
    PUBLIC
        ${LINKDROP_COMMON_DEFS}
        # The Standalone format is the single-window LinkDrop app (Source/App),
        # not JUCE's default wrapper with audio settings.
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

target_link_libraries(LinkDrop
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        linkdrop_build_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

#==============================================================================
if(LINKDROP_BUILD_TESTS)
    enable_testing()

    juce_add_console_app(LinkDropTests PRODUCT_NAME "LinkDropTests")

    target_sources(LinkDropTests
        PRIVATE
            ${LINKDROP_CORE_SOURCES}
            Source/Grabber.cpp
            Tests/TestMain.cpp
            Tests/UrlValidatorTests.cpp
            Tests/GrabCommandTests.cpp
            Tests/ToolLocatorTests.cpp
            Tests/ProgressParserTests.cpp
            Tests/ProcessRunnerTests.cpp
            Tests/LinkDropStateTests.cpp
            Tests/LinkFileParserTests.cpp
            Tests/GrabberTests.cpp)

    target_include_directories(LinkDropTests PRIVATE Source)

    target_compile_definitions(LinkDropTests PRIVATE ${LINKDROP_COMMON_DEFS} JUCE_UNIT_TESTS=1)

    target_link_libraries(LinkDropTests
        PRIVATE
            juce::juce_core
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    add_test(NAME LinkDropTests COMMAND LinkDropTests)
endif()

#==============================================================================
if(LINKDROP_BUILD_TOOLS)
    juce_add_console_app(LinkDropSnapshot PRODUCT_NAME "LinkDropSnapshot")

    target_sources(LinkDropSnapshot
        PRIVATE
            ${LINKDROP_CORE_SOURCES}
            Source/GlobalSettings.cpp
            Source/Grabber.cpp
            Source/PluginProcessor.cpp
            Source/PluginEditor.cpp
            Tools/Snapshot.cpp)

    target_include_directories(LinkDropSnapshot PRIVATE Source)
    target_compile_definitions(LinkDropSnapshot PRIVATE ${LINKDROP_COMMON_DEFS} JucePlugin_Name="LinkDrop")
    target_link_libraries(LinkDropSnapshot PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
endif()

if(LINKDROP_BUILD_TOOLS)
    # Renders the launch video from the real editor (see Tools/DemoVideo.cpp).
    juce_add_console_app(LinkDropDemoVideo PRODUCT_NAME "LinkDropDemoVideo")

    target_sources(LinkDropDemoVideo
        PRIVATE
            ${LINKDROP_CORE_SOURCES}
            Source/GlobalSettings.cpp
            Source/Grabber.cpp
            Source/PluginProcessor.cpp
            Source/PluginEditor.cpp
            Tools/DemoVideo.cpp)

    target_include_directories(LinkDropDemoVideo PRIVATE Source)
    target_compile_definitions(LinkDropDemoVideo PRIVATE ${LINKDROP_COMMON_DEFS} JucePlugin_Name="LinkDrop")
    target_link_libraries(LinkDropDemoVideo PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
endif()
