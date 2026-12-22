# GARGOYLE - the plugin (VST3; AU on the Mac, LV2 on Linux) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DGG_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project().
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

file(STRINGS VERSION GG_VERSION LIMIT_COUNT 1)
string(STRIP "${GG_VERSION}" GG_VERSION)
project(Gargoyle VERSION ${GG_VERSION} LANGUAGES C CXX)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(GG_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
set(GG_FORMATS "" CACHE STRING "the formats (empty: VST3 and Standalone; AU on the Mac, LV2 on Linux)")
option(GG_TOOLS "the panel's picture and the tests (tools/)" OFF)
if(GG_JUCE_DIR)
    add_subdirectory(${GG_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

if(GG_FORMATS)
    set(FORMATS ${GG_FORMATS})
else()
    set(FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND FORMATS AU)
    elseif(UNIX)
        list(APPEND FORMATS LV2)
    endif()
endif()

juce_add_plugin(Gargoyle
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.png"
    PRODUCT_NAME "GARGOYLE"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.gargoyle"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE Grgl
    FORMATS ${FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    LV2URI "https://github.com/swtdr34mz-afk/GARGOYLE-VST"
    MICROPHONE_PERMISSION_ENABLED FALSE
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "GARGOYLE uses Bluetooth to connect Bluetooth MIDI keyboards and controllers.")

file(GLOB GG_DATA CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/res/art/*.png)
list(APPEND GG_DATA ${CMAKE_CURRENT_SOURCE_DIR}/res/tag.png)
juce_add_binary_data(GGData SOURCES ${GG_DATA})
set(GG_SOURCES src/PluginProcessor.cpp src/PluginEditor.cpp)
set(GG_INCLUDES dsp src common)

target_sources(Gargoyle PRIVATE ${GG_SOURCES})
target_include_directories(Gargoyle PRIVATE ${GG_INCLUDES})
target_compile_definitions(Gargoyle PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)
target_link_libraries(Gargoyle
    PRIVATE
        GGData
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        $<$<NOT:$<PLATFORM_ID:Linux>>:juce::juce_recommended_lto_flags>   # (GCC 11's linker crashes on it)
        juce::juce_recommended_warning_flags)

# the engine's inner loops: fused and reordered sums are fine, broken numbers must stay visible (they are caught)
if(NOT MSVC)
    set_source_files_properties(src/PluginProcessor.cpp PROPERTIES COMPILE_OPTIONS "-O3;-ffast-math;-fno-finite-math-only")
else()
    set_source_files_properties(src/PluginProcessor.cpp PROPERTIES COMPILE_OPTIONS "/fp:contract")
endif()

# the panel as a picture and the plugin's tests, without a DAW
if(GG_TOOLS)
    set(GG_TOOL_DEFS
        JucePlugin_Name="GARGOYLE" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0
        JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0 JUCE_USE_XCURSOR=0
        JUCE_MODAL_LOOPS_PERMITTED=1)
    juce_add_binary_data(GGToolData SOURCES ${GG_DATA})
    foreach(t gg_test)
        juce_add_console_app(${t} PRODUCT_NAME "${t}")
        target_sources(${t} PRIVATE tools/${t}.cpp ${GG_SOURCES})
        target_include_directories(${t} PRIVATE ${GG_INCLUDES})
        target_compile_definitions(${t} PRIVATE ${GG_TOOL_DEFS})
        target_link_libraries(${t} PRIVATE GGToolData juce::juce_audio_utils juce::juce_recommended_config_flags)
    endforeach()
endif()
