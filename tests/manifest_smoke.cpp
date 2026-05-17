#include "EndpointManifest.h"

#include <QSet>
#include <QStringList>

namespace {

bool require(bool condition, int code)
{
    return condition ? true : (exit(code), false);
}

} // namespace

int main()
{
    const QVector<SuiteAppSpec> apps = suiteManifest();
    require(apps.size() >= 16, 2);

    const QStringList manifestIdList = manifestIds();
    const QSet<QString> ids(manifestIdList.begin(), manifestIdList.end());
    const QStringList requiredIds = {
        QStringLiteral("chat"),
        QStringLiteral("overview"),
        QStringLiteral("health"),
        QStringLiteral("operations"),
        QStringLiteral("schedule"),
        QStringLiteral("usage"),
        QStringLiteral("daydream"),
        QStringLiteral("memory"),
        QStringLiteral("identity"),
        QStringLiteral("expression"),
        QStringLiteral("executive"),
        QStringLiteral("platform"),
        QStringLiteral("system"),
        QStringLiteral("cognition-audit"),
        QStringLiteral("shadow"),
        QStringLiteral("logs"),
        QStringLiteral("phone"),
        QStringLiteral("telegram"),
        QStringLiteral("tui-playwright"),
        QStringLiteral("config"),
        QStringLiteral("endpoint-explorer"),
    };
    for (const QString &id : requiredIds)
        require(ids.contains(id), 10);

    QSet<QString> endpointPaths;
    for (const SuiteAppSpec &app : apps) {
        require(!app.id.isEmpty(), 20);
        require(!app.title.isEmpty(), 21);
        require(!app.group.isEmpty(), 22);
        require(app.defaultSize.width() >= 360, 23);
        require(app.defaultSize.height() >= 260, 24);
        require(findSuiteApp(app.id) != nullptr, 25);
        for (const EndpointSpec &endpoint : app.endpoints) {
            require(!endpoint.id.isEmpty(), 30);
            require(!endpoint.title.isEmpty(), 31);
            require(endpoint.path.startsWith(QStringLiteral("/api/")), 32);
            require(endpoint.pollSeconds >= 0, 33);
            endpointPaths.insert(endpoint.path);
        }
    }

    const QStringList requiredEndpoints = {
        QStringLiteral("/api/chat/sessions"),
        QStringLiteral("/api/chat/send"),
        QStringLiteral("/api/chat/inflight"),
        QStringLiteral("/api/chat/context-summary"),
        QStringLiteral("/api/config"),
        QStringLiteral("/api/config/overview"),
        QStringLiteral("/api/config/model-routing"),
        QStringLiteral("/api/monitor/health"),
        QStringLiteral("/api/monitor/runtime"),
        QStringLiteral("/api/monitor/executive-assistant"),
        QStringLiteral("/api/operations/tasks?limit=20"),
        QStringLiteral("/api/schedule/agenda?horizon_hours=24&upcoming_limit=8&recent_limit=8"),
        QStringLiteral("/api/schedule/items"),
        QStringLiteral("/api/usage/overview?window_days=7&bucket_hours=6&recent_limit=25"),
        QStringLiteral("/api/daydream/summary?days=14"),
        QStringLiteral("/api/memory/stats"),
        QStringLiteral("/api/identity/somatic"),
        QStringLiteral("/api/executive/snapshot"),
        QStringLiteral("/api/platform/extensions"),
        QStringLiteral("/api/telemetry/events"),
        QStringLiteral("/api/phone/status"),
        QStringLiteral("/api/telegram/status"),
        QStringLiteral("/api/tui-playwright/sessions"),
    };
    for (const QString &path : requiredEndpoints)
        require(endpointPaths.contains(path), 40);

    return 0;
}
