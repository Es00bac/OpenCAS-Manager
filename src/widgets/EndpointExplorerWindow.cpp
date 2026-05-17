#include "widgets/EndpointExplorerWindow.h"

#include "ApiClient.h"
#include "EndpointManifest.h"
#include "widgets/JsonViewWidget.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QJsonParseError>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

EndpointExplorerWindow::EndpointExplorerWindow(ApiClient *client, QWidget *parent)
    : QWidget(parent), client_(client)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    auto *title = new QLabel(QStringLiteral("Endpoint Explorer"), this);
    title->setObjectName(QStringLiteral("SectionLabel"));
    auto *summary = new QLabel(QStringLiteral("Use this workbench when the native surface needs a dashboard parity check or a one-off API probe."), this);
    summary->setObjectName(QStringLiteral("MutedLabel"));
    summary->setWordWrap(true);
    layout->addWidget(title);
    layout->addWidget(summary);

    auto *bar = new QHBoxLayout;
    method_ = new QComboBox(this);
    method_->addItems({QStringLiteral("GET"), QStringLiteral("POST"), QStringLiteral("PATCH"), QStringLiteral("DELETE")});
    path_ = new QComboBox(this);
    path_->setEditable(true);
    for (const EndpointSpec &endpoint : allManifestEndpoints())
        path_->addItem(QStringLiteral("%1 %2").arg(endpoint.method, endpoint.path), endpoint.path);
    auto *send = new QPushButton(QStringLiteral("Send"), this);
    connect(send, &QPushButton::clicked, this, &EndpointExplorerWindow::sendRequest);
    bar->addWidget(method_);
    bar->addWidget(path_, 1);
    bar->addWidget(send);
    layout->addLayout(bar);

    body_ = new QPlainTextEdit(this);
    body_->setPlainText(QStringLiteral("{}"));
    body_->setMinimumHeight(100);
    layout->addWidget(body_);

    response_ = new JsonViewWidget(this);
    layout->addWidget(response_, 1);
}

void EndpointExplorerWindow::sendRequest()
{
    if (!client_)
        return;
    QString requestPath = path_->currentData().toString();
    const QString typedPath = path_->currentText().trimmed();
    if (requestPath.isEmpty()) {
        requestPath = typedPath;
        const int firstSlash = requestPath.indexOf(QLatin1Char('/'));
        if (firstSlash > 0)
            requestPath = requestPath.mid(firstSlash);
    }

    QJsonDocument payload;
    if (method_->currentText() != QStringLiteral("GET") && method_->currentText() != QStringLiteral("DELETE")) {
        QJsonParseError error;
        payload = QJsonDocument::fromJson(body_->toPlainText().toUtf8(), &error);
        if (error.error != QJsonParseError::NoError) {
            response_->setError(QStringLiteral("Request body is not valid JSON: %1").arg(error.errorString()));
            return;
        }
    }

    response_->setBusy(QStringLiteral("Waiting for response..."));
    client_->request(method_->currentText(), requestPath, payload, [this](const ApiResponse &response) {
        if (!response.ok) {
            response_->setError(QStringLiteral("HTTP %1 - %2").arg(response.statusCode).arg(response.errorString), response.body);
            return;
        }
        response_->setJson(response.json, response.body);
    });
}

