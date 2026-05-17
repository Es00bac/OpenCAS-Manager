#include "widgets/HealthWindow.h"

#include "ApiClient.h"
#include "Theme.h"
#include "widgets/JsonViewWidget.h"

#include <QHeaderView>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace {

int statusPriority(const QString &status)
{
    const QString key = status.trimmed().toLower();
    if (key == QStringLiteral("fail") || key == QStringLiteral("error"))
        return 0;
    if (key == QStringLiteral("warn") || key == QStringLiteral("warning"))
        return 1;
    if (key == QStringLiteral("skip"))
        return 2;
    if (key == QStringLiteral("pass") || key == QStringLiteral("ok"))
        return 3;
    return 2;
}

QString checkName(const QJsonObject &check)
{
    QString name = check.value(QStringLiteral("name")).toString();
    if (name.isEmpty())
        name = check.value(QStringLiteral("id")).toString();
    return name.isEmpty() ? QStringLiteral("unnamed check") : name;
}

} // namespace

HealthWindow::HealthWindow(ApiClient *client, QWidget *parent)
    : QWidget(parent), client_(client)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("Health"), this);
    title->setObjectName(QStringLiteral("SectionLabel"));
    overall_ = new QLabel(QStringLiteral("unknown"), this);
    overall_->setObjectName(QStringLiteral("SectionLabel"));
    counts_ = new QLabel(this);
    counts_->setObjectName(QStringLiteral("MutedLabel"));
    auto *refreshButton = new QPushButton(QStringLiteral("Refresh"), this);
    connect(refreshButton, &QPushButton::clicked, this, &HealthWindow::refresh);
    header->addWidget(title);
    header->addWidget(overall_);
    header->addWidget(counts_, 1);
    header->addWidget(refreshButton);
    root->addLayout(header);

    actionSummary_ = new QLabel(QStringLiteral("No health data loaded yet."), this);
    actionSummary_->setObjectName(QStringLiteral("CalloutLabel"));
    actionSummary_->setWordWrap(true);
    actionSummary_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    root->addWidget(actionSummary_);

    auto *splitter = new QSplitter(this);
    checks_ = new QTableWidget(splitter);
    checks_->setColumnCount(3);
    checks_->setHorizontalHeaderLabels({QStringLiteral("Check"), QStringLiteral("Status"), QStringLiteral("Message")});
    checks_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    checks_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    checks_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    checks_->verticalHeader()->setVisible(false);
    checks_->setSelectionBehavior(QAbstractItemView::SelectRows);
    checks_->setAlternatingRowColors(true);

    auto *tabs = new QTabWidget(splitter);
    details_ = new JsonViewWidget(tabs);
    history_ = new JsonViewWidget(tabs);
    tabs->addTab(details_, QStringLiteral("Details"));
    tabs->addTab(history_, QStringLiteral("History"));

    splitter->addWidget(checks_);
    splitter->addWidget(tabs);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 1);
    root->addWidget(splitter, 1);

    connect(checks_, &QTableWidget::itemSelectionChanged, this, [this]() {
        const int row = checks_->currentRow();
        if (row < 0)
            return;
        const QJsonDocument document = QJsonDocument::fromJson(
            checks_->item(row, 0)->data(Qt::UserRole).toByteArray());
        details_->setJson(document, document.toJson(QJsonDocument::Indented));
    });

    QTimer::singleShot(0, this, &HealthWindow::refresh);
}

void HealthWindow::applyHealthForTest(const QJsonDocument &document)
{
    applyHealth(document, document.toJson(QJsonDocument::Compact));
}

int HealthWindow::checkRowCountForTest() const
{
    return checks_ ? checks_->rowCount() : 0;
}

QString HealthWindow::overallStatusForTest() const
{
    return overallStatus_;
}

int HealthWindow::statusSegmentCountForTest() const
{
    return 0;
}

QString HealthWindow::actionSummaryForTest() const
{
    return actionSummary_ ? actionSummary_->text() : QString();
}

void HealthWindow::refresh()
{
    if (!client_)
        return;
    overall_->setText(QStringLiteral("loading"));
    client_->get(QStringLiteral("/api/monitor/health"), [this](const ApiResponse &response) {
        if (!response.ok) {
            overall_->setText(QStringLiteral("error"));
            counts_->setText(QStringLiteral("HTTP %1 - %2").arg(response.statusCode).arg(response.errorString));
            details_->setError(QStringLiteral("Health failed: HTTP %1 - %2").arg(response.statusCode).arg(response.errorString), response.body);
            return;
        }
        applyHealth(response.json, response.body);
    });
    refreshHistory();
}

void HealthWindow::refreshHistory()
{
    if (!client_)
        return;
    history_->setBusy(QStringLiteral("Loading health history..."));
    client_->get(QStringLiteral("/api/monitor/health/history?limit=20"), [this](const ApiResponse &response) {
        if (!response.ok) {
            history_->setError(QStringLiteral("History failed: HTTP %1 - %2").arg(response.statusCode).arg(response.errorString), response.body);
            return;
        }
        history_->setJson(response.json, response.body);
    });
}

void HealthWindow::applyHealth(const QJsonDocument &document, const QByteArray &body)
{
    const QJsonObject object = document.object();
    setSummary(object);
    const QJsonArray checks = object.value(QStringLiteral("checks")).toArray();
    QList<QJsonObject> orderedChecks;
    orderedChecks.reserve(checks.size());
    for (const QJsonValue &value : checks)
        orderedChecks.append(value.toObject());
    std::stable_sort(orderedChecks.begin(), orderedChecks.end(), [](const QJsonObject &left, const QJsonObject &right) {
        const int leftPriority = statusPriority(left.value(QStringLiteral("status")).toString());
        const int rightPriority = statusPriority(right.value(QStringLiteral("status")).toString());
        if (leftPriority != rightPriority)
            return leftPriority < rightPriority;
        return checkName(left).localeAwareCompare(checkName(right)) < 0;
    });

    checks_->setRowCount(orderedChecks.size());
    QString action = QStringLiteral("No health checks need attention.");
    for (int row = 0; row < orderedChecks.size(); ++row) {
        const QJsonObject check = orderedChecks.at(row);
        if (action == QStringLiteral("No health checks need attention.")) {
            const QString status = check.value(QStringLiteral("status")).toString().toLower();
            if (statusPriority(status) <= 1) {
                const QString message = check.value(QStringLiteral("message")).toString();
                action = QStringLiteral("Needs attention: %1 - %2")
                    .arg(checkName(check),
                         message.isEmpty() ? QStringLiteral("No message supplied") : message);
            }
        }
        addCheckRow(row, check);
    }
    if (actionSummary_)
        actionSummary_->setText(action);
    details_->setJson(document, body);
    if (checks_->rowCount() > 0)
        checks_->selectRow(0);
}

void HealthWindow::setSummary(const QJsonObject &object)
{
    overallStatus_ = object.value(QStringLiteral("overall")).toString(QStringLiteral("unknown"));
    overall_->setText(overallStatus_.toUpper());
    QPalette palette = overall_->palette();
    palette.setColor(QPalette::WindowText, statusColor(overallStatus_));
    overall_->setPalette(palette);
    counts_->setText(QStringLiteral("%1 failures, %2 warnings")
                         .arg(object.value(QStringLiteral("failures")).toInt())
                         .arg(object.value(QStringLiteral("warnings")).toInt()));
}

void HealthWindow::addCheckRow(int row, const QJsonObject &check)
{
    auto *name = new QTableWidgetItem(check.value(QStringLiteral("name")).toString());
    auto *status = new QTableWidgetItem(check.value(QStringLiteral("status")).toString().toUpper());
    auto *message = new QTableWidgetItem(check.value(QStringLiteral("message")).toString());
    const QColor color = statusColor(check.value(QStringLiteral("status")).toString());
    status->setForeground(color);
    status->setTextAlignment(Qt::AlignCenter);
    name->setData(Qt::UserRole, QJsonDocument(check).toJson(QJsonDocument::Compact));
    checks_->setItem(row, 0, name);
    checks_->setItem(row, 1, status);
    checks_->setItem(row, 2, message);
}

QColor HealthWindow::statusColor(const QString &status) const
{
    const QString key = status.trimmed().toLower();
    if (key == QStringLiteral("pass") || key == QStringLiteral("ok"))
        return QColor(Theme::green);
    if (key == QStringLiteral("warn") || key == QStringLiteral("warning"))
        return QColor(Theme::amber);
    if (key == QStringLiteral("fail") || key == QStringLiteral("error"))
        return QColor(Theme::pink);
    if (key == QStringLiteral("skip"))
        return QColor(Theme::muted);
    return QColor(Theme::fg);
}
