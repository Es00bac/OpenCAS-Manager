#include "ApiClient.h"
#include "WindowManager.h"
#include "widgets/ApiPanelWidget.h"
#include "widgets/FloatingWindow.h"
#include "widgets/VisualSuiteWindow.h"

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

QJsonDocument samplePayload()
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("status"), QStringLiteral("active")},
        {QStringLiteral("count"), 3},
        {QStringLiteral("valence"), -0.2},
        {QStringLiteral("arousal"), 0.35},
        {QStringLiteral("energy"), 0.9},
        {QStringLiteral("focus"), 0.6},
        {QStringLiteral("tension"), 0.12},
        {QStringLiteral("fatigue"), 0.1},
        {QStringLiteral("certainty"), 0.72},
        {QStringLiteral("summary"), QJsonObject{
            {QStringLiteral("pending"), 2},
            {QStringLiteral("completed"), 7},
            {QStringLiteral("failed"), 1},
        }},
        {QStringLiteral("items"), QJsonArray{
            QJsonObject{{QStringLiteral("title"), QStringLiteral("First task")},
                        {QStringLiteral("status"), QStringLiteral("pending")},
                        {QStringLiteral("priority"), 4}},
            QJsonObject{{QStringLiteral("name"), QStringLiteral("Second task")},
                        {QStringLiteral("state"), QStringLiteral("completed")},
                        {QStringLiteral("score"), 0.82}},
        }},
    });
}

} // namespace

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);

    ApiClient client;
    const SuiteAppSpec *identitySpec = findSuiteApp(QStringLiteral("identity"));
    require(identitySpec != nullptr, 2);
    VisualSuiteWindow visual(*identitySpec, &client);
    visual.applyEndpointForTest(QStringLiteral("somatic"), samplePayload());

    require(visual.endpointCountForTest() == identitySpec->endpoints.size(), 3);
    require(visual.metricCardCountForTest() == 0, 4);
    require(visual.visualCardCountForTest() == 0, 5);
    require(!visual.usesRawJsonAsPrimaryUiForTest(), 6);
    require(visual.radarAxisCountForTest(QStringLiteral("somatic")) == 0, 14);
    require(visual.inspectorTextForTest(QStringLiteral("somatic")).contains(QStringLiteral("First task")), 15);
    require(visual.inspectorTextForTest(QStringLiteral("somatic")).contains(QStringLiteral("pending")), 16);

    WindowManager windows(&client);
    FloatingWindow *identity = windows.openApp(QStringLiteral("identity"));
    require(identity != nullptr, 7);
    require(qobject_cast<VisualSuiteWindow *>(identity->content()) != nullptr, 8);
    require(qobject_cast<ApiPanelWidget *>(identity->content()) == nullptr, 9);

    FloatingWindow *explorer = windows.openApp(QStringLiteral("endpoint-explorer"));
    require(explorer != nullptr, 10);
    require(qobject_cast<ApiPanelWidget *>(explorer->content()) == nullptr, 11);

    for (const SuiteAppSpec &spec : suiteManifest()) {
        if (spec.id == QStringLiteral("endpoint-explorer"))
            continue;
        FloatingWindow *window = windows.openApp(spec.id);
        require(window != nullptr, 12);
        require(qobject_cast<ApiPanelWidget *>(window->content()) == nullptr, 13);
    }

    return 0;
}
