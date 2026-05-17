#include "WindowManager.h"

#include "ApiClient.h"
#include "widgets/ApiPanelWidget.h"
#include "widgets/BodyDoubleProgramWindow.h"
#include "widgets/ChatWindow.h"
#include "widgets/ConfigWindow.h"
#include "widgets/EndpointExplorerWindow.h"
#include "widgets/EmotionFaceWindow.h"
#include "widgets/MemoryWindow.h"
#include "widgets/HealthWindow.h"
#include "widgets/ProgramTemplateWindow.h"
#include "widgets/ScheduleWindow.h"
#include "widgets/TuiPlaywrightProgramWindow.h"
#include "widgets/UsageWindow.h"
#include "widgets/VisualSuiteWindow.h"

#include <QApplication>
#include <QScreen>
#include <QSettings>

WindowManager::WindowManager(ApiClient *client, QObject *parent)
    : QObject(parent), client_(client)
{
}

FloatingWindow *WindowManager::openApp(const QString &appId)
{
    if (windows_.contains(appId) && windows_.value(appId)) {
        FloatingWindow *existing = windows_.value(appId);
        existing->show();
        existing->raise();
        existing->activateWindow();
        return existing;
    }

    const SuiteAppSpec *spec = findSuiteApp(appId);
    if (!spec)
        return nullptr;

    QWidget *content = createContent(*spec);
    auto *window = new FloatingWindow(content);
    window->setChromeTitle(QStringLiteral("OpenCAS - %1").arg(spec->title));
    window->resize(spec->defaultSize);
    window->setMinimumSize(360, 260);
    if (!restoreGeometry(appId, window)) {
        const QRect available = QApplication::primaryScreen()
            ? QApplication::primaryScreen()->availableGeometry()
            : QRect(80, 80, 1280, 800);
        const QPoint topLeft = available.topLeft() + QPoint(48 + cascadeOffset_, 48 + cascadeOffset_);
        window->move(topLeft);
        cascadeOffset_ = (cascadeOffset_ + 28) % 224;
    }

    windows_.insert(appId, window);
    connect(window, &FloatingWindow::closed, this, [this, appId](FloatingWindow *closed) {
        rememberGeometry(appId, closed);
        windows_.remove(appId);
    });
    window->show();
    return window;
}

int WindowManager::openWindowCount() const
{
    return windows_.size();
}

void WindowManager::closeAll()
{
    const QList<FloatingWindow *> values = windows_.values();
    for (FloatingWindow *window : values) {
        if (window)
            window->close();
    }
}

void WindowManager::cascade()
{
    int offset = 0;
    const QRect available = QApplication::primaryScreen()
        ? QApplication::primaryScreen()->availableGeometry()
        : QRect(80, 80, 1280, 800);
    for (FloatingWindow *window : windows_) {
        if (!window)
            continue;
        window->move(available.topLeft() + QPoint(52 + offset, 52 + offset));
        window->raise();
        offset = (offset + 30) % 270;
    }
}

void WindowManager::tileHorizontally()
{
    const QList<FloatingWindow *> values = windows_.values();
    if (values.isEmpty())
        return;
    const QRect available = QApplication::primaryScreen()
        ? QApplication::primaryScreen()->availableGeometry()
        : QRect(80, 80, 1280, 800);
    const int height = qMax(260, available.height() / values.size());
    for (int i = 0; i < values.size(); ++i) {
        FloatingWindow *window = values.at(i);
        if (!window)
            continue;
        const int top = available.top() + i * height;
        const int bottom = i == values.size() - 1 ? available.bottom() : qMin(available.bottom(), top + height - 1);
        window->setGeometry(available.left(), top, available.width(), qMax(260, bottom - top + 1));
        window->show();
        window->raise();
    }
}

void WindowManager::tileVertically()
{
    const QList<FloatingWindow *> values = windows_.values();
    if (values.isEmpty())
        return;
    const QRect available = QApplication::primaryScreen()
        ? QApplication::primaryScreen()->availableGeometry()
        : QRect(80, 80, 1280, 800);
    const int width = qMax(360, available.width() / values.size());
    for (int i = 0; i < values.size(); ++i) {
        FloatingWindow *window = values.at(i);
        if (!window)
            continue;
        const int left = available.left() + i * width;
        const int right = i == values.size() - 1 ? available.right() : qMin(available.right(), left + width - 1);
        window->setGeometry(left, available.top(), qMax(360, right - left + 1), available.height());
        window->show();
        window->raise();
    }
}

void WindowManager::restoreAll()
{
    for (auto it = windows_.begin(); it != windows_.end(); ++it) {
        FloatingWindow *window = it.value();
        if (!window)
            continue;
        restoreGeometry(it.key(), window);
        window->show();
        window->raise();
    }
}

QWidget *WindowManager::createContent(const SuiteAppSpec &spec)
{
    if (spec.chatWindow)
        return new ChatWindow(client_);
    if (spec.id == QStringLiteral("health"))
        return new HealthWindow(client_);
    if (spec.id == QStringLiteral("memory"))
        return new MemoryWindow(client_);
    if (spec.id == QStringLiteral("schedule"))
        return new ScheduleWindow(client_);
    if (spec.id == QStringLiteral("usage"))
        return new UsageWindow(client_);
    if (spec.id == QStringLiteral("config"))
        return new ConfigWindow(client_);
    if (spec.id == QStringLiteral("expression"))
        return new EmotionFaceWindow(client_);
    if (spec.id == QStringLiteral("body-double"))
        return new BodyDoubleProgramWindow(spec, client_);
    if (spec.id == QStringLiteral("tui-playwright"))
        return new TuiPlaywrightProgramWindow(spec, client_);
    if (spec.id == QStringLiteral("program-template"))
        return new ProgramTemplateWindow(spec, client_);
    if (spec.endpointExplorer)
        return new EndpointExplorerWindow(client_);
    return new VisualSuiteWindow(spec, client_);
}

void WindowManager::rememberGeometry(const QString &appId, FloatingWindow *window)
{
    if (!window)
        return;
    QSettings settings;
    settings.beginGroup(QStringLiteral("windows"));
    settings.setValue(appId, window->saveGeometry());
    settings.endGroup();
}

bool WindowManager::restoreGeometry(const QString &appId, FloatingWindow *window)
{
    QSettings settings;
    settings.beginGroup(QStringLiteral("windows"));
    const QByteArray geometry = settings.value(appId).toByteArray();
    settings.endGroup();
    if (geometry.isEmpty())
        return false;
    return window->restoreGeometry(geometry);
}
