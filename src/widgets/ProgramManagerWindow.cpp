#include "widgets/ProgramManagerWindow.h"

#include "ApiClient.h"
#include "EmotionMapper.h"
#include "EndpointManifest.h"
#include "Theme.h"
#include "WindowManager.h"

#include <QAction>
#include <QAbstractItemView>
#include <QApplication>
#include <QColor>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QInputDialog>
#include <QProcess>
#include <QSettings>
#include <QSize>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace {

QString compactNumber(double value)
{
    const double magnitude = qAbs(value);
    if (magnitude >= 1000000.0)
        return QStringLiteral("%1M").arg(value / 1000000.0, 0, 'f', 1);
    if (magnitude >= 1000.0)
        return QStringLiteral("%1K").arg(value / 1000.0, 0, 'f', 1);
    return QString::number(value, 'f', value == int(value) ? 0 : 1);
}

QString styleColorForState(const QString &state, bool running)
{
    const QString normalized = state.toLower();
    if (running || normalized == QStringLiteral("ready") || normalized == QStringLiteral("online")
        || normalized == QStringLiteral("booting") || normalized == QStringLiteral("degraded"))
        return QString::fromUtf8(Theme::green);
    if (normalized == QStringLiteral("offline") || normalized == QStringLiteral("shutting_down")
        || normalized == QStringLiteral("stopped") || normalized == QStringLiteral("failed"))
        return QString::fromUtf8(Theme::pink);
    return QString::fromUtf8(Theme::amber);
}

bool stateLooksRunning(const QString &state)
{
    const QString normalized = state.toLower();
    return normalized == QStringLiteral("ready")
        || normalized == QStringLiteral("online")
        || normalized == QStringLiteral("booting")
        || normalized == QStringLiteral("degraded")
        || normalized == QStringLiteral("running")
        || normalized == QStringLiteral("active")
        || normalized == QStringLiteral("start")
        || normalized == QStringLiteral("starting");
}

} // namespace

class DraggableIconButton : public QToolButton {
public:
    explicit DraggableIconButton(QString id, QWidget *parent = nullptr)
        : QToolButton(parent), id_(std::move(id))
    {
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            dragStartGlobal_ = event->globalPosition().toPoint();
            dragStartPosition_ = pos();
            dragged_ = false;
        }
        QToolButton::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!(event->buttons() & Qt::LeftButton)) {
            QToolButton::mouseMoveEvent(event);
            return;
        }
        const QPoint delta = event->globalPosition().toPoint() - dragStartGlobal_;
        if (!dragged_ && delta.manhattanLength() < QApplication::startDragDistance()) {
            QToolButton::mouseMoveEvent(event);
            return;
        }
        dragged_ = true;
        const QPoint target = dragStartPosition_ + delta;
        move(qMax(0, target.x()), qMax(0, target.y()));
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (dragged_) {
            dragged_ = false;
            event->accept();
            return;
        }
        QToolButton::mouseReleaseEvent(event);
    }

private:
    QString id_;
    QPoint dragStartGlobal_;
    QPoint dragStartPosition_;
    bool dragged_ = false;
};

class ManualIconCanvas : public QScrollArea {
public:
    explicit ManualIconCanvas(QWidget *parent = nullptr)
        : QScrollArea(parent), canvas_(new QWidget)
    {
        setWidgetResizable(false);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setFrameShape(QFrame::NoFrame);
        canvas_->setObjectName(QStringLiteral("ManualIconCanvasPage"));
        canvas_->resize(1800, 1200);
        setWidget(canvas_);
    }

    QToolButton *addIcon(const QString &id,
                         const QString &text,
                         const QIcon &icon,
                         const QString &tooltip,
                         const QSize &iconSize,
                         const QSize &buttonSize,
                         const std::function<void(const QString &)> &activated)
    {
        if (icons_.contains(id))
            return icons_.value(id);
        auto *button = new DraggableIconButton(id, canvas_);
        button->setObjectName(QStringLiteral("ManualIconButton"));
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setText(text);
        button->setToolTip(tooltip);
        button->setIcon(icon);
        button->setIconSize(iconSize);
        button->setAutoRaise(true);
        button->setMinimumSize(buttonSize);
        button->setMaximumSize(buttonSize);
        button->resize(buttonSize);
        QObject::connect(button, &QToolButton::clicked, button, [activated, id]() {
            if (activated)
                activated(id);
        });
        button->show();
        icons_.insert(id, button);
        order_ << id;
        return button;
    }

    void removeIcon(const QString &id)
    {
        QToolButton *button = icons_.take(id);
        order_.removeAll(id);
        if (button)
            button->deleteLater();
    }

    bool renameIcon(const QString &oldId, const QString &newId, const QString &newText)
    {
        if (!icons_.contains(oldId) || oldId == newId || icons_.contains(newId))
            return false;
        QToolButton *button = icons_.take(oldId);
        button->setText(newText);
        icons_.insert(newId, button);
        for (QString &entry : order_) {
            if (entry == oldId)
                entry = newId;
        }
        return true;
    }

    bool hasIcon(const QString &id) const
    {
        return icons_.contains(id);
    }

    QToolButton *icon(const QString &id) const
    {
        return icons_.value(id, nullptr);
    }

    int count() const
    {
        return order_.size();
    }

    QString idAt(int index) const
    {
        return index >= 0 && index < order_.size() ? order_.at(index) : QString();
    }

    bool moveOrder(const QString &id, int targetIndex)
    {
        if (!icons_.contains(id) || targetIndex < 0 || targetIndex >= order_.size())
            return false;
        order_.removeAll(id);
        order_.insert(qBound(0, targetIndex, order_.size()), id);
        return true;
    }

    void placeIcon(const QString &id, const QPoint &position)
    {
        QToolButton *button = icons_.value(id, nullptr);
        if (!button)
            return;
        button->move(qMax(0, position.x()), qMax(0, position.y()));
        button->show();
        const QSize required(
            qMax(canvas_->width(), button->geometry().right() + 80),
            qMax(canvas_->height(), button->geometry().bottom() + 80));
        if (required != canvas_->size())
            canvas_->resize(required);
    }

    QPoint iconPosition(const QString &id) const
    {
        const QToolButton *button = icons_.value(id, nullptr);
        return button ? button->pos() : QPoint(-1, -1);
    }

    bool manualPlacementEnabled() const
    {
        return true;
    }

private:
    QWidget *canvas_ = nullptr;
    QHash<QString, QToolButton *> icons_;
    QStringList order_;
};

namespace {

QJsonObject objectAtPath(const QJsonObject &root, std::initializer_list<const char *> path)
{
    QJsonObject current = root;
    for (const char *key : path)
        current = current.value(QString::fromLatin1(key)).toObject();
    return current;
}

QString healthTileStatus(const QJsonDocument &document)
{
    const QJsonObject root = document.object();
    const QString overall = root.value(QStringLiteral("overall")).toString(QStringLiteral("unknown")).toUpper();
    int warnings = 0;
    int failures = 0;
    for (const QJsonValue &value : root.value(QStringLiteral("checks")).toArray()) {
        const QString status = value.toObject().value(QStringLiteral("status")).toString().toLower();
        if (status == QStringLiteral("warn") || status == QStringLiteral("warning"))
            ++warnings;
        else if (status == QStringLiteral("fail") || status == QStringLiteral("error"))
            ++failures;
    }
    return QStringLiteral("%1 %2f %3w").arg(overall).arg(failures).arg(warnings);
}

QString healthTileSeverity(const QJsonDocument &document)
{
    return document.object().value(QStringLiteral("overall")).toString(QStringLiteral("unknown")).toLower();
}

QString expressionTileStatus(const QJsonDocument &document)
{
    const QJsonObject root = document.object();
    const EmotionExpression mapped = mapEmotionExpression(
        root.value(QStringLiteral("primary_emotion")).toString(),
        root.value(QStringLiteral("somatic_tag")).toString());
    return QStringLiteral("%1 / %2")
        .arg(mapped.expression,
             root.value(QStringLiteral("somatic_tag")).toString(QStringLiteral("neutral")).left(16));
}

QString expressionTileSeverity(const QJsonDocument &document)
{
    const QString expression = mapEmotionExpression(
        document.object().value(QStringLiteral("primary_emotion")).toString(),
        document.object().value(QStringLiteral("somatic_tag")).toString()).expression;
    if (expression == QStringLiteral("anxious") ||
        expression == QStringLiteral("concerned") ||
        expression == QStringLiteral("annoyed") ||
        expression == QStringLiteral("melancholy"))
        return QStringLiteral("warn");
    return QStringLiteral("live");
}

} // namespace

ProgramManagerWindow::ProgramManagerWindow(ApiClient *client, WindowManager *windows, QWidget *parent)
    : QMainWindow(parent), client_(client), windows_(windows)
{
    setWindowTitle(QStringLiteral("OpenCAS Manager"));
    resize(1040, 720);
    buildMenus();
    buildUi();
    updateStatus();
    connect(client_, &ApiClient::baseUrlChanged, this, &ProgramManagerWindow::updateStatus);
    auto *tileTimer = new QTimer(this);
    tileTimer->setInterval(60000);
    connect(tileTimer, &QTimer::timeout, this, &ProgramManagerWindow::refreshLiveTiles);
    connect(tileTimer, &QTimer::timeout, this, &ProgramManagerWindow::refreshServiceState);
    tileTimer->start();
    QTimer::singleShot(1500, this, &ProgramManagerWindow::refreshServiceState);
    QTimer::singleShot(5000, this, &ProgramManagerWindow::refreshLiveTiles);
}

int ProgramManagerWindow::launcherCount() const
{
    return launcherItems_.size();
}

int ProgramManagerWindow::groupCountForTest() const
{
    return groups_.size();
}

bool ProgramManagerWindow::hasLauncher(const QString &appId) const
{
    return launcherItems_.contains(appId);
}

bool ProgramManagerWindow::hasGroupNavigatorForTest() const
{
    return groupNav_ && groupStack_ && groupNav_->count() == groupStack_->count() && groupNav_->count() > 0;
}

bool ProgramManagerWindow::launcherHasIconForTest(const QString &appId) const
{
    const QToolButton *button = launcherItems_.value(appId, nullptr);
    return button && !button->icon().isNull();
}

QString ProgramManagerWindow::launcherTextForTest(const QString &appId) const
{
    const QToolButton *button = launcherItems_.value(appId, nullptr);
    return button ? button->text() : QString();
}

void ProgramManagerWindow::applyTileStatusForTest(const QString &appId, const QString &status, const QString &severity)
{
    const SuiteAppSpec *spec = findSuiteApp(appId);
    QToolButton *button = launcherItems_.value(appId, nullptr);
    if (!spec || !button)
        return;
    button->setText(baseLauncherText(*spec, status));
    button->setIcon(makeTileIcon(appId, severity));
}

void ProgramManagerWindow::applyHealthTileForTest(const QJsonDocument &document)
{
    applyTileStatusForTest(QStringLiteral("health"), healthTileStatus(document), healthTileSeverity(document));
}

FloatingWindow *ProgramManagerWindow::openAppForTest(const QString &appId)
{
    if (!windows_)
        return nullptr;
    return windows_->openApp(appId);
}

bool ProgramManagerWindow::hasProgramManagerMenuForTest() const
{
    const QStringList required = {
        QStringLiteral("File"),
        QStringLiteral("Programs"),
        QStringLiteral("Windows"),
        QStringLiteral("View"),
        QStringLiteral("Help"),
    };
    QStringList present;
    for (const QAction *action : menuBar()->actions()) {
        if (action)
            present << action->text().remove(QLatin1Char('&'));
    }
    for (const QString &label : required) {
        if (!present.contains(label))
            return false;
    }
    return true;
}

bool ProgramManagerWindow::hasWindowCommandForTest(const QString &label) const
{
    for (const QAction *menuAction : menuBar()->actions()) {
        if (!menuAction || menuAction->text().remove(QLatin1Char('&')) != QStringLiteral("Windows") || !menuAction->menu())
            continue;
        for (const QAction *action : menuAction->menu()->actions()) {
            if (action && action->text().remove(QLatin1Char('&')) == label)
                return true;
        }
    }
    return false;
}

bool ProgramManagerWindow::hasProgramCommandForTest(const QString &label) const
{
    if (!programsMenu_)
        return false;
    for (const QAction *action : programsMenu_->actions()) {
        if (action && action->text().remove(QLatin1Char('&')) == label)
            return true;
    }
    return false;
}

bool ProgramManagerWindow::classicShellEnabledForTest() const
{
    return centralWidget() && centralWidget()->objectName() == QStringLiteral("ProgramManagerShell");
}

bool ProgramManagerWindow::usesProjectThemeForTest() const
{
    return centralWidget() && centralWidget()->styleSheet().trimmed().isEmpty();
}

bool ProgramManagerWindow::hasHeaderBannerForTest() const
{
    return centralWidget() && centralWidget()->findChild<QLabel *>(QStringLiteral("ProgramManagerHeaderTitle"));
}

bool ProgramManagerWindow::hasProgramGroupWindowsForTest() const
{
    return programWorkspace_ && !groupWindows_.isEmpty();
}

int ProgramManagerWindow::programGroupWindowCountForTest() const
{
    return groupWindows_.size();
}

bool ProgramManagerWindow::hasProgramGroupDesktopIconsForTest() const
{
    return programWorkspace_ && desktopGroups_ && desktopGroups_->count() == groups_.size() && !groupItems_.isEmpty();
}

bool ProgramManagerWindow::workspacePansForTest() const
{
    return desktopGroups_
        && desktopGroups_->horizontalScrollBarPolicy() != Qt::ScrollBarAlwaysOff
        && desktopGroups_->verticalScrollBarPolicy() != Qt::ScrollBarAlwaysOff;
}

int ProgramManagerWindow::openProgramGroupWindowCountForTest() const
{
    int count = 0;
    for (QMdiSubWindow *window : groupWindows_) {
        if (window && !window->isHidden())
            ++count;
    }
    return count;
}

bool ProgramManagerWindow::openProgramGroupForTest(const QString &group)
{
    if (!groupItems_.contains(group))
        return false;
    openProgramGroup(group);
    return programGroupWindowOpenForTest(group);
}

bool ProgramManagerWindow::programGroupWindowOpenForTest(const QString &group) const
{
    QMdiSubWindow *window = groupWindows_.value(group, nullptr);
    return window && !window->isHidden();
}

bool ProgramManagerWindow::usesNestedChildWindowsForTest() const
{
    return programWorkspace_ && groupWindows_.size() == groups_.size();
}

bool ProgramManagerWindow::triggerWindowCommandForTest(const QString &label)
{
    QAction *action = windowMenuActions_.value(label, nullptr);
    if (!action)
        return false;
    action->trigger();
    return true;
}

QString ProgramManagerWindow::lastProgramGroupArrangementForTest() const
{
    return lastProgramGroupArrangement_;
}

bool ProgramManagerWindow::closeProgramGroupForTest(const QString &group)
{
    QMdiSubWindow *window = groupWindows_.value(group, nullptr);
    if (!window)
        return false;
    window->close();
    return true;
}

bool ProgramManagerWindow::groupIconStillVisibleForTest(const QString &group) const
{
    const QToolButton *icon = groupItems_.value(group, nullptr);
    return desktopGroups_ && icon && !icon->isHidden();
}

bool ProgramManagerWindow::launcherUsesIconLabelStyleForTest(const QString &appId) const
{
    const QToolButton *button = launcherItems_.value(appId, nullptr);
    if (!button)
        return false;
    return button->toolButtonStyle() == Qt::ToolButtonTextUnderIcon
        && button->autoRaise()
        && button->iconSize().width() <= 48
        && button->iconSize().height() <= 48
        && button->minimumWidth() <= 124
        && !button->text().contains(QLatin1Char('\n'));
}

bool ProgramManagerWindow::groupIconsRearrangeableForTest() const
{
    return desktopGroups_ && desktopGroups_->manualPlacementEnabled();
}

bool ProgramManagerWindow::programIconsRearrangeableForTest(const QString &group) const
{
    const ManualIconCanvas *view = groupIconViews_.value(group, nullptr);
    return view && view->manualPlacementEnabled();
}

bool ProgramManagerWindow::groupIconsManualPlacementForTest() const
{
    return desktopGroups_
        && desktopGroups_->manualPlacementEnabled();
}

bool ProgramManagerWindow::programIconsManualPlacementForTest(const QString &group) const
{
    const ManualIconCanvas *view = groupIconViews_.value(group, nullptr);
    return view && view->manualPlacementEnabled();
}

bool ProgramManagerWindow::programGroupHasScrollBarsForTest(const QString &group) const
{
    const ManualIconCanvas *view = groupIconViews_.value(group, nullptr);
    return view
        && view->horizontalScrollBarPolicy() != Qt::ScrollBarAlwaysOff
        && view->verticalScrollBarPolicy() != Qt::ScrollBarAlwaysOff;
}

QString ProgramManagerWindow::groupAtForTest(int index) const
{
    if (!desktopGroups_ || index < 0 || index >= desktopGroups_->count())
        return QString();
    return desktopGroups_->idAt(index);
}

bool ProgramManagerWindow::moveProgramGroupIconForTest(const QString &group, int targetIndex)
{
    if (!desktopGroups_ || !groupItems_.contains(group) || targetIndex < 0 || targetIndex >= desktopGroups_->count())
        return false;
    if (!desktopGroups_->moveOrder(group, targetIndex))
        return false;
    groups_.removeAll(group);
    groups_.insert(qBound(0, targetIndex, groups_.size()), group);
    return true;
}

bool ProgramManagerWindow::placeGroupIconForTest(const QString &group, const QPoint &position)
{
    if (!desktopGroups_ || !groupItems_.contains(group))
        return false;
    desktopGroups_->placeIcon(group, position);
    return true;
}

QPoint ProgramManagerWindow::groupIconPositionForTest(const QString &group) const
{
    return desktopGroups_ ? desktopGroups_->iconPosition(group) : QPoint(-1, -1);
}

bool ProgramManagerWindow::createProgramGroupForTest(const QString &group)
{
    const QString trimmed = group.trimmed();
    if (trimmed.isEmpty() || groups_.contains(trimmed) || !desktopGroups_ || !programWorkspace_)
        return false;

    groups_ << trimmed;
    QToolButton *item = buildProgramGroupIcon(trimmed);
    groupItems_.insert(trimmed, item);
    positionGroupIcon(trimmed, groups_.size() - 1);
    addProgramGroupWindow(trimmed, groups_.size() - 1);
    addWindowMenuGroupAction(trimmed);
    resizeDesktopIconView();
    return true;
}

bool ProgramManagerWindow::hasProgramGroupForTest(const QString &group) const
{
    return groups_.contains(group) && groupItems_.contains(group) && groupWindows_.contains(group);
}

bool ProgramManagerWindow::renameProgramGroupForTest(const QString &oldGroup, const QString &newGroup)
{
    const QString trimmed = newGroup.trimmed();
    if (oldGroup == trimmed || trimmed.isEmpty() || !groups_.contains(oldGroup) || groups_.contains(trimmed))
        return false;

    const int index = groups_.indexOf(oldGroup);
    groups_[index] = trimmed;

    if (QToolButton *item = groupItems_.take(oldGroup)) {
        item->setText(trimmed);
        groupItems_.insert(trimmed, item);
    }
    if (desktopGroups_)
        desktopGroups_->renameIcon(oldGroup, trimmed, trimmed);
    if (ManualIconCanvas *view = groupIconViews_.take(oldGroup))
        groupIconViews_.insert(trimmed, view);
    if (QMdiSubWindow *window = groupWindows_.take(oldGroup)) {
        window->setWindowTitle(trimmed);
        groupWindows_.insert(trimmed, window);
    }
    for (auto it = appGroupById_.begin(); it != appGroupById_.end(); ++it) {
        if (it.value() == oldGroup)
            it.value() = trimmed;
    }
    if (QAction *action = windowMenuActions_.take(oldGroup)) {
        action->setText(trimmed);
        disconnect(action, nullptr, this, nullptr);
        connect(action, &QAction::triggered, this, [this, trimmed]() {
            openProgramGroup(trimmed);
        });
        windowMenuActions_.insert(trimmed, action);
    }
    return true;
}

bool ProgramManagerWindow::moveProgramToGroupForTest(const QString &appId, const QString &targetGroup)
{
    QToolButton *item = launcherItems_.value(appId, nullptr);
    ManualIconCanvas *target = groupIconViews_.value(targetGroup, nullptr);
    ManualIconCanvas *source = groupIconViews_.value(appGroupById_.value(appId), nullptr);
    if (!item || !target || !source)
        return false;
    const QString text = item->text();
    const QIcon icon = item->icon();
    const QString tooltip = item->toolTip();
    source->removeIcon(appId);
    QToolButton *replacement = target->addIcon(
        appId,
        text,
        icon,
        tooltip,
        QSize(44, 44),
        QSize(112, 82),
        [this](const QString &id) {
            if (windows_)
                windows_->openApp(id);
        });
    launcherItems_.insert(appId, replacement);
    appGroupById_.insert(appId, targetGroup);
    positionProgramIcon(targetGroup, appId, target->count() - 1);
    return true;
}

QString ProgramManagerWindow::programGroupForTest(const QString &appId) const
{
    return appGroupById_.value(appId);
}

bool ProgramManagerWindow::moveProgramIconForTest(const QString &group, const QString &appId, int targetIndex)
{
    ManualIconCanvas *view = groupIconViews_.value(group, nullptr);
    QToolButton *item = launcherItems_.value(appId, nullptr);
    if (!view || !item || targetIndex < 0 || targetIndex >= view->count())
        return false;
    if (!view->moveOrder(appId, targetIndex))
        return false;
    positionProgramIcon(group, appId, targetIndex);
    return true;
}

bool ProgramManagerWindow::placeProgramIconForTest(const QString &group, const QString &appId, const QPoint &position)
{
    ManualIconCanvas *view = groupIconViews_.value(group, nullptr);
    if (!view || !view->hasIcon(appId))
        return false;
    view->placeIcon(appId, position);
    return true;
}

QPoint ProgramManagerWindow::programIconPositionForTest(const QString &group, const QString &appId) const
{
    const ManualIconCanvas *view = groupIconViews_.value(group, nullptr);
    return view ? view->iconPosition(appId) : QPoint(-1, -1);
}

QString ProgramManagerWindow::programAtForTest(const QString &group, int index) const
{
    const ManualIconCanvas *view = groupIconViews_.value(group, nullptr);
    if (!view || index < 0 || index >= view->count())
        return QString();
    return view->idAt(index);
}

void ProgramManagerWindow::addWindowMenuGroupAction(const QString &group)
{
    if (!windowsMenu_ || group.trimmed().isEmpty() || windowMenuActions_.contains(group))
        return;
    QAction *groupAction = windowsMenu_->addAction(group);
    windowMenuActions_.insert(group, groupAction);
    connect(groupAction, &QAction::triggered, this, [this, group]() {
        openProgramGroup(group);
    });
}

void ProgramManagerWindow::configureManualIconView(ManualIconCanvas *view, const QSize &iconSize)
{
    if (!view)
        return;
    Q_UNUSED(iconSize);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
}

void ProgramManagerWindow::positionGroupIcon(const QString &group, int index)
{
    if (!desktopGroups_)
        return;
    QToolButton *item = groupItems_.value(group, nullptr);
    if (!item)
        return;
    const int column = index % 6;
    const int row = index / 6;
    desktopGroups_->placeIcon(group, QPoint(18 + column * 132, 18 + row * 102));
}

void ProgramManagerWindow::positionProgramIcon(const QString &group, const QString &appId, int index)
{
    ManualIconCanvas *view = groupIconViews_.value(group, nullptr);
    QToolButton *item = launcherItems_.value(appId, nullptr);
    if (!view || !item)
        return;
    const int column = index % 3;
    const int row = index / 3;
    view->placeIcon(appId, QPoint(14 + column * 124, 14 + row * 96));
}

void ProgramManagerWindow::buildMenus()
{
    auto *fileMenu = menuBar()->addMenu(QStringLiteral("&File"));
    auto *connectAction = fileMenu->addAction(QStringLiteral("&Connect"));
    connect(connectAction, &QAction::triggered, this, &ProgramManagerWindow::applyBaseUrl);
    auto *openPrimaryAction = fileMenu->addAction(QStringLiteral("Open &Primary"));
    connect(openPrimaryAction, &QAction::triggered, this, &ProgramManagerWindow::openAllPrimary);
    fileMenu->addSeparator();
    auto *quitAction = fileMenu->addAction(QStringLiteral("E&xit"));
    connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);

    programsMenu_ = menuBar()->addMenu(QStringLiteral("&Programs"));
    auto *openPrimaryProgramsAction = programsMenu_->addAction(QStringLiteral("Open Primary"));
    connect(openPrimaryProgramsAction, &QAction::triggered, this, &ProgramManagerWindow::openAllPrimary);
    auto *newGroupAction = programsMenu_->addAction(QStringLiteral("New Group..."));
    programMenuActions_.insert(QStringLiteral("New Group..."), newGroupAction);
    connect(newGroupAction, &QAction::triggered, this, &ProgramManagerWindow::promptCreateProgramGroup);
    auto *renameGroupAction = programsMenu_->addAction(QStringLiteral("Rename Group..."));
    programMenuActions_.insert(QStringLiteral("Rename Group..."), renameGroupAction);
    connect(renameGroupAction, &QAction::triggered, this, &ProgramManagerWindow::promptRenameProgramGroup);
    auto *moveProgramAction = programsMenu_->addAction(QStringLiteral("Move Program To Group..."));
    programMenuActions_.insert(QStringLiteral("Move Program To Group..."), moveProgramAction);
    connect(moveProgramAction, &QAction::triggered, this, &ProgramManagerWindow::promptMoveProgramToGroup);
    programsMenu_->addSeparator();
    for (const SuiteAppSpec &spec : suiteManifest()) {
        QAction *action = programsMenu_->addAction(spec.title);
        connect(action, &QAction::triggered, this, [this, id = spec.id]() {
            if (windows_)
                windows_->openApp(id);
        });
    }

    windowsMenu_ = menuBar()->addMenu(QStringLiteral("&Windows"));
    auto *cascadeAction = windowsMenu_->addAction(QStringLiteral("&Cascade"));
    windowMenuActions_.insert(QStringLiteral("Cascade"), cascadeAction);
    connect(cascadeAction, &QAction::triggered, this, &ProgramManagerWindow::cascadeProgramGroups);
    auto *tileHorizontalAction = windowsMenu_->addAction(QStringLiteral("Tile Horizontally"));
    windowMenuActions_.insert(QStringLiteral("Tile Horizontally"), tileHorizontalAction);
    connect(tileHorizontalAction, &QAction::triggered, this, &ProgramManagerWindow::tileProgramGroupsHorizontally);
    auto *tileVerticalAction = windowsMenu_->addAction(QStringLiteral("Tile Vertically"));
    windowMenuActions_.insert(QStringLiteral("Tile Vertically"), tileVerticalAction);
    connect(tileVerticalAction, &QAction::triggered, this, &ProgramManagerWindow::tileProgramGroupsVertically);
    auto *restoreAction = windowsMenu_->addAction(QStringLiteral("Restore All"));
    windowMenuActions_.insert(QStringLiteral("Restore All"), restoreAction);
    connect(restoreAction, &QAction::triggered, this, &ProgramManagerWindow::restoreProgramGroups);
    windowsMenu_->addSeparator();
    auto *closeAction = windowsMenu_->addAction(QStringLiteral("Close All"));
    windowMenuActions_.insert(QStringLiteral("Close All"), closeAction);
    connect(closeAction, &QAction::triggered, this, &ProgramManagerWindow::closeProgramGroups);

    windowsMenu_->addSeparator();
    QStringList menuGroups;
    for (const SuiteAppSpec &spec : suiteManifest()) {
        if (!menuGroups.contains(spec.group))
            menuGroups << spec.group;
    }
    for (const QString &group : menuGroups)
        addWindowMenuGroupAction(group);

    auto *viewMenu = menuBar()->addMenu(QStringLiteral("&View"));
    auto *refreshTilesAction = viewMenu->addAction(QStringLiteral("Refresh Status"));
    connect(refreshTilesAction, &QAction::triggered, this, &ProgramManagerWindow::refreshLiveTiles);
    auto *refreshServiceAction = viewMenu->addAction(QStringLiteral("Refresh Service State"));
    connect(refreshServiceAction, &QAction::triggered, this, &ProgramManagerWindow::refreshServiceState);

    auto *helpMenu = menuBar()->addMenu(QStringLiteral("&Help"));
    auto *aboutAction = helpMenu->addAction(QStringLiteral("About OpenCAS Manager"));
    connect(aboutAction, &QAction::triggered, this, [this]() {
        statusBar()->showMessage(QStringLiteral("OpenCAS Manager: native Qt control surface for local OpenCAS."), 6000);
    });
}

void ProgramManagerWindow::buildUi()
{
    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("ProgramManagerShell"));
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(14, 14, 14, 14);
    root->setSpacing(8);

    auto *connectionFrame = new QFrame(central);
    connectionFrame->setObjectName(QStringLiteral("ConnectionStrip"));
    auto *connection = new QHBoxLayout(connectionFrame);
    connection->setContentsMargins(8, 8, 8, 8);
    auto *baseLabel = new QLabel(QStringLiteral("Base URL"), connectionFrame);
    baseUrl_ = new QLineEdit(client_ ? client_->baseUrl().toString() : QStringLiteral("http://127.0.0.1:8080"), connectionFrame);
    auto *apply = new QPushButton(QStringLiteral("Connect"), connectionFrame);
    auto *openPrimary = new QPushButton(QStringLiteral("Open Primary"), connectionFrame);
    auto *cascade = new QPushButton(QStringLiteral("Cascade"), connectionFrame);
    auto *closeAll = new QPushButton(QStringLiteral("Close All"), connectionFrame);
    serviceStatusLabel_ = new QLabel(QStringLiteral("Service: Unknown"), connectionFrame);
    serviceStatusLabel_->setObjectName(QStringLiteral("MutedLabel"));
    serviceStatusLabel_->setToolTip(QStringLiteral("Local service state (requires local target)."));
    serviceToggleButton_ = new QPushButton(QStringLiteral("Start Service"), connectionFrame);
    serviceToggleButton_->setEnabled(false);
    serviceToggleButton_->setToolTip(QStringLiteral("Start the local OpenCAS service"));
    serviceStopButton_ = new QPushButton(QStringLiteral("Stop Service"), connectionFrame);
    serviceStopButton_->setEnabled(false);
    serviceStopButton_->setToolTip(QStringLiteral("Stop the local OpenCAS service"));
    connect(apply, &QPushButton::clicked, this, &ProgramManagerWindow::applyBaseUrl);
    connect(openPrimary, &QPushButton::clicked, this, &ProgramManagerWindow::openAllPrimary);
    connect(cascade, &QPushButton::clicked, this, &ProgramManagerWindow::cascadeProgramGroups);
    connect(closeAll, &QPushButton::clicked, this, &ProgramManagerWindow::closeProgramGroups);
    connect(serviceToggleButton_, &QPushButton::clicked, this, &ProgramManagerWindow::startService);
    connect(serviceStopButton_, &QPushButton::clicked, this, &ProgramManagerWindow::stopService);
    connection->addWidget(baseLabel);
    connection->addWidget(baseUrl_, 1);
    connection->addWidget(apply);
    connection->addWidget(openPrimary);
    connection->addWidget(cascade);
    connection->addWidget(closeAll);
    connection->addSpacing(12);
    connection->addWidget(serviceStatusLabel_);
    connection->addWidget(serviceToggleButton_);
    connection->addWidget(serviceStopButton_);
    root->addWidget(connectionFrame);

    groups_.clear();
    groupWindows_.clear();
    groupItems_.clear();
    groupIconViews_.clear();
    launcherItems_.clear();
    appGroupById_.clear();
    for (const SuiteAppSpec &spec : suiteManifest()) {
        if (!groups_.contains(spec.group))
            groups_ << spec.group;
    }

    programWorkspace_ = new QMdiArea(central);
    programWorkspace_->setObjectName(QStringLiteral("ProgramManagerWorkspace"));
    programWorkspace_->setViewMode(QMdiArea::SubWindowView);
    programWorkspace_->setOption(QMdiArea::DontMaximizeSubWindowOnActivation, true);
    programWorkspace_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    programWorkspace_->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    programWorkspace_->setMinimumSize(780, 420);
    programWorkspace_->viewport()->setObjectName(QStringLiteral("ProgramManagerWorkspacePage"));

    desktopGroups_ = new ManualIconCanvas(programWorkspace_->viewport());
    desktopGroups_->setObjectName(QStringLiteral("ProgramGroupDesktop"));
    configureManualIconView(desktopGroups_, QSize(44, 44));
    desktopGroups_->setFrameShape(QFrame::NoFrame);

    int groupIndex = 0;
    for (const QString &group : groups_) {
        QToolButton *groupItem = buildProgramGroupIcon(group);
        groupItems_.insert(group, groupItem);
        positionGroupIcon(group, groupIndex);
        addProgramGroupWindow(group, groupIndex);
        ++groupIndex;
    }
    resizeDesktopIconView();
    desktopGroups_->lower();
    root->addWidget(programWorkspace_, 1);

    setCentralWidget(central);
    statusBar()->showMessage(QStringLiteral("Ready"));
}

QToolButton *ProgramManagerWindow::buildProgramGroupIcon(const QString &group)
{
    QString representativeId;
    int appCount = 0;
    for (const SuiteAppSpec &spec : suiteManifest()) {
        const QString assignedGroup = appGroupById_.value(spec.id, spec.group);
        if (assignedGroup != group)
            continue;
        ++appCount;
        if (representativeId.isEmpty())
            representativeId = spec.id;
    }

    return desktopGroups_->addIcon(
        group,
        group,
        makeTileIcon(representativeId),
        QStringLiteral("%1 programs").arg(appCount),
        QSize(44, 44),
        QSize(112, 76),
        [this](const QString &id) {
            openProgramGroup(id);
        });
}

QToolButton *ProgramManagerWindow::buildProgramItem(const SuiteAppSpec &spec)
{
    ManualIconCanvas *view = groupIconViews_.value(spec.group, nullptr);
    if (!view)
        return nullptr;
    return view->addIcon(
        spec.id,
        baseLauncherText(spec),
        makeTileIcon(spec.id),
        spec.summary,
        QSize(44, 44),
        QSize(112, 82),
        [this](const QString &id) {
            if (windows_)
                windows_->openApp(id);
        });
}

QFrame *ProgramManagerWindow::buildProgramGroupWindow(const QString &group, QWidget *parent)
{
    auto *frame = new QFrame(parent);
    frame->setObjectName(QStringLiteral("ProgramGroupWindow"));
    frame->setFrameShape(QFrame::StyledPanel);
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *view = new ManualIconCanvas(frame);
    view->setObjectName(QStringLiteral("ProgramItemIconView"));
    configureManualIconView(view, QSize(44, 44));

    groupIconViews_.insert(group, view);
    int index = 0;
    for (const SuiteAppSpec &spec : suiteManifest()) {
        if (spec.group != group)
            continue;
        QToolButton *item = buildProgramItem(spec);
        if (!item)
            continue;
        launcherItems_.insert(spec.id, item);
        appGroupById_.insert(spec.id, group);
        positionProgramIcon(group, spec.id, index);
        ++index;
    }
    layout->addWidget(view, 1);
    return frame;
}

QMdiSubWindow *ProgramManagerWindow::addProgramGroupWindow(const QString &group, int groupIndex)
{
    QFrame *groupContent = buildProgramGroupWindow(group, programWorkspace_);
    auto *groupWindow = programWorkspace_->addSubWindow(
        groupContent,
        Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
            Qt::WindowMinimizeButtonHint | Qt::WindowCloseButtonHint);
    groupWindow->setObjectName(QStringLiteral("ProgramGroupChildWindow"));
    groupWindow->setWindowTitle(group);
    groupWindow->setAttribute(Qt::WA_DeleteOnClose, false);
    groupWindow->setGeometry(28 + (groupIndex % 3) * 34,
                             126 + (groupIndex % 4) * 34,
                             340,
                             250);
    groupWindow->hide();
    groupWindows_.insert(group, groupWindow);
    return groupWindow;
}

void ProgramManagerWindow::resizeDesktopIconView()
{
    if (!desktopGroups_ || !programWorkspace_)
        return;
    const QRect viewport = programWorkspace_->viewport()->rect();
    const int width = qMax(1100, viewport.width());
    const int height = qMax(740, viewport.height());
    desktopGroups_->setGeometry(0, 0, width, height);
    desktopGroups_->lower();
}

void ProgramManagerWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    resizeDesktopIconView();
}

void ProgramManagerWindow::promptCreateProgramGroup()
{
    bool ok = false;
    const QString name = QInputDialog::getText(
        this,
        QStringLiteral("New Group"),
        QStringLiteral("Group name"),
        QLineEdit::Normal,
        QString(),
        &ok);
    if (ok && createProgramGroupForTest(name))
        statusBar()->showMessage(QStringLiteral("Created group: %1").arg(name.trimmed()), 5000);
}

void ProgramManagerWindow::promptRenameProgramGroup()
{
    if (groups_.isEmpty())
        return;
    bool ok = false;
    const QString current = QInputDialog::getItem(
        this,
        QStringLiteral("Rename Group"),
        QStringLiteral("Group"),
        groups_,
        0,
        false,
        &ok);
    if (!ok || current.isEmpty())
        return;
    const QString replacement = QInputDialog::getText(
        this,
        QStringLiteral("Rename Group"),
        QStringLiteral("New name"),
        QLineEdit::Normal,
        current,
        &ok);
    if (ok && renameProgramGroupForTest(current, replacement))
        statusBar()->showMessage(QStringLiteral("Renamed group: %1").arg(replacement.trimmed()), 5000);
}

void ProgramManagerWindow::promptMoveProgramToGroup()
{
    if (groups_.isEmpty())
        return;
    QStringList appLabels;
    QHash<QString, QString> labelToId;
    for (const SuiteAppSpec &spec : suiteManifest()) {
        const QString label = QStringLiteral("%1 (%2)").arg(spec.title, spec.id);
        appLabels << label;
        labelToId.insert(label, spec.id);
    }
    bool ok = false;
    const QString appLabel = QInputDialog::getItem(
        this,
        QStringLiteral("Move Program To Group"),
        QStringLiteral("Program"),
        appLabels,
        0,
        false,
        &ok);
    if (!ok || !labelToId.contains(appLabel))
        return;
    const QString targetGroup = QInputDialog::getItem(
        this,
        QStringLiteral("Move Program To Group"),
        QStringLiteral("Target group"),
        groups_,
        0,
        false,
        &ok);
    if (ok && moveProgramToGroupForTest(labelToId.value(appLabel), targetGroup))
        statusBar()->showMessage(QStringLiteral("Moved %1 to %2").arg(appLabel, targetGroup), 5000);
}

void ProgramManagerWindow::openProgramGroup(const QString &group)
{
    QMdiSubWindow *window = groupWindows_.value(group, nullptr);
    if (!window)
        return;
    window->showNormal();
    window->raise();
    if (programWorkspace_)
        programWorkspace_->setActiveSubWindow(window);
}

void ProgramManagerWindow::cascadeProgramGroups()
{
    lastProgramGroupArrangement_ = QStringLiteral("Cascade");
    if (!programWorkspace_)
        return;

    int offset = 0;
    for (QMdiSubWindow *window : groupWindows_) {
        if (!window || window->isHidden())
            continue;
        window->setGeometry(24 + offset, 104 + offset, 340, 260);
        window->showNormal();
        window->raise();
        offset = (offset + 28) % 196;
    }
}

void ProgramManagerWindow::tileProgramGroupsHorizontally()
{
    lastProgramGroupArrangement_ = QStringLiteral("Tile Horizontally");
    if (!programWorkspace_)
        return;

    QList<QMdiSubWindow *> open;
    for (QMdiSubWindow *window : groupWindows_) {
        if (window && !window->isHidden())
            open << window;
    }
    if (open.isEmpty())
        return;

    const QRect area = programWorkspace_->viewport()->rect();
    const int height = qMax(160, area.height() / open.size());
    for (int i = 0; i < open.size(); ++i) {
        QMdiSubWindow *window = open.at(i);
        const int top = i * height;
        const int bottom = (i == open.size() - 1) ? area.bottom() : qMin(area.bottom(), top + height - 1);
        window->setGeometry(0, top, area.width(), qMax(160, bottom - top + 1));
        window->showNormal();
        window->raise();
    }
}

void ProgramManagerWindow::tileProgramGroupsVertically()
{
    lastProgramGroupArrangement_ = QStringLiteral("Tile Vertically");
    if (!programWorkspace_)
        return;

    QList<QMdiSubWindow *> open;
    for (QMdiSubWindow *window : groupWindows_) {
        if (window && !window->isHidden())
            open << window;
    }
    if (open.isEmpty())
        return;

    const QRect area = programWorkspace_->viewport()->rect();
    const int width = qMax(260, area.width() / open.size());
    for (int i = 0; i < open.size(); ++i) {
        QMdiSubWindow *window = open.at(i);
        const int left = i * width;
        const int right = (i == open.size() - 1) ? area.right() : qMin(area.right(), left + width - 1);
        window->setGeometry(left, 0, qMax(260, right - left + 1), area.height());
        window->showNormal();
        window->raise();
    }
}

void ProgramManagerWindow::restoreProgramGroups()
{
    lastProgramGroupArrangement_ = QStringLiteral("Restore All");
    int index = 0;
    for (const QString &group : groups_) {
        QMdiSubWindow *window = groupWindows_.value(group, nullptr);
        if (!window)
            continue;
        window->setGeometry(28 + (index % 3) * 34, 126 + (index % 4) * 34, 330, 240);
        window->showNormal();
        ++index;
    }
}

void ProgramManagerWindow::closeProgramGroups()
{
    lastProgramGroupArrangement_ = QStringLiteral("Close All");
    for (QMdiSubWindow *window : groupWindows_) {
        if (window)
            window->close();
    }
}

void ProgramManagerWindow::applyBaseUrl()
{
    if (!client_)
        return;
    client_->setBaseUrl(QUrl(baseUrl_->text().trimmed()));
    QSettings settings;
    settings.setValue(QStringLiteral("baseUrl"), client_->baseUrl().toString());
}

void ProgramManagerWindow::openAllPrimary()
{
    if (!windows_)
        return;
    for (const QString &id : {QStringLiteral("chat"),
                             QStringLiteral("overview"),
                             QStringLiteral("health"),
                             QStringLiteral("operations"),
                             QStringLiteral("cognition-audit"),
                             QStringLiteral("schedule"),
                             QStringLiteral("identity"),
                             QStringLiteral("expression"),
                             QStringLiteral("logs")}) {
        windows_->openApp(id);
    }
}

void ProgramManagerWindow::updateStatus()
{
    if (!client_)
        return;
    statusBar()->showMessage(QStringLiteral("Connected target: %1").arg(client_->baseUrl().toString()));
    if (baseUrl_ && baseUrl_->text() != client_->baseUrl().toString())
        baseUrl_->setText(client_->baseUrl().toString());
    refreshServiceState();
}

bool ProgramManagerWindow::isLocalTarget() const
{
    if (!client_)
        return false;
    const QString host = client_->baseUrl().host().toLower();
    if (host.isEmpty())
        return true;
    return host == QStringLiteral("localhost")
        || host == QStringLiteral("127.0.0.1")
        || host == QStringLiteral("::1")
        || host.endsWith(QStringLiteral(".localhost"));
}

void ProgramManagerWindow::refreshServiceState()
{
    if (!client_ || !serviceStatusLabel_ || !serviceToggleButton_ || !serviceStopButton_)
        return;

    if (!isLocalTarget()) {
        serviceStateLabel_ = QStringLiteral("Remote target");
        renderServiceState(serviceStateLabel_, false);
        return;
    }

    client_->get(QStringLiteral("/api/monitor/runtime"), [this](const ApiResponse &response) {
        QString status = QStringLiteral("unknown");
        bool running = false;
        if (response.ok) {
            const QJsonObject root = response.json.object();
            status = root.value(QStringLiteral("runtime_status")).toString();
            if (status.isEmpty())
                status = root.value(QStringLiteral("status")).toString();
            if (status.isEmpty())
                status = root.value(QStringLiteral("state")).toString();
            if (status.isEmpty())
                status = root.value(QStringLiteral("readiness")).toObject().value(QStringLiteral("state")).toString();
            if (status.isEmpty())
                status = QStringLiteral("unknown");
            running = stateLooksRunning(status);
        }

        if (!running && serviceProcess_ && serviceProcess_->state() == QProcess::Running) {
            running = true;
            if (status.isEmpty() || status == QStringLiteral("unknown")) {
                status = QStringLiteral("starting");
            }
        }
        if (!response.ok && status == QStringLiteral("unknown") && serviceProcess_
            && serviceProcess_->state() == QProcess::NotRunning) {
            status = QStringLiteral("offline");
            running = false;
        }

        renderServiceState(status, running);
    });
}

void ProgramManagerWindow::renderServiceState(const QString &status, bool running)
{
    serviceStateLabel_ = status.trimmed();
    const QString displayState = serviceStateLabel_.isEmpty() ? QStringLiteral("unknown") : serviceStateLabel_;
    serviceStatusLabel_->setText(QStringLiteral("Service: %1").arg(displayState));
    serviceStatusLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(styleColorForState(displayState, running)));
    applyServiceControlState();
}

void ProgramManagerWindow::applyServiceControlState()
{
    if (!client_ || !serviceStatusLabel_ || !serviceToggleButton_ || !serviceStopButton_)
        return;

    const bool local = isLocalTarget();
    const bool managedRunning = serviceProcess_ && serviceProcess_->state() == QProcess::Running;
    const bool running = local && (stateLooksRunning(serviceStateLabel_) || managedRunning);

    serviceToggleButton_->setEnabled(local && !running);
    serviceStopButton_->setEnabled(local && running);
    serviceToggleButton_->setText(QStringLiteral("Start Service"));
    if (!local) {
        serviceToggleButton_->setToolTip(QStringLiteral("Service controls are available only for local targets."));
        serviceStopButton_->setToolTip(QStringLiteral("Service controls are available only for local targets."));
        serviceStatusLabel_->setText(QStringLiteral("Service: Remote target"));
        serviceStatusLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(QStringLiteral("#8ea2b4")));
        return;
    }
    if (running) {
        serviceToggleButton_->setToolTip(QStringLiteral("Restart the local OpenCAS service"));
        serviceStopButton_->setToolTip(QStringLiteral("Stop the local OpenCAS service"));
    } else {
        serviceToggleButton_->setToolTip(QStringLiteral("Start the local OpenCAS service"));
        serviceStopButton_->setToolTip(QStringLiteral("Stop the local OpenCAS service"));
    }
}

QString ProgramManagerWindow::serviceStartCommand() const
{
    QSettings settings;
    return settings.value(QStringLiteral("serviceStartCommand"),
                         QStringLiteral("python -m opencas --with-server")).toString();
}

QString ProgramManagerWindow::serviceStopCommand() const
{
    QSettings settings;
    return settings.value(QStringLiteral("serviceStopCommand"),
                         QStringLiteral("pkill -f \"python -m opencas --with-server\"")).toString();
}

QProcess *ProgramManagerWindow::ensureServiceProcess()
{
    if (serviceProcess_)
        return serviceProcess_;

    serviceProcess_ = new QProcess(this);
    serviceProcess_->setProcessChannelMode(QProcess::MergedChannels);
    QProcess *process = serviceProcess_;
    connect(serviceProcess_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, process](int, QProcess::ExitStatus) {
                if (serviceProcess_ == process) {
                    serviceProcess_->deleteLater();
                    serviceProcess_ = nullptr;
                } else {
                    process->deleteLater();
                }
                refreshServiceState();
            });
    return serviceProcess_;
}

void ProgramManagerWindow::runDetachedStopCommand(const QString &command)
{
    if (command.trimmed().isEmpty())
        return;
    auto *stopProcess = new QProcess(this);
    connect(stopProcess, &QProcess::finished, stopProcess, &QProcess::deleteLater);
    stopProcess->start(QStringLiteral("/bin/sh"), {QStringLiteral("-lc"), command});
}

void ProgramManagerWindow::startService()
{
    if (!client_ || !isLocalTarget() || !serviceToggleButton_ || !serviceStatusLabel_)
        return;
    serviceToggleButton_->setEnabled(false);
    serviceStopButton_->setEnabled(false);

    QProcess *process = ensureServiceProcess();
    if (serviceProcess_ && serviceProcess_->state() == QProcess::Running) {
        serviceStatusLabel_->setText(QStringLiteral("Service: already running"));
        serviceStatusLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(QString::fromUtf8(Theme::green)));
        applyServiceControlState();
        return;
    }

    const QString command = serviceStartCommand().trimmed();
    if (command.isEmpty()) {
        serviceStatusLabel_->setText(QStringLiteral("Service: missing start command"));
        serviceStatusLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(QString::fromUtf8(Theme::pink)));
        applyServiceControlState();
        return;
    }

    process->start(QStringLiteral("/bin/sh"), {QStringLiteral("-lc"), command});
    const bool started = process->waitForStarted(1200);
    if (!started) {
        serviceStatusLabel_->setText(QStringLiteral("Service: failed to start"));
        serviceStatusLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(QString::fromUtf8(Theme::pink)));
    } else {
        serviceStatusLabel_->setText(QStringLiteral("Service: start requested"));
        serviceStatusLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(QString::fromUtf8(Theme::blue)));
        renderServiceState(QStringLiteral("starting"), true);
    }
    applyServiceControlState();
}

void ProgramManagerWindow::stopService()
{
    if (!client_ || !isLocalTarget() || !serviceStopButton_ || !serviceStatusLabel_)
        return;
    serviceToggleButton_->setEnabled(false);
    serviceStopButton_->setEnabled(false);
    serviceStatusLabel_->setText(QStringLiteral("Service: stop requested"));
    serviceStatusLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(QString::fromUtf8(Theme::amber)));

    if (serviceProcess_ && serviceProcess_->state() == QProcess::Running) {
        serviceProcess_->terminate();
        if (!serviceProcess_->waitForFinished(1000))
            serviceProcess_->kill();
        renderServiceState(QStringLiteral("stopping"), true);
        runDetachedStopCommand(serviceStopCommand());
    } else {
        runDetachedStopCommand(serviceStopCommand());
    }
    QTimer::singleShot(700, this, [this]() {
        refreshServiceState();
    });
}

void ProgramManagerWindow::refreshLiveTiles()
{
    if (!client_)
        return;

    requestTile(QStringLiteral("health"),
                QStringLiteral("/api/monitor/health"),
                [](const QJsonDocument &document) { return healthTileStatus(document); },
                [](const QJsonDocument &document) { return healthTileSeverity(document); });

    requestTile(QStringLiteral("schedule"),
                QStringLiteral("/api/schedule/agenda?horizon_hours=24&upcoming_limit=4&recent_limit=2"),
                [](const QJsonDocument &document) {
                    const QJsonObject counts = document.object().value(QStringLiteral("counts")).toObject();
                    return QStringLiteral("%1 due / %2 next")
                        .arg(counts.value(QStringLiteral("due_now")).toInt())
                        .arg(counts.value(QStringLiteral("upcoming")).toInt());
                },
                [](const QJsonDocument &document) {
                    const int due = document.object().value(QStringLiteral("counts")).toObject().value(QStringLiteral("due_now")).toInt();
                    return due > 0 ? QStringLiteral("warn") : QStringLiteral("pass");
                });

    requestTile(QStringLiteral("memory"),
                QStringLiteral("/api/memory/stats"),
                [](const QJsonDocument &document) {
                    const QJsonObject root = document.object();
                    const double episodes = root.value(QStringLiteral("episodes")).toDouble(root.value(QStringLiteral("episode_count")).toDouble());
                    const double memories = root.value(QStringLiteral("memories")).toDouble(root.value(QStringLiteral("memory_count")).toDouble());
                    return QStringLiteral("%1 eps / %2 mem").arg(compactNumber(episodes), compactNumber(memories));
                },
                [](const QJsonDocument &) { return QStringLiteral("pass"); });

    requestTile(QStringLiteral("usage"),
                QStringLiteral("/api/usage/overview?window_days=1&bucket_hours=6&recent_limit=5"),
                [](const QJsonDocument &document) {
                    const QJsonObject summary = objectAtPath(document.object(), {"opencas", "summary"});
                    return QStringLiteral("%1 tok / %2 calls")
                        .arg(compactNumber(summary.value(QStringLiteral("totalTokens")).toDouble()))
                        .arg(compactNumber(summary.value(QStringLiteral("totalCalls")).toDouble()));
                },
                [](const QJsonDocument &) { return QStringLiteral("pass"); });

    requestTile(QStringLiteral("chat"),
                QStringLiteral("/api/chat/sessions?limit=20&status=active"),
                [](const QJsonDocument &document) {
                    const QJsonObject root = document.object();
                    int count = root.value(QStringLiteral("sessions")).toArray().size();
                    if (count == 0)
                        count = root.value(QStringLiteral("items")).toArray().size();
                    return QStringLiteral("%1 active").arg(count);
                },
                [](const QJsonDocument &) { return QStringLiteral("pass"); });

    requestTile(QStringLiteral("expression"),
                QStringLiteral("/api/identity/somatic"),
                [](const QJsonDocument &document) { return expressionTileStatus(document); },
                [](const QJsonDocument &document) { return expressionTileSeverity(document); });

    requestTile(QStringLiteral("system"),
                QStringLiteral("/api/monitor/runtime"),
                [](const QJsonDocument &document) {
                    const QJsonObject root = document.object();
                    QString state = root.value(QStringLiteral("status")).toString();
                    if (state.isEmpty())
                        state = root.value(QStringLiteral("runtime_status")).toString();
                    if (state.isEmpty())
                        state = root.value(QStringLiteral("state")).toString(QStringLiteral("online"));
                    return state.left(22);
                },
                [](const QJsonDocument &) { return QStringLiteral("pass"); });

    requestTile(QStringLiteral("cognition-audit"),
                QStringLiteral("/api/monitor/executive-assistant"),
                [](const QJsonDocument &document) {
                    const QJsonObject summary = document.object().value(QStringLiteral("summary")).toObject();
                    const int auditedTurns = summary.value(QStringLiteral("audited_turns_7d")).toInt();
                    const int receiptCount = summary.value(QStringLiteral("promise_receipt_evidence_count")).toInt();
                    const int promiseCount = summary.value(QStringLiteral("promise_claim_count")).toInt();
                    return QStringLiteral("%1 turns / %2:%3 proof")
                        .arg(auditedTurns)
                        .arg(receiptCount)
                        .arg(promiseCount);
                },
                [](const QJsonDocument &document) {
                    const QJsonObject root = document.object();
                    if (!root.value(QStringLiteral("available")).toBool())
                        return QStringLiteral("fail");
                    const QString continuous = root.value(QStringLiteral("summary")).toObject()
                        .value(QStringLiteral("continuous_present_score")).toString().toLower();
                    if (continuous.contains(QStringLiteral("fail")))
                        return QStringLiteral("warn");
                    return QStringLiteral("pass");
                });
}

void ProgramManagerWindow::requestTile(const QString &appId,
                                       const QString &path,
                                       const std::function<QString(const QJsonDocument &)> &statusParser,
                                       const std::function<QString(const QJsonDocument &)> &severityParser)
{
    client_->get(path, [this, appId, statusParser, severityParser](const ApiResponse &response) {
        if (!response.ok) {
            const int failures = tileFailureStreaks_.value(appId, 0) + 1;
            tileFailureStreaks_.insert(appId, failures);
            const QString lastStatus = lastTileStatus_.value(appId);
            if (!lastStatus.isEmpty() && failures < 3) {
                applyTileStatusForTest(
                    appId,
                    QStringLiteral("stale: %1").arg(lastStatus.left(32)),
                    QStringLiteral("warn"));
            } else if (failures < 3) {
                applyTileStatusForTest(appId, QStringLiteral("waiting"), QStringLiteral("warn"));
            } else {
                applyTileStatusForTest(appId, QStringLiteral("offline"), QStringLiteral("fail"));
            }
            return;
        }
        const QString status = statusParser ? statusParser(response.json) : QStringLiteral("live");
        const QString severity = severityParser ? severityParser(response.json) : QStringLiteral("pass");
        tileFailureStreaks_.remove(appId);
        lastTileStatus_.insert(appId, status);
        applyTileStatusForTest(appId, status, severity);
    });
}

QString ProgramManagerWindow::baseLauncherText(const SuiteAppSpec &spec, const QString &status) const
{
    if (status.trimmed().isEmpty())
        return spec.title;
    return QStringLiteral("%1\n%2").arg(spec.title, status.trimmed());
}

QIcon ProgramManagerWindow::makeTileIcon(const QString &appId, const QString &severity) const
{
    const QColor accent = severityColor(severity);
    QPixmap pixmap(72, 72);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF box(4, 4, 64, 64);
    painter.setPen(QPen(QColor(Theme::line), 2));
    painter.setBrush(QColor(Theme::panel));
    painter.drawRoundedRect(box, 10, 10);

    QColor halo = accent;
    halo.setAlpha(42);
    painter.setPen(Qt::NoPen);
    painter.setBrush(halo);
    painter.drawEllipse(QRectF(11, 11, 50, 50));

    painter.setPen(QPen(accent, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    const QRectF area(19, 18, 34, 34);
    const QString id = appId.toLower();
    if (id == QStringLiteral("health")) {
        painter.drawLine(QPointF(area.center().x(), area.top() + 3), QPointF(area.center().x(), area.bottom() - 3));
        painter.drawLine(QPointF(area.left() + 3, area.center().y()), QPointF(area.right() - 3, area.center().y()));
    } else if (id == QStringLiteral("memory")) {
        const QPointF a(area.left() + 4, area.center().y());
        const QPointF b(area.center().x(), area.top() + 4);
        const QPointF c(area.right() - 4, area.center().y() + 5);
        painter.drawLine(a, b);
        painter.drawLine(b, c);
        painter.drawLine(a, c);
        painter.setBrush(accent);
        painter.drawEllipse(a, 4, 4);
        painter.drawEllipse(b, 4, 4);
        painter.drawEllipse(c, 4, 4);
    } else if (id == QStringLiteral("schedule")) {
        painter.drawRoundedRect(area.adjusted(1, 5, -1, -1), 4, 4);
        painter.drawLine(QPointF(area.left() + 1, area.top() + 15), QPointF(area.right() - 1, area.top() + 15));
        painter.drawLine(QPointF(area.left() + 9, area.top() + 1), QPointF(area.left() + 9, area.top() + 9));
        painter.drawLine(QPointF(area.right() - 9, area.top() + 1), QPointF(area.right() - 9, area.top() + 9));
    } else if (id == QStringLiteral("usage")) {
        painter.drawLine(QPointF(area.left() + 2, area.bottom() - 1), QPointF(area.left() + 2, area.top() + 6));
        painter.drawLine(QPointF(area.left() + 2, area.bottom() - 1), QPointF(area.right() - 2, area.bottom() - 1));
        painter.drawPolyline(QPolygonF{QPointF(area.left() + 4, area.bottom() - 8),
                                       QPointF(area.left() + 13, area.center().y()),
                                       QPointF(area.left() + 23, area.center().y() + 5),
                                       QPointF(area.right() - 3, area.top() + 5)});
    } else if (id == QStringLiteral("overview")) {
        painter.drawRoundedRect(area.adjusted(0, 0, -18, -18), 4, 4);
        painter.drawRoundedRect(area.adjusted(20, 0, 0, -18), 4, 4);
        painter.drawRoundedRect(area.adjusted(0, 20, -18, 0), 4, 4);
        painter.drawRoundedRect(area.adjusted(20, 20, 0, 0), 4, 4);
    } else if (id == QStringLiteral("operations")) {
        painter.drawRoundedRect(area.adjusted(2, 4, -2, -4), 4, 4);
        painter.drawLine(QPointF(area.left() + 10, area.top() + 12), QPointF(area.right() - 8, area.top() + 12));
        painter.drawLine(QPointF(area.left() + 10, area.center().y()), QPointF(area.right() - 8, area.center().y()));
        painter.drawLine(QPointF(area.left() + 10, area.bottom() - 12), QPointF(area.right() - 8, area.bottom() - 12));
    } else if (id == QStringLiteral("daydream")) {
        painter.drawArc(area.adjusted(2, 8, -2, -4), 20 * 16, 270 * 16);
        painter.drawEllipse(QPointF(area.right() - 5, area.top() + 8), 3, 3);
        painter.drawEllipse(QPointF(area.right() - 1, area.top() + 1), 2, 2);
    } else if (id == QStringLiteral("identity")) {
        painter.drawEllipse(area.adjusted(8, 2, -8, -16));
        painter.drawArc(area.adjusted(2, 18, -2, 8), 20 * 16, 140 * 16);
    } else if (id == QStringLiteral("expression")) {
        painter.drawEllipse(area.adjusted(4, 3, -4, -3));
        painter.drawEllipse(QPointF(area.left() + 14, area.top() + 16), 3, 3);
        painter.drawEllipse(QPointF(area.right() - 14, area.top() + 16), 3, 3);
        painter.drawArc(area.adjusted(10, 13, -10, -10), 205 * 16, 130 * 16);
        painter.drawLine(QPointF(area.left() + 4, area.bottom() - 7), QPointF(area.right() - 4, area.bottom() - 7));
    } else if (id == QStringLiteral("executive")) {
        painter.drawLine(QPointF(area.center().x(), area.top() + 2), QPointF(area.center().x(), area.bottom() - 2));
        painter.drawLine(QPointF(area.left() + 3, area.center().y()), QPointF(area.right() - 3, area.center().y()));
        painter.drawEllipse(QPointF(area.center().x(), area.center().y()), 5, 5);
    } else if (id == QStringLiteral("shadow")) {
        painter.drawEllipse(area.adjusted(2, 6, -2, -6));
        painter.drawArc(area.adjusted(10, 12, -10, -12), 0, 180 * 16);
        painter.drawLine(QPointF(area.left() + 8, area.center().y()), QPointF(area.right() - 8, area.center().y()));
    } else if (id == QStringLiteral("logs")) {
        painter.drawLine(QPointF(area.left() + 3, area.top() + 8), QPointF(area.right() - 3, area.top() + 8));
        painter.drawLine(QPointF(area.left() + 3, area.center().y()), QPointF(area.right() - 10, area.center().y()));
        painter.drawLine(QPointF(area.left() + 3, area.bottom() - 8), QPointF(area.right() - 14, area.bottom() - 8));
    } else if (id == QStringLiteral("endpoint-explorer")) {
        painter.drawRoundedRect(area.adjusted(1, 2, -1, -2), 5, 5);
        painter.drawLine(QPointF(area.left() + 9, area.top() + 13), QPointF(area.right() - 9, area.top() + 13));
        painter.drawLine(QPointF(area.left() + 12, area.top() + 23), QPointF(area.left() + 20, area.top() + 17));
        painter.drawLine(QPointF(area.left() + 12, area.top() + 23), QPointF(area.left() + 20, area.top() + 29));
    } else if (id == QStringLiteral("chat") || id == QStringLiteral("telegram") || id == QStringLiteral("phone")) {
        painter.drawRoundedRect(area.adjusted(0, 2, 0, -7), 8, 8);
        painter.drawLine(QPointF(area.left() + 12, area.bottom() - 5), QPointF(area.left() + 8, area.bottom() + 3));
        painter.drawLine(QPointF(area.left() + 12, area.bottom() - 5), QPointF(area.left() + 20, area.bottom() - 5));
    } else if (id == QStringLiteral("system") || id == QStringLiteral("config") || id == QStringLiteral("platform")) {
        painter.drawEllipse(area.adjusted(4, 4, -4, -4));
        painter.drawLine(QPointF(area.center().x(), area.top()), QPointF(area.center().x(), area.top() + 9));
        painter.drawLine(QPointF(area.center().x(), area.bottom() - 9), QPointF(area.center().x(), area.bottom()));
        painter.drawLine(QPointF(area.left(), area.center().y()), QPointF(area.left() + 9, area.center().y()));
        painter.drawLine(QPointF(area.right() - 9, area.center().y()), QPointF(area.right(), area.center().y()));
    } else {
        QFont glyph = painter.font();
        glyph.setBold(true);
        glyph.setPointSize(22);
        painter.setFont(glyph);
        painter.setPen(accent);
        painter.drawText(box, Qt::AlignCenter, appId.left(2).toUpper());
    }

    if (!severity.isEmpty()) {
        painter.setPen(QPen(QColor(Theme::bg), 2));
        painter.setBrush(accent);
        painter.drawEllipse(QRectF(53, 53, 14, 14));
    }

    return QIcon(pixmap);
}

QColor ProgramManagerWindow::severityColor(const QString &severity) const
{
    const QString normalized = severity.toLower();
    if (normalized == QStringLiteral("fail") || normalized == QStringLiteral("error") || normalized == QStringLiteral("offline"))
        return QColor(Theme::pink);
    if (normalized == QStringLiteral("warn") || normalized == QStringLiteral("warning") || normalized == QStringLiteral("degraded"))
        return QColor(Theme::amber);
    if (normalized == QStringLiteral("skip") || normalized == QStringLiteral("unknown"))
        return QColor(Theme::muted);
    if (normalized == QStringLiteral("pass") || normalized == QStringLiteral("ok") || normalized == QStringLiteral("live"))
        return QColor(Theme::green);
    return QColor(Theme::blue);
}
