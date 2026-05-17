#pragma once

#include <QString>

namespace Theme {

inline constexpr const char *bg = "#0b1118";
inline constexpr const char *panel = "#111c27";
inline constexpr const char *panelAlt = "#182636";
inline constexpr const char *chrome = "#1d2f42";
inline constexpr const char *line = "#2b455e";
inline constexpr const char *fg = "#e6f0f7";
inline constexpr const char *muted = "#8ea2b4";
inline constexpr const char *green = "#00d4aa";
inline constexpr const char *pink = "#ff6b9d";
inline constexpr const char *blue = "#7c83ff";
inline constexpr const char *amber = "#ffaa00";
inline constexpr const char *red = "#ff5f57";

inline QString appStyleSheet()
{
    return QStringLiteral(R"(
        QWidget {
            background: %1;
            color: %2;
            font-family: "Inter", "Noto Sans", "DejaVu Sans", sans-serif;
            font-size: 10pt;
        }
        QMainWindow, QDialog {
            background: %1;
        }
        QLabel#TitleLabel {
            color: %2;
            font-size: 18pt;
            font-weight: 700;
        }
        QLabel#SectionLabel {
            color: %2;
            font-size: 11pt;
            font-weight: 700;
        }
        QLabel#MutedLabel {
            color: %3;
        }
        QLineEdit, QPlainTextEdit, QTextEdit, QTreeWidget, QListWidget, QComboBox {
            background: %4;
            color: %2;
            border: 1px solid %5;
            border-radius: 4px;
            selection-background-color: %6;
            selection-color: %2;
        }
        QTreeWidget::item, QListWidget::item {
            min-height: 22px;
        }
        QPushButton, QToolButton {
            background: %7;
            color: %2;
            border: 1px solid %5;
            border-radius: 4px;
            padding: 6px 10px;
        }
        QPushButton:hover, QToolButton:hover {
            border-color: %8;
            background: %4;
        }
        QPushButton:pressed, QToolButton:pressed {
            background: %5;
        }
        QToolButton#LauncherButton {
            background: transparent;
            border: 1px solid transparent;
            min-width: 92px;
            min-height: 74px;
            padding: 6px;
            text-align: center;
            font-weight: 700;
        }
        QToolButton#LauncherButton:hover {
            border-color: %8;
            background: %4;
        }
        QToolButton#ProgramGroupIcon, QToolButton#ManualIconButton {
            background: transparent;
            border: 1px solid transparent;
            min-width: 92px;
            min-height: 68px;
            padding: 6px;
            text-align: center;
            font-weight: 700;
        }
        QToolButton#ProgramGroupIcon:hover, QToolButton#ManualIconButton:hover {
            border-color: %8;
            background: %4;
        }
        QListWidget#ProgramGroupDesktop, QListWidget#ProgramItemIconView,
        QScrollArea#ProgramGroupDesktop, QScrollArea#ProgramItemIconView,
        QWidget#ManualIconCanvasPage {
            background: transparent;
            border: none;
            padding: 8px;
        }
        QListWidget#ProgramGroupDesktop::item, QListWidget#ProgramItemIconView::item {
            color: %2;
            border: 1px solid transparent;
            border-radius: 4px;
            padding: 6px;
            margin: 2px;
            min-width: 86px;
            min-height: 64px;
        }
        QListWidget#ProgramGroupDesktop::item:selected, QListWidget#ProgramItemIconView::item:selected,
        QListWidget#ProgramGroupDesktop::item:hover, QListWidget#ProgramItemIconView::item:hover {
            border-color: %8;
            background: %4;
        }
        QFrame#ProgramGroupWindow {
            background: %1;
            border: 1px solid %5;
            border-radius: 4px;
        }
        QFrame#ProgramGroupTitleBar {
            background: %7;
            border-bottom: 1px solid %5;
        }
        QWidget#ProgramManagerWorkspacePage {
            background: %1;
        }
        QTabWidget::pane {
            border: 1px solid %5;
            background: %1;
        }
        QTabBar::tab {
            background: %7;
            color: %3;
            border: 1px solid %5;
            padding: 7px 11px;
        }
        QTabBar::tab:selected {
            color: %2;
            background: %4;
            border-bottom-color: %4;
        }
        QScrollArea {
            border: none;
        }
        QFrame#EndpointCard {
            background: %4;
            border: 1px solid %5;
            border-radius: 6px;
        }
        QSplitter::handle {
            background: %5;
        }
        QStatusBar {
            background: %7;
            color: %3;
        }
    )")
        .arg(bg, fg, muted, panelAlt, line, blue, chrome, green);
}

} // namespace Theme
