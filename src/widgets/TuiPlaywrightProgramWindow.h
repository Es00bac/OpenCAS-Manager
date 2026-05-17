#pragma once

#include "widgets/ProgramTemplateWindow.h"

#include <QJsonObject>
#include <QList>

class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QWidget;

// Manager program for the OpenCAS TUI Playwright bridge. It intentionally uses
// the runtime HTTP API rather than local process state so the Manager shows the
// same truth a browser or agent tool receives.
class TuiPlaywrightProgramWindow : public ProgramTemplateWindow {
    Q_OBJECT
public:
    explicit TuiPlaywrightProgramWindow(const SuiteAppSpec &spec, ApiClient *client, QWidget *parent = nullptr);

    bool hasSessionControlsForTest() const;
    bool hasTerminalViewForTest() const;
    int configControlCountForTest() const;
    QString sessionEndpointPathForTest() const;

private:
    void buildTuiSurface();
    void refreshSessions();
    void startSession();
    void refreshCurrentSnapshot();
    void sendInput();
    void sendKey(const QString &key);
    void resizeSession();
    void closeSession();
    void applySessionList(const QJsonObject &payload);
    void applySnapshotPayload(const QJsonObject &payload);
    void applySnapshot(const QJsonObject &snapshot);
    void selectSession(QListWidgetItem *item);
    void trackControl(QWidget *control);
    QString scopeKey() const;
    QString currentSessionPath(const QString &suffix = QString()) const;
    void setStatus(const QString &text);
    void setCurrentSessionId(const QString &sessionId);

    QLabel *statusLabel_ = nullptr;
    QLabel *browserUrlLabel_ = nullptr;
    QLineEdit *command_ = nullptr;
    QLineEdit *scope_ = nullptr;
    QSpinBox *rows_ = nullptr;
    QSpinBox *cols_ = nullptr;
    QListWidget *sessions_ = nullptr;
    QPlainTextEdit *terminal_ = nullptr;
    QPlainTextEdit *input_ = nullptr;
    QPlainTextEdit *snapshotJson_ = nullptr;
    QPlainTextEdit *rawOutput_ = nullptr;
    QPushButton *startButton_ = nullptr;
    QPushButton *refreshButton_ = nullptr;
    QPushButton *sendButton_ = nullptr;
    QPushButton *resizeButton_ = nullptr;
    QPushButton *closeButton_ = nullptr;
    QList<QWidget *> configControls_;
    QString currentSessionId_;
};
