#include "widgets/TuiPlaywrightProgramWindow.h"

#include "ApiClient.h"

#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QUrl>
#include <QVBoxLayout>

namespace {

constexpr auto kSessionEndpoint = "/api/tui-playwright/sessions";

QString jsonString(const QJsonObject &object, const QString &key, const QString &fallback = QString())
{
    const QJsonValue value = object.value(key);
    return value.isString() ? value.toString() : fallback;
}

QString boolLabel(const QJsonValue &value)
{
    if (!value.isBool())
        return QStringLiteral("unknown");
    return value.toBool() ? QStringLiteral("running") : QStringLiteral("stopped");
}

QString prettyJson(const QJsonObject &object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented));
}

QString encoded(const QString &value)
{
    return QString::fromUtf8(QUrl::toPercentEncoding(value));
}

QJsonObject snapshotObjectFromPayload(const QJsonObject &payload)
{
    const QJsonValue snapshot = payload.value(QStringLiteral("snapshot"));
    return snapshot.isObject() ? snapshot.toObject() : payload;
}

} // namespace

TuiPlaywrightProgramWindow::TuiPlaywrightProgramWindow(const SuiteAppSpec &spec, ApiClient *client, QWidget *parent)
    : ProgramTemplateWindow(spec, client, parent)
{
    setProgramNote(QStringLiteral(
        "Configure and view PTY-backed terminal apps through the OpenCAS TUI Playwright bridge. "
        "The controls below call the live /api/tui-playwright runtime routes and show the rendered terminal screen, raw output, and snapshot JSON."));
    buildTuiSurface();
    refreshSessions();
}

bool TuiPlaywrightProgramWindow::hasSessionControlsForTest() const
{
    return command_ && scope_ && rows_ && cols_ && sessions_ && startButton_ && refreshButton_ && sendButton_ && resizeButton_ && closeButton_;
}

bool TuiPlaywrightProgramWindow::hasTerminalViewForTest() const
{
    return terminal_ && snapshotJson_ && rawOutput_;
}

int TuiPlaywrightProgramWindow::configControlCountForTest() const
{
    return configControls_.size();
}

QString TuiPlaywrightProgramWindow::sessionEndpointPathForTest() const
{
    return QString::fromLatin1(kSessionEndpoint);
}

void TuiPlaywrightProgramWindow::buildTuiSurface()
{
    if (!endpointLayout_)
        return;

    auto *body = new QWidget(this);
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    auto *controlBox = new QGroupBox(QStringLiteral("TUI Session Control"), body);
    auto *controlLayout = new QVBoxLayout(controlBox);
    controlLayout->setContentsMargins(10, 10, 10, 10);
    controlLayout->setSpacing(8);

    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    command_ = new QLineEdit(QStringLiteral("bash"), controlBox);
    scope_ = new QLineEdit(QStringLiteral("tui-playwright"), controlBox);
    rows_ = new QSpinBox(controlBox);
    rows_->setRange(10, 80);
    rows_->setValue(30);
    cols_ = new QSpinBox(controlBox);
    cols_->setRange(40, 240);
    cols_->setValue(100);
    form->addRow(QStringLiteral("Command"), command_);
    form->addRow(QStringLiteral("Scope"), scope_);
    form->addRow(QStringLiteral("Rows"), rows_);
    form->addRow(QStringLiteral("Columns"), cols_);
    controlLayout->addLayout(form);
    trackControl(command_);
    trackControl(scope_);
    trackControl(rows_);
    trackControl(cols_);

    auto *buttonRow = new QHBoxLayout;
    startButton_ = new QPushButton(QStringLiteral("Start"), controlBox);
    refreshButton_ = new QPushButton(QStringLiteral("Refresh"), controlBox);
    resizeButton_ = new QPushButton(QStringLiteral("Resize"), controlBox);
    closeButton_ = new QPushButton(QStringLiteral("Close"), controlBox);
    auto *enterButton = new QPushButton(QStringLiteral("Enter"), controlBox);
    auto *escapeButton = new QPushButton(QStringLiteral("Esc"), controlBox);
    auto *ctrlCButton = new QPushButton(QStringLiteral("Ctrl-C"), controlBox);
    connect(startButton_, &QPushButton::clicked, this, &TuiPlaywrightProgramWindow::startSession);
    connect(refreshButton_, &QPushButton::clicked, this, &TuiPlaywrightProgramWindow::refreshCurrentSnapshot);
    connect(resizeButton_, &QPushButton::clicked, this, &TuiPlaywrightProgramWindow::resizeSession);
    connect(closeButton_, &QPushButton::clicked, this, &TuiPlaywrightProgramWindow::closeSession);
    connect(enterButton, &QPushButton::clicked, this, [this]() { sendKey(QStringLiteral("Enter")); });
    connect(escapeButton, &QPushButton::clicked, this, [this]() { sendKey(QStringLiteral("Escape")); });
    connect(ctrlCButton, &QPushButton::clicked, this, [this]() { sendKey(QStringLiteral("Ctrl-C")); });
    buttonRow->addWidget(startButton_);
    buttonRow->addWidget(refreshButton_);
    buttonRow->addWidget(resizeButton_);
    buttonRow->addWidget(closeButton_);
    buttonRow->addWidget(enterButton);
    buttonRow->addWidget(escapeButton);
    buttonRow->addWidget(ctrlCButton);
    buttonRow->addStretch(1);
    controlLayout->addLayout(buttonRow);

    statusLabel_ = new QLabel(QStringLiteral("Session status pending."), controlBox);
    statusLabel_->setObjectName(QStringLiteral("SectionLabel"));
    statusLabel_->setWordWrap(true);
    browserUrlLabel_ = new QLabel(QStringLiteral("Browser URL pending."), controlBox);
    browserUrlLabel_->setObjectName(QStringLiteral("MutedLabel"));
    browserUrlLabel_->setWordWrap(true);
    controlLayout->addWidget(statusLabel_);
    controlLayout->addWidget(browserUrlLabel_);
    layout->addWidget(controlBox);

    auto *sessionBox = new QGroupBox(QStringLiteral("Known Sessions"), body);
    auto *sessionLayout = new QVBoxLayout(sessionBox);
    sessionLayout->setContentsMargins(10, 10, 10, 10);
    sessions_ = new QListWidget(sessionBox);
    sessions_->setMinimumHeight(90);
    connect(sessions_, &QListWidget::itemClicked, this, &TuiPlaywrightProgramWindow::selectSession);
    trackControl(sessions_);
    auto *listRefresh = new QPushButton(QStringLiteral("Refresh Session List"), sessionBox);
    connect(listRefresh, &QPushButton::clicked, this, &TuiPlaywrightProgramWindow::refreshSessions);
    sessionLayout->addWidget(sessions_);
    sessionLayout->addWidget(listRefresh);
    layout->addWidget(sessionBox);

    auto *terminalBox = new QGroupBox(QStringLiteral("Rendered Terminal Screen"), body);
    auto *terminalLayout = new QVBoxLayout(terminalBox);
    terminalLayout->setContentsMargins(10, 10, 10, 10);
    terminalLayout->setSpacing(8);
    terminal_ = new QPlainTextEdit(terminalBox);
    terminal_->setReadOnly(true);
    terminal_->setMinimumHeight(220);
    terminal_->setLineWrapMode(QPlainTextEdit::NoWrap);
    terminal_->setPlainText(QStringLiteral("No terminal snapshot loaded."));
    input_ = new QPlainTextEdit(terminalBox);
    input_->setMaximumHeight(70);
    sendButton_ = new QPushButton(QStringLiteral("Send Input"), terminalBox);
    connect(sendButton_, &QPushButton::clicked, this, &TuiPlaywrightProgramWindow::sendInput);
    terminalLayout->addWidget(terminal_);
    terminalLayout->addWidget(input_);
    terminalLayout->addWidget(sendButton_);
    layout->addWidget(terminalBox);
    trackControl(input_);

    auto *debugBox = new QGroupBox(QStringLiteral("Snapshot Evidence"), body);
    auto *debugLayout = new QHBoxLayout(debugBox);
    debugLayout->setContentsMargins(10, 10, 10, 10);
    snapshotJson_ = new QPlainTextEdit(debugBox);
    snapshotJson_->setReadOnly(true);
    rawOutput_ = new QPlainTextEdit(debugBox);
    rawOutput_->setReadOnly(true);
    snapshotJson_->setMinimumHeight(160);
    rawOutput_->setMinimumHeight(160);
    snapshotJson_->setPlaceholderText(QStringLiteral("Snapshot JSON"));
    rawOutput_->setPlaceholderText(QStringLiteral("Raw PTY output"));
    debugLayout->addWidget(snapshotJson_);
    debugLayout->addWidget(rawOutput_);
    layout->addWidget(debugBox);

    endpointLayout_->insertWidget(0, body);
}

void TuiPlaywrightProgramWindow::refreshSessions()
{
    if (!client_) {
        setStatus(QStringLiteral("Runtime API client is unavailable."));
        return;
    }
    setStatus(QStringLiteral("Requesting TUI session list."));
    client_->get(QStringLiteral("%1?scope_key=%2").arg(QLatin1String(kSessionEndpoint), encoded(scopeKey())),
                 [this](const ApiResponse &response) {
                     if (!response.ok || !response.json.isObject()) {
                         setStatus(QStringLiteral("Unable to list TUI sessions: HTTP %1 %2")
                                       .arg(response.statusCode)
                                       .arg(response.errorString));
                         return;
                     }
                     applySessionList(response.json.object());
                 });
}

void TuiPlaywrightProgramWindow::startSession()
{
    if (!client_)
        return;
    const QString command = command_->text().trimmed();
    if (command.isEmpty()) {
        setStatus(QStringLiteral("Command is required."));
        return;
    }
    setStatus(QStringLiteral("Starting TUI session."));
    const QJsonObject body{
        {QStringLiteral("command"), command},
        {QStringLiteral("scope_key"), scopeKey()},
        {QStringLiteral("rows"), rows_->value()},
        {QStringLiteral("cols"), cols_->value()},
        {QStringLiteral("observe"), true},
    };
    client_->post(QString::fromLatin1(kSessionEndpoint), QJsonDocument(body), [this](const ApiResponse &response) {
        if (!response.ok || !response.json.isObject()) {
            setStatus(QStringLiteral("Unable to start TUI session: HTTP %1 %2")
                          .arg(response.statusCode)
                          .arg(response.errorString));
            return;
        }
        applySnapshotPayload(response.json.object());
        refreshSessions();
    });
}

void TuiPlaywrightProgramWindow::refreshCurrentSnapshot()
{
    if (!client_ || currentSessionId_.isEmpty()) {
        setStatus(QStringLiteral("Select or start a TUI session first."));
        return;
    }
    setStatus(QStringLiteral("Refreshing TUI snapshot."));
    client_->get(currentSessionPath(QStringLiteral("?refresh=true")), [this](const ApiResponse &response) {
        if (!response.ok || !response.json.isObject()) {
            setStatus(QStringLiteral("Unable to refresh snapshot: HTTP %1 %2")
                          .arg(response.statusCode)
                          .arg(response.errorString));
            return;
        }
        applySnapshotPayload(response.json.object());
    });
}

void TuiPlaywrightProgramWindow::sendInput()
{
    if (!client_ || currentSessionId_.isEmpty()) {
        setStatus(QStringLiteral("Select or start a TUI session first."));
        return;
    }
    QString text = input_->toPlainText();
    if (text.isEmpty())
        return;
    if (!text.endsWith(QLatin1Char('\r')) && !text.endsWith(QLatin1Char('\n')))
        text.append(QLatin1Char('\r'));
    const QJsonObject body{
        {QStringLiteral("input"), text},
        {QStringLiteral("observe"), true},
    };
    setStatus(QStringLiteral("Sending terminal input."));
    client_->post(currentSessionPath(QStringLiteral("/input")), QJsonDocument(body), [this](const ApiResponse &response) {
        if (!response.ok || !response.json.isObject()) {
            setStatus(QStringLiteral("Input failed: HTTP %1 %2").arg(response.statusCode).arg(response.errorString));
            return;
        }
        input_->clear();
        applySnapshotPayload(response.json.object());
    });
}

void TuiPlaywrightProgramWindow::sendKey(const QString &key)
{
    if (!client_ || currentSessionId_.isEmpty()) {
        setStatus(QStringLiteral("Select or start a TUI session first."));
        return;
    }
    const QJsonObject body{
        {QStringLiteral("keys"), QJsonArray{key}},
        {QStringLiteral("observe"), true},
    };
    setStatus(QStringLiteral("Sending key: %1").arg(key));
    client_->post(currentSessionPath(QStringLiteral("/keys")), QJsonDocument(body), [this](const ApiResponse &response) {
        if (!response.ok || !response.json.isObject()) {
            setStatus(QStringLiteral("Key input failed: HTTP %1 %2").arg(response.statusCode).arg(response.errorString));
            return;
        }
        applySnapshotPayload(response.json.object());
    });
}

void TuiPlaywrightProgramWindow::resizeSession()
{
    if (!client_ || currentSessionId_.isEmpty()) {
        setStatus(QStringLiteral("Select or start a TUI session first."));
        return;
    }
    const QJsonObject body{
        {QStringLiteral("rows"), rows_->value()},
        {QStringLiteral("cols"), cols_->value()},
    };
    setStatus(QStringLiteral("Resizing TUI session."));
    client_->post(currentSessionPath(QStringLiteral("/resize")), QJsonDocument(body), [this](const ApiResponse &response) {
        if (!response.ok) {
            setStatus(QStringLiteral("Resize failed: HTTP %1 %2").arg(response.statusCode).arg(response.errorString));
            return;
        }
        setStatus(QStringLiteral("Resize applied; refreshing snapshot."));
        refreshCurrentSnapshot();
    });
}

void TuiPlaywrightProgramWindow::closeSession()
{
    if (!client_ || currentSessionId_.isEmpty()) {
        setStatus(QStringLiteral("Select or start a TUI session first."));
        return;
    }
    setStatus(QStringLiteral("Closing TUI session."));
    client_->deleteResource(currentSessionPath(), [this](const ApiResponse &response) {
        if (!response.ok) {
            setStatus(QStringLiteral("Close failed: HTTP %1 %2").arg(response.statusCode).arg(response.errorString));
            return;
        }
        setCurrentSessionId(QString());
        terminal_->setPlainText(QStringLiteral("Session closed."));
        snapshotJson_->clear();
        rawOutput_->clear();
        refreshSessions();
    });
}

void TuiPlaywrightProgramWindow::applySessionList(const QJsonObject &payload)
{
    sessions_->clear();
    const QJsonArray sessions = payload.value(QStringLiteral("sessions")).toArray();
    for (const QJsonValue &value : sessions) {
        const QJsonObject session = value.toObject();
        const QString sessionId = jsonString(session, QStringLiteral("session_id"));
        if (sessionId.isEmpty())
            continue;
        const QString command = jsonString(session, QStringLiteral("command"), QStringLiteral("unknown command"));
        auto *item = new QListWidgetItem(QStringLiteral("%1  %2  %3")
                                             .arg(sessionId.left(8),
                                                  boolLabel(session.value(QStringLiteral("running"))),
                                                  command),
                                         sessions_);
        item->setData(Qt::UserRole, sessionId);
        item->setToolTip(sessionId);
        if (currentSessionId_.isEmpty())
            setCurrentSessionId(sessionId);
        if (sessionId == currentSessionId_)
            item->setSelected(true);
    }
    setStatus(QStringLiteral("TUI sessions: %1").arg(sessions.size()));
}

void TuiPlaywrightProgramWindow::applySnapshotPayload(const QJsonObject &payload)
{
    const QString sessionId = jsonString(payload, QStringLiteral("session_id"));
    if (!sessionId.isEmpty())
        setCurrentSessionId(sessionId);
    const QString browserUrl = jsonString(payload, QStringLiteral("browser_url"),
                                          jsonString(payload, QStringLiteral("playwright_url")));
    if (!browserUrl.isEmpty())
        browserUrlLabel_->setText(browserUrl);
    applySnapshot(snapshotObjectFromPayload(payload));
}

void TuiPlaywrightProgramWindow::applySnapshot(const QJsonObject &snapshot)
{
    const QJsonObject terminalScreen = snapshot.value(QStringLiteral("terminal_screen")).toObject();
    QString visible = jsonString(terminalScreen, QStringLiteral("text"));
    if (visible.isEmpty())
        visible = jsonString(snapshot, QStringLiteral("cleaned_output"));
    terminal_->setPlainText(visible.isEmpty() ? QStringLiteral("No terminal output.") : visible);
    rawOutput_->setPlainText(jsonString(snapshot, QStringLiteral("raw_output")));
    snapshotJson_->setPlainText(prettyJson(snapshot));

    const QJsonObject state = snapshot.value(QStringLiteral("screen_state")).toObject();
    const QString mode = jsonString(state, QStringLiteral("mode"), QStringLiteral("unknown"));
    const QString app = jsonString(state, QStringLiteral("app"), QStringLiteral("terminal"));
    const QString running = boolLabel(snapshot.value(QStringLiteral("running")));
    setStatus(QStringLiteral("%1 · %2 · %3").arg(app, mode, running));
}

void TuiPlaywrightProgramWindow::selectSession(QListWidgetItem *item)
{
    if (!item)
        return;
    setCurrentSessionId(item->data(Qt::UserRole).toString());
    refreshCurrentSnapshot();
}

void TuiPlaywrightProgramWindow::trackControl(QWidget *control)
{
    if (control)
        configControls_ << control;
}

QString TuiPlaywrightProgramWindow::scopeKey() const
{
    const QString value = scope_ ? scope_->text().trimmed() : QString();
    return value.isEmpty() ? QStringLiteral("tui-playwright") : value;
}

QString TuiPlaywrightProgramWindow::currentSessionPath(const QString &suffix) const
{
    if (currentSessionId_.isEmpty())
        return QString();
    const QString base = QStringLiteral("%1/%2%3").arg(
        QLatin1String(kSessionEndpoint),
        encoded(currentSessionId_),
        suffix);
    const QChar separator = base.contains(QLatin1Char('?')) ? QLatin1Char('&') : QLatin1Char('?');
    return base + separator + QStringLiteral("scope_key=%1").arg(encoded(scopeKey()));
}

void TuiPlaywrightProgramWindow::setStatus(const QString &text)
{
    if (statusLabel_)
        statusLabel_->setText(text);
}

void TuiPlaywrightProgramWindow::setCurrentSessionId(const QString &sessionId)
{
    currentSessionId_ = sessionId;
    if (browserUrlLabel_)
        browserUrlLabel_->setText(sessionId.isEmpty()
                                      ? QStringLiteral("No selected TUI session.")
                                      : QStringLiteral("Selected session: %1").arg(sessionId));
}
