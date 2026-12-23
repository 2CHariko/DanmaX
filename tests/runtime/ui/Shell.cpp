#include "../UiWorkflowTests.h"
#include <QAccessibilityHints>

void UiWorkflowTests::componentGallery() {
    const auto original = QGuiApplication::styleHints()->colorScheme();
    const auto restore = qScopeGuard([original] { QGuiApplication::styleHints()->setColorScheme(original); });
    QFile file(QStringLiteral(DANMAKU_SOURCE_DIR "/tests/runtime/ui/ComponentGallery.qml"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QQmlApplicationEngine engine;
    QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
    engine.loadData(file.readAll(), QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/ComponentGallery.qml")));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window && QTest::qWaitForWindowExposed(window));
    auto* dialog = window->findChild<QObject*>("galleryDialog"); QVERIFY(dialog);
    auto* combo = window->findChild<QQuickItem*>("galleryCombo"); QVERIFY(combo);
    auto* banner = window->findChild<QQuickItem*>("galleryWarning"); QVERIFY(banner);
    auto* fill = banner->property("background").value<QQuickItem*>(); QVERIFY(fill);
    const auto output = qEnvironmentVariable("DANMAKU_POPUP_ARTIFACTS");
    if (!output.isEmpty()) QVERIFY(QDir().mkpath(output));
    for (const auto scheme : {Qt::ColorScheme::Light, Qt::ColorScheme::Dark}) {
        QGuiApplication::styleHints()->setColorScheme(scheme);
        const auto suffix = scheme == Qt::ColorScheme::Dark ? "-dark.png" : "-light.png";
        QTest::qWait(100);
        QVERIFY(banner->height() >= 48);
        if (QGuiApplication::styleHints()->accessibility()->contrastPreference() != Qt::ContrastPreference::HighContrast)
            QCOMPARE(fill->property("color").value<QColor>(),
                     QColor(scheme == Qt::ColorScheme::Dark ? "#433519" : "#FFF4CE"));
        QVERIFY(combo->isVisible() && combo->width() >= 160);
        if (!output.isEmpty()) QVERIFY(window->grabWindow().save(output + "/gallery" + suffix));
        QVERIFY(QMetaObject::invokeMethod(dialog, "open"));
        QTRY_VERIFY(dialog->property("opened").toBool());
        if (!output.isEmpty()) QVERIFY(window->grabWindow().save(output + "/dialog" + suffix));
        QVERIFY(QMetaObject::invokeMethod(dialog, "close"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
    }
    const int seconds = qBound(0, qEnvironmentVariableIntValue("DANMAKU_PREVIEW_SECONDS"), 300);
    if (seconds > 0)
        (void)QTest::qWaitFor([window] { return !window->isVisible(); }, seconds * 1000);
    QCOMPARE(warnings.size(), 0);
}

void UiWorkflowTests::mainShellLayoutAndVectorIcons() {
        QTemporaryDir directory; AppController backend(directory.path());
        auto* settings = qobject_cast<SettingsStore*>(backend.settings()); settings->setDanmakuServers({});
        qobject_cast<AnimeMetadataService*>(backend.metadata())->setBaseUrl("http://127.0.0.1:1");
        QQmlApplicationEngine engine; QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
        engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}});
        engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first()); QVERIFY(window);
        std::function<QQuickItem*(QQuickItem*, const QString&)> find = [&](QQuickItem* parent, const QString& name) -> QQuickItem* {
            if (parent->objectName() == name) return parent;
            for (auto* child : parent->childItems()) if (auto* result = find(child, name)) return result;
            return nullptr;
        };
        auto item = [&](const QString& name) { return find(window->contentItem(), name); };
        auto* bar = item("nowPlayingBar"); auto* workspace = item("mainWorkspace");
        auto* nav = item("mainNavigation"); auto* logs = item("navigation2");
        auto* about = item("navigation4"); auto* settingsItem = item("navigation3");
        auto* media = item("navigation5"); QVERIFY(bar && workspace && nav && logs && about && settingsItem && media);
        window->show(); QVERIFY(QTest::qWaitForWindowExposed(window));
        const auto output = qEnvironmentVariable("DANMAKU_VIDEO_UI_ARTIFACTS");
        for (const auto& theme : {QString("light"), QString("dark")}) {
            QVERIFY(settings->setValue("theme", theme));
            for (const auto& size : {QSize(1080, 760), QSize(800, 600)}) {
                window->resize(size); QTest::qWait(100);
                QCOMPARE(bar->mapToScene(QPointF()).x(), 0.0);
                QCOMPARE(bar->width(), qreal(window->width()));
                QVERIFY(qAbs(bar->mapToScene(QPointF(0, bar->height())).y() - window->height()) < 1);
                QVERIFY(qAbs(workspace->height() - bar->y()) < 1);
                QVERIFY(nav->mapToScene(QPointF(0, nav->height())).y() <= bar->y() + 1);
                const auto top = [](QQuickItem* value) { return value->mapToScene(QPointF()).y(); };
                QVERIFY(top(media) + media->height() + 16 < top(logs));
                QVERIFY(top(logs) + logs->height() <= top(about));
                QVERIFY(top(about) + about->height() <= top(settingsItem));
                QVERIFY(top(settingsItem) + settingsItem->height() <= bar->y());
                for (const auto page : {0, 1, 5, 2, 4, 3}) {
                    auto* target = item("navigation" + QString::number(page)); QVERIFY(target);
                    QVERIFY(target->isVisible() && target->height() >= target->implicitHeight());
                    QVERIFY(target->property("spacing").toReal() >= 12);
                    target->forceActiveFocus(Qt::TabFocusReason); QTest::keyClick(window, Qt::Key_Space);
                    QTRY_COMPARE(window->property("selectedPage").toInt(), page);
                    QVERIFY(target->property("highlighted").toBool());
                    const QStringList names{"home", "player", "logs", "settings", "about", "media"};
                    QCOMPARE(window->property("currentPageName").toString(), names.at(page));
                    QCOMPARE(window->property("lastBrowsePage").toInt(), page == 1 ? 0 : page);
                }
                for (const int invalid : {-1, 6}) {
                    QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, invalid)));
                    QCOMPARE(window->property("selectedPage").toInt(), 3);
                }
                logs->forceActiveFocus(Qt::TabFocusReason); QTest::keyClick(window, Qt::Key_Down);
                QTRY_VERIFY(about->hasActiveFocus());
                QCOMPARE(window->property("selectedPage").toInt(), 3);
                QTest::keyClick(window, Qt::Key_Down); QTRY_VERIFY(settingsItem->hasActiveFocus());
                QTest::keyClick(window, Qt::Key_Up); QTRY_VERIFY(about->hasActiveFocus());
                QTest::keyClick(window, Qt::Key_Return); QTRY_COMPARE(window->property("selectedPage").toInt(), 4);
                QTRY_VERIFY(!window->property("navigationRunning").toBool());
                // Confirming a destination transfers focus to the page heading.
                about->forceActiveFocus(Qt::TabFocusReason);
                QVERIFY(about->activeFocusOnTab());
                QVERIFY(!settingsItem->activeFocusOnTab());
                QTest::keyClick(window, Qt::Key_Tab);
                QVERIFY2(!settingsItem->hasActiveFocus() && !about->hasActiveFocus(),
                         qPrintable(window->activeFocusItem()->objectName()));
                QVERIFY(QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, 0)));
                if (!output.isEmpty()) {
                    QVERIFY(QDir().mkpath(output)); QTRY_VERIFY(!window->property("navigationRunning").toBool());
                    QVERIFY(window->grabWindow().save(output + "/shell-" + theme + "-" + QString::number(size.width()) + ".png"));
                }
            }
        }
        // A general error must never dispatch the settings action underneath it.
        QVERIFY(!settings->setValue("speed", 0));
        const QString validationError = settings->error();
        const QString logError = QStringLiteral("测试日志写入失败");
        QVERIFY(QMetaObject::invokeMethod(backend.logs(), "writeFailed", Q_ARG(QString, logError)));
        auto* banner = item("errorBanner");
        auto* action = item("errorBannerAction");
        QVERIFY(banner && action && banner->isVisible());
        QCOMPARE(banner->property("message").toString(), logError);
        QVERIFY(QMetaObject::invokeMethod(action, "click"));
        QCOMPARE(banner->property("message").toString(), validationError);
        QVERIFY(QMetaObject::invokeMethod(action, "click"));
        QVERIFY(!banner->isVisible());
        // Decode the embedded SVGs at several physical sizes; missing deployment
        // plugins or stale resource globs must fail instead of silently losing icons.
        const QDir icons(":/fluent"); const auto files = icons.entryList({"*.svg"}, QDir::Files);
        QVERIFY(files.size() >= 54); QVERIFY(icons.entryList({"*.png"}, QDir::Files).isEmpty());
        for (const auto& file : files) {
            for (const int size : {20, 30, 60, 120}) {
                QImageReader reader(icons.filePath(file)); reader.setScaledSize(QSize(size, size));
                const auto image = reader.read(); QVERIFY2(!image.isNull(), qPrintable(file + ": " + reader.errorString()));
                QCOMPARE(image.size(), QSize(size, size));
                bool visible = false;
                for (int y = 0; y < size && !visible; ++y) for (int x = 0; x < size; ++x)
                    if (qAlpha(image.pixel(x, y)) > 0) { visible = true; break; }
                QVERIFY2(visible, qPrintable(file));
            }
        }
        window->close(); backend.stop();
        QStringList errors; for (const auto& signal : warnings) for (const auto& error : qvariant_cast<QList<QQmlError>>(signal.first())) errors << error.toString();
        QVERIFY2(warnings.isEmpty(), qPrintable(errors.join('\n')));
    }

void UiWorkflowTests::navigationMotion() {
    QTemporaryDir directory;
    AppController backend(directory.path());
    qobject_cast<SettingsStore*>(backend.settings())->setDanmakuServers({});
    qobject_cast<AnimeMetadataService*>(backend.metadata())->setBaseUrl("http://127.0.0.1:1");
    QQmlApplicationEngine engine;
    QSignalSpy warnings(&engine, &QQmlApplicationEngine::warnings);
    engine.setInitialProperties({{"backend", QVariant::fromValue(&backend)}, {"selectedPage", 5}});
    engine.load(QUrl::fromLocalFile(QStringLiteral(DANMAKU_UI_DIR "/Main.qml")));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window);
    auto* stack = window->findChild<QQuickItem*>("pageStack");
    auto* pill = window->findChild<QQuickItem*>("navigationIndicator");
    auto* media = window->findChild<QQuickItem*>("mediaLibraryPage");
    auto* settings = window->findChild<QQuickItem*>("settingsPage");
    QVERIFY(stack && pill && media && settings);
    const auto navigate = [window](int page) {
        return QMetaObject::invokeMethod(window, "navigate", Q_ARG(QVariant, page));
    };
    const auto motion = [window](bool enabled) {
        QQmlExpression expression(qmlContext(window), window, enabled ?
            QStringLiteral("Ui.systemAnimationsEnabled = true") : QStringLiteral("Ui.systemAnimationsEnabled = false"));
        expression.evaluate();
        return !expression.hasError();
    };
    const auto resting = [&] {
        return !window->property("navigationRunning").toBool() && stack->opacity() == 1.0
            && stack->property("transitionOffsetY").toReal() == 0.0
            && stack->property("currentIndex") == window->property("selectedPage");
    };
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    QVERIFY(resting() && media->isVisible());
    QVERIFY(motion(false));
    QVERIFY(navigate(3));
    QVERIFY(resting() && settings->isVisible() && !media->isVisible());
    QVERIFY(motion(true));
    if (!window->property("navigationMotion").toBool()) {
        QVERIFY(QQmlExpression(qmlContext(window), window, QStringLiteral("Ui.highContrast")).evaluate().toBool());
        QVERIFY(navigate(5));
        QVERIFY(resting() && !pill->isVisible());
    } else {
        const auto center = [](QQuickItem* item) { return item->mapToScene(QPointF(0, item->height()/2)).y(); };
        const auto aligned = [&](int index) {
            auto* target = pill->property("targetItem").value<QQuickItem*>();
            return target && target->objectName() == "navigation" + QString::number(index)
                && qAbs(center(pill) - center(target)) < 0.5 && qAbs(pill->height() - 16) < 0.01;
        };
        QVERIFY(aligned(3));
        // Record geometry changes, including the zero-height handoff between groups.
        qreal minHeight = pill->height(), maxHeight = minHeight;
        QObject monitor;
        connect(pill, &QQuickItem::heightChanged, &monitor, [&] {
            minHeight = qMin(minHeight, pill->height());
            maxHeight = qMax(maxHeight, pill->height());
        });
        const auto previousCenter = center(pill);
        bool crossedGap = false;
        const auto samplePosition = connect(window, &QQuickWindow::afterAnimating, &monitor, [&] {
            auto* target = pill->property("targetItem").value<QQuickItem*>();
            if (target && pill->height() > 0 && qAbs(center(pill) - previousCenter) > 0.5
                && qAbs(center(pill) - center(target)) > 0.5) crossedGap = true;
        });
        QSignalSpy offsets(stack, SIGNAL(transitionOffsetYChanged()));
        // Save samples only on explicit evidence runs. Frame counts depend on load.
        const auto output = qEnvironmentVariable("DANMAKU_VIDEO_UI_ARTIFACTS");
        QTimer sampler;
        if (!output.isEmpty()) {
            QVERIFY(QDir().mkpath(output));
            connect(&sampler, &QTimer::timeout, window, [&, frame = 0]() mutable {
                const auto path = QString("/transition-%1.png").arg(++frame, 2, 10, QChar('0'));
                QVERIFY(window->grabWindow().save(output + path));
            });
            sampler.start(35);
        }
        QVERIFY(navigate(5));
        QVERIFY(stack->property("exiting").toBool());
        QVERIFY(settings->isVisible() && !media->isVisible());
        QVERIFY(pill->property("moving").toBool());
        QTRY_VERIFY(resting());
        sampler.stop();
        disconnect(samplePosition);
        QVERIFY(!crossedGap);
        QVERIFY(!offsets.isEmpty());
        auto* heading = media->findChild<QQuickItem*>("pageHeading");
        QVERIFY(heading && heading->hasActiveFocus());
        QVERIFY(media->isVisible() && !settings->isVisible());
        QVERIFY(pill->isVisible());
        QCOMPARE(minHeight, 0.0);
        QVERIFY(maxHeight <= 16.0);
        QVERIFY(aligned(5));
        QVERIFY(navigate(5));
        QVERIFY(resting());

        // Adjacent and nonadjacent rows in the primary group never collapse.
        for (const int page : {0, 1, 5}) {
            minHeight = maxHeight = pill->height();
            QVERIFY(navigate(page));
            QVERIFY(pill->property("moving").toBool());
            QTRY_VERIFY(resting());
            QVERIFY2(minHeight >= 16.0 && maxHeight <= 60.0,
                     qPrintable(QString("page %1, height %2..%3").arg(page).arg(minHeight).arg(maxHeight)));
            QVERIFY(aligned(page));
        }
        minHeight = maxHeight = pill->height();
        // Changing the destination during exit skips intermediate pages.
        QSignalSpy changes(stack, SIGNAL(currentIndexChanged()));
        QVERIFY(navigate(4));
        const auto top = pill->y();
        const auto height = pill->height();
        QVERIFY(navigate(2));
        QCOMPARE(pill->y(), top);
        QCOMPARE(pill->height(), height);
        QVERIFY(navigate(3));
        QVERIFY(media->isVisible());
        QTRY_VERIFY(resting());
        QCOMPARE(changes.count(), 1);
        QVERIFY(settings->isVisible());
        QCOMPARE(minHeight, 0.0);
        QVERIFY(maxHeight <= 16.0);
        QVERIFY(aligned(3));

        // Resize during a footer stretch, then cross the gap in compact mode.
        QVERIFY(navigate(2));
        QVERIFY(pill->property("moving").toBool());
        window->resize(800, 600);
        QTRY_VERIFY(resting() && aligned(2));
        minHeight = maxHeight = pill->height();
        QVERIFY(navigate(5));
        QTRY_VERIFY(resting());
        QCOMPARE(minHeight, 0.0);
        QVERIFY(maxHeight <= 16.0);
        QVERIFY(aligned(5));
        QVERIFY(navigate(3));
        QTRY_VERIFY(resting());
        QVERIFY(navigate(5));
        QVERIFY(navigate(3));
        QVERIFY(!stack->property("transitionRunning").toBool());
        QVERIFY(navigate(4));
        QVERIFY(motion(false));
        QVERIFY(resting());
        QVERIFY(aligned(4));
        QVERIFY(motion(true));
        QVERIFY(navigate(5));
        auto* presentation = qobject_cast<PlaybackPresentationController*>(backend.presentation());
        QVERIFY(presentation);
        presentation->setWatching(true);
        QVERIFY(resting());
        presentation->setWatching(false);
        QVERIFY(navigate(4));
        window->hide();
        QVERIFY(resting());
        QVERIFY(navigate(0));
        QVERIFY(resting());
    }
    window->close();
    backend.stop();
    QStringList errors;
    for (const auto& signal : warnings)
        for (const auto& error : qvariant_cast<QList<QQmlError>>(signal.first())) errors << error.toString();
    QVERIFY2(warnings.isEmpty(), qPrintable(errors.join('\n')));
}
