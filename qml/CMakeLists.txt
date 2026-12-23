qt_add_executable(danmaku_app WIN32 ../src/app/main.cpp)
set_target_properties(danmaku_app PROPERTIES OUTPUT_NAME DanmaX)
danmax_attach_icon(danmaku_app)
target_include_directories(danmaku_app PRIVATE "${CMAKE_BINARY_DIR}/generated")
if(DANMAKU_STATIC_QT)
    # Keep the version-specific cache workaround out of the application API
    # and the shared Qt build. Re-evaluate it on every Qt upgrade.
    find_package(Qt6QuickPrivate 6.11.0 EXACT REQUIRED CONFIG
        PATHS "${danmaku_qt_directory}/lib/cmake/Qt6QuickPrivate" NO_DEFAULT_PATH)
    add_library(danmax_quick_shutdown OBJECT ../src/app/StaticQuickShutdown.cpp)
    target_link_libraries(danmax_quick_shutdown PRIVATE Qt6::QuickPrivate)
    target_sources(danmaku_app PRIVATE $<TARGET_OBJECTS:danmax_quick_shutdown>)
    target_compile_definitions(danmaku_app PRIVATE DANMAKU_STATIC_PORTABLE)
    qt_import_plugins(danmaku_app INCLUDE Qt6::QWindowsIntegrationPlugin Qt6::QOffscreenIntegrationPlugin Qt6::QSchannelBackendPlugin Qt6::QSvgPlugin Qt6::QSvgIconPlugin)
    qt_import_plugins(danmaku_app EXCLUDE_BY_TYPE generic networkinformation)
    target_link_options(danmaku_app PRIVATE "/MAP:${CMAKE_CURRENT_BINARY_DIR}/danmaku_app.map")
endif()
set_source_files_properties(theme/Ui.qml i18n/I18n.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set(danmax_qml_files
    Main.qml
    controls/cards/ActionCard.qml
    controls/cards/CardSurface.qml
    controls/cards/Disclosure.qml
    controls/cards/SettingsRow.qml
    controls/cards/SettingsSection.qml
    controls/feedback/ContentReveal.qml
    controls/feedback/CoverPlaceholder.qml
    controls/feedback/InfoBarSurface.qml
    controls/feedback/LoadingPlaceholder.qml
    controls/icons/FluentIcon.qml
    controls/layout/PageFrame.qml
    controls/popups/AppComboBox.qml
    controls/popups/AppDialog.qml
    controls/popups/AppFlyout.qml
    controls/popups/AppMenu.qml
    controls/popups/AppMenuHeader.qml
    controls/popups/AppMenuItem.qml
    controls/popups/AppMenuSeparator.qml
    controls/popups/PopupMaterial.qml
    controls/popups/PopupMotion.qml
    controls/popups/PopupOption.qml
    controls/popups/PopupShadow.qml
    controls/popups/PopupSurface.qml
    controls/scrolling/AppScrollBar.qml
    controls/scrolling/ScrollBarChrome.qml
    controls/scrolling/WheelMotion.qml
    features/anime/AnimeCard.qml
    features/anime/AnimeDetailDialog.qml
    features/anime/AnimeDetailHeader.qml
    features/anime/AnimeDetailTags.qml
    features/anime/AnimeEpisodeSection.qml
    features/anime/AnimeRail.qml
    features/anime/AnimeSearchField.qml
    features/anime/AnimeSearchPane.qml
    features/anime/CachedCoverImage.qml
    features/anime/HeroBanner.qml
    features/danmaku/CachedDanmakuDialog.qml
    features/danmaku/CachedDanmakuPane.qml
    features/danmaku/DanmakuSearchDialog.qml
    features/danmaku/MatchingRecoveryDialog.qml
    features/danmaku/MatchingRecoveryPane.qml
    features/danmaku/OnlineDanmakuPane.qml
    features/playback/NowPlayingActions.qml
    features/playback/NowPlayingBar.qml
    features/playback/NowPlayingSeekRow.qml
    features/playback/NowPlayingTransport.qml
    features/playback/PlaybackFileDialogs.qml
    features/playback/VideoDropOverlay.qml
    features/playback/VideoOpenPane.qml
    features/players/ExternalPlayerCard.qml
    features/players/ExternalPlayerDialog.qml
    features/players/ExternalPlayerPane.qml
    features/settings/DanmakuServerEditor.qml
    features/settings/DanmakuServerSection.qml
    features/settings/FontSelector.qml
    features/toolbar/DanmakuToolbar.qml
    features/toolbar/ToolbarActions.qml
    features/toolbar/ToolbarOpacityPopup.qml
    features/toolbar/ToolbarSeekPopup.qml
    i18n/I18n.qml
    pages/AboutPage.qml
    pages/HomePage.qml
    pages/LogsPage.qml
    pages/MediaLibraryPage.qml
    pages/PlayerPage.qml
    pages/SettingsPage.qml
    shell/AppErrorBanner.qml
    shell/MainPageStack.qml
    shell/NavigationIndicator.qml
    shell/NavigationPane.qml
    shell/ShellDialogs.qml
    shell/WindowCaptionButtons.qml
    theme/FluentPalette.qml
    theme/LayoutMetrics.qml
    theme/MotionSettings.qml
    theme/PopupStyle.qml
    theme/ScrollStyle.qml
    theme/Ui.qml
    windows/MatchingRecoveryWindow.qml
    windows/OverlayWindow.qml
    windows/ToolbarWindow.qml
)
set(danmax_qml_files "${danmax_qml_files}" PARENT_SCOPE)
qt_add_qml_module(danmaku_app URI DanmaX VERSION 1.0 QML_FILES ${danmax_qml_files})
target_link_libraries(danmaku_app PRIVATE danmaku_runtime Qt6::Quick Qt6::QuickControls2 QWindowKit::Quick)
danmaku_compile_options(danmaku_app)
