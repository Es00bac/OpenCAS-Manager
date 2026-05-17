#include "ApiClient.h"
#include "EndpointManifest.h"
#include "WindowManager.h"
#include "widgets/BodyDoubleProgramWindow.h"
#include "widgets/ProgramManagerWindow.h"
#include "widgets/ProgramTemplateWindow.h"
#include "widgets/TuiPlaywrightProgramWindow.h"

#include <QApplication>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPoint>
#include <QRect>

namespace {

bool require(bool condition, int code)
{
    return condition ? true : (exit(code), false);
}

} // namespace

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"));
    QApplication app(argc, argv);

    ApiClient client;
    WindowManager windows(&client);
    ProgramManagerWindow manager(&client, &windows);

    require(manager.launcherCount() == suiteManifest().size(), 2);
    require(manager.hasLauncher(QStringLiteral("chat")), 3);
    require(manager.hasLauncher(QStringLiteral("endpoint-explorer")), 4);
    require(manager.hasLauncher(QStringLiteral("cognition-audit")), 16);
    require(manager.hasLauncher(QStringLiteral("expression")), 14);
    require(manager.hasLauncher(QStringLiteral("body-double")), 66);
    require(manager.hasLauncher(QStringLiteral("program-template")), 67);
    require(manager.hasLauncher(QStringLiteral("tui-playwright")), 89);
    require(manager.groupCountForTest() >= 5, 12);
    require(!manager.hasGroupNavigatorForTest(), 13);
    require(!manager.hasHeaderBannerForTest(), 68);
    require(manager.hasProgramGroupWindowsForTest(), 22);
    require(manager.programGroupWindowCountForTest() == manager.groupCountForTest(), 23);
    require(manager.hasProgramGroupDesktopIconsForTest(), 25);
    require(manager.workspacePansForTest(), 69);
    require(manager.openProgramGroupWindowCountForTest() == 0, 26);
    require(manager.openProgramGroupForTest(QStringLiteral("Control Plane")), 27);
    require(manager.programGroupWindowOpenForTest(QStringLiteral("Control Plane")), 28);
    require(manager.openProgramGroupWindowCountForTest() == 1, 29);
    require(manager.usesNestedChildWindowsForTest(), 30);
    require(manager.openProgramGroupForTest(QStringLiteral("Inner Life")), 31);
    require(manager.openProgramGroupWindowCountForTest() == 2, 32);
    require(manager.triggerWindowCommandForTest(QStringLiteral("Cascade")), 33);
    require(manager.lastProgramGroupArrangementForTest() == QStringLiteral("Cascade"), 34);
    require(manager.triggerWindowCommandForTest(QStringLiteral("Tile Horizontally")), 35);
    require(manager.lastProgramGroupArrangementForTest() == QStringLiteral("Tile Horizontally"), 36);
    require(manager.triggerWindowCommandForTest(QStringLiteral("Tile Vertically")), 37);
    require(manager.lastProgramGroupArrangementForTest() == QStringLiteral("Tile Vertically"), 38);
    require(manager.closeProgramGroupForTest(QStringLiteral("Control Plane")), 39);
    require(!manager.programGroupWindowOpenForTest(QStringLiteral("Control Plane")), 40);
    require(manager.groupIconStillVisibleForTest(QStringLiteral("Control Plane")), 41);
    require(manager.triggerWindowCommandForTest(QStringLiteral("Close All")), 42);
    require(manager.openProgramGroupWindowCountForTest() == 0, 43);
    require(manager.triggerWindowCommandForTest(QStringLiteral("Agency")), 44);
    require(manager.programGroupWindowOpenForTest(QStringLiteral("Agency")), 45);
    require(manager.groupIconsRearrangeableForTest(), 46);
    require(manager.programIconsRearrangeableForTest(QStringLiteral("Agency")), 47);
    require(manager.groupIconsManualPlacementForTest(), 70);
    require(manager.programIconsManualPlacementForTest(QStringLiteral("Agency")), 71);
    require(manager.programGroupHasScrollBarsForTest(QStringLiteral("Agency")), 48);
    const QString firstGroup = manager.groupAtForTest(0);
    require(!firstGroup.isEmpty(), 49);
    const QString secondGroup = manager.groupAtForTest(1);
    require(!secondGroup.isEmpty(), 76);
    require(manager.placeGroupIconForTest(firstGroup, QPoint(320, 240)), 77);
    require(manager.placeGroupIconForTest(secondGroup, QPoint(80, 360)), 78);
    require(manager.groupIconPositionForTest(firstGroup) == QPoint(320, 240), 79);
    require(manager.groupIconPositionForTest(secondGroup) == QPoint(80, 360), 80);
    const QString agencyProgram = manager.programAtForTest(QStringLiteral("Agency"), 0);
    require(!agencyProgram.isEmpty(), 81);
    require(manager.placeProgramIconForTest(QStringLiteral("Agency"), agencyProgram, QPoint(210, 150)), 82);
    require(manager.programIconPositionForTest(QStringLiteral("Agency"), agencyProgram) == QPoint(210, 150), 83);
    require(manager.groupIconPositionForTest(firstGroup) == QPoint(320, 240), 84);
    require(manager.moveProgramGroupIconForTest(firstGroup, 1), 50);
    require(manager.groupAtForTest(1) == firstGroup, 51);
    require(manager.createProgramGroupForTest(QStringLiteral("Agent Ideas")), 52);
    require(manager.hasProgramGroupForTest(QStringLiteral("Agent Ideas")), 53);
    require(manager.renameProgramGroupForTest(QStringLiteral("Agent Ideas"), QStringLiteral("Agent Built Programs")), 54);
    require(!manager.hasProgramGroupForTest(QStringLiteral("Agent Ideas")), 55);
    require(manager.hasProgramGroupForTest(QStringLiteral("Agent Built Programs")), 56);
    require(manager.moveProgramToGroupForTest(QStringLiteral("daydream"), QStringLiteral("Agent Built Programs")), 57);
    require(manager.programGroupForTest(QStringLiteral("daydream")) == QStringLiteral("Agent Built Programs"), 58);
    require(manager.moveProgramIconForTest(QStringLiteral("Agent Built Programs"), QStringLiteral("daydream"), 0), 59);
    require(manager.programAtForTest(QStringLiteral("Agent Built Programs"), 0) == QStringLiteral("daydream"), 60);
    require(manager.triggerWindowCommandForTest(QStringLiteral("Agent Built Programs")), 61);
    require(manager.programGroupWindowOpenForTest(QStringLiteral("Agent Built Programs")), 62);
    require(manager.launcherHasIconForTest(QStringLiteral("health")), 8);
    require(manager.launcherHasIconForTest(QStringLiteral("schedule")), 9);
    require(manager.launcherHasIconForTest(QStringLiteral("expression")), 15);
    require(manager.launcherUsesIconLabelStyleForTest(QStringLiteral("health")), 24);
    require(manager.hasProgramManagerMenuForTest(), 17);
    require(manager.hasWindowCommandForTest(QStringLiteral("Tile Horizontally")), 18);
    require(manager.hasWindowCommandForTest(QStringLiteral("Tile Vertically")), 19);
    require(manager.classicShellEnabledForTest(), 20);
    require(manager.usesProjectThemeForTest(), 21);
    require(manager.hasProgramCommandForTest(QStringLiteral("New Group...")), 63);
    require(manager.hasProgramCommandForTest(QStringLiteral("Rename Group...")), 64);
    require(manager.hasProgramCommandForTest(QStringLiteral("Move Program To Group...")), 65);
    manager.applyTileStatusForTest(QStringLiteral("health"), QStringLiteral("WARN 2"), QStringLiteral("warn"));
    require(manager.launcherTextForTest(QStringLiteral("health")).contains(QStringLiteral("WARN 2")), 10);
    manager.applyHealthTileForTest(QJsonDocument(QJsonObject{
        {QStringLiteral("overall"), QStringLiteral("warn")},
        {QStringLiteral("checks"), QJsonArray{
            QJsonObject{{QStringLiteral("status"), QStringLiteral("pass")}},
            QJsonObject{{QStringLiteral("status"), QStringLiteral("warn")}},
            QJsonObject{{QStringLiteral("status"), QStringLiteral("warn")}},
            QJsonObject{{QStringLiteral("status"), QStringLiteral("warn")}},
        }},
    }));
    require(manager.launcherTextForTest(QStringLiteral("health")).contains(QStringLiteral("WARN 0f 3w")), 11);

    FloatingWindow *opened = manager.openAppForTest(QStringLiteral("overview"));
    require(opened != nullptr, 5);
    require(windows.openWindowCount() == 1, 6);
    require(opened->chromeTitle().contains(QStringLiteral("Overview")), 7);

    FloatingWindow *bodyDouble = manager.openAppForTest(QStringLiteral("body-double"));
    require(bodyDouble != nullptr, 72);
    auto *bodyDoubleContent = qobject_cast<BodyDoubleProgramWindow *>(bodyDouble->content());
    require(bodyDoubleContent != nullptr, 73);
    require(bodyDoubleContent->hasScreenshotPreviewForTest(), 85);
    require(bodyDoubleContent->hasCountdownForTest(), 86);
    require(bodyDoubleContent->hasConfigurationControlsForTest(), 87);
    require(bodyDoubleContent->configControlCountForTest() >= 10, 88);
    FloatingWindow *tuiPlaywright = manager.openAppForTest(QStringLiteral("tui-playwright"));
    require(tuiPlaywright != nullptr, 90);
    auto *tuiPlaywrightContent = qobject_cast<TuiPlaywrightProgramWindow *>(tuiPlaywright->content());
    require(tuiPlaywrightContent != nullptr, 91);
    require(tuiPlaywrightContent->hasSessionControlsForTest(), 92);
    require(tuiPlaywrightContent->hasTerminalViewForTest(), 93);
    require(tuiPlaywrightContent->configControlCountForTest() >= 6, 94);
    require(tuiPlaywrightContent->sessionEndpointPathForTest() == QStringLiteral("/api/tui-playwright/sessions"), 95);
    FloatingWindow *templateProgram = manager.openAppForTest(QStringLiteral("program-template"));
    require(templateProgram != nullptr, 74);
    require(qobject_cast<ProgramTemplateWindow *>(templateProgram->content()) != nullptr, 75);

    return 0;
}
