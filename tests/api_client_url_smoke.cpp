#include "ApiClient.h"

#include <QCoreApplication>
#include <QUrl>

namespace {

bool require(bool condition, int code)
{
    return condition ? true : (exit(code), false);
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    ApiClient client;
    client.setBaseUrl(QUrl(QStringLiteral("http://127.0.0.1:8080/dashboard")));

    require(client.baseUrl().toString() == QStringLiteral("http://127.0.0.1:8080"), 2);
    require(client.buildUrl(QStringLiteral("/api/monitor/health")).toString()
                == QStringLiteral("http://127.0.0.1:8080/api/monitor/health"),
            3);
    require(client.buildUrl(QStringLiteral("/api/schedule/items?status=active")).toString()
                == QStringLiteral("http://127.0.0.1:8080/api/schedule/items?status=active"),
            4);

    client.setBaseUrl(QUrl(QStringLiteral("http://localhost:32147/")));
    require(client.buildUrl(QStringLiteral("api/config")).toString()
                == QStringLiteral("http://localhost:32147/api/config"),
            5);

    return 0;
}

