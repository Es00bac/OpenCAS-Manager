#pragma once

#include "EndpointManifest.h"

#include <QMainWindow>
#include <QHash>
#include <QIcon>
#include <QJsonDocument>
#include <QPoint>

#include <functional>

class ApiClient;
class QAction;
class FloatingWindow;
class QFrame;
class QLineEdit;
class QListWidget;
class QMdiArea;
class QMdiSubWindow;
class QStackedWidget;
class QLabel;
class ManualIconCanvas;
class QMenu;
class QResizeEvent;
class QTimer;
class QToolButton;
class QPushButton;
class QProcess;
class WindowManager;

class ProgramManagerWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit ProgramManagerWindow(ApiClient *client, WindowManager *windows, QWidget *parent = nullptr);

    int launcherCount() const;
    int groupCountForTest() const;
    bool hasLauncher(const QString &appId) const;
    bool hasGroupNavigatorForTest() const;
    bool launcherHasIconForTest(const QString &appId) const;
    QString launcherTextForTest(const QString &appId) const;
    bool hasProgramManagerMenuForTest() const;
    bool hasWindowCommandForTest(const QString &label) const;
    bool hasProgramCommandForTest(const QString &label) const;
    bool classicShellEnabledForTest() const;
    bool usesProjectThemeForTest() const;
    bool hasHeaderBannerForTest() const;
    bool hasProgramGroupWindowsForTest() const;
    int programGroupWindowCountForTest() const;
    bool hasProgramGroupDesktopIconsForTest() const;
    bool workspacePansForTest() const;
    int openProgramGroupWindowCountForTest() const;
    bool openProgramGroupForTest(const QString &group);
    bool programGroupWindowOpenForTest(const QString &group) const;
    bool usesNestedChildWindowsForTest() const;
    bool triggerWindowCommandForTest(const QString &label);
    QString lastProgramGroupArrangementForTest() const;
    bool closeProgramGroupForTest(const QString &group);
    bool groupIconStillVisibleForTest(const QString &group) const;
    bool launcherUsesIconLabelStyleForTest(const QString &appId) const;
    bool groupIconsRearrangeableForTest() const;
    bool programIconsRearrangeableForTest(const QString &group) const;
    bool groupIconsManualPlacementForTest() const;
    bool programIconsManualPlacementForTest(const QString &group) const;
    bool programGroupHasScrollBarsForTest(const QString &group) const;
    QString groupAtForTest(int index) const;
    bool moveProgramGroupIconForTest(const QString &group, int targetIndex);
    bool placeGroupIconForTest(const QString &group, const QPoint &position);
    QPoint groupIconPositionForTest(const QString &group) const;
    bool createProgramGroupForTest(const QString &group);
    bool hasProgramGroupForTest(const QString &group) const;
    bool renameProgramGroupForTest(const QString &oldGroup, const QString &newGroup);
    bool moveProgramToGroupForTest(const QString &appId, const QString &targetGroup);
    QString programGroupForTest(const QString &appId) const;
    bool moveProgramIconForTest(const QString &group, const QString &appId, int targetIndex);
    bool placeProgramIconForTest(const QString &group, const QString &appId, const QPoint &position);
    QPoint programIconPositionForTest(const QString &group, const QString &appId) const;
    QString programAtForTest(const QString &group, int index) const;
    void applyTileStatusForTest(const QString &appId, const QString &status, const QString &severity);
    void applyHealthTileForTest(const QJsonDocument &document);
    FloatingWindow *openAppForTest(const QString &appId);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void buildMenus();
    void buildUi();
    bool isLocalTarget() const;
    void refreshServiceState();
    void renderServiceState(const QString &status, bool running);
    void applyServiceControlState();
    void startService();
    void stopService();
    QString serviceStartCommand() const;
    QString serviceStopCommand() const;
    QProcess *ensureServiceProcess();
    void runDetachedStopCommand(const QString &command);
    QFrame *buildProgramGroupWindow(const QString &group, QWidget *parent);
    QToolButton *buildProgramGroupIcon(const QString &group);
    QToolButton *buildProgramItem(const SuiteAppSpec &spec);
    QMdiSubWindow *addProgramGroupWindow(const QString &group, int groupIndex);
    void addWindowMenuGroupAction(const QString &group);
    void configureManualIconView(ManualIconCanvas *view, const QSize &iconSize);
    void positionGroupIcon(const QString &group, int index);
    void positionProgramIcon(const QString &group, const QString &appId, int index);
    void resizeDesktopIconView();
    void promptCreateProgramGroup();
    void promptRenameProgramGroup();
    void promptMoveProgramToGroup();
    void openProgramGroup(const QString &group);
    void cascadeProgramGroups();
    void tileProgramGroupsHorizontally();
    void tileProgramGroupsVertically();
    void restoreProgramGroups();
    void closeProgramGroups();
    void applyBaseUrl();
    void openAllPrimary();
    void updateStatus();
    void refreshLiveTiles();
    void requestTile(const QString &appId,
                     const QString &path,
                     const std::function<QString(const QJsonDocument &)> &statusParser,
                     const std::function<QString(const QJsonDocument &)> &severityParser = {});
    QString baseLauncherText(const SuiteAppSpec &spec, const QString &status = QString()) const;
    QIcon makeTileIcon(const QString &appId, const QString &severity = QString()) const;
    QColor severityColor(const QString &severity) const;

    ApiClient *client_ = nullptr;
    WindowManager *windows_ = nullptr;
    QLineEdit *baseUrl_ = nullptr;
    QLabel *serviceStatusLabel_ = nullptr;
    QPushButton *serviceToggleButton_ = nullptr;
    QPushButton *serviceStopButton_ = nullptr;
    QProcess *serviceProcess_ = nullptr;
    QListWidget *groupNav_ = nullptr;
    QStackedWidget *groupStack_ = nullptr;
    QMdiArea *programWorkspace_ = nullptr;
    ManualIconCanvas *desktopGroups_ = nullptr;
    QStringList groups_;
    QHash<QString, QToolButton *> groupItems_;
    QHash<QString, QMdiSubWindow *> groupWindows_;
    QHash<QString, ManualIconCanvas *> groupIconViews_;
    QHash<QString, QToolButton *> launcherItems_;
    QHash<QString, QString> appGroupById_;
    QHash<QString, QAction *> windowMenuActions_;
    QHash<QString, QAction *> programMenuActions_;
    QMenu *programsMenu_ = nullptr;
    QMenu *windowsMenu_ = nullptr;
    QHash<QString, int> tileFailureStreaks_;
    QHash<QString, QString> lastTileStatus_;
    QString lastProgramGroupArrangement_;
    QString serviceStateLabel_;
};
