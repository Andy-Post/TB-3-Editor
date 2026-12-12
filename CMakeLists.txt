cmake_minimum_required(VERSION 3.22)

project(TB3StandaloneEditor VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TB3_BUILD_APP "Build the JUCE 9 standalone application" ON)
option(TB3_FETCH_JUCE "Fetch JUCE 9.0.2 when no local JUCE package is available" ON)
option(TB3_PATCH_TRANSFER_ACCEPTANCE "UX-001 acceptance build: release the whole-patch transfer (Load/Send). Never for releases." OFF)

# Source commit as seen at configure time (reconfigure after a new commit).
set(TB3_SOURCE_COMMIT "unknown")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --short=12 HEAD
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        OUTPUT_VARIABLE tb3_git_head OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE tb3_git_result)
    if(tb3_git_result EQUAL 0 AND tb3_git_head)
        execute_process(COMMAND "${GIT_EXECUTABLE}" status --porcelain --untracked-files=no
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            OUTPUT_VARIABLE tb3_git_dirty OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        set(TB3_SOURCE_COMMIT "${tb3_git_head}")
        if(tb3_git_dirty)
            set(TB3_SOURCE_COMMIT "${tb3_git_head}-dirty")
        endif()
    endif()
endif()
message(STATUS "TB3 source commit: ${TB3_SOURCE_COMMIT}")

add_library(tb3_core STATIC
    src/automation/HostParameterApi.cpp
    src/core/StateStore.cpp
    src/midi/FakeMidiTransport.cpp
    src/protocol/MidiMessageRouter.cpp
    src/protocol/ProtocolMap.cpp
    src/protocol/RolandCodec.cpp
    src/engine/Tb3Engine.cpp
    src/library/PatchLibrary.cpp
    src/pattern/PatternModel.cpp
    src/pattern/PatternPlayer.cpp
    src/pattern/PrmFile.cpp
    src/pattern/StepTransfer.cpp
    src/diagnostics/CcTestRunner.cpp
    src/diagnostics/ExtendedT4Runner.cpp
    src/diagnostics/HarnessAdapters.cpp
    src/diagnostics/HarnessResult.cpp
    src/diagnostics/PortHoldRunner.cpp
    src/diagnostics/Diagnostics.cpp)

target_include_directories(tb3_core PUBLIC include)
target_compile_features(tb3_core PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(tb3_core PRIVATE /W4 /permissive- /Zc:__cplusplus)
else()
    target_compile_options(tb3_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_executable(tb3_core_tests tests/test_main.cpp)
target_link_libraries(tb3_core_tests PRIVATE tb3_core)
add_test(NAME tb3_core_tests COMMAND tb3_core_tests)

# I1: software pattern model and playback through the engine (Fake transport only).
add_executable(tb3_pattern_core_tests tests/pattern_core_tests.cpp)
target_link_libraries(tb3_pattern_core_tests PRIVATE tb3_core)
add_test(NAME tb3_pattern_core_tests COMMAND tb3_pattern_core_tests)

if(TB3_BUILD_APP)
    find_package(JUCE 9 CONFIG QUIET)
    if(NOT JUCE_FOUND AND TB3_FETCH_JUCE)
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 9.0.2
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()

    if(NOT TARGET juce::juce_core)
        message(FATAL_ERROR "JUCE 9 is required. Set JUCE_DIR or enable TB3_FETCH_JUCE.")
    endif()
endif()

if(TB3_BUILD_APP)
    set(TB3_WEBVIEW2_PACKAGE_LOCATION "" CACHE PATH
        "Optional folder containing the Microsoft.Web.WebView2.<version> package directory")
    option(TB3_PATTERN_LAB_WEBVIEW "Build the Pattern Lab tab with WebView2" ON)
    set(tb3_pattern_lab_webview OFF)
    if(WIN32 AND TB3_PATTERN_LAB_WEBVIEW)
        if(NOT TB3_WEBVIEW2_PACKAGE_LOCATION)
            include(FetchContent)
            FetchContent_Declare(tb3_webview2_sdk
                URL https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.3485.44
                URL_HASH SHA256=bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e
                DOWNLOAD_NAME Microsoft.Web.WebView2.1.0.3485.44.nupkg
                DOWNLOAD_EXTRACT_TIMESTAMP TRUE
                SOURCE_DIR "${CMAKE_CURRENT_BINARY_DIR}/_deps/webview2-sdk/Microsoft.Web.WebView2.1.0.3485.44")
            FetchContent_MakeAvailable(tb3_webview2_sdk)
            set(TB3_WEBVIEW2_PACKAGE_LOCATION "${CMAKE_CURRENT_BINARY_DIR}/_deps/webview2-sdk")
        endif()
        file(GLOB tb3_webview2_packages "${TB3_WEBVIEW2_PACKAGE_LOCATION}/*Microsoft.Web.WebView2*")
        if(tb3_webview2_packages)
            set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${TB3_WEBVIEW2_PACKAGE_LOCATION}")
            set(tb3_pattern_lab_webview ON)
        else()
            message(WARNING "WebView2 SDK not found in ${TB3_WEBVIEW2_PACKAGE_LOCATION}: Pattern Lab builds without the browser")
        endif()
    endif()
    message(STATUS "TB3 Pattern Lab WebView2: ${tb3_pattern_lab_webview}")

    if(tb3_pattern_lab_webview)
        juce_add_gui_app(TB3Editor
            PRODUCT_NAME "TB-3 Standalone Editor"
            COMPANY_NAME "TB3 Editor"
            BUNDLE_ID "com.tb3editor.standalone"
            NEEDS_WEBVIEW2 TRUE)
    else()
        juce_add_gui_app(TB3Editor
            PRODUCT_NAME "TB-3 Standalone Editor"
            COMPANY_NAME "TB3 Editor"
            BUNDLE_ID "com.tb3editor.standalone")
    endif()

    target_sources(TB3Editor PRIVATE
        app/Main.cpp
        app/MainComponent.cpp
        app/ExtendedLayerPanel.cpp
        app/HardwareMidiClock.cpp
        app/JuceMidiTransport.cpp
        app/PatternLabBridge.cpp
        app/PatternStore.cpp
        app/PatternLabController.cpp
        app/PatternLabComponent.cpp)
    target_include_directories(TB3Editor PRIVATE include app)
    # Only Main.cpp sees the switch, so toggling it rebuilds one file and relinks.
    if(TB3_PATCH_TRANSFER_ACCEPTANCE)
        set_source_files_properties(app/Main.cpp PROPERTIES COMPILE_DEFINITIONS TB3_PATCH_TRANSFER_ACCEPTANCE=1)
        message(WARNING "TB3_PATCH_TRANSFER_ACCEPTANCE=ON: acceptance build with released whole-patch transfer")
    endif()
    target_link_libraries(TB3Editor PRIVATE
        tb3_core
        juce::juce_audio_devices
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
    target_compile_definitions(TB3Editor PRIVATE
        JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:TB3Editor,JUCE_PRODUCT_NAME>"
        JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}"
        TB3_SOURCE_COMMIT="${TB3_SOURCE_COMMIT}"
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_USE_CURL=0)
    if(tb3_pattern_lab_webview)
        target_compile_definitions(TB3Editor PRIVATE
            JUCE_WEB_BROWSER=1
            JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
            TB3_PATTERN_LAB_WEBVIEW=1)
    else()
        target_compile_definitions(TB3Editor PRIVATE JUCE_WEB_BROWSER=0 TB3_PATTERN_LAB_WEBVIEW=0)
    endif()
    # Offline release bundle of the generator (assets/pattern-lab, see BUNDLE.md),
    # staged next to the executable; served only through the resource provider.
    add_custom_command(TARGET TB3Editor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E remove_directory "$<TARGET_FILE_DIR:TB3Editor>/PatternLab"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/pattern-lab" "$<TARGET_FILE_DIR:TB3Editor>/PatternLab"
        COMMAND ${CMAKE_COMMAND} -E remove -f "$<TARGET_FILE_DIR:TB3Editor>/PatternLab/BUNDLE.md"
        VERBATIM)

    add_executable(tb3_ui_tests
        tests/ui_tests.cpp
        app/ExtendedLayerPanel.cpp)
    target_include_directories(tb3_ui_tests PRIVATE include app)
    target_link_libraries(tb3_ui_tests PRIVATE
        tb3_core
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
    target_compile_definitions(tb3_ui_tests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    add_test(NAME tb3_ui_tests COMMAND tb3_ui_tests)

    # E1: the real MainComponent in-process (isolated data folder, no MIDI port opened).
    add_executable(tb3_main_component_tests
        tests/main_component_tests.cpp
        app/MainComponent.cpp
        app/ExtendedLayerPanel.cpp
        app/HardwareMidiClock.cpp
        app/JuceMidiTransport.cpp
        app/PatternLabBridge.cpp
        app/PatternStore.cpp
        app/PatternLabController.cpp
        app/PatternLabComponent.cpp)
    target_include_directories(tb3_main_component_tests PRIVATE include app)
    target_link_libraries(tb3_main_component_tests PRIVATE
        tb3_core
        juce::juce_audio_devices
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
    target_compile_definitions(tb3_main_component_tests PRIVATE
        JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}"
        TB3_SOURCE_COMMIT="${TB3_SOURCE_COMMIT}"
        TB3_TEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures"
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    add_test(NAME tb3_main_component_tests COMMAND tb3_main_component_tests)

    add_executable(tb3_r1_tests
        tests/r1_tests.cpp
        app/MainComponent.cpp
        app/ExtendedLayerPanel.cpp
        app/HardwareMidiClock.cpp
        app/JuceMidiTransport.cpp
        app/PatternLabBridge.cpp
        app/PatternStore.cpp
        app/PatternLabController.cpp
        app/PatternLabComponent.cpp)
    target_include_directories(tb3_r1_tests PRIVATE include app)
    target_link_libraries(tb3_r1_tests PRIVATE
        tb3_core
        juce::juce_audio_devices
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
    target_compile_definitions(tb3_r1_tests PRIVATE
        JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}"
        TB3_SOURCE_COMMIT="${TB3_SOURCE_COMMIT}"
        TB3_TEST_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures"
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    foreach(r1_test IN ITEMS identity trash save_targets failure_atomic metadata no_midi)
        add_test(NAME tb3_r1_${r1_test} COMMAND tb3_r1_tests tb3_r1_${r1_test})
    endforeach()

    add_executable(tb3_r2_tests
        tests/r2_tests.cpp
        app/MainComponent.cpp
        app/ExtendedLayerPanel.cpp
        app/HardwareMidiClock.cpp
        app/JuceMidiTransport.cpp
        app/PatternLabBridge.cpp
        app/PatternStore.cpp
        app/PatternLabController.cpp
        app/PatternLabComponent.cpp)
    target_include_directories(tb3_r2_tests PRIVATE include app)
    target_link_libraries(tb3_r2_tests PRIVATE
        tb3_core
        juce::juce_audio_devices
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
    target_compile_definitions(tb3_r2_tests PRIVATE
        JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}"
        TB3_SOURCE_COMMIT="${TB3_SOURCE_COMMIT}"
        TB3_TEST_PRM_CORPUS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/prm-corpus"
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    foreach(r2_test IN ITEMS prm_roundtrip mapping ab_selection target_guard no_midi import)
        add_test(NAME tb3_r2_${r2_test} COMMAND tb3_r2_tests tb3_r2_${r2_test})
    endforeach()

    # I1: Pattern Lab native units (bridge v1, store, controller) without a WebView.
    add_executable(tb3_pattern_lab_tests
        tests/pattern_lab_tests.cpp
        app/HardwareMidiClock.cpp
        app/PatternLabBridge.cpp
        app/PatternStore.cpp
        app/PatternLabController.cpp)
    target_include_directories(tb3_pattern_lab_tests PRIVATE include app)
    target_link_libraries(tb3_pattern_lab_tests PRIVATE
        tb3_core
        juce::juce_core
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
    target_compile_definitions(tb3_pattern_lab_tests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_STANDALONE_APPLICATION=1)
    add_test(NAME tb3_pattern_lab_tests COMMAND tb3_pattern_lab_tests)

    add_executable(tb3_async_midi_sender_tests
        tests/async_midi_sender_tests.cpp
        app/JuceMidiTransport.cpp)
    target_include_directories(tb3_async_midi_sender_tests PRIVATE include app)
    target_link_libraries(tb3_async_midi_sender_tests PRIVATE
        tb3_core
        juce::juce_audio_devices
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
    target_compile_definitions(tb3_async_midi_sender_tests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    add_test(NAME tb3_async_midi_sender_tests COMMAND tb3_async_midi_sender_tests)
endif()
