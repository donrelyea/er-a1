cmake_minimum_required(VERSION 3.22)

project(ERA1 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_library(era_engine STATIC
    Source/Synth/Pattern.cpp
    Source/Synth/Voice.cpp
    Source/Synth/Presets.cpp
    Source/Midi/MidiFileWriter.cpp)
target_include_directories(era_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_features(era_engine PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(era_engine PRIVATE /W4)
else()
    target_compile_options(era_engine PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

enable_testing()
add_executable(ERA1Tests Tests/TestMain.cpp)
target_link_libraries(ERA1Tests PRIVATE era_engine)
add_test(NAME engine COMMAND ERA1Tests)

set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

if(ERA1_JUCE_PATH)
    add_subdirectory(${ERA1_JUCE_PATH} ${CMAKE_BINARY_DIR}/juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    enable_language(OBJCXX)
    set(ERA1_FORMATS VST3 AU Standalone)
else()
    set(ERA1_FORMATS VST3 Standalone)
endif()

juce_add_plugin(ERA1
    COMPANY_NAME "Relyea"
    BUNDLE_ID com.relyea.era1
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Rlya
    PLUGIN_CODE Era1
    FORMATS ${ERA1_FORMATS}
    PRODUCT_NAME "ER-A1"
    PLUGIN_NAME "ER-A1"
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    NEEDS_WEB_BROWSER FALSE)

set(ERA1_PLUGIN_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/WindowPlacement.cpp)

if(APPLE)
    list(APPEND ERA1_PLUGIN_SOURCES Source/WindowPlacementMac.mm)
elseif(WIN32)
    list(APPEND ERA1_PLUGIN_SOURCES Source/WindowPlacementWin.cpp)
endif()

target_sources(ERA1 PRIVATE ${ERA1_PLUGIN_SOURCES})

target_compile_definitions(ERA1 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(ERA1
    PRIVATE
        era_engine
        juce::juce_audio_utils
        juce::juce_gui_extra
        juce::juce_recommended_config_flags)

set(ERA1_TOOL_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

add_executable(ERA1Render Source/RenderMain.cpp ${ERA1_PLUGIN_SOURCES})
target_compile_definitions(ERA1Render PRIVATE ${ERA1_TOOL_DEFS})
target_link_libraries(ERA1Render PRIVATE
    era_engine
    juce::juce_audio_utils
    juce::juce_gui_extra
    juce::juce_recommended_config_flags)

add_executable(ERA1Shot Source/ShotMain.cpp ${ERA1_PLUGIN_SOURCES})
target_compile_definitions(ERA1Shot PRIVATE ${ERA1_TOOL_DEFS})
target_link_libraries(ERA1Shot PRIVATE
    era_engine
    juce::juce_audio_utils
    juce::juce_gui_extra
    juce::juce_recommended_config_flags)

if(APPLE)
    set_target_properties(ERA1 ERA1Shot PROPERTIES
        XCODE_ATTRIBUTE_CLANG_LINK_OBJC_RUNTIME YES)
endif()

if(MSVC)
    # Without /utf-8 MSVC reads sources in the system code page and corrupts
    # the non-ASCII panel strings. NOMINMAX keeps std::min and std::max intact.
    target_compile_options(ERA1 PUBLIC /utf-8)
    target_compile_definitions(ERA1 PUBLIC NOMINMAX)
    foreach(tgt era_engine ERA1Tests ERA1Render ERA1Shot)
        target_compile_options(${tgt} PRIVATE /utf-8)
        target_compile_definitions(${tgt} PRIVATE NOMINMAX)
    endforeach()
endif()
