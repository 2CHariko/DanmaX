#include "UiWorkflowTests.h"

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
#if defined(Q_OS_WIN)
    if (app.arguments().size() == 3 && app.arguments().at(1) == "--layer-competitor") {
        const auto channel = app.arguments().at(2);
        QWindow window;
        window.setFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
        window.setGeometry(180, 180, 600, 400);
        window.create();
        const auto handle = reinterpret_cast<HWND>(window.winId());
        QSaveFile ready(channel + ".ready");
        if (!ready.open(QIODevice::WriteOnly)) return 2;
        ready.write(QByteArray::number(quintptr(handle)));
        if (!ready.commit()) return 3;
        QByteArray previous;
        QTimer commands;
        QObject::connect(&commands, &QTimer::timeout, &app, [&] {
            QFile file(channel + ".command");
            if (!file.open(QIODevice::ReadOnly)) return;
            const auto command = file.readAll();
            if (command.isEmpty() || command == previous) return;
            previous = command;
            if (command.startsWith("raise")) {
                window.show();
                SetWindowPos(handle, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
            QSaveFile ack(channel + ".ack");
            if (ack.open(QIODevice::WriteOnly)) { ack.write(command); ack.commit(); }
        });
        commands.start(10);
        // Do not leave a topmost helper behind if CTest terminates its parent.
        QTimer::singleShot(15000, &app, &QCoreApplication::quit);
        return app.exec();
    }
#endif

    QFont font = app.font();
    font.setFamilies({"Segoe UI", "Microsoft YaHei UI"});
    if (qEnvironmentVariableIsSet("DANMAKU_UI_LARGE_TEXT"))
        font.setPointSizeF(13.5);
    app.setFont(font);
    if (QFontDatabase::families().contains("Microsoft YaHei UI"))
        QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Han, "Microsoft YaHei UI");
    qmlRegisterType<DanmakuItem>("DanmaX.Native", 1, 0, "DanmakuCanvas");
    qmlRegisterType<RecoveryXmlPicker>("DanmaX.Native", 1, 0, "RecoveryXmlPicker");
    QWK::registerTypes(nullptr);
    UiWorkflowTests tests;
    return QTest::qExec(&tests, argc, argv);
}
