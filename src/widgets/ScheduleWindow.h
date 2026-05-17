#pragma once

#include <QJsonDocument>
#include <QWidget>

class ApiClient;
class DistributionChartWidget;
class JsonViewWidget;
class MetricCardWidget;
class QCheckBox;
class QComboBox;
class QDateTimeEdit;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSlider;
class QSpinBox;
class ScheduleTimelineWidget;
class QTextEdit;

class ScheduleWindow : public QWidget {
    Q_OBJECT
public:
    explicit ScheduleWindow(ApiClient *client, QWidget *parent = nullptr);

    void applyAgendaForTest(const QJsonDocument &document);
    int metricCardCountForTest() const;
    int timelineItemCountForTest() const;
    bool hasCreateFormForTest() const;
    bool formSupportsRecurrenceForTest() const;
    int horizonHoursForTest() const;

private:
    void refresh();
    void applyAgenda(const QJsonDocument &document, const QByteArray &body);
    void createSchedule();
    void triggerSelected();
    void cancelSelected();
    void renderCards(const QJsonObject &agenda);
    void renderAgendaCards(const QJsonObject &agenda);
    QJsonDocument formPayload() const;
    QString selectedScheduleId() const;

    ApiClient *client_ = nullptr;
    QLabel *status_ = nullptr;
    QSlider *horizonSlider_ = nullptr;
    QSpinBox *horizonSpin_ = nullptr;
    QVector<MetricCardWidget *> cards_;
    DistributionChartWidget *countsChart_ = nullptr;
    ScheduleTimelineWidget *timeline_ = nullptr;
    QTextEdit *agendaCards_ = nullptr;
    JsonViewWidget *raw_ = nullptr;
    QLineEdit *title_ = nullptr;
    QPlainTextEdit *objective_ = nullptr;
    QPlainTextEdit *description_ = nullptr;
    QComboBox *kind_ = nullptr;
    QComboBox *action_ = nullptr;
    QComboBox *recurrence_ = nullptr;
    QDateTimeEdit *startAt_ = nullptr;
    QDoubleSpinBox *intervalHours_ = nullptr;
    QSpinBox *priority_ = nullptr;
    QSpinBox *maxOccurrences_ = nullptr;
    QLineEdit *tags_ = nullptr;
    QCheckBox *submitBaa_ = nullptr;
    QString selectedScheduleId_;
};
