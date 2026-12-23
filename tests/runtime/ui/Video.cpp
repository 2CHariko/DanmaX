#include "../UiWorkflowTests.h"

void UiWorkflowTests::videoTaskMenusAndSourceLifetime() {
        QTemporaryDir directory; QVERIFY(directory.isValid());
        const auto executable = directory.filePath("PotPlayerMini64.exe"), video = directory.filePath("video.avi");
        { QFile file(executable); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(playerExecutableFixture()); }
        { QFile file(video); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("fixture"); }
        const auto xml = directory.filePath("comments.xml");
        { QFile file(xml); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("<i><d p=\"0,1,25,16777215\">test</d></i>"); }
        auto cached = parseOnlineDanmaku(R"({"comments":[{"p":"0,1,16777215,u","m":"cached"},{"p":"10,1,16777215,u","m":"later"}]})");
        for (int i = 0; i < 24; ++i) {
            cached.metadata = {{"server", "https://offline.test"}, {"animeId", "42"}, {"episodeId", QString::number(i + 1)},
                {"animeTitle", QString("缓存 %1").arg(i, 2, 10, QChar('0'))}, {"episodeTitle", "第1话"},
                {"downloadedAt", "2026-10-17T00:00:00.000Z"}};
            QVERIFY(saveCachedDanmaku(directory.filePath("cache/danmaku"), cached).isEmpty());
        }
        VideoOpenService::Hooks hooks{[=] { return executable; }, [](const QString&) { return QString(); },
            [](const QString&, const QStringList&) { return QString(); }};
        ExternalPlayerStore presets(directory.filePath("data"));
        QVERIFY(presets.saveDraft(presets.profiles(), "potplayer", presets.revision()).value("ok").toBool());
        AppController backend(directory.filePath("data"), nullptr, {}, directory.filePath("cache"), {}, {}, {}, hooks);
        auto* settings = qobject_cast<SettingsStore*>(backend.settings()); settings->setDanmakuServers({}); settings->setValue("micaEnabled", false);
        qobject_cast<AnimeMetadataService*>(backend.metadata())->setBaseUrl("http://127.0.0.1:1");
        auto* monitor = backend.findChild<MediaMonitor*>(); QVERIFY(monitor);
        disconnect(monitor, &MediaMonitor::sampleReceived, &backend, nullptr);
        QQmlApplicationEngine engine; QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}, {"selectedPage", 1}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty()); auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        window->resize(900, 700); window->show(); QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* page = window->findChild<QQuickItem*>("playerPage"); QVERIFY(page);
        auto* media = qobject_cast<MediaSession*>(backend.media());
        auto* service = qobject_cast<VideoOpenService*>(backend.videoOpen()); media->openVideo(video);
        MediaSample sample; sample.id = service->sessionId(); sample.found = sample.playing = true;
        sample.evidence = MediaSample::Evidence::Verified;
        sample.playback = MediaSample::Playback::Playing; sample.duration = 120; sample.sessionToken = 1;
        sample.canPlay = sample.canPause = sample.canSeek = true;
        const auto inject = [&] {
            QTest::qWait(2); sample.generation = monitor->generation(); sample.observedAt = MediaMonitor::monotonicSeconds();
            QMetaObject::invokeMethod(&backend, "onSample", Qt::DirectConnection, Q_ARG(MediaSample, sample));
        };
        sample.title = "video.avi"; sample.mediaUri = QUrl::fromLocalFile(video).toString(QUrl::FullyEncoded); inject();
        QTimer heartbeat; connect(&heartbeat, &QTimer::timeout, &backend, inject); heartbeat.start(30);
        QVERIFY(media->active()); QVERIFY(qobject_cast<NowPlayingModel*>(backend.nowPlaying())->video());
        QVERIFY(!page->findChild<QObject*>("legacyPlaybackSetup"));
        QVERIFY(!page->findChild<QObject*>("videoDanmakuSources"));
        QVERIFY(!page->findChild<QObject*>("followPlayerAdvancedButton"));
        QVERIFY(!page->findChild<QObject*>("danmakuSourceTabs"));
        QVERIFY(!page->findChild<QObject*>("playbackOptions"));
        QVERIFY(media->canSelectSource());
        auto* now = qobject_cast<NowPlayingModel*>(backend.nowPlaying());
        now->replaceDanmaku(xml); QTRY_COMPARE(now->count(), 1);
        auto* bar = window->findChild<QQuickItem*>("nowPlayingBar"); QVERIFY(bar);
        auto* seekControl = backend.findChild<SeekController*>(); QVERIFY(seekControl);
        disconnect(seekControl, &SeekController::dispatchRequested, monitor, &MediaMonitor::requestSeek);
        QSignalSpy seekDispatch(seekControl, &SeekController::dispatchRequested);
        auto* slider = bar->findChild<QQuickItem*>("nowPlayingSeek"); QVERIFY(slider && slider->isEnabled());
        const auto startPoint = slider->mapToScene(QPointF(slider->width() * 0.2, slider->height() / 2)).toPoint();
        const auto endPoint = slider->mapToScene(QPointF(slider->width() * 0.7, slider->height() / 2)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, startPoint);
        QTest::mouseMove(window, endPoint, 20); QTRY_VERIFY(slider->property("pressed").toBool());
        QCOMPARE(seekDispatch.size(), 0);
        const double target = slider->property("draftValue").toDouble(); QVERIFY(target > 60);
        sample.position = 12; inject(); // Release restores the binding, but must not replace the user's draft target.
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, endPoint);
        QTRY_COMPARE(seekDispatch.size(), 1);
        // Qt may perform one final pointer-to-value update on release after layout;
        // the final draft must win over the restored playback-position binding.
        const double committedDraft = slider->property("draftValue").toDouble(); QVERIFY(committedDraft > 60);
        QCOMPARE(seekDispatch.first()[1].toDouble(), committedDraft);
        QVERIFY(now->seekPending()); QCOMPARE(now->seekPreviewPosition(), committedDraft);
        QTRY_COMPARE(slider->property("value").toDouble(), committedDraft);
        seekControl->cancelAll(); QVERIFY(!now->seekPending());
        auto* menu = bar->findChild<QObject*>("nowPlayingDanmakuMenu"); QVERIFY(menu);
        auto* anchor = bar->findChild<QQuickItem*>("nowPlayingDanmaku"); QVERIFY(anchor);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          anchor->mapToScene(anchor->boundingRect().center()).toPoint());
        QTRY_VERIFY(menu->property("opened").toBool());
        auto* plate = menu->property("background").value<QQuickItem*>(); QVERIFY(plate);
        const auto center = anchor->mapToScene(anchor->boundingRect().center()).x();
        const auto expected = qBound(12., center - plate->width()/2, window->width() - 12. - plate->width());
        QVERIFY(qAbs(plate->mapToScene(QPointF()).x() - expected) <= 1);
        QVERIFY(qAbs(plate->mapToItem(anchor, QPointF(0, plate->height())).y() + 4) <= 1);
        auto* toggle = menu->findChild<QQuickItem*>("nowPlayingVisibility"); QVERIFY(toggle);
        auto* cacheAction = menu->findChild<QObject*>("selectCachedDanmaku"); QVERIFY(cacheAction);
        auto* cacheItem = qobject_cast<QQuickItem*>(cacheAction); QVERIFY(cacheItem);
        QCOMPARE(toggle->property("textPadding").toReal(), 28.0);
        QCOMPARE(cacheItem->property("textPadding"), toggle->property("textPadding"));
        const auto captures = qEnvironmentVariable("DANMAKU_POPUP_ARTIFACTS");
        if (!captures.isEmpty()) {
            QVERIFY(QDir().mkpath(captures));
            QTest::mouseMove(window, cacheItem->mapToScene(cacheItem->boundingRect().center()).toPoint());
            for (const auto& theme : {QString("dark"), QString("light")}) {
                settings->setValue("theme", theme);
                QTest::qWait(150);
                QVERIFY(window->grabWindow().save(captures + "/danmaku-" + theme + ".png"));
            }
        }
        cacheItem->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        auto* cacheDialog = window->findChild<QObject*>("cachedDanmakuDialog"); QVERIFY(cacheDialog);
        QTRY_VERIFY(cacheDialog->property("opened").toBool());
        auto* content = cacheDialog->property("contentItem").value<QQuickItem*>(); QVERIFY(content);
        std::function<QQuickItem*(QQuickItem*, const QString&)> find = [&](QQuickItem* parent, const QString& name) -> QQuickItem* {
            if (parent->objectName() == name) return parent;
            for (auto* child : parent->childItems()) if (auto* result = find(child, name)) return result;
            return nullptr;
        };
        auto* list = find(content, "cachedDanmakuList"); auto* cacheBar = find(content, "cacheVerticalScrollBar");
        auto* outer = content->property("contentItem").value<QObject*>(); QVERIFY(list && cacheBar && outer);
        auto* filter = find(content, "cachedDanmakuFilter"); QVERIFY(filter);
        QTRY_COMPARE(list->property("count").toInt(), 24);
        const auto output = qEnvironmentVariable("DANMAKU_VIDEO_UI_ARTIFACTS");
        for (const auto& theme : {QString("light"), QString("dark")}) for (int width : {800, 1080}) {
            settings->setValue("theme", theme); window->resize(width, width == 800 ? 600 : 760); QTest::qWait(80);
            checkWheelMargins(window, cacheBar, list, outer);
            list->setProperty("contentY", 0); cacheBar->setProperty("active", true); QTest::qWait(20);
            auto* grip = cacheBar->property("contentItem").value<QQuickItem*>(); QVERIFY(grip);
            const auto thumb = grip->mapToScene(grip->boundingRect().center()).toPoint();
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, thumb);
            QTest::mouseMove(window, thumb + QPoint(0, 60), 30);
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, thumb + QPoint(0, 60));
            QVERIFY(list->property("contentY").toDouble() > 0);
            auto* footer = cacheDialog->property("footer").value<QQuickItem*>(); QVERIFY(footer);
            const auto point = footer->mapToScene(QPointF(4, footer->height()/2));
            const auto before = outer->property("contentY"); const auto listBefore = list->property("contentY");
            QWheelEvent event(point, window->mapToGlobal(point.toPoint()), QPoint(0, -17), {}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &event); QCOMPARE(outer->property("contentY"), before); QCOMPARE(list->property("contentY"), listBefore);
            if (!output.isEmpty()) { QDir().mkpath(output); QVERIFY(window->grabWindow().save(output + QString("/cache-popup-%1-%2.png").arg(theme).arg(width))); }
        }
        const auto listWidth = list->width(); filter->setProperty("text", "缓存 00"); QTRY_COMPARE(list->property("count").toInt(), 1);
        QTRY_VERIFY(cacheBar->property("size").toDouble() >= 1); QCOMPARE(list->width(), listWidth);
        QTest::keyClick(window, Qt::Key_Escape); QTRY_VERIFY(!cacheDialog->property("visible").toBool()); QVERIFY(media->active());
        QVERIFY(QMetaObject::invokeMethod(cacheDialog, "choose")); QTRY_VERIFY(cacheDialog->property("opened").toBool());
        auto* load = find(content, "loadCachedDanmaku"); QVERIFY(load); load->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(now->count(), 2); QTRY_VERIFY(!cacheDialog->property("visible").toBool()); QVERIFY(media->active());
        QVERIFY(QMetaObject::invokeMethod(cacheDialog, "choose")); QTRY_VERIFY(cacheDialog->property("opened").toBool());
        const auto task = media->taskId(); now->endPlayback(); QTRY_VERIFY(!cacheDialog->property("visible").toBool());
        QVERIFY(media->taskId() != task); QVERIFY(!media->canSelectSource());
        QVERIFY(!now->canPlay()); QVERIFY(!now->canSeek()); QCOMPARE(now->count(), 0);
        QVERIFY(!window->findChild<QObject*>("matchingRecoveryDialog"));
        for (const auto& theme : {QString("light"), QString("dark")}) {
            settings->setValue("theme", theme); QTest::qWait(100);
            if (!output.isEmpty()) { QDir().mkpath(output); QVERIFY(window->grabWindow().save(output + "/video-sources-" + theme + ".png")); }
        }
        QVERIFY(warnings.empty()); qobject_cast<NowPlayingModel*>(backend.nowPlaying())->endPlayback(); window->close();
    }

void UiWorkflowTests::dualWorkspaceNavigationAndRecentPlayback() {
        QTemporaryDir directory;
        AppController backend(directory.path());
        auto* settings = qobject_cast<SettingsStore*>(backend.settings()); settings->setDanmakuServers({});
        qobject_cast<AnimeMetadataService*>(backend.metadata())->setBaseUrl("http://127.0.0.1:1");
        auto* media = qobject_cast<MediaSession*>(backend.media()); auto* recent = qobject_cast<RecentVideoStore*>(media->recent());
        QString first;
        for (int i = 0; i < 24; ++i) {
            const auto path = directory.filePath(QString("Video-%1.mp4").arg(i)); QFile file(path); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("fixture"); file.close();
            recent->opened(path); recent->checkpoint(path, 30, 120, {}); first = path;
        }
        QQmlApplicationEngine engine; QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty()); auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        window->resize(900, 700); window->show(); QVERIFY(QTest::qWaitForWindowExposed(window));
        std::function<QQuickItem*(QQuickItem*, const QString&)> find = [&](QQuickItem* parent, const QString& name) -> QQuickItem* {
            if (parent->objectName() == name) return parent;
            for (auto* child : parent->childItems()) if (auto* result = find(child, name)) return result;
            return nullptr;
        };
        auto* player = find(window->contentItem(), "playerPage"); auto* page = find(window->contentItem(), "mediaLibraryPage"); QVERIFY(player && page);
        QVERIFY(find(player, "openVideoButton")); QVERIFY(find(page, "openVideoButton"));
        QSignalSpy loaded(&backend, &AppController::loadCompleted);
        backend.loadFile(QStringLiteral(DANMAKU_SOURCE_DIR "/tests/fixtures/sample.xml")); QTRY_VERIFY(!loaded.isEmpty()); backend.start(true); QVERIFY(backend.running());
        const auto generation = qobject_cast<PlaybackCoordinator*>(backend.coordinator())->generation();
        QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, 5))); QTRY_VERIFY(!window->property("navigationRunning").toBool());
        QCOMPARE(window->property("currentPageName").toString(), QString("media")); QVERIFY(backend.running());
        QCOMPARE(qobject_cast<PlaybackCoordinator*>(backend.coordinator())->generation(), generation);
        auto* flick = page->property("contentItem").value<QQuickItem*>(); auto* bar = page->findChild<QQuickItem*>("pageVerticalScrollBar"); QVERIFY(flick && bar);
        QVERIFY(flick->property("contentHeight").toDouble() > flick->height());
        const QList<QPoint> points{page->mapToScene(QPointF(page->width()/2, page->height()/2)).toPoint(),
            page->mapToScene(QPointF(2, page->height()/2)).toPoint(),
            bar->mapToScene(QPointF(-4, bar->height()/2)).toPoint(),
            bar->mapToScene(QPointF(bar->width()/2, bar->height()/2)).toPoint(),
            page->mapToScene(QPointF(page->width()-2, page->height()/2)).toPoint()};
        for (const auto& point : points) for (const bool pixel : {false, true}) {
            flick->setProperty("contentY", 0);
            QWheelEvent event(QPointF(point), window->mapToGlobal(point), pixel ? QPoint(0,-35) : QPoint(),
                pixel ? QPoint() : QPoint(0,-120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &event); QTest::qWait(30);
            QVERIFY2(flick->property("contentY").toDouble() > 0, qPrintable(QString("wheel at %1,%2 pixel=%3; viewport %4x%5 content=%6")
                .arg(point.x()).arg(point.y()).arg(pixel).arg(flick->width()).arg(flick->height()).arg(flick->property("contentHeight").toDouble())));
        }
        flick->setProperty("contentY", 0); bar->setProperty("active", true); QTest::qWait(80);
        auto* grip = bar->property("contentItem").value<QQuickItem*>(); QVERIFY(grip);
        const auto thumb = grip->mapToScene(grip->boundingRect().center()).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, thumb); QTest::mouseMove(window, thumb + QPoint(0,60), 50);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, thumb + QPoint(0,60)); QVERIFY(flick->property("contentY").toDouble() > 0);
        QPointer<QQuickItem> button = find(page, "playRecentVideo"); QVERIFY(button);
        QVERIFY(QMetaObject::invokeMethod(page, "reveal", Q_ARG(QVariant, QVariant::fromValue(button.data())))); button->forceActiveFocus();
        recent->checkpoint(first, 35, 120, {}); QCoreApplication::processEvents(); QVERIFY(button); QVERIFY(button->hasActiveFocus());
        media->openVideo(directory.filePath("missing.mp4")); QVERIFY(backend.running());
        QCOMPARE(qobject_cast<PlaybackCoordinator*>(backend.coordinator())->owner(), PlaybackCoordinator::Danmaku);
        for (const auto& theme : {QString("light"), QString("dark")}) {
            settings->setValue("theme", theme); flick->setProperty("contentY", 0); QTest::qWait(100);
            const auto output = qEnvironmentVariable("DANMAKU_VIDEO_UI_ARTIFACTS");
            if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(window->grabWindow().save(output + "/media-library-" + theme + ".png")); }
        }
        QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, 1))); QVERIFY(backend.running());
        QStringList errors; for (const auto& signal : warnings) for (const auto& error : qvariant_cast<QList<QQmlError>>(signal.first())) errors << error.toString();
        QVERIFY2(warnings.isEmpty(), qPrintable(errors.join('\n'))); backend.stop(); window->close();
    }

void UiWorkflowTests::externalPlayerConfigurationWorkflow() {
        QTemporaryDir directory;
        ExternalPlayerStore presets(directory.path());
        QVERIFY(presets.saveDraft(presets.profiles(), "potplayer", presets.revision()).value("ok").toBool());
        AppController backend(directory.path());
        auto* settings = qobject_cast<SettingsStore*>(backend.settings()); settings->setDanmakuServers({});
        qobject_cast<AnimeMetadataService*>(backend.metadata())->setBaseUrl("http://127.0.0.1:1");
        auto* store = qobject_cast<ExternalPlayerStore*>(backend.players()); QVERIFY(store);
        QQmlApplicationEngine engine; QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        window->setProperty("selectedPage", 3); window->resize(800, 632); window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window)); window->requestActivate(); QTest::qWait(80);
        std::function<QQuickItem*(QQuickItem*, const QString&)> visualItem = [&](QQuickItem* parent, const QString& name) -> QQuickItem* {
            if (!parent) return nullptr;
            if (parent->objectName() == name) return parent;
            for (auto* child : parent->childItems()) if (auto* match = visualItem(child, name)) return match;
            return nullptr;
        };
        const auto item = [&](const QString& name) {
            if (auto* match = window->findChild<QQuickItem*>(name)) return match;
            if (auto* match = visualItem(window->contentItem(), name)) return match;
            auto* popup = window->findChild<QObject*>("externalPlayerDialog");
            return popup ? visualItem(popup->property("contentItem").value<QQuickItem*>(), name) : nullptr;
        };
        const auto click = [&](const QString& name) {
            auto* target = item(name); if (!target || !target->isVisible()) return false;
            target->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space); QCoreApplication::processEvents(); return true;
        };
        QVERIFY(click("manageExternalPlayers"));
        auto* dialog = window->findChild<QObject*>("externalPlayerDialog"); QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("opened").toBool());
        auto* draft = window->findChild<ExternalPlayerDraft*>(); QVERIFY(draft);
        QVERIFY(!item("addExternalPlayerButton")); QVERIFY(!item("externalPlayerAdvanced"));
        QVERIFY(item("saveExternalPlayers")->isEnabled());
        QVERIFY(click("saveExternalPlayers")); QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(store->current().executable.isEmpty());
        QVERIFY(click("manageExternalPlayers")); QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(!item("externalPlayerExecutable-potplayer")->property("readOnly").toBool());
        QVERIFY(item("discoverPlayerButton-potplayer"));
        const auto exe = directory.filePath("PotPlayerMini64.exe");
        { QFile file(exe); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(playerExecutableFixture()); }
        draft->edit("potplayer"); draft->chooseExecutable(exe);
        QVERIFY(draft->dirty()); QVERIFY(store->current().executable.isEmpty());
        QVERIFY(item("externalPlayerValidation-potplayer")->property("text").toString().contains(QStringLiteral("通过")));
        QVERIFY(click("cancelExternalPlayers")); QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(store->current().executable.isEmpty()); QVERIFY(!draft->dirty());
        QVERIFY(click("manageExternalPlayers")); QTRY_VERIFY(dialog->property("opened").toBool());
        const auto typePath = [&](const QString& text) {
            auto* input = item("externalPlayerExecutable-potplayer");
            input->forceActiveFocus(); QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
            if (text.isEmpty()) QTest::keyClick(window, Qt::Key_Backspace);
            else { QInputMethodEvent commit; commit.setCommitString(text); QCoreApplication::sendEvent(window, &commit); }
            QCoreApplication::processEvents();
        };
        typePath("relative.exe"); QVERIFY(item("saveExternalPlayers")->isEnabled());
        QVERIFY(click("saveExternalPlayers")); QVERIFY(dialog->property("visible").toBool());
        QVERIFY(!draft->issue().isEmpty()); QVERIFY(store->current().executable.isEmpty());
        QVERIFY(!item("externalPlayerRowIssue-potplayer"));
        QCOMPARE(item("externalPlayerValidation-potplayer")->property("text").toString(), draft->issue());
        QCOMPARE(item("externalPlayerExecutable-potplayer")->property("text").toString(), QString("relative.exe"));
        typePath(""); QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(draft->issue().isEmpty()); QVERIFY(!draft->dirty());
        QVERIFY(item("saveExternalPlayers")->isEnabled());
        QVERIFY(click("saveExternalPlayers")); QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(store->current().executable.isEmpty());
        QVERIFY(click("manageExternalPlayers")); QTRY_VERIFY(dialog->property("opened").toBool());
        typePath("  \"" + exe + "\"  ");
        QTest::keyClick(window, Qt::Key_Return); // Validate without leaving the field.
        QVERIFY(draft->issue().isEmpty()); QVERIFY(store->current().executable.isEmpty());
        QCOMPARE(item("externalPlayerExecutable-potplayer")->property("text").toString(), QFileInfo(exe).canonicalFilePath());
        QVERIFY(click("saveExternalPlayers"));
        QTRY_VERIFY(!dialog->property("visible").toBool()); QCOMPARE(store->current().executable, QFileInfo(exe).canonicalFilePath());
        QVERIFY(item("manageExternalPlayers")->hasActiveFocus());
        QVERIFY(click("manageExternalPlayers")); QTRY_VERIFY(dialog->property("opened").toBool());
        typePath(""); QVERIFY(click("saveExternalPlayers"));
        QTRY_VERIFY(!dialog->property("visible").toBool()); QVERIFY(store->current().executable.isEmpty());
        { ExternalPlayerStore loaded(directory.path()); QVERIFY(loaded.current().executable.isEmpty()); }
        QVERIFY(click("manageExternalPlayers")); QTRY_VERIFY(dialog->property("opened").toBool());
        typePath(exe); QVERIFY(click("saveExternalPlayers")); QTRY_VERIFY(!dialog->property("visible").toBool());
        const auto evidence = qEnvironmentVariable("DANMAKU_VIDEO_UI_ARTIFACTS");
        for (const auto& theme : {QString("light"), QString("dark")}) {
            settings->setValue("theme", theme); QTest::qWait(80);
            QVERIFY(click("manageExternalPlayers")); QTRY_VERIFY(dialog->property("opened").toBool());
            QTest::qWait(80);
            auto* scroll = item("externalPlayerScrollView"); auto* bar = item("externalPlayerScrollBar"); QVERIFY(scroll && bar);
            auto* flick = scroll->property("contentItem").value<QQuickItem*>(); QVERIFY(flick);
            const bool overflowing = flick->property("contentHeight").toDouble() > flick->height() + 1;
            // Test the complete viewport and margins with both wheel event forms.
            auto* body = scroll->parentItem(); QVERIFY(body);
            const auto middle = scroll->y() + scroll->height()/2;
            const QList<QPoint> points{scroll->mapToScene(QPointF(scroll->width()/2, scroll->height()/2)).toPoint(),
                body->mapToScene(QPointF(2, middle)).toPoint(),
                bar->mapToScene(QPointF(-4, bar->height()/2)).toPoint(),
                bar->mapToScene(QPointF(bar->width()/2, bar->height()/2)).toPoint(),
                body->mapToScene(QPointF(body->width()-2, middle)).toPoint()};
            for (const auto& point : points) for (bool pixel : {false, true}) {
                flick->setProperty("contentY", 0);
                QWheelEvent wheel(QPointF(point), window->mapToGlobal(point), pixel ? QPoint(0,-35) : QPoint(),
                    pixel ? QPoint() : QPoint(0,-120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(window, &wheel);
                // A discrete step waits for the scene graph's next animation tick.
                // Pixel deltas must still take effect synchronously.
                if (!overflowing) {
                    QVERIFY(!bar->property("wheelMoving").toBool());
                    QCOMPARE(flick->property("contentY").toDouble(), 0.0);
                } else if (pixel) {
                    QCOMPARE(flick->property("contentY").toDouble(), std::min(35.0,
                        flick->property("contentHeight").toDouble() - flick->height()));
                } else {
                    QTRY_VERIFY_WITH_TIMEOUT(flick->property("contentY").toDouble() > 0, 500);
                }
            }
            if (overflowing) {
                flick->setProperty("contentY", 0); bar->setProperty("active", true); QTest::qWait(80);
                auto* grip = bar->property("contentItem").value<QQuickItem*>(); QVERIFY(grip);
                const auto thumb = grip->mapToScene(grip->boundingRect().center()).toPoint();
                QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, thumb);
                QTest::mouseMove(window, thumb + QPoint(0, 60), 50);
                QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, thumb + QPoint(0, 60));
                QVERIFY(flick->property("contentY").toDouble() > 0);
            }
            flick->setProperty("contentY", 0);
            if (!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(window->grabWindow().save(evidence + "/presets-" + theme + ".png")); }
            QVERIFY(click("cancelExternalPlayers")); QTRY_VERIFY(!dialog->property("visible").toBool());
        }
        QVERIFY(click("manageExternalPlayers")); QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(item("externalPlayerExecutable-vlc"));
        QVERIFY(click("defaultPlayer-vlc")); QVERIFY(click("saveExternalPlayers"));
        QTRY_VERIFY(!dialog->property("visible").toBool()); QCOMPARE(store->selectedId(), QString("vlc"));
        QVERIFY(qobject_cast<VideoOpenService*>(backend.videoOpen())->synchronizes());
        QVERIFY(click("manageExternalPlayers")); QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(click("defaultPlayer-potplayer")); QVERIFY(click("saveExternalPlayers"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(click("manageExternalPlayers")); QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(click("cancelExternalPlayers")); QTRY_VERIFY(!dialog->property("visible").toBool());
        QStringList candidates;
        for (int i = 0; i < 16; ++i) {
            const auto folder = directory.filePath(QString("installation-%1").arg(i)); QVERIFY(QDir().mkdir(folder));
            const auto path = QDir(folder).filePath("PotPlayerMini64.exe"); QVERIFY(QFile::copy(exe, path)); candidates.append(path);
        }
        auto* pane = draft->parent();
        draft = new ExternalPlayerDraft(store, pane, [candidates] { return candidates; });
        QVERIFY(pane->setProperty("editor", QVariant::fromValue(static_cast<QObject*>(draft))));
        QVERIFY(click("manageExternalPlayers")); QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(click("discoverPlayerButton-potplayer")); QCOMPARE(draft->candidates().size(), 16);
        QVERIFY(!draft->dirty()); QCOMPARE(store->current().executable, QFileInfo(exe).canonicalFilePath());
        auto* combo = item("externalPlayerCandidates-potplayer"); QVERIFY(combo && combo->isVisible());
        combo->forceActiveFocus(); QTest::qWait(80); QTest::keyClick(window, Qt::Key_F4);
        auto* popup = combo->property("popup").value<QObject*>(); QVERIFY(popup);
        QTRY_VERIFY(popup->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_End); QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!popup->property("visible").toBool()); QCOMPARE(combo->property("currentIndex").toInt(), 15);
        QVERIFY(click("useDiscoveredPlayer-potplayer")); QVERIFY(draft->dirty());
        QCOMPARE(draft->editing().value("executable").toString(), QFileInfo(candidates.last()).canonicalFilePath());
        QCOMPARE(store->current().executable, QFileInfo(exe).canonicalFilePath());
        draft->chooseExecutable(directory.filePath("invalid.exe")); QVERIFY(!draft->issue().isEmpty());
        QCOMPARE(draft->editing().value("executable").toString(), QFileInfo(candidates.last()).canonicalFilePath());
        window->setProperty("selectedPage", 0); QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(store->profiles().size(), 3); QVERIFY(!draft->dirty());
        QCOMPARE(warnings.size(), 0); backend.stop(); window->close();
    }

void UiWorkflowTests::videoDropWorkflow() {
        QTemporaryDir directory;
        const auto touch = [&](const QString& name) {
            QFile file(directory.filePath(name));
            if (!file.open(QIODevice::WriteOnly)) return QString();
            file.write(name.endsWith(".exe") ? playerExecutableFixture() : QByteArray("fixture")); file.close(); return file.fileName();
        };
        const auto exe = touch("PotPlayerMini64.exe");
        const auto videoFile = touch(QStringLiteral("Test - 01 [% & #].mp4"));
        int launches = 0;
        VideoOpenService::Hooks hooks{[&] { return exe; }, [](const QString&) { return QString(); },
            [&](const QString&, const QStringList& args) {
                if (args != QStringList{QFileInfo(videoFile).canonicalFilePath(), "/new"}) return QString("bad arguments");
                ++launches; return QString();
            }};
        ExternalPlayerStore presets(directory.path());
        QVERIFY(presets.saveDraft(presets.profiles(), "potplayer", presets.revision()).value("ok").toBool());
        AppController backend(directory.path(), nullptr, {}, directory.filePath("cache"), {}, {}, {}, hooks);
        auto* settings = qobject_cast<SettingsStore*>(backend.settings()); settings->setDanmakuServers({});
        qobject_cast<AnimeMetadataService*>(backend.metadata())->setBaseUrl("http://127.0.0.1:1");
        auto* monitor = backend.findChild<MediaMonitor*>();
        disconnect(monitor, &MediaMonitor::sampleReceived, &backend, nullptr);
        auto* video = qobject_cast<VideoOpenService*>(backend.videoOpen());
        QQmlApplicationEngine engine; QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        window->show(); QVERIFY(QTest::qWaitForWindowExposed(window)); QTest::qWait(80);
        // A cursor left over a navigation button by a previous test opens a tooltip.
        // Keep it on the empty title bar so this test exercises the unobstructed drop target.
        QTest::mouseMove(window, QPoint(window->width() / 2, 16));
        auto* drop = window->findChild<QQuickItem*>("videoDropArea"); QVERIFY(drop);
        QTRY_VERIFY(drop->isEnabled());
        auto* feedback = window->findChild<QQuickItem*>("videoDropOverlay"); QVERIFY(feedback);
        auto* home = window->findChild<QObject*>("homePage"); QVERIFY(home);
        QVERIFY(!home->findChild<QObject*>("openVideoButton"));
        QCOMPARE(drop->mapToScene(QPointF()), QPointF());
        QCOMPARE(drop->size(), window->size());
        const auto evidence = qEnvironmentVariable("DANMAKU_VIDEO_UI_ARTIFACTS");
        if (!evidence.isEmpty()) QVERIFY(QDir().mkpath(evidence));
        QMimeData previewMime; previewMime.setUrls({QUrl::fromLocalFile(videoFile)});
        const auto leave = [&] {
            QDragLeaveEvent event; QCoreApplication::sendEvent(window, &event);
        };
        const auto enter = [&](QPoint point) {
            QDragEnterEvent event(point, Qt::CopyAction, &previewMime, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(window, &event);
        };
        // All main-window areas remain the same target while the UI is captured.
        for (int pageIndex = 0; pageIndex < 6; ++pageIndex) {
            window->setProperty("selectedPage", pageIndex); QTest::qWait(30);
            enter(QPoint(20, 20));
            QVERIFY(feedback->property("dragActive").toBool()); QVERIFY(drop->isEnabled());
            QCOMPARE(feedback->property("fileName").toString(), QFileInfo(videoFile).fileName());
            for (const auto& point : {QPoint(20, 150), QPoint(window->width() / 2, 22),
                    QPoint(window->width() - 24, 20), QPoint(window->width() / 2, window->height() / 2),
                    QPoint(window->width() - 3, window->height() - 3)}) {
                QDragMoveEvent event(point, Qt::CopyAction, &previewMime, Qt::LeftButton, Qt::NoModifier);
                QCoreApplication::sendEvent(window, &event);
                QVERIFY(feedback->property("dragActive").toBool());
            }
            QTest::qWait(180);
            QCOMPARE(feedback->property("blurLoaded").toBool(), feedback->property("blurSupported").toBool());
            QCOMPARE(launches, 0);
            leave();
            QVERIFY(!feedback->property("dragActive").toBool());
            QTRY_VERIFY(!feedback->property("blurLoaded").toBool());
            QTRY_VERIFY(!window->findChild<QObject*>("videoDropSnapshot"));
        }
        window->setProperty("selectedPage", 0); window->resize(800, 600); QTest::qWait(80);
        for (const auto& theme : {QString("light"), QString("dark")}) {
            settings->setValue("theme", theme); QTest::qWait(180);
            if (!evidence.isEmpty()) QVERIFY(window->grabWindow().save(evidence + "/home-" + theme + ".png"));
            // Wait for transient overlays to close after changing the theme before sending a drag.
            QTRY_VERIFY(drop->isEnabled());
            enter(QPoint(20, 120));
            QVERIFY(feedback->property("dragActive").toBool());
            QTest::qWait(200);
            if (!evidence.isEmpty()) QVERIFY(window->grabWindow().save(evidence + "/drag-" + theme + ".png"));
            if (feedback->property("blurSupported").toBool()) {
                auto* snapshot = window->findChild<QObject*>("videoDropSnapshot"); QVERIFY(snapshot);
                QVERIFY(!snapshot->property("live").toBool());
                const auto texture = snapshot->property("textureSize").toSize();
                QVERIFY(texture.width() <= 1600 && texture.height() <= 1600);
                auto* heading = home->findChild<QQuickItem*>("pageHeading"); QVERIFY(heading);
                const auto original = heading->property("text");
                const auto frozen = window->grabWindow();
                heading->setProperty("text", QStringLiteral("背景已经更新但拖放截图保持冻结"));
                QTest::qWait(160);
                const QRect strip(0, 80, std::min(600, frozen.width()), 60);
                QCOMPARE(window->grabWindow().copy(strip), frozen.copy(strip));
                heading->setProperty("text", original);
            }
            QVERIFY(feedback->property("dragActive").toBool());
            // A shared tooltip can appear under a stationary pointer while
            // resizing. It must not behave like an interactive popup.
            QQmlExpression tip(qmlContext(feedback), feedback, "ToolTip.show('resize', 5000)");
            tip.evaluate();
            QVERIFY2(!tip.hasError(), qPrintable(tip.error().toString()));
            QQmlExpression tipVisible(qmlContext(feedback), feedback, "ToolTip.toolTip.visible");
            QTRY_VERIFY(tipVisible.evaluate().toBool());
            window->resize(1080, 760);
            QTest::qWait(80);
            QTRY_COMPARE(drop->size(), QSizeF(window->size()));
            QQmlExpression layers(qmlContext(feedback), feedback,
                "Overlay.overlay.children.filter(item => item.visible).map(item => String(item)).join(', ')");
            QVERIFY2(feedback->property("dragActive").toBool(),
                qPrintable(QString("enabled=%1 engaged=%2 layers=%3").arg(drop->isEnabled())
                    .arg(feedback->property("engaged").toBool()).arg(layers.evaluate().toString())));
            QQmlExpression hideTip(qmlContext(feedback), feedback, "ToolTip.hide()");
            hideTip.evaluate();
            QVERIFY(!hideTip.hasError());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!feedback->property("dragActive").toBool());
            QTRY_VERIFY(!feedback->property("blurLoaded").toBool()); leave();
            window->resize(800, 600);
        }
        enter(QPoint(20, 120)); QVERIFY(feedback->property("dragActive").toBool());
        window->hide(); QVERIFY(!feedback->property("dragActive").toBool());
        QVERIFY(!feedback->property("blurLoaded").toBool()); leave();
        window->show(); QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(drop->isEnabled());
        const auto dropAt = [&](const QList<QUrl>& urls, Qt::DropActions actions = Qt::CopyAction) {
            QMimeData mime; mime.setUrls(urls);
            const QPoint pos(20, 20); // Drop on the sidebar/brand area, outside page content.
            QDragEnterEvent enter(pos, actions, &mime, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(window, &enter);
            QDropEvent event(pos, actions, &mime, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(window, &event);
        };
        dropAt({QUrl::fromLocalFile(videoFile)}, Qt::MoveAction); QCOMPARE(launches, 0);
        QVERIFY(!feedback->property("dragActive").toBool());
        dropAt({QUrl::fromLocalFile(videoFile), QUrl::fromLocalFile(videoFile)}); QCOMPARE(launches, 0);
        QVERIFY(!feedback->property("dragActive").toBool());
        dropAt({QUrl::fromLocalFile(videoFile)}); QCOMPARE(launches, 1); QVERIFY(video->pending());
        MediaSample before; before.id = "PotPlayerMini64.exe"; before.generation = monitor->generation();
        before.observedAt = MediaMonitor::monotonicSeconds();
        QVERIFY(QMetaObject::invokeMethod(&backend, "onSample", Qt::DirectConnection, Q_ARG(MediaSample, before)));
        QCOMPARE(launches, 1);
        QVERIFY(!feedback->property("dragActive").toBool()); QVERIFY(!feedback->property("blurLoaded").toBool());
        QCOMPARE(window->property("currentPageName").toString(), QString("player"));
        QTRY_VERIFY(!window->property("navigationRunning").toBool());
        auto* page = window->findChild<QObject*>("playerPage"); QVERIFY(page);
        auto* cancel = page->findChild<QQuickItem*>("cancelVideoOpenButton"); QVERIFY(cancel); QVERIFY(cancel->isVisible());
        cancel->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(!video->pending());
        // The actual window overlay must suppress drops into an open popup.
        auto* recovery = window->findChild<QObject*>("mediaMatchingRecoveryDialog"); QVERIFY(recovery);
        QVERIFY(QMetaObject::invokeMethod(recovery, "open")); QTest::qWait(80);
        QVERIFY(!drop->isEnabled()); dropAt({QUrl::fromLocalFile(videoFile)}); QCOMPARE(launches, 1);
        QVERIFY(QMetaObject::invokeMethod(recovery, "close")); QTRY_VERIFY_WITH_TIMEOUT(drop->isEnabled(), 1500);
        for (const auto& theme : {QString("light"), QString("dark")}) {
            settings->setValue("theme", theme); window->resize(800, 600);
            window->setProperty("selectedPage", 3); QTRY_VERIFY(!window->property("navigationRunning").toBool());
            auto* manage = window->findChild<QQuickItem*>("manageExternalPlayers"); QVERIFY(manage); QVERIFY(manage->isVisible());
            QCOMPARE(qobject_cast<ExternalPlayerStore*>(backend.players())->current().executable, QFileInfo(exe).canonicalFilePath());
            if (!evidence.isEmpty()) {
                QVERIFY(QDir().mkpath(evidence));
                QVERIFY(window->grabWindow().save(evidence + "/settings-" + theme + ".png"));
            }
        }
        QCOMPARE(warnings.size(), 0);
        backend.stop(); window->close();
    }
