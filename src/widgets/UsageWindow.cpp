#include "widgets/UsageWindow.h"

#include "ApiClient.h"
#include "Theme.h"
#include "widgets/DistributionChartWidget.h"
#include "widgets/JsonViewWidget.h"
#include "widgets/MetricCardWidget.h"
#include "widgets/TrendChartWidget.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QTabWidget>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

UsageWindow::UsageWindow(ApiClient *client, QWidget *parent)
    : QWidget(parent), client_(client)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("Usage"), this);
    title->setObjectName(QStringLiteral("SectionLabel"));
    status_ = new QLabel(QStringLiteral("Idle"), this);
    status_->setObjectName(QStringLiteral("MutedLabel"));
    windowSlider_ = new QSlider(Qt::Horizontal, this);
    windowSlider_->setRange(1, 30);
    windowSlider_->setValue(7);
    windowSlider_->setFixedWidth(160);
    windowSpin_ = new QSpinBox(this);
    windowSpin_->setRange(1, 30);
    windowSpin_->setSuffix(QStringLiteral(" days"));
    windowSpin_->setValue(7);
    autoRefresh_ = new QCheckBox(QStringLiteral("auto"), this);
    autoRefresh_->setChecked(false);
    auto *refreshButton = new QPushButton(QStringLiteral("Refresh"), this);
    connect(refreshButton, &QPushButton::clicked, this, &UsageWindow::refresh);
    connect(windowSlider_, &QSlider::valueChanged, this, [this](int value) { windowSpin_->setValue(value); });
    connect(windowSpin_, qOverload<int>(&QSpinBox::valueChanged), this, [this](int value) { windowSlider_->setValue(value); });
    header->addWidget(title);
    header->addWidget(status_, 1);
    header->addWidget(new QLabel(QStringLiteral("Window"), this));
    header->addWidget(windowSlider_);
    header->addWidget(windowSpin_);
    header->addWidget(autoRefresh_);
    header->addWidget(refreshButton);
    root->addLayout(header);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto *page = new QWidget(scroll);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    auto *cardGrid = new QGridLayout;
    const QStringList cardTitles = {
        QStringLiteral("OpenCAS Tokens"),
        QStringLiteral("OpenCAS Calls"),
        QStringLiteral("Avg Latency"),
        QStringLiteral("Gateway Tokens"),
        QStringLiteral("Gateway Cost"),
        QStringLiteral("Process Hygiene"),
    };
    for (int i = 0; i < cardTitles.size(); ++i) {
        auto *card = new MetricCardWidget(page);
        card->setMetric(cardTitles.at(i), QStringLiteral("--"), QString(), QColor(Theme::blue));
        cards_.append(card);
        cardGrid->addWidget(card, i / 3, i % 3);
    }
    layout->addLayout(cardGrid);

    auto *chartGrid = new QGridLayout;
    tokenTrend_ = new TrendChartWidget(page);
    tokenTrend_->setTitle(QStringLiteral("Token Flow"));
    latencyTrend_ = new TrendChartWidget(page);
    latencyTrend_->setTitle(QStringLiteral("Latency Trend"));
    providerChart_ = new DistributionChartWidget(page);
    providerChart_->setTitle(QStringLiteral("OpenCAS Providers"));
    providerChart_->setMode(DistributionChartWidget::Donut);
    modelChart_ = new DistributionChartWidget(page);
    modelChart_->setTitle(QStringLiteral("Top Models"));
    sourceChart_ = new DistributionChartWidget(page);
    sourceChart_->setTitle(QStringLiteral("Sources"));
    gatewayChart_ = new DistributionChartWidget(page);
    gatewayChart_->setTitle(QStringLiteral("Gateway Providers"));
    gatewayChart_->setMode(DistributionChartWidget::Donut);
    processChart_ = new DistributionChartWidget(page);
    processChart_->setTitle(QStringLiteral("Process Hygiene"));
    processChart_->setMode(DistributionChartWidget::Donut);
    chartGrid->addWidget(tokenTrend_, 0, 0, 1, 2);
    chartGrid->addWidget(latencyTrend_, 0, 2);
    chartGrid->addWidget(providerChart_, 1, 0);
    chartGrid->addWidget(modelChart_, 1, 1);
    chartGrid->addWidget(sourceChart_, 1, 2);
    chartGrid->addWidget(gatewayChart_, 2, 0);
    chartGrid->addWidget(processChart_, 2, 1);
    layout->addLayout(chartGrid);

    auto *tabs = new QTabWidget(page);
    eventCards_ = new QTextEdit(tabs);
    eventCards_->setReadOnly(true);
    raw_ = new JsonViewWidget(tabs);
    tabs->addTab(eventCards_, QStringLiteral("Large Calls"));
    tabs->addTab(raw_, QStringLiteral("Raw Diagnostics"));
    layout->addWidget(tabs, 1);

    scroll->setWidget(page);
    root->addWidget(scroll, 1);

    auto *timer = new QTimer(this);
    timer->setInterval(30000);
    connect(timer, &QTimer::timeout, this, [this]() {
        if (autoRefresh_->isChecked())
            refresh();
    });
    timer->start();

    refresh();
}

void UsageWindow::applyUsageForTest(const QJsonDocument &document)
{
    syncWindowControls(document.object().value(QStringLiteral("window_days")).toInt(7));
    applyUsage(document, document.toJson(QJsonDocument::Compact));
}

int UsageWindow::metricCardCountForTest() const
{
    return cards_.size();
}

int UsageWindow::chartCountForTest() const
{
    int count = 0;
    for (QWidget *chart : {static_cast<QWidget *>(tokenTrend_), static_cast<QWidget *>(latencyTrend_),
                           static_cast<QWidget *>(providerChart_), static_cast<QWidget *>(modelChart_),
                           static_cast<QWidget *>(sourceChart_), static_cast<QWidget *>(gatewayChart_),
                           static_cast<QWidget *>(processChart_)}) {
        if (chart)
            ++count;
    }
    return count;
}

int UsageWindow::trendPointCountForTest() const
{
    return tokenTrend_ ? tokenTrend_->pointCountForTest() : 0;
}

int UsageWindow::currentWindowDaysForTest() const
{
    return windowSpin_ ? windowSpin_->value() : 0;
}

void UsageWindow::refresh()
{
    if (!client_)
        return;
    status_->setText(QStringLiteral("Refreshing..."));
    const QString path = QStringLiteral("/api/usage/overview?window_days=%1&bucket_hours=6&recent_limit=25")
        .arg(windowSpin_->value());
    client_->get(path, [this](const ApiResponse &response) {
        if (!response.ok) {
            status_->setText(QStringLiteral("Failed: %1").arg(response.errorString));
            raw_->setError(QStringLiteral("Usage failed: HTTP %1 - %2").arg(response.statusCode).arg(response.errorString), response.body);
            return;
        }
        applyUsage(response.json, response.body);
    });
}

void UsageWindow::applyUsage(const QJsonDocument &document, const QByteArray &body)
{
    const QJsonObject payload = document.object();
    syncWindowControls(payload.value(QStringLiteral("window_days")).toInt(windowSpin_->value()));
    updateCards(payload);
    updateCharts(payload);
    updateProcessVisuals(payload);
    raw_->setJson(document, body);
    status_->setText(QStringLiteral("Loaded %1 day window").arg(windowSpin_->value()));
}

void UsageWindow::updateCards(const QJsonObject &payload)
{
    const QJsonObject opencas = payload.value(QStringLiteral("opencas")).toObject();
    const QJsonObject summary = opencas.value(QStringLiteral("summary")).toObject();
    const QJsonObject gatewaySummary = payload.value(QStringLiteral("gateway")).toObject()
        .value(QStringLiteral("overview")).toObject()
        .value(QStringLiteral("summary")).toObject();
    const QJsonObject hygiene = payload.value(QStringLiteral("process_hygiene")).toObject();

    cards_[0]->setMetric(QStringLiteral("OpenCAS Tokens"), compact(summary.value(QStringLiteral("totalTokens")).toDouble()), QStringLiteral("local telemetry"), QColor(Theme::green));
    cards_[1]->setMetric(QStringLiteral("OpenCAS Calls"), compact(summary.value(QStringLiteral("totalCalls")).toDouble()), QStringLiteral("model calls"), QColor(Theme::blue));
    cards_[2]->setMetric(QStringLiteral("Avg Latency"), QStringLiteral("%1 ms").arg(compact(summary.value(QStringLiteral("avgLatencyMs")).toDouble())), QStringLiteral("per call"), QColor(Theme::amber));
    cards_[3]->setMetric(QStringLiteral("Gateway Tokens"), compact(gatewaySummary.value(QStringLiteral("total_tokens")).toDouble()), QStringLiteral("gateway usage"), QColor(Theme::pink));
    cards_[4]->setMetric(QStringLiteral("Gateway Cost"), currency(gatewaySummary.value(QStringLiteral("total_cost")).toDouble()), QStringLiteral("estimate"), QColor(Theme::green));
    const int duplicate = hygiene.value(QStringLiteral("duplicate_server_count")).toInt();
    const int orphan = hygiene.value(QStringLiteral("orphan_pytest_count")).toInt();
    cards_[5]->setMetric(QStringLiteral("Process Hygiene"),
                         QStringLiteral("%1/%2").arg(duplicate).arg(orphan),
                         QStringLiteral("extra servers / orphan tests"),
                         duplicate || orphan ? QColor(Theme::amber) : QColor(Theme::green));
}

void UsageWindow::updateCharts(const QJsonObject &payload)
{
    const QJsonObject opencas = payload.value(QStringLiteral("opencas")).toObject();
    const QJsonArray series = opencas.value(QStringLiteral("time_series")).toArray();
    QStringList labels;
    QVector<double> tokens;
    QVector<double> latency;
    for (const QJsonValue &value : series) {
        const QJsonObject row = value.toObject();
        labels << QString::number(row.value(QStringLiteral("bucketStart")).toDouble(), 'f', 0);
        tokens << row.value(QStringLiteral("totalTokens")).toDouble();
        latency << row.value(QStringLiteral("avgLatencyMs")).toDouble();
    }
    tokenTrend_->setSeries(labels, tokens, QColor(Theme::green));
    latencyTrend_->setSeries(labels, latency, QColor(Theme::amber));

    providerChart_->setDistribution(distributionFromRows(opencas.value(QStringLiteral("by_provider")).toArray(), QStringLiteral("provider"), QStringLiteral("totalTokens")));
    modelChart_->setDistribution(distributionFromRows(opencas.value(QStringLiteral("by_model")).toArray(), QStringLiteral("model"), QStringLiteral("totalTokens")));
    sourceChart_->setDistribution(distributionFromRows(opencas.value(QStringLiteral("by_source")).toArray(), QStringLiteral("source"), QStringLiteral("totalTokens")));
    gatewayChart_->setDistribution(distributionFromRows(
        payload.value(QStringLiteral("gateway")).toObject().value(QStringLiteral("overview")).toObject().value(QStringLiteral("providers")).toArray(),
        QStringLiteral("provider"),
        QStringLiteral("total_tokens")));

    QString html;
    for (const QJsonValue &value : opencas.value(QStringLiteral("top_events")).toArray()) {
        const QJsonObject event = value.toObject();
        html += QStringLiteral("<div style='margin:8px 0;padding:10px;border:1px solid #2b455e;border-radius:6px;'>"
                               "<b>%1</b><br><span style='color:#8ea2b4'>%2 tokens - %3 ms - %4</span></div>")
                    .arg(event.value(QStringLiteral("model")).toString().toHtmlEscaped())
                    .arg(compact(event.value(QStringLiteral("totalTokens")).toDouble()))
                    .arg(compact(event.value(QStringLiteral("latencyMs")).toDouble()))
                    .arg(event.value(QStringLiteral("source")).toString().toHtmlEscaped());
    }
    eventCards_->setHtml(html.isEmpty() ? QStringLiteral("<span style='color:#8ea2b4'>No large calls in this window.</span>") : html);
}

void UsageWindow::updateProcessVisuals(const QJsonObject &payload)
{
    const QJsonObject hygiene = payload.value(QStringLiteral("process_hygiene")).toObject();
    processChart_->setDistribution(QJsonObject{
        {QStringLiteral("OpenCAS"), hygiene.value(QStringLiteral("opencas_processes")).toArray().size()},
        {QStringLiteral("Gateway"), hygiene.value(QStringLiteral("gateway_processes")).toArray().size()},
        {QStringLiteral("Orphan tests"), hygiene.value(QStringLiteral("orphan_pytest_count")).toInt()},
        {QStringLiteral("Duplicate servers"), hygiene.value(QStringLiteral("duplicate_server_count")).toInt()},
    });
}

QJsonObject UsageWindow::distributionFromRows(const QJsonArray &rows, const QString &labelKey, const QString &valueKey) const
{
    QJsonObject distribution;
    for (const QJsonValue &value : rows) {
        const QJsonObject row = value.toObject();
        QString label = row.value(labelKey).toString();
        if (label.isEmpty())
            label = QStringLiteral("unknown");
        distribution.insert(label, row.value(valueKey).toDouble());
    }
    return distribution;
}

QString UsageWindow::compact(double value) const
{
    const double abs = qAbs(value);
    if (abs >= 1000000.0)
        return QStringLiteral("%1M").arg(value / 1000000.0, 0, 'f', 1);
    if (abs >= 1000.0)
        return QStringLiteral("%1K").arg(value / 1000.0, 0, 'f', 1);
    return QString::number(value, 'f', value == int(value) ? 0 : 2);
}

QString UsageWindow::currency(double value) const
{
    return QStringLiteral("$%1").arg(value, 0, 'f', 2);
}

void UsageWindow::syncWindowControls(int days)
{
    if (!windowSpin_ || !windowSlider_)
        return;
    const int clamped = qBound(1, days, 30);
    windowSpin_->blockSignals(true);
    windowSlider_->blockSignals(true);
    windowSpin_->setValue(clamped);
    windowSlider_->setValue(clamped);
    windowSpin_->blockSignals(false);
    windowSlider_->blockSignals(false);
}

