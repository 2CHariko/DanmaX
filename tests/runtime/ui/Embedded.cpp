#include "../UiWorkflowTests.h"

void UiWorkflowTests::realEmbeddedFullscreenDraftAndMenus() {
#ifndef DANMAKU_ENABLE_LIBVLC
        QSKIP("This build does not include embedded playback.");
#else
        const auto video = qEnvironmentVariable("DANMAKU_REAL_LIBVLC_VIDEO");
        if (video.isEmpty()) QSKIP("Explicit real media required for the deployed embedded UI contract.");
        QTemporaryDir directory;
        const auto xml = directory.filePath("source.xml");
        { QFile file(xml); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("<i><d p=\"0,1,25,16777215\">first</d><d p=\"50,1,25,16777215\">later</d></i>"); }
        { RecentVideoStore recent(directory.path()); recent.opened(video); recent.checkpoint(video, 0, 120, {{"kind", "xml"}, {"path", xml}}); }
        AppController backend(directory.path());
        qobject_cast<SettingsStore*>(backend.settings())->setDanmakuServers({});
        qobject_cast<AnimeMetadataService*>(backend.metadata())->setBaseUrl("http://127.0.0.1:1");
        QQmlApplicationEngine engine; QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        QScopeGuard releaseBeforeWindows([&] { while (!backend.requestClose()) QTest::qWait(20); });
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}, {"selectedPage", 1}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty()); auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        window->show(); QVERIFY(QTest::qWaitForWindowExposed(window)); window->requestActivate();
        auto* player = qobject_cast<NowPlayingModel*>(backend.nowPlaying());
        auto* media = qobject_cast<MediaSession*>(backend.media()); media->openVideo(video);
        QTRY_VERIFY2_WITH_TIMEOUT(player->playing() && player->canSeek() && !player->busy() && player->count() == 2,
                                 qPrintable(media->status()), 15000);
        QVERIFY(window->property("watching").toBool());
        auto* viewport = qobject_cast<VideoViewportController*>(backend.videoViewport());
        auto* overlay = window->findChild<QQuickWindow*>("danmakuOverlay"); QVERIFY(overlay);
        QTRY_VERIFY(viewport->followMetrics().value("hooked").toBool());
        const auto handle = viewport->nativeHandle(); const auto connection = media->boundSession();
        auto* back = window->findChild<QQuickItem*>("watchingBack"); QVERIFY(back && back->isVisible());
        auto* titleBar = window->findChild<QQuickItem*>("mainTitleBar"); QVERIFY(titleBar);
        const auto hitAt = [&](const QPointF& scene) {
            POINT pixel{qRound(scene.x() * window->devicePixelRatio()), qRound(scene.y() * window->devicePixelRatio())};
            const auto hwnd = reinterpret_cast<HWND>(window->winId());
            ClientToScreen(hwnd, &pixel);
            return SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(pixel.x, pixel.y));
        };
        QCOMPARE(hitAt(back->mapToScene(QPointF(back->width() / 2, back->height() / 2))), LRESULT(HTCLIENT));
        QCOMPARE(hitAt(titleBar->mapToScene(QPointF(titleBar->width() / 2, titleBar->height() / 2))), LRESULT(HTCAPTION));
        // Cover the real button handler, not a direct call to the destination.
        const auto checkBack = [&](int expectedPage) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                back->mapToScene(QPointF(back->width() / 2, back->height() / 2)).toPoint());
            QTRY_COMPARE(window->property("selectedPage").toInt(), expectedPage);
            QTRY_VERIFY(!viewport->shown());
            QVERIFY(player->playing()); QCOMPARE(viewport->nativeHandle(), handle); QCOMPARE(media->boundSession(), connection);
            QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, 1)));
            QTRY_VERIFY(viewport->shown());
        };
        checkBack(0); // No browsing history: return home.
        QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, 5)));
        QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, 1)));
        checkBack(5); // Return to the most recently visited browsing page.
        auto moveAndCheck = [&] {
            const auto origin = window->position();
            for (int i = 0; i < 20; ++i) {
                window->setPosition(origin + QPoint(i % 2 ? 0 : 37, i % 2 ? 0 : 19));
                RECT videoRect{}, overlayRect{};
                if (!GetWindowRect(reinterpret_cast<HWND>(handle), &videoRect) ||
                    !GetWindowRect(reinterpret_cast<HWND>(overlay->winId()), &overlayRect) ||
                    !EqualRect(&videoRect, &overlayRect)) return false;
            }
            return true;
        };
        QVERIFY(player->playing()); QVERIFY(moveAndCheck());
        const auto corrections = viewport->followMetrics().value("nativeCorrections").toULongLong();
        for (int i = 0; i < 100; ++i) viewport->synchronize();
        QCOMPARE(viewport->followMetrics().value("nativeCorrections").toULongLong(), corrections);
        player->togglePlayback(); QTRY_VERIFY(!player->playing() && !player->busy());
        auto* presentation = qobject_cast<PlaybackPresentationController*>(backend.presentation());
        auto* slider = window->findChild<QQuickItem*>("nowPlayingSeek"); QVERIFY(slider);
        auto* bar = window->findChild<QQuickItem*>("nowPlayingBar"); QVERIFY(bar);
        const auto paused = player->position();
        QVERIFY(moveAndCheck()); QCOMPARE(player->position(), paused);
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, slider->mapToScene(QPointF(slider->width() * .6, slider->height() / 2)).toPoint());
        QTest::mouseMove(window, slider->mapToScene(QPointF(slider->width() * .8, slider->height() / 2)).toPoint());
        QCOMPARE(player->position(), paused);
        presentation->toggleFullscreen(); QTRY_VERIFY(presentation->fullscreen()); QTest::qWait(100);
        auto* controls = window->findChild<QQuickWindow*>("fullscreenControlsWindow"); QVERIFY(controls);
        QCOMPARE(bar->window(), controls);
        QTest::mouseRelease(controls, Qt::LeftButton, Qt::NoModifier, slider->mapToScene(QPointF(slider->width() * .8, slider->height() / 2)).toPoint());
        QTest::qWait(150); QCOMPARE(player->position(), paused); QVERIFY(!player->seekPending());
        QCOMPARE(viewport->nativeHandle(), handle); QCOMPARE(media->boundSession(), connection);
        auto* menu = bar->findChild<QObject*>("nowPlayingDanmakuMenu"); QVERIFY(menu);
        QVERIFY(QMetaObject::invokeMethod(menu, "open")); QTRY_VERIFY(menu->property("visible").toBool());
        QVERIFY(!presentation->handleKey(Qt::Key_Escape)); QVERIFY(presentation->fullscreen());
        QVERIFY(QMetaObject::invokeMethod(menu, "close")); QTRY_VERIFY(!menu->property("visible").toBool());
        QTRY_VERIFY(presentation->handleKey(Qt::Key_Tab)); QTest::qWait(150);
        QVERIFY(bar->property("keyboardFocus").toBool());
        auto* toggle = bar->findChild<QQuickItem*>("nowPlayingToggle"); QVERIFY(toggle);
        QVERIFY(toggle->hasFocus());
        // A transient hover exit after a menu closes must not release keyboard controls.
        QTest::mouseMove(controls, QPoint(4, 4));
        QEvent leave(QEvent::Leave);
        QCoreApplication::sendEvent(controls, &leave);
        QCoreApplication::processEvents();
        QVERIFY(bar->property("keyboardFocus").toBool());
        QVERIFY(bar->property("interacting").toBool());
        if (controls->isActive()) QCOMPARE(controls->activeFocusItem(), toggle);
        else qInfo() << "OS foreground activation was not granted; keyboard focus intent checked, physical focus requires desktop validation.";
        QVERIFY(presentation->handleKey(Qt::Key_Escape)); QTRY_VERIFY(!presentation->fullscreen()); QCOMPARE(bar->window(), window);
        QCOMPARE(viewport->nativeHandle(), handle); QCOMPARE(media->boundSession(), connection);
        QCOMPARE(viewport->followMetrics().value("failures").toULongLong(), 0);
        QCOMPARE(viewport->followMetrics().value("maxAfterEventPx").toInt(), 0);
        qInfo().noquote() << QJsonDocument(QJsonObject::fromVariantMap(viewport->followMetrics())).toJson(QJsonDocument::Compact);
        window->close();
        QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 10000);
        QVERIFY(!viewport->active());
        QVERIFY(!overlay->isVisible());
        QVERIFY(!overlay->handle());
        QVERIFY(backend.requestClose());
        QCOMPARE(warnings.size(), 0);
#endif
    }
