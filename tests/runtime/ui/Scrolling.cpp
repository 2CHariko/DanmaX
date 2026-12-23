#include "../UiWorkflowTests.h"

void UiWorkflowTests::nativeWheelMotion() {
    QQmlApplicationEngine engine;
    QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
    engine.loadData(R"(
import QtQuick
import QtQuick.Layouts
import "controls/layout"
import "theme"
Window {
    width: 640; height: 480; visible: true
    property bool animate: true
    onAnimateChanged: Ui.systemAnimationsEnabled = animate
    property bool autoHide: true
    onAutoHideChanged: Ui.autoHideScrollBars = autoHide
    readonly property bool motion: Ui.motionEnabled
    PageFrame {
        anchors.fill: parent
        Item { Layout.preferredHeight: 3000; Layout.fillWidth: true }
    }
})", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/WheelHarness.qml")));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window && QTest::qWaitForWindowExposed(window));
    auto* bar = window->findChild<QQuickItem*>("pageVerticalScrollBar");
    QVERIFY(bar);
    auto* flick = bar->property("scrollTarget").value<QQuickItem*>();
    QVERIFY(flick);
    auto offset = [&] { return flick->property("contentY").toReal(); };
    auto moving = [&] { return bar->property("wheelMoving").toBool() || flick->property("moving").toBool(); };
    QElapsedTimer clock;
    clock.start();
    auto wheel = [&](QPointF point, int angle) {
        QWheelEvent event(point, window->mapToGlobal(point.toPoint()), {}, QPoint(0, angle),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        event.setTimestamp(clock.elapsed() + 1);
        QCoreApplication::sendEvent(window, &event);
    };
    const QPointF body(320, 200);
    auto* indicator = bar->findChild<QQuickItem*>("scrollThumb");
    auto* increase = bar->findChild<QQuickItem*>("scrollIncrease");
    QVERIFY(indicator && increase);
    QCOMPARE(bar->width(), 16.0);
    QTest::mouseMove(window, body.toPoint());
    QTRY_COMPARE(indicator->width(), 2.0);
    const auto distance = QGuiApplication::styleHints()->wheelScrollLines() * 24.0;
    QVERIFY(distance > 0);
    if (window->property("motion").toBool()) {
        for (const auto point : {body, QPointF(4, 200), bar->mapToScene(QPointF(bar->width()/2, 200))}) {
            flick->setProperty("contentY", 300);
            wheel(point, -120);
            QVERIFY(moving());
            QCOMPARE(offset(), 300.0);
            QTRY_VERIFY(offset() > 300 && moving());
            const auto intermediate = offset();
            QTRY_VERIFY(!moving());
            QVERIFY(offset() > intermediate);
            QVERIFY(qAbs(offset() - 300 - distance) < 1);
        }
        flick->setProperty("contentY", 300);
        wheel(body, -120);
        QTest::qWait(25);
        wheel(QPointF(4, 200), -120);
        QTest::qWait(25);
        wheel(bar->mapToScene(QPointF(bar->width()/2, 200)), -120);
        QTRY_VERIFY(!moving());
        QCOMPARE(offset(), 300 + 3 * distance);
        wheel(body, -120);
        QTest::qWait(50);
        wheel(body, 120);
        QTRY_VERIFY(!moving());
        QCOMPARE(offset(), 300 + 3 * distance);
        for (int i = 0; i < 4; ++i) { wheel(body, -30); QTest::qWait(25); }
        QTRY_VERIFY(!moving());
        QCOMPARE(offset(), 300 + 4 * distance);
        wheel(body, -120);
        QTRY_VERIFY(moving() && offset() > 300 + 4 * distance);
        flick->setProperty("contentY", 500);
        QTRY_VERIFY(!moving());
        QCOMPARE(offset(), 500.0);
        wheel(body, -120);
        QTRY_VERIFY(moving() && offset() > 500);
        const auto beforePixel = offset();
        QWheelEvent pixel(body, window->mapToGlobal(body.toPoint()), QPoint(0, 13), QPoint(0, -120),
                          Qt::NoButton, Qt::NoModifier, Qt::ScrollMomentum, false);
        QCoreApplication::sendEvent(window, &pixel);
        QCOMPARE(offset(), beforePixel - 13);
        QVERIFY(!moving());
    }
    window->setProperty("animate", false);
    const auto start = offset();
    wheel(body, -120);
    QCOMPARE(offset(), start + distance);
    QVERIFY(!moving());
    QTest::mouseMove(window, bar->mapToScene(QPointF(8, 200)).toPoint());
    QTRY_COMPARE(indicator->width(), 6.0);
    QTRY_VERIFY(increase->isVisible());
    auto* icon = increase->property("contentItem").value<QQuickItem*>();
    QVERIFY(icon && icon->width() >= 12 && icon->height() >= 12);
    const auto beforeClick = offset();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      increase->mapToScene(increase->boundingRect().center()).toPoint());
    QCOMPARE(offset(), beforeClick + 24);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, bar->mapToScene(QPointF(8, 380)).toPoint());
    QCOMPARE(offset(), beforeClick + 24 + flick->height());
    QTest::mouseMove(window, body.toPoint());
    QTRY_COMPARE(indicator->width(), 2.0);
    QTRY_COMPARE(indicator->opacity(), 0.0);
    window->setProperty("autoHide", false);
    QTRY_COMPARE(indicator->width(), 6.0);
    QCOMPARE(indicator->opacity(), 1.0);
    QCOMPARE(warnings.size(), 0);
}

void UiWorkflowTests::marginWheelCoverageAndLifecycle() {
        QPointingDevice pad("Margin regression touchpad", 7001, QInputDevice::DeviceType::TouchPad,
            QPointingDevice::PointerType::Finger, QInputDevice::Capability::Position | QInputDevice::Capability::Scroll
                | QInputDevice::Capability::PixelScroll, 5, 0);
        QQmlEngine engine; QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        QQmlComponent component(&engine);
        component.setData(R"(
import QtQuick
import QtQuick.Controls.FluentWinUI3
import "controls/scrolling"
ApplicationWindow {
    id: root; visible: true; width: 640; height: 480
    property bool overflow: true
    property bool showBar: true
    property int childWheels: 0
    property var testBar: null
    function rebuild() {
        if (testBar) testBar.destroy()
        testBar = showBar ? factory.createObject(region) : null
    }
    onShowBarChanged: rebuild()
    Component.onCompleted: rebuild()
    Item {
        id: region; objectName: "marginRegion"; anchors.fill: parent
        Flickable {
            id: flick; objectName: "marginFlick"
            x: 32; y: 24; width: parent.width - 64; height: parent.height - 48
            contentWidth: width; contentHeight: root.overflow ? height * 4 : height
            clip: true
            MouseArea {
                width: flick.width; height: flick.contentHeight
                acceptedButtons: Qt.NoButton
                onWheel: event => { root.childWheels++; event.accepted = true }
            }
        }
    }
    Component {
        id: factory
        AppScrollBar { viewport: flick; wheelRegion: region }
    }
})", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/MarginLifecycleHarness.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        std::unique_ptr<QObject> root(component.create()); QVERIFY2(root, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.get()); QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* flick = window->findChild<QQuickItem*>("marginFlick"); QVERIFY(flick);
        auto* region = window->findChild<QQuickItem*>("marginRegion"); QVERIFY(region);
        auto send = [&](QPointF point, QPoint pixels, QPoint angle, Qt::KeyboardModifiers modifiers = Qt::NoModifier,
                        const QPointingDevice* device = nullptr) {
            QWheelEvent event(point, window->mapToGlobal(point.toPoint()), pixels, angle, Qt::NoButton, modifiers,
                Qt::NoScrollPhase, false, device ? Qt::MouseEventSynthesizedBySystem : Qt::MouseEventNotSynthesized,
                device ? device : QPointingDevice::primaryPointingDevice());
            QCoreApplication::sendEvent(window, &event);
        };
        for (const int width : {360, 640}) {
            window->resize(width, 480); QTest::qWait(40);
            const QList<QPointF> points{{8, 120}, {width - 24.0, 120}, {width - 2.0, 120},
                {width / 2.0, 8}, {width / 2.0, 476}};
            for (const auto* device : {static_cast<const QPointingDevice*>(nullptr), static_cast<const QPointingDevice*>(&pad)}) {
                for (const auto point : points) {
                    flick->setProperty("contentY", 100.0);
                    send(point, QPoint(0, -17), QPoint(0, 120), Qt::NoModifier, device);
                    QTRY_COMPARE(flick->property("contentY").toReal(), 117.0);
                    send(point, {}, QPoint(0, -120), Qt::ShiftModifier, device);
                    QCOMPARE(flick->property("contentY").toReal(), 117.0);
                    send(point, QPoint(-31, 0), QPoint(0, -120), Qt::NoModifier, device);
                    QCOMPARE(flick->property("contentY").toReal(), 117.0);
                }
            }
        }
        flick->setProperty("contentY", 100.0);
        const auto childBefore = root->property("childWheels").toInt();
        send(QPointF(100, 120), QPoint(0, -17), {});
        QCOMPARE(root->property("childWheels").toInt(), childBefore + 1);
        QCOMPARE(flick->property("contentY").toReal(), 100.0);
        root->setProperty("overflow", false); QTest::qWait(40); flick->setProperty("contentY", 0.0);
        send(QPointF(8, 120), QPoint(0, -17), {}); QCOMPARE(flick->property("contentY").toReal(), 0.0);
        root->setProperty("overflow", true); QTest::qWait(40);
        for (int i = 0; i < 4; ++i) {
            QPointer<QObject> bar = root->property("testBar").value<QObject*>(); QVERIFY(bar);
            QCOMPARE(region->findChildren<QObject*>("scrollMarginVertical").size(), 1);
            QCOMPARE(region->findChildren<QObject*>("scrollMarginHorizontal").size(), 1);
            bar->setProperty("visible", false); flick->setProperty("contentY", 100.0);
            send(QPointF(8, 120), QPoint(0, -17), {}); QCOMPARE(flick->property("contentY").toReal(), 100.0);
            root->setProperty("showBar", false); QTRY_VERIFY(bar.isNull());
            QTRY_COMPARE(region->findChildren<QObject*>("scrollMarginVertical").size(), 0);
            QTRY_COMPARE(region->findChildren<QObject*>("scrollMarginHorizontal").size(), 0);
            send(QPointF(8, 120), QPoint(0, -17), {}); QCOMPARE(flick->property("contentY").toReal(), 100.0);
            root->setProperty("showBar", true); QTest::qWait(20);
            send(QPointF(8, 120), QPoint(0, -17), {}); QCOMPARE(flick->property("contentY").toReal(), 117.0);
        }
        QCOMPARE(warnings.count(), 0);
    }

void UiWorkflowTests::globalScrollLayout() {
        const QString output = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/global-scroll")
            + qEnvironmentVariable("DANMAKU_UI_CAPTURE_SUFFIX");
        QDir().mkpath(output);
        QTemporaryDir directory;
        auto cached = parseOnlineDanmaku(R"({"comments":[{"p":"1,1,16777215,user","m":"hello"}]})");
        for (int i = 0; i < 24; ++i) {
            cached.metadata = {{"server", "https://example.test"}, {"animeId", "42"},
                {"episodeId", QString::number(i + 1)}, {"animeTitle", QString("缓存番剧 %1").arg(i, 2, 10, QChar('0'))},
                {"episodeTitle", "用于检查换行与滚动的剧集名称"}, {"downloadedAt", "2026-10-15T00:00:00.000Z"}};
            QVERIFY(saveCachedDanmaku(directory.filePath("cache/danmaku"), cached).isEmpty());
        }
        AppController backend(directory.filePath("data"), nullptr, {}, directory.filePath("cache"));
        // This layout fixture never uses public network services.
        qobject_cast<AnimeMetadataService*>(backend.metadata())->setBaseUrl("http://127.0.0.1:1");
        auto* settings = qobject_cast<SettingsStore*>(backend.settings());
        QVERIFY(settings->setValue("micaEnabled", false));
        QStringList servers;
        for (int i = 0; i < 8; ++i) servers.append(QString("https://server%1.example.test").arg(i));
        QVERIFY(settings->setDanmakuServers(servers));
        auto* logs = qobject_cast<LogModel*>(backend.logs());
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        window->show(); QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate(); QVERIFY(QTest::qWaitForWindowActive(window));
        std::function<QQuickItem*(QQuickItem*, const QString&)> find = [&](QQuickItem* parent, const QString& name) -> QQuickItem* {
            if (parent->objectName() == name) return parent;
            for (auto* child : parent->childItems()) if (auto* result = find(child, name)) return result;
            return nullptr;
        };
        auto findWindow = [&](const QString& name) { return find(window->contentItem(), name); };
        auto checkBar = [&](QQuickItem* bar) {
            auto* viewport = bar->property("viewport").value<QQuickItem*>(); QVERIFY(viewport);
            QCOMPARE(qRound(bar->property("trailingEdge").toReal() - bar->x() - bar->width()), 4);
            const auto viewportRight = viewport->mapToScene(QPointF(viewport->width(), 0)).x();
            QVERIFY(bar->mapToScene(QPointF()).x() >= viewportRight + 8 - 0.01);
            QCOMPARE(qRound(bar->height()), qRound(viewport->height()));
            QCOMPARE(qRound(bar->mapToScene(QPointF()).y()), qRound(viewport->mapToScene(QPointF()).y()));
        };
        const auto cursor = QCursor::pos();
        const auto cursorRestore = qScopeGuard([cursor] { QCursor::setPos(cursor); });
        auto drag = [&](QQuickItem* bar, QObject* flick) {
            bar->setProperty("position", 0.0);
            QTest::qWait(40);
            QVERIFY(bar->property("size").toReal() < 1);
            auto* grip = bar->property("contentItem").value<QQuickItem*>(); QVERIFY(grip);
            const auto start = grip->mapToScene(grip->boundingRect().center()).toPoint();
            const auto end = bar->mapToScene(QPointF(bar->width() / 2, bar->height() * 0.85)).toPoint();
            QVERIFY(start.x() >= 0 && start.x() < window->width() && start.y() >= 0 && start.y() < window->height());
            QVERIFY(end.x() >= 0 && end.x() < window->width() && end.y() >= 0 && end.y() < window->height());
            QCursor::setPos(window->mapToGlobal(start)); QTest::mouseMove(window, start);
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
            QTest::mouseMove(window, end, 60); QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, end);
            QTRY_VERIFY(flick->property("contentY").toReal() > 0);
        };
        auto wheelOnBar = [&](QQuickItem* bar, QObject* flick, QObject* outer = nullptr, bool overflowing = true) {
            bar->setProperty("position", 0.0); QTest::qWait(40);
            const auto start = flick->property("contentY").toReal();
            const auto outerStart = outer ? outer->property("contentY").toReal() : 0;
            auto* grip = bar->property("contentItem").value<QQuickItem*>(); QVERIFY(grip);
            const auto point = grip->mapToScene(grip->boundingRect().center());
            QCursor::setPos(window->mapToGlobal(point.toPoint())); QTest::mouseMove(window, point.toPoint());
            auto wheel = [&](QPoint pixels, QPoint angle, bool onTrack = false) {
                const auto target = onTrack ? bar->mapToScene(QPointF(bar->width() / 2, bar->height() * 0.85)) : point;
                QCursor::setPos(window->mapToGlobal(target.toPoint())); QTest::mouseMove(window, target.toPoint());
                QWheelEvent event(target, window->mapToGlobal(target.toPoint()), pixels, angle,
                    Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                // Moving to the track may have advanced an animation frame.
                const auto before = flick->property("contentY").toReal();
                QCoreApplication::sendEvent(window, &event);
                return before;
            };
            wheel({}, QPoint(0, -120));
            if (!overflowing) {
                QCOMPARE(flick->property("contentY").toReal(), start);
                if (outer) QCOMPARE(outer->property("contentY").toReal(), outerStart);
                return;
            }
            QTRY_VERIFY(flick->property("contentY").toReal() >= start + 17);
            const auto afterAngle = wheel(QPoint(0, 17), QPoint(0, -120), true);
            QCOMPARE(flick->property("contentY").toReal(), afterAngle - 17);
            QVERIFY(!bar->property("wheelMoving").toBool());
            wheel(QPoint(0, -100000), {});
            QTRY_VERIFY(flick->property("atYEnd").toBool());
            const auto end = flick->property("contentY").toReal();
            wheel({}, QPoint(0, -120)); QCOMPARE(flick->property("contentY").toReal(), end);
            wheel(QPoint(0, 100000), {});
            QTRY_VERIFY(flick->property("atYBeginning").toBool());
            QCOMPARE(flick->property("contentY").toReal(), start);
            wheel({}, QPoint(0, 120)); QCOMPARE(flick->property("contentY").toReal(), start);
            if (outer) QCOMPARE(outer->property("contentY").toReal(), outerStart);
        };
        for (const auto& theme : {QString("light"), QString("dark")}) {
            QVERIFY(settings->setValue("theme", theme));
            for (const int width : {800, 1080}) {
                window->resize(width, width == 800 ? 600 : 760);
                for (const int index : {0, 1, 3, 4}) {
                    QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, index)));
                    QTRY_VERIFY(!window->property("navigationRunning").toBool());
                    const QString name = QStringList{"homePage", "playerPage", "", "settingsPage", "aboutPage"}.at(index);
                    auto* page = findWindow(name); QVERIFY(page);
                    auto* nav = findWindow("mainNavigation"); QVERIFY(nav);
                    QTRY_COMPARE(page->width() + nav->width() + 1, qreal(window->width()));
                    auto* bar = find(page, "pageVerticalScrollBar"); QVERIFY(bar); checkBar(bar);
                    QCOMPARE(page->property("leftPadding").toReal(), page->property("rightPadding").toReal());
                    const auto viewportWidth = page->property("availableWidth").toReal();
                    bar->setProperty("active", true); QTest::qWait(10);
                    QCOMPARE(page->property("availableWidth").toReal(), viewportWidth);
                    if (index == 3) {
                        auto* pageFlick = page->property("contentItem").value<QObject*>(); QVERIFY(pageFlick);
                        checkWheelMargins(window, bar, pageFlick); wheelOnBar(bar, pageFlick);
                    }
                }
                window->setProperty("selectedPage", 2);
                QTRY_VERIFY(!window->property("navigationRunning").toBool());
                logs->clear();
                for (int i = 0; i < 80; ++i) logs->append("INFO", QString("日志 %1：用于验证长文字换行和完整滚动条交互区域。").arg(i));
                auto* logList = findWindow("logList"); QVERIFY(logList);
                auto* logBar = findWindow("logVerticalScrollBar"); QVERIFY(logBar);
                QTest::qWait(80); checkBar(logBar); checkWheelMargins(window, logBar, logList);
                wheelOnBar(logBar, logList); drag(logBar, logList);
                QVERIFY(window->grabWindow().save(output + QString("/logs-%1-%2.png").arg(theme).arg(width)));
                const auto logWidth = logList->width();
                logs->clear(); logs->append("INFO", "单条日志");
                QTRY_VERIFY(logBar->property("size").toReal() >= 1);
                QCOMPARE(logList->width(), logWidth);

                window->setProperty("selectedPage", 3);
                QTRY_VERIFY(!window->property("navigationRunning").toBool());
                auto* settingsPage = findWindow("settingsPage"); QVERIFY(settingsPage);
                QVERIFY(QMetaObject::invokeMethod(settingsPage, "focusOnlineSettings"));
                auto* serverDialog = window->findChild<QObject*>("danmakuServerDialog"); QVERIFY(serverDialog);
                QTRY_VERIFY(serverDialog->property("opened").toBool());
                auto* serverScroll = findWindow("serverScrollView"); QVERIFY(serverScroll);
                auto* serverBar = findWindow("serverVerticalScrollBar"); QVERIFY(serverBar);
                auto* serverFlick = serverScroll->property("contentItem").value<QObject*>(); QVERIFY(serverFlick);
                checkBar(serverBar);
                checkWheelMargins(window, serverBar, serverFlick, settingsPage->property("contentItem").value<QObject*>());
                wheelOnBar(serverBar, serverFlick); drag(serverBar, serverFlick);
                auto* serverFooter = serverDialog->property("footer").value<QQuickItem*>(); QVERIFY(serverFooter);
                const auto footerPoint = serverFooter->mapToScene(QPointF(4, serverFooter->height() / 2));
                const auto serverBeforeFooter = serverFlick->property("contentY").toReal();
                auto* settingsFlick = settingsPage->property("contentItem").value<QObject*>(); QVERIFY(settingsFlick);
                const auto settingsBeforeFooter = settingsFlick->property("contentY").toReal();
                QWheelEvent footerEvent(footerPoint, window->mapToGlobal(footerPoint.toPoint()), QPoint(0, -17), {},
                    Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(window, &footerEvent);
                QCOMPARE(serverFlick->property("contentY").toReal(), serverBeforeFooter);
                QCOMPARE(settingsFlick->property("contentY").toReal(), settingsBeforeFooter);
                QVERIFY(window->grabWindow().save(output + QString("/servers-%1-%2.png").arg(theme).arg(width)));
                QVERIFY(QMetaObject::invokeMethod(serverDialog, "close"));
                QTRY_VERIFY(!serverDialog->property("visible").toBool());
            }
        }
        QStringList errors;
        for (const auto& args : warnings)
            for (const auto& error : args.first().value<QList<QQmlError>>())
                errors.append(error.toString());
        QVERIFY2(warnings.isEmpty(), qPrintable(errors.join('\n')));
        backend.stop();
    }
