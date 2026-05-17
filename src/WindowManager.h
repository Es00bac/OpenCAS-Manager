#pragma once

#include "EndpointManifest.h"
#include "widgets/FloatingWindow.h"

#include <QHash>
#include <QObject>

class ApiClient;

class WindowManager : public QObject {
    Q_OBJECT
public:
    explicit WindowManager(ApiClient *client, QObject *parent = nullptr);

    FloatingWindow *openApp(const QString &appId);
    int openWindowCount() const;

public slots:
    void closeAll();
    void cascade();
    void tileHorizontally();
    void tileVertically();
    void restoreAll();

private:
    QWidget *createContent(const SuiteAppSpec &spec);
    void rememberGeometry(const QString &appId, FloatingWindow *window);
    bool restoreGeometry(const QString &appId, FloatingWindow *window);

    ApiClient *client_ = nullptr;
    QHash<QString, FloatingWindow *> windows_;
    int cascadeOffset_ = 0;
};
