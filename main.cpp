#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

#include "wfviewclient.h"
#include "audiohandler.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName("KRemote");
    app.setOrganizationName("KRemote");
    app.setApplicationVersion("0.1.0");

    // Use Material dark style on Android, Fusion elsewhere
#ifdef Q_OS_ANDROID
    QQuickStyle::setStyle("Material");
#else
    QQuickStyle::setStyle("Fusion");
#endif

    WfviewClient wfview;
    AudioHandler audio;

    // Wire radio audio ↔ sound card
    QObject::connect(&wfview, &WfviewClient::audioReceived,
                     &audio,  &AudioHandler::playAudio);
    QObject::connect(&audio,  &AudioHandler::audioDataCaptured,
                     &wfview, &WfviewClient::sendAudio);
    // PTT state drives audio TX mode
    QObject::connect(&wfview, &WfviewClient::pttChanged,
                     &audio,  &AudioHandler::setTransmitting);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("wfviewClient"), &wfview);
    engine.rootContext()->setContextProperty(QStringLiteral("audioHandler"),  &audio);

    engine.load(QUrl(QStringLiteral("qrc:/KRemote/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
