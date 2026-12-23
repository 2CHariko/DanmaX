#include "../UiWorkflowTests.h"

void UiWorkflowTests::detailPreparationLifecycle() {
        QQmlEngine engine; QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        QQmlComponent component(&engine);
        component.setData(R"(
import QtQuick
import QtQuick.Controls.FluentWinUI3
import "features/anime"
import "theme"
ApplicationWindow {
    id: harness; width: 1080; height: 760; visible: true
    property var payload: ({})
    property bool available: false
    property int loads: 0
    property bool loadedWhileOpened: false
    function setMotion(enabled) { Ui.systemAnimationsEnabled = enabled }
    QtObject {
        id: covers
        property url url: ""
        property url source: ""
        property bool loading: false
        function createRequest(owner) { return covers }
        function retry() {}
    }
    AnimeDetailDialog {
        id: detail; objectName: "preparationDialog"
        detail: harness.payload
        loadingSubject: requested && !hasValidDetail
        loading: loadingSubject
        episodesAvailable: harness.available
        episodeTotal: sourceEpisodes.length
        coverCache: covers
        onLoadRequested: { harness.loads++; harness.loadedWhileOpened = opened }
        onCloseRequested: { requested = false; harness.available = false; harness.payload = ({}) }
    }
})", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/DetailPreparationHarness.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        std::unique_ptr<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.get()); QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* dialog = root->findChild<QObject*>("preparationDialog"); QVERIFY(dialog);
        auto* preparation = dialog->findChild<QObject*>("animeEpisodePreparation"); QVERIFY(preparation);
        auto count = [&] { return dialog->property("preparedEpisodeCount").toInt(); };
        std::function<QQuickItem*(QQuickItem*, const QString&)> find = [&](QQuickItem* parent, const QString& name) -> QQuickItem* {
            if (parent->objectName() == name) return parent;
            for (auto* child : parent->childItems()) if (auto* result = find(child, name)) return result;
            return nullptr;
        };
        auto* content = dialog->property("contentItem").value<QQuickItem*>(); QVERIFY(content);
        auto* skeleton = find(content, "animeDetailSkeleton"); QVERIFY(skeleton);
        auto* flow = find(content, "animeEpisodesContent"); QVERIFY(flow);
        auto setPage = [&](int first, int size) {
            QVariantList episodes;
            for (int i = first; i < first + size; ++i)
                episodes.append(QVariantMap{{"id", 10000+i}, {"sort", i}, {"title", QString("Episode %1").arg(i)}, {"airDate", "2025-01-01"}});
            root->setProperty("payload", QVariantMap{{"id", first}, {"title", "Preparation test"}, {"episodes", episodes}});
            root->setProperty("available", true);
        };
        // Closing during enter must never start a request or a skeleton pulse.
        QVERIFY(QMetaObject::invokeMethod(dialog, "present"));
        QVERIFY(!dialog->property("opened").toBool());
        QCOMPARE(root->property("loads").toInt(), 0);
        QVERIFY(!skeleton->property("pulsing").toBool());
        QVERIFY(QMetaObject::invokeMethod(dialog, "closeRequested"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(root->property("loads").toInt(), 0);

        QVERIFY(QMetaObject::invokeMethod(dialog, "present"));
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(root->property("loads").toInt(), 1);
        QVERIFY(root->property("loadedWhileOpened").toBool());
        QSignalSpy batches(dialog, SIGNAL(preparedEpisodeCountChanged())); QVERIFY(batches.isValid());
        int lastFrameCount = 0, largestBatch = 0;
        connect(window, &QQuickWindow::afterAnimating, this, [&] {
            largestBatch = std::max(largestBatch, count() - lastFrameCount);
            lastFrameCount = count();
        });
        setPage(1, 100);
        QCOMPARE(count(), 0);
        QTRY_VERIFY(count() > 0);
        QVERIFY(count() < 100);
        const auto reservedHeight = flow->parentItem()->height();
        QVERIFY(flow->isVisible());
        QTRY_COMPARE(count(), 100);
        QCOMPARE(flow->parentItem()->height(), reservedHeight);
        QVERIFY(!preparation->property("running").toBool());
        QVERIFY(batches.count() >= 100);
        QVERIFY(largestBatch <= 8);
        QPointer<QQuickItem> firstButton(find(content, "animeEpisode1")); QVERIFY(firstButton);
        root->setProperty("payload", dialog->property("detail"));
        dialog->setProperty("loadingEpisodes", true);
        QTest::qWait(40);
        QCOMPARE(count(), 100); QVERIFY(firstButton);
        dialog->setProperty("loadingEpisodes", false);

        // Replacing a partially prepared page must discard the previous snapshot.
        setPage(101, 100); QCOMPARE(count(), 0);
        QTRY_VERIFY(count() > 0 && count() < 100);
        setPage(201, 12); QCOMPARE(count(), 0);
        QTRY_COMPARE(count(), 12);
        QVERIFY(!find(content, "animeEpisode101"));
        QVERIFY(find(content, "animeEpisode201")); QVERIFY(find(content, "animeEpisode212"));
        QSignalSpy selected(dialog, SIGNAL(episodeSelected(QString,QString,double))); QVERIFY(selected.isValid());
        auto* button = find(content, "animeEpisode201"); button->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
        QCOMPARE(selected.count(), 1); QCOMPARE(selected.first().at(2).toDouble(), 201.0);

        setPage(301, 100);
        QTRY_VERIFY(count() > 0 && count() < 100);
        QVERIFY(QMetaObject::invokeMethod(dialog, "closeRequested"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(count(), 0); QVERIFY(!preparation->property("running").toBool());
        QVERIFY(!dialog->property("requested").toBool());
        QVERIFY(QMetaObject::invokeMethod(root.get(), "setMotion", Q_ARG(QVariant, false)));
        QVERIFY(QMetaObject::invokeMethod(dialog, "present"));
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(root->property("loads").toInt(), 2);
        setPage(401, 12); QTRY_COMPARE(count(), 12);
        setPage(501, 0); QCOMPARE(count(), 0);
        QVERIFY(!dialog->property("preparingEpisodes").toBool());
        setPage(601, 100);
        QTRY_VERIFY(count() > 0 && count() < 100);
        dialog->setProperty("ownerVisible", false);
        QTest::qWait(80);
        QCOMPARE(count(), 0); QVERIFY(!preparation->property("running").toBool());
        QVERIFY(!dialog->property("requested").toBool());
        QVERIFY(QMetaObject::invokeMethod(dialog, "closeRequested"));
        dialog->setProperty("ownerVisible", true);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(root.get(), "setMotion", Q_ARG(QVariant, true)));
        QCOMPARE(warnings.count(), 0);
    }

void UiWorkflowTests::coverPlaceholderWorkflow() {
        QTemporaryDir directory;
        const auto coverPath = directory.filePath("cover.png");
        QImage cover(140, 210, QImage::Format_RGB32); cover.fill(Qt::darkCyan); QVERIFY(cover.save(coverPath));
        QQmlApplicationEngine engine; QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.loadData(
            "import QtQuick\nimport QtQuick.Window\nimport \"features/anime\"\nimport \"theme\"\n"
            "Window { id: harness; width: 320; height: 300; visible: true\n"
            "property bool ownerVisible: true\n"
            "readonly property int animatedCovers: Ui.activeCoverPlaceholders\n"
            "function motion(enabled: bool) { Ui.systemAnimationsEnabled = enabled }\n"
            "QtObject { id: service; objectName: \"coverService\"\n"
            "property url source: \"\"\nproperty url url: \"\"\nproperty bool loading: false\n"
            "function createRequest(owner) { return service }\nfunction retry() {}\n}\n"
            "AnimeCard { anchors.centerIn: parent; visible: harness.ownerVisible; coverCache: service\n"
            "animeData: ({title: \"Missing cover\", cover: \"https://example.test/cover\", score: \"7.1\", airDate: \"2026-10-15\"})\n"
            "}\n}", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/CoverHarness.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* service = window->findChild<QObject*>("coverService"); QVERIFY(service);
        auto* image = window->findChild<QQuickItem*>("cachedCoverImage"); QVERIFY(image);
        auto* placeholder = image->findChild<QQuickItem*>("coverPlaceholder"); QVERIFY(placeholder);
        QVERIFY(placeholder->isVisible()); QVERIFY(!placeholder->property("pulsing").toBool());
        QVERIFY(QMetaObject::invokeMethod(window, "motion", Q_ARG(bool, true)));
        service->setProperty("loading", true);
        QTRY_VERIFY(placeholder->property("pulsing").toBool()); QCOMPARE(window->property("animatedCovers").toInt(), 1);
        window->setProperty("ownerVisible", false); QCOMPARE(window->property("animatedCovers").toInt(), 0);
        window->setProperty("ownerVisible", true); QTRY_VERIFY(placeholder->property("pulsing").toBool());
        QVERIFY(QMetaObject::invokeMethod(window, "motion", Q_ARG(bool, false)));
        QVERIFY(!placeholder->property("pulsing").toBool()); QCOMPARE(window->property("animatedCovers").toInt(), 0);
        QVERIFY(QMetaObject::invokeMethod(window, "motion", Q_ARG(bool, true)));
        service->setProperty("loading", false); QVERIFY(!placeholder->property("pulsing").toBool());
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/cover-placeholder/");
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(window->grabWindow().save(evidence + "missing-cover.png"));
        service->setProperty("loading", true); QTRY_VERIFY(placeholder->property("pulsing").toBool());
        service->setProperty("source", QUrl::fromLocalFile(coverPath)); service->setProperty("loading", false);
        QTRY_COMPARE(image->property("status").toInt(), 1);
        QTRY_COMPARE(image->property("revealProgress").toDouble(), 1.0);
        QVERIFY(!placeholder->isVisible()); QCOMPARE(window->property("animatedCovers").toInt(), 0);
        window->setProperty("ownerVisible", false); window->setProperty("ownerVisible", true);
        QCOMPARE(image->property("revealProgress").toDouble(), 1.0);
        service->setProperty("source", QUrl());
        service->setProperty("loading", true); service->setProperty("source", QUrl::fromLocalFile(coverPath)); service->setProperty("loading", false);
        QTRY_COMPARE(image->property("status").toInt(), 1);
        QVERIFY(!placeholder->property("revealed").toBool());
        QCOMPARE(window->property("animatedCovers").toInt(), 0);
        QCOMPARE(warnings.count(), 0);
    }

void UiWorkflowTests::loadingPlaceholderWorkflow() {
        bool enabled = true;
        SystemUiPreferences preferences(nullptr, [&] { return enabled; });
        QSignalSpy changed(&preferences, &SystemUiPreferences::changed);
        enabled = false; preferences.refresh(); QVERIFY(!preferences.animationsEnabled()); QCOMPARE(changed.count(), 1);
        preferences.refresh(); QCOMPARE(changed.count(), 1);
        enabled = true; preferences.refresh(); QVERIFY(preferences.animationsEnabled()); QCOMPARE(changed.count(), 2);

        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.loadData(R"(
import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import "controls/feedback"
import "theme"
Window {
    id: harness
    width: 600; height: 400; visible: true
    property bool busy: false
    property bool available: false
    property bool ownerVisible: true
    function motion(enabled: bool) { Ui.systemAnimationsEnabled = enabled }
    ColumnLayout {
        anchors.fill: parent
        visible: harness.ownerVisible
        LoadingPlaceholder {
            objectName: "placeholder"
            loading: busy; hasContent: available; appearance: "episodes"
            onContentReady: reveal.restart()
        }
        Rectangle { id: content; objectName: "content"; visible: available; Layout.fillWidth: true; implicitHeight: 80; color: Ui.palette.cardBackground }
        ContentReveal { id: reveal; target: content }
        Item { Layout.fillHeight: true }
    }
})", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/LoadingHarness.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* placeholder = window->findChild<QQuickItem*>("placeholder"); QVERIFY(placeholder);
        auto* content = window->findChild<QQuickItem*>("content"); QVERIFY(content);
        QSignalSpy ready(placeholder, SIGNAL(contentReady()));
        QVERIFY(QMetaObject::invokeMethod(window, "motion", Q_ARG(bool, true)));
        window->setProperty("busy", true);
        QVERIFY(!placeholder->property("showing").toBool());
        QTRY_VERIFY(placeholder->property("showing").toBool());
        QTRY_VERIFY(placeholder->property("pulsing").toBool());
        window->setProperty("available", true); window->setProperty("busy", false);
        QTRY_COMPARE(ready.count(), 1);
        QTRY_COMPARE(content->opacity(), 1.0);
        QVERIFY(!placeholder->isVisible());
        // Existing content remains visible and does not replay a reveal on refresh/re-entry.
        window->setProperty("busy", true); QTest::qWait(200);
        QVERIFY(!placeholder->isVisible()); QCOMPARE(content->opacity(), 1.0);
        window->setProperty("ownerVisible", false); window->setProperty("ownerVisible", true);
        window->setProperty("busy", false); QCOMPARE(ready.count(), 1);
        // Fast completions skip the delayed placeholder and its transition.
        window->setProperty("available", false); window->setProperty("busy", true);
        window->setProperty("available", true); window->setProperty("busy", false);
        QTest::qWait(200); QCOMPARE(ready.count(), 1);
        // Hidden pages stop their placeholder animation, including mid-request navigation.
        window->setProperty("available", false); window->setProperty("busy", true);
        QTRY_VERIFY(placeholder->property("showing").toBool());
        window->setProperty("ownerVisible", false);
        QVERIFY(!placeholder->property("pulsing").toBool());
        window->setProperty("busy", false); QCOMPARE(ready.count(), 1);
        window->setProperty("ownerVisible", true);
        QVERIFY(QMetaObject::invokeMethod(window, "motion", Q_ARG(bool, false)));
        window->setProperty("busy", true);
        QTRY_VERIFY(placeholder->property("showing").toBool());
        QVERIFY(!placeholder->property("pulsing").toBool());
        window->setProperty("available", true); window->setProperty("busy", false);
        QTRY_COMPARE(content->opacity(), 1.0);
        QCOMPARE(ready.count(), 2);
        QVERIFY(QMetaObject::invokeMethod(window, "motion", Q_ARG(bool, true)));
        QCOMPARE(warnings.count(), 0);
    }

void UiWorkflowTests::onlineLoadingWorkflow() {
        QTemporaryDir directory;
        QTcpServer server; QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            while (server.hasPendingConnections()) {
                auto* socket = server.nextPendingConnection();
                auto request = std::make_shared<QByteArray>();
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                connect(socket, &QTcpSocket::readyRead, &server, [&, socket, request] {
                    request->append(socket->readAll());
                    if (!request->contains("\r\n\r\n")) return;
                    disconnect(socket, &QTcpSocket::readyRead, &server, nullptr);
                    const auto target = request->split(' ').value(1);
                    const QByteArray body = target.contains("search/anime")
                        ? R"({"animes":[{"animeId":42,"animeTitle":"加载测试"}]})"
                        : R"({"bangumi":{"episodes":[{"episodeId":42001,"episodeTitle":"第1话"}]}})";
                    QTimer::singleShot(450, socket, [guard = QPointer<QTcpSocket>(socket), body] {
                        if (!guard || guard->state() != QAbstractSocket::ConnectedState) return;
                        guard->write("HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                        guard->disconnectFromHost();
                    });
                });
            }
        });
        DanmakuLibrary library(directory.path());
        library.setServers({QString("http://127.0.0.1:%1").arg(server.serverPort())});
        QQmlApplicationEngine engine; QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.setInitialProperties({{"library", QVariant::fromValue(&library)}});
        engine.loadData(R"(
import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "features/danmaku"
import "theme"
ApplicationWindow {
    id: harness
    required property QtObject library
    width: 600; height: 650; visible: true
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 16
        OnlineDanmakuPane { library: harness.library; Layout.fillWidth: true }
        Item { Layout.fillHeight: true }
    }
})", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/OnlineLoadingHarness.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* search = window->findChild<QQuickItem*>("onlineAnimeSkeleton"); QVERIFY(search);
        auto* episodes = window->findChild<QQuickItem*>("onlineEpisodeSkeleton"); QVERIFY(episodes);
        auto* box = window->findChild<QQuickItem*>("episodeChoice"); QVERIFY(box);
        library.searchAnime("测试"); QTRY_VERIFY(search->property("showing").toBool());
        QTRY_VERIFY(!library.busy()); QVERIFY(!search->isVisible());
        library.selectAnime("42"); QTRY_VERIFY(episodes->property("showing").toBool());
        QVERIFY(!box->isVisible());
        library.cancel(); QVERIFY(!episodes->isVisible()); QVERIFY(box->isVisible());
        library.selectAnime("42"); QTRY_VERIFY(episodes->property("showing").toBool());
        QTRY_VERIFY(!library.busy()); QTRY_VERIFY(box->isVisible()); QTRY_COMPARE(box->opacity(), 1.0);
        QCOMPARE(box->property("count").toInt(), 1);
        box->forceActiveFocus(); QTest::keyClick(window, Qt::Key_F4);
        auto* popup = box->property("popup").value<QObject*>(); QVERIFY(popup);
        QTRY_VERIFY(popup->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(library.selectedEpisode(), QString("42001"));
        QCOMPARE(warnings.count(), 0);
    }

void UiWorkflowTests::metadataCacheOfflineWorkflow() {
        QTemporaryDir directory;
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const auto base = QString("http://127.0.0.1:%1").arg(server.serverPort());
        const auto cover = base + "/cover";
        QImage image(120, 180, QImage::Format_RGB32); image.fill(QColor("#008080"));
        QByteArray png; QBuffer buffer(&png); QVERIFY(buffer.open(QIODevice::WriteOnly)); QVERIFY(image.save(&buffer, "PNG"));
        const QJsonObject subject{{"id", 123}, {"type", 2}, {"name_cn", "离线缓存回归番剧"},
            {"summary", QStringLiteral("重启后从本地缓存显示详情与封面。\n").repeated(35)},
            {"images", QJsonObject{{"large", cover}}}, {"rating", QJsonObject{{"score", 8.2}}}};
        QJsonArray calendar;
        for (int day = 1; day <= 7; ++day) calendar.append(QJsonObject{{"weekday", QJsonObject{{"id", day}}}, {"items", QJsonArray{subject}}});
        int requests = 0;
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            while (server.hasPendingConnections()) {
                auto* socket = server.nextPendingConnection(); auto request = std::make_shared<QByteArray>();
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                connect(socket, &QTcpSocket::readyRead, &server, [&, socket, request] {
                    request->append(socket->readAll());
                    if (!request->contains("\r\n\r\n")) return;
                    const auto length = QRegularExpression("(?im)^Content-Length:\\s*(\\d+)").match(QString::fromLatin1(*request)).captured(1).toInt();
                    if (request->size() < request->indexOf("\r\n\r\n") + 4 + length) return;
                    disconnect(socket, &QTcpSocket::readyRead, &server, nullptr); ++requests;
                    const auto target = request->split(' ').value(1);
                    QByteArray body;
                    if (target.startsWith("/cover")) body = png;
                    else if (target.startsWith("/calendar")) body = QJsonDocument(calendar).toJson();
                    else if (target.startsWith("/v0/search")) body = QJsonDocument(QJsonObject{{"data", QJsonArray{subject}}, {"total", 1}}).toJson();
                    else if (target.startsWith("/v0/episodes")) body = R"({"data":[{"id":901,"sort":1,"name_cn":"离线分集","type":0}],"total":1})";
                    else body = QJsonDocument(subject).toJson();
                    const auto delay = target.startsWith("/v0/episodes") ? 800
                        : target.startsWith("/calendar") || target.startsWith("/v0/search") ? 500 : 0;
                    QTimer::singleShot(delay, socket, [guard = QPointer<QTcpSocket>(socket), body] {
                        if (!guard || guard->state() != QAbstractSocket::ConnectedState) return;
                        guard->write("HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                        guard->disconnectFromHost();
                    });
                });
            }
        });
        std::function<QQuickItem*(QQuickItem*, const QString&)> find = [&](QQuickItem* parent, const QString& name) -> QQuickItem* {
            if (parent->objectName() == name) return parent;
            for (auto* child : parent->childItems()) if (auto* item = find(child, name)) return item;
            return nullptr;
        };
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/metadata-cache/") +
            (qEnvironmentVariable("QT_QUICK_BACKEND") == "software" ? "software" : "native") +
            (qEnvironmentVariableIsSet("DANMAKU_UI_LARGE_TEXT") ? "-scaled" : "");
        QVERIFY(QDir().mkpath(evidence));
        for (int restart = 0; restart < 2; ++restart) {
            const auto before = requests;
            AppController backend(directory.filePath("data"), nullptr, {}, directory.filePath("cache"));
            auto* metadata = qobject_cast<AnimeMetadataService*>(backend.metadata()); metadata->setBaseUrl(base);
            auto* settings = qobject_cast<SettingsStore*>(backend.settings()); QVERIFY(settings->setValue("micaEnabled", false));
            QQmlApplicationEngine engine; QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
            engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}});
            engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml"))); QVERIFY(!engine.rootObjects().isEmpty());
            auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window); window->show();
            QVERIFY(QTest::qWaitForWindowExposed(window));
            if (!restart) {
                auto* skeleton = window->findChild<QQuickItem*>("homeHeroSkeleton"); QVERIFY(skeleton);
                QTRY_VERIFY(skeleton->property("showing").toBool());
                QVERIFY(window->grabWindow().save(evidence + "/home-loading.png"));
            }
            QTRY_VERIFY(!metadata->loading() && !metadata->weeklyCalendar().isEmpty());
            QTRY_VERIFY(!metadata->homeClassifying());
            QTRY_VERIFY(metadata->heroAnime().contains("summary"));
            QTRY_VERIFY(metadata->coverCacheBytes() > 0);
            const auto coverReady = [&] {
                for (auto* item : window->findChildren<QQuickItem*>("cachedCoverImage"))
                    if (item->isVisible() && item->property("status").toInt() == 1 && item->property("source").toUrl().isLocalFile()) return true;
                return false;
            };
            QTRY_VERIFY(coverReady());
            auto* home = window->findChild<QQuickItem*>("homePage"); auto* field = window->findChild<QQuickItem*>("homeAnimeSearch");
            QVERIFY(home && field);
            // A retained StackLayout page must keep its pictures and metadata on re-entry.
            QList<QPointer<QQuickItem>> readyCovers;
            QList<QUrl> sources;
            std::vector<std::unique_ptr<QSignalSpy>> sourceChanges;
            for (auto* item : home->findChildren<QQuickItem*>("cachedCoverImage")) {
                if (!item->isVisible()) continue;
                QTRY_COMPARE(item->property("status").toInt(), 1);
                readyCovers.append(item); sources.append(item->property("source").toUrl());
                auto* request = item->property("request").value<QObject*>(); QVERIFY(request);
                sourceChanges.push_back(std::make_unique<QSignalSpy>(request, SIGNAL(sourceChanged())));
            }
            QVERIFY(!readyCovers.isEmpty());
            const auto requestCount = requests;
            QSignalSpy calendarChanges(metadata, &AnimeMetadataService::calendarChanged);
            QSignalSpy loadingChanges(metadata, &AnimeMetadataService::stateChanged);
            for (int visit = 0; visit < 3; ++visit) {
                auto* away = find(window->contentItem(), visit % 2 ? "navigation2" : "navigation1"); QVERIFY(away);
                away->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space); QTRY_VERIFY(!home->isVisible());
                for (qsizetype i = 0; i < readyCovers.size(); ++i) {
                    QVERIFY(readyCovers[i]); QCOMPARE(readyCovers[i]->property("source").toUrl(), sources[i]);
                }
                auto* back = find(window->contentItem(), "navigation0"); QVERIFY(back);
                back->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space); QTRY_VERIFY(home->isVisible());
                QVERIFY(!metadata->loading());
                for (qsizetype i = 0; i < readyCovers.size(); ++i) {
                    QVERIFY(readyCovers[i]); QCOMPARE(readyCovers[i]->property("status").toInt(), 1);
                    QCOMPARE(readyCovers[i]->property("source").toUrl(), sources[i]);
                    QCOMPARE(sourceChanges[static_cast<size_t>(i)]->count(), 0);
                }
            }
            QTest::qWait(60); QCOMPARE(requests, requestCount);
            QCOMPARE(calendarChanges.count(), 0); QCOMPARE(loadingChanges.count(), 0);
            auto* editor = field->property("contentItem").value<QQuickItem*>(); QVERIFY(editor);
            editor->setProperty("text", "cached"); editor->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Return);
            if (!restart) {
                auto* skeleton = window->findChild<QQuickItem*>("animeSearchSkeleton"); QVERIFY(skeleton);
                QTRY_VERIFY(skeleton->property("showing").toBool());
                QVERIFY(window->grabWindow().save(evidence + "/search-loading.png"));
            }
            QTRY_VERIFY(!metadata->searching() && metadata->searchResults().size() == 1);
            auto* result = find(home, "animeSearchResult0"); QVERIFY(result); result->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
            auto* dialog = home->findChild<QObject*>("animeDetailDialog"); QVERIFY(dialog);
            if (!restart) {
                auto* content = dialog->property("contentItem").value<QQuickItem*>(); QVERIFY(content);
                auto* skeleton = find(content, "animeEpisodesSkeleton"); QVERIFY(skeleton);
                auto* count = find(content, "animeEpisodeCount"); QVERIFY(count);
                QTRY_VERIFY(skeleton->property("showing").toBool());
                QVERIFY(metadata->loadingEpisodes()); QVERIFY(!metadata->loadingSubject());
                QVERIFY(count->property("text").toString().contains(QStringLiteral("加载")));
                QVERIFY(window->grabWindow().save(evidence + "/episodes-loading.png"));
            }
            QTRY_VERIFY(dialog->property("opened").toBool() && !metadata->loadingDetail());
            QCOMPARE(metadata->currentDetail().value("episodes").toList().size(), 1);
            QVERIFY(metadata->detailError().isEmpty() && metadata->searchError().isEmpty() && metadata->error().isEmpty());
            if (restart) {
                QVERIFY(window->grabWindow().save(evidence + "/offline-detail.png"));
                auto* content = dialog->property("contentItem").value<QQuickItem*>(); QVERIFY(content);
                auto* flick = content->property("contentItem").value<QQuickItem*>(); QVERIFY(flick);
                const auto point = content->mapToScene(QPointF(content->width()/2, content->height()/2));
                QWheelEvent wheel(point, window->mapToGlobal(point.toPoint()), {}, QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(window, &wheel); QTRY_VERIFY(flick->property("contentY").toDouble() > 0);
                QVERIFY(window->grabWindow().save(evidence + "/offline-detail-scrolled.png"));
            }
            QTest::keyClick(window, Qt::Key_Escape); QTRY_VERIFY(!dialog->property("visible").toBool());
            editor->setProperty("text", ""); QTest::qWait(40);
            if (restart) {
                QCOMPARE(requests, before);
                QVERIFY(window->grabWindow().save(evidence + "/offline-home.png"));
                auto* nav = find(window->contentItem(), "navigation3"); QVERIFY(nav); nav->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Space);
                QTRY_VERIFY(!window->property("navigationRunning").toBool());
                auto* settingsPage = window->findChild<QQuickItem*>("settingsPage"); QVERIFY(settingsPage);
                auto* flick = settingsPage->property("contentItem").value<QQuickItem*>(); QVERIFY(flick);
                auto* clear = find(settingsPage, "clearMetadataCacheCard"); QVERIFY(clear);
                for (const auto& theme : {QString("light"), QString("dark")}) for (int width : {520, 800, 1080}) {
                    QVERIFY(settings->setValue("theme", theme)); window->setMinimumWidth(480); window->resize(width, 640); QTest::qWait(40);
                    flick->setProperty("contentY", 0);
                    const auto point = settingsPage->mapToScene(QPointF(settingsPage->width()/2, settingsPage->height()/2));
                    QWheelEvent wheel(point, window->mapToGlobal(point.toPoint()), {}, QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                    QCoreApplication::sendEvent(window, &wheel); QTRY_VERIFY(flick->property("contentY").toDouble() > 0);
                    auto* group = settingsPage->findChild<QQuickItem*>("metadataCacheGroup"); QVERIFY(group);
                    const auto y = group->mapToItem(flick->property("contentItem").value<QQuickItem*>(), QPointF()).y();
                    flick->setProperty("contentY", std::max(0.0, std::min(y - 16, flick->property("contentHeight").toDouble() - flick->height())));
                    clear->forceActiveFocus(); QTest::qWait(40);
                    QVERIFY(clear->hasActiveFocus());
                    const auto right = clear->mapToItem(settingsPage, QPointF(clear->width(), 0)).x(); QVERIFY(right <= settingsPage->width() + 1);
                    QVERIFY(window->grabWindow().save(evidence + QString("/settings-%1-%2.png").arg(theme).arg(width)));
                }
                QTest::keyClick(window, Qt::Key_Space); QTRY_VERIFY(metadata->cacheCleared());
                QCOMPARE(metadata->jsonCacheBytes(), 0); QCOMPARE(metadata->coverCacheBytes(), 0);
                QTest::qWait(80); QCOMPARE(requests, before);
                QVERIFY(window->grabWindow().save(evidence + "/cleared-settings.png"));
            }
            QCOMPARE(warnings.count(), 0);
            if (!restart) server.close(); // Same URL, no server listening for the new service/engine instance.
        }
    }
