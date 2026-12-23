#include "../UiWorkflowTests.h"

void UiWorkflowTests::homePageWorkflow() {
        QTemporaryDir directory;
        const auto cache = directory.filePath("cache");
        QVERIFY(QDir().mkpath(cache + "/metadata"));
        QImage poster(60, 90, QImage::Format_RGB32);
        poster.fill(QColor("#008080"));
        const auto posterPath = directory.filePath("poster.png");
        QVERIFY(poster.save(posterPath));
        const auto cover = QUrl::fromLocalFile(posterPath).toString();
        QJsonArray calendar;
        for (int day = 1; day <= 7; ++day) {
            calendar.append(QJsonObject{{"weekday", QJsonObject{{"id", day}}}, {"items", QJsonArray{
                QJsonObject{{"id", 123}, {"name_cn", "回归番剧"}, {"rating", QJsonObject{{"score", 8.2}}},
                    {"images", QJsonObject{{"large", cover}}}}}}});
        }
        QFile calendarFile(cache + "/metadata/calendar.json");
        QVERIFY(calendarFile.open(QIODevice::WriteOnly));
        calendarFile.write(QJsonDocument(calendar).toJson());
        calendarFile.close();
        auto cached = parseOnlineDanmaku(R"({"comments":[{"p":"1,1,16777215,user","m":"hello"}]})");
        cached.metadata = {{"server", "https://example.test"}, {"animeId", "42"}, {"episodeId", "42001"},
            {"animeTitle", "回归番剧"}, {"episodeTitle", "第1话"}, {"imageUrl", cover}, {"downloadedAt", "2026-10-14T00:00:00.000Z"}};
        QVERIFY(saveCachedDanmaku(cache + "/danmaku", cached).isEmpty());
        cached.metadata["episodeId"] = "42002";
        QVERIFY(saveCachedDanmaku(cache + "/danmaku", cached).isEmpty());
        QFile damaged(cache + "/danmaku/" + QString(64, 'f') + ".json");
        QVERIFY(damaged.open(QIODevice::WriteOnly)); damaged.write("broken"); damaged.close();

        QTcpServer server;
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            while (server.hasPendingConnections()) {
                auto* socket = server.nextPendingConnection();
                auto bytes = std::make_shared<QByteArray>();
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                connect(socket, &QTcpSocket::readyRead, &server, [&, socket, bytes] {
                    bytes->append(socket->readAll());
                    if (!bytes->contains("\r\n\r\n")) return;
                    disconnect(socket, &QTcpSocket::readyRead, &server, nullptr);
                    QByteArray body;
                    if (bytes->contains("/calendar")) body = QJsonDocument(calendar).toJson();
                    else if (bytes->contains("/p1/subjects/123/episodes"))
                        body = R"({"data":[{"subjectID":123,"id":901,"sort":9,"nameCN":"第9话 冒险","type":0},{"subjectID":123,"id":902,"sort":1,"type":2}],"total":2})";
                    else {
                        QJsonArray tags;
                        for (int i = 0; i < 18; ++i) tags.append(QJsonObject{{"name", QString("Tag %1").arg(i)}});
                        tags.append(QJsonObject{{"name", QStringLiteral("用于验证窄窗口与放大文字时自动换行的超长标签").repeated(5)}});
                        body = QJsonDocument(QJsonObject{{"id", 123}, {"name_cn", "回归番剧"},
                        {"meta_tags", QJsonArray{"日本"}}, {"tags", tags},
                        {"summary", QStringLiteral("用于验证详情滚动与键盘操作的剧情简介。\n").repeated(40)},
                        {"images", QJsonObject{{"large", cover}}}}).toJson();
                    }
                    socket->write("HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    socket->disconnectFromHost();
                });
            }
        });
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        AppController backend(directory.filePath("data"), nullptr, {}, cache);
        auto* metadata = qobject_cast<AnimeMetadataService*>(backend.metadata());
        metadata->setBaseUrl(QString("http://127.0.0.1:%1").arg(server.serverPort()));
        auto* library = qobject_cast<DanmakuLibrary*>(backend.library());
        library->setServers({});
        QTRY_VERIFY(!library->scanning());
        auto* settings = qobject_cast<SettingsStore*>(backend.settings());
        settings->setValue("micaEnabled", false);
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* home = window->findChild<QQuickItem*>("homePage");
        QVERIFY(home);
        QCOMPARE(home->property("recentWatchedList").toList().size(), 1);
        std::function<QQuickItem*(QQuickItem*, const QString&)> find = [&](QQuickItem* parent, const QString& name) -> QQuickItem* {
            if (parent->objectName() == name) return parent;
            for (auto* child : parent->childItems()) if (auto* result = find(child, name)) return result;
            return nullptr;
        };
        QVERIFY(!settings->values()["homeShowChineseAnime"].toBool());
        QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, 3)));
        QTRY_VERIFY(!window->property("navigationRunning").toBool());
        auto* homeSwitch = find(window->contentItem(), "homeShowChineseAnimeSwitch"); QVERIFY(homeSwitch);
        homeSwitch->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(settings->values()["homeShowChineseAnime"].toBool());
        homeSwitch->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(!settings->values()["homeShowChineseAnime"].toBool());
        QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, 0)));
        QTRY_VERIFY(!window->property("navigationRunning").toBool());
        QQuickItem* cachedCard = nullptr;
        QQuickItem* weeklyCard = nullptr;
        std::function<void(QQuickItem*)> collect = [&](QQuickItem* item) {
            if (item->objectName() == "animeCard") {
                QCOMPARE(item->property("cardTitle").toString(), QStringLiteral("回归番剧"));
                QCOMPARE(item->property("cardCover").toString(), cover);
                if (!item->property("animeData").toMap().value("key").toString().isEmpty()) cachedCard = item;
                else weeklyCard = item;
            }
            for (auto* child : item->childItems()) collect(child);
        };
        QTest::qWait(100);
        QTRY_VERIFY(!metadata->homeClassifying());
        collect(home);
        QVERIFY(cachedCard && weeklyCard);
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/home-fix/") +
            (qEnvironmentVariable("QT_QUICK_BACKEND") == "software" ? QStringLiteral("software") : QStringLiteral("native")) +
            (qEnvironmentVariableIsSet("DANMAKU_UI_LARGE_TEXT") ? QStringLiteral("-scaled") : QString());
        QDir().mkpath(evidence);
        for (const auto& theme : {"light", "dark"}) {
            settings->setValue("theme", theme);
            for (int width : {520, 800, 1080}) {
                window->resize(width, width == 520 ? 480 : 760);
                QTest::qWait(70);
                auto* weekday = find(home, "weekday7");
                QVERIFY(weekday);
                const auto right = weekday->mapToItem(home, QPointF(weekday->width(), 0)).x();
                QVERIFY2(right <= home->width(), qPrintable(QString("weekday right %1 > home width %2").arg(right).arg(home->width())));
                auto* flick = home->property("contentItem").value<QObject*>();
                QVERIFY(flick);
                flick->setProperty("contentY", 0);
                QVERIFY(window->grabWindow().save(evidence + QString("/home-%1-%2-top.png").arg(theme).arg(width)));
                flick->setProperty("contentY", std::max(0.0, flick->property("contentHeight").toDouble() - home->height()));
                QVERIFY(flick->property("contentY").toDouble() > 0);
                QVERIFY(window->grabWindow().save(evidence + QString("/home-%1-%2-bottom.png").arg(theme).arg(width)));
            }
        }
        auto* weekday = find(home, "weekday7");
        QVERIFY(weekday);
        weekday->forceActiveFocus();
        const int previousDay = home->property("activeWeekday").toInt();
        QTest::keyClick(window, Qt::Key_Right);
        auto* monday = find(home, "weekday1");
        QVERIFY(monday && monday->hasActiveFocus());
        QCOMPARE(home->property("activeWeekday").toInt(), previousDay);
        QTest::keyClick(window, Qt::Key_Left);
        QVERIFY(weekday->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Space);
        QCOMPARE(home->property("activeWeekday").toInt(), 7);
        QVERIFY(QMetaObject::invokeMethod(cachedCard, "clicked"));
        QVERIFY(!backend.running()); QVERIFY(!qobject_cast<MediaSession*>(backend.media())->active());
        QVERIFY(!qobject_cast<MediaSession*>(backend.media())->error().isEmpty());
        QCOMPARE(window->property("currentPageName").toString(), QString("player"));
        QVERIFY(!find(window->contentItem(), "danmakuSourceTabs"));
        QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, 0)));
        QTRY_VERIFY(!window->property("navigationRunning").toBool());
        const auto originalSize = window->size();
        window->resize(800, 700);
        auto* status = find(window->contentItem(), "nowPlayingStatus");
        QVERIFY(status);
        QTRY_VERIFY(status->isVisible());
        QCOMPARE(status->property("text").toString(), qobject_cast<MediaSession*>(backend.media())->error());
        window->resize(originalSize);
        metadata->fetchDetail(123);
        QTRY_VERIFY(!metadata->loadingDetail());
        auto* dialog = home->findChild<QObject*>("animeDetailDialog");
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("opened").toBool());
        auto* tagContent = dialog->property("contentItem").value<QQuickItem*>(); QVERIFY(tagContent);
        auto* tagFlow = find(tagContent, "animeDetailTags"); QVERIFY(tagFlow);
        const auto tagCount = [&] {
            int count = 0;
            for (auto* item : tagFlow->childItems()) if (item->property("modelData").isValid() && item->isVisible()) ++count;
            return count;
        };
        auto* expandTags = find(tagContent, "animeDetailExpandTags"); QVERIFY(expandTags);
        const auto checkCollapsedTags = [&] {
            QVERIFY(tagCount() < 20);
            QVERIFY(expandTags->isVisible());
            QCOMPARE(expandTags->property("text").toString(), QStringLiteral("展开"));
            QCOMPARE(expandTags->parentItem(), tagFlow);
            QVERIFY(std::abs(expandTags->y()) < 1);
            QVERIFY(expandTags->x() + expandTags->width() <= tagFlow->width() + 1);
            qreal end = 0;
            for (auto* item : tagFlow->childItems()) {
                if (!item->property("modelData").isValid() || !item->isVisible()) continue;
                QVERIFY(std::abs(item->y()) < 1);
                QVERIFY(std::abs(item->height() - expandTags->height()) < 1);
                end = std::max(end, item->x() + item->width());
            }
            QVERIFY(expandTags->x() >= end);
            QVERIFY(tagFlow->height() <= expandTags->height() + 1);
        };
        QTest::qWait(80);
        checkCollapsedTags();
        for (const int width : {520, 800, 1080}) {
            window->resize(width, 760); QTest::qWait(80);
            checkCollapsedTags();
            auto* flick = tagContent->property("contentItem").value<QObject*>(); QVERIFY(flick);
            flick->setProperty("contentY", std::max(0.0, flick->property("contentY").toDouble() + tagFlow->mapToItem(tagContent, QPointF()).y() - 24));
            QTest::qWait(50);
            QVERIFY(window->grabWindow().save(evidence + QString("/tags-collapsed-%1.png").arg(width)));
        }
        expandTags->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(tagCount(), 20);
        QCOMPARE(expandTags->property("text").toString(), QStringLiteral("收起"));
        for (const auto& theme : {"light", "dark"}) {
            settings->setValue("theme", theme); window->resize(520, 600); QTest::qWait(80);
            for (auto* item : tagFlow->childItems()) if (item->property("modelData").isValid()) {
                QVERIFY(item->x() + item->width() <= tagFlow->width() + 1);
                const QString text = item->property("modelData").toString();
                if (!text.contains(QStringLiteral("超长标签")) && !text.contains(QStringLiteral("用于验证窄窗口")))
                    QVERIFY(std::abs(item->height() - expandTags->height()) < 1);
            }
            QQuickItem* lastTag = nullptr;
            for (auto* item : tagFlow->childItems())
                if (item->property("modelData").isValid()) lastTag = item;
            QVERIFY(lastTag);
            QVERIFY(expandTags->y() > lastTag->y() || expandTags->x() >= lastTag->x() + lastTag->width());
            auto* flick = tagContent->property("contentItem").value<QObject*>(); QVERIFY(flick);
            flick->setProperty("contentY", std::max(0.0, flick->property("contentY").toDouble() + tagFlow->mapToItem(tagContent, QPointF()).y() - 24));
            QTest::qWait(50);
            QVERIFY(window->grabWindow().save(evidence + QString("/tags-%1-minimum.png").arg(theme)));
        }
        expandTags->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        QTest::qWait(80);
        checkCollapsedTags();
        QVERIFY(expandTags->hasActiveFocus());
        const auto setTags = [&](const QString& tags) {
            QQmlExpression expression(qmlContext(dialog), dialog,
                QStringLiteral("detail = Object.assign({}, detail, {tags: %1})").arg(tags));
            expression.evaluate();
            QVERIFY2(!expression.hasError(), qPrintable(expression.error().toString()));
            QTest::qWait(80);
        };
        setTags(QStringLiteral("['TV', '日本']"));
        QCOMPARE(tagCount(), 2);
        QVERIFY(!expandTags->isVisible());
        setTags(QStringLiteral("['TV', '日本', 'J.C.STAFF', '漫画改', 'Passione', '2026', '轻改', '超长标签'.repeat(30)]"));
        checkCollapsedTags();
        for (auto* item : tagFlow->childItems()) {
            if (!item->property("modelData").isValid() || !item->isVisible()) continue;
            const QString text = item->property("modelData").toString();
            if (text == QStringLiteral("TV") || text == QStringLiteral("J.C.STAFF"))
                QVERIFY(std::abs(item->height() - expandTags->height()) < 1);
        }
        expandTags->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(expandTags->property("text").toString() == QStringLiteral("收起"));
        for (auto* item : tagFlow->childItems()) {
            if (!item->property("modelData").isValid() || !item->isVisible()) continue;
            const QString text = item->property("modelData").toString();
            if (text == QStringLiteral("TV") || text == QStringLiteral("J.C.STAFF"))
                QVERIFY(std::abs(item->height() - expandTags->height()) < 1);
        }
        expandTags->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        QTest::qWait(80);
        checkCollapsedTags();
        setTags(QStringLiteral("['超长标签'.repeat(100), 'TV', '日本']"));
        checkCollapsedTags();
        QCOMPARE(tagCount(), 0);
        expandTags->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(tagCount(), 3);
        expandTags->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(tagCount(), 0);
        setTags(QStringLiteral("[]"));
        QCOMPARE(tagCount(), 0);
        QVERIFY(!expandTags->isVisible());
        QQmlExpression restoreDetailBinding(qmlContext(dialog), dialog,
            QStringLiteral("detail = Qt.binding(function() { return page.metadata.currentDetail })"));
        restoreDetailBinding.evaluate();
        QVERIFY2(!restoreDetailBinding.hasError(), qPrintable(restoreDetailBinding.error().toString()));
        QTest::qWait(80);
        window->resize(1080, 760); QTest::qWait(80);
        QVERIFY(window->grabWindow().save(evidence + "/detail.png"));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(metadata->currentDetail().isEmpty());
        metadata->fetchDetail(123);
        QTRY_VERIFY(!metadata->loadingDetail());
        QTRY_VERIFY(dialog->property("opened").toBool());
        QTRY_VERIFY(!dialog->property("preparingEpisodes").toBool());
        auto* content = dialog->property("contentItem").value<QQuickItem*>();
        QVERIFY(content);
        auto* episode = find(content, "animeEpisode9");
        QVERIFY(episode);
        auto* detailFlick = content->property("contentItem").value<QQuickItem*>();
        QVERIFY(detailFlick);
        const auto wheelPosition = content->mapToScene(QPointF(content->width() / 2, content->height() / 2));
        QWheelEvent scroll(wheelPosition, window->mapToGlobal(wheelPosition.toPoint()), {}, QPoint(0, -120),
            Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &scroll);
        QTRY_VERIFY(detailFlick->property("contentY").toDouble() > 0);
        detailFlick->setProperty("contentY", std::max(0.0,
            detailFlick->property("contentHeight").toDouble() - content->height()));
        QVERIFY(window->grabWindow().save(evidence + "/detail-bottom.png"));
        detailFlick->setProperty("contentY", 0);
        const auto originalDetail = metadata->currentDetail();
        auto datedDetail = originalDetail;
        datedDetail["episodes"] = QVariantList{
            QVariantMap{{"sort", 9}, {"airDate", "2026-10-15"}},
            QVariantMap{{"sort", 10}, {"airDate", "2026-10-16"}, {"title", "Future episode"}},
            QVariantMap{{"sort", 11}, {"airDate", "2026-02-30"}},
            QVariantMap{{"sort", 12}, {"airDate", ""}}};
        dialog->setProperty("currentDate", "2026-10-15");
        dialog->setProperty("detail", datedDetail);
        QTRY_VERIFY(!dialog->property("preparingEpisodes").toBool());
        auto* futureEpisode = find(content, "animeEpisode10");
        QVERIFY(futureEpisode);
        QVERIFY(!futureEpisode->isEnabled());
        QVERIFY(find(content, "animeEpisode9")->isEnabled());
        QVERIFY(find(content, "animeEpisode11")->isEnabled());
        QVERIFY(find(content, "animeEpisode12")->isEnabled());
        QSignalSpy blockedSelection(dialog, SIGNAL(episodeSelected(QString,QString,double)));
        QVERIFY(blockedSelection.isValid());
        QTest::qWait(80);
        const auto futurePosition = futureEpisode->mapToScene(QPointF(futureEpisode->width() / 2, futureEpisode->height() / 2)).toPoint();
        struct CursorRestore { QPoint point; ~CursorRestore() { QCursor::setPos(point); } } restoreCursor{QCursor::pos()};
        QCursor::setPos(window->mapToGlobal(futurePosition));
        QTest::mouseMove(window, futurePosition);
        auto* futureHover = futureEpisode->parentItem()->findChild<QObject*>("animeEpisodeHover10");
        QVERIFY(futureHover);
        QTRY_VERIFY(futureHover->property("hovered").toBool());
        QQmlExpression tooltipVisible(qmlContext(futureEpisode->parentItem()), futureEpisode->parentItem(), "ToolTip.visible");
        QTRY_VERIFY(tooltipVisible.evaluate().toBool());
        QVERIFY(!tooltipVisible.hasError());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, futurePosition);
        QCOMPARE(blockedSelection.count(), 0);
        dialog->setProperty("currentDate", "2026-10-16");
        QVERIFY(futureEpisode->isEnabled());
        dialog->setProperty("detail", originalDetail);
        QTRY_VERIFY(!dialog->property("preparingEpisodes").toBool());
        episode = find(content, "animeEpisode9");
        QVERIFY(episode);
        QSignalSpy selected(home, SIGNAL(openDanmakuForAnime(QString,QString,double)));
        QVERIFY(selected.isValid());
        episode->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Space);
        QCOMPARE(selected.count(), 1);
        QCOMPARE(selected.first().at(1).toString(), QStringLiteral("第9话 冒险"));
        QCOMPARE(selected.first().at(2).toDouble(), 9.0);
        QCOMPARE(window->property("selectedPage").toInt(), 1);
        QVERIFY(!find(home, "homeOnlineSearch"));
        QVERIFY(!qobject_cast<MediaSession*>(backend.media())->active());
        QVERIFY(!qobject_cast<MediaSession*>(backend.media())->error().isEmpty());
        QVERIFY(!backend.running());
        backend.showOnlineDanmakuForAnime(QStringLiteral("回归番剧"));
        QCOMPARE(window->property("selectedPage").toInt(), 1);
        QStringList errors;
        for (const auto& signal : warnings)
            for (const auto& error : qvariant_cast<QList<QQmlError>>(signal.first())) errors << error.toString();
        QVERIFY2(warnings.isEmpty(), qPrintable(errors.join('\n')));
    }

void UiWorkflowTests::railScrollingAndEpisodeRanges() {
        QTemporaryDir directory;
        QTcpServer server; QVERIFY(server.listen(QHostAddress::LocalHost));
        const QString base = "http://127.0.0.1:" + QString::number(server.serverPort());
        int episodeRequests = 0, coverRequests = 0;
        QImage poster(140, 210, QImage::Format_RGB32); poster.fill(QColor("#4488aa"));
        QByteArray png; QBuffer buffer(&png); buffer.open(QIODevice::WriteOnly); QVERIFY(poster.save(&buffer, "PNG"));
        connect(&server, &QTcpServer::newConnection, this, [&] {
            while (server.hasPendingConnections()) {
                auto* socket = server.nextPendingConnection(); auto bytes = std::make_shared<QByteArray>();
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                connect(socket, &QTcpSocket::readyRead, this, [&, socket, bytes] {
                    bytes->append(socket->readAll()); if (!bytes->contains("\r\n\r\n")) return;
                    disconnect(socket, &QTcpSocket::readyRead, this, nullptr);
                    const auto target = bytes->split(' ').value(1);
                    QByteArray body;
                    if (target.startsWith("/cover")) { body = png; ++coverRequests; }
                    else if (target.startsWith("/v0/subjects")) body = R"({"id":123,"name_cn":"长篇番剧","summary":"分页测试","images":{},"meta_tags":["日本"]})";
                    else if (target.startsWith("/v0/episodes")) {
                        ++episodeRequests;
                        const int offset = QUrlQuery(QUrl(base + QString::fromUtf8(target))).queryItemValue("offset").toInt();
                        QJsonArray values;
                        for (int i = offset + 1; i <= std::min(offset + 100, 1234); ++i)
                            values.append(QJsonObject{{"id", 10000 + i}, {"sort", i}, {"name_cn", QString("Episode %1").arg(i)}, {"type", 0}});
                        body = QJsonDocument(QJsonObject{{"data", values}, {"total", 1234}}).toJson();
                    }
                    const int delay = target.startsWith("/v0/episodes") ? 350 : 0;
                    QTimer::singleShot(delay, this, [guard = QPointer<QTcpSocket>(socket), body] {
                        if (!guard || guard->state() != QAbstractSocket::ConnectedState) return;
                        guard->write("HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                        guard->disconnectFromHost();
                    });
                });
            }
        });
        AnimeMetadataService metadata(directory.path()); metadata.setBaseUrl(base);
        QQmlEngine engine; QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        QQmlComponent component(&engine);
        component.setData(R"(
import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "controls/layout"
import "features/anime"
import "theme"
ApplicationWindow {
    id: harness; width: 1080; height: 760; visible: true
    required property QtObject metadata
    required property string coverBase
    property var cards: {
        const items = []
        for (let i = 0; i < 30; ++i) items.push({id: i + 1, title: "Card " + i, cover: coverBase + "/cover/" + i})
        return items
    }
    PageFrame {
        id: page; objectName: "testRailPage"; anchors.fill: parent; title: "首页"; description: ""
        Repeater {
            model: 3
            AnimeRail {
                title: "横向列表"; model: harness.cards; coverCache: harness.metadata.coverCache
                onVerticalScrollRequested: (pixels, angle) => page.scrollVertical(pixels, angle)
            }
        }
    }
    AnimeDetailDialog {
        objectName: "testRangeDialog"
        detail: harness.metadata.currentDetail
        loading: harness.metadata.loadingDetail
        loadingSubject: harness.metadata.loadingSubject
        loadingEpisodes: harness.metadata.loadingEpisodes
        episodesAvailable: harness.metadata.episodesAvailable
        episodePage: harness.metadata.episodePage
        episodeTotal: harness.metadata.episodeTotal
        episodePageCount: harness.metadata.episodePageCount
        error: harness.metadata.detailError
        coverCache: harness.metadata.coverCache
        onEpisodePageRequested: index => harness.metadata.fetchEpisodePage(index)
        onCloseRequested: harness.metadata.clearDetail()
        onRetryRequested: harness.metadata.fetchDetail(123, true)
    }
})", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/RailRangeHarness.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        std::unique_ptr<QObject> root(component.createWithInitialProperties({{"metadata", QVariant::fromValue(&metadata)}, {"coverBase", base}}));
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.get()); QVERIFY(window); QVERIFY(QTest::qWaitForWindowExposed(window));
        std::function<QQuickItem*(QQuickItem*, const QString&)> find = [&](QQuickItem* parent, const QString& name) -> QQuickItem* {
            if (parent->objectName() == name) return parent;
            for (auto* child : parent->childItems()) if (auto* result = find(child, name)) return result;
            return nullptr;
        };
        auto* page = find(window->contentItem(), "testRailPage"); QVERIFY(page);
        auto* rail = find(page, "animeRailList"); QVERIFY(rail);
        auto* railBar = find(page, "animeRailHorizontalScrollBar"); QVERIFY(railBar);
        QTRY_VERIFY(railBar->height() > 0);
        const auto railBottom = rail->mapToScene(QPointF(0, rail->height())).y();
        QVERIFY(railBar->mapToScene(QPointF()).y() >= railBottom + 8);
        QCOMPARE(qRound(railBar->parentItem()->height() - railBar->y() - railBar->height()), 4);
        QCOMPARE(qRound(railBar->width()), qRound(rail->width()));
        auto* flick = page->property("contentItem").value<QObject*>(); QVERIFY(flick);
        auto wheel = [&](QPoint angle, Qt::KeyboardModifiers modifiers = Qt::NoModifier, QPoint pixels = {}, int area = 0) {
            auto* target = area == 0 ? rail : railBar;
            const auto pos = area == 2 ? rail->mapToScene(QPointF(rail->width() / 2, rail->height() + 2))
                : target->mapToScene(QPointF(target->width() / 2, target->height() / 2));
            QWheelEvent event(pos, window->mapToGlobal(pos.toPoint()), pixels, angle, Qt::NoButton, modifiers, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &event);
        };
        QTest::qWait(200);
        const auto x = rail->property("contentX").toDouble();
        wheel(QPoint(0, -120)); QTRY_VERIFY(flick->property("contentY").toDouble() > 0);
        QCOMPARE(rail->property("contentX").toDouble(), x);
        flick->setProperty("contentY", 0);
        wheel(QPoint(0, -120), Qt::ShiftModifier); QTRY_VERIFY(rail->property("contentX").toDouble() > x);
        QCOMPARE(flick->property("contentY").toDouble(), 0.0);
        flick->setProperty("contentY", 0); rail->setProperty("contentX", 0);
        wheel({}, Qt::NoModifier, QPoint(0, -60)); QTRY_VERIFY(flick->property("contentY").toDouble() > 0);
        QCOMPARE(rail->property("contentX").toDouble(), 0.0);
        flick->setProperty("contentY", 0);
        wheel(QPoint(0, -120), Qt::NoModifier, QPoint(-60, 0)); QTRY_VERIFY(rail->property("contentX").toDouble() > 0);
        QCOMPARE(flick->property("contentY").toDouble(), 0.0);
        rail->setProperty("contentX", 0);
        wheel(QPoint(0, -120), Qt::NoModifier, {}, true);
        QTRY_VERIFY(flick->property("contentY").toDouble() > 0);
        QCOMPARE(rail->property("contentX").toDouble(), 0.0);
        flick->setProperty("contentY", 0);
        wheel(QPoint(0, -120), Qt::ShiftModifier, {}, true);
        QTRY_VERIFY(rail->property("contentX").toDouble() > 0);
        QCOMPARE(flick->property("contentY").toDouble(), 0.0);
        rail->setProperty("contentX", 0);
        wheel(QPoint(0, -120), Qt::NoModifier, QPoint(-31, 0), true);
        QTRY_COMPARE(rail->property("contentX").toDouble(), 31.0);
        wheel(QPoint(-120, 0), Qt::NoModifier, QPoint(0, -41), true);
        QTRY_COMPARE(flick->property("contentY").toDouble(), 41.0);
        QCOMPARE(rail->property("contentX").toDouble(), 31.0);
        flick->setProperty("contentY", 0);
        wheel({}, Qt::NoModifier, QPoint(-100000, 0), true);
        QTRY_VERIFY(rail->property("atXEnd").toBool());
        wheel(QPoint(0, -120), Qt::ShiftModifier, {}, true);
        QVERIFY(rail->property("atXEnd").toBool());
        QCOMPARE(flick->property("contentY").toDouble(), 0.0);
        rail->setProperty("contentX", 0);
        QTRY_VERIFY(coverRequests > 0);
        auto firstCover = [&]() -> QQuickItem* {
            auto* listContent = rail->property("contentItem").value<QQuickItem*>();
            if (!listContent) return nullptr;
            for (auto* card : listContent->childItems())
                if (card->property("cardTitle").toString() == "Card 0" && card->isVisible())
                    return find(card, "cachedCoverImage");
            return nullptr;
        };
        rail->setProperty("contentX", 0);
        QTRY_VERIFY(firstCover() && firstCover()->property("status").toInt() == 1);
        const auto firstSource = firstCover()->property("source").toUrl();
        QTest::qWait(200);
        rail->setProperty("contentX", rail->property("contentWidth").toDouble() - rail->width());
        QTest::qWait(500);
        const auto loadedRequests = coverRequests;
        rail->setProperty("contentX", 0);
        QTRY_VERIFY(firstCover() && firstCover()->property("status").toInt() == 1);
        QCOMPARE(firstCover()->property("source").toUrl(), firstSource);
        QCOMPARE(firstCover()->property("revealProgress").toDouble(), 1.0);
        QTest::qWait(200); QCOMPARE(coverRequests, loadedRequests);
        // Check the footer after the cover revisit fixture, so rapid input here
        // cannot cancel its unrelated asynchronous cover prefetch requests.
        wheel(QPoint(0, -120), Qt::NoModifier, {}, 2);
        QTRY_VERIFY(flick->property("contentY").toDouble() > 0);
        QCOMPARE(rail->property("contentX").toDouble(), 0.0);
        flick->setProperty("contentY", 0);
        wheel(QPoint(-120, 0), Qt::NoModifier, QPoint(0, -29), 2);
        QTRY_COMPARE(flick->property("contentY").toDouble(), 29.0);
        QCOMPARE(rail->property("contentX").toDouble(), 0.0);
        flick->setProperty("contentY", 0);
        wheel(QPoint(0, -120), Qt::ShiftModifier, {}, 2);
        QTRY_VERIFY(rail->property("contentX").toDouble() > 0);
        QCOMPARE(flick->property("contentY").toDouble(), 0.0);
        rail->setProperty("contentX", 0);
        wheel(QPoint(0, -120), Qt::NoModifier, QPoint(-27, 0), 2);
        QTRY_COMPARE(rail->property("contentX").toDouble(), 27.0);
        QCOMPARE(flick->property("contentY").toDouble(), 0.0);
        rail->setProperty("contentX", 0);
        const auto railCursor = QCursor::pos();
        const auto railCursorRestore = qScopeGuard([railCursor] { QCursor::setPos(railCursor); });
        const auto railThumb = railBar->mapToScene(QPointF(
            railBar->width() * railBar->property("size").toReal() / 2, railBar->height() / 2)).toPoint();
        const auto railEnd = railBar->mapToScene(QPointF(railBar->width() * 0.85, railBar->height() / 2)).toPoint();
        QCursor::setPos(window->mapToGlobal(railThumb)); QTest::mouseMove(window, railThumb);
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, railThumb);
        QTest::mouseMove(window, railEnd, 80); QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, railEnd);
        QTRY_VERIFY(rail->property("contentX").toReal() > 0);
        const auto railHeight = rail->height();
        window->setProperty("cards", QVariantList{QVariantMap{{"id", 1}, {"title", "Single card"}}});
        QTRY_VERIFY(railBar->property("size").toReal() >= 1);
        QCOMPARE(rail->height(), railHeight);
        wheel(QPoint(0, -120), Qt::ShiftModifier, {}, true);
        QCOMPARE(rail->property("contentX").toDouble(), 0.0);
        QCOMPARE(flick->property("contentY").toDouble(), 0.0);
        metadata.fetchDetail(123); QTRY_VERIFY(!metadata.loadingDetail());
        auto* dialog = window->findChild<QObject*>("testRangeDialog"); QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(episodeRequests, 1); QVERIFY(!dialog->property("header").value<QObject*>());
        auto* content = dialog->property("contentItem").value<QQuickItem*>(); QVERIFY(content);
        auto* flow = find(content, "animeEpisodesContent"); QVERIFY(flow);
        auto countButtons = [&] {
            int count = 0; for (auto* item : flow->childItems()) if (item->property("modelData").isValid()) ++count; return count;
        };
        QTRY_COMPARE(countButtons(), 100);
        QVERIFY(!find(window->contentItem(), "refreshAnimeDetail"));
        auto* detailBar = find(window->contentItem(), "animeDetailVerticalScrollBar"); QVERIFY(detailBar);
        auto* detailFlick = content->property("contentItem").value<QObject*>(); QVERIFY(detailFlick);
        const auto contentRight = content->mapToScene(QPointF(content->width(), 0)).x();
        QVERIFY(detailBar->mapToScene(QPointF()).x() >= contentRight + 8);
        QTRY_VERIFY(detailBar->property("size").toDouble() < 1);
        const auto cursor = QCursor::pos();
        const auto cursorRestore = qScopeGuard([cursor] { QCursor::setPos(cursor); });
        const auto thumb = detailBar->mapToScene(QPointF(detailBar->width() / 2,
            detailBar->height() * detailBar->property("size").toDouble() / 2)).toPoint();
        const auto lower = detailBar->mapToScene(QPointF(detailBar->width() / 2, detailBar->height() * 0.85)).toPoint();
        QCursor::setPos(window->mapToGlobal(thumb)); QTest::mouseMove(window, thumb);
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, thumb);
        QTest::mouseMove(window, lower, 80); QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, lower);
        QTRY_VERIFY(detailFlick->property("contentY").toDouble() > 0);
        const auto detailBeforeWheel = detailFlick->property("contentY").toDouble();
        const auto detailWheelPoint = detailBar->mapToScene(QPointF(detailBar->width() / 2, 40));
        QWheelEvent detailWheel(detailWheelPoint, window->mapToGlobal(detailWheelPoint.toPoint()),
            QPoint(0, 23), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &detailWheel);
        QTRY_COMPARE(detailFlick->property("contentY").toDouble(), std::max(0.0, detailBeforeWheel - 23));
        checkWheelMargins(window, detailBar, detailFlick, flick);
        auto* detailFooter = dialog->property("footer").value<QQuickItem*>(); QVERIFY(detailFooter);
        const auto detailFooterPoint = detailFooter->mapToScene(QPointF(4, detailFooter->height() / 2));
        const auto beforeFooterWheel = detailFlick->property("contentY").toReal();
        const auto outerBeforeFooterWheel = flick->property("contentY").toReal();
        QWheelEvent footerWheel(detailFooterPoint, window->mapToGlobal(detailFooterPoint.toPoint()), QPoint(0, -17), {},
            Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &footerWheel);
        QCOMPARE(detailFlick->property("contentY").toReal(), beforeFooterWheel);
        QCOMPARE(flick->property("contentY").toReal(), outerBeforeFooterWheel);
        detailFlick->setProperty("contentY", 0);
        auto* next = find(content, "animeEpisodesNext"); QVERIFY(next);
        next->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(metadata.episodePage(), 1); QTRY_COMPARE(countButtons(), 0);
        auto* skeleton = find(content, "animeEpisodesSkeleton"); QVERIFY(skeleton);
        QTRY_VERIFY(skeleton->property("showing").toBool());
        QCOMPARE(find(content, "animeEpisodeCount")->property("text").toString(), QStringLiteral("共 1234 话"));
        QTRY_VERIFY(!metadata.loadingEpisodes()); QTRY_COMPARE(countButtons(), 100);
        QCOMPARE(episodeRequests, 2); QVERIFY(find(content, "animeEpisode101"));
        auto* ranges = find(content, "animeEpisodeRange"); QVERIFY(ranges);
        auto* prev = find(content, "animeEpisodesPrevious"); QVERIFY(prev);
        auto* countLabel = find(content, "animeEpisodeCount"); QVERIFY(countLabel);
        // Compactness follows the control's scaled implicit width, including large text.
        QVERIFY(ranges->width() <= ranges->implicitWidth() + 1);
        QVERIFY(std::abs(prev->width() - prev->height()) < 1);
        QVERIFY(std::abs(next->width() - next->height()) < 1);
        QVERIFY(ranges->mapToItem(content, QPointF()).x() > countLabel->mapToItem(content, QPointF()).x());
        ranges->forceActiveFocus(); QTest::keyClick(window, Qt::Key_F4);
        auto* popup = ranges->property("popup").value<QObject*>(); QVERIFY(popup);
        QTRY_VERIFY(popup->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_End); QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(metadata.episodePage(), 12); QTRY_VERIFY(!metadata.loadingEpisodes());
        QTRY_COMPARE(countButtons(), 34); QCOMPARE(episodeRequests, 3);
        QVERIFY(find(content, "animeEpisode1234"));
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/rail-range/"); QDir().mkpath(evidence);
        for (const auto scheme : {Qt::ColorScheme::Light, Qt::ColorScheme::Dark}) {
            QGuiApplication::styleHints()->setColorScheme(scheme);
            window->resize(800, 600); QTest::qWait(100);
            ranges->forceActiveFocus(); QTest::keyClick(window, Qt::Key_F4); QTRY_VERIFY(popup->property("opened").toBool());
            QVERIFY(window->grabWindow().save(evidence + (scheme == Qt::ColorScheme::Light ? "ranges-light.png" : "ranges-dark.png")));
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!popup->property("visible").toBool());
            QVERIFY(dialog->property("visible").toBool());
        }
        QTest::keyClick(window, Qt::Key_Escape); QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(metadata.currentDetail().isEmpty()); QCOMPARE(warnings.count(), 0);
    }
