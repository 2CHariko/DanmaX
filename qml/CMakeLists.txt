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
qt_add_qml_module(danmaku_app URI DanmaX VERSION 1.0
    QML_FILES Main.qml OverlayWindow.qml ToolbarWindow.qml theme/Ui.qml i18n/I18n.qml
    components/ScrollBarChrome.qml components/WheelMotion.qml
    components/PopupShadow.qml components/PopupMaterial.qml components/PopupOption.qml components/AppDialog.qml
    components/AppMenuItem.qml components/AppMenuHeader.qml components/AppMenuSeparator.qml
    components/PageFrame.qml components/Disclosure.qml components/AppScrollBar.qml components/VideoOpenPane.qml components/VideoDropOverlay.qml components/ExternalPlayerPane.qml components/ExternalPlayerDialog.qml components/ExternalPlayerCard.qml
    components/NowPlayingBar.qml components/NowPlayingSeekRow.qml components/NowPlayingTransport.qml components/NowPlayingActions.qml components/CachedDanmakuDialog.qml components/PlaybackFileDialogs.qml components/DanmakuSearchDialog.qml components/FluentIcon.qml
    components/LoadingPlaceholder.qml components/ContentReveal.qml components/CoverPlaceholder.qml
    components/AppComboBox.qml components/AppMenu.qml components/AppFlyout.qml components/PopupMotion.qml components/PopupSurface.qml components/AnimeSearchPane.qml components/AnimeSearchField.qml
    components/DanmakuServerSection.qml components/DanmakuServerEditor.qml components/SettingsSection.qml components/SettingsRow.qml components/NavigationPane.qml components/NavigationIndicator.qml components/FontSelector.qml
    components/ActionCard.qml components/WindowCaptionButtons.qml components/DanmakuToolbar.qml components/ToolbarActions.qml
    components/ToolbarOpacityPopup.qml components/ToolbarSeekPopup.qml
    components/OnlineDanmakuPane.qml components/CachedDanmakuPane.qml components/MatchingRecoveryDialog.qml
    components/MatchingRecoveryPane.qml components/MatchingRecoveryWindow.qml
    components/AnimeCard.qml components/HeroBanner.qml components/AnimeRail.qml components/AnimeDetailDialog.qml components/AnimeEpisodeSection.qml
    components/AnimeDetailHeader.qml components/AnimeDetailTags.qml components/CachedCoverImage.qml
    pages/HomePage.qml pages/MainPageStack.qml pages/PlayerPage.qml pages/MediaLibraryPage.qml pages/LogsPage.qml pages/SettingsPage.qml pages/AboutPage.qml)
target_link_libraries(danmaku_app PRIVATE danmaku_runtime Qt6::Quick Qt6::QuickControls2 QWindowKit::Quick)
danmaku_compile_options(danmaku_app)
