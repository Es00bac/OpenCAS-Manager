#include "widgets/ProgramTemplateWindow.h"

#include "ApiClient.h"
#include "Theme.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTextEdit>
#include <QVBoxLayout>

namespace {

QString responseText(const ApiResponse &response)
{
    if (!response.ok)
        return QStringLiteral("HTTP %1\n%2").arg(response.statusCode).arg(response.errorString);
    if (!response.json.isNull())
        return QString::fromUtf8(response.json.toJson(QJsonDocument::Indented));
    return QString::fromUtf8(response.body);
}

} // namespace

ProgramTemplateWindow::ProgramTemplateWindow(const SuiteAppSpec &spec, ApiClient *client, QWidget *parent)
    : QWidget(parent), spec_(spec), client_(client)
{
    root_ = new QVBoxLayout(this);
    root_->setContentsMargins(12, 12, 12, 12);
    root_->setSpacing(10);

    auto *title = new QLabel(spec.title, this);
    title->setObjectName(QStringLiteral("SectionLabel"));
    root_->addWidget(title);

    note_ = new QLabel(spec.summary, this);
    note_->setObjectName(QStringLiteral("MutedLabel"));
    note_->setWordWrap(true);
    root_->addWidget(note_);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(8);
    root_->addLayout(actions);

    auto *refresh = new QPushButton(QStringLiteral("Refresh"), this);
    commandButtons_.insert(refresh->text(), refresh);
    connect(refresh, &QPushButton::clicked, this, &ProgramTemplateWindow::refreshAllEndpoints);
    actions->addWidget(refresh);
    actions->addStretch(1);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto *content = new QWidget(scroll);
    endpointLayout_ = new QVBoxLayout(content);
    endpointLayout_->setContentsMargins(0, 0, 0, 0);
    endpointLayout_->setSpacing(10);
    endpointLayout_->addStretch(1);
    scroll->setWidget(content);
    root_->addWidget(scroll, 1);

    for (const EndpointSpec &endpoint : spec.endpoints)
        addEndpointMonitor(endpoint);
}

int ProgramTemplateWindow::endpointSectionCountForTest() const
{
    return endpointOutputs_.size();
}

bool ProgramTemplateWindow::hasCommandForTest(const QString &label) const
{
    return commandButtons_.contains(label);
}

QString ProgramTemplateWindow::programTitleForTest() const
{
    return spec_.title;
}

void ProgramTemplateWindow::setProgramNote(const QString &text)
{
    if (note_)
        note_->setText(text);
}

void ProgramTemplateWindow::addEndpointMonitor(const EndpointSpec &endpoint)
{
    if (!endpointLayout_ || endpoints_.contains(endpoint.id))
        return;
    endpoints_.insert(endpoint.id, endpoint);

    auto *frame = new QFrame(this);
    frame->setObjectName(QStringLiteral("EndpointCard"));
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    auto *row = new QHBoxLayout;
    auto *title = new QLabel(endpoint.title, frame);
    title->setObjectName(QStringLiteral("SectionLabel"));
    auto *path = new QLabel(endpoint.path, frame);
    path->setObjectName(QStringLiteral("MutedLabel"));
    auto *refresh = new QPushButton(QStringLiteral("Refresh"), frame);
    connect(refresh, &QPushButton::clicked, this, [this, id = endpoint.id]() {
        refreshEndpoint(id);
    });
    row->addWidget(title);
    row->addWidget(path, 1);
    row->addWidget(refresh);
    layout->addLayout(row);

    auto *output = new QTextEdit(frame);
    output->setReadOnly(true);
    output->setMinimumHeight(120);
    output->setPlainText(QStringLiteral("Waiting for refresh."));
    endpointOutputs_.insert(endpoint.id, output);
    layout->addWidget(output);

    endpointLayout_->insertWidget(qMax(0, endpointLayout_->count() - 1), frame);
}

QPushButton *ProgramTemplateWindow::addPostCommand(const QString &label, const QString &path, const QJsonDocument &body)
{
    auto *button = new QPushButton(label, this);
    commandButtons_.insert(label, button);
    root_->insertWidget(2, button);
    connect(button, &QPushButton::clicked, this, [this, path, body]() {
        if (!client_)
            return;
        client_->post(path, body, [this](const ApiResponse &) {
            refreshAllEndpoints();
        });
    });
    return button;
}

QPushButton *ProgramTemplateWindow::addRefreshCommand(const QString &label)
{
    auto *button = new QPushButton(label, this);
    commandButtons_.insert(label, button);
    root_->insertWidget(2, button);
    connect(button, &QPushButton::clicked, this, &ProgramTemplateWindow::refreshAllEndpoints);
    return button;
}

void ProgramTemplateWindow::refreshEndpoint(const QString &endpointId)
{
    if (!client_ || !endpoints_.contains(endpointId))
        return;
    const EndpointSpec endpoint = endpoints_.value(endpointId);
    QTextEdit *output = endpointOutputs_.value(endpointId, nullptr);
    if (output)
        output->setPlainText(QStringLiteral("Requesting %1").arg(endpoint.path));
    client_->get(endpoint.path, [output](const ApiResponse &response) {
        if (output)
            output->setPlainText(responseText(response));
    });
}

void ProgramTemplateWindow::refreshAllEndpoints()
{
    for (const QString &id : endpoints_.keys())
        refreshEndpoint(id);
}

QTextEdit *ProgramTemplateWindow::endpointOutput(const QString &endpointId) const
{
    return endpointOutputs_.value(endpointId, nullptr);
}
