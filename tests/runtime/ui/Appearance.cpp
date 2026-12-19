#include "../UiWorkflowTests.h"

void UiWorkflowTests::backdropPolicyAndPersistence() {
        using Backdrop = WindowBackdropController;
        QVERIFY(Backdrop::fallback(true, true, true, false, true, false).isEmpty());
        QVERIFY(!Backdrop::fallback(false, true, true, false, true, false).isEmpty());
        QVERIFY(!Backdrop::fallback(true, false, true, false, true, false).isEmpty());
        QVERIFY(!Backdrop::fallback(true, true, false, false, true, false).isEmpty());
        QVERIFY(!Backdrop::fallback(true, true, true, true, true, false).isEmpty());
        QVERIFY(!Backdrop::fallback(true, true, true, false, false, false).isEmpty());
        QVERIFY(!Backdrop::fallback(true, true, true, false, true, true).isEmpty());
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        {
            SettingsStore settings(directory.path());
            QVERIFY(settings.values().value("micaEnabled").toBool());
            QVERIFY(settings.setValue("micaEnabled", false));
            QVERIFY(!settings.setValue("micaEnabled", "false"));
        }
        SettingsStore restored(directory.path());
        QVERIFY(!restored.values().value("micaEnabled").toBool());
        QVERIFY(restored.reset());
        QVERIFY(restored.values().value("micaEnabled").toBool());
    }

void UiWorkflowTests::backdropSurfaceLifecycle() {
        QTemporaryDir directory;
        SettingsStore settings(directory.path());
        WindowBackdropController backdrop(&settings, nullptr);
        {
            QQuickWindow window;
            window.setColor(Qt::transparent);
            backdrop.attach(&window);
            const auto handle = window.handle();
            window.setColor(Qt::black);
            QCOMPARE(window.color(), QColor(Qt::black));
            QCOMPARE(window.requestedFormat().alphaBufferSize(), 8);
            window.setColor(Qt::transparent);
            QCOMPARE(window.requestedFormat().alphaBufferSize(), 8);
            QCOMPARE(window.handle(), handle);
            // ui_workflow uses the software backend: no DWM mutation is allowed.
            QVERIFY(!backdrop.effectiveMica());
            QVERIFY(!backdrop.fallbackReason().isEmpty());
            window.destroy();
            QVERIFY(!backdrop.effectiveMica());
            window.create();
            QCoreApplication::processEvents();
            QVERIFY(!backdrop.effectiveMica());
            QVERIFY(settings.setValue("micaEnabled", false));
            // Destroy the target with a queued refresh outstanding.
        }
        QCoreApplication::processEvents();
        QVERIFY(!backdrop.effectiveMica());
    }
