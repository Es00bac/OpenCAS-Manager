#include "ApiClient.h"
#include "widgets/UsageWindow.h"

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

QJsonDocument sampleUsage()
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("window_days"), 7},
        {QStringLiteral("opencas"), QJsonObject{
            {QStringLiteral("summary"), QJsonObject{
                {QStringLiteral("totalTokens"), 123456},
                {QStringLiteral("totalCalls"), 42},
                {QStringLiteral("avgLatencyMs"), 640},
                {QStringLiteral("costEstimate"), 1.25},
            }},
            {QStringLiteral("time_series"), QJsonArray{
                QJsonObject{{QStringLiteral("bucketStart"), 1}, {QStringLiteral("totalTokens"), 1000}, {QStringLiteral("totalCalls"), 2}, {QStringLiteral("avgLatencyMs"), 300}},
                QJsonObject{{QStringLiteral("bucketStart"), 2}, {QStringLiteral("totalTokens"), 2500}, {QStringLiteral("totalCalls"), 5}, {QStringLiteral("avgLatencyMs"), 450}},
            }},
            {QStringLiteral("by_provider"), QJsonArray{
                QJsonObject{{QStringLiteral("provider"), QStringLiteral("kimi")}, {QStringLiteral("totalTokens"), 90000}, {QStringLiteral("totalCalls"), 30}},
                QJsonObject{{QStringLiteral("provider"), QStringLiteral("zai")}, {QStringLiteral("totalTokens"), 33456}, {QStringLiteral("totalCalls"), 12}},
            }},
            {QStringLiteral("by_model"), QJsonArray{
                QJsonObject{{QStringLiteral("model"), QStringLiteral("kimi/k2")}, {QStringLiteral("totalTokens"), 80000}, {QStringLiteral("totalCalls"), 20}},
            }},
            {QStringLiteral("by_source"), QJsonArray{
                QJsonObject{{QStringLiteral("source"), QStringLiteral("chat")}, {QStringLiteral("totalTokens"), 70000}, {QStringLiteral("totalCalls"), 18}},
            }},
            {QStringLiteral("by_execution_mode"), QJsonArray{
                QJsonObject{{QStringLiteral("execution_mode"), QStringLiteral("assistant")}, {QStringLiteral("totalTokens"), 123456}, {QStringLiteral("totalCalls"), 42}},
            }},
        }},
        {QStringLiteral("gateway"), QJsonObject{
            {QStringLiteral("overview"), QJsonObject{
                {QStringLiteral("summary"), QJsonObject{
                    {QStringLiteral("total_tokens"), 999},
                    {QStringLiteral("total_cost"), 0.44},
                    {QStringLiteral("requests"), 12},
                }},
                {QStringLiteral("providers"), QJsonArray{
                    QJsonObject{{QStringLiteral("provider"), QStringLiteral("ollama")}, {QStringLiteral("total_tokens"), 999}},
                }},
            }},
        }},
        {QStringLiteral("process_hygiene"), QJsonObject{
            {QStringLiteral("duplicate_server_count"), 0},
            {QStringLiteral("orphan_pytest_count"), 1},
            {QStringLiteral("opencas_processes"), QJsonArray{QJsonObject{{QStringLiteral("pid"), 123}}}},
            {QStringLiteral("gateway_processes"), QJsonArray{}},
        }},
    });
}

} // namespace

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);

    ApiClient client;
    UsageWindow window(&client);
    window.applyUsageForTest(sampleUsage());

    require(window.metricCardCountForTest() >= 6, 2);
    require(window.chartCountForTest() >= 5, 3);
    require(window.trendPointCountForTest() == 2, 4);
    require(window.currentWindowDaysForTest() == 7, 5);

    return 0;
}

