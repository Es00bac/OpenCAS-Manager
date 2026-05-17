#include "ApiClient.h"
#include "widgets/HealthWindow.h"

#include <QApplication>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

bool require(bool condition, int code)
{
    return condition ? true : (exit(code), false);
}

QJsonDocument sampleHealth()
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("overall"), QStringLiteral("warn")},
        {QStringLiteral("failures"), 0},
        {QStringLiteral("warnings"), 2},
        {QStringLiteral("checks"), QJsonArray{
            QJsonObject{
                {QStringLiteral("name"), QStringLiteral("readiness")},
                {QStringLiteral("status"), QStringLiteral("pass")},
                {QStringLiteral("message"), QStringLiteral("Ready")},
            },
            QJsonObject{
                {QStringLiteral("name"), QStringLiteral("sandbox")},
                {QStringLiteral("status"), QStringLiteral("warn")},
                {QStringLiteral("message"), QStringLiteral("Workspace-only")},
            },
        }},
    });
}

} // namespace

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);

    ApiClient client;
    HealthWindow window(&client);
    window.applyHealthForTest(sampleHealth());

    require(window.checkRowCountForTest() == 2, 2);
    require(window.overallStatusForTest() == QStringLiteral("warn"), 3);
    require(window.statusSegmentCountForTest() == 0, 4);
    require(window.actionSummaryForTest().contains(QStringLiteral("sandbox")), 5);
    require(window.actionSummaryForTest().contains(QStringLiteral("Workspace-only")), 6);

    return 0;
}
