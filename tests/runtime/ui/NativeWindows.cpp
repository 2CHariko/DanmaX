#include "platform/windows/WindowQueries.h"
#include "../UiWorkflowTests.h"
#include <cstdio>

#if defined(Q_OS_WIN)
namespace {
// Only wait at explicit activation boundaries. A focus change during a click,
// hover, layer adjustment or dialog operation must still fail immediately.
bool waitForNativeForeground(HWND target, const char* stage) {
    QTest::qWait(200);
    if (GetForegroundWindow() == target)
        return true;
    const int timeout = qBound(0, qEnvironmentVariableIntValue("DANMAKU_NATIVE_INPUT_WAIT_MS"), 60000);
    if (!timeout)
        return false;
    std::fprintf(stderr, "Waiting for Windows foreground: %s (%d ms)\n", stage, timeout);
    return QTest::qWaitFor([target] { return GetForegroundWindow() == target; }, timeout);
}
} // namespace
#endif

void UiWorkflowTests::nativeTopmostMaintenance() {
#if defined(Q_OS_WIN)
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString channel = directory.filePath("competitor");
        QProcess competitor;
        competitor.start(QCoreApplication::applicationFilePath(), {"--layer-competitor", channel});
        QVERIFY(competitor.waitForStarted());
        auto cleanup = qScopeGuard([&] { competitor.kill(); competitor.waitForFinished(); });
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(channel + ".ready"), 5000);
        QFile ready(channel + ".ready");
        QVERIFY(ready.open(QIODevice::ReadOnly));
        const auto other = reinterpret_cast<HWND>(quintptr(ready.readAll().toULongLong()));
        QVERIFY(IsWindow(other));
        const auto above = [](HWND upper, HWND lower) {
            for (auto window = GetWindow(lower, GW_HWNDPREV); window; window = GetWindow(window, GW_HWNDPREV))
                if (window == upper) return true;
            return false;
        };
        QWindow overlay, toolbar;
        overlay.setFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput);
        overlay.setGeometry(180, 180, 600, 400);
        toolbar.setFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
        toolbar.setTransientParent(&overlay);
        toolbar.setGeometry(200, 180, 300, 48);
        overlay.show(); toolbar.show();
        const auto overlayHandle = reinterpret_cast<HWND>(overlay.winId());
        const auto toolbarHandle = reinterpret_cast<HWND>(toolbar.winId());
        WindowLayerController layers;
        layers.attach(nullptr, &overlay, &toolbar);
        QVERIFY(layers.reconcile(true, false, true));
        auto* watchdog = layers.findChild<QTimer*>("windowLayerWatchdog");
        auto* events = layers.findChild<QTimer*>("windowLayerEvents");
        QVERIFY(watchdog && events && watchdog->isActive());
        QCOMPARE(watchdog->interval(), 100);
        QTest::qWait(200);
        const auto foreground = GetForegroundWindow();
        QSignalSpy adjustments(&layers, &WindowLayerController::orderAdjusted);
        QTest::qWait(300);
        QCOMPARE(adjustments.count(), 0); // Healthy checks must not issue positioning calls.
        auto command = [&](const QByteArray& value) {
            QSaveFile file(channel + ".command");
            if (!file.open(QIODevice::WriteOnly) || file.write(value) != value.size()) return false;
            return file.commit();
        };
        auto acknowledged = [&](const QByteArray& value) {
            QFile file(channel + ".ack");
            return file.open(QIODevice::ReadOnly) && file.readAll() == value;
        };
        // Prove external SHOW events recover the whole group without waiting
        // for the watchdog, including when WS_EX_TOPMOST never disappeared.
        watchdog->setInterval(5000);
        QElapsedTimer latency;
        latency.start();
        QVERIFY(command("raise-event"));
        QTRY_VERIFY_WITH_TIMEOUT(acknowledged("raise-event"), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(above(overlayHandle, other) && adjustments.count() > 0, 2000);
        const auto eventRecoveryMs = latency.elapsed();
        QVERIFY(above(toolbarHandle, overlayHandle));
        QVERIFY(GetWindowLongPtrW(overlayHandle, GWL_EXSTYLE) & WS_EX_TOPMOST);
        QCOMPARE(GetForegroundWindow(), foreground);

        // Block event delivery to exercise the independent periodic fallback.
        events->blockSignals(true);
        watchdog->setInterval(100);
        adjustments.clear();
        latency.restart();
        QVERIFY(command("raise-watchdog"));
        QTRY_VERIFY_WITH_TIMEOUT(acknowledged("raise-watchdog"), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(above(overlayHandle, other) && adjustments.count() > 0, 2000);
        const auto watchdogRecoveryMs = latency.elapsed();
        QCOMPARE(GetForegroundWindow(), foreground);
        events->blockSignals(false);

        // A reset topmost bit and a damaged internal order also need recovery.
        QVERIFY(SetWindowPos(overlayHandle, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE));
        QTRY_VERIFY(GetWindowLongPtrW(overlayHandle, GWL_EXSTYLE) & WS_EX_TOPMOST);
        QTRY_VERIFY(GetWindowLongPtrW(toolbarHandle, GWL_EXSTYLE) & WS_EX_TOPMOST);
        QTRY_VERIFY(above(toolbarHandle, overlayHandle));

        QVERIFY(layers.reconcile(false, false, true));
        QVERIFY(!watchdog->isActive() && !events->isActive());
        QVERIFY(!(GetWindowLongPtrW(overlayHandle, GWL_EXSTYLE) & WS_EX_TOPMOST));
        QVERIFY(!(GetWindowLongPtrW(toolbarHandle, GWL_EXSTYLE) & WS_EX_TOPMOST));
        adjustments.clear();
        QVERIFY(command("raise-disabled"));
        QTRY_VERIFY_WITH_TIMEOUT(acknowledged("raise-disabled"), 2000);
        QTest::qWait(250);
        QVERIFY(above(other, overlayHandle));
        QCOMPARE(adjustments.count(), 0);

        QVERIFY(layers.reconcile(true, false, true));
        overlay.hide();
        QTRY_VERIFY(!watchdog->isActive());
        overlay.show(); toolbar.show();
        QVERIFY(layers.reconcile(true, false, true));
        QVERIFY(watchdog->isActive());
        layers.attach(nullptr, nullptr, nullptr);
        QVERIFY(!watchdog->isActive() && !events->isActive());
        QCOMPARE(GetForegroundWindow(), foreground);
        const auto output = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/topmost/") +
#if defined(QT_DEBUG)
            "debug";
#else
            "release";
#endif
        QDir().mkpath(output);
        QFile report(output + "/maintenance.json");
        QVERIFY(report.open(QIODevice::WriteOnly));
        QVERIFY(report.write(QJsonDocument(QJsonObject{{"eventRecoveryMs", eventRecoveryMs},
            {"watchdogRecoveryMs", watchdogRecoveryMs}, {"externalProcess", true},
            {"healthyChecksDoNotRaise", true}, {"foregroundPreserved", true},
            {"watchdogIntervalMs", 100}, {"activeDanmakuCount", 0},
            {"scene", "Native window ordering only; no text or danmaku rendering"},
            {"logicalScreenWidth", overlay.screen()->size().width()},
            {"logicalScreenHeight", overlay.screen()->size().height()},
            {"devicePixelRatio", overlay.devicePixelRatio()}, {"refreshRateHz", overlay.screen()->refreshRate()},
            {"disabledAndDetachedStopMaintenance", true}}).toJson()) > 0);
#endif
    }

void UiWorkflowTests::nativeLayerOrderingWithoutActivation() {
#if defined(Q_OS_WIN)
        QQuickWindow panel, overlay, toolbar;
        panel.setFlags(Qt::Window | Qt::WindowDoesNotAcceptFocus);
        panel.setGeometry(180, 180, 600, 400);
        panel.setColor(QColor("#303030"));
        overlay.setFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput);
        overlay.setGeometry(panel.screen()->geometry());
        overlay.setColor(Qt::transparent);
        toolbar.setFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
        toolbar.setGeometry(400, 0, 300, 48);
        toolbar.setColor(QColor("#404040"));
        overlay.setTransientParent(nullptr);
        toolbar.setTransientParent(&overlay);
        panel.show(); overlay.show(); toolbar.show();
        QTest::qWait(100);
        const auto foreground = GetForegroundWindow();
        const auto above = [](HWND upper, HWND lower) {
            for (auto current = GetWindow(lower, GW_HWNDPREV); current; current = GetWindow(current, GW_HWNDPREV))
                if (current == upper) return true;
            return false;
        };
        WindowLayerController layers;
        layers.attach(&panel, &overlay, &toolbar);
        const auto panelHandle = reinterpret_cast<HWND>(panel.winId());
        const auto overlayHandle = reinterpret_cast<HWND>(overlay.winId());
        for (int strategy = 0; strategy < 2; ++strategy) {
            overlay.setFlag(Qt::WindowStaysOnTopHint, strategy > 0);
            toolbar.setFlag(Qt::WindowStaysOnTopHint, strategy > 0);
            toolbar.show();
            QVERIFY(layers.reconcile(strategy, true, true, true));
            QVERIFY(above(reinterpret_cast<HWND>(toolbar.winId()), panelHandle));
            QVERIFY(above(panelHandle, overlayHandle));
            QCOMPARE(bool(GetWindowLongPtrW(panelHandle, GWL_EXSTYLE) & WS_EX_TOPMOST), strategy > 0);
            QCOMPARE(bool(GetWindowLongPtrW(overlayHandle, GWL_EXSTYLE) & WS_EX_TOPMOST), strategy > 0);
            QVERIFY(!panel.flags().testFlag(Qt::WindowStaysOnTopHint));
            QCOMPARE(GetForegroundWindow(), foreground);
            if (strategy == 1) {
                QSignalSpy adjustments(&layers, &WindowLayerController::orderAdjusted);
                toolbar.hide();
                QVERIFY(layers.reconcile(true, true, true));
                QCOMPARE(adjustments.count(), 0); // Hiding a control must not re-raise the overlay or panel.
                QVERIFY(above(panelHandle, overlayHandle));
                const auto refresh = connect(&layers, &WindowLayerController::invalidated, &layers,
                    [&] { layers.reconcile(true, true, true); });
                toolbar.show();
                QTRY_VERIFY(above(reinterpret_cast<HWND>(toolbar.winId()), panelHandle));
                QVERIFY(above(panelHandle, overlayHandle));
                disconnect(refresh);
            }
            QVERIFY(layers.reconcile(strategy, false, true, true));
            QVERIFY(!(GetWindowLongPtrW(panelHandle, GWL_EXSTYLE) & WS_EX_TOPMOST));
        }
        WNDCLASSW probeClass{};
        probeClass.lpfnWndProc = DefWindowProcW;
        probeClass.hInstance = GetModuleHandleW(nullptr);
        probeClass.lpszClassName = L"DanmaXLayerNoActivateProbe";
        QVERIFY(RegisterClassW(&probeClass) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS);
        struct NativeOwner {
            HWND window;
            ~NativeOwner() { if (IsWindow(window)) DestroyWindow(window); }
        } dialog{CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, probeClass.lpszClassName, L"Layer owner probe",
            WS_POPUP | WS_CAPTION, 240, 240, 300, 140, panelHandle, nullptr, probeClass.hInstance, nullptr)};
        QVERIFY(dialog.window);
        ShowWindow(dialog.window, SW_SHOWNOACTIVATE);
        NativeOwner nested{CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, probeClass.lpszClassName, L"Layer nested probe",
            WS_POPUP | WS_CAPTION, 280, 280, 240, 100, dialog.window, nullptr, probeClass.hInstance, nullptr)};
        QVERIFY(nested.window);
        ShowWindow(nested.window, SW_SHOWNOACTIVATE);
        QVERIFY(layers.reconcile(1, true, true, true));
        QVERIFY(above(nested.window, dialog.window));
        QVERIFY(above(dialog.window, panelHandle));
        QVERIFY(above(dialog.window, reinterpret_cast<HWND>(toolbar.winId())));
        QVERIFY(above(reinterpret_cast<HWND>(toolbar.winId()), panelHandle));
        QVERIFY(above(panelHandle, overlayHandle));
        QCOMPARE(GetForegroundWindow(), foreground);
        QVERIFY(layers.reconcile(1, false, false));
        QVERIFY(!(GetWindowLongPtrW(panelHandle, GWL_EXSTYLE) & WS_EX_TOPMOST));
        QVERIFY(!(GetWindowLongPtrW(dialog.window, GWL_EXSTYLE) & WS_EX_TOPMOST));
        QVERIFY(!(GetWindowLongPtrW(nested.window, GWL_EXSTYLE) & WS_EX_TOPMOST));
        DestroyWindow(nested.window);
        DestroyWindow(dialog.window);
        QVERIFY(layers.reconcile(1, true, true));
        panel.destroy();
        panel.create(); panel.show();
        QVERIFY(layers.reconcile(1, true, true));
        const auto recreated = reinterpret_cast<HWND>(panel.winId());
        QVERIFY(GetWindowLongPtrW(recreated, GWL_EXSTYLE) & WS_EX_TOPMOST);
        QVERIFY(above(recreated, overlayHandle));
        layers.attach(nullptr, nullptr, nullptr);
        QVERIFY(!(GetWindowLongPtrW(recreated, GWL_EXSTYLE) & WS_EX_TOPMOST));
        QCOMPARE(GetForegroundWindow(), foreground);
#if defined(QT_DEBUG)
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/panel-layer/debug");
#else
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/panel-layer/release");
#endif
        QDir().mkpath(evidence);
        QFile report(evidence + "/native-order.json");
        QVERIFY(report.open(QIODevice::WriteOnly));
        const QJsonObject result{{"strategies", 2}, {"nestedOwners", true}, {"surfaceRecreated", true},
            {"baselineRestored", true}, {"foregroundPreserved", true}, {"foregroundPolicySimulated", true},
            {"toolbarAbovePanel", true}, {"dialogsAboveToolbar", true}};
        QVERIFY(report.write(QJsonDocument(result).toJson()) > 0);
#endif
    }

void UiWorkflowTests::nativeToolbarMousePolicy() {
#if defined(Q_OS_WIN)
        QTemporaryDir directory;
        AppController backend(directory.path(), nullptr, {}, directory.path());
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* panel = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(panel);
        auto* overlay = panel->findChild<QQuickWindow*>("danmakuOverlay");
        auto* toolbar = panel->findChild<QQuickWindow*>("danmakuToolbarWindow");
        QVERIFY(overlay && toolbar);
        panel->showMinimized();
        QQuickWindow player;
        player.setTitle(QStringLiteral("DanmaX 鼠标交互测试"));
        player.setFlags(Qt::Window | Qt::FramelessWindowHint);
        player.setGeometry(overlay->geometry());
        player.setColor(QColor("#303030"));
        player.show();
        player.requestActivate();
        const auto playerHandle = reinterpret_cast<HWND>(player.winId());
        if (!waitForNativeForeground(playerHandle, "mouse fixture"))
            QSKIP("Windows foreground was not granted to the input fixture; no global mouse input was injected.");
        QCOMPARE(GetFocus(), playerHandle);
        struct CursorRestore { QPoint point; ~CursorRestore() { QCursor::setPos(point); } } restore{QCursor::pos()};
        struct PressCounter final : QObject {
            int presses{};
            bool eventFilter(QObject*, QEvent* event) override {
                if (event->type() == QEvent::MouseButtonPress) ++presses;
                return false;
            }
        } counter;
        player.installEventFilter(&counter);
        const QPoint throughPoint(overlay->x() + 10, overlay->y() + 100);
        QCursor::setPos(throughPoint);
        backend.beginDemo(50);
        QTRY_VERIFY(overlay->isExposed());
        QVERIFY(!toolbar->isVisible());
        const auto api = overlay->rendererInterface()->graphicsApi();
        if (qEnvironmentVariable("QT_QUICK_BACKEND") == "software")
            QCOMPARE(api, QSGRendererInterface::Software);
        else if (qEnvironmentVariable("QSG_RHI_BACKEND") == "d3d11")
            QCOMPARE(api, QSGRendererInterface::Direct3D11);
        const auto overlayHandle = reinterpret_cast<HWND>(overlay->winId());
        QVERIFY(GetWindowLongPtrW(overlayHandle, GWL_EXSTYLE) & WS_EX_TRANSPARENT);
        QVERIFY(GetWindowLongPtrW(overlayHandle, GWL_EXSTYLE) & WS_EX_NOACTIVATE);
        RECT bounds{};
        POINT cursor{};
        QVERIFY(GetWindowRect(overlayHandle, &bounds) && GetCursorPos(&cursor));
        QVERIFY(PtInRect(&bounds, cursor));
        const auto safeTarget = [](HWND foreground, HWND target, QPoint expected) {
            POINT point{};
            return GetForegroundWindow() == foreground && GetCursorPos(&point)
                && (QCursor::pos() - expected).manhattanLength() <= 1
                && WindowFromPoint(point) == target && QGuiApplication::mouseButtons() == Qt::NoButton
                && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000);
        };
        if (!safeTarget(playerHandle, playerHandle, throughPoint))
            QSKIP("The desktop input fixture is occluded; no global mouse input was injected.");
        INPUT inputs[2]{};
        inputs[0].type = inputs[1].type = INPUT_MOUSE;
        inputs[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
        inputs[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
        QCOMPARE(SendInput(2, inputs, sizeof(INPUT)), UINT(2));
        QTRY_COMPARE(counter.presses, 1);
        QCOMPARE(GetForegroundWindow(), playerHandle);
        QCOMPARE(GetFocus(), playerHandle);
        auto* pointer = qobject_cast<ToolbarPointerMonitor*>(backend.toolbarPointer());
        QVERIFY(pointer);
        QTRY_VERIFY(pointer->activationRect().width() > 80);
        // Exercise the widened band through QCursor, beyond the old central 80px.
        for (const bool right : {false, true}) {
            const auto band = pointer->activationRect();
            QCursor::setPos(right ? band.right() - 2 : band.left() + 2, band.top() + 2);
            QTRY_COMPARE(toolbar->property("phase").toString(), QString("shown"));
            QCOMPARE(GetForegroundWindow(), playerHandle);
            QCOMPARE(GetFocus(), playerHandle);
            if (!right) {
                QCursor::setPos(throughPoint);
                QTRY_COMPARE(toolbar->property("phase").toString(), QString("hidden"));
            }
        }
        const auto toolbarHandle = reinterpret_cast<HWND>(toolbar->winId());
        QVERIFY(GetWindowLongPtrW(toolbarHandle, GWL_EXSTYLE) & WS_EX_NOACTIVATE);
        auto* button = toolbar->findChild<QQuickItem*>("toolbarOpacityButton");
        auto* popup = toolbar->findChild<QQuickItem*>("toolbarOpacityPopup");
        QVERIFY(button && popup);
        const auto center = [toolbar](QQuickItem* item) {
            return toolbar->mapToGlobal(item->mapToScene(item->boundingRect().center()).toPoint());
        };
        const auto buttonPoint = center(button);
        QCursor::setPos(buttonPoint);
        QTest::qWait(80);
        if (!safeTarget(playerHandle, toolbarHandle, buttonPoint))
            QSKIP("The toolbar input fixture is occluded; no toolbar mouse input was injected.");
        QCOMPARE(SendInput(2, inputs, sizeof(INPUT)), UINT(2));
        QTRY_VERIFY(popup->isVisible());
        QCOMPARE(GetForegroundWindow(), playerHandle);
        QCOMPARE(GetFocus(), playerHandle);
        // New transport buttons use the same non-activating native host.
        auto* play = toolbar->findChild<QQuickItem*>("toolbarPlaybackButton");
        auto* exit = toolbar->findChild<QQuickItem*>("toolbarExitButton");
        QVERIFY(play && exit);
        auto expectedForeground = playerHandle;
        for (auto* control : {play, exit}) {
            const auto controlPoint = center(control);
            QCursor::setPos(controlPoint);
            QTest::qWait(80);
            if (!safeTarget(expectedForeground, toolbarHandle, controlPoint))
                QSKIP("The transport button is occluded; no global mouse input was injected.");
            QCOMPARE(SendInput(2, inputs, sizeof(INPUT)), UINT(2));
            if (control == play) QTRY_VERIFY(!backend.playing());
            else QTRY_VERIFY(!backend.running());
            QCOMPARE(GetForegroundWindow(), expectedForeground);
            QCOMPARE(GetFocus(), expectedForeground);
            if (control == play) {
                toolbar->findChild<QQuickItem*>("danmakuToolbar")->setProperty("pinned", true);
                panel->showNormal();
                panel->requestActivate();
                expectedForeground = reinterpret_cast<HWND>(panel->winId());
                SetForegroundWindow(expectedForeground);
                if (!waitForNativeForeground(expectedForeground, "panel with toolbar"))
                    QSKIP("Windows did not grant the panel foreground; coexistence mouse check not exercised.");
                QCOMPARE(GetFocus(), expectedForeground);
                QVERIFY(toolbar->isVisible());
                // The same physical click resumes while the panel stays foreground.
                const auto playPoint = center(play);
                QCursor::setPos(playPoint);
                QTest::qWait(80);
                if (!safeTarget(expectedForeground, toolbarHandle, playPoint))
                    QSKIP("Panel or toolbar lost the expected mouse target; no resume click was injected.");
                QCOMPARE(SendInput(2, inputs, sizeof(INPUT)), UINT(2));
                QTRY_VERIFY(backend.playing());
                QCOMPARE(GetForegroundWindow(), expectedForeground);
                QCOMPARE(GetFocus(), expectedForeground);
                backend.showMainWindow();
                QTest::qWait(100);
                POINT point{};
                QVERIFY(GetCursorPos(&point));
                QCOMPARE(WindowFromPoint(point), reinterpret_cast<HWND>(toolbar->winId()));
                QCOMPARE(GetForegroundWindow(), expectedForeground);
                QCOMPARE(GetFocus(), expectedForeground);
            }
        }
        QCOMPARE(backend.total(), 50);
        QCOMPARE(counter.presses, 1); // Toolbar clicks must never reach the underlying window.
        QTRY_VERIFY(GetCapture() == nullptr);
#endif
    }

void UiWorkflowTests::nativePanelAndDialogPolicy() {
#if defined(Q_OS_WIN)
        QTemporaryDir directory;
        AppController backend(directory.path(), nullptr, {}, directory.path());
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* panel = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(panel);
        auto* overlay = panel->findChild<QQuickWindow*>("danmakuOverlay");
        auto* toolbar = panel->findChild<QQuickWindow*>("danmakuToolbarWindow");
        QVERIFY(panel && overlay && toolbar);
        QVERIFY(!overlay->transientParent());
        QCOMPARE(toolbar->transientParent(), overlay);
        panel->show();
        panel->requestActivate();
        const auto owner = reinterpret_cast<HWND>(panel->winId());
        if (!waitForNativeForeground(owner, "initial panel"))
            QSKIP("Windows foreground was not granted to the test panel; native owner policy needs an available desktop.");
        QTRY_VERIFY(panel->isActive());
        QCOMPARE(GetFocus(), owner);
        backend.beginDemo(50);
        QTRY_VERIFY(overlay->isExposed());
        QVERIFY(backend.toolbarPresentationAllowed());
        auto* bar = toolbar->findChild<QQuickItem*>("danmakuToolbar");
        QVERIFY(bar);
        bar->setProperty("pinned", true);
        QTRY_COMPARE(toolbar->property("phase").toString(), QString("shown"));
        const auto nativeOverlay = reinterpret_cast<HWND>(overlay->winId());
        const auto above = [](HWND upper, HWND lower) {
            for (auto current = GetWindow(lower, GW_HWNDPREV); current; current = GetWindow(current, GW_HWNDPREV))
                if (current == upper) return true;
            return false;
        };
        auto* settings = qobject_cast<SettingsStore*>(backend.settings());
        for (int strategy = 0; strategy < 2; ++strategy) {
            QVERIFY(settings->setValue("onTop", strategy));
            QTest::qWait(1100);
            QVERIFY(above(owner, nativeOverlay));
            QVERIFY(above(reinterpret_cast<HWND>(toolbar->winId()), owner));
            QCOMPARE(bool(GetWindowLongPtrW(owner, GWL_EXSTYLE) & WS_EX_TOPMOST), strategy > 0);
            QCOMPARE(bool(GetWindowLongPtrW(nativeOverlay, GWL_EXSTYLE) & WS_EX_TOPMOST), strategy > 0);
            QVERIFY(!panel->flags().testFlag(Qt::WindowStaysOnTopHint));
            QCOMPARE(GetForegroundWindow(), owner);
            QCOMPARE(GetFocus(), owner);
        }
        panel->showMaximized();
        QTest::qWait(200);
        QVERIFY(toolbar->isVisible());
        QVERIFY(above(reinterpret_cast<HWND>(toolbar->winId()), owner));
        QCOMPARE(GetForegroundWindow(), owner);
        QCOMPARE(GetFocus(), owner);
        panel->showNormal();

        WNDCLASSW probeClass{};
        probeClass.lpfnWndProc = DefWindowProcW;
        probeClass.hInstance = GetModuleHandleW(nullptr);
        probeClass.lpszClassName = L"DanmaXToolbarOwnerProbe";
        QVERIFY(RegisterClassW(&probeClass) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS);
        struct NativeDialog {
            HWND handle;
            ~NativeDialog() { if (handle) DestroyWindow(handle); }
        } dialog{CreateWindowExW(WS_EX_TOOLWINDOW, probeClass.lpszClassName, L"Toolbar policy native owner probe",
                               WS_POPUP | WS_CAPTION | WS_VISIBLE, 200, 200, 320, 160, owner, nullptr,
                               probeClass.hInstance, nullptr)};
        QVERIFY(dialog.handle);
        SetForegroundWindow(dialog.handle);
        QTRY_VERIFY(GetForegroundWindow() == dialog.handle);
        QVERIFY(WindowQueries::windowOrOwnerForeground(panel->winId()));
        QTest::qWait(100);
        QVERIFY(backend.overlayVisible());
        QVERIFY(toolbar->isVisible());
        QVERIFY(above(dialog.handle, reinterpret_cast<HWND>(toolbar->winId())));
        QVERIFY(above(dialog.handle, owner));
        QVERIFY(above(owner, nativeOverlay));
        auto* tip = toolbar->findChild<QObject*>("toolbarPinTooltip");
        QVERIFY(tip);
        tip->setProperty("delay", 0);
        tip->setProperty("trigger", true);
        QTRY_VERIFY(tip->property("opened").toBool());
        auto* tipContent = qobject_cast<QQuickItem*>(tip->property("contentItem").value<QObject*>());
        QVERIFY(tipContent && tipContent->window());
        QTRY_VERIFY(above(dialog.handle, reinterpret_cast<HWND>(tipContent->window()->winId())));
        QCOMPARE(GetForegroundWindow(), dialog.handle);
        QCOMPARE(GetFocus(), dialog.handle);
        tip->setProperty("trigger", false);
        NativeDialog nested{CreateWindowExW(WS_EX_TOOLWINDOW, probeClass.lpszClassName, L"Nested owner probe",
            WS_POPUP | WS_CAPTION | WS_VISIBLE, 240, 240, 280, 120, dialog.handle, nullptr,
            probeClass.hInstance, nullptr)};
        QVERIFY(nested.handle);
        SetForegroundWindow(nested.handle);
        QTRY_VERIFY(GetForegroundWindow() == nested.handle);
        QTest::qWait(1100);
        QVERIFY(WindowQueries::windowOrOwnerForeground(panel->winId()));
        QCOMPARE(GetForegroundWindow(), nested.handle);
        QCOMPARE(GetFocus(), nested.handle);
        QVERIFY(above(nested.handle, dialog.handle));
        QVERIFY(above(dialog.handle, reinterpret_cast<HWND>(toolbar->winId())));
        QVERIFY(above(dialog.handle, owner));
        QVERIFY(above(owner, nativeOverlay));
        ShowWindow(nested.handle, SW_HIDE);
        ShowWindow(dialog.handle, SW_HIDE);
        panel->showMinimized();
        QTRY_VERIFY(backend.overlayVisible());
        QTRY_VERIFY(backend.position() > 0);
        QTRY_VERIFY(!(GetWindowLongPtrW(owner, GWL_EXSTYLE) & WS_EX_TOPMOST));
        QVERIFY(GetWindowLongPtrW(nativeOverlay, GWL_EXSTYLE) & WS_EX_TRANSPARENT);
        QVERIFY(GetWindowLongPtrW(nativeOverlay, GWL_EXSTYLE) & WS_EX_NOACTIVATE);
        QVERIFY(!GetWindow(nativeOverlay, GW_OWNER));
        panel->showNormal();
        panel->requestActivate();
        SetForegroundWindow(owner);
        if (!waitForNativeForeground(owner, "restored panel"))
            QSKIP("Windows did not regrant the panel foreground after minimization; restored panel check not exercised.");
        QTRY_VERIFY(panel->isActive());
        QCOMPARE(GetFocus(), owner);
        QTRY_VERIFY(GetWindowLongPtrW(owner, GWL_EXSTYLE) & WS_EX_TOPMOST);
#if defined(QT_DEBUG)
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/panel-layer/debug");
#else
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/panel-layer/release");
#endif
        QDir().mkpath(evidence);
        QVERIFY(panel->grabWindow().save(evidence + "/panel.png"));
        QVERIFY(overlay->grabWindow().save(evidence + "/overlay.png"));
        backend.writeReport(evidence + "/context.json");
        backend.stop();
        QVERIFY(!(GetWindowLongPtrW(owner, GWL_EXSTYLE) & WS_EX_TOPMOST));
#endif
    }
