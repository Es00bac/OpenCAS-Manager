#include "widgets/ApiPanelWidget.h"

#include "ApiClient.h"
#include "Theme.h"
#include "widgets/JsonViewWidget.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QJsonParseError>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>

ApiPanelWidget::ApiPanelWidget(const SuiteAppSpec &spec, ApiClient *client, QWidget *parent)
    : QWidget(parent), spec_(spec), client_(client)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(spec_.title, this);
    title->setObjectName(QStringLiteral("SectionLabel"));
    auto *summary = new QLabel(spec_.summary, this);
    summary->setObjectName(QStringLiteral("MutedLabel"));
    summary->setWordWrap(true);
    auto *refresh = new QPushButton(QStringLiteral("Refresh All"), this);
    connect(refresh, &QPushButton::clicked, this, &ApiPanelWidget::refreshAll);
    auto *titleColumn = new QVBoxLayout;
    titleColumn->addWidget(title);
    titleColumn->addWidget(summary);
    header->addLayout(titleColumn, 1);
    header->addWidget(refresh);
    root->addLayout(header);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto *content = new QWidget(scroll);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(10);

    for (const EndpointSpec &endpoint : spec_.endpoints) {
        const int index = cards_.size();
        cards_.append(EndpointCard{endpoint});
        contentLayout->addWidget(buildEndpointCard(endpoint, index));
    }
    contentLayout->addStretch(1);
    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    for (int i = 0; i < cards_.size(); ++i) {
        EndpointCard &card = cards_[i];
        if (card.spec.method.compare(QStringLiteral("GET"), Qt::CaseInsensitive) == 0 && card.spec.pollSeconds > 0) {
            card.timer = new QTimer(this);
            card.timer->setInterval(card.spec.pollSeconds * 1000);
            connect(card.timer, &QTimer::timeout, this, [this, i]() { executeEndpoint(i); });
            card.timer->start();
        }
    }
    QTimer::singleShot(0, this, &ApiPanelWidget::refreshAll);
}

void ApiPanelWidget::refreshAll()
{
    for (int i = 0; i < cards_.size(); ++i) {
        if (cards_[i].spec.method.compare(QStringLiteral("GET"), Qt::CaseInsensitive) == 0)
            executeEndpoint(i);
    }
}

QWidget *ApiPanelWidget::buildEndpointCard(const EndpointSpec &endpoint, int index)
{
    auto *frame = new QFrame(this);
    frame->setObjectName(QStringLiteral("EndpointCard"));
    frame->setFrameShape(QFrame::StyledPanel);
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    auto *top = new QHBoxLayout;
    auto *label = new QLabel(QStringLiteral("%1  %2").arg(endpoint.method, endpoint.title), frame);
    label->setObjectName(QStringLiteral("SectionLabel"));
    auto *path = new QLabel(endpoint.path, frame);
    path->setObjectName(QStringLiteral("MutedLabel"));
    path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *action = new QPushButton(
        endpoint.method.compare(QStringLiteral("GET"), Qt::CaseInsensitive) == 0
            ? QStringLiteral("Refresh")
            : QStringLiteral("Send"),
        frame);
    connect(action, &QPushButton::clicked, this, [this, index]() { executeEndpoint(index); });
    top->addWidget(label);
    top->addStretch(1);
    top->addWidget(action);
    layout->addLayout(top);
    layout->addWidget(path);

    auto *status = new QLabel(QStringLiteral("Idle"), frame);
    status->setObjectName(QStringLiteral("MutedLabel"));
    layout->addWidget(status);

    QPlainTextEdit *bodyEditor = nullptr;
    if (endpoint.method.compare(QStringLiteral("GET"), Qt::CaseInsensitive) != 0) {
        bodyEditor = new QPlainTextEdit(frame);
        bodyEditor->setPlainText(QStringLiteral("{}"));
        bodyEditor->setMinimumHeight(76);
        layout->addWidget(bodyEditor);
    }

    auto *view = new JsonViewWidget(frame);
    view->setMinimumHeight(endpoint.primary ? 260 : 180);
    layout->addWidget(view, 1);

    EndpointCard &card = cards_[index];
    card.status = status;
    card.bodyEditor = bodyEditor;
    card.view = view;
    card.actionButton = action;

    return frame;
}

void ApiPanelWidget::executeEndpoint(int index)
{
    if (index < 0 || index >= cards_.size() || client_ == nullptr)
        return;
    EndpointCard &card = cards_[index];
    if (card.inFlight)
        return;
    card.inFlight = true;
    card.status->setText(QStringLiteral("Requesting %1").arg(client_->buildUrl(card.spec.path).toString()));
    card.view->setBusy(QStringLiteral("Waiting for response..."));
    if (card.actionButton)
        card.actionButton->setEnabled(false);

    const QString method = card.spec.method.toUpper();
    const QJsonDocument body = bodyForCard(card);
    client_->request(method, card.spec.path, body, [this, index](const ApiResponse &response) {
        if (index < 0 || index >= cards_.size())
            return;
        EndpointCard &finished = cards_[index];
        finished.inFlight = false;
        if (finished.actionButton)
            finished.actionButton->setEnabled(true);

        const QString status = response.statusCode > 0
            ? QStringLiteral("HTTP %1").arg(response.statusCode)
            : QStringLiteral("Network error");
        if (!response.ok) {
            finished.status->setText(QStringLiteral("%1 - %2").arg(status, response.errorString));
            finished.view->setError(QStringLiteral("%1 - %2").arg(status, response.errorString), response.body);
            return;
        }
        finished.status->setText(status);
        finished.view->setJson(response.json, response.body);
    });
}

QJsonDocument ApiPanelWidget::bodyForCard(const EndpointCard &card) const
{
    if (!card.bodyEditor)
        return QJsonDocument();

    QJsonParseError error;
    QJsonDocument document = QJsonDocument::fromJson(card.bodyEditor->toPlainText().toUtf8(), &error);
    if (error.error != QJsonParseError::NoError)
        return QJsonDocument::fromVariant(QVariantMap{});
    return document;
}
