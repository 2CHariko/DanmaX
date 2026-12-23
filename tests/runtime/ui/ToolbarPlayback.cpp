#include "../UiWorkflowTests.h"

void UiWorkflowTests::toolbarPlaybackWorkflow() {
        QTemporaryDir directory;
        QPoint cursor;
        bool panelOperating = false;
        AppController backend(directory.path(), nullptr, {}, directory.path(),
                              [&](QWindow*) { return panelOperating; }, [&] { return cursor; });
        QObject::disconnect(backend.findChild<MediaMonitor*>(), nullptr, &backend, nullptr);
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        QQmlComponent overlayComponent(&engine, QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/windows/OverlayWindow.qml")));
        QVERIFY2(overlayComponent.isReady(), qPrintable(overlayComponent.errorString()));
        std::unique_ptr<QObject> overlayObject(overlayComponent.createWithInitialProperties({{"backend", QVariant::fromValue(&backend)}}));
        auto* overlay = qobject_cast<QQuickWindow*>(overlayObject.get());
        QVERIFY(overlay);
        auto* renderer = qobject_cast<DanmakuItem*>(overlay->property("renderer").value<QObject*>());
        QQmlComponent toolbarComponent(&engine, QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/windows/ToolbarWindow.qml")));
        QVERIFY2(toolbarComponent.isReady(), qPrintable(toolbarComponent.errorString()));
        std::unique_ptr<QObject> toolbarObject(toolbarComponent.createWithInitialProperties(
            {{"backend", QVariant::fromValue(&backend)}, {"overlayWindow", QVariant::fromValue(overlayObject.get())}}));
        auto* toolbar = qobject_cast<QQuickWindow*>(toolbarObject.get());
        QVERIFY(toolbar && renderer);
        QWindow panel;
        panel.show();
        backend.attach(renderer, overlay, toolbar, &panel);
        connect(&backend, &AppController::stateChanged, overlay,
                [&] { overlay->setVisible(backend.overlayVisible()); });
        auto find = [&](const char* name) { return toolbar->findChild<QQuickItem*>(name); };
        auto* bar = find("danmakuToolbar");
        auto* play = find("toolbarPlaybackButton");
        auto* exit = find("toolbarExitButton");
        auto* time = find("toolbarTimeButton");
        auto* seekPopup = find("toolbarSeekPopup");
        auto* seek = find("toolbarSeekSlider");
        auto* opacity = find("toolbarOpacityButton");
        auto* opacityPopup = find("toolbarOpacityPopup");
        QVERIFY(bar && play && exit && time && seekPopup && seek && opacity && opacityPopup);
        auto point = [](QQuickItem* item, double fraction = 0.5) {
            return item->mapToScene(QPointF(item->width() * fraction, item->height() / 2)).toPoint();
        };
        auto click = [&](QQuickItem* item) {
            cursor = toolbar->mapToGlobal(point(item));
            QTest::mouseClick(toolbar, Qt::LeftButton, Qt::NoModifier, point(item));
        };
        QSignalSpy loaded(&backend, &AppController::loadCompleted);
        backend.loadFile(QStringLiteral(DANMAKU_SOURCE_DIR "/tests/fixtures/sample.xml"));
        QTRY_COMPARE(loaded.count(), 1);
        backend.setManualMode(true);
        backend.start(true);
        bar->setProperty("pinned", true);
        QTRY_COMPARE(toolbar->property("phase").toString(), QString("shown"));
        const int initialActivationWidth = backend.toolbarPointer()->property("activationWidth").toInt();
        QCOMPARE(initialActivationWidth, qRound(bar->property("activationWidth").toDouble()));
        QVERIFY(play->isVisible());
        click(play);
        QVERIFY(!backend.playing());
        backend.seek(20);
        click(find("toolbarSeekForwardButton"));
        QCOMPARE(backend.position(), 25.0);
        click(find("toolbarSeekBackButton"));
        QCOMPARE(backend.position(), 20.0);
        click(time);
        QTRY_VERIFY(seekPopup->isVisible());
        QCOMPARE(backend.toolbarPointer()->property("activationWidth").toInt(), initialActivationWidth);
        QVERIFY(!opacityPopup->isVisible());
        QTest::mousePress(toolbar, Qt::LeftButton, Qt::NoModifier, point(seek, 0.3));
        QTest::mouseMove(toolbar, point(seek, 0.7));
        QTRY_VERIFY(seek->property("pressed").toBool());
        QVERIFY(seek->property("pendingSeek").toBool());
        QCOMPARE(backend.position(), 20.0);
        bar->setProperty("pinned", false);
        cursor = overlay->geometry().center();
        QTest::qWait(1100);
        QVERIFY(toolbar->isVisible());
        const double target = seek->property("value").toDouble();
        QTest::mouseRelease(toolbar, Qt::LeftButton, Qt::NoModifier, point(seek, 0.7));
        QCOMPARE(backend.position(), target);
        QVERIFY(!backend.playing());
        bar->setProperty("pinned", true);
        click(opacity);
        QVERIFY(opacityPopup->isVisible());
        QCOMPARE(backend.toolbarPointer()->property("activationWidth").toInt(), initialActivationWidth);
        QVERIFY(!seekPopup->isVisible());
        click(time);
        QVERIFY(seekPopup->isVisible());
        QVERIFY(!opacityPopup->isVisible());
        const double beforeCancel = backend.position();
        QTest::mousePress(toolbar, Qt::LeftButton, Qt::NoModifier, point(seek, 0.2));
        QTest::mouseMove(toolbar, point(seek, 0.4));
        QTRY_VERIFY(seek->property("pressed").toBool());
        panelOperating = true;
        QTest::qWait(100);
        QVERIFY(backend.toolbarPresentationAllowed());
        QVERIFY(toolbar->isVisible());
        QVERIFY(seekPopup->isVisible());
        QVERIFY(seek->property("pendingSeek").toBool());
        // Only revoking presentation cancels a preview, not activating the panel.
        overlay->hide();
        QTRY_VERIFY(!toolbar->isVisible());
        QVERIFY(!seekPopup->isVisible());
        QTest::mouseRelease(toolbar, Qt::LeftButton, Qt::NoModifier, point(seek, 0.4));
        QCOMPARE(backend.position(), beforeCancel);
        QVERIFY(bar->property("pinned").toBool());
        overlay->show();
        panelOperating = false;
        QTRY_COMPARE(toolbar->property("phase").toString(), QString("shown"));
        for (const auto theme : {Qt::ColorScheme::Light, Qt::ColorScheme::Dark}) {
            qGuiApp->styleHints()->setColorScheme(theme);
            for (const int width : {800, 320, 200}) {
                // AppController intentionally keeps the overlay at the selected
                // screen size. Exercise the same width input without resizing it.
                bar->setProperty("maximumWidth", width);
                QTest::qWait(80);
                QVERIFY(toolbar->width() <= width);
                auto* flow = find("toolbarFlow");
                QVERIFY(flow);
                auto* pointer = qobject_cast<ToolbarPointerMonitor*>(backend.toolbarPointer());
                QVERIFY(pointer);
                QCOMPARE(pointer->activationRect().width(), qRound(bar->property("activationWidth").toDouble()));
                const auto barLeft = toolbar->mapToGlobal(flow->parentItem()->mapToScene(QPointF(0, 0)).toPoint()).x();
                QVERIFY(qAbs(pointer->activationRect().left() - barLeft) <= 1);
                if (width <= 320) QVERIFY(flow->height() > 34);
                for (auto* control : {play, exit, time, opacity}) {
                    const auto scene = control->mapToScene(QPointF(0, 0));
                    QVERIFY(scene.x() >= 0 && scene.x() + control->width() <= toolbar->width() + 1);
                    QVERIFY(scene.y() >= 0 && scene.y() + control->height() <= toolbar->height() + 1);
                }
            }
        }
#if defined(QT_DEBUG)
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/playback-controls/debug") +
                              (qEnvironmentVariableIsSet("DANMAKU_UI_LARGE_TEXT") ? "-scaled" : "");
#else
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/playback-controls/release") +
                              (qEnvironmentVariableIsSet("DANMAKU_UI_LARGE_TEXT") ? "-scaled" : "");
#endif
        QDir().mkpath(evidence);
        QVERIFY(toolbar->grabWindow().save(evidence + "/toolbar-narrow.png"));
        bar->setProperty("maximumWidth", 1024);
        click(time);
        QTRY_VERIFY(seekPopup->isVisible());
        QTest::qWait(80);
        QVERIFY(toolbar->grabWindow().save(evidence + "/toolbar-progress.png"));
        const int manualActivationWidth = backend.toolbarPointer()->property("activationWidth").toInt();
        click(exit);
        QVERIFY(!backend.running());
        QVERIFY(backend.total() > 0);
        QTRY_VERIFY(!toolbar->isVisible());
        QVERIFY(!seekPopup->isVisible());
        backend.setRenderTestSession("fixture");
        backend.start(false);
        QTimer mediaHeartbeat; keepPausedPlayer(backend, mediaHeartbeat);
        QTRY_COMPARE(toolbar->property("phase").toString(), QString("shown"));
        QTRY_VERIFY(backend.toolbarPointer()->property("activationWidth").toInt() != manualActivationWidth);
        QCOMPARE(backend.toolbarPointer()->property("activationWidth").toInt(),
                 qRound(bar->property("activationWidth").toDouble()));
        QVERIFY(!play->isVisible());
        click(time);
        QVERIFY(!seekPopup->isVisible());
        auto* settings = qobject_cast<SettingsStore*>(backend.settings());
        click(find("toolbarSeekForwardButton"));
        QCOMPARE(settings->values()["timeOffset"].toDouble(), 0.5);
        click(time);
        QCOMPARE(settings->values()["timeOffset"].toDouble(), 0.0);
        QTest::qWait(80);
        QVERIFY(toolbar->grabWindow().save(evidence + "/toolbar-follow.png"));
        click(exit);
        QVERIFY(!backend.running());
        QVERIFY(backend.total() > 0);
        backend.unload();
        QCOMPARE(warnings.count(), 0);
    }

void UiWorkflowTests::toolbarAutoHideWorkflow() {
        QTemporaryDir directory;
        // Keep state/animation checks independent of concurrent desktop mouse movement.
        // nativeToolbarMousePolicy separately exercises QCursor and Windows hit testing.
        QPoint sensedCursor;
        bool panelOperating = false;
        AppController backend(directory.path(), nullptr, {}, directory.path(),
                              [&](QWindow*) { return panelOperating; }, [&] { return sensedCursor; });
        auto* settings = qobject_cast<SettingsStore*>(backend.settings());
        QVERIFY(settings->setValue("onTop", 1));
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        QQmlComponent overlayComponent(&engine, QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/windows/OverlayWindow.qml")));
        QVERIFY2(overlayComponent.isReady(), qPrintable(overlayComponent.errorString()));
        std::unique_ptr<QObject> overlayObject(overlayComponent.createWithInitialProperties(
            {{"backend", QVariant::fromValue(&backend)}}));
        auto* overlayWindow = qobject_cast<QQuickWindow*>(overlayObject.get());
        QVERIFY(overlayWindow);
        auto& overlay = *overlayWindow;
        auto* canvas = qobject_cast<DanmakuItem*>(overlay.property("renderer").value<QObject*>());
        QVERIFY(canvas);
        auto& renderer = *canvas;
        QQmlComponent component(&engine, QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/windows/ToolbarWindow.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        std::unique_ptr<QObject> object(component.createWithInitialProperties(
            {{"backend", QVariant::fromValue(&backend)}, {"overlayWindow", QVariant::fromValue(overlayObject.get())}}));
        auto* window = qobject_cast<QQuickWindow*>(object.get());
        QVERIFY(window);
        auto* bar = window->findChild<QQuickItem*>("danmakuToolbar");
        auto* opacityButton = window->findChild<QQuickItem*>("toolbarOpacityButton");
        auto* pinButton = window->findChild<QQuickItem*>("toolbarPinButton");
        auto* pinTooltip = window->findChild<QObject*>("toolbarPinTooltip");
        auto* popup = window->findChild<QQuickItem*>("toolbarOpacityPopup");
        auto* slider = window->findChild<QQuickItem*>("toolbarOpacitySlider");
        QVERIFY(bar && opacityButton && pinButton && pinTooltip && popup && slider);
        QCOMPARE(window->transientParent(), &overlay);
        QWindow panel;
        panel.setGeometry(200, 150, 500, 400);
        panel.show();
        backend.attach(&renderer, &overlay, window, &panel);
        connect(&backend, &AppController::stateChanged, &overlay,
                [&] { overlay.setVisible(backend.overlayVisible()); });
        QQuickWindow player;
        player.setFlags(Qt::Window | Qt::FramelessWindowHint);
        player.setGeometry(overlay.geometry());
        player.setColor(QColor("#303030"));
        player.show();
        player.requestActivate();
        QTRY_VERIFY(player.isActive());
        const auto originalCursor = QCursor::pos();
        struct CursorRestore { QPoint point; ~CursorRestore() { QCursor::setPos(point); } } restore{originalCursor};
        auto outside = [&] { sensedCursor = overlay.geometry().center() + QPoint(0, 150); };
        auto enter = [&](bool right = false) {
            const auto rect = qobject_cast<ToolbarPointerMonitor*>(backend.toolbarPointer())->activationRect();
            sensedCursor = right ? rect.topRight() : rect.topLeft();
        };
        auto click = [&](QQuickItem* item) {
            QSignalSpy clicked(item, SIGNAL(clicked()));
            const auto point = item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
            sensedCursor = window->mapToGlobal(point);
            QCursor::setPos(sensedCursor);
            QTest::mouseMove(window, point);
            QTest::qWait(80);
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, point);
            QTRY_VERIFY(item->property("pressed").toBool());
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, point);
            QTRY_COMPARE(clicked.count(), 1);
        };
        outside();
        backend.beginDemo(50);
        QTRY_VERIFY(overlay.isVisible());
        QTRY_VERIFY(backend.toolbarPointer()->property("enabled").toBool());
        QVERIFY(!window->isVisible());
        for (int cycle = 0; cycle < 3; ++cycle) {
            // Both ends are outside the previous 80-unit sensing strip.
            enter(cycle % 2 != 0);
            QTRY_VERIFY(backend.toolbarPointer()->property("hovered").toBool());
            QVERIFY(bar->property("presentationAllowed").toBool());
            QTRY_COMPARE(window->property("phase").toString(), QString("shown"));
            QVERIFY(window->isVisible());
            const auto size = window->size();
            QVERIFY(size.width() > 80 && size.height() > 10);
            outside();
            QTRY_COMPARE(window->property("phase").toString(), QString("closing"));
            QCOMPARE(window->size(), size);
            QVERIFY(window->isVisible());
            if (cycle == 0) {
                enter();
                QTRY_COMPARE(window->property("phase").toString(), QString("shown"));
                outside();
            } else if (cycle == 1) {
                panelOperating = true;
                QTest::qWait(50);
                QVERIFY(backend.toolbarPresentationAllowed());
                QVERIFY(backend.toolbarPointer()->property("enabled").toBool());
                panelOperating = false;
                QTRY_VERIFY(backend.toolbarPresentationAllowed());
            }
            QTRY_VERIFY(!window->isVisible());
            QCOMPARE(window->property("phase").toString(), QString("hidden"));
        }
        enter();
        QTRY_COMPARE(window->property("phase").toString(), QString("shown"));
        const auto pinPoint = pinButton->mapToScene(QPointF(pinButton->width() / 2, pinButton->height() / 2)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, pinPoint);
        QVERIFY(bar->property("interactionHeld").toBool());
        outside();
        // Keep the button press inside its hit area while the injected region
        // sensor is outside. Moving outside a Button cancels its press in Qt.
        QTest::qWait(1200);
        QVERIFY(bar->property("interactionHeld").toBool());
        QVERIFY(window->isVisible());
        panelOperating = true;
        QTest::qWait(100);
        QVERIFY2(window->isVisible(), qPrintable(QString("phase=%1 held=%2 pressed=%3 expanded=%4 allowed=%5")
            .arg(window->property("phase").toString()).arg(bar->property("interactionHeld").toBool())
            .arg(pinButton->property("pressed").toBool()).arg(bar->property("expanded").toBool())
            .arg(backend.toolbarPresentationAllowed())));
        QVERIFY(backend.toolbarPresentationAllowed());
        QVERIFY(overlay.isVisible());
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, QPoint(-100, 200));
        panelOperating = false;
        QTRY_VERIFY(backend.toolbarPresentationAllowed());
        QTRY_VERIFY(!window->isVisible());
        QVERIFY(!bar->property("pinned").toBool());
        enter();
        QTRY_COMPARE(window->property("phase").toString(), QString("shown"));
        click(opacityButton);
        QVERIFY(popup->isVisible());
        // The transparent gap between card and popover must also retain the toolbar.
        sensedCursor = QPoint(window->x() + window->width() / 2, window->y() + 48);
        QTest::qWait(1200);
        QVERIFY(popup->isVisible());
        auto* handle = qobject_cast<QQuickItem*>(slider->property("handle").value<QObject*>());
        QVERIFY(handle);
        const auto thumb = handle->mapToScene(QPointF(handle->width() / 2, handle->height() / 2)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, thumb);
        QTRY_VERIFY(slider->property("pressed").toBool());
        panelOperating = true;
        QTest::qWait(100);
        QVERIFY(backend.toolbarPresentationAllowed());
        QVERIFY(overlay.isVisible());
        QVERIFY(window->isVisible());
        QVERIFY(popup->isVisible());
        overlay.hide();
        QVERIFY(!window->isVisible());
        QCOMPARE(window->property("phase").toString(), QString("hidden"));
        QVERIFY(!popup->isVisible());
        QVERIFY(!backend.toolbarPointer()->property("enabled").toBool());
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, thumb);
        panelOperating = false;
        outside();
        overlay.show();
        QTRY_VERIFY(backend.toolbarPresentationAllowed());
        QVERIFY(!window->isVisible());
        enter();
        QTRY_COMPARE(window->property("phase").toString(), QString("shown"));
        click(opacityButton);
        QVERIFY(popup->isVisible());
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, thumb);
        QTRY_VERIFY(slider->property("pressed").toBool());
        outside();
        QTest::mouseMove(window, QPoint(-100, 200));
        QTest::qWait(1200);
        QVERIFY(popup->isVisible());
        QVERIFY(window->isVisible());
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, QPoint(-100, 200));
        QTRY_VERIFY(!popup->isVisible());
        QTRY_VERIFY(!window->isVisible());

        enter();
        QTRY_COMPARE(window->property("phase").toString(), QString("shown"));
        click(pinButton);
        QVERIFY(bar->property("pinned").toBool());
        for (int strategy = 0; strategy < 2; ++strategy) {
            QVERIFY(settings->setValue("onTop", strategy));
            QTest::qWait(1100);
            QCOMPARE(overlay.flags().testFlag(Qt::WindowStaysOnTopHint), strategy > 0);
            QCOMPARE(window->flags().testFlag(Qt::WindowStaysOnTopHint), strategy > 0);
#if defined(Q_OS_WIN)
            const auto nativeToolbar = reinterpret_cast<HWND>(window->winId());
            const auto nativeOverlay = reinterpret_cast<HWND>(overlay.winId());
            QVERIFY(GetWindowLongPtrW(nativeToolbar, GWL_EXSTYLE) & WS_EX_NOACTIVATE);
            QCOMPARE(bool(GetWindowLongPtrW(nativeToolbar, GWL_EXSTYLE) & WS_EX_TOPMOST), strategy > 0);
            QCOMPARE(bool(GetWindowLongPtrW(nativeOverlay, GWL_EXSTYLE) & WS_EX_TOPMOST), strategy > 0);
            QVERIFY(GetWindow(nativeToolbar, GW_OWNER) == reinterpret_cast<HWND>(overlay.winId()));
#endif
        }
#if defined(QT_DEBUG)
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/toolbar/debug");
#else
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/toolbar/release");
#endif
        const auto scaledEvidence = evidence + QStringLiteral("-dpr%1").arg(overlay.devicePixelRatio());
        QDir().mkpath(scaledEvidence);
        QVERIFY(window->grabWindow().save(scaledEvidence + "/pinned.png"));
        backend.writeReport(scaledEvidence + "/context.json");
        click(opacityButton);
        QVERIFY(popup->isVisible());
        const auto scheme = QGuiApplication::styleHints()->colorScheme();
        for (auto theme : {Qt::ColorScheme::Light, Qt::ColorScheme::Dark}) {
            QGuiApplication::styleHints()->setColorScheme(theme);
            QTest::qWait(100);
            QVERIFY(window->grabWindow().save(scaledEvidence +
                (theme == Qt::ColorScheme::Light ? "/popover-light.png" : "/popover-dark.png")));
        }
        QGuiApplication::styleHints()->setColorScheme(scheme);
        outside();
        QTRY_VERIFY(!popup->isVisible());
        QVERIFY(window->isVisible());
        QVERIFY(bar->property("expanded").toBool());
        auto hoverPinTooltip = [&] {
            const auto point = pinButton->mapToScene(QPointF(pinButton->width() / 2, pinButton->height() / 2)).toPoint();
            sensedCursor = window->mapToGlobal(point);
            QCursor::setPos(sensedCursor);
            QTest::mouseMove(window, point);
            QTRY_VERIFY(pinTooltip->property("opened").toBool());
            auto* content = qobject_cast<QQuickItem*>(pinTooltip->property("contentItem").value<QObject*>());
            QVERIFY(content && content->window() && content->window() != window);
            QCOMPARE(content->window()->type(), Qt::ToolTip);
            QVERIFY(!content->window()->isActive());
            const QRect buttonRect(sensedCursor - QPoint(qRound(pinButton->width() / 2), qRound(pinButton->height() / 2)),
                                   QSize(qRound(pinButton->width()), qRound(pinButton->height())));
            QVERIFY(!content->window()->geometry().intersects(buttonRect));
            QVERIFY(content->window()->grabWindow().save(scaledEvidence + "/pin-tooltip.png"));
        };
        hoverPinTooltip();
        panelOperating = true;
        QTest::qWait(100);
        QVERIFY(window->isVisible());
        QVERIFY(pinTooltip->property("visible").toBool());
        QVERIFY(bar->property("pinned").toBool());
        enter();
        QTest::qWait(1100);
        QVERIFY(window->isVisible());
        QVERIFY(overlay.isVisible());
        QVERIFY(backend.toolbarPointer()->property("enabled").toBool());
        outside();
        panelOperating = false;
        QTRY_COMPARE(window->property("phase").toString(), QString("shown"));
        click(opacityButton);
        QVERIFY(popup->isVisible());
        backend.stop();
        QTRY_VERIFY(!window->isVisible());
        QCOMPARE(window->property("phase").toString(), QString("hidden"));
        QVERIFY(!popup->isVisible());
        QVERIFY(!bar->property("autoExpanded").toBool());
        QVERIFY(bar->property("pinned").toBool());
        outside();
        backend.beginDemo(50);
        QTRY_COMPARE(window->property("phase").toString(), QString("shown"));
        hoverPinTooltip();
        click(pinButton);
        QVERIFY(!bar->property("pinned").toBool());
        outside();
        QTRY_VERIFY(!window->isVisible());
        backend.stop();
        QCOMPARE(warnings.count(), 0);
    }
