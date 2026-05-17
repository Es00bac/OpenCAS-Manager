#pragma once

#include "EndpointManifest.h"

#include <QHash>
#include <QJsonDocument>
#include <QWidget>

class ApiClient;
class QLabel;
class QPushButton;
class QTextEdit;
class QVBoxLayout;

// Agent-created OpenCAS Manager programs should derive from this class instead
// of rebuilding request panels by hand. The expected pattern is:
// 1. Add the program to EndpointManifest.cpp with a stable id, title, group,
//    and any GET endpoints it should monitor.
// 2. Derive a small widget from ProgramTemplateWindow.
// 3. Call setProgramNote(), addEndpointMonitor(), and optional command helpers.
// 4. Register the widget in WindowManager::createContent().
class ProgramTemplateWindow : public QWidget {
    Q_OBJECT
public:
    explicit ProgramTemplateWindow(const SuiteAppSpec &spec, ApiClient *client, QWidget *parent = nullptr);

    int endpointSectionCountForTest() const;
    bool hasCommandForTest(const QString &label) const;
    QString programTitleForTest() const;

protected:
    void setProgramNote(const QString &text);
    void addEndpointMonitor(const EndpointSpec &endpoint);
    QPushButton *addPostCommand(const QString &label, const QString &path, const QJsonDocument &body = QJsonDocument());
    QPushButton *addRefreshCommand(const QString &label = QStringLiteral("Refresh"));
    void refreshEndpoint(const QString &endpointId);
    void refreshAllEndpoints();
    QTextEdit *endpointOutput(const QString &endpointId) const;

    const SuiteAppSpec spec_;
    ApiClient *client_ = nullptr;
    QVBoxLayout *root_ = nullptr;
    QVBoxLayout *endpointLayout_ = nullptr;
    QLabel *note_ = nullptr;
    QHash<QString, EndpointSpec> endpoints_;
    QHash<QString, QTextEdit *> endpointOutputs_;
    QHash<QString, QPushButton *> commandButtons_;
};
