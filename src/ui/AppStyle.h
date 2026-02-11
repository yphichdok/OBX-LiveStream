#pragma once

#include <QString>

namespace UI {

/** Layout constants for consistent margin/padding across the app (in pixels). */
namespace Layout {
    const int PanelMargin = 8;
    const int PanelSpacing = 8;
    const int ControlSpacing = 8;
    const int ButtonPaddingH = 12;
    const int ButtonPaddingV = 6;
    const int ListItemPadding = 8;   // Horizontal padding inside list item rows
    const int ListItemSpacing = 8;  // Spacing between label and icon buttons in list rows
    const int ListMinHeight = 140;  // Minimum height for panel lists (Scenes, Sources, etc.)
    const int PanelListItemHeight = 48; // Row height for Scenes/Sources list items (hover/selection aligns)
    const int PanelListItemHeightWithControls = 56; // Row height for list items with extra controls (e.g. Lower Third)
    const int PanelButtonBarHeight = 40; // Min height for Add/Remove button row
    const int FormSpacing = 8;
    const int FormMargin = 8;
}

/** Dock panel dimensions and behavior (used by MainWindow). */
namespace Dock {
    const int TitleBarHeight = 36;
    const int MinWidth = 260;
    const int MaxWidth = 640;
    const int InitialWidth = 300;
    const int MinHeight = 420;
    const int MaxHeight = 32767; // full height when resizing
}

/** Object names for panel widgets so global theme applies (set on widgets). */
namespace PanelObjectNames {
    const char* const PanelList = "panelList";
    const char* const PanelListItemLabel = "panelListItemLabel";
    const char* const PanelListItemIconBtn = "panelListItemIconBtn";
    const char* const PanelScrollArea = "panelScrollArea";
}

/** Shared styles for dock panel content (one place = consistent, clean look). */
namespace PanelStyles {
    /** Content area (list or scroll): background, border, radius, padding. */
    inline QString contentBox() {
        return QStringLiteral("background: #24283b; border: 1px solid #414868; border-radius: 8px; padding: 6px; outline: none;");
    }
    /** List items: no extra padding/margin so rows align. */
    inline QString listItemBase() {
        return QStringLiteral("padding: 0; margin: 0; border-radius: 6px; min-height: 36px;");
    }
    /** Hint text below content (info label). */
    inline QString infoLabel() {
        return QStringLiteral("color: #565f89; font-size: 11px; padding: 8px;");
    }
    /** Add/Remove/Properties buttons in dock panels (icon + text, consistent height). */
    inline QString dockButton() {
        return QStringLiteral(
            "QPushButton { padding: 8px 14px; border-radius: 8px; font-weight: 600; min-height: 32px; text-align: center; } "
            "QPushButton:hover { border-radius: 8px; } "
            "QPushButton:pressed { border-radius: 8px; }"
        );
    }
}

/** Theme color set for getApplicationStyleSheet(themeId). */
struct ThemeColors {
    QString bg;
    QString surface;
    QString surface2;
    QString border;
    QString text;
    QString textMuted;
    QString hover;
    QString accent;
    QString accentHover;
    QString accentChecked;
    QString bgPattern; // SVG component for tiled background
};

inline ThemeColors themeColors(const QString& themeId) {
    // Shared patterns
    const QString gridPattern = QStringLiteral("url(\"data:image/svg+xml,%3Csvg width='40' height='40' viewBox='0 0 40 40' xmlns='http://www.w3.org/2000/svg'%3E%3Cpath d='M0 19h40v2H0v-2zm19-19v40h2V0h-2z' fill='%1' fill-opacity='0.03'/%3E%3Ccircle cx='20' cy='20' r='1' fill='%1' fill-opacity='0.1'/%3E%3C/svg%3E\")");

    if (themeId == QLatin1String("sunset")) {
        return {
            "#1a1b26", "#24283b", "#3b4261", "#414868", "#f0f0f0", "#9aa5ce",
            "#ff9e64", "#bb9af7", "#ff9e64", "#bb9af7",
            gridPattern.arg("%23ff9e64")
        };
    }
    if (themeId == QLatin1String("light")) {
        return {
            "#f8f9fa", "#ffffff", "#f1f3f5", "#dee2e6",
            "#212529", "#495057",
            "#f1f3f5",
            "#4c6ef5", "#5c7cfa", "#3b5bdb",
            gridPattern.arg("%234c6ef5")
        };
    }
    if (themeId == QLatin1String("blue")) {
        return {
            "#0b0e14", "#151921", "#1c232d", "#2d3748",
            "#e2e8f0", "#a0aec0",
            "#2d3748",
            "#38bdf8", "#7dd3fc", "#0284c7",
            gridPattern.arg("%2338bdf8")
        };
    }
    // "Nebula Glo" - Default Premium Vibe
    return {
        "#0f111a", "#1a1b26", "#24283b", "#2a2d42", "#c0caf5", "#565f89",
        "#3b4261", "#bb9af7", "#bb9af7", "#c3e88d",
        gridPattern.arg("%23bb9af7")
    };
}

inline QString buildThemeStyleSheet(const ThemeColors& c) {
    return QStringLiteral(
        "/* === Base === */\n"
        "QWidget { background-color: %1; color: %5; font-size: 13px; }\n"
        "QMainWindow { background-color: %1; }\n"
        "QDialog { background-color: %1; }\n"
        "QToolTip { background: %2; color: %5; border: 1px solid %8; border-radius: 6px; padding: 6px 8px; }\n"
        "/* === Dock widgets === */\n"
        "QDockWidget { font-weight: 600; font-size: 12px; color: %5; background: %2; border: 1px solid %4; border-radius: 12px; }\n"
        "QDockWidget::title { background: %2; color: %6; padding: 0 16px; min-height: 44px; border: none; border-bottom: 1px solid %4; border-top-left-radius: 12px; border-top-right-radius: 12px; margin: 0; }\n"
        "QDockWidget#sceneDock::title { background: #4c6ef5; color: #ffffff; }\n"
        "QDockWidget#sourceDock::title { background: #0ea5a4; color: #ffffff; }\n"
        "QDockWidget#audioDock::title { background: #f59e0b; color: #1a1b26; }\n"
        "QDockWidget#lowerThirdDock::title { background: #8b5cf6; color: #ffffff; }\n"
        "QDockWidget::close-button, QDockWidget::float-button { padding: 6px; border-radius: 6px; }\n"
        "QDockWidget::close-button:hover, QDockWidget::float-button:hover { background: %7; border-radius: 6px; }\n"
        "/* === Toolbar === */\n"
        "QToolBar { background: %2; border: none; border-bottom: 1px solid %4; spacing: 10px; padding: 10px 16px; min-height: 52px; }\n"
        "QToolBar::separator { background: %4; width: 1px; margin: 4px 10px; }\n"
        "QToolBar QPushButton { min-height: 36px; padding: 8px 16px; border-radius: 8px; }\n"
        "/* === Buttons === */\n"
        "QPushButton { background: %3; color: %5; border: 1px solid %4; border-radius: 10px; padding: 8px 16px; font-weight: 600; min-height: 24px; }\n"
        "QPushButton:hover { background: %7; border-color: %8; color: %8; }\n"
        "QPushButton:pressed { background: %4; }\n"
        "QPushButton:disabled { background: %1; color: %6; border-color: %4; opacity: 0.65; }\n"
        "QPushButton:checked { background: %9; color: %1; border-color: %9; }\n"
        "QPushButton#recordButton:checked { background: #f7768e; color: #1a1b26; border-color: #f7768e; }\n"
        "QPushButton#streamButton:checked { background: #9ece6a; color: #1a1b26; border-color: #9ece6a; }\n"
        "QPushButton#autoSwitchButton:checked { background: %8; color: %1; border-color: %8; }\n"
        "/* === List widgets === */\n"
        "QListWidget { background: %2; border: 1px solid %4; border-radius: 12px; padding: 8px; outline: none; }\n"
        "QListWidget::item { padding: 10px 12px; border-radius: 8px; margin: 2px 0; }\n"
        "QListWidget::item:hover { background: %7; }\n"
        "QListWidget::item:selected { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %8, stop:1 %9); color: %1; }\n"
        "/* === Inputs === */\n"
        "QLineEdit, QSpinBox, QDoubleSpinBox { background: %1; color: %5; border: 1px solid %4; border-radius: 8px; padding: 8px 12px; selection-background-color: %8; }\n"
        "QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus { border-color: %8; background: %2; }\n"
        "QTextEdit, QPlainTextEdit { background: %1; color: %5; border: 1px solid %4; border-radius: 8px; padding: 8px 12px; selection-background-color: %8; }\n"
        "QTextEdit:focus, QPlainTextEdit:focus { border-color: %8; background: %2; }\n"
        "QComboBox { background: %3; color: %5; border: 1px solid %4; border-radius: 8px; padding: 8px 12px; min-height: 24px; }\n"
        "QComboBox:hover { border-color: %8; }\n"
        "QComboBox QAbstractItemView { background: %2; color: %5; border: 1px solid %4; selection-background-color: %8; selection-color: %1; outline: 0; }\n"
        "QComboBox::drop-down { border: none; width: 28px; background: transparent; }\n"
        "/* === Checkboxes and radios === */\n"
        "QCheckBox, QRadioButton { spacing: 8px; color: %5; }\n"
        "QCheckBox::indicator, QRadioButton::indicator { width: 16px; height: 16px; }\n"
        "QCheckBox::indicator { border: 1px solid %4; border-radius: 4px; background: %3; }\n"
        "QCheckBox::indicator:hover { border-color: %8; }\n"
        "QCheckBox::indicator:checked { background: %8; border-color: %8; }\n"
        "QRadioButton::indicator { border: 1px solid %4; border-radius: 8px; background: %3; }\n"
        "QRadioButton::indicator:hover { border-color: %8; }\n"
        "QRadioButton::indicator:checked { background: %8; border-color: %8; }\n"
        "/* === Group boxes === */\n"
        "QGroupBox { font-weight: 700; border: 1px solid %4; border-radius: 12px; margin-top: 12px; padding: 12px; background: %2; }\n"
        "QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 12px; padding: 0 10px; color: %8; }\n"
        "/* === Tab widget === */\n"
        "QTabWidget::pane { border: 1px solid %4; border-radius: 10px; top: -1px; background: %2; }\n"
        "QTabBar::tab { background: %3; color: %6; padding: 10px 18px; margin-right: 4px; border-top-left-radius: 8px; border-top-right-radius: 8px; }\n"
        "QTabBar::tab:selected { background: %2; color: %8; border: 1px solid %4; border-bottom: none; }\n"
        "/* === Sliders === */\n"
        "QSlider::groove:horizontal { height: 8px; background: %4; border-radius: 4px; }\n"
        "QSlider::handle:horizontal { background: %8; width: 18px; height: 18px; margin: -5px 0; border-radius: 9px; border: 2px solid %1; }\n"
        "QSlider::handle:horizontal:hover { background: %9; }\n"
        "/* === Scroll bars === */\n"
        "QScrollBar:vertical { background: transparent; width: 12px; margin: 0; }\n"
        "QScrollBar::handle:vertical { background: %4; min-height: 40px; border-radius: 6px; margin: 2px; }\n"
        "QScrollBar::handle:vertical:hover { background: %7; }\n"
        "QScrollBar:horizontal { background: transparent; height: 12px; margin: 0; }\n"
        "QScrollBar::handle:horizontal { background: %4; min-width: 40px; border-radius: 6px; margin: 2px; }\n"
        "QScrollBar::handle:horizontal:hover { background: %7; }\n"
        "/* === Panel lists (Scenes, Sources, Lower Third) === */\n"
        "QListWidget#panelList { background: %3; border: 1px solid %4; border-radius: 10px; padding: 6px; outline: none; spacing: 0; }\n"
        "QListWidget#panelList::item { background: rgba(255, 255, 255, 0.03); border: 1px solid rgba(255, 255, 255, 0.08); padding: 0; margin: 0 0 4px 0; border-radius: 8px; min-height: 48px; }\n"
        "QListWidget#panelList::item:hover { background: %7; border: 1px solid %8; }\n"
        "QListWidget#panelList::item:selected { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %8, stop:1 %9); color: %1; }\n"
        "QListWidget#panelList::item:selected:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %9, stop:1 %9); color: %1; border: 1px solid %9; }\n"
        "QLabel#panelListItemLabel { color: %5; padding: 0 6px; font-weight: 500; }\n"
        "QPushButton#panelListItemIconBtn { border: 1px solid transparent; background: transparent; border-radius: 6px; padding: 4px; }\n"
        "QPushButton#panelListItemIconBtn:hover { background: %7; border-color: %4; }\n"
        "QScrollArea#panelScrollArea { background: %3; border: 1px solid %4; border-radius: 10px; padding: 4px; outline: none; }\n"
        "QDockWidget > QWidget { background: %2; border: 1px solid rgba(255, 255, 255, 0.06); border-top: none; border-bottom-left-radius: 12px; border-bottom-right-radius: 12px; margin: 0; }\n"
        "QMainWindow::separator { background: %4; width: 1px; height: 1px; }\n"
        "QSplitter::handle { background: %4; }\n"
        "QSplitter::handle:hover { background: %8; }\n"
        "/* === Menu === */\n"
        "QMenu { background: %2; color: %5; border: 1px solid %4; border-radius: 10px; padding: 4px; }\n"
        "QMenu::item { padding: 8px 20px; border-radius: 6px; }\n"
        "QMenu::item:selected { background: %8; color: %1; }\n"
        "/* === Status bar === */\n"
        "QStatusBar { background: %2; color: %6; border-top: 1px solid %4; padding: 8px 12px; }\n"
        "/* === Labels === */\n"
        "QLabel { color: %5; background: transparent; }\n"
        "/* === Progress bar === */\n"
        "QProgressBar { border: 1px solid %4; border-radius: 6px; background: %3; text-align: center; font-weight: bold; }\n"
        "QProgressBar::chunk { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %8, stop:1 %9); border-radius: 4px; }\n"
        "/* === Menu bar === */\n"
        "QMenuBar { background: %2; color: %5; border-bottom: 1px solid %4; padding: 4px; }\n"
        "QMenuBar::item { padding: 6px 12px; border-radius: 6px; }\n"
        "QMenuBar::item:selected { background: %7; color: %8; }\n"
        "/* === Keyboard focus polish === */\n"
        "QPushButton:focus, QLineEdit:focus, QComboBox:focus, QListWidget:focus, QSpinBox:focus, QDoubleSpinBox:focus, QTextEdit:focus, QPlainTextEdit:focus { border: 1px solid %8; }\n"
        "/* === Custom IDs === */\n"
        "QLabel#sourceTypeLabel { color: %8; }\n"
        "QLabel#settingsNote { color: #e0af68; padding: 12px; background: rgba(36, 40, 59, 0.4); border: 1px solid rgba(224, 175, 104, 0.3); border-radius: 10px; }\n"
        "QLabel#streamHint { color: %6; font-size: 11px; }\n"
        "QLabel#goLiveHint { color: %9; font-size: 11px; font-weight: 600; }\n"
        "QLabel#durationLabel { color: #a9b1d6; font-weight: 700; letter-spacing: 0.4px; }\n"
    ).arg(c.bg, c.surface, c.surface2, c.border, c.text, c.textMuted, c.hover, c.accent, c.accentHover);
}

/**
 * Returns the global application stylesheet for the given theme.
 * Theme ids: "default", "pink", "light", "blue", "green".
 * Apply via QApplication::setStyleSheet(getApplicationStyleSheet(themeId));
 */
inline QString getApplicationStyleSheet(const QString& themeId = QStringLiteral("nebula")) {
    return buildThemeStyleSheet(themeColors(themeId));
}

/** 
 * Centralized color store for QPainter-based components.
 * Widgets like InteractivePreviewWidget can use this to match the global theme.
 */
class StyleManager {
public:
    static QString currentThemeId() { return m_currentThemeId; }
    static void setCurrentThemeId(const QString& id) { m_currentThemeId = id; }
    static ThemeColors currentColors() { return themeColors(m_currentThemeId); }

private:
    static inline QString m_currentThemeId = QStringLiteral("nebula");
};

/** List of theme ids for the Theme combo in Settings. */
inline QStringList themeIds() {
    return { QStringLiteral("nebula"), QStringLiteral("sunset"), QStringLiteral("light"), QStringLiteral("blue") };
}

/** Display name for each theme id. */
inline QString themeDisplayName(const QString& themeId) {
    if (themeId == QLatin1String("sunset")) return QStringLiteral("Sunset Vibe");
    if (themeId == QLatin1String("light")) return QStringLiteral("Minimal Light Vibe");
    if (themeId == QLatin1String("blue")) return QStringLiteral("Cobalt Vibe");
    return QStringLiteral("Nebula Glo (Recommended)");
}

} // namespace UI
