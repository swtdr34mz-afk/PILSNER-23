# PILSNER-23 - the plugin (VST3; AU on the Mac, LV2 on Linux) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DPILSNER23_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# the version: the one in VERSION (the release's, the downloads', the one the DAW shows)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" PILSNER23_VERSION)
string(STRIP "${PILSNER23_VERSION}" PILSNER23_VERSION)
project(PILSNER23 VERSION ${PILSNER23_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PILSNER23_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(PILSNER23_JUCE_DIR)
    add_subdirectory(${PILSNER23_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

# PILSNER23_LOCAL_TEST: the VST3 alone, without ALSA, JACK or the X extensions (a build machine without them)
set(PILSNER23_FORMATS VST3 Standalone)
if(PILSNER23_LOCAL_TEST)
    set(PILSNER23_FORMATS VST3)
endif()
if(APPLE)
    list(APPEND PILSNER23_FORMATS AU)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT PILSNER23_LOCAL_TEST)
    list(APPEND PILSNER23_FORMATS LV2)
endif()

juce_add_plugin(Pilsner
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.png"    # the app icon (tools/icon/make_icon.py in swtd-common)
    PRODUCT_NAME "PILSNER-23"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.pilsner23"
    LV2URI "https://github.com/swtdr34mz-afk/PILSNER-23"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE Pl23
    FORMATS ${PILSNER23_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE
    # the standalone's Audio/MIDI settings have a "Bluetooth MIDI" button; without this text macOS kills the app
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "PILSNER-23 uses Bluetooth to connect Bluetooth MIDI keyboards and controllers.")

# the fonts, the maker's logo, the parts rendered in 3D (tools/parts)
file(GLOB PILSNER23_PARTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/res/parts/*.png")
juce_add_binary_data(PilsnerData SOURCES
    fonts/Orbitron-SemiBold.ttf
    fonts/Orbitron-Bold.ttf
    fonts/FiraSans-SemiBold.ttf
    fonts/FiraSans-Bold.ttf
    common/toggle/toggle-chrome.png
    res/logo.jpg
    ${PILSNER23_PARTS})

set(PILSNER23_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/ui/Panel.cpp
    src/ui/Render.cpp
    src/ui/Look.cpp
    src/ui/Classic.cpp
    dsp/Engine.cpp
    dsp/Params.cpp)
target_sources(Pilsner PRIVATE ${PILSNER23_SOURCES})
target_include_directories(Pilsner PRIVATE dsp src)

target_compile_definitions(Pilsner PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
if(PILSNER23_LOCAL_TEST)
    target_compile_definitions(Pilsner PUBLIC JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0
        JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0)
endif()

target_link_libraries(Pilsner PRIVATE
    PilsnerData
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# a picture of the editor, without a window (tools/snapshot.cpp): -DPILSNER23_SNAPSHOT=ON
option(PILSNER23_SNAPSHOT "build PilsnerShot, the editor's picture" OFF)
if(PILSNER23_SNAPSHOT)
    juce_add_console_app(PilsnerShot PRODUCT_NAME "PilsnerShot")
    target_sources(PilsnerShot PRIVATE tools/snapshot.cpp ${PILSNER23_SOURCES})
    target_include_directories(PilsnerShot PRIVATE dsp src)
    target_compile_definitions(PilsnerShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
    target_compile_definitions(PilsnerShot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1)      # (it runs the messages a click leaves)
    target_link_libraries(PilsnerShot PRIVATE PilsnerData juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()

# the teaser, filmed by the plugin itself (tools/film.cpp; tools/edit_teaser.py cuts it): -DPILSNER23_FILM=ON
option(PILSNER23_FILM "build PilsnerFilm, the teaser's frames and sound" OFF)
if(PILSNER23_FILM)
    juce_add_console_app(PilsnerFilm PRODUCT_NAME "PilsnerFilm")
    target_sources(PilsnerFilm PRIVATE tools/film.cpp ${PILSNER23_SOURCES})
    target_include_directories(PilsnerFilm PRIVATE dsp src)
    target_compile_definitions(PilsnerFilm PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
    target_link_libraries(PilsnerFilm PRIVATE PilsnerData juce::juce_audio_utils juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()

# the plugin standard's own test: cmake -DSWTD_STANDARD=ON, target StandardTest (run by the build's job "standard")
include(common/tools/standard.cmake)
