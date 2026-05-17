#include "ApiClient.h"
#include "widgets/ScheduleWindow.h"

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

QJsonDocument sampleAgenda()
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("counts"), QJsonObject{
            {QStringLiteral("active"), 4},
            {QStringLiteral("due_now"), 1},
            {QStringLiteral("upcoming"), 2},
            {QStringLiteral("recent_runs"), 3},
        }},
        {QStringLiteral("due_now"), QJsonArray{
            QJsonObject{{QStringLiteral("schedule_id"), QStringLiteral("due-1")}, {QStringLiteral("title"), QStringLiteral("Act now")}, {QStringLiteral("kind"), QStringLiteral("task")}, {QStringLiteral("priority"), 8.0}},
        }},
        {QStringLiteral("upcoming"), QJsonArray{
            QJsonObject{{QStringLiteral("schedule_id"), QStringLiteral("next-1")}, {QStringLiteral("title"), QStringLiteral("Return to project")}, {QStringLiteral("kind"), QStringLiteral("task")}, {QStringLiteral("seconds_until"), 3600}, {QStringLiteral("priority"), 6.0}},
            QJsonObject{{QStringLiteral("schedule_id"), QStringLiteral("next-2")}, {QStringLiteral("title"), QStringLiteral("Reminder")}, {QStringLiteral("kind"), QStringLiteral("reminder")}, {QStringLiteral("seconds_until"), 7200}, {QStringLiteral("priority"), 2.0}},
        }},
        {QStringLiteral("recent_runs"), QJsonArray{
            QJsonObject{{QStringLiteral("run_id"), QStringLiteral("run-1")}, {QStringLiteral("status"), QStringLiteral("submitted")}},
        }},
    });
}

} // namespace

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);

    ApiClient client;
    ScheduleWindow window(&client);
    window.applyAgendaForTest(sampleAgenda());

    require(window.metricCardCountForTest() >= 4, 2);
    require(window.timelineItemCountForTest() == 3, 3);
    require(window.hasCreateFormForTest(), 4);
    require(window.formSupportsRecurrenceForTest(), 5);
    require(window.horizonHoursForTest() >= 24, 6);

    return 0;
}
