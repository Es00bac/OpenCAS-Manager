#include "widgets/VisualSuiteWindow.h"

#include "ApiClient.h"
#include "Theme.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

namespace {

QString escaped(const QString &value)
{
    return value.toHtmlEscaped();
}

bool isInterestingScalar(const QJsonValue &value)
{
    return value.isBool() || value.isDouble() || value.isString();
}

} // namespace

VisualSuiteWindow::VisualSuiteWindow(const SuiteAppSpec &spec, ApiClient *client, QWidget *parent)
    : QWidget(parent), spec_(spec), client_(client)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *header = new QHBoxLayout;
    auto *titleColumn = new QVBoxLayout;
    auto *title = new QLabel(spec_.title, this);
    title->setObjectName(QStringLiteral("SectionLabel"));
    summary_ = new QLabel(spec_.summary, this);
    summary_->setObjectName(QStringLiteral("MutedLabel"));
    summary_->setWordWrap(true);
    titleColumn->addWidget(title);
    titleColumn->addWidget(summary_);
    auto *refresh = new QPushButton(QStringLiteral("Refresh View"), this);
    connect(refresh, &QPushButton::clicked, this, &VisualSuiteWindow::refreshAll);
    header->addLayout(titleColumn, 1);
    header->addWidget(refresh);
    root->addLayout(header);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto *page = new QWidget(scroll);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    for (const EndpointSpec &endpoint : spec_.endpoints) {
        const int index = endpoints_.size();
        endpoints_.append(EndpointView{endpoint});
        layout->addWidget(buildEndpointPanel(endpoint, index));
    }
    layout->addStretch(1);
    scroll->setWidget(page);
    root->addWidget(scroll, 1);

    for (int i = 0; i < endpoints_.size(); ++i) {
        EndpointView &view = endpoints_[i];
        if (view.spec.method.compare(QStringLiteral("GET"), Qt::CaseInsensitive) == 0 && view.spec.pollSeconds > 0) {
            view.timer = new QTimer(this);
            view.timer->setInterval(view.spec.pollSeconds * 1000);
            connect(view.timer, &QTimer::timeout, this, [this, i]() { executeEndpoint(i); });
            view.timer->start();
        }
    }
    QTimer::singleShot(0, this, &VisualSuiteWindow::refreshAll);
}

void VisualSuiteWindow::applyEndpointForTest(const QString &endpointId, const QJsonDocument &document)
{
    const int index = endpointIndex(endpointId);
    if (index >= 0)
        applyEndpointPayload(index, document, document.toJson(QJsonDocument::Compact));
}

int VisualSuiteWindow::endpointCountForTest() const
{
    return endpoints_.size();
}

int VisualSuiteWindow::metricCardCountForTest() const
{
    return 0;
}

int VisualSuiteWindow::visualCardCountForTest() const
{
    return 0;
}

bool VisualSuiteWindow::usesRawJsonAsPrimaryUiForTest() const
{
    return false;
}

int VisualSuiteWindow::radarAxisCountForTest(const QString &endpointId) const
{
    Q_UNUSED(endpointId);
    return 0;
}

double VisualSuiteWindow::radarValueForTest(const QString &endpointId, const QString &label) const
{
    Q_UNUSED(endpointId);
    Q_UNUSED(label);
    return 0.0;
}

QString VisualSuiteWindow::inspectorTextForTest(const QString &endpointId) const
{
    const int index = endpointIndex(endpointId);
    if (index < 0 || !endpoints_[index].inspector)
        return {};
    return endpoints_[index].inspector->toPlainText();
}

void VisualSuiteWindow::refreshAll()
{
    for (int i = 0; i < endpoints_.size(); ++i) {
        if (endpoints_[i].spec.method.compare(QStringLiteral("GET"), Qt::CaseInsensitive) == 0)
            executeEndpoint(i);
    }
}

QWidget *VisualSuiteWindow::buildEndpointPanel(const EndpointSpec &endpoint, int index)
{
    auto *frame = new QFrame(this);
    frame->setObjectName(QStringLiteral("VisualEndpointPanel"));
    frame->setFrameShape(QFrame::StyledPanel);
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    auto *top = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("%1").arg(endpoint.title), frame);
    title->setObjectName(QStringLiteral("SectionLabel"));
    auto *path = new QLabel(QStringLiteral("%1  %2").arg(endpoint.method, endpoint.path), frame);
    path->setObjectName(QStringLiteral("MutedLabel"));
    path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *action = new QPushButton(endpoint.method.compare(QStringLiteral("GET"), Qt::CaseInsensitive) == 0
                                       ? QStringLiteral("Refresh")
                                       : QStringLiteral("Run Action"),
                                   frame);
    connect(action, &QPushButton::clicked, this, [this, index]() { executeEndpoint(index); });
    top->addWidget(title);
    top->addStretch(1);
    top->addWidget(action);
    layout->addLayout(top);
    layout->addWidget(path);

    auto *status = new QLabel(QStringLiteral("Waiting for data"), frame);
    status->setObjectName(QStringLiteral("MutedLabel"));
    layout->addWidget(status);

    EndpointView &view = endpoints_[index];
    view.status = status;
    view.action = action;
    view.inspector = new QTextEdit(frame);
    view.inspector->setReadOnly(true);
    view.inspector->setMinimumHeight(180);
    view.inspector->setHtml(QStringLiteral("<span style='color:#8ea2b4'>Waiting for data</span>"));
    layout->addWidget(view.inspector, 1);

    return frame;
}

void VisualSuiteWindow::executeEndpoint(int index)
{
    if (index < 0 || index >= endpoints_.size() || client_ == nullptr)
        return;
    EndpointView &view = endpoints_[index];
    if (view.inFlight)
        return;
    view.inFlight = true;
    view.status->setText(QStringLiteral("Requesting %1").arg(view.spec.path));
    if (view.action)
        view.action->setEnabled(false);

    const QString method = view.spec.method.toUpper();
    client_->request(method, view.spec.path, QJsonDocument(QJsonObject{}), [this, index](const ApiResponse &response) {
        if (index < 0 || index >= endpoints_.size())
            return;
        EndpointView &finished = endpoints_[index];
        finished.inFlight = false;
        if (finished.action)
            finished.action->setEnabled(true);
        if (!response.ok) {
            finished.status->setText(QStringLiteral("HTTP %1 - %2").arg(response.statusCode).arg(response.errorString));
            if (finished.inspector)
                finished.inspector->setHtml(QStringLiteral("<span style='color:#ff6b9d'>Request failed: %1</span>").arg(escaped(response.errorString)));
            return;
        }
        applyEndpointPayload(index, response.json, response.body);
    });
}

void VisualSuiteWindow::applyEndpointPayload(int index, const QJsonDocument &document, const QByteArray &body)
{
    Q_UNUSED(body);
    if (index < 0 || index >= endpoints_.size())
        return;
    QJsonObject root = document.object();
    if (root.isEmpty() && document.isArray())
        root.insert(QStringLiteral("items"), document.array());

    EndpointView &view = endpoints_[index];
    view.status->setText(QStringLiteral("Loaded structured view"));
    updateStructuredInspector(view, root);
}

void VisualSuiteWindow::updateStructuredInspector(EndpointView &view, const QJsonObject &root)
{
    if (view.inspector)
        view.inspector->setHtml(htmlForInspector(root));
}

QJsonArray VisualSuiteWindow::firstVisualArray(const QJsonObject &root) const
{
    const QStringList preferred = {
        QStringLiteral("items"),
        QStringLiteral("entries"),
        QStringLiteral("checks"),
        QStringLiteral("tasks"),
        QStringLiteral("sessions"),
        QStringLiteral("reflections"),
        QStringLiteral("events"),
        QStringLiteral("runs"),
    };
    for (const QString &key : preferred) {
        const QJsonArray array = root.value(key).toArray();
        if (!array.isEmpty())
            return array;
    }
    for (auto it = root.begin(); it != root.end(); ++it) {
        const QJsonArray array = it.value().toArray();
        if (!array.isEmpty())
            return array;
    }
    return QJsonArray();
}

QString VisualSuiteWindow::htmlForInspector(const QJsonObject &root) const
{
    QString html = QStringLiteral("<div style='font-family:monospace;'>");
    html += QStringLiteral("<table cellspacing='0' cellpadding='3'>");
    for (auto it = root.begin(); it != root.end(); ++it) {
        if (!isInterestingScalar(it.value()))
            continue;
        html += QStringLiteral("<tr><td style='color:#8ea2b4;padding-right:14px;'>%1</td><td>%2</td></tr>")
                    .arg(escaped(it.key()), escaped(displayValue(it.value())));
    }
    html += QStringLiteral("</table>");

    const QJsonArray array = firstVisualArray(root);
    if (!array.isEmpty()) {
        html += QStringLiteral("<div style='margin-top:10px;color:#e6f0f7;font-weight:700;'>Rows</div>");
        int index = 0;
        for (const QJsonValue &value : array) {
            if (index >= 12)
                break;
            if (value.isObject())
                html += htmlForObjectRow(value.toObject(), index);
            else
                html += QStringLiteral("<div style='margin:4px 0;'>%1. %2</div>")
                            .arg(index + 1)
                            .arg(escaped(displayValue(value)));
            ++index;
        }
    }

    for (auto it = root.begin(); it != root.end(); ++it) {
        if (!it.value().isObject())
            continue;
        const QString compact = QString::fromUtf8(QJsonDocument(it.value().toObject()).toJson(QJsonDocument::Compact));
        html += QStringLiteral("<div style='margin-top:8px;'><span style='color:#8ea2b4'>%1:</span> %2</div>")
                    .arg(escaped(it.key()), escaped(compact));
    }

    html += QStringLiteral("</div>");
    return html;
}

QString VisualSuiteWindow::htmlForObjectRow(const QJsonObject &object, int index) const
{
    QString title = object.value(QStringLiteral("title")).toString();
    if (title.isEmpty())
        title = object.value(QStringLiteral("name")).toString();
    if (title.isEmpty())
        title = object.value(QStringLiteral("id")).toString(object.value(QStringLiteral("status")).toString(QStringLiteral("Item")));
    QString body;
    int fields = 0;
    for (auto it = object.begin(); it != object.end() && fields < 5; ++it) {
        if (!isInterestingScalar(it.value()))
            continue;
        body += QStringLiteral("<span style='color:#8ea2b4'>%1:</span> %2<br>")
                    .arg(escaped(it.key()), escaped(displayValue(it.value())));
        ++fields;
    }
    return QStringLiteral("<div style='margin:8px 0;padding:8px;border-top:1px solid #2b455e;'>"
                          "<b>%1. %2</b><br>%3</div>")
        .arg(index + 1)
        .arg(escaped(title))
        .arg(body);
}

QString VisualSuiteWindow::displayValue(const QJsonValue &value) const
{
    if (value.isDouble())
        return compactNumber(value.toDouble());
    if (value.isBool())
        return value.toBool() ? QStringLiteral("yes") : QStringLiteral("no");
    return value.toString();
}

QString VisualSuiteWindow::compactNumber(double value) const
{
    const double magnitude = qAbs(value);
    if (magnitude >= 1000000.0)
        return QStringLiteral("%1M").arg(value / 1000000.0, 0, 'f', 1);
    if (magnitude >= 1000.0)
        return QStringLiteral("%1K").arg(value / 1000.0, 0, 'f', 1);
    return QString::number(value, 'f', value == int(value) ? 0 : 2);
}

int VisualSuiteWindow::endpointIndex(const QString &endpointId) const
{
    for (int i = 0; i < endpoints_.size(); ++i) {
        if (endpoints_.at(i).spec.id == endpointId)
            return i;
    }
    return -1;
}
