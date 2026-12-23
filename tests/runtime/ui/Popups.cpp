#include "../UiWorkflowTests.h"

void UiWorkflowTests::popupSurfaceAndMotion() {
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.loadData(R"(
import QtQuick
import QtQuick.Controls.FluentWinUI3
import "controls/popups"
import "theme"
ApplicationWindow {
    visible: true; width: 800; height: 600
    function motion(enabled) { Ui.systemAnimationsEnabled = enabled }
    AppComboBox { objectName: "choice"; x: 24; y: 40; width: 240; model: ["第一项", "第二项", "第三项"] }
    Item { id: anchor; x: 300; y: 44; width: 208; height: 32 }
    AppMenu {
        objectName: "menu"; parent: anchor; anchorItem: anchor
        AppMenuItem { text: "显示弹幕"; checkable: true; checked: true }
        AppMenuItem { text: "搜索弹幕" }
    }
    AppFlyout {
        id: tall; objectName: "tallFlyout"; anchorItem: anchor
        body: Item {
            width: parent ? parent.width : 0
            implicitHeight: 700
            Button { id: last; y: 650; text: "设置" }
        }
        onOpened: reveal(last)
    }
}
)", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/SurfaceProbe.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* choice = window->findChild<QObject*>("choice"); auto* menu = window->findChild<QObject*>("menu");
        QVERIFY(choice && menu); auto* popup = choice->property("popup").value<QObject*>(); QVERIFY(popup);
        QSignalSpy comboFrames(choice, SIGNAL(popupRevealProgressChanged()));
        QSignalSpy menuFrames(menu, SIGNAL(revealProgressChanged()));
        QVERIFY(QMetaObject::invokeMethod(window, "motion", Q_ARG(QVariant, true)));
        QVERIFY(QMetaObject::invokeMethod(popup, "open")); QTRY_VERIFY(popup->property("opened").toBool());
        QVERIFY(comboFrames.size() > 2);
        QVERIFY(QMetaObject::invokeMethod(menu, "open"));
        QTest::qWait(50);
        QCOMPARE(menu->property("y").toReal(), 36.0); // Opens below when there is no room above.
        QTRY_VERIFY(menu->property("opened").toBool());
        QCOMPARE(menu->property("y").toReal(), 36.0);
        QVERIFY(menuFrames.size() > 2);
        const auto output = qEnvironmentVariable("DANMAKU_POPUP_ARTIFACTS");
        for (const auto theme : {Qt::ColorScheme::Light, Qt::ColorScheme::Dark}) {
            QGuiApplication::styleHints()->setColorScheme(theme); QTest::qWait(80);
            auto* comboSurface = popup->property("background").value<QQuickItem*>();
            auto* menuSurface = menu->property("background").value<QQuickItem*>(); QVERIFY(comboSurface && menuSurface);
            QCOMPARE(comboSurface->property("color"), menuSurface->property("color"));
            QCOMPARE(comboSurface->property("color").value<QColor>().alpha(), 255);
            auto* shadowLoader = comboSurface->findChild<QObject*>("popupShadowLoader"); QVERIFY(shadowLoader);
            if (comboSurface->property("shadowEnabled").toBool()) {
                const auto point = comboSurface->mapToScene(QPointF(comboSurface->width() / 2, comboSurface->height() + 6));
                const auto pixel = (point * window->devicePixelRatio()).toPoint();
                const auto withShadow = window->grabWindow(); QVERIFY(withShadow.rect().contains(pixel));
                const auto shaded = withShadow.pixelColor(pixel);
                QVERIFY(comboSurface->setProperty("shadowEnabled", false)); QTest::qWait(60);
                const auto plain = window->grabWindow().pixelColor(pixel);
                QVERIFY2(shaded != plain, "The popup shadow must visibly extend below its surface.");
                QVERIFY(comboSurface->setProperty("shadowEnabled", true)); QTest::qWait(60);
            } else {
                QVERIFY(!shadowLoader->property("active").toBool());
            }
            if (!output.isEmpty()) {
                QVERIFY(QDir().mkpath(output));
                QVERIFY(window->grabWindow().save(output + (theme == Qt::ColorScheme::Light ? "/surface-light.png" : "/surface-dark.png")));
            }
        }
        QVERIFY(QMetaObject::invokeMethod(menu, "close")); QVERIFY(QMetaObject::invokeMethod(popup, "close"));
        QTRY_VERIFY(!menu->property("visible").toBool() && !popup->property("visible").toBool());
        comboFrames.clear(); menuFrames.clear();
        QVERIFY(QMetaObject::invokeMethod(window, "motion", Q_ARG(QVariant, false)));
        QVERIFY(QMetaObject::invokeMethod(popup, "open")); QTRY_VERIFY(popup->property("opened").toBool());
        QVERIFY(QMetaObject::invokeMethod(menu, "open")); QTRY_VERIFY(menu->property("opened").toBool());
        QCOMPARE(choice->property("popupRevealProgress").toReal(), 1.0);
        QCOMPARE(menu->property("revealProgress").toReal(), 1.0);
        QVERIFY(comboFrames.size() <= 1 && menuFrames.size() <= 1);
        QVERIFY(QMetaObject::invokeMethod(menu, "close"));
        QVERIFY(QMetaObject::invokeMethod(popup, "close"));
        auto* tall = window->findChild<QObject*>("tallFlyout"); QVERIFY(tall);
        QVERIFY(QMetaObject::invokeMethod(tall, "open"));
        QTRY_VERIFY(tall->property("opened").toBool());
        auto* view = tall->findChild<QQuickItem*>("flyoutViewport"); QVERIFY(view);
        QVERIFY(view->property("interactive").toBool());
        QVERIFY(view->property("contentY").toReal() > 0);
        QVERIFY(view->height() + view->property("contentY").toReal() >= 680);
        QVERIFY(QMetaObject::invokeMethod(tall, "close"));
        QVERIFY(QMetaObject::invokeMethod(window, "motion", Q_ARG(QVariant, true)));
        QCOMPARE(warnings.size(), 0);
        window->close();
    }

void UiWorkflowTests::popupMaterialAndHitArea() {
    const auto originalTheme = QGuiApplication::styleHints()->colorScheme();
    const auto cursor = QCursor::pos();
    const auto restore = qScopeGuard([=] {
        QGuiApplication::styleHints()->setColorScheme(originalTheme);
        QCursor::setPos(cursor);
    });
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
    QQmlApplicationEngine engine;
    QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
    engine.loadData(R"(
import QtQuick
import QtQuick.Controls.FluentWinUI3
import "controls/popups"
import "theme"
ApplicationWindow {
    id: host
    visible: true; width: 600; height: 400
    property bool warm: true
    property bool striped: false
    property bool neutral: false
    property bool transparency: true
    Binding { target: Ui; property: "transparencyEnabled"; value: host.transparency }
    Rectangle {
        anchors.fill: parent
        readonly property bool popupBackdropRoot: true
        color: host.neutral ? "#2d3340" : host.warm ? "#e04020" : "#2040e0"
        Row {
            x: 128; height: parent.height
            visible: host.striped
            Repeater {
                model: 20
                Rectangle { width: 6; height: host.height; color: index % 2 ? "white" : "black" }
            }
        }
        AppComboBox { objectName: "shortChoice"; x: 64; y: 90; width: 160; model: ["跟随系统", "浅色", "深色"] }
        Item { id: anchor; x: 360; y: 140; width: 160; height: 32 }
        AppMenu {
            objectName: "shortMenu"; parent: anchor; anchorItem: anchor
            AppMenuItem { objectName: "firstCommand"; text: "选择"; checkable: true; checked: true }
            AppMenuItem { objectName: "secondCommand"; text: "关闭" }
        }
    }
})", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/PopupHitProbe.qml")));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window && QTest::qWaitForWindowExposed(window));
    auto* choice = window->findChild<QQuickItem*>("shortChoice"); QVERIFY(choice);
    auto* popup = choice->property("popup").value<QObject*>(); QVERIFY(popup);
    auto* surface = popup->property("background").value<QQuickItem*>(); QVERIFY(surface);
    auto* list = choice->property("popupList").value<QQuickItem*>(); QVERIFY(list);
    auto* menu = window->findChild<QObject*>("shortMenu"); QVERIFY(menu);
    auto* command = window->findChild<QQuickItem*>("firstCommand"); QVERIFY(command);
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    QCursor::setPos(window->mapToGlobal(QPoint(1, 1)));
    auto open = [](QObject* panel) {
        QVERIFY(QMetaObject::invokeMethod(panel, "open"));
        QTRY_VERIFY(panel->property("opened").toBool());
    };
    auto close = [](QObject* panel) {
        QVERIFY(QMetaObject::invokeMethod(panel, "close"));
        QTRY_VERIFY(!panel->property("visible").toBool());
    };
    open(popup);
    QCOMPARE(list->width(), surface->width() - 8);
    const bool gpu = surface->property("effectsAvailable").toBool();
    QCOMPARE(surface->property("materialActive").toBool(), gpu);
    const auto sample = [&] {
        const auto point = surface->mapToScene(QPointF(112, 58)) * window->devicePixelRatio();
        return window->grabWindow().pixelColor(point.toPoint());
    };
    const QColor warm = sample();
    close(popup);
    QTRY_VERIFY(!surface->property("materialActive").toBool());
    window->setProperty("warm", false);
    open(popup);
    const QColor cool = sample();
    if (gpu) {
        QVERIFY2(warm.red() > cool.red() + 8 && cool.blue() > warm.blue() + 8,
                 qPrintable(warm.name() + " / " + cool.name()));
        close(popup);
        window->setProperty("striped", true);
        open(popup);
        const auto image = window->grabWindow();
        const auto pixel = [&](int x) {
            return image.pixelColor((surface->mapToScene(QPointF(x, 58)) * window->devicePixelRatio()).toPoint()).green();
        };
        // Alternating 6 px stripes must lose detail, not just show through a tinted panel.
        int low = 255, high = 0;
        for (int x = 92; x < 140; ++x) {
            low = std::min(low, pixel(x));
            high = std::max(high, pixel(x));
        }
        QVERIFY2(high - low < 15, qPrintable(QString("contrast=%1").arg(high - low)));
        const auto output = qEnvironmentVariable("DANMAKU_POPUP_ARTIFACTS");
        if (!output.isEmpty()) {
            QVERIFY(QDir().mkpath(output));
            QVERIFY(image.save(output + "/material-stripes.png"));
        }
    } else {
        QCOMPARE(warm, cool);
    }
    close(popup);
    window->setProperty("striped", false);
    window->setProperty("neutral", true);
    const auto pitch = choice->property("popupRowHeight").toReal();
    for (auto theme : {Qt::ColorScheme::Light, Qt::ColorScheme::Dark}) {
        const bool dark = theme == Qt::ColorScheme::Dark;
        QGuiApplication::styleHints()->setColorScheme(theme);
        open(popup);
        QCOMPARE(surface->height(), 3 * pitch + 10);
        const auto origin = surface->mapToScene(QPointF()) * window->devicePixelRatio();
        QVERIFY(qAbs(origin.y() - qRound(origin.y())) < 0.01);
        auto* row = list->property("currentItem").value<QQuickItem*>(); QVERIFY(row);
        auto* plate = row->property("background").value<QQuickItem*>(); QVERIFY(plate);
        const auto edge = list->mapToScene(QPointF(list->width() - 10, pitch * 1.5)).toPoint();
        QTest::mouseMove(window, list->mapToScene(QPointF(90, pitch / 2)).toPoint());
        QTRY_COMPARE(plate->property("color").value<QColor>(), QColor(dark ? "#0AFFFFFF" : "#06000000"));
        QTest::mouseMove(window, edge);
        QTRY_COMPARE(plate->property("color").value<QColor>(), QColor(dark ? "#0FFFFFFF" : "#09000000"));
        auto* hovered = choice->property("hoveredRow").value<QQuickItem*>(); QVERIFY(hovered);
        auto* next = hovered->property("background").value<QQuickItem*>(); QVERIFY(next);
        QCOMPARE(next->property("color"), plate->property("color"));
        QCOMPARE(next->mapToItem(plate, QPointF()).y() - plate->height(), 4.0);
        QTest::qWait(50);
        const auto image = window->grabWindow();
        const auto pixel = [&](int x, qreal y) {
            return image.pixelColor((list->mapToScene(QPointF(x, y)) * window->devicePixelRatio()).toPoint());
        };
        const auto gap = pixel(110, pitch).green();
        for (int dy : {-6, 6})
            QVERIFY((pixel(110, pitch + dy).green() - gap) * (dark ? 1 : -1) > 3);
        if (window->devicePixelRatio() == 1) {
            // All four intervening pixels must be clear of both backplates.
            for (int dy = -2; dy < 2; ++dy)
                QVERIFY(qAbs(pixel(110, pitch + dy).green() - gap) <= 4);
        }
        if (gpu) {
            int low = 255, high = 0;
            for (int x = 90; x < 130; ++x) {
                const int green = pixel(x, pitch * 2.5).green();
                low = std::min(low, green);
                high = std::max(high, green);
            }
            QVERIFY2(high - low >= 2 && high - low <= 6, qPrintable(QString("grain=%1").arg(high - low)));
            const auto bg = pixel(110, pitch * 2.5);
            QVERIFY(bg.blue() - bg.red() > 7);
        }
        const auto output = qEnvironmentVariable("DANMAKU_POPUP_ARTIFACTS");
        if (!output.isEmpty()) {
            QVERIFY(QDir().mkpath(output));
            QVERIFY(image.save(output + (dark ? "/adjacent-dark.png" : "/adjacent-light.png")));
        }
        if (!dark) close(popup);
    }
    QTest::mouseMove(window, QPoint(1, 1));
    window->setProperty("transparency", false);
    QTRY_VERIFY(!surface->property("materialActive").toBool());
    QTRY_COMPARE(sample(), surface->property("color").value<QColor>());
    const auto edge = list->mapToScene(QPointF(list->width() - 1, pitch * 2 - 1)).toPoint();
    QTest::mouseMove(window, edge);
    QTRY_VERIFY(choice->property("hoveredRow").value<QQuickItem*>() != nullptr);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, edge);
    QTRY_COMPARE(choice->property("currentIndex").toInt(), 1);
    QTRY_VERIFY(!popup->property("visible").toBool());
    open(menu);
    QCOMPARE(menu->property("count").toInt(), 2);
    QCOMPARE(menu->property("height").toReal(), command->height() * 2 + 6);
    QCOMPARE(menu->property("leftPadding"), menu->property("rightPadding"));
    QCOMPARE(command->width(), menu->property("width").toReal() - 2);
    auto* second = window->findChild<QQuickItem*>("secondCommand"); QVERIFY(second);
    QCOMPARE(command->property("textPadding").toReal(), 28.0);
    QCOMPARE(second->property("textPadding").toReal(), 28.0);
    auto* firstPlate = command->property("background").value<QQuickItem*>(); QVERIFY(firstPlate);
    auto* secondPlate = second->property("background").value<QQuickItem*>(); QVERIFY(secondPlate);
    QCOMPARE(firstPlate->x(), 4.0);
    QCOMPARE(secondPlate->mapToItem(firstPlate, QPointF()).y() - firstPlate->height(), 4.0);
    QSignalSpy triggered(command, SIGNAL(triggered()));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      command->mapToScene(QPointF(command->width() - 2, command->height() - 1)).toPoint());
    QTRY_COMPARE(triggered.size(), 1);
    QTRY_VERIFY(!menu->property("visible").toBool());
    const auto shortWidth = menu->property("width").toReal();
    window->setProperty("transparency", true);
    window->setProperty("neutral", false);
    menu->setProperty("headerText", QStringLiteral("当前来源 · ") + QString("danmaku-api.").repeated(8));
    for (const bool red : {true, false}) {
        window->setProperty("warm", red);
        open(menu);
        auto* panel = menu->property("background").value<QQuickItem*>(); QVERIFY(panel);
        QVERIFY(panel->width() > shortWidth);
        QVERIFY(panel->mapToScene(QPointF(panel->width(), 0)).x() <= window->width() - 11);
        QCOMPARE(panel->property("materialActive").toBool(), gpu);
        QTest::mouseMove(window, second->mapToScene(second->boundingRect().center()).toPoint());
        QTest::qWait(150);
        const auto image = window->grabWindow();
        if (gpu) {
            const auto point = command->mapToScene(QPointF(command->width() - 40, command->height() / 2));
            const auto color = image.pixelColor((point * window->devicePixelRatio()).toPoint());
            const auto delta = color.red() - color.blue();
            QVERIFY2((red ? delta : -delta) > 4 && std::abs(delta) <= 16, qPrintable(color.name()));
        }
        const auto output = qEnvironmentVariable("DANMAKU_POPUP_ARTIFACTS");
        if (!output.isEmpty())
            QVERIFY(image.save(output + (red ? "/menu-red.png" : "/menu-blue.png")));
        close(menu);
    }
    QCOMPARE(warnings.size(), 0);
}

void UiWorkflowTests::settingsThemePopup() {
    const auto theme = QGuiApplication::styleHints()->colorScheme();
    const auto restore = qScopeGuard([theme] { QGuiApplication::styleHints()->setColorScheme(theme); });
    QTemporaryDir directory;
    AppController backend(directory.path(), nullptr, {}, directory.path());
    auto* settings = qobject_cast<SettingsStore*>(backend.settings());
    settings->setDanmakuServers({});
    settings->setValue("micaEnabled", true);
    WindowBackdropController backdrop(settings, nullptr);
    QQmlApplicationEngine engine;
    QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
    engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}, {"selectedPage", 3},
                                 {"backdrop", QVariant::fromValue(&backdrop)}});
    engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
    backdrop.attach(window);
    window->resize(960, 760);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    QTRY_VERIFY(!window->property("navigationRunning").toBool());
    auto* choice = window->findChild<QQuickItem*>("settingsThemeChoice"); QVERIFY(choice);
    auto* popup = choice->property("popup").value<QObject*>(); QVERIFY(popup);
    auto* list = choice->property("popupList").value<QQuickItem*>(); QVERIFY(list);
    auto* surface = popup->property("background").value<QQuickItem*>(); QVERIFY(surface);
    const auto output = qEnvironmentVariable("DANMAKU_POPUP_ARTIFACTS");
    for (auto scheme : {Qt::ColorScheme::Light, Qt::ColorScheme::Dark}) {
        QGuiApplication::styleHints()->setColorScheme(scheme);
        choice->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_F4);
        QTRY_VERIFY(popup->property("opened").toBool());
        if (surface->property("effectsAvailable").toBool() && backend.uiPreferences()->property("transparencyEnabled").toBool()) {
            auto* source = surface->property("backdrop").value<QQuickItem*>(); QVERIFY(source);
            QCOMPARE(source->objectName(), QStringLiteral("mainScene"));
        }
        QTest::mouseMove(window, list->mapToScene(list->boundingRect().center()).toPoint());
        QTRY_VERIFY(choice->property("hoveredRow").value<QQuickItem*>());
        if (!output.isEmpty()) {
            QVERIFY(QDir().mkpath(output));
            QTest::qWait(100);
            QVERIFY(window->grabWindow().save(output + (scheme == Qt::ColorScheme::Dark
                ? "/settings-dark.png" : "/settings-light.png")));
        }
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!popup->property("visible").toBool());
        QCOMPARE(choice->property("currentIndex").toInt(), 0);
    }
    QCOMPARE(warnings.size(), 0);
}

void UiWorkflowTests::comboSelectedItemPlacement() {
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.loadData(R"(
import QtQuick
import QtQuick.Controls.FluentWinUI3
import "controls/popups"
ApplicationWindow {
    id: root; visible: true; width: 800; height: 600
    property real anchorY: 260
    AppComboBox { objectName: "choice"; x: 240; y: root.anchorY; width: 280; hoverEnabled: false; model: ["第一项", "第二项", "第三项"] }
}
)", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/SelectedRowProbe.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window)); window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        auto* choice = window->findChild<QQuickItem*>("choice"); QVERIFY(choice);
        auto* popup = choice->property("popup").value<QObject*>(); QVERIFY(popup);
        auto* list = choice->property("popupList").value<QQuickItem*>(); QVERIFY(list);
        const auto output = qEnvironmentVariable("DANMAKU_POPUP_ARTIFACTS");
        for (const auto theme : {Qt::ColorScheme::Light, Qt::ColorScheme::Dark}) {
            QGuiApplication::styleHints()->setColorScheme(theme);
            for (const int count : {5, 120}) {
                QStringList rows; for (int i = 0; i < count; ++i) rows << QString::fromUtf8("选项 %1").arg(i + 1);
                choice->setProperty("model", rows);
                for (const int anchor : {40, 260, 520}) for (const int index : {0, count / 2, count - 1}) {
                    window->setProperty("anchorY", anchor); choice->setProperty("currentIndex", index);
                    QCursor::setPos(window->mapToGlobal(QPoint(1, 1))); choice->forceActiveFocus();
                    QVERIFY(QMetaObject::invokeMethod(popup, "open")); QTRY_VERIFY(popup->property("opened").toBool());
                    QVERIFY(choice->property("faceplateHidden").toBool());
                    for (const auto* part : {"contentItem", "indicator", "background"}) {
                        auto* item = choice->property(part).value<QQuickItem*>(); QVERIFY(item); QCOMPARE(item->opacity(), 0.0);
                    }
                    auto* selected = list->property("currentItem").value<QQuickItem*>(); QVERIFY(selected);
                    auto* highlight = selected->property("background").value<QQuickItem*>(); QVERIFY(highlight);
                    QVERIFY(highlight->property("selected").toBool());
                    QCOMPARE(highlight->width(), popup->property("width").toReal() - 12);
                    QCOMPARE(highlight->x(), 2.0);
                    QCOMPARE(highlight->y(), 2.0);
                    QCOMPARE(highlight->height(), selected->height() - 4);
                    QCOMPARE(highlight->property("radius").toReal(), 3.0);
                    auto* indicator = selected->findChild<QQuickItem*>("comboSelectionIndicator"); QVERIFY(indicator);
                    QCOMPARE(indicator->x(), 3.0);
                    auto* label = selected->property("contentItem").value<QQuickItem*>(); QVERIFY(label);
                    QCOMPARE(label->x(), 13.0);
                    const auto rowCenter = selected->mapToGlobal(QPointF(0, selected->height() / 2));
                    const auto fieldCenter = choice->mapToGlobal(QPointF(0, choice->height() / 2));
                    QVERIFY2(std::abs(rowCenter.y() - fieldCenter.y()) <= 1.0,
                        qPrintable(QString("count=%1 index=%2 anchor=%3 error=%4").arg(count).arg(index).arg(anchor).arg(rowCenter.y() - fieldCenter.y())));
                    const auto top = list->mapToGlobal(QPointF());
                    const auto hostTop = window->mapToGlobal(QPointF());
                    QVERIFY(top.y() >= hostTop.y() + 7);
                    QVERIFY(top.y() + list->height() <= hostTop.y() + window->height() - 7);
                    if (!output.isEmpty() && anchor == 260 && index == count / 2) {
                        QVERIFY(QDir().mkpath(output));
                        QVERIFY(window->grabWindow().save(output + QString("/aligned-%1-%2.png").arg(theme == Qt::ColorScheme::Dark ? "dark" : "light").arg(count)));
                    }
                    QTest::keyClick(window, Qt::Key_Escape); QTRY_VERIFY(!popup->property("visible").toBool());
                    QVERIFY(!choice->property("faceplateHidden").toBool()); QVERIFY(choice->hasActiveFocus());
                    QCOMPARE(choice->property("contentItem").value<QQuickItem*>()->opacity(), 1.0);
                }
            }
        }
        // Editable and unselected fields retain their editor instead of hiding it.
        window->setProperty("anchorY", 260); choice->setProperty("editable", true);
        choice->forceActiveFocus(); QVERIFY(QMetaObject::invokeMethod(popup, "open"));
        QTRY_VERIFY(popup->property("opened").toBool());
        QVERIFY(!choice->property("faceplateHidden").toBool());
        QVERIFY(popup->property("y").toReal() >= choice->height());
        QTest::keyClick(window, Qt::Key_Escape); QTRY_VERIFY(!popup->property("visible").toBool());
        choice->setProperty("editable", false); choice->setProperty("currentIndex", -1);
        QVERIFY(QMetaObject::invokeMethod(popup, "open")); QTRY_VERIFY(popup->property("opened").toBool());
        QVERIFY(!choice->property("faceplateHidden").toBool());
        QTest::keyClick(window, Qt::Key_Escape); QTRY_VERIFY(!popup->property("visible").toBool());
        QCOMPARE(warnings.size(), 0); window->close();
    }

void UiWorkflowTests::comboMotionAndKeyboard() {
    QQmlApplicationEngine engine;
    QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
    engine.loadData(R"(
import QtQuick
import QtQuick.Controls.FluentWinUI3
import "controls/popups"
ApplicationWindow {
    visible: true; width: 800; height: 600
    AppComboBox {
        x: 220; y: 270; width: 240; objectName: "motionChoice"; hoverEnabled: false
        model: 120; currentIndex: 60
    }
}
)", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/MotionProbe.qml")));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window && QTest::qWaitForWindowExposed(window));
    window->requestActivate();
    QVERIFY(QTest::qWaitForWindowActive(window));
    auto* choice = window->findChild<QQuickItem*>("motionChoice");
    QVERIFY(choice);
    auto* popup = choice->property("popup").value<QObject*>();
    auto* list = choice->property("popupList").value<QQuickItem*>();
    QVERIFY(popup && list);
    choice->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_F4);
    QTRY_VERIFY_WITH_TIMEOUT(choice->property("popupRevealProgress").toReal() > 0, 200);
    QVERIFY(!popup->property("opened").toBool());
    const auto currentRow = [list] { return list->property("currentItem").value<QQuickItem*>(); };
    auto* row = currentRow();
    QVERIFY(row);
    const auto center = [](QQuickItem* item) { return item->mapToScene(QPointF(0, item->height() / 2)).y(); };
    QVERIFY(qAbs(center(row) - center(choice)) <= 1.0);
    const auto height = list->height();
    for (int i = 0; i < 5; ++i) QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(popup->property("opened").toBool());
    QCOMPARE(list->height(), height);
    QCOMPARE(choice->property("highlightedIndex").toInt(), 65);
    QCOMPARE(choice->property("currentIndex").toInt(), 60);
    row = currentRow();
    QVERIFY(row);
    const auto top = row->mapToItem(list, QPointF()).y();
    QVERIFY(top >= -1 && top + row->height() <= height + 1);
    QTest::keyClick(window, Qt::Key_Return);
    QCOMPARE(choice->property("currentIndex").toInt(), 65);
    QVERIFY(choice->property("closing").toBool());
    QTest::keyClick(window, Qt::Key_F4);
    QTRY_VERIFY(popup->property("opened").toBool());
    QCOMPARE(choice->property("surfaceOpacity").toReal(), 1.0);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QCOMPARE(choice->property("currentIndex").toInt(), 65);
    QCOMPARE(warnings.size(), 0);
    window->close();
}

void UiWorkflowTests::comboHoverDoesNotScroll() {
    QQmlApplicationEngine engine;
    QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
    engine.loadData(R"(
import QtQuick
import QtQuick.Controls.FluentWinUI3
import "controls/popups"
ApplicationWindow {
    visible: true; width: 800; height: 650
    AppComboBox {
        objectName: "choice"; x: 100; y: 30; width: 240
        editable: true; renderFontFamily: true; hoverEnabled: true
        model: Array(80).fill("Segoe UI"); currentIndex: 5
    }
}
)", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/HoverProbe.qml")));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window && QTest::qWaitForWindowExposed(window));
    auto* choice = window->findChild<QQuickItem*>("choice");
    QVERIFY(choice);
    auto* popup = choice->property("popup").value<QObject*>();
    auto* list = choice->property("popupList").value<QQuickItem*>();
    QVERIFY(popup && list);
    choice->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_F4);
    QTRY_VERIFY(popup->property("opened").toBool());
    const int initialIndex = choice->property("highlightedIndex").toInt();
    const auto original = QCursor::pos();
    const auto restore = qScopeGuard([original] { QCursor::setPos(original); });
    const auto point = [list](int y) { return list->mapToScene(QPointF(45, y)).toPoint(); };
    const auto offset = [list] { return list->property("contentY").toReal(); };
    const auto rowHeight = choice->property("popupRowHeight").toReal();
    const auto start = list->property("originY").toReal() + 6 * rowHeight + 12;
    for (const bool top : {true, false}) {
        // Measure the platform's normal wheel step in the middle, then repeat at a clipped row.
        qreal reference = 0;
        for (const bool atEdge : {false, true}) {
            list->setProperty("contentY", start);
            const auto target = point(!atEdge ? 110 : top ? 2 : qRound(list->height()) - 2);
            QTest::mouseMove(window, target);
            QTest::qWait(100);
            QVERIFY(choice->property("hoveredRow").value<QQuickItem*>());
            QCOMPARE(offset(), start);
            QWheelEvent wheel(target, window->mapToGlobal(target), {}, QPoint(0, top ? -120 : 120),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            wheel.setTimestamp(QDateTime::currentMSecsSinceEpoch());
            QCoreApplication::sendEvent(window, &wheel);
            QTRY_VERIFY2_WITH_TIMEOUT(top ? offset() > start : offset() < start,
                qPrintable(QString("top=%1 edge=%2 offset=%3").arg(top).arg(atEdge).arg(offset())), 800);
            auto* bar = choice->property("listScrollBar").value<QQuickItem*>();
            QVERIFY(bar);
            QTRY_VERIFY(!bar->property("wheelMoving").toBool() && !list->property("moving").toBool());
            QTest::qWait(100);
            if (!atEdge) reference = offset();
            else QVERIFY(qAbs(offset() - reference) <= 1);
            QCOMPARE(choice->property("highlightedIndex").toInt(), initialIndex);
            QCOMPARE(choice->property("currentIndex").toInt(), 5);
        }
    }
    const int clicked = int((offset() - list->property("originY").toReal() + 90) / rowHeight);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point(90));
    QTRY_VERIFY(!popup->property("visible").toBool());
    QCOMPARE(choice->property("currentIndex").toInt(), clicked);
    QCOMPARE(warnings.size(), 0);
}

void UiWorkflowTests::playbackFlyouts() {
    QTemporaryDir directory;
    AppController backend(directory.path(), nullptr, {}, directory.path());
    auto* settings = qobject_cast<SettingsStore*>(backend.settings());
    settings->setValue("micaEnabled", false);
    QQmlApplicationEngine engine;
    QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
    engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}, {"selectedPage", 1}});
    engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->resize(qRound(1200 * qMax(1., QGuiApplication::font().pointSizeF() / 9.)), 700);
    auto* player = window->findChild<QQuickItem*>("nowPlayingPlayer");
    auto* flyout = window->findChild<QObject*>("nowPlayingPlayerFlyout");
    auto* action = window->findChild<QQuickItem*>("nowPlayingPlayerSettings");
    auto* more = window->findChild<QQuickItem*>("nowPlayingMore");
    auto* menu = window->findChild<QObject*>("nowPlayingMoreMenu");
    QVERIFY(player && flyout && action && more && menu);
    QTRY_VERIFY(player->isVisible());
    const auto click = [window](QQuickItem* item) {
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          item->mapToScene(item->boundingRect().center()).toPoint());
    };
    const auto capture = [window](const QString& name) {
        const auto output = qEnvironmentVariable("DANMAKU_POPUP_ARTIFACTS");
        if (!output.isEmpty()) {
            QDir().mkpath(output);
            QVERIFY(window->grabWindow().save(output + "/" + name + ".png"));
        }
    };
    const auto originalTheme = QGuiApplication::styleHints()->colorScheme();
    const auto restoreTheme = qScopeGuard([originalTheme] { QGuiApplication::styleHints()->setColorScheme(originalTheme); });
    for (auto* button : {more, player}) {
        auto* popup = button == more ? menu : flyout;
        click(button);
        QTRY_VERIFY(popup->property("visible").toBool());
        auto* surface = popup->property("background").value<QQuickItem*>();
        QVERIFY(surface);
        for (int ms : {35, 45, 60, 100}) {
            QTest::qWait(ms);
            const auto bottom = surface->mapToItem(button, QPointF(0, surface->height())).y();
            QVERIFY2(qAbs(bottom + 4) <= 1, qPrintable(QString::number(bottom)));
        }
        QTRY_VERIFY(popup->property("opened").toBool());
        const auto center = button->mapToScene(button->boundingRect().center()).x();
        const auto expected = qBound(12., center - surface->width()/2, window->width() - 12. - surface->width());
        QVERIFY(qAbs(surface->mapToScene(QPointF()).x() - expected) <= 1);
        QVERIFY2(surface->height() > 60 && surface->opacity() > 0.9 && popup->property("opacity").toReal() > 0.9,
                 qPrintable(QString("height=%1 opacity=%2 popup=%3 implicitHeight=%4")
                                .arg(surface->height()).arg(surface->opacity()).arg(popup->property("opacity").toReal())
                                .arg(popup->property("implicitHeight").toReal())));
        if (button == more) {
            QCOMPARE(menu->property("currentIndex").toInt(), -1);
        } else {
            QVERIFY(action->isVisible() && action->window() == window);
            QCOMPARE(popup->property("topPadding").toReal(), 15.);
            QCOMPARE(popup->property("bottomPadding").toReal(), 17.);
            QVERIFY(action->width() >= action->implicitWidth());
        }
        if (qEnvironmentVariableIsSet("DANMAKU_POPUP_ARTIFACTS")) {
            for (const auto theme : {Qt::ColorScheme::Light, Qt::ColorScheme::Dark}) {
                QGuiApplication::styleHints()->setColorScheme(theme);
                QTest::qWait(100);
                capture(QString(button == more ? "more" : "player") + (theme == Qt::ColorScheme::Light ? "-light" : "-dark"));
            }
        }
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::qWait(30);
        if (popup->property("visible").toBool())
            QVERIFY(qAbs(surface->mapToItem(button, QPointF(0, surface->height())).y() + 4) <= 1);
        QTRY_VERIFY(!popup->property("visible").toBool());
        button->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(popup->property("opened").toBool());
        if (button == more) {
            QCOMPARE(menu->property("currentIndex").toInt(), 1);
            QTest::keyClick(window, Qt::Key_Down);
            QTRY_COMPARE(menu->property("currentIndex").toInt(), 2);
            QTest::keyClick(window, Qt::Key_Escape);
        } else {
            QTRY_VERIFY(action->hasActiveFocus());
            click(action);
            QTRY_COMPARE(window->property("selectedPage").toInt(), 3);
        }
        QTRY_VERIFY(!popup->property("visible").toBool());
    }
    QCOMPARE(warnings.size(), 0);
}

void UiWorkflowTests::popupGeometryAndInput() {
        const QString output = QStringLiteral(DANMAKU_SOURCE_DIR "/out/validation/scroll-popup")
            + qEnvironmentVariable("DANMAKU_UI_CAPTURE_SUFFIX");
        QDir().mkpath(output);
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.loadData(R"(
import QtQuick
import QtQuick.Controls.FluentWinUI3
import "controls/popups"
ApplicationWindow {
    id: root
    visible: true
    width: 1080; height: 760
    property real anchorY: 40
    AppComboBox {
        id: choice; objectName: "probeChoice"
        x: 24; y: root.anchorY; width: root.width - 48
        model: []; textRole: "title"; valueRole: "id"
        Accessible.name: "剧集"
    }
    Button { x: 24; y: 0; text: "下一项" }
}
)", QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/PopupProbe.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        auto* combo = window->findChild<QQuickItem*>("probeChoice");
        QVERIFY(combo);
        auto* popup = combo->property("popup").value<QObject*>();
        auto* list = qobject_cast<QQuickItem*>(combo->property("popupList").value<QObject*>());
        QVERIFY(popup && list);
        QSignalSpy hiding(popup, SIGNAL(aboutToHide()));
        QSignalSpy opened(popup, SIGNAL(opened()));
        auto* bar = qobject_cast<QQuickItem*>(combo->property("listScrollBar").value<QObject*>());
        QVERIFY(bar);
        auto bounds = [&] {
            const auto point = list->mapToScene(QPointF());
            QVERIFY(point.x() >= 7 && point.y() >= 7);
            QVERIFY(point.x() + list->width() <= window->width() - 7);
            QVERIFY(point.y() + list->height() <= window->height() - 7);
            QVERIFY(popup->property("height").toReal() <= combo->property("popupLimit").toReal() + 1);
            QCOMPARE(qRound(bar->mapToScene(QPointF(bar->width(), 0)).x()), qRound(point.x() + list->width()));
            QCOMPARE(qRound(list->width()), qRound(popup->property("width").toReal()) - 8);
            if (auto* row = list->property("currentItem").value<QQuickItem*>(); row && bar->isVisible())
                QVERIFY(row->property("rightPadding").toReal() >= bar->width() + 8);
            QCOMPARE(qRound(bar->parentItem()->width() - bar->x() - bar->width()), 4);
        };
        QVariantList rows;
        for (int i = 0; i < 60; ++i)
            rows.append(QVariantMap{{"id", i}, {"title", QString::fromUtf8("第 %1 话 很长的中文剧集名称，用于验证文字省略和完整提示 Electro Master").arg(i + 1)}});
        combo->setProperty("model", rows);
        combo->setProperty("currentIndex", 59);
        // Isolate keyboard selection from synthetic/native pointer motion during
        // theme changes and high-DPI window repositioning.
        combo->setProperty("hoverEnabled", false);
        // Keep the pointer outside the popup while testing keyboard selection;
        // a stationary pointer over a row can legitimately change its highlight.
        QCursor::setPos(window->mapToGlobal(QPoint(1, 1)));
        QTest::mouseMove(window, QPoint(1, 1));
        QTest::qWait(50);
        combo->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(popup->property("opened").toBool());
        bounds();
        QVERIFY(bar->isVisible());
        QVERIFY(list->property("contentY").toReal() > 0);
        auto* current = qobject_cast<QQuickItem*>(list->property("currentItem").value<QObject*>());
        QVERIFY(current);
        QVERIFY(current->width() <= list->width());
        QVERIFY(current->y() + current->height() <= list->property("contentY").toReal() + list->height() + 1);
        QVERIFY(window->grabWindow().save(output + "/long-list.png"));
        auto* surface = popup->property("background").value<QObject*>();
        QVERIFY(surface);
        QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light);
        QTest::qWait(80);
        QVERIFY(window->grabWindow().save(output + "/long-list-light.png"));
        QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
        QTest::qWait(80);
        QVERIFY(window->grabWindow().save(output + "/long-list-dark.png"));
        QCOMPARE(combo->property("highlightedIndex").toInt(), 59);
        QTest::keyClick(window, Qt::Key_Up);
        QCOMPARE(combo->property("highlightedIndex").toInt(), 58);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!popup->property("visible").toBool());
        QCOMPARE(combo->property("currentIndex").toInt(), 58);
        QVERIFY(combo->hasActiveFocus());
        combo->setProperty("hoverEnabled", true);
        const auto openAfterResize = [&] {
            // Native resize/exposure and activation are asynchronous. Open only after
            // one frame of the resized window, with the same focus a user click supplies.
            QSignalSpy frames(window, &QQuickWindow::frameSwapped);
            window->requestActivate();
            QVERIFY(QTest::qWaitForWindowActive(window));
            window->update();
            QTRY_VERIFY(!frames.isEmpty());
            combo->forceActiveFocus();
            QTRY_VERIFY(combo->hasActiveFocus());
            QVERIFY(QMetaObject::invokeMethod(popup, "open"));
        };
        for (const int width : {1080, 520}) {
            window->resize(width, 480);
            window->setProperty("anchorY", 400);
            openAfterResize();
            QTRY_VERIFY2(popup->property("opened").toBool(), qPrintable(QString("width=%1 visible=%2 hides=%3 opens=%4 active=%5 height=%6")
                .arg(width).arg(popup->property("visible").toBool()).arg(hiding.count()).arg(opened.count())
                .arg(window->isActive()).arg(popup->property("height").toReal())));
            bounds();
            QVERIFY(popup->property("y").toReal() < 0);
            QVERIFY(window->grabWindow().save(output + QString("/upward-%1.png").arg(width)));
            window->resize(width, 320);
            QTest::qWait(80);
            bounds();
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!popup->property("visible").toBool());
        }
        window->resize(520, 480);
        window->setProperty("anchorY", 40);
        combo->setProperty("model", QVariantList{rows.first(), rows.at(1)});
        combo->setProperty("currentIndex", 0);
        openAfterResize();
        QTRY_VERIFY(popup->property("opened").toBool());
        bounds();
        QTRY_VERIFY(bar->property("size").toReal() >= 1.0);
        combo->setProperty("model", rows);
        QTRY_VERIFY(bar->property("size").toReal() < 1.0);
        bounds();
        // Drag the real standard scrollbar, then wheel the original popup ListView.
        const QPoint from = bar->mapToScene(QPointF(bar->width() / 2, bar->property("topPadding").toReal() + 3)).toPoint();
        const QPoint to = bar->mapToScene(QPointF(bar->width() / 2, bar->height() - bar->property("bottomPadding").toReal() - 2)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(window, to, 100);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, to);
        QTRY_VERIFY(list->property("contentY").toReal() > 0);
        const qreal beforeWheel = list->property("contentY").toReal();
        const auto local = list->mapToScene(QPointF(40, 40));
        QWheelEvent wheel(local, window->mapToGlobal(local.toPoint()), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QGuiApplication::sendEvent(window, &wheel);
        QTRY_VERIFY(list->property("contentY").toReal() < beforeWheel);
        const auto beforeBarWheel = list->property("contentY").toReal();
        const auto barWheelPoint = bar->mapToScene(QPointF(bar->width() / 2, 40));
        QWheelEvent barWheel(barWheelPoint, window->mapToGlobal(barWheelPoint.toPoint()), QPoint(0, 19), QPoint(0, -120),
            Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &barWheel);
        QTRY_COMPARE(list->property("contentY").toReal(), std::max(0.0, beforeBarWheel - 19));
        const auto selectedBeforeMargins = combo->property("currentIndex").toInt();
        checkWheelMargins(window, bar, list);
        QCOMPARE(combo->property("currentIndex").toInt(), selectedBeforeMargins);
        combo->setProperty("model", QVariantList{});
        QTest::qWait(80);
        QTRY_COMPARE(list->property("contentHeight").toReal(), 0.0);
        QVERIFY(bar->height() <= 0 || bar->property("size").toReal() >= 1.0);
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::keyClick(window, Qt::Key_Tab);
        QVERIFY(!combo->hasActiveFocus());
        QCOMPARE(warnings.count(), 0);
    }
