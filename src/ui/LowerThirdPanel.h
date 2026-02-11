#pragma once

#include <QWidget>
#include <QLineEdit>
#include <QTextEdit>
#include <QComboBox>
#include <QPushButton>
#include <QCheckBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QGroupBox>
#include <QSlider>
#include <QListWidget>
#include <QDialog>

namespace UI {

/**
 * @brief Data structure for a single lower third
 */
struct LowerThirdItem {
    QString id;
    QString name;
    QString mainText;
    QString subtitle;
    /** Template: classic, minimal, banner, split, full-width, corner-stripe, pill */
    QString templateId = "classic";
    QString position = "lower-left";
    QString animation = "slide-left";
    int durationMs = 500;
    double showTimeSec = 5.0;
    bool enabledForProgram = false; // If true, shows on main program/recording; if false, only in preview
    
    // Text colors
    QColor mainColor = Qt::white;
    QColor subtitleColor = QColor("#cccccc");
    
    // Background styling
    QColor backgroundColor = QColor("#1a1a1a");
    int backgroundOpacity = 80;
    bool useGradient = false;
    QColor gradientColor1 = QColor("#1a1a1a");
    QColor gradientColor2 = QColor("#2a2a2a");
    QString gradientDirection = "horizontal"; // horizontal, vertical, diagonal
    QString backgroundImagePath;
    int backgroundImageOpacity = 100;
    
    // Padding
    int paddingLeft = 20;
    int paddingRight = 20;
    int paddingTop = 10;
    int paddingBottom = 10;
    
    // Logo
    QString logoPath;
    QString logoPosition = "left"; // left, right, center
    int logoWidth = 60;
    int logoHeight = 60;
    int logoOpacity = 100;
    
    // Highlight/Border
    bool useHighlight = false;
    QColor highlightColor = QColor("#00ff00");
    int highlightThickness = 3;
    QString highlightPosition = "left"; // left, right, top, bottom, all
    
    // Social Media Icons
    QStringList socialIcons; // e.g., ["twitter:@handle", "youtube:channel", "instagram:@user"]
    int socialIconSize = 24;
    QString socialIconsPosition = "bottom-right"; // bottom-left, bottom-right, top-right, etc.
};

/**
 * @brief Advanced settings dialog for lower third
 */
class LowerThirdSettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit LowerThirdSettingsDialog(LowerThirdItem* item, QWidget* parent = nullptr);
    
    void applyChanges();

private:
    LowerThirdItem* m_item = nullptr;
    
    // Text Content
    QLineEdit* m_nameEdit = nullptr;
    QLineEdit* m_mainTextEdit = nullptr;
    QLineEdit* m_subtitleEdit = nullptr;
    
    // Template (applies layout + animation preset)
    QComboBox* m_templateCombo = nullptr;
    
    // Position & Animation
    QComboBox* m_positionCombo = nullptr;
    QComboBox* m_animationCombo = nullptr;
    QSpinBox* m_durationSpin = nullptr;
    QDoubleSpinBox* m_showTimeSpin = nullptr;
    
    // Colors
    QPushButton* m_mainColorBtn = nullptr;
    QPushButton* m_subtitleColorBtn = nullptr;
    QPushButton* m_bgColorBtn = nullptr;
    QSlider* m_bgOpacitySlider = nullptr;
    
    // Gradient
    QCheckBox* m_useGradientCheck = nullptr;
    QPushButton* m_gradient1Btn = nullptr;
    QPushButton* m_gradient2Btn = nullptr;
    QComboBox* m_gradientDirectionCombo = nullptr;
    
    // Background Image
    QLineEdit* m_bgImageEdit = nullptr;
    QPushButton* m_bgImageBrowseBtn = nullptr;
    QSlider* m_bgImageOpacitySlider = nullptr;
    
    // Padding
    QSpinBox* m_paddingLeftSpin = nullptr;
    QSpinBox* m_paddingRightSpin = nullptr;
    QSpinBox* m_paddingTopSpin = nullptr;
    QSpinBox* m_paddingBottomSpin = nullptr;
    
    // Logo
    QLineEdit* m_logoEdit = nullptr;
    QPushButton* m_logoBrowseBtn = nullptr;
    QComboBox* m_logoPositionCombo = nullptr;
    QSpinBox* m_logoWidthSpin = nullptr;
    QSpinBox* m_logoHeightSpin = nullptr;
    QSlider* m_logoOpacitySlider = nullptr;
    
    // Highlight
    QCheckBox* m_useHighlightCheck = nullptr;
    QPushButton* m_highlightColorBtn = nullptr;
    QSpinBox* m_highlightThicknessSpin = nullptr;
    QComboBox* m_highlightPositionCombo = nullptr;
    
    // Social Media
    QListWidget* m_socialIconsList = nullptr;
    QPushButton* m_addSocialBtn = nullptr;
    QPushButton* m_removeSocialBtn = nullptr;
    QSpinBox* m_socialIconSizeSpin = nullptr;
    QComboBox* m_socialPositionCombo = nullptr;
    
    void setupUI();
    void loadValues();
    void onTemplateChanged(int index);
    void onBrowseLogo();
    void onBrowseBackgroundImage();
    void onAddSocialIcon();
    void onRemoveSocialIcon();
};

/**
 * @brief Lower Third panel for managing multiple text overlays
 * 
 * Provides:
 * - List of lower third presets
 * - Play button for each item
 * - Quick text editing (single click)
 * - Advanced settings (double click)
 * - Add/Remove items
 */
class LowerThirdPanel : public QWidget {
    Q_OBJECT

public:
    explicit LowerThirdPanel(QWidget* parent = nullptr);
    ~LowerThirdPanel();

    /**
     * @brief Get current lower third item
     */
    LowerThirdItem* getCurrentItem();
    
    /**
     * @brief Get all lower third items
     */
    QList<LowerThirdItem*> getAllItems() const { return m_items; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void lowerThirdPlayed(const QString& id);
    void lowerThirdStopped(const QString& id);
    void lowerThirdChanged(const QString& id);
    void lowerThirdProgramStateChanged(const QString& id, bool enabledForProgram);

private slots:
    void onAddItem();
    void onRemoveItem();
    void onItemClicked(QListWidgetItem* item);
    void onItemDoubleClicked(QListWidgetItem* item);
    void onPlayItem(const QString& itemId);
    void onToggleProgramState(const QString& itemId, bool enabled);

private:
    // Item list
    QListWidget* m_itemList = nullptr;
    QList<LowerThirdItem*> m_items;
    LowerThirdItem* m_currentItem = nullptr;
    QString m_activeItemId;
    QString m_hoveredItemId;
    int m_nextItemId = 1;
    
    // Buttons
    QPushButton* m_addButton = nullptr;
    QPushButton* m_removeButton = nullptr;
    
    void setupUI();
    void refreshList();
    void updateRowVisualStates();
    void createDefaultItems();
    LowerThirdItem* findItem(const QString& id);
};

} // namespace UI
