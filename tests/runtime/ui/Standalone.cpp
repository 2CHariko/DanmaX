#include "../UiWorkflowTests.h"

void UiWorkflowTests::standaloneMenusControlsAndTaskDialogs() {
        QTemporaryDir directory;
        const auto xml = directory.filePath("standalone.xml");
        { QFile file(xml); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("<i><d p=\"0,1,25,16777215\">first</d><d p=\"50,1,25,16777215\">later</d></i>"); }
        const auto video = directory.filePath("video.avi"), executable = directory.filePath("PotPlayerMini64.exe");
        { QFile file(video); QVERIFY(file.open(QIODevice::WriteOnly)); file.write("fixture"); }
        { QFile file(executable); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(playerExecutableFixture()); }
        auto cached = parseOnlineDanmaku(R"({"comments":[{"p":"0,1,16777215,u","m":"cached"}]})");
        for (int i = 0; i < 24; ++i) {
            cached.metadata = {{"server", "https://offline.test"}, {"animeId", "42"}, {"episodeId", QString::number(i + 1)},
                {"animeTitle", QString("独立缓存 %1").arg(i)}, {"episodeTitle", "第1话"}, {"downloadedAt", "2026-10-17T00:00:00.000Z"}};
            QVERIFY(saveCachedDanmaku(directory.filePath("cache/danmaku"), cached).isEmpty());
        }
        VideoOpenService::Hooks hooks{[=] { return executable; }, [](const QString&) { return QString(); },
            [](const QString&, const QStringList&) { return QString(); }};
        ExternalPlayerStore presets(directory.filePath("data"));
        QVERIFY(presets.saveDraft(presets.profiles(), "potplayer", presets.revision()).value("ok").toBool());
        AppController backend(directory.filePath("data"), nullptr, {}, directory.filePath("cache"), {}, {}, {}, hooks);
        auto* settings = qobject_cast<SettingsStore*>(backend.settings()); settings->setDanmakuServers({}); settings->setValue("micaEnabled", false);
        qobject_cast<AnimeMetadataService*>(backend.metadata())->setBaseUrl("http://127.0.0.1:1");
        QQmlApplicationEngine engine; QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}, {"selectedPage", 1}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty()); auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        window->show(); QVERIFY(QTest::qWaitForWindowExposed(window));
        std::function<QQuickItem*(QQuickItem*, const QString&)> find = [&](QQuickItem* parent, const QString& name) -> QQuickItem* {
            if (parent->objectName() == name) return parent;
            for (auto* child : parent->childItems()) if (auto* result = find(child, name)) return result;
            return nullptr;
        };
        const auto key = [&](QQuickItem* item) { QVERIFY(item); item->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space); };
        auto* bar = find(window->contentItem(), "nowPlayingBar"); QVERIFY(bar);
        QVariant formatted;
        QVERIFY(QMetaObject::invokeMethod(bar, "time", Q_RETURN_ARG(QVariant, formatted), Q_ARG(QVariant, 3661)));
        QCOMPARE(formatted.toString(), QString("1:01:01"));
        // A late replacement result must not navigate back to the player.
        auto* replacement = window->findChild<QObject*>("playbackXmlPicker");
        QVERIFY(replacement);
        QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, 0)));
        QVERIFY(replacement->setProperty("selectedFile", QUrl::fromLocalFile(xml)));
        QVERIFY(QMetaObject::invokeMethod(replacement, "accepted"));
        QCOMPARE(window->property("selectedPage").toInt(), 0);
        QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, 1)));
        for (const int width : {800, 1080, 1600}) {
            window->resize(width, 760); QTest::qWait(40);
            auto* toggle = find(bar, "nowPlayingToggle"); QVERIFY(toggle);
            const auto middle = toggle->mapToScene(QPointF(toggle->width() / 2, toggle->height() / 2));
            QVERIFY(std::abs(middle.x() - window->width() / 2.0) < 1);
            auto* actions = find(bar, "nowPlayingMore"); QVERIFY(actions);
            QVERIFY(actions->mapToScene(QPointF(actions->width(), 0)).x() <= window->width());
        }
        window->resize(1080, 760); QTest::qWait(40);
        key(find(bar, "nowPlayingMore"));
        auto* more = bar->findChild<QObject*>("nowPlayingMoreMenu"); QVERIFY(more); QTRY_VERIFY(more->property("opened").toBool());
        auto* entry = more->findChild<QQuickItem*>("openStandaloneDanmaku"); QVERIFY(entry);
        key(entry);
        auto* picker = window->findChild<QObject*>("standaloneXmlPicker"); QVERIFY(picker); QTRY_VERIFY(picker->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(picker, "reject")); QTRY_VERIFY(!picker->property("visible").toBool());
        auto* now = qobject_cast<NowPlayingModel*>(backend.nowPlaying()); QVERIFY(!now->active());
        QVERIFY(picker->setProperty("selectedFile", QUrl::fromLocalFile(xml)));
        QVERIFY(QMetaObject::invokeMethod(picker, "accepted")); QTRY_VERIFY(now->standalone()); QTRY_COMPARE(now->count(), 2);
        QCOMPARE(now->title(), QString("standalone.xml")); QVERIFY(now->subtitle().contains("独立"));
        auto* toggle = find(bar, "nowPlayingToggle"); QVERIFY(toggle->isEnabled()); key(toggle); QVERIFY(!now->playing());
        now->seek(4); QCOMPARE(now->position(), 4.0);
        const auto currentContext = now->contextId();
        QVERIFY(QMetaObject::invokeMethod(picker, "accepted")); QTest::qWait(60);
        QCOMPARE(now->contextId(), currentContext); QCOMPARE(now->position(), 4.0); QVERIFY(!now->openingStandalone());
        auto* seek = find(bar, "nowPlayingSeek"); QVERIFY(seek && seek->isEnabled()); QTRY_COMPARE(seek->property("value").toDouble(), 4.0);
        for (int page : {0, 5, 1}) { QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, page))); QVERIFY(now->standalone()); QCOMPARE(now->position(), 4.0); }
        // Navigation changes page focus/layout. Wait for an actual UI frame
        // before sending the next keyboard action, as a user would observe it.
        QSignalSpy navigationFrame(window, &QQuickWindow::afterAnimating);
        QTRY_VERIFY(!navigationFrame.isEmpty());
        auto* sourceButton = find(bar, "nowPlayingDanmaku"); QVERIFY(sourceButton && sourceButton->isEnabled());
        sourceButton->forceActiveFocus(); QTRY_COMPARE(window->activeFocusItem(), sourceButton);
        key(sourceButton);
        auto* menu = bar->findChild<QObject*>("nowPlayingDanmakuMenu"); QVERIFY(menu); QTRY_VERIFY(menu->property("opened").toBool());
        key(menu->findChild<QQuickItem*>("selectCachedDanmaku"));
        auto* cacheDialog = window->findChild<QObject*>("cachedDanmakuDialog"); QVERIFY(cacheDialog); QTRY_VERIFY(cacheDialog->property("opened").toBool());
        QCOMPARE(cacheDialog->property("media").value<QObject*>(), backend.standalone());
        auto* content = cacheDialog->property("contentItem").value<QQuickItem*>(); QVERIFY(content);
        auto* list = find(content, "cachedDanmakuList"); auto* scrollbar = find(content, "cacheVerticalScrollBar"); QVERIFY(list && scrollbar);
        QTRY_COMPARE(list->property("count").toInt(), 24);
        auto* outer = content->property("contentItem").value<QObject*>(); QVERIFY(outer); checkWheelMargins(window, scrollbar, list, outer);
        list->setProperty("contentY", 0); QTest::qWait(40); key(find(content, "loadCachedDanmaku"));
        QTRY_COMPARE(now->count(), 1); QTRY_VERIFY(!cacheDialog->property("visible").toBool());
        QVERIFY(now->standalone()); QVERIFY(!now->playing()); QCOMPARE(now->position(), 4.0);
        now->searchDanmaku(); auto* search = window->findChild<QObject*>("standaloneDanmakuSearchDialog"); QVERIFY(search);
        QTRY_VERIFY(search->property("opened").toBool());
        auto* searchContent = search->property("contentItem").value<QQuickItem*>(); QVERIFY(searchContent);
        auto* searchBar = find(window->contentItem(), "standaloneSearchVerticalScrollBar"); QVERIFY(searchBar);
        auto* searchFlick = searchContent->property("contentItem").value<QObject*>(); QVERIFY(searchFlick);
        const auto searchHeight = search->property("height");
        const auto shortViewport = std::max(24.0, std::min(80.0, searchFlick->property("contentHeight").toDouble() / 2));
        search->setProperty("height", searchHeight.toDouble() - searchContent->height() + shortViewport); QTest::qWait(60);
        checkWheelMargins(window, searchBar, searchFlick);
        search->setProperty("height", searchHeight); QTest::qWait(60);
        const auto output = qEnvironmentVariable("DANMAKU_STANDALONE_ARTIFACTS");
        for (const auto& theme : {QString("light"), QString("dark")}) {
            settings->setValue("theme", theme); QTest::qWait(80);
            if (!output.isEmpty()) { QDir().mkpath(output); QVERIFY(window->grabWindow().save(output + "/search-" + theme + ".png")); }
        }
        auto* cancelSearch = search->findChild<QQuickItem*>("cancelStandaloneSearch"); QVERIFY(cancelSearch); cancelSearch->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Escape); QTRY_VERIFY(!search->property("visible").toBool()); QVERIFY(now->standalone());
        now->searchDanmaku(); QTRY_VERIFY(search->property("opened").toBool()); now->endPlayback(); QTRY_VERIFY(!search->property("visible").toBool());
        QVERIFY(!now->active());
        now->openStandalone(xml); QTRY_VERIFY(now->standalone());
        QVERIFY(QMetaObject::invokeMethod(cacheDialog, "choose")); QTRY_VERIFY(cacheDialog->property("opened").toBool());
        qobject_cast<MediaSession*>(backend.media())->openVideo(video);
        QTRY_VERIFY(!cacheDialog->property("visible").toBool()); QVERIFY(now->video()); QVERIFY(!now->standalone());
        now->endPlayback(); now->openStandalone(xml); QTRY_VERIFY(now->standalone()); now->togglePlayback();
        for (const auto& theme : {QString("light"), QString("dark")}) {
            settings->setValue("theme", theme); QTest::qWait(80);
            if (!output.isEmpty()) QVERIFY(window->grabWindow().save(output + "/playback-" + theme + ".png"));
        }
        key(find(bar, "nowPlayingMore")); QTRY_VERIFY(more->property("opened").toBool());
        auto* stop = more->findChild<QQuickItem*>("stopPlayback"); QVERIFY(stop); QCOMPARE(stop->property("text").toString(), QString("结束独立弹幕播放"));
        key(stop); QVERIFY(!now->active()); QVERIFY(!backend.running());
        QStringList errors; for (const auto& signal : warnings) for (const auto& error : qvariant_cast<QList<QQmlError>>(signal.first())) errors << error.toString();
        QVERIFY2(warnings.isEmpty(), qPrintable(errors.join('\n'))); window->close();
    }
