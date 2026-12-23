cmake_minimum_required(VERSION 3.31)
project(DanmaX VERSION 0.2.4 LANGUAGES CXX)
if(MSVC AND DEFINED DANMAKU_MSVC_INCLUDES_PREFIX)
    set(CMAKE_CL_SHOWINCLUDES_PREFIX "${DANMAKU_MSVC_INCLUDES_PREFIX}")
endif()
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Use an out-of-source build under out/build.")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(DANMAKU_STATIC_QT "Build the application with project-local static Qt and CRT" OFF)
option(DANMAKU_ENABLE_LIBVLC "Enable development-only embedded libVLC playback" OFF)
if(DANMAKU_ENABLE_LIBVLC AND DANMAKU_STATIC_QT)
    message(FATAL_ERROR "Embedded libVLC is development-only; use a windows-libvlc preset.")
endif()
if(DANMAKU_STATIC_QT)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
include(CTest)
include(cmake/CompilerOptions.cmake)
# ---------------------------------------------------------------------------
# Versioning & Build Metadata Configuration
# ---------------------------------------------------------------------------
find_package(Git QUIET)
if(NOT DEFINED DANMAX_BUILD_NUMBER OR DANMAX_BUILD_NUMBER STREQUAL "")
    set(DANMAX_BUILD_NUMBER 0)
    if(GIT_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/.git")
        execute_process(
            COMMAND ${GIT_EXECUTABLE} rev-list --count HEAD
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            OUTPUT_VARIABLE _git_rev_count
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        if(_git_rev_count MATCHES "^[0-9]+$")
            set(DANMAX_BUILD_NUMBER ${_git_rev_count})
        endif()
    endif()
endif()
if(NOT DEFINED DANMAX_GIT_HASH OR DANMAX_GIT_HASH STREQUAL "")
    set(DANMAX_GIT_HASH "local")
    if(GIT_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/.git")
        execute_process(
            COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
            WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
            OUTPUT_VARIABLE _git_hash
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        if(_git_hash MATCHES "^[0-9a-fA-F]+$")
            set(DANMAX_GIT_HASH ${_git_hash})
        endif()
    endif()
endif()
if(NOT DEFINED DANMAX_DISPLAY_VERSION OR DANMAX_DISPLAY_VERSION STREQUAL "")
    set(DANMAX_DISPLAY_VERSION "${PROJECT_VERSION} (Build ${DANMAX_BUILD_NUMBER} · ${DANMAX_GIT_HASH})")
endif()
configure_file(
    "${CMAKE_SOURCE_DIR}/src/app/version.h.in"
    "${CMAKE_BINARY_DIR}/generated/version.h"
    @ONLY
)
add_library(danmaku_core STATIC src/core/PlaybackClock.cpp src/core/DanmakuEngine.cpp)
target_include_directories(danmaku_core PUBLIC src)
danmaku_compile_options(danmaku_core)

# Optional packaging-only launcher, built by package.ps1 in its own Release directory.
set(PORTABLE_CABINET "" CACHE FILEPATH "Embedded cabinet for the portable launcher")
set(PORTABLE_MANIFEST "" CACHE FILEPATH "SHA-256 file manifest for the portable launcher")
option(DANMAKU_BUILD_APP "Build the Qt Quick desktop application" ON)
option(DANMAKU_BUILD_WINUI_ISLAND_PROBE "Build the isolated Windows App SDK / Qt Quick feasibility probe" OFF)
option(DANMAKU_BUILD_ANITOMY_PROBE "Build the isolated anime filename parsing feasibility probe" OFF)
option(DANMAKU_BUILD_ACRYLIC_POPUP_PROBE "Build the isolated Qt popup / DWM Acrylic probe" OFF)
if(WIN32 AND (DANMAKU_BUILD_APP OR PORTABLE_CABINET))
    enable_language(RC)
    include(cmake/AppIcon.cmake)
endif()
if(PORTABLE_CABINET)
    if(NOT WIN32 OR NOT MSVC OR NOT EXISTS "${PORTABLE_CABINET}" OR NOT EXISTS "${PORTABLE_MANIFEST}")
        message(FATAL_ERROR "Portable packaging requires Windows/MSVC and both payload files.")
    endif()
    enable_language(RC)
    set(PORTABLE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/portable")
    configure_file("${PORTABLE_SOURCE_DIR}/launcher.manifest.in" "${CMAKE_CURRENT_BINARY_DIR}/launcher.manifest" @ONLY)
    configure_file(src/portable/payload.rc.in portable-payload.rc @ONLY)
    add_executable(danmaku_portable WIN32 src/portable/main.cpp "${CMAKE_CURRENT_BINARY_DIR}/portable-payload.rc")
    danmax_attach_icon(danmaku_portable)
    set_target_properties(danmaku_portable PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreaded OUTPUT_NAME DanmaX)
    danmaku_compile_options(danmaku_portable)
    target_compile_definitions(danmaku_portable PRIVATE UNICODE _UNICODE)
    target_link_options(danmaku_portable PRIVATE /MANIFEST:NO)
    target_link_libraries(danmaku_portable PRIVATE cabinet bcrypt shell32)
endif()

if(DANMAKU_BUILD_APP)
    if(NOT WIN32 OR NOT MSVC)
        message(FATAL_ERROR "The desktop application currently targets Windows/MSVC.")
    endif()
    if(DANMAKU_STATIC_QT)
        set(danmaku_qt_directory "${CMAKE_SOURCE_DIR}/.tools/qt/6.11.0/msvc2022_64-static")
    else()
        set(danmaku_qt_directory "${CMAKE_SOURCE_DIR}/.tools/qt/6.11.0/msvc2022_64")
    endif()
    find_package(Qt6 6.11.0 EXACT REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Network Svg
        PATHS "${danmaku_qt_directory}/lib/cmake/Qt6" NO_DEFAULT_PATH)
    get_target_property(danmaku_qt_core_type Qt6::Core TYPE)
    if(DANMAKU_STATIC_QT AND NOT danmaku_qt_core_type STREQUAL "STATIC_LIBRARY")
        message(FATAL_ERROR "Static application must use the project-local static Qt SDK.")
    endif()
    qt_standard_project_setup(REQUIRES 6.11)
    include(cmake/Anitomy.cmake)
    danmax_require_anitomy()
    add_library(danmaku_renderer STATIC
        src/renderer/DanmakuItem.cpp src/renderer/DanmakuItem.h)
    target_link_libraries(danmaku_renderer PUBLIC danmaku_core Qt6::Quick)
    danmaku_compile_options(danmaku_renderer)

    add_library(danmaku_infrastructure STATIC
        src/infrastructure/RecentVideoStore.cpp src/infrastructure/RecentVideoStore.h
        src/infrastructure/MediaTitleParser.cpp src/infrastructure/MediaTitleParser.h
        src/infrastructure/MediaTitle.cpp src/infrastructure/MediaTitle.h
        src/infrastructure/MediaAssociationStore.cpp src/infrastructure/MediaAssociationStore.h
        src/infrastructure/DanmakuRequestScheduler.cpp src/infrastructure/DanmakuRequestScheduler.h
        src/infrastructure/OnlineDanmakuData.cpp src/infrastructure/OnlineDanmakuData.h
        src/infrastructure/MetadataRequestScheduler.cpp src/infrastructure/MetadataRequestScheduler.h
        src/infrastructure/AnimeMetadataParser.cpp src/infrastructure/AnimeMetadataParser.h
        src/infrastructure/AnimeMetadataService.cpp src/infrastructure/AnimeMetadataService.h
        src/infrastructure/MetadataCache.cpp src/infrastructure/MetadataCache.h src/infrastructure/MetadataEnvelope.h
        src/infrastructure/CoverCache.cpp src/infrastructure/CoverCache.h
        src/infrastructure/AppPaths.cpp src/infrastructure/AppPaths.h
        src/infrastructure/XmlLoader.cpp src/infrastructure/XmlLoader.h
        src/infrastructure/SettingsStore.cpp src/infrastructure/SettingsStore.h
        src/infrastructure/LogModel.cpp src/infrastructure/LogModel.h
        src/infrastructure/ChineseConverter.cpp src/infrastructure/ChineseConverter.h)
    target_link_libraries(danmaku_infrastructure PUBLIC danmaku_core Qt6::Core Qt6::Gui Qt6::Network PRIVATE danmax_anitomy)
    danmaku_compile_options(danmaku_infrastructure)

    add_library(danmaku_playback_windows STATIC
        src/infrastructure/ExternalPlayer.cpp src/infrastructure/ExternalPlayer.h
        src/infrastructure/ExternalPlayerStore.cpp src/infrastructure/ExternalPlayerStore.h
        src/infrastructure/ExternalPlayerDraft.cpp src/infrastructure/ExternalPlayerDraft.h
        src/platform/windows/PotPlayerLauncher.cpp src/platform/windows/PotPlayerLauncher.h
        src/platform/windows/ExternalPlayerProcess.cpp
        src/platform/windows/PlayerExecutable.cpp src/platform/windows/PlayerExecutable.h
        src/platform/windows/VlcLauncher.cpp src/platform/windows/VlcLauncher.h
        src/platform/windows/PlayerProcessIdentity.cpp src/platform/windows/PlayerProcessIdentity.h
        src/infrastructure/MediaPlaybackBackend.h
        src/infrastructure/VlcHttpBackend.cpp src/infrastructure/VlcHttpBackend.h
        src/infrastructure/VlcProtocol.cpp src/infrastructure/VlcProtocol.h
        src/platform/windows/MediaMonitor.cpp src/platform/windows/MediaMonitor.h
        src/platform/windows/PotPlayerBackend.cpp src/platform/windows/PotPlayerBackend.h)
    target_link_libraries(danmaku_playback_windows PUBLIC danmaku_infrastructure PRIVATE windowsapp shell32 ole32 version iphlpapi ws2_32 comctl32 uuid)
    danmaku_compile_options(danmaku_playback_windows)

    add_library(danmaku_windowing_windows STATIC
        src/platform/windows/OverlayCoordinator.cpp src/platform/windows/OverlayCoordinator.h
        src/platform/windows/WindowQueries.cpp src/platform/windows/WindowQueries.h
        src/platform/windows/WindowBackdropController.cpp src/platform/windows/WindowBackdropController.h
        src/platform/windows/SystemUiPreferences.cpp src/platform/windows/SystemUiPreferences.h
        src/platform/windows/ToolbarInputFilter.cpp src/platform/windows/ToolbarInputFilter.h
        src/platform/windows/ToolbarPointerMonitor.cpp src/platform/windows/ToolbarPointerMonitor.h
        src/platform/windows/WindowLayerController.cpp src/platform/windows/WindowLayerController.h
        src/platform/windows/RecoveryXmlPicker.cpp src/platform/windows/RecoveryXmlPicker.h
        src/platform/windows/VideoViewportController.cpp src/platform/windows/VideoViewportController.h
        src/platform/windows/PlaybackPresentationController.cpp src/platform/windows/PlaybackPresentationController.h)
    target_link_libraries(danmaku_windowing_windows PUBLIC danmaku_playback_windows Qt6::Quick PRIVATE psapi dwmapi comctl32 shell32 ole32 uuid)
    danmaku_compile_options(danmaku_windowing_windows)

    add_library(danmaku_application STATIC
        src/application/VideoOpenService.cpp src/application/VideoOpenService.h
        src/application/PlaybackCoordinator.h src/application/DanmakuSession.cpp src/application/DanmakuSession.h
        src/application/MediaSession.cpp src/application/MediaSession.h
        src/application/NowPlayingModel.cpp src/application/NowPlayingModel.h
        src/application/SeekController.cpp src/application/SeekController.h
        src/application/PlaybackRecovery.cpp src/application/PlaybackRecovery.h
        src/application/AutomaticDanmaku.cpp src/application/AutomaticDanmaku.h
        src/application/DanmakuLibrary.cpp src/application/DanmakuLibrary.h
        src/application/SessionPorts.h src/application/sources/SourcePreparationService.h
        src/application/diagnostics/PerformanceMonitor.h)
    target_link_libraries(danmaku_application PUBLIC danmaku_playback_windows)
    danmaku_compile_options(danmaku_application)

    add_library(danmaku_runtime STATIC
        src/presentation/MediaSampling.cpp src/presentation/MediaSampling.h
        src/presentation/RuntimeSettings.cpp src/presentation/RuntimeSettings.h
        src/presentation/RuntimeDiagnostics.cpp src/presentation/RuntimeDiagnostics.h
        src/presentation/PlaybackRuntime.cpp src/presentation/PlaybackRuntime.h
        src/presentation/OverlayFrameDriver.cpp src/presentation/OverlayFrameDriver.h
        src/application/AppController.cpp src/application/AppController.h)
    target_link_libraries(danmaku_runtime PUBLIC danmaku_application danmaku_renderer danmaku_windowing_windows)
    danmaku_compile_options(danmaku_runtime)

    if(DANMAKU_ENABLE_LIBVLC)
        file(READ "${CMAKE_SOURCE_DIR}/toolchain/libvlc.lock.json" libvlc_lock)
        string(JSON libvlc_destination GET "${libvlc_lock}" destination)
        string(JSON libvlc_directory GET "${libvlc_lock}" sourceDirectory)
        set(libvlc_root "${CMAKE_SOURCE_DIR}/${libvlc_destination}/${libvlc_directory}")
        file(SHA256 "${CMAKE_SOURCE_DIR}/toolchain/libvlc.lock.json" libvlc_lock_hash)
        if(NOT EXISTS "${CMAKE_SOURCE_DIR}/${libvlc_destination}/.prepared-lock")
            message(FATAL_ERROR "Explicitly run scripts/prepare-libvlc-probe.ps1 before configuring embedded builds.")
        endif()
        file(READ "${CMAKE_SOURCE_DIR}/${libvlc_destination}/.prepared-lock" libvlc_prepared)
        string(STRIP "${libvlc_prepared}" libvlc_prepared)
        string(TOLOWER "${libvlc_prepared}" libvlc_prepared)
        if(NOT libvlc_prepared STREQUAL libvlc_lock_hash OR NOT EXISTS "${libvlc_root}/include/vlc/vlc.h")
            message(FATAL_ERROR "Shared libVLC dependency is missing or stale; explicitly prepare it offline.")
        endif()
        target_sources(danmaku_playback_windows PRIVATE src/infrastructure/LibVlcBackend.cpp src/infrastructure/LibVlcBackend.h)
        target_include_directories(danmaku_playback_windows PRIVATE "${libvlc_root}/include")
        target_compile_definitions(danmaku_playback_windows PUBLIC DANMAKU_ENABLE_LIBVLC)
    endif()
    qt_add_resources(danmaku_runtime vlc_bridge PREFIX "/vlc"
        BASE "${CMAKE_SOURCE_DIR}/resources/vlc" FILES "${CMAKE_SOURCE_DIR}/resources/vlc/status.json")
    target_include_directories(danmaku_infrastructure PRIVATE "${CMAKE_BINARY_DIR}/generated")
    target_include_directories(danmaku_runtime PRIVATE "${CMAKE_BINARY_DIR}/generated")
    target_link_libraries(danmaku_runtime PRIVATE Qt6::Svg)
    file(GLOB fluent_icons CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/resources/fluent/*.svg")
    qt_add_resources(danmaku_runtime fluent_icons PREFIX "/fluent"
        BASE "${CMAKE_SOURCE_DIR}/resources/fluent" FILES ${fluent_icons})
    qt_add_resources(danmaku_runtime popup_shaders PREFIX "/shaders"
        BASE "${CMAKE_SOURCE_DIR}/resources/shaders"
        FILES "${CMAKE_SOURCE_DIR}/resources/shaders/popup.frag.qsb")
    add_dependencies(danmaku_runtime danmax_icon)
    qt_add_resources(danmaku_runtime app_branding PREFIX "/branding"
        BASE "${DANMAX_ICON_DIR}" FILES "${DANMAX_ICON_DIR}/DanmaX.png")
    if(DANMAKU_STATIC_QT)
        target_compile_definitions(danmaku_runtime PRIVATE DANMAKU_STATIC_PORTABLE)
    endif()
    # Create the QML target within its own source directory so Qt's import scanner
    if(EXISTS "${CMAKE_SOURCE_DIR}/.deps/qwindowkit/CMakeLists.txt")
        set(QWINDOWKIT_BUILD_WIDGETS OFF CACHE BOOL "" FORCE)
        set(QWINDOWKIT_BUILD_QUICK ON CACHE BOOL "" FORCE)
        set(QWINDOWKIT_BUILD_STATIC ON CACHE BOOL "" FORCE)
        set(QWINDOWKIT_INSTALL OFF CACHE BOOL "" FORCE)
        set(QWINDOWKIT_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        add_subdirectory("${CMAKE_SOURCE_DIR}/.deps/qwindowkit" qwindowkit EXCLUDE_FROM_ALL)
    endif()
    add_subdirectory(qml)
    if(BUILD_TESTING)
        find_package(Qt6 6.11.0 EXACT REQUIRED COMPONENTS Test
            PATHS "${danmaku_qt_directory}/lib/cmake/Qt6" NO_DEFAULT_PATH)
        add_executable(app_paths_tests tests/runtime/AppPathsTests.cpp src/infrastructure/AppPaths.cpp)
        target_include_directories(app_paths_tests PRIVATE src)
        target_link_libraries(app_paths_tests PRIVATE Qt6::Core Qt6::Test)
        danmaku_compile_options(app_paths_tests)
        add_test(NAME app_paths COMMAND app_paths_tests)
        set_tests_properties(app_paths PROPERTIES TIMEOUT 20)
        if(NOT DANMAKU_STATIC_QT)
            add_executable(ui_workflow_tests tests/runtime/UiWorkflowTests.cpp tests/runtime/UiWorkflowTests.h
                tests/runtime/ui/Support.cpp
                tests/runtime/ui/Matching.cpp
                tests/runtime/ui/Embedded.cpp
                tests/runtime/ui/Standalone.cpp
                tests/runtime/ui/Shell.cpp
                tests/runtime/ui/Video.cpp
                tests/runtime/ui/Metadata.cpp
                tests/runtime/ui/Search.cpp
                tests/runtime/ui/Toolbar.cpp
                tests/runtime/ui/Home.cpp
                tests/runtime/ui/NativeWindows.cpp
                tests/runtime/ui/ToolbarPlayback.cpp
                tests/runtime/ui/Appearance.cpp
                tests/runtime/ui/Popups.cpp
                tests/runtime/ui/Scrolling.cpp
            )
            target_link_libraries(ui_workflow_tests PRIVATE danmaku_runtime Qt6::QuickControls2 Qt6::Test QWindowKit::Quick)
            target_compile_definitions(ui_workflow_tests PRIVATE DANMAKU_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
            # Test the same module files as the application. A changed manifest
            # gets a fresh import root, so moved types cannot shadow new imports.
            string(SHA256 ui_manifest "${danmax_qml_files}")
            string(SUBSTRING "${ui_manifest}" 0 12 ui_manifest)
            set(ui_source_dir "${CMAKE_BINARY_DIR}/ui-source/${ui_manifest}")
            foreach(ui_source IN LISTS danmax_qml_files)
                configure_file("${CMAKE_SOURCE_DIR}/qml/${ui_source}" "${ui_source_dir}/${ui_source}" COPYONLY)
            endforeach()
            file(WRITE "${ui_source_dir}/theme/qmldir" "singleton Ui 1.0 Ui.qml\n")
            file(WRITE "${ui_source_dir}/i18n/qmldir" "singleton I18n 1.0 I18n.qml\n")
            target_compile_definitions(ui_workflow_tests PRIVATE DANMAKU_UI_DIR="${ui_source_dir}")
            add_test(NAME ui_workflow COMMAND ui_workflow_tests -o "${CMAKE_BINARY_DIR}/ui-workflow-tests.txt,txt")
            # The full GUI suite includes asynchronous workflows and native
            # cross-process probes; Debug/software runs need more than 120 s.
            set_tests_properties(ui_workflow PROPERTIES TIMEOUT 240 ENVIRONMENT "QT_QUICK_BACKEND=software")
        endif()
        add_executable(online_danmaku_tests tests/runtime/OnlineDanmakuTests.cpp)
        add_executable(video_open_tests tests/runtime/VideoOpenTests.cpp)
        add_executable(playback_presentation_tests tests/runtime/PlaybackPresentationTests.cpp)
        add_executable(video_viewport_tests tests/runtime/VideoViewportTests.cpp)
        target_link_libraries(video_viewport_tests PRIVATE danmaku_runtime Qt6::Test)
        danmaku_compile_options(video_viewport_tests)
        add_test(NAME video_viewport COMMAND video_viewport_tests -o "${CMAKE_BINARY_DIR}/video-viewport-tests.txt,txt")
        set_tests_properties(video_viewport PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=windows")
        target_link_libraries(playback_presentation_tests PRIVATE danmaku_runtime Qt6::Test)
        danmaku_compile_options(playback_presentation_tests)
        add_test(NAME playback_presentation COMMAND playback_presentation_tests -o "${CMAKE_BINARY_DIR}/playback-presentation-tests.txt,txt")
        set_tests_properties(playback_presentation PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=windows")
        if(DANMAKU_ENABLE_LIBVLC)
            add_executable(libvlc_playback_tests tests/runtime/LibVlcPlaybackTests.cpp)
            target_link_libraries(libvlc_playback_tests PRIVATE danmaku_runtime Qt6::Test)
            danmaku_compile_options(libvlc_playback_tests)
            add_test(NAME libvlc_playback COMMAND libvlc_playback_tests -o "${CMAKE_BINARY_DIR}/libvlc-playback-tests.txt,txt")
            set_tests_properties(libvlc_playback PROPERTIES TIMEOUT 90 ENVIRONMENT "QT_QPA_PLATFORM=windows")
        endif()
        add_executable(potplayer_window_fixture WIN32 tests/fixtures/PotPlayerWindowFixture.cpp)
        target_link_libraries(potplayer_window_fixture PRIVATE user32 shell32)
        add_executable(potplayer_playback_tests tests/runtime/PotPlayerPlaybackTests.cpp)
        target_link_libraries(potplayer_playback_tests PRIVATE danmaku_runtime Qt6::Test)
        target_compile_definitions(potplayer_playback_tests PRIVATE POTPLAYER_FIXTURE="$<TARGET_FILE:potplayer_window_fixture>")
        add_dependencies(potplayer_playback_tests potplayer_window_fixture)
        danmaku_compile_options(potplayer_playback_tests)
        if(DANMAKU_STATIC_QT)
            qt_import_plugins(potplayer_playback_tests INCLUDE Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin Qt6::QSchannelBackendPlugin)
        endif()
        add_test(NAME potplayer_playback COMMAND potplayer_playback_tests -o "${CMAKE_BINARY_DIR}/potplayer-playback-tests.txt,txt")
        set_tests_properties(potplayer_playback PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        add_executable(vlc_playback_tests tests/runtime/VlcPlaybackTests.cpp)
        add_executable(workflow_session_tests tests/runtime/WorkflowSessionTests.cpp)
        target_link_libraries(workflow_session_tests PRIVATE danmaku_runtime Qt6::Test)
        if(DANMAKU_STATIC_QT)
            qt_import_plugins(workflow_session_tests INCLUDE Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin Qt6::QSchannelBackendPlugin)
        endif()
        danmaku_compile_options(workflow_session_tests)
        add_test(NAME workflow_sessions COMMAND workflow_session_tests -o "${CMAKE_BINARY_DIR}/workflow-session-tests.txt,txt")
        set_tests_properties(workflow_sessions PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        target_link_libraries(vlc_playback_tests PRIVATE danmaku_runtime Qt6::Test)
        danmaku_compile_options(vlc_playback_tests)
        target_link_libraries(video_open_tests PRIVATE danmaku_runtime Qt6::Test)
        danmaku_compile_options(video_open_tests)
        if(DANMAKU_STATIC_QT)
            qt_import_plugins(vlc_playback_tests INCLUDE Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin Qt6::QSchannelBackendPlugin)
            qt_import_plugins(video_open_tests INCLUDE Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin Qt6::QSchannelBackendPlugin)
        endif()
        add_test(NAME video_open COMMAND video_open_tests -o "${CMAKE_BINARY_DIR}/video-open-tests.txt,txt")
        add_test(NAME vlc_playback COMMAND vlc_playback_tests -o "${CMAKE_BINARY_DIR}/vlc-playback-tests.txt,txt")
        set_tests_properties(vlc_playback PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        set_tests_properties(video_open PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        add_executable(automatic_danmaku_tests tests/runtime/AutomaticDanmakuTests.cpp)
        target_link_libraries(automatic_danmaku_tests PRIVATE danmaku_runtime Qt6::Test)
        target_compile_definitions(automatic_danmaku_tests PRIVATE DANMAKU_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
        danmaku_compile_options(automatic_danmaku_tests)
        if(DANMAKU_STATIC_QT)
            qt_import_plugins(automatic_danmaku_tests INCLUDE Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin Qt6::QSchannelBackendPlugin)
        endif()
        add_test(NAME automatic_danmaku COMMAND automatic_danmaku_tests -o "${CMAKE_BINARY_DIR}/automatic-danmaku-tests.txt,txt")
        set_tests_properties(automatic_danmaku PROPERTIES TIMEOUT 90 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        target_link_libraries(online_danmaku_tests PRIVATE danmaku_runtime Qt6::Test)
        if(DANMAKU_STATIC_QT)
            qt_import_plugins(online_danmaku_tests INCLUDE Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin Qt6::QSchannelBackendPlugin)
        endif()
        danmaku_compile_options(online_danmaku_tests)
        add_test(NAME online_danmaku COMMAND online_danmaku_tests -o "${CMAKE_BINARY_DIR}/online-danmaku-tests.txt,txt")
        set_tests_properties(online_danmaku PROPERTIES TIMEOUT 120 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        add_executable(anime_metadata_tests tests/runtime/AnimeMetadataTests.cpp)
        target_link_libraries(anime_metadata_tests PRIVATE danmaku_runtime Qt6::Test)
        if(DANMAKU_STATIC_QT)
            qt_import_plugins(anime_metadata_tests INCLUDE Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin Qt6::QSchannelBackendPlugin)
        endif()
        danmaku_compile_options(anime_metadata_tests)
        add_test(NAME anime_metadata COMMAND anime_metadata_tests -o "${CMAKE_BINARY_DIR}/anime-metadata-tests.txt,txt")
        set_tests_properties(anime_metadata PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        add_executable(xml_loader_tests tests/runtime/XmlLoaderTests.cpp
            src/infrastructure/XmlLoader.cpp src/infrastructure/ChineseConverter.cpp)
        target_include_directories(xml_loader_tests PRIVATE src)
        target_link_libraries(xml_loader_tests PRIVATE Qt6::Core Qt6::Test)
        danmaku_compile_options(xml_loader_tests)
        add_test(NAME xml_loader COMMAND xml_loader_tests)
        set_tests_properties(xml_loader PROPERTIES TIMEOUT 120)
        add_executable(chinese_converter_tests tests/runtime/ChineseConverterTests.cpp)
        target_include_directories(chinese_converter_tests PRIVATE src)
        target_link_libraries(chinese_converter_tests PRIVATE danmaku_runtime Qt6::Core Qt6::Test)
        danmaku_compile_options(chinese_converter_tests)
        add_test(NAME chinese_converter COMMAND chinese_converter_tests)
        set_tests_properties(chinese_converter PROPERTIES TIMEOUT 30)
        add_executable(runtime_tests tests/runtime/RuntimeTests.cpp)
        target_link_libraries(runtime_tests PRIVATE danmaku_runtime)
        if(DANMAKU_STATIC_QT)
            qt_import_plugins(runtime_tests INCLUDE Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin)
        endif()
        danmaku_compile_options(runtime_tests)
        add_test(NAME runtime_services COMMAND runtime_tests "${CMAKE_SOURCE_DIR}/tests/fixtures/sample.xml")
        set_tests_properties(runtime_services PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
        add_test(NAME runtime_image_services COMMAND runtime_tests "${CMAKE_SOURCE_DIR}/tests/fixtures/sample.xml")
        set_tests_properties(runtime_image_services PROPERTIES TIMEOUT 30
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;DANMAKU_RENDER_BACKEND=image")
        add_test(NAME runtime_text_services COMMAND runtime_tests "${CMAKE_SOURCE_DIR}/tests/fixtures/sample.xml")
        set_tests_properties(runtime_text_services PROPERTIES TIMEOUT 30
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;DANMAKU_RENDER_BACKEND=text")
        add_executable(renderer_tests tests/runtime/RendererTests.cpp)
        target_link_libraries(renderer_tests PRIVATE danmaku_runtime Qt6::Test)
        if(DANMAKU_STATIC_QT)
            qt_import_plugins(renderer_tests INCLUDE Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin)
        endif()
        danmaku_compile_options(renderer_tests)
        add_test(NAME renderer_cache COMMAND renderer_tests)
        set_tests_properties(renderer_cache PROPERTIES TIMEOUT 60
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        add_executable(overlay_toolbar_tests tests/runtime/OverlayToolbarTests.cpp)
        target_link_libraries(overlay_toolbar_tests PRIVATE danmaku_runtime Qt6::Test)
        if(DANMAKU_STATIC_QT)
            qt_import_plugins(overlay_toolbar_tests INCLUDE Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin)
        endif()
        danmaku_compile_options(overlay_toolbar_tests)
        add_test(NAME overlay_toolbar COMMAND overlay_toolbar_tests -o "${CMAKE_BINARY_DIR}/overlay-toolbar-tests.txt,txt")
        set_tests_properties(overlay_toolbar PROPERTIES TIMEOUT 60
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        add_test(NAME application_smoke COMMAND danmaku_app --smoke-test
            --data-dir "${CMAKE_BINARY_DIR}/test-data" --cache-dir "${CMAKE_BINARY_DIR}/test-cache")
        set_tests_properties(application_smoke PROPERTIES TIMEOUT 20
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
        add_test(NAME application_image_smoke COMMAND danmaku_app --smoke-test
            --data-dir "${CMAKE_BINARY_DIR}/test-image-data" --cache-dir "${CMAKE_BINARY_DIR}/test-image-cache")
        set_tests_properties(application_image_smoke PROPERTIES TIMEOUT 20
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;DANMAKU_RENDER_BACKEND=image")
        # Process teardown happens after main() returns, outside the app's log model.
        set_property(TEST application_smoke application_image_smoke APPEND PROPERTY
            ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
        set_property(TEST application_smoke application_image_smoke APPEND PROPERTY
            FAIL_REGULAR_EXPRESSION "Timers cannot be (started|stopped) from another thread")

        # Qt's offscreen plugin uses FreeType instead of the Windows font database.
        # Limit discovery to installed UI fonts. Keep test copies outside bin/ and packages.
        set(test_font_dir "${CMAKE_BINARY_DIR}/test-fonts")
        file(TO_CMAKE_PATH "$ENV{SystemRoot}/Fonts" system_font_dir)
        foreach(font IN ITEMS segoeui.ttf seguisb.ttf segoeuib.ttf Deng.ttf Dengb.ttf NotoSansSC-VF.ttf)
            if(EXISTS "${system_font_dir}/${font}")
                configure_file("${system_font_dir}/${font}" "${test_font_dir}/${font}" COPYONLY)
            endif()
        endforeach()
        if(IS_DIRECTORY "${test_font_dir}")
            get_property(project_tests DIRECTORY PROPERTY TESTS)
            foreach(test IN LISTS project_tests)
                get_property(test_env TEST "${test}" PROPERTY ENVIRONMENT)
                if("QT_QPA_PLATFORM=offscreen" IN_LIST test_env)
                    set_property(TEST "${test}" APPEND PROPERTY ENVIRONMENT "QT_QPA_FONTDIR=${test_font_dir}")
                endif()
            endforeach()
            set_property(TEST application_smoke application_image_smoke APPEND PROPERTY
                FAIL_REGULAR_EXPRESSION "QFontDatabase: Cannot find font directory")
        endif()
    endif()
endif()
if(DANMAKU_BUILD_WINUI_ISLAND_PROBE)
    add_subdirectory(tools/winui-island-probe)
endif()
if(DANMAKU_BUILD_ANITOMY_PROBE)
    add_subdirectory(tools/anitomy-probe)
endif()
if(DANMAKU_BUILD_ACRYLIC_POPUP_PROBE)
    add_subdirectory(tools/acrylic-popup-probe)
endif()
if(BUILD_TESTING)
    add_executable(core_tests tests/core/PlaybackClockTests.cpp)
    target_link_libraries(core_tests PRIVATE danmaku_core)
    danmaku_compile_options(core_tests)
    add_test(NAME playback_clock COMMAND core_tests)
    add_executable(engine_tests tests/core/EngineTests.cpp)
    target_link_libraries(engine_tests PRIVATE danmaku_core)
    danmaku_compile_options(engine_tests)
    add_test(NAME danmaku_engine COMMAND engine_tests)
    add_executable(settings_update_tests tests/core/SettingsUpdateTests.cpp)
    target_link_libraries(settings_update_tests PRIVATE danmaku_core)
    danmaku_compile_options(settings_update_tests)
    add_test(NAME settings_updates COMMAND settings_update_tests)
    add_executable(hidden_playback_tests tests/core/HiddenPlaybackTests.cpp)
    target_link_libraries(hidden_playback_tests PRIVATE danmaku_core)
    danmaku_compile_options(hidden_playback_tests)
    add_test(NAME hidden_playback COMMAND hidden_playback_tests)
endif()
