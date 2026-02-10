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
    const int ListItemPadding = 6;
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

/** Shared styles for dock panel content (one place = consistent, clean look). */
namespace PanelStyles {
    /** Content area (list or scroll): background, border, radius, padding. */
    inline QString contentBox() {
        return QStringLiteral("background: #24283b; border: 1px solid #414868; border-radius: 6px; padding: 4px; outline: none;");
    }
    /** List items: no extra padding/margin so rows align. */
    inline QString listItemBase() {
        return QStringLiteral("padding: 0; margin: 0; border-radius: 4px; min-height: 36px;");
    }
    /** Hint text below content (info label). */
    inline QString infoLabel() {
        return QStringLiteral("color: #565f89; font-size: 11px; padding: 8px;");
    }
    /** Add/Remove buttons in dock panels (icon + text). */
    inline QString dockButton() {
        return QStringLiteral("QPushButton { padding: 6px 10px; }");
    }
}

/**
 * Returns the global application stylesheet for a consistent, modern dark theme.
 * Apply via QApplication::setStyleSheet(getApplicationStyleSheet());
 */
inline QString getApplicationStyleSheet() {
    return R"(
        /* === Base === */
        QWidget {
            background-color: #1a1b26;
            color: #c0caf5;
            font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
            font-size: 13px;
        }
        QMainWindow { background-color: #1a1b26; }

        /* === Dock widgets: simple, consistent, clean === */
        QDockWidget {
            font-weight: 600;
            font-size: 12px;
            color: #c0caf5;
            background: #24283b;
            border: 1px solid #414868;
            border-radius: 6px;
            titlebar-close-icon: none;
            titlebar-normal-icon: none;
        }
        QDockWidget::title {
            background: #24283b;
            color: #a9b1d6;
            padding: 0 12px;
            min-height: 32px;
            border: 1px solid #414868;
            border-bottom: none;
            border-top-left-radius: 6px;
            border-top-right-radius: 6px;
        }
        QDockWidget::close-button, QDockWidget::float-button {
            background: transparent;
            border: none;
            border-radius: 4px;
            width: 20px;
            height: 20px;
            subcontrol-position: right center;
            subcontrol-origin: margin;
            margin-right: 4px;
        }
        QDockWidget::close-button:hover, QDockWidget::float-button:hover {
            background: #363b54;
        }

        /* === Toolbar === */
        QToolBar {
            background: #24283b;
            border: none;
            border-bottom: 1px solid #414868;
            spacing: 8px;
            padding: 6px 10px;
            min-height: 44px;
        }
        QToolBar::separator { background: #414868; width: 1px; margin: 2px 6px; min-width: 1px; max-width: 1px; }
        QToolBar QPushButton { min-height: 32px; padding: 6px 12px; }

        /* === Buttons === */
        QPushButton {
            background: #24283b;
            color: #c0caf5;
            border: 1px solid #414868;
            border-radius: 6px;
            padding: 6px 12px;
            font-weight: 500;
            min-height: 20px;
        }
        QPushButton:hover {
            background: #414868;
            border-color: #7aa2f7;
            color: #7aa2f7;
        }
        QPushButton:pressed {
            background: #565f89;
        }
        QPushButton:disabled {
            background: #1f2335;
            color: #565f89;
            border-color: #363b54;
        }
        QPushButton:checked {
            background: #7aa2f7;
            color: #1a1b26;
            border-color: #7aa2f7;
        }

        /* === List widgets === */
        QListWidget {
            background: #24283b;
            border: 1px solid #414868;
            border-radius: 6px;
            padding: 6px;
            outline: none;
        }
        QListWidget::item {
            padding: 6px 8px;
            border-radius: 4px;
            margin: 2px 0;
        }
        QListWidget::item:hover {
            background: #363b54;
        }
        QListWidget::item:selected {
            background: #7aa2f7;
            color: #1a1b26;
        }

        /* === Inputs === */
        QLineEdit, QSpinBox, QDoubleSpinBox {
            background: #24283b;
            color: #c0caf5;
            border: 1px solid #414868;
            border-radius: 6px;
            padding: 6px 8px;
            selection-background-color: #7aa2f7;
        }
        QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus {
            border-color: #7aa2f7;
        }
        QComboBox {
            background: #24283b;
            color: #c0caf5;
            border: 1px solid #414868;
            border-radius: 6px;
            padding: 6px 10px;
            min-height: 22px;
        }
        QComboBox:hover { border-color: #7aa2f7; }
        QComboBox::drop-down {
            border: none;
            width: 24px;
            background: transparent;
        }

        /* === Group boxes === */
        QGroupBox {
            font-weight: 600;
            border: 1px solid #414868;
            border-radius: 8px;
            margin-top: 8px;
            padding: 8px 8px 8px 8px;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            subcontrol-position: top left;
            left: 8px;
            padding: 0 6px;
            color: #a9b1d6;
        }

        /* === Tab widget === */
        QTabWidget::pane {
            border: 1px solid #414868;
            border-radius: 6px;
            top: -1px;
            background: #24283b;
        }
        QTabBar::tab {
            background: #1f2335;
            color: #a9b1d6;
            padding: 6px 12px;
            margin-right: 2px;
            border-top-left-radius: 6px;
            border-top-right-radius: 6px;
        }
        QTabBar::tab:selected {
            background: #24283b;
            color: #7aa2f7;
        }

        /* === Sliders === */
        QSlider::groove:horizontal {
            height: 6px;
            background: #414868;
            border-radius: 3px;
        }
        QSlider::handle:horizontal {
            background: #7aa2f7;
            width: 14px;
            margin: -4px 0;
            border-radius: 7px;
        }
        QSlider::handle:horizontal:hover { background: #89b4fa; }

        /* === Scroll bars === */
        QScrollBar:vertical {
            background: #1f2335;
            width: 10px;
            border-radius: 5px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: #414868;
            min-height: 30px;
            border-radius: 5px;
        }
        QScrollBar::handle:vertical:hover { background: #565f89; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }

        /* === Menu === */
        QMenu {
            background: #24283b;
            color: #c0caf5;
            border: 1px solid #414868;
            border-radius: 6px;
        }
        QMenu::item:selected { background: #7aa2f7; color: #1a1b26; }

        /* === Status bar === */
        QStatusBar {
            background: #24283b;
            color: #a9b1d6;
            border-top: 1px solid #414868;
            padding: 6px 8px;
        }

        /* === Dialog === */
        QDialog {
            background: #1a1b26;
        }
        QDialogButtonBox QPushButton { min-width: 80px; }

        /* === Labels === */
        QLabel { color: #c0caf5; }

        /* === Progress bar === */
        QProgressBar {
            border: 1px solid #414868;
            border-radius: 4px;
            background: #24283b;
            text-align: center;
        }
        QProgressBar::chunk {
            background: qlineargradient(x1:0, y1:1, x2:0, y2:0,
                stop:0 #9ece6a, stop:0.6 #e0af68, stop:1 #f7768e);
            border-radius: 3px;
        }

        /* === Menu bar === */
        QMenuBar {
            background: #24283b;
            color: #c0caf5;
            border-bottom: 1px solid #414868;
        }
        QMenuBar::item:selected { background: #7aa2f7; color: #1a1b26; }
    )";
}

} // namespace UI
