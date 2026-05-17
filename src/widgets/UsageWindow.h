#pragma once

#include <QJsonDocument>
#include <QWidget>

class ApiClient;
class DistributionChartWidget;
class JsonViewWidget;
class MetricCardWidget;
class QCheckBox;
class QLabel;
class QSlider;
class QSpinBox;
class QTextEdit;
class TrendChartWidget;

class UsageWindow : public QWidget {
    Q_OBJECT
public:
    explicit UsageWindow(ApiClient *client, QWidget *parent = nullptr);

    void applyUsageForTest(const QJsonDocument &document);
    int metricCardCountForTest() const;
    int chartCountForTest() const;
    int trendPointCountForTest() const;
    int currentWindowDaysForTest() const;

private:
    void refresh();
    void applyUsage(const QJsonDocument &document, const QByteArray &body);
    void updateCards(const QJsonObject &payload);
    void updateCharts(const QJsonObject &payload);
    void updateProcessVisuals(const QJsonObject &payload);
    QJsonObject distributionFromRows(const QJsonArray &rows, const QString &labelKey, const QString &valueKey) const;
    QString compact(double value) const;
    QString currency(double value) const;
    void syncWindowControls(int days);

    ApiClient *client_ = nullptr;
    QLabel *status_ = nullptr;
    QSlider *windowSlider_ = nullptr;
    QSpinBox *windowSpin_ = nullptr;
    QCheckBox *autoRefresh_ = nullptr;
    QVector<MetricCardWidget *> cards_;
    TrendChartWidget *tokenTrend_ = nullptr;
    TrendChartWidget *latencyTrend_ = nullptr;
    DistributionChartWidget *providerChart_ = nullptr;
    DistributionChartWidget *modelChart_ = nullptr;
    DistributionChartWidget *sourceChart_ = nullptr;
    DistributionChartWidget *gatewayChart_ = nullptr;
    DistributionChartWidget *processChart_ = nullptr;
    QTextEdit *eventCards_ = nullptr;
    JsonViewWidget *raw_ = nullptr;
};

