// app/src/main.cpp
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QIcon>
#include "UI/TerminalWidget.h"
#include "UI/TerminalViewModel.h"
#include "UI/ConnectionViewModel.h"
#include "IO/ConnectionManager.h"

int main(int argc, char *argv[])
{
    qputenv("QML2_IMPORT_PATH",
            (QCoreApplication::applicationDirPath() + "/qml").toUtf8());

    QGuiApplication app(argc, argv);
    app.setApplicationName("ShellCLI");
    app.setApplicationVersion("0.1.0");
    app.setWindowIcon(QIcon(QCoreApplication::applicationDirPath() + "/app.png"));

    qmlRegisterType<TerminalWidget>("ShellCLI.Components", 1, 0, "TerminalWidget");

    auto& connMgr = ConnectionManager::instance();
    auto* terminalVM = new TerminalViewModel(&app);
    auto* connVM = new ConnectionViewModel(&app);

    QObject::connect(&connMgr, &ConnectionManager::rawDataReceived,
                     terminalVM, &TerminalViewModel::processRawData);
    QObject::connect(&connMgr, &ConnectionManager::frameReady,
                     terminalVM, &TerminalViewModel::processFrame);

    QQmlApplicationEngine engine;
    engine.addImportPath(QCoreApplication::applicationDirPath() + QStringLiteral("/qml"));
    engine.rootContext()->setContextProperty("TerminalViewModel", terminalVM);
    engine.rootContext()->setContextProperty("ConnectionViewModel", connVM);

    const QString qmlPath = QCoreApplication::applicationDirPath() + QStringLiteral("/qml/main.qml");

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.load(QUrl::fromLocalFile(qmlPath));

    return app.exec();
}
