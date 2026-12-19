cmake_minimum_required(VERSION 3.26)
project(VoiceCoreStudio VERSION 0.2.0 LANGUAGES C CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR
   MSVC_VERSION LESS 1930 OR MSVC_VERSION GREATER_EQUAL 1950 OR
   NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    message(FATAL_ERROR "VoiceCore Studio requires Windows x64 and MSVC v143.")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(voicecore_engine STATIC src/engine/Engine.cpp src/routing/RateReader.cpp)
target_include_directories(voicecore_engine PUBLIC src)

add_library(voicecore_windows STATIC src/devices/Endpoints.cpp src/wasapi/Stream.cpp
    src/wasapi/Session.cpp src/diagnostics/Telemetry.cpp)
target_link_libraries(voicecore_windows PUBLIC voicecore_engine
    PRIVATE ole32 uuid avrt propsys psapi)
target_compile_definitions(voicecore_windows PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX
    UNICODE _UNICODE _WIN32_WINNT=0x0A00)

include(FetchContent)
FetchContent_Declare(juce
    URL https://codeload.github.com/juce-framework/JUCE/tar.gz/ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a
    URL_HASH SHA256=3c9aff1431b167a504db8d1723a535eb6a8179058505eaa619f6043a715a3235
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
FetchContent_MakeAvailable(juce)

# Every image the interface draws is embedded in the executable; nothing is read from disk at run time.
set(VC_ASSETS assets/branding/voicecore-logo-256.png
    assets/controls/knob-body.png assets/controls/fader-handle.png
    assets/indicators/led-on-cyan.png assets/indicators/led-off.png
    assets/indicators/led-status-green.png assets/indicators/led-clip-red.png
    assets/indicators/vu-green.png assets/indicators/vu-amber.png
    assets/indicators/vu-red.png assets/indicators/vu-inactive.png
    assets/icons/microphone.png assets/icons/microphone-muted.png
    assets/icons/speaker.png assets/icons/speaker-muted.png assets/icons/headphones.png
    assets/icons/settings.png assets/icons/cpu.png assets/icons/audio-buffer.png
    assets/icons/waveform.png assets/icons/diagnostics.png)
juce_add_binary_data(VoiceCoreAssets NAMESPACE VoiceCoreAssets SOURCES ${VC_ASSETS})

juce_add_gui_app(VoiceCoreStudio PRODUCT_NAME "VoiceCore Studio"
    NEEDS_CURL FALSE NEEDS_WEB_BROWSER FALSE)
target_sources(VoiceCoreStudio PRIVATE src/ui/Main.cpp src/ui/MainView.cpp src/ui/Settings.cpp
    src/ui/Strings.cpp src/ui/Theme.cpp src/ui/Widgets.cpp assets/branding/voicecore.rc)
target_link_libraries(VoiceCoreStudio PRIVATE voicecore_windows VoiceCoreAssets juce::juce_gui_basics)
target_compile_definitions(VoiceCoreStudio PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
    JUCE_USE_WIN_WEBVIEW2=0)
target_compile_options(VoiceCoreStudio PRIVATE /utf-8)
# Developer tool: renders the widgets offscreen with synthetic levels (never part of the product build).
add_executable(voicecore_ui_preview EXCLUDE_FROM_ALL tests/UiPreview.cpp src/ui/MainView.cpp
    src/ui/Settings.cpp src/ui/Strings.cpp src/ui/Theme.cpp src/ui/Widgets.cpp)
target_link_libraries(voicecore_ui_preview PRIVATE voicecore_windows VoiceCoreAssets juce::juce_gui_basics)
target_compile_definitions(voicecore_ui_preview PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_USE_WIN_WEBVIEW2=0
    JUCE_STANDALONE_APPLICATION=1)
target_compile_options(voicecore_ui_preview PRIVATE /utf-8)

include(CTest)
if(BUILD_TESTING)
    add_executable(voicecore_tests tests/EngineTests.cpp)
    target_link_libraries(voicecore_tests PRIVATE voicecore_windows)
    foreach(suite IN ITEMS signal routing drift concurrency)
        add_test(NAME voicecore.${suite} COMMAND voicecore_tests ${suite})
        set_tests_properties(voicecore.${suite} PROPERTIES LABELS "quick;${suite}" TIMEOUT 30)
    endforeach()
endif()

add_executable(voicecore_benchmark EXCLUDE_FROM_ALL tests/Benchmark.cpp)
target_link_libraries(voicecore_benchmark PRIVATE voicecore_engine)
add_executable(voicecore_wasapi_probe EXCLUDE_FROM_ALL tests/WasapiProbe.cpp)
target_link_libraries(voicecore_wasapi_probe PRIVATE voicecore_windows)
add_executable(voicecore_juce_reference EXCLUDE_FROM_ALL tests/JuceWasapiReference.cpp)
target_link_libraries(voicecore_juce_reference PRIVATE voicecore_windows juce::juce_audio_devices)
target_compile_definitions(voicecore_juce_reference PRIVATE JUCE_ASIO=0 JUCE_DIRECTSOUND=0
    JUCE_WASAPI=1 JUCE_USE_CURL=0 JUCE_USE_WINRT_MIDI=0 JUCE_USE_WINDOWS_MIDI_SERVICES=0)
target_compile_options(voicecore_juce_reference PRIVATE /utf-8)
foreach(target voicecore_engine voicecore_windows voicecore_tests voicecore_benchmark voicecore_wasapi_probe)
    if(TARGET ${target})
        target_compile_options(${target} PRIVATE /W4 /utf-8 /permissive-)
    endif()
endforeach()
