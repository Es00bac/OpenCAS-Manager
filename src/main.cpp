#include "ApiClient.h"
#include "Theme.h"
#include "WindowManager.h"
#include "widgets/ProgramManagerWindow.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QSettings>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("OpenCAS Manager"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setOrganizationName(QStringLiteral("OpenCAS"));
    app.setStyleSheet(Theme::appStyleSheet());

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Native Qt6 OpenCAS dashboard and program manager."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption baseUrlOption(
        QStringLiteral("base-url"),
        QStringLiteral("OpenCAS API base URL."),
        QStringLiteral("url"));
    parser.addOption(baseUrlOption);
    parser.process(app);

    QSettings settings;
    ApiClient client;
    const QString configuredUrl = parser.isSet(baseUrlOption)
        ? parser.value(baseUrlOption)
        : settings.value(QStringLiteral("baseUrl"), QStringLiteral("http://127.0.0.1:8080")).toString();
    client.setBaseUrl(QUrl(configuredUrl));

    WindowManager windows(&client);
    ProgramManagerWindow manager(&client, &windows);
    manager.show();

    return app.exec();
}
