#include "../UiWorkflowTests.h"

void UiWorkflowTests::opacityDragDuringMediaLossAndRecovery() { opacityDrag(false); }

void UiWorkflowTests::toolbarSingleLineTips() {
        QTemporaryDir directory;
        AppController backend(directory.path(), nullptr, {}, directory.path(), [](QWindow*) { return true; });
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* panel = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        auto* toolbar = panel->findChild<QQuickWindow*>("danmakuToolbarWindow");
        auto* bar = toolbar->findChild<QQuickItem*>("danmakuToolbar");
        QVERIFY(panel && toolbar && bar);
        panel->show();
        backend.beginDemo(50);
        bar->setProperty("pinned", true);
        QTRY_COMPARE(toolbar->property("phase").toString(), QString("shown"));
        auto tips = bar->findChildren<QObject*>("toolbarTip");
        tips.append(bar->findChild<QObject*>("toolbarPinTooltip"));
        QVERIFY(tips.size() >= 12);
        QStringList texts;
        for (auto* tip : tips) {
            QVERIFY(tip);
            texts.append(tip->property("text").toString());
        }
        QVERIFY(texts.contains(QStringLiteral("暂停")));
        QVERIFY(texts.contains(QStringLiteral("结束独立弹幕播放")));
        QVERIFY(texts.contains(QStringLiteral("播放进度")));
        QVERIFY(texts.contains(QStringLiteral("一键清屏")));
        const auto originalScheme = qGuiApp->styleHints()->colorScheme();
#if defined(QT_DEBUG)
        const auto build = QStringLiteral("debug");
#else
        const auto build = QStringLiteral("release");
#endif
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/toolbar-coexist/") + build +
            QStringLiteral("-dpr%1").arg(toolbar->devicePixelRatio());
        QDir().mkpath(evidence);
        for (auto theme : {Qt::ColorScheme::Light, Qt::ColorScheme::Dark}) {
            qGuiApp->styleHints()->setColorScheme(theme);
            for (auto* tip : tips) {
                tip->setProperty("delay", 0);
                tip->setProperty("trigger", true);
                QTRY_VERIFY(tip->property("opened").toBool());
                auto* content = qobject_cast<QQuickItem*>(tip->property("contentItem").value<QObject*>());
                QVERIFY(content && content->window());
                QCOMPARE(content->property("lineCount").toInt(), 1);
                QCOMPARE(content->property("wrapMode").toInt(), 0); // Text.NoWrap
                QVERIFY(content->width() >= content->implicitWidth() - 0.5);
                QVERIFY(!content->property("truncated").toBool());
                if (tip->property("text").toString() == QStringLiteral("结束独立弹幕播放")) {
                    QTest::qWait(30);
                    QVERIFY(content->window()->grabWindow().save(evidence +
                        (theme == Qt::ColorScheme::Light ? "/tip-light.png" : "/tip-dark.png")));
                }
                tip->setProperty("trigger", false);
                QTRY_VERIFY(!tip->property("visible").toBool());
            }
        }
        backend.stop();
        QTimer mediaHeartbeat; keepPausedPlayer(backend, mediaHeartbeat); backend.start(false);
        QTRY_COMPARE(toolbar->property("phase").toString(), QString("shown"));
        auto* time = toolbar->findChild<QQuickItem*>("toolbarTimeButton");
        auto* offsetTip = time->findChild<QObject*>("toolbarTip");
        QVERIFY(offsetTip);
        QCOMPARE(offsetTip->property("text").toString(), QStringLiteral("重置偏移"));
        offsetTip->setProperty("trigger", true);
        QTRY_VERIFY(offsetTip->property("opened").toBool());
        auto* content = qobject_cast<QQuickItem*>(offsetTip->property("contentItem").value<QObject*>());
        QCOMPARE(content->property("lineCount").toInt(), 1);
        QTest::qWait(30);
        QVERIFY(content->window()->grabWindow().save(evidence + "/offset-tip.png"));
        backend.stop();
        QTRY_VERIFY(!offsetTip->property("visible").toBool());
        qGuiApp->styleHints()->setColorScheme(originalScheme);
        QCOMPARE(warnings.count(), 0);
    }

void UiWorkflowTests::debugHudLongTitleLayout() {
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        QQmlComponent fixture(&engine);
        fixture.setData(R"(
            import QtQml
            QtObject {
                property QtObject settings: QtObject {
                    property var values: ({ debug: true, debugPosition: "top_left" })
                }
                property bool danmakuVisible: true
                property string status: "播放器已暂停"
                property string mediaTitle: ""
                property real position: 12345.6
                property var metrics: ({ active: 5000, dropped: 12345, presentedPerSecond: 165,
                    updatesPerSecond: 165, p95Ms: 123.4, memoryMiB: 2048.5,
                    textureEstimatedBytes: 536870912, textureBudgetBytes: 1073741824,
                    textFallbackNodes: 5000, textureFallbackReasons: { capacity: 12345 } })
            }
        )", QUrl());
        QVERIFY2(fixture.isReady(), qPrintable(fixture.errorString()));
        std::unique_ptr<QObject> backend(fixture.create());
        QVERIFY(backend);
        QQmlComponent component(&engine, QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/windows/OverlayWindow.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        std::unique_ptr<QObject> object(component.createWithInitialProperties({{"backend", QVariant::fromValue(backend.get())}}));
        auto* window = qobject_cast<QQuickWindow*>(object.get());
        QVERIFY(window);
        auto* panel = window->findChild<QQuickItem*>("overlayDebugPanel");
        auto* title = window->findChild<QQuickItem*>("overlayDebugTitle");
        auto* status = window->findChild<QQuickItem*>("overlayDebugStatus");
        auto* metrics = window->findChild<QQuickItem*>("overlayDebugMetrics");
        QVERIFY(panel && title && status && metrics);
        window->resize(1024, 720);
        window->show();
        QTRY_VERIFY(window->isExposed());
        QTRY_COMPARE(panel->width(), 320.0);
        QCOMPARE(status->property("lineCount").toInt(), 1);
        QCOMPARE(metrics->property("lineCount").toInt(), 7);
        const auto completeMetrics = metrics->property("text").toString();
        QVERIFY(completeMetrics.contains("12345.6 s"));
        QVERIFY(completeMetrics.contains("512.0"));
        QVERIFY(completeMetrics.contains("1024"));
        QVERIFY(!metrics->property("truncated").toBool());
        const auto emptyHeight = panel->height();
        QVERIFY(!title->isVisible());
        for (const auto& value : {QStringLiteral("短标题"), QStringLiteral("长媒体标题，继续显示而不撑开调试面板。").repeated(50),
                QStringLiteral("https://example.test/") + QString(1000, 'W'),
                QString::fromUtf8("播放视频😀🎵测试").repeated(100)}) {
            QVERIFY(backend->setProperty("mediaTitle", value));
            QTRY_VERIFY(title->isVisible());
            QTRY_COMPARE(title->property("text").toString(), value);
            QCOMPARE(panel->width(), 320.0);
            QVERIFY(title->property("lineCount").toInt() <= 2);
            QCOMPARE(title->property("truncated").toBool(), value.size() > 100);
            QCOMPARE(metrics->property("text").toString(), completeMetrics);
            QCOMPARE(metrics->property("lineCount").toInt(), 7);
            QCOMPARE(backend->property("mediaTitle").toString(), value);
        }
        const auto literalTitle = QStringLiteral("<b>媒体标题</b>\r\n第二行\t片段\u2028尾部");
        QVERIFY(backend->setProperty("mediaTitle", literalTitle));
        QTRY_COMPARE(title->property("text").toString(), QStringLiteral("<b>媒体标题</b> 第二行 片段 尾部"));
        QCOMPARE(title->property("textFormat").toInt(), 0); // Text.PlainText
        QCOMPARE(backend->property("mediaTitle").toString(), literalTitle);
        QVERIFY(backend->setProperty("mediaTitle", "\r\n\t "));
        QTRY_VERIFY(!title->isVisible());
        QTRY_COMPARE(panel->height(), emptyHeight);

        auto* settings = backend->property("settings").value<QObject*>();
        QVERIFY(settings);
        QVERIFY(backend->setProperty("mediaTitle", QStringLiteral("超长标题").repeated(200)));
        for (const auto width : {1024, 240, 160}) {
            window->resize(width, 720);
            QTRY_COMPARE(panel->width(), double(std::min(320, width - 32)));
            QCOMPARE(metrics->property("text").toString(), completeMetrics);
            QVERIFY(!metrics->property("truncated").toBool());
            QVERIFY(title->property("lineCount").toInt() <= 2);
            for (const auto position : {"top_left", "top_right", "bottom_left", "bottom_right"}) {
                QVERIFY(settings->setProperty("values", QVariantMap{{"debug", true}, {"debugPosition", position}}));
                const QString corner = QString::fromLatin1(position);
                QTRY_COMPARE(panel->x(), corner.endsWith("right") ? window->width() - panel->width() - 16 : 16.0);
                QTRY_COMPARE(panel->y(), corner.startsWith("bottom") ? window->height() - panel->height() - 16 : 16.0);
                QVERIFY(panel->x() >= 0 && panel->y() >= 0);
                QVERIFY(panel->x() + panel->width() <= window->width());
                QVERIFY(panel->y() + panel->height() <= window->height());
            }
        }
        window->resize(1024, 720);
        QVERIFY(panel->setProperty("textPixelSize", 24.0));
        QTRY_VERIFY(qAbs(panel->width() - 320.0 * 24 / 14) < 0.01);
        QVERIFY(title->property("lineCount").toInt() <= 2);
        QCOMPARE(metrics->property("lineCount").toInt(), 7);
        QVERIFY(!metrics->property("truncated").toBool());
        QVERIFY(panel->setProperty("textPixelSize", 14.0));
        QTRY_COMPARE(panel->width(), 320.0);
#if defined(QT_DEBUG)
        const auto buildName = QStringLiteral("debug");
#else
        const auto buildName = QStringLiteral("release");
#endif
        const auto evidence = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/debug-hud/") + buildName +
                              QStringLiteral("-dpr%1").arg(window->devicePixelRatio());
        QDir().mkpath(evidence);
        QVERIFY(window->grabWindow().save(evidence + "/long-title.png"));
        const auto hudGrab = panel->grabToImage();
        QTRY_VERIFY(hudGrab && !hudGrab->image().isNull());
        QVERIFY(hudGrab->saveToFile(evidence + "/panel.png"));
        window->resize(240, 720);
        QTRY_COMPARE(panel->width(), 208.0);
        QVERIFY(window->grabWindow().save(evidence + "/narrow.png"));
        QVERIFY(window->flags().testFlag(Qt::WindowTransparentForInput));
        QVERIFY(window->flags().testFlag(Qt::WindowDoesNotAcceptFocus));
        QCOMPARE(warnings.count(), 0);
    }
