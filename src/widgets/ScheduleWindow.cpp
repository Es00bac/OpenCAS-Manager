#include "widgets/ScheduleWindow.h"

#include "ApiClient.h"
#include "Theme.h"
#include "widgets/DistributionChartWidget.h"
#include "widgets/JsonViewWidget.h"
#include "widgets/MetricCardWidget.h"
#include "widgets/ScheduleTimelineWidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDateTimeEdit>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QTabWidget>
#include <QTextEdit>
#include <QUrlQuery>
#include <QVBoxLayout>

ScheduleWindow::ScheduleWindow(ApiClient *client, QWidget *parent)
    : QWidget(parent), client_(client)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *header = new QHBoxLayout;
    auto *titleLabel = new QLabel(QStringLiteral("Schedule"), this);
    titleLabel->setObjectName(QStringLiteral("SectionLabel"));
    status_ = new QLabel(QStringLiteral("Idle"), this);
    status_->setObjectName(QStringLiteral("MutedLabel"));
    horizonSlider_ = new QSlider(Qt::Horizontal, this);
    horizonSlider_->setRange(1, 168);
    horizonSlider_->setValue(24);
    horizonSlider_->setFixedWidth(180);
    horizonSpin_ = new QSpinBox(this);
    horizonSpin_->setRange(1, 168);
    horizonSpin_->setSuffix(QStringLiteral(" h"));
    horizonSpin_->setValue(24);
    auto *refreshButton = new QPushButton(QStringLiteral("Refresh"), this);
    connect(refreshButton, &QPushButton::clicked, this, &ScheduleWindow::refresh);
    connect(horizonSlider_, &QSlider::valueChanged, horizonSpin_, &QSpinBox::setValue);
    connect(horizonSpin_, qOverload<int>(&QSpinBox::valueChanged), horizonSlider_, &QSlider::setValue);
    header->addWidget(titleLabel);
    header->addWidget(status_, 1);
    header->addWidget(new QLabel(QStringLiteral("Horizon"), this));
    header->addWidget(horizonSlider_);
    header->addWidget(horizonSpin_);
    header->addWidget(refreshButton);
    root->addLayout(header);

    auto *main = new QHBoxLayout;
    auto *left = new QWidget(this);
    left->setMinimumWidth(320);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 8, 0);
    auto *form = new QFormLayout;
    title_ = new QLineEdit(left);
    objective_ = new QPlainTextEdit(left);
    objective_->setMinimumHeight(92);
    description_ = new QPlainTextEdit(left);
    description_->setMinimumHeight(64);
    kind_ = new QComboBox(left);
    kind_->addItems({QStringLiteral("task"), QStringLiteral("reminder")});
    action_ = new QComboBox(left);
    action_->addItems({QStringLiteral("submit_baa"), QStringLiteral("reminder_only")});
    recurrence_ = new QComboBox(left);
    recurrence_->addItems({QStringLiteral("none"), QStringLiteral("interval")});
    startAt_ = new QDateTimeEdit(QDateTime::currentDateTime().addSecs(3600), left);
    startAt_->setCalendarPopup(true);
    intervalHours_ = new QDoubleSpinBox(left);
    intervalHours_->setRange(0.25, 720.0);
    intervalHours_->setSingleStep(0.25);
    intervalHours_->setDecimals(2);
    intervalHours_->setSuffix(QStringLiteral(" h"));
    intervalHours_->setValue(24.0);
    intervalHours_->setEnabled(false);
    priority_ = new QSpinBox(left);
    priority_->setRange(0, 10);
    priority_->setValue(5);
    maxOccurrences_ = new QSpinBox(left);
    maxOccurrences_->setRange(0, 3650);
    maxOccurrences_->setSpecialValueText(QStringLiteral("unbounded"));
    tags_ = new QLineEdit(left);
    tags_->setPlaceholderText(QStringLiteral("project, reminder, research"));
    submitBaa_ = new QCheckBox(QStringLiteral("create BAA task when due"), left);
    submitBaa_->setChecked(true);
    connect(recurrence_, &QComboBox::currentTextChanged, this, [this](const QString &value) {
        intervalHours_->setEnabled(value == QStringLiteral("interval"));
    });
    form->addRow(QStringLiteral("Title"), title_);
    form->addRow(QStringLiteral("Objective"), objective_);
    form->addRow(QStringLiteral("Description"), description_);
    form->addRow(QStringLiteral("Kind"), kind_);
    form->addRow(QStringLiteral("Action"), action_);
    form->addRow(QStringLiteral("Recurrence"), recurrence_);
    form->addRow(QStringLiteral("Interval"), intervalHours_);
    form->addRow(QStringLiteral("Start"), startAt_);
    form->addRow(QStringLiteral("Priority"), priority_);
    form->addRow(QStringLiteral("Max runs"), maxOccurrences_);
    form->addRow(QStringLiteral("Tags"), tags_);
    form->addRow(QString(), submitBaa_);
    leftLayout->addLayout(form);
    auto *createButton = new QPushButton(QStringLiteral("Create Schedule"), left);
    auto *triggerButton = new QPushButton(QStringLiteral("Trigger Selected"), left);
    auto *cancelButton = new QPushButton(QStringLiteral("Cancel Selected"), left);
    connect(createButton, &QPushButton::clicked, this, &ScheduleWindow::createSchedule);
    connect(triggerButton, &QPushButton::clicked, this, &ScheduleWindow::triggerSelected);
    connect(cancelButton, &QPushButton::clicked, this, &ScheduleWindow::cancelSelected);
    leftLayout->addWidget(createButton);
    leftLayout->addWidget(triggerButton);
    leftLayout->addWidget(cancelButton);
    leftLayout->addStretch(1);

    auto *right = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    auto *cardGrid = new QGridLayout;
    const QStringList names = {QStringLiteral("Active"), QStringLiteral("Due Now"), QStringLiteral("Upcoming"), QStringLiteral("Recent Runs")};
    for (int i = 0; i < names.size(); ++i) {
        auto *card = new MetricCardWidget(right);
        card->setMetric(names.at(i), QStringLiteral("--"), QString(), QColor(Theme::blue));
        cards_.append(card);
        cardGrid->addWidget(card, 0, i);
    }
    rightLayout->addLayout(cardGrid);
    countsChart_ = new DistributionChartWidget(right);
    countsChart_->setTitle(QStringLiteral("Schedule Mix"));
    countsChart_->setMode(DistributionChartWidget::Donut);
    timeline_ = new ScheduleTimelineWidget(right);
    rightLayout->addWidget(countsChart_, 1);
    rightLayout->addWidget(timeline_, 2);
    connect(timeline_, &ScheduleTimelineWidget::scheduleSelected, this, [this](const QString &id) {
        selectedScheduleId_ = id;
        status_->setText(QStringLiteral("Selected %1").arg(id));
    });
    auto *tabs = new QTabWidget(right);
    agendaCards_ = new QTextEdit(tabs);
    agendaCards_->setReadOnly(true);
    raw_ = new JsonViewWidget(tabs);
    tabs->addTab(agendaCards_, QStringLiteral("Agenda Cards"));
    tabs->addTab(raw_, QStringLiteral("Raw Diagnostics"));
    rightLayout->addWidget(tabs, 2);

    main->addWidget(left);
    main->addWidget(right, 1);
    root->addLayout(main, 1);

    refresh();
}

void ScheduleWindow::applyAgendaForTest(const QJsonDocument &document)
{
    applyAgenda(document, document.toJson(QJsonDocument::Compact));
}

int ScheduleWindow::metricCardCountForTest() const
{
    return cards_.size();
}

int ScheduleWindow::timelineItemCountForTest() const
{
    return timeline_ ? timeline_->itemCountForTest() : 0;
}

bool ScheduleWindow::hasCreateFormForTest() const
{
    return title_ && objective_ && startAt_ && priority_ && submitBaa_;
}

bool ScheduleWindow::formSupportsRecurrenceForTest() const
{
    return recurrence_ && intervalHours_ && maxOccurrences_ && tags_;
}

int ScheduleWindow::horizonHoursForTest() const
{
    return horizonSpin_ ? horizonSpin_->value() : 0;
}

void ScheduleWindow::refresh()
{
    if (!client_)
        return;
    status_->setText(QStringLiteral("Refreshing..."));
    const QString path = QStringLiteral("/api/schedule/agenda?horizon_hours=%1&upcoming_limit=12&recent_limit=10")
        .arg(horizonSpin_->value());
    client_->get(path, [this](const ApiResponse &response) {
        if (!response.ok) {
            status_->setText(QStringLiteral("Failed: %1").arg(response.errorString));
            raw_->setError(QStringLiteral("Schedule failed: HTTP %1 - %2").arg(response.statusCode).arg(response.errorString), response.body);
            return;
        }
        applyAgenda(response.json, response.body);
    });
}

void ScheduleWindow::applyAgenda(const QJsonDocument &document, const QByteArray &body)
{
    const QJsonObject agenda = document.object();
    renderCards(agenda);
    renderAgendaCards(agenda);
    timeline_->setAgenda(agenda);
    raw_->setJson(document, body);
    status_->setText(QStringLiteral("Loaded %1h agenda").arg(horizonSpin_->value()));
}

void ScheduleWindow::createSchedule()
{
    if (!client_)
        return;
    client_->post(QStringLiteral("/api/schedule/items"), formPayload(), [this](const ApiResponse &response) {
        if (!response.ok) {
            status_->setText(QStringLiteral("Create failed: %1").arg(response.errorString));
            raw_->setError(QStringLiteral("Create failed: HTTP %1 - %2").arg(response.statusCode).arg(response.errorString), response.body);
            return;
        }
        status_->setText(QStringLiteral("Created schedule"));
        refresh();
    });
}

void ScheduleWindow::triggerSelected()
{
    if (!client_ || selectedScheduleId_.isEmpty())
        return;
    client_->post(QStringLiteral("/api/schedule/items/%1/trigger").arg(selectedScheduleId_),
                  QJsonDocument(QJsonObject{}),
                  [this](const ApiResponse &) { refresh(); });
}

void ScheduleWindow::cancelSelected()
{
    if (!client_ || selectedScheduleId_.isEmpty())
        return;
    client_->deleteResource(QStringLiteral("/api/schedule/items/%1").arg(selectedScheduleId_),
                            [this](const ApiResponse &) { refresh(); });
}

void ScheduleWindow::renderCards(const QJsonObject &agenda)
{
    const QJsonObject counts = agenda.value(QStringLiteral("counts")).toObject();
    const QVector<QPair<QString, QString>> values = {
        {QStringLiteral("active"), QStringLiteral("active schedules")},
        {QStringLiteral("due_now"), QStringLiteral("needs action")},
        {QStringLiteral("upcoming"), QStringLiteral("next horizon")},
        {QStringLiteral("recent_runs"), QStringLiteral("recent execution")},
    };
    for (int i = 0; i < cards_.size() && i < values.size(); ++i) {
        const int value = counts.value(values.at(i).first).toInt();
        cards_[i]->setMetric(cards_[i]->titleForTest(), QString::number(value), values.at(i).second,
                             value > 0 && values.at(i).first == QStringLiteral("due_now") ? QColor(Theme::pink) : QColor(Theme::green));
    }
    countsChart_->setDistribution(counts);
}

void ScheduleWindow::renderAgendaCards(const QJsonObject &agenda)
{
    QString html;
    const auto append = [&html](const QString &heading, const QJsonArray &items, const QString &color) {
        html += QStringLiteral("<h3 style='color:%1'>%2</h3>").arg(color, heading);
        for (const QJsonValue &value : items) {
            const QJsonObject item = value.toObject();
            html += QStringLiteral("<div style='margin:8px 0;padding:10px;border:1px solid #2b455e;border-radius:6px;'>"
                                   "<b>%1</b><br><span style='color:#8ea2b4'>%2 - priority %3</span></div>")
                        .arg(item.value(QStringLiteral("title")).toString().toHtmlEscaped())
                        .arg(item.value(QStringLiteral("kind")).toString().toHtmlEscaped())
                        .arg(item.value(QStringLiteral("priority")).toDouble(), 0, 'f', 1);
        }
    };
    append(QStringLiteral("Due Now"), agenda.value(QStringLiteral("due_now")).toArray(), QString::fromLatin1(Theme::pink));
    append(QStringLiteral("Upcoming"), agenda.value(QStringLiteral("upcoming")).toArray(), QString::fromLatin1(Theme::green));
    agendaCards_->setHtml(html.isEmpty() ? QStringLiteral("<span style='color:#8ea2b4'>No schedule items.</span>") : html);
}

QJsonDocument ScheduleWindow::formPayload() const
{
    QJsonObject payload;
    payload.insert(QStringLiteral("title"), title_->text().trimmed());
    payload.insert(QStringLiteral("description"), description_->toPlainText().trimmed());
    payload.insert(QStringLiteral("objective"), objective_->toPlainText().trimmed());
    payload.insert(QStringLiteral("kind"), kind_->currentText());
    payload.insert(QStringLiteral("action"), submitBaa_->isChecked() ? QStringLiteral("submit_baa") : action_->currentText());
    payload.insert(QStringLiteral("recurrence"), recurrence_->currentText());
    payload.insert(QStringLiteral("start_at"), startAt_->dateTime().toUTC().toString(Qt::ISODate));
    payload.insert(QStringLiteral("timezone"), QStringLiteral("America/Denver"));
    payload.insert(QStringLiteral("priority"), priority_->value());
    if (recurrence_->currentText() == QStringLiteral("interval"))
        payload.insert(QStringLiteral("interval_hours"), intervalHours_->value());
    if (maxOccurrences_->value() > 0)
        payload.insert(QStringLiteral("max_occurrences"), maxOccurrences_->value());
    QJsonArray tagArray;
    for (const QString &tag : tags_->text().split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QString cleaned = tag.trimmed();
        if (!cleaned.isEmpty())
            tagArray.append(cleaned);
    }
    payload.insert(QStringLiteral("tags"), tagArray);
    payload.insert(QStringLiteral("meta"), QJsonObject{
        {QStringLiteral("created_by"), QStringLiteral("opencas-manager")},
        {QStringLiteral("surface"), QStringLiteral("native-qt6")},
    });
    return QJsonDocument(payload);
}

QString ScheduleWindow::selectedScheduleId() const
{
    return selectedScheduleId_;
}
