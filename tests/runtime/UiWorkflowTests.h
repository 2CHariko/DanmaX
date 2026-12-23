#pragma once
#include "../fixtures/PlayerExecutableFixture.h"

#include <QGuiApplication>
#include <QImageReader>
#include "infrastructure/ExternalPlayerDraft.h"
#include <QClipboard>
#include <QScreen>
#include <QCursor>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlExpression>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QTest>
#include <QDir>
#include <QSignalSpy>
#include <QFontDatabase>
#include <QTemporaryDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTcpServer>
#include <QTcpSocket>
#include <QWheelEvent>
#include <QPointingDevice>
#include <QUrlQuery>
#include <QStyleHints>
#include <QInputMethodEvent>
#include <QElapsedTimer>
#include <QSaveFile>
#include <QBuffer>
#include <QScopeGuard>
#include <QProcess>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <cmath>
#include <memory>
#include <vector>
#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include "application/AppController.h"
#include "renderer/DanmakuItem.h"
#include "platform/windows/RecoveryXmlPicker.h"
#include "infrastructure/SettingsStore.h"
#include "infrastructure/LogModel.h"
#include "platform/windows/WindowBackdropController.h"
#include "platform/windows/PlayerProcessIdentity.h"
#include <QWKQuick/qwkquickglobal.h>

class UiWorkflowTests : public QObject {
    Q_OBJECT
private:
    void keepPausedPlayer(AppController& backend, QTimer& heartbeat);
    void checkWheelMargins(QQuickWindow* window, QQuickItem* bar, QObject* flick, QObject* outer = nullptr);
    void opacityDrag(bool realSession);
private slots:
    void independentMatchingWindow();
    void nativeMatchingWindowLayer();
    void realExternalMatchingWindow_data();
    void realExternalMatchingWindow();
    void realEmbeddedFullscreenDraftAndMenus();
    void standaloneMenusControlsAndTaskDialogs();
    void mainShellLayoutAndVectorIcons();
    void componentGallery();
    void navigationMotion();
    void videoTaskMenusAndSourceLifetime();
    void dualWorkspaceNavigationAndRecentPlayback();
    void externalPlayerConfigurationWorkflow();
    void videoDropWorkflow();
    void detailPreparationLifecycle();
    void coverPlaceholderWorkflow();
    void loadingPlaceholderWorkflow();
    void onlineLoadingWorkflow();
    void metadataCacheOfflineWorkflow();
    void homeAnimeSearchWorkflow();
    void opacityDragDuringMediaLossAndRecovery();
    void homePageWorkflow();
    void railScrollingAndEpisodeRanges();
    void toolbarSingleLineTips();
    void debugHudLongTitleLayout();
    void nativeTopmostMaintenance();
    void nativeLayerOrderingWithoutActivation();
    void nativeToolbarMousePolicy();
    void nativePanelAndDialogPolicy();
    void toolbarPlaybackWorkflow();
    void toolbarAutoHideWorkflow();
    void backdropPolicyAndPersistence();
    void backdropSurfaceLifecycle();
    void popupSurfaceAndMotion();
    void popupMaterialAndHitArea();
    void settingsThemePopup();
    void comboSelectedItemPlacement();
    void comboMotionAndKeyboard();
    void comboHoverDoesNotScroll();
    void playbackFlyouts();
    void popupGeometryAndInput();
    void marginWheelCoverageAndLifecycle();
    void nativeWheelMotion();
    void globalScrollLayout();
};
