#include "LowerThirdPanel.h"
#include "AppIcons.h"
#include "AppStyle.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QScrollArea>
#include <QFontDialog>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QInputDialog>
#include <QTabWidget>
#include <QTimer>
#include <QUuid>
#include <QDebug>
#include <QSizePolicy>
#include <QEvent>

namespace UI {

//=============================================================================
// Template presets: different layout, animation, and style
//=============================================================================
static void applyTemplatePreset(LowerThirdItem* item, const QString& templateId) {
    item->templateId = templateId;
    if (templateId == "classic") {
        item->position = "lower-left";
        item->animation = "slide-left";
        item->durationMs = 500;
        item->paddingLeft = 36;
        item->paddingRight = 36;
        item->paddingTop = 20;
        item->paddingBottom = 20;
        item->backgroundColor = QColor("#1a4a6e");
        item->backgroundOpacity = 94;
        item->useGradient = false;
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#c8e4f0");
        item->useHighlight = true;
        item->highlightColor = QColor("#00d4ff");
        item->highlightThickness = 5;
        item->highlightPosition = "left";
    } else if (templateId == "minimal") {
        item->position = "lower-left";
        item->animation = "scale-in";
        item->durationMs = 400;
        item->paddingLeft = 32;
        item->paddingRight = 32;
        item->paddingTop = 16;
        item->paddingBottom = 16;
        item->backgroundColor = QColor("#2d2d2d");
        item->backgroundOpacity = 92;
        item->useGradient = false;
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#b0b0b0");
        item->useHighlight = false;
    } else if (templateId == "banner") {
        item->position = "lower-center";
        item->animation = "slide-bottom";
        item->durationMs = 450;
        item->paddingLeft = 56;
        item->paddingRight = 56;
        item->paddingTop = 24;
        item->paddingBottom = 24;
        item->backgroundColor = QColor("#0d0d0d");
        item->backgroundOpacity = 96;
        item->useGradient = true;
        item->gradientColor1 = QColor("#1a1a1a");
        item->gradientColor2 = QColor("#333");
        item->gradientDirection = "horizontal";
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#d0d0d0");
        item->useHighlight = true;
        item->highlightColor = QColor("#ff6600");
        item->highlightThickness = 4;
        item->highlightPosition = "bottom";
    } else if (templateId == "split") {
        item->position = "lower-left";
        item->animation = "wipe-right";
        item->durationMs = 500;
        item->paddingLeft = 40;
        item->paddingRight = 40;
        item->paddingTop = 22;
        item->paddingBottom = 22;
        item->backgroundColor = QColor("#16213e");
        item->backgroundOpacity = 92;
        item->useGradient = false;
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#b0b8d0");
        item->useHighlight = true;
        item->highlightColor = QColor("#e94560");
        item->highlightThickness = 5;
        item->highlightPosition = "left";
    } else if (templateId == "full-width") {
        item->position = "lower-center";
        item->animation = "slide-bottom";
        item->durationMs = 500;
        item->paddingLeft = 72;
        item->paddingRight = 72;
        item->paddingTop = 26;
        item->paddingBottom = 26;
        item->backgroundColor = QColor("#0f3460");
        item->backgroundOpacity = 94;
        item->useGradient = true;
        item->gradientColor1 = QColor("#0f3460");
        item->gradientColor2 = QColor("#1a4a7a");
        item->gradientDirection = "horizontal";
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#a8c8d8");
        item->useHighlight = true;
        item->highlightColor = QColor("#00ff88");
        item->highlightThickness = 3;
        item->highlightPosition = "top";
    } else if (templateId == "corner-stripe") {
        item->position = "lower-left";
        item->animation = "slide-left";
        item->durationMs = 400;
        item->paddingLeft = 34;
        item->paddingRight = 34;
        item->paddingTop = 18;
        item->paddingBottom = 18;
        item->backgroundColor = QColor("#2c1810");
        item->backgroundOpacity = 92;
        item->useGradient = false;
        item->mainColor = QColor("#ffd700");
        item->subtitleColor = QColor("#f0e0b0");
        item->useHighlight = true;
        item->highlightColor = QColor("#ff8c00");
        item->highlightThickness = 6;
        item->highlightPosition = "left";
    } else if (templateId == "pill") {
        item->position = "lower-right";
        item->animation = "slide-right";
        item->durationMs = 350;
        item->paddingLeft = 36;
        item->paddingRight = 36;
        item->paddingTop = 18;
        item->paddingBottom = 18;
        item->backgroundColor = QColor("#1b5e20");
        item->backgroundOpacity = 92;
        item->useGradient = false;
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#d8ecd8");
        item->useHighlight = false;
    } else if (templateId == "glass") {
        item->position = "lower-left";
        item->animation = "fade";
        item->durationMs = 450;
        item->paddingLeft = 40;
        item->paddingRight = 40;
        item->paddingTop = 20;
        item->paddingBottom = 20;
        item->backgroundColor = QColor("#e8f0f8");
        item->backgroundOpacity = 42;
        item->useGradient = true;
        item->gradientColor1 = QColor("#ffffff");
        item->gradientColor2 = QColor("#c0d8f0");
        item->gradientDirection = "horizontal";
        item->mainColor = QColor("#1a1a2e");
        item->subtitleColor = QColor("#4a5568");
        item->useHighlight = true;
        item->highlightColor = QColor("#ffffff");
        item->highlightThickness = 1;
        item->highlightPosition = "left";
    } else if (templateId == "neon") {
        item->position = "lower-left";
        item->animation = "slide-left";
        item->durationMs = 400;
        item->paddingLeft = 38;
        item->paddingRight = 38;
        item->paddingTop = 20;
        item->paddingBottom = 20;
        item->backgroundColor = QColor("#0a0a12");
        item->backgroundOpacity = 95;
        item->useGradient = false;
        item->mainColor = QColor("#00ffff");
        item->subtitleColor = QColor("#b0e0ff");
        item->useHighlight = true;
        item->highlightColor = QColor("#00ffff");
        item->highlightThickness = 6;
        item->highlightPosition = "left";
    } else if (templateId == "geometric") {
        item->position = "lower-left";
        item->animation = "slide-left";
        item->durationMs = 450;
        item->paddingLeft = 44;
        item->paddingRight = 44;
        item->paddingTop = 22;
        item->paddingBottom = 22;
        item->backgroundColor = QColor("#2d1b4e");
        item->backgroundOpacity = 94;
        item->useGradient = true;
        item->gradientColor1 = QColor("#3d2b5e");
        item->gradientColor2 = QColor("#1a0a2e");
        item->gradientDirection = "horizontal";
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#d0c0e8");
        item->useHighlight = true;
        item->highlightColor = QColor("#a855f7");
        item->highlightThickness = 4;
        item->highlightPosition = "left";
    } else if (templateId == "floating") {
        item->position = "lower-center";
        item->animation = "scale-in";
        item->durationMs = 500;
        item->paddingLeft = 48;
        item->paddingRight = 48;
        item->paddingTop = 24;
        item->paddingBottom = 24;
        item->backgroundColor = QColor("#1e293b");
        item->backgroundOpacity = 92;
        item->useGradient = true;
        item->gradientColor1 = QColor("#334155");
        item->gradientColor2 = QColor("#0f172a");
        item->gradientDirection = "vertical";
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#94a3b8");
        item->useHighlight = false;
    } else if (templateId == "stripe") {
        item->position = "lower-left";
        item->animation = "wipe-right";
        item->durationMs = 480;
        item->paddingLeft = 42;
        item->paddingRight = 42;
        item->paddingTop = 20;
        item->paddingBottom = 20;
        item->backgroundColor = QColor("#1a1a2e");
        item->backgroundOpacity = 94;
        item->useGradient = false;
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#a0aec0");
        item->useHighlight = true;
        item->highlightColor = QColor("#f59e0b");
        item->highlightThickness = 12;
        item->highlightPosition = "left";
    } else if (templateId == "duotone") {
        item->position = "lower-left";
        item->animation = "slide-left";
        item->durationMs = 450;
        item->paddingLeft = 40;
        item->paddingRight = 40;
        item->paddingTop = 22;
        item->paddingBottom = 22;
        item->backgroundColor = QColor("#0f0f0f");
        item->backgroundOpacity = 96;
        item->useGradient = true;
        item->gradientColor1 = QColor("#dc2626");
        item->gradientColor2 = QColor("#1f2937");
        item->gradientDirection = "horizontal";
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#fca5a5");
        item->useHighlight = false;
    } else if (templateId == "premium-glow") {
        item->position = "lower-left";
        item->animation = "slide-left";
        item->durationMs = 600;
        item->paddingLeft = 50;
        item->paddingRight = 50;
        item->paddingTop = 25;
        item->paddingBottom = 25;
        item->backgroundColor = QColor("#0f172a");
        item->backgroundOpacity = 85;
        item->useGradient = true;
        item->gradientColor1 = QColor("#1e293b");
        item->gradientColor2 = QColor("#0f172a");
        item->gradientDirection = "horizontal";
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#38bdf8"); // Sky blue
        item->useHighlight = true;
        item->highlightColor = QColor("#bb9af7"); // Purple glow
        item->highlightThickness = 2;
        item->highlightPosition = "all";
    } else {
        // default fallback
        item->position = "lower-left";
        item->animation = "slide-left";
        item->durationMs = 500;
    }
}

//=============================================================================
// LowerThirdSettingsDialog Implementation
//=============================================================================

LowerThirdSettingsDialog::LowerThirdSettingsDialog(LowerThirdItem* item, QWidget* parent)
    : QDialog(parent)
    , m_item(item)
{
    setWindowTitle("Lower Third Settings: " + item->name);
    setMinimumSize(700, 700);
    setupUI();
    loadValues();
}

void LowerThirdSettingsDialog::setupUI() {
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(8);
    
    QLabel* titleLabel = new QLabel("Lower Third Settings");
    titleLabel->setStyleSheet("font-size: 15px; font-weight: 700; padding: 8px; color: #bb9af7; letter-spacing: 0.5px;");
    mainLayout->addWidget(titleLabel);
    
    // Use tabs for organization
    QTabWidget* tabs = new QTabWidget();
    tabs->setStyleSheet("QTabWidget::pane { border: 1px solid rgba(65, 72, 104, 0.4); background: rgba(36, 40, 59, 0.4); }");
    
    // ===== TAB 1: Content & Text =====
    QWidget* contentTab = new QWidget();
    QVBoxLayout* contentLayout = new QVBoxLayout(contentTab);
    
    // Template selector (layout + animation style)
    QGroupBox* templateGroup = new QGroupBox("Template");
    QFormLayout* templateForm = new QFormLayout(templateGroup);
    m_templateCombo = new QComboBox();
    m_templateCombo->addItem("Classic – Box, slide from left", "classic");
    m_templateCombo->addItem("Minimal – Compact pill, scale in", "minimal");
    m_templateCombo->addItem("Banner – Full-width bar, slide up", "banner");
    m_templateCombo->addItem("Split – Two-tone, wipe right", "split");
    m_templateCombo->addItem("Full-width – Wide gradient bar", "full-width");
    m_templateCombo->addItem("Corner stripe – Accent line", "corner-stripe");
    m_templateCombo->addItem("Pill – Rounded, slide from right", "pill");
    m_templateCombo->addItem("Glass – Frosted, light gradient", "glass");
    m_templateCombo->addItem("Neon – Dark + bright accent", "neon");
    m_templateCombo->addItem("Geometric – Angled shape", "geometric");
    m_templateCombo->addItem("Floating – Card, large radius", "floating");
    m_templateCombo->addItem("Stripe – Bold accent bar", "stripe");
    m_templateCombo->addItem("Duotone – Editorial two-tone", "duotone");
    m_templateCombo->addItem("Premium Glow – High-end dark theme", "premium-glow");
    m_templateCombo->setToolTip("Choose a template to apply layout, position, and animation style. You can still edit details below.");
    connect(m_templateCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &LowerThirdSettingsDialog::onTemplateChanged);
    templateForm->addRow("Style:", m_templateCombo);
    contentLayout->addWidget(templateGroup);
    
    QGroupBox* textGroup = new QGroupBox("Text Content");
    QFormLayout* textForm = new QFormLayout(textGroup);
    textForm->setSpacing(10);
    
    m_nameEdit = new QLineEdit();
    m_nameEdit->setPlaceholderText("Name for this preset");
    textForm->addRow("Preset Name:", m_nameEdit);
    
    m_mainTextEdit = new QLineEdit();
    m_mainTextEdit->setPlaceholderText("Main text (e.g., name, title)");
    textForm->addRow("Main Text:", m_mainTextEdit);
    
    m_subtitleEdit = new QLineEdit();
    m_subtitleEdit->setPlaceholderText("Subtitle (e.g., job title, location)");
    textForm->addRow("Subtitle:", m_subtitleEdit);
    
    contentLayout->addWidget(textGroup);
    
    // Position & Animation
    QGroupBox* displayGroup = new QGroupBox("Position & Animation");
    QFormLayout* displayForm = new QFormLayout(displayGroup);
    displayForm->setSpacing(10);
    
    m_positionCombo = new QComboBox();
    m_positionCombo->addItem("Lower Left", "lower-left");
    m_positionCombo->addItem("Lower Center", "lower-center");
    m_positionCombo->addItem("Lower Right", "lower-right");
    m_positionCombo->addItem("Center", "center");
    m_positionCombo->addItem("Upper Left", "upper-left");
    m_positionCombo->addItem("Upper Center", "upper-center");
    m_positionCombo->addItem("Upper Right", "upper-right");
    displayForm->addRow("Position:", m_positionCombo);
    
    m_animationCombo = new QComboBox();
    m_animationCombo->addItem("Slide In Left", "slide-left");
    m_animationCombo->addItem("Slide In Right", "slide-right");
    m_animationCombo->addItem("Slide In Bottom", "slide-bottom");
    m_animationCombo->addItem("Slide In Top", "slide-top");
    m_animationCombo->addItem("Scale In", "scale-in");
    m_animationCombo->addItem("Bounce In", "bounce");
    m_animationCombo->addItem("Wipe Right", "wipe-right");
    m_animationCombo->addItem("Wipe Left", "wipe-left");
    m_animationCombo->addItem("Fade In", "fade");
    m_animationCombo->addItem("None", "none");
    displayForm->addRow("Animation:", m_animationCombo);
    
    m_durationSpin = new QSpinBox();
    m_durationSpin->setRange(100, 3000);
    m_durationSpin->setSuffix(" ms");
    m_durationSpin->setSingleStep(100);
    displayForm->addRow("Animation Duration:", m_durationSpin);
    
    m_showTimeSpin = new QDoubleSpinBox();
    m_showTimeSpin->setRange(0.5, 60.0);
    m_showTimeSpin->setSuffix(" sec");
    m_showTimeSpin->setSingleStep(0.5);
    m_showTimeSpin->setDecimals(1);
    displayForm->addRow("Display Duration:", m_showTimeSpin);
    
    contentLayout->addWidget(displayGroup);
    contentLayout->addStretch();
    tabs->addTab(contentTab, "📝 Content");
    
    // ===== TAB 2: Colors & Style =====
    QWidget* styleTab = new QWidget();
    QVBoxLayout* styleLayout = new QVBoxLayout(styleTab);
    
    QGroupBox* colorsGroup = new QGroupBox("Text Colors");
    QFormLayout* colorsForm = new QFormLayout(colorsGroup);
    
    m_mainColorBtn = new QPushButton("Choose Color");
    m_mainColorBtn->setMinimumHeight(32);
    connect(m_mainColorBtn, &QPushButton::clicked, this, [this]() {
        QColor color = QColorDialog::getColor(m_item->mainColor, this, "Main Text Color");
        if (color.isValid()) {
            m_item->mainColor = color;
            m_mainColorBtn->setStyleSheet(QString("background-color: %1; color: %2;")
                .arg(color.name()).arg(color.lightness() > 128 ? "black" : "white"));
        }
    });
    colorsForm->addRow("Main Text:", m_mainColorBtn);
    
    m_subtitleColorBtn = new QPushButton("Choose Color");
    m_subtitleColorBtn->setMinimumHeight(32);
    connect(m_subtitleColorBtn, &QPushButton::clicked, this, [this]() {
        QColor color = QColorDialog::getColor(m_item->subtitleColor, this, "Subtitle Color");
        if (color.isValid()) {
            m_item->subtitleColor = color;
            m_subtitleColorBtn->setStyleSheet(QString("background-color: %1; color: %2;")
                .arg(color.name()).arg(color.lightness() > 128 ? "black" : "white"));
        }
    });
    colorsForm->addRow("Subtitle:", m_subtitleColorBtn);
    
    styleLayout->addWidget(colorsGroup);
    
    // Background Color & Gradient
    QGroupBox* bgGroup = new QGroupBox("Background");
    QVBoxLayout* bgLayout = new QVBoxLayout(bgGroup);
    
    QFormLayout* bgForm = new QFormLayout();
    
    QHBoxLayout* solidColorLayout = new QHBoxLayout();
    m_bgColorBtn = new QPushButton("Solid Color");
    m_bgColorBtn->setMinimumHeight(32);
    connect(m_bgColorBtn, &QPushButton::clicked, this, [this]() {
        QColor color = QColorDialog::getColor(m_item->backgroundColor, this, "Background Color");
        if (color.isValid()) {
            m_item->backgroundColor = color;
            m_bgColorBtn->setStyleSheet(QString("background-color: %1; color: %2;")
                .arg(color.name()).arg(color.lightness() > 128 ? "black" : "white"));
        }
    });
    solidColorLayout->addWidget(m_bgColorBtn, 1);
    
    m_bgOpacitySlider = new QSlider(Qt::Horizontal);
    m_bgOpacitySlider->setRange(0, 100);
    QLabel* bgOpacityLabel = new QLabel("80%");
    connect(m_bgOpacitySlider, &QSlider::valueChanged, [bgOpacityLabel](int value) {
        bgOpacityLabel->setText(QString("%1%").arg(value));
    });
    solidColorLayout->addWidget(new QLabel("Opacity:"));
    solidColorLayout->addWidget(m_bgOpacitySlider, 2);
    solidColorLayout->addWidget(bgOpacityLabel);
    bgForm->addRow("Color:", solidColorLayout);
    
    bgLayout->addLayout(bgForm);
    
    // Gradient options
    m_useGradientCheck = new QCheckBox("Use Gradient Background");
    bgLayout->addWidget(m_useGradientCheck);
    
    QFormLayout* gradientForm = new QFormLayout();
    
    m_gradient1Btn = new QPushButton("Gradient Color 1");
    m_gradient1Btn->setMinimumHeight(32);
    connect(m_gradient1Btn, &QPushButton::clicked, this, [this]() {
        QColor color = QColorDialog::getColor(m_item->gradientColor1, this, "Gradient Color 1");
        if (color.isValid()) {
            m_item->gradientColor1 = color;
            m_gradient1Btn->setStyleSheet(QString("background-color: %1; color: %2;")
                .arg(color.name()).arg(color.lightness() > 128 ? "black" : "white"));
        }
    });
    gradientForm->addRow("Color 1:", m_gradient1Btn);
    
    m_gradient2Btn = new QPushButton("Gradient Color 2");
    m_gradient2Btn->setMinimumHeight(32);
    connect(m_gradient2Btn, &QPushButton::clicked, this, [this]() {
        QColor color = QColorDialog::getColor(m_item->gradientColor2, this, "Gradient Color 2");
        if (color.isValid()) {
            m_item->gradientColor2 = color;
            m_gradient2Btn->setStyleSheet(QString("background-color: %1; color: %2;")
                .arg(color.name()).arg(color.lightness() > 128 ? "black" : "white"));
        }
    });
    gradientForm->addRow("Color 2:", m_gradient2Btn);
    
    m_gradientDirectionCombo = new QComboBox();
    m_gradientDirectionCombo->addItem("Horizontal", "horizontal");
    m_gradientDirectionCombo->addItem("Vertical", "vertical");
    m_gradientDirectionCombo->addItem("Diagonal", "diagonal");
    gradientForm->addRow("Direction:", m_gradientDirectionCombo);
    
    bgLayout->addLayout(gradientForm);
    
    styleLayout->addWidget(bgGroup);
    
    // Padding
    QGroupBox* paddingGroup = new QGroupBox("Padding");
    QFormLayout* paddingForm = new QFormLayout(paddingGroup);
    
    m_paddingLeftSpin = new QSpinBox();
    m_paddingLeftSpin->setRange(0, 200);
    m_paddingLeftSpin->setSuffix(" px");
    paddingForm->addRow("Left:", m_paddingLeftSpin);
    
    m_paddingRightSpin = new QSpinBox();
    m_paddingRightSpin->setRange(0, 200);
    m_paddingRightSpin->setSuffix(" px");
    paddingForm->addRow("Right:", m_paddingRightSpin);
    
    m_paddingTopSpin = new QSpinBox();
    m_paddingTopSpin->setRange(0, 200);
    m_paddingTopSpin->setSuffix(" px");
    paddingForm->addRow("Top:", m_paddingTopSpin);
    
    m_paddingBottomSpin = new QSpinBox();
    m_paddingBottomSpin->setRange(0, 200);
    m_paddingBottomSpin->setSuffix(" px");
    paddingForm->addRow("Bottom:", m_paddingBottomSpin);
    
    styleLayout->addWidget(paddingGroup);
    styleLayout->addStretch();
    tabs->addTab(styleTab, "🎨 Colors & Style");
    
    // ===== TAB 3: Images & Logo =====
    QWidget* imagesTab = new QWidget();
    QVBoxLayout* imagesLayout = new QVBoxLayout(imagesTab);
    
    // Background Image
    QGroupBox* bgImageGroup = new QGroupBox("Background Image");
    QFormLayout* bgImageForm = new QFormLayout(bgImageGroup);
    
    QHBoxLayout* bgImageLayout = new QHBoxLayout();
    m_bgImageEdit = new QLineEdit();
    m_bgImageEdit->setPlaceholderText("No background image selected");
    m_bgImageEdit->setReadOnly(true);
    bgImageLayout->addWidget(m_bgImageEdit, 1);
    
    m_bgImageBrowseBtn = new QPushButton("Browse...");
    connect(m_bgImageBrowseBtn, &QPushButton::clicked, this, &LowerThirdSettingsDialog::onBrowseBackgroundImage);
    bgImageLayout->addWidget(m_bgImageBrowseBtn);
    bgImageForm->addRow("Image:", bgImageLayout);
    
    QHBoxLayout* bgImgOpacityLayout = new QHBoxLayout();
    m_bgImageOpacitySlider = new QSlider(Qt::Horizontal);
    m_bgImageOpacitySlider->setRange(0, 100);
    QLabel* bgImgOpacityLabel = new QLabel("100%");
    connect(m_bgImageOpacitySlider, &QSlider::valueChanged, [bgImgOpacityLabel](int value) {
        bgImgOpacityLabel->setText(QString("%1%").arg(value));
    });
    bgImgOpacityLayout->addWidget(m_bgImageOpacitySlider, 1);
    bgImgOpacityLayout->addWidget(bgImgOpacityLabel);
    bgImageForm->addRow("Opacity:", bgImgOpacityLayout);
    
    imagesLayout->addWidget(bgImageGroup);
    
    // Logo
    QGroupBox* logoGroup = new QGroupBox("Logo");
    QFormLayout* logoForm = new QFormLayout(logoGroup);
    
    QHBoxLayout* logoLayout = new QHBoxLayout();
    m_logoEdit = new QLineEdit();
    m_logoEdit->setPlaceholderText("No logo selected");
    m_logoEdit->setReadOnly(true);
    logoLayout->addWidget(m_logoEdit, 1);
    
    m_logoBrowseBtn = new QPushButton("Browse...");
    connect(m_logoBrowseBtn, &QPushButton::clicked, this, &LowerThirdSettingsDialog::onBrowseLogo);
    logoLayout->addWidget(m_logoBrowseBtn);
    logoForm->addRow("Logo File:", logoLayout);
    
    m_logoPositionCombo = new QComboBox();
    m_logoPositionCombo->addItem("Left", "left");
    m_logoPositionCombo->addItem("Center", "center");
    m_logoPositionCombo->addItem("Right", "right");
    logoForm->addRow("Position:", m_logoPositionCombo);
    
    QHBoxLayout* logoSizeLayout = new QHBoxLayout();
    m_logoWidthSpin = new QSpinBox();
    m_logoWidthSpin->setRange(20, 200);
    m_logoWidthSpin->setSuffix(" px");
    logoSizeLayout->addWidget(new QLabel("W:"));
    logoSizeLayout->addWidget(m_logoWidthSpin);
    
    m_logoHeightSpin = new QSpinBox();
    m_logoHeightSpin->setRange(20, 200);
    m_logoHeightSpin->setSuffix(" px");
    logoSizeLayout->addWidget(new QLabel("H:"));
    logoSizeLayout->addWidget(m_logoHeightSpin);
    logoForm->addRow("Size:", logoSizeLayout);
    
    QHBoxLayout* logoOpacityLayout = new QHBoxLayout();
    m_logoOpacitySlider = new QSlider(Qt::Horizontal);
    m_logoOpacitySlider->setRange(0, 100);
    QLabel* logoOpacityLabel = new QLabel("100%");
    connect(m_logoOpacitySlider, &QSlider::valueChanged, [logoOpacityLabel](int value) {
        logoOpacityLabel->setText(QString("%1%").arg(value));
    });
    logoOpacityLayout->addWidget(m_logoOpacitySlider, 1);
    logoOpacityLayout->addWidget(logoOpacityLabel);
    logoForm->addRow("Opacity:", logoOpacityLayout);
    
    imagesLayout->addWidget(logoGroup);
    imagesLayout->addStretch();
    tabs->addTab(imagesTab, "🖼️ Images & Logo");
    
    // ===== TAB 4: Highlight & Borders =====
    QWidget* highlightTab = new QWidget();
    QVBoxLayout* highlightLayout = new QVBoxLayout(highlightTab);
    
    QGroupBox* highlightGroup = new QGroupBox("Highlight/Border");
    QVBoxLayout* hlLayout = new QVBoxLayout(highlightGroup);
    
    m_useHighlightCheck = new QCheckBox("Enable Highlight Border");
    hlLayout->addWidget(m_useHighlightCheck);
    
    QFormLayout* hlForm = new QFormLayout();
    
    m_highlightColorBtn = new QPushButton("Highlight Color");
    m_highlightColorBtn->setMinimumHeight(32);
    connect(m_highlightColorBtn, &QPushButton::clicked, this, [this]() {
        QColor color = QColorDialog::getColor(m_item->highlightColor, this, "Highlight Color");
        if (color.isValid()) {
            m_item->highlightColor = color;
            m_highlightColorBtn->setStyleSheet(QString("background-color: %1; color: %2;")
                .arg(color.name()).arg(color.lightness() > 128 ? "black" : "white"));
        }
    });
    hlForm->addRow("Color:", m_highlightColorBtn);
    
    m_highlightThicknessSpin = new QSpinBox();
    m_highlightThicknessSpin->setRange(1, 20);
    m_highlightThicknessSpin->setSuffix(" px");
    hlForm->addRow("Thickness:", m_highlightThicknessSpin);
    
    m_highlightPositionCombo = new QComboBox();
    m_highlightPositionCombo->addItem("Left", "left");
    m_highlightPositionCombo->addItem("Right", "right");
    m_highlightPositionCombo->addItem("Top", "top");
    m_highlightPositionCombo->addItem("Bottom", "bottom");
    m_highlightPositionCombo->addItem("All Sides", "all");
    hlForm->addRow("Position:", m_highlightPositionCombo);
    
    hlLayout->addLayout(hlForm);
    highlightLayout->addWidget(highlightGroup);
    highlightLayout->addStretch();
    tabs->addTab(highlightTab, "✨ Highlight");
    
    // ===== TAB 5: Social Media =====
    QWidget* socialTab = new QWidget();
    QVBoxLayout* socialLayout = new QVBoxLayout(socialTab);
    
    QGroupBox* socialGroup = new QGroupBox("Social Media Icons");
    QVBoxLayout* socialGroupLayout = new QVBoxLayout(socialGroup);
    
    QLabel* socialInfo = new QLabel("Add social media icons (e.g., Twitter, Instagram, YouTube)");
    socialInfo->setStyleSheet("color: #7aa2f7; font-size: 11px; font-weight: 600;");
    socialInfo->setWordWrap(true);
    socialGroupLayout->addWidget(socialInfo);
    
    m_socialIconsList = new QListWidget();
    m_socialIconsList->setMinimumHeight(150);
    socialGroupLayout->addWidget(m_socialIconsList);
    
    QHBoxLayout* socialBtnLayout = new QHBoxLayout();
    m_addSocialBtn = new QPushButton();
    m_addSocialBtn->setIcon(AppIcons::plus());
    m_addSocialBtn->setIconSize(QSize(14, 14));
    m_addSocialBtn->setText("Add Icon");
    connect(m_addSocialBtn, &QPushButton::clicked, this, &LowerThirdSettingsDialog::onAddSocialIcon);
    socialBtnLayout->addWidget(m_addSocialBtn);
    
    m_removeSocialBtn = new QPushButton();
    m_removeSocialBtn->setIcon(AppIcons::minus());
    m_removeSocialBtn->setIconSize(QSize(14, 14));
    m_removeSocialBtn->setText("Remove");
    connect(m_removeSocialBtn, &QPushButton::clicked, this, &LowerThirdSettingsDialog::onRemoveSocialIcon);
    socialBtnLayout->addWidget(m_removeSocialBtn);
    socialBtnLayout->addStretch();
    socialGroupLayout->addLayout(socialBtnLayout);
    
    QFormLayout* socialOptionsForm = new QFormLayout();
    
    m_socialIconSizeSpin = new QSpinBox();
    m_socialIconSizeSpin->setRange(16, 64);
    m_socialIconSizeSpin->setSuffix(" px");
    socialOptionsForm->addRow("Icon Size:", m_socialIconSizeSpin);
    
    m_socialPositionCombo = new QComboBox();
    m_socialPositionCombo->addItem("Bottom Left", "bottom-left");
    m_socialPositionCombo->addItem("Bottom Right", "bottom-right");
    m_socialPositionCombo->addItem("Top Right", "top-right");
    m_socialPositionCombo->addItem("Top Left", "top-left");
    socialOptionsForm->addRow("Position:", m_socialPositionCombo);
    
    socialGroupLayout->addLayout(socialOptionsForm);
    
    socialLayout->addWidget(socialGroup);
    socialLayout->addStretch();
    tabs->addTab(socialTab, "📱 Social Media");
    
    mainLayout->addWidget(tabs, 1);
    
    // Buttons
    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttonBox->button(QDialogButtonBox::Ok)->setText("Apply");
    buttonBox->button(QDialogButtonBox::Cancel)->setText("Cancel");
    connect(buttonBox, &QDialogButtonBox::accepted, this, [this]() {
        applyChanges();
        accept();
    });
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);
}

void LowerThirdSettingsDialog::loadValues() {
    // Template (block signals to avoid applying preset when loading)
    if (m_templateCombo) {
        m_templateCombo->blockSignals(true);
        for (int i = 0; i < m_templateCombo->count(); i++) {
            if (m_templateCombo->itemData(i).toString() == m_item->templateId) {
                m_templateCombo->setCurrentIndex(i);
                break;
            }
        }
        m_templateCombo->blockSignals(false);
    }
    
    // Text content
    m_nameEdit->setText(m_item->name);
    m_mainTextEdit->setText(m_item->mainText);
    m_subtitleEdit->setText(m_item->subtitle);
    
    // Position & Animation
    for (int i = 0; i < m_positionCombo->count(); i++) {
        if (m_positionCombo->itemData(i).toString() == m_item->position) {
            m_positionCombo->setCurrentIndex(i);
            break;
        }
    }
    
    for (int i = 0; i < m_animationCombo->count(); i++) {
        if (m_animationCombo->itemData(i).toString() == m_item->animation) {
            m_animationCombo->setCurrentIndex(i);
            break;
        }
    }
    
    m_durationSpin->setValue(m_item->durationMs);
    m_showTimeSpin->setValue(m_item->showTimeSec);
    
    // Text colors
    m_mainColorBtn->setStyleSheet(QString("background-color: %1; color: %2;")
        .arg(m_item->mainColor.name())
        .arg(m_item->mainColor.lightness() > 128 ? "black" : "white"));
    m_subtitleColorBtn->setStyleSheet(QString("background-color: %1; color: %2;")
        .arg(m_item->subtitleColor.name())
        .arg(m_item->subtitleColor.lightness() > 128 ? "black" : "white"));
    
    // Background color
    m_bgColorBtn->setStyleSheet(QString("background-color: %1; color: %2;")
        .arg(m_item->backgroundColor.name())
        .arg(m_item->backgroundColor.lightness() > 128 ? "black" : "white"));
    m_bgOpacitySlider->setValue(m_item->backgroundOpacity);
    
    // Gradient
    m_useGradientCheck->setChecked(m_item->useGradient);
    m_gradient1Btn->setStyleSheet(QString("background-color: %1; color: %2;")
        .arg(m_item->gradientColor1.name())
        .arg(m_item->gradientColor1.lightness() > 128 ? "black" : "white"));
    m_gradient2Btn->setStyleSheet(QString("background-color: %1; color: %2;")
        .arg(m_item->gradientColor2.name())
        .arg(m_item->gradientColor2.lightness() > 128 ? "black" : "white"));
    
    for (int i = 0; i < m_gradientDirectionCombo->count(); i++) {
        if (m_gradientDirectionCombo->itemData(i).toString() == m_item->gradientDirection) {
            m_gradientDirectionCombo->setCurrentIndex(i);
            break;
        }
    }
    
    // Background image
    m_bgImageEdit->setText(m_item->backgroundImagePath);
    m_bgImageOpacitySlider->setValue(m_item->backgroundImageOpacity);
    
    // Padding
    m_paddingLeftSpin->setValue(m_item->paddingLeft);
    m_paddingRightSpin->setValue(m_item->paddingRight);
    m_paddingTopSpin->setValue(m_item->paddingTop);
    m_paddingBottomSpin->setValue(m_item->paddingBottom);
    
    // Logo
    m_logoEdit->setText(m_item->logoPath);
    for (int i = 0; i < m_logoPositionCombo->count(); i++) {
        if (m_logoPositionCombo->itemData(i).toString() == m_item->logoPosition) {
            m_logoPositionCombo->setCurrentIndex(i);
            break;
        }
    }
    m_logoWidthSpin->setValue(m_item->logoWidth);
    m_logoHeightSpin->setValue(m_item->logoHeight);
    m_logoOpacitySlider->setValue(m_item->logoOpacity);
    
    // Highlight
    m_useHighlightCheck->setChecked(m_item->useHighlight);
    m_highlightColorBtn->setStyleSheet(QString("background-color: %1; color: %2;")
        .arg(m_item->highlightColor.name())
        .arg(m_item->highlightColor.lightness() > 128 ? "black" : "white"));
    m_highlightThicknessSpin->setValue(m_item->highlightThickness);
    for (int i = 0; i < m_highlightPositionCombo->count(); i++) {
        if (m_highlightPositionCombo->itemData(i).toString() == m_item->highlightPosition) {
            m_highlightPositionCombo->setCurrentIndex(i);
            break;
        }
    }
    
    // Social media icons
    m_socialIconsList->clear();
    for (const QString& icon : m_item->socialIcons) {
        m_socialIconsList->addItem(icon);
    }
    m_socialIconSizeSpin->setValue(m_item->socialIconSize);
    for (int i = 0; i < m_socialPositionCombo->count(); i++) {
        if (m_socialPositionCombo->itemData(i).toString() == m_item->socialIconsPosition) {
            m_socialPositionCombo->setCurrentIndex(i);
            break;
        }
    }
}

void LowerThirdSettingsDialog::onTemplateChanged(int index) {
    if (!m_item || index < 0) return;
    QString templateId = m_templateCombo->itemData(index).toString();
    applyTemplatePreset(m_item, templateId);
    loadValues(); // refresh form to show new preset values
}

void LowerThirdSettingsDialog::applyChanges() {
    // Text content
    m_item->name = m_nameEdit->text();
    m_item->mainText = m_mainTextEdit->text();
    m_item->subtitle = m_subtitleEdit->text();
    
    // Template
    m_item->templateId = m_templateCombo->currentData().toString();
    
    // Position & Animation
    m_item->position = m_positionCombo->currentData().toString();
    m_item->animation = m_animationCombo->currentData().toString();
    m_item->durationMs = m_durationSpin->value();
    m_item->showTimeSec = m_showTimeSpin->value();
    
    // Background
    m_item->backgroundOpacity = m_bgOpacitySlider->value();
    m_item->useGradient = m_useGradientCheck->isChecked();
    m_item->gradientDirection = m_gradientDirectionCombo->currentData().toString();
    m_item->backgroundImagePath = m_bgImageEdit->text();
    m_item->backgroundImageOpacity = m_bgImageOpacitySlider->value();
    
    // Padding
    m_item->paddingLeft = m_paddingLeftSpin->value();
    m_item->paddingRight = m_paddingRightSpin->value();
    m_item->paddingTop = m_paddingTopSpin->value();
    m_item->paddingBottom = m_paddingBottomSpin->value();
    
    // Logo
    m_item->logoPath = m_logoEdit->text();
    m_item->logoPosition = m_logoPositionCombo->currentData().toString();
    m_item->logoWidth = m_logoWidthSpin->value();
    m_item->logoHeight = m_logoHeightSpin->value();
    m_item->logoOpacity = m_logoOpacitySlider->value();
    
    // Highlight
    m_item->useHighlight = m_useHighlightCheck->isChecked();
    m_item->highlightThickness = m_highlightThicknessSpin->value();
    m_item->highlightPosition = m_highlightPositionCombo->currentData().toString();
    
    // Social media
    m_item->socialIcons.clear();
    for (int i = 0; i < m_socialIconsList->count(); i++) {
        m_item->socialIcons.append(m_socialIconsList->item(i)->text());
    }
    m_item->socialIconSize = m_socialIconSizeSpin->value();
    m_item->socialIconsPosition = m_socialPositionCombo->currentData().toString();
}

void LowerThirdSettingsDialog::onBrowseLogo() {
    QString fileName = QFileDialog::getOpenFileName(
        this,
        "Select Logo Image",
        QString(),
        "Images (*.png *.jpg *.jpeg *.svg *.bmp);;All Files (*)"
    );
    
    if (!fileName.isEmpty()) {
        m_logoEdit->setText(fileName);
        m_item->logoPath = fileName;
    }
}

void LowerThirdSettingsDialog::onBrowseBackgroundImage() {
    QString fileName = QFileDialog::getOpenFileName(
        this,
        "Select Background Image",
        QString(),
        "Images (*.png *.jpg *.jpeg *.bmp);;All Files (*)"
    );
    
    if (!fileName.isEmpty()) {
        m_bgImageEdit->setText(fileName);
        m_item->backgroundImagePath = fileName;
    }
}

void LowerThirdSettingsDialog::onAddSocialIcon() {
    // Create a dialog to select social media type and handle
    QDialog dialog(this);
    dialog.setWindowTitle("Add Social Media Icon");
    
    QVBoxLayout* layout = new QVBoxLayout(&dialog);
    
    QFormLayout* form = new QFormLayout();
    
    QComboBox* typeCombo = new QComboBox();
    typeCombo->addItem("Twitter/X", "twitter");
    typeCombo->addItem("Instagram", "instagram");
    typeCombo->addItem("YouTube", "youtube");
    typeCombo->addItem("Facebook", "facebook");
    typeCombo->addItem("LinkedIn", "linkedin");
    typeCombo->addItem("TikTok", "tiktok");
    typeCombo->addItem("Discord", "discord");
    typeCombo->addItem("Website", "website");
    form->addRow("Platform:", typeCombo);
    
    QLineEdit* handleEdit = new QLineEdit();
    handleEdit->setPlaceholderText("e.g., @username or URL");
    form->addRow("Handle/URL:", handleEdit);
    
    layout->addLayout(form);
    
    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttonBox);
    
    if (dialog.exec() == QDialog::Accepted && !handleEdit->text().isEmpty()) {
        QString platform = typeCombo->currentData().toString();
        QString handle = handleEdit->text();
        QString entry = QString("%1:%2").arg(platform, handle);
        m_socialIconsList->addItem(entry);
    }
}

void LowerThirdSettingsDialog::onRemoveSocialIcon() {
    QListWidgetItem* item = m_socialIconsList->currentItem();
    if (item) {
        delete item;
    }
}

//=============================================================================
// LowerThirdPanel Implementation
//=============================================================================

LowerThirdPanel::LowerThirdPanel(QWidget* parent)
    : QWidget(parent)
{
    setupUI();
    createDefaultItems();
    refreshList();
    
    // Auto-select the first item
    if (m_itemList->count() > 0) {
        m_itemList->setCurrentRow(0);
        onItemClicked(m_itemList->item(0));
    }
}

LowerThirdPanel::~LowerThirdPanel() {
    qDeleteAll(m_items);
}

void LowerThirdPanel::setupUI() {
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(Layout::PanelSpacing);
    mainLayout->setContentsMargins(Layout::PanelMargin, Layout::PanelMargin, Layout::PanelMargin, Layout::PanelMargin);

    // Item list (uses global theme #panelList, same layout as Scenes/Sources)
    m_itemList = new QListWidget();
    m_itemList->setObjectName(PanelObjectNames::PanelList);
    // Remove row hover/selection card background for lower-third list.
    m_itemList->setStyleSheet(
        "QListWidget#panelList::item { "
        "  margin: 0px 0px 6px 0px; padding: 0px; min-height: 56px; "
        "  background: transparent; border: none; "
        "} "
        "QListWidget#panelList::item:hover { "
        "  background: transparent; border: none; "
        "} "
        "QListWidget#panelList::item:selected { "
        "  background: transparent; border: none; "
        "} "
        "QListWidget#panelList::item:selected:hover { "
        "  background: transparent; border: none; "
        "}"
    );
    m_itemList->setMinimumHeight(Layout::ListMinHeight);
    m_itemList->setSpacing(4);
    m_itemList->setUniformItemSizes(true);
    m_itemList->setMouseTracking(true);
    m_itemList->viewport()->setMouseTracking(true);
    m_itemList->viewport()->installEventFilter(this);

    // Enable drag and drop reordering
    m_itemList->setDragEnabled(true);
    m_itemList->setAcceptDrops(true);
    m_itemList->setDropIndicatorShown(true);
    m_itemList->setDefaultDropAction(Qt::MoveAction);
    m_itemList->setDragDropMode(QAbstractItemView::InternalMove);

    connect(m_itemList->model(), &QAbstractItemModel::rowsMoved, this, [this]() {
        // Collect new order of items
        QList<LowerThirdItem*> newOrder;
        for (int i = 0; i < m_itemList->count(); ++i) {
            QString id = m_itemList->item(i)->data(Qt::UserRole).toString();
            for (auto* item : m_items) {
                if (item->id == id) {
                    newOrder.append(item);
                    break;
                }
            }
        }
        m_items = newOrder;
    });
    connect(m_itemList, &QListWidget::itemEntered, this, [this](QListWidgetItem* item) {
        m_hoveredItemId = item ? item->data(Qt::UserRole).toString() : QString();
        updateRowVisualStates();
    });
    connect(m_itemList, &QListWidget::itemSelectionChanged, this, [this]() {
        updateRowVisualStates();
    });
    connect(m_itemList, &QListWidget::itemClicked, this, &LowerThirdPanel::onItemClicked);
    connect(m_itemList, &QListWidget::itemDoubleClicked, this, &LowerThirdPanel::onItemDoubleClicked);
    mainLayout->addWidget(m_itemList, 1);

    // Button bar: same layout as Scenes/Sources panels
    QHBoxLayout* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(Layout::ControlSpacing);
    buttonLayout->setContentsMargins(0, Layout::PanelSpacing, 0, 0);

    m_addButton = new QPushButton(this);
    m_addButton->setIcon(AppIcons::plus());
    m_addButton->setIconSize(QSize(20, 20));
    m_addButton->setText("Add");
    m_addButton->setToolTip("Add new lower third");
    m_addButton->setMinimumHeight(Layout::PanelButtonBarHeight);
    m_addButton->setStyleSheet(PanelStyles::dockButton());
    connect(m_addButton, &QPushButton::clicked, this, &LowerThirdPanel::onAddItem);
    buttonLayout->addWidget(m_addButton);

    m_removeButton = new QPushButton(this);
    m_removeButton->setIcon(AppIcons::minus());
    m_removeButton->setIconSize(QSize(20, 20));
    m_removeButton->setText("Remove");
    m_removeButton->setToolTip("Remove selected lower third");
    m_removeButton->setMinimumHeight(Layout::PanelButtonBarHeight);
    m_removeButton->setStyleSheet(PanelStyles::dockButton());
    m_removeButton->setEnabled(false);
    connect(m_removeButton, &QPushButton::clicked, this, &LowerThirdPanel::onRemoveItem);
    buttonLayout->addWidget(m_removeButton);

    buttonLayout->addStretch();
    mainLayout->addLayout(buttonLayout);
}

void LowerThirdPanel::createDefaultItems() {
    auto addItem = [this](const QString& name, const QString& templateId, const QString& mainText, const QString& subtitle) {
        auto* item = new LowerThirdItem();
        item->id = QUuid::createUuid().toString();
        item->name = name;
        item->showTimeSec = 5.0;
        item->enabledForProgram = false;
        applyTemplatePreset(item, templateId);
        // Set text AFTER preset so it's never overwritten; use clear placeholder text for visualization
        item->mainText = mainText;
        item->subtitle = subtitle;
        // Ensure text is always visible: high-contrast colors
        item->mainColor = Qt::white;
        item->subtitleColor = QColor("#e0e0e0");
        m_items.append(item);
    };
    
    addItem("Classic", "classic", "YOUR NAME HERE", "Your Title / Position");
    addItem("Minimal", "minimal", "Guest Name", "Role or Tagline");
    addItem("Banner", "banner", "Guest Speaker", "Keynote • Conference 2026");
    addItem("Full-width", "full-width", "Live from Studio", "Host & Co-Host");
    addItem("Pill", "pill", "Quick Label", "Tagline");
    
    if (!m_items.isEmpty()) {
        m_currentItem = m_items.first();
    }
}

void LowerThirdPanel::refreshList() {
    m_itemList->clear();
    
    for (auto* item : m_items) {
        QListWidgetItem* listItem = new QListWidgetItem();
        listItem->setData(Qt::UserRole, item->id);
        
        m_itemList->addItem(listItem);
        
        QWidget* widget = new QWidget();
        widget->setObjectName("ltCard");
        widget->setStyleSheet("background: transparent;");
        widget->setFixedHeight(Layout::PanelListItemHeightWithControls);
        QHBoxLayout* layout = new QHBoxLayout(widget);
        layout->setContentsMargins(Layout::ListItemPadding, 6, Layout::ListItemPadding, 6);
        layout->setSpacing(10);
        layout->setAlignment(Qt::AlignVCenter);

        const int kItemButtonSize = 30;
        const int kItemIconSize = 18;

        QPushButton* programToggle = new QPushButton();
        programToggle->setIcon(item->enabledForProgram ? AppIcons::circle() : AppIcons::circleOutline());
        programToggle->setIconSize(QSize(kItemIconSize, kItemIconSize));
        programToggle->setFixedSize(kItemButtonSize, kItemButtonSize);
        programToggle->setToolTip(item->enabledForProgram ?
            "LIVE on Program (Click to disable)" :
            "Preview Only (Click to enable on Program)");
        programToggle->setStyleSheet(
            QString("QPushButton { "
            "  background: %1; color: #1a1b26; border: 1px solid %2; border-radius: 6px; "
            "  padding: 0px; margin: 0px; "
            "} QPushButton:hover { background: %3; }")
            .arg(item->enabledForProgram ? "#f7768e" : "#414868")
            .arg(item->enabledForProgram ? "#f7768e" : "#565f89")
            .arg(item->enabledForProgram ? "#ff9db3" : "#565f89")
        );
        programToggle->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        connect(programToggle, &QPushButton::clicked, [this, item]() {
            bool newState = !item->enabledForProgram;
            item->enabledForProgram = newState;
            onToggleProgramState(item->id, newState);
            refreshList();
        });
        layout->addWidget(programToggle, 0, Qt::AlignVCenter);

        QPushButton* playButton = new QPushButton();
        playButton->setIcon(AppIcons::play());
        playButton->setIconSize(QSize(kItemIconSize, kItemIconSize));
        playButton->setFixedSize(kItemButtonSize, kItemButtonSize);
        playButton->setToolTip("Show this lower third now (Play)");
        playButton->setStyleSheet(
            "QPushButton { background: #7aa2f7; color: #1a1b26; border: 1px solid #7aa2f7; border-radius: 6px; padding: 0px; margin: 0px; } "
            "QPushButton:hover { background: #89b4fa; border-color: #89b4fa; } "
            "QPushButton:pressed { background: #6a92e0; }"
        );
        playButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        connect(playButton, &QPushButton::clicked, this, [this, item]() {
            onPlayItem(item->id);
        });
        layout->addWidget(playButton, 0, Qt::AlignVCenter);

        // Text info
        QVBoxLayout* textLayout = new QVBoxLayout();
        textLayout->setSpacing(2);
        textLayout->setContentsMargins(0, 0, 0, 0);
        textLayout->setAlignment(Qt::AlignVCenter);
        
        QLabel* nameLabel = new QLabel(item->name);
        nameLabel->setObjectName("ltTitle");
        nameLabel->setStyleSheet("font-weight: 700; font-size: 12px;");
        nameLabel->setWordWrap(false);
        nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        nameLabel->setFixedHeight(16);
        nameLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        textLayout->addWidget(nameLabel);
        
        QString previewText = item->mainText;
        if (!item->subtitle.isEmpty()) {
            previewText += QString(" • %1").arg(item->subtitle);
        }
        // Add status indicator
        QString statusIndicator = item->enabledForProgram ? " [LIVE]" : " [PREVIEW]";
        previewText += statusIndicator;
        
        QLabel* previewLabel = new QLabel(previewText);
        previewLabel->setObjectName("ltMeta");
        previewLabel->setStyleSheet("font-size: 10px;");
        previewLabel->setWordWrap(false);
        previewLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        previewLabel->setFixedHeight(14);
        previewLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        textLayout->addWidget(previewLabel);

        QWidget* textContainer = new QWidget();
        textContainer->setStyleSheet("background: transparent;");
        textContainer->setLayout(textLayout);
        textContainer->setMinimumHeight(kItemButtonSize);
        textContainer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        layout->addWidget(textContainer, 1, Qt::AlignVCenter);
        
        // Duration label
        QLabel* durationLabel = new QLabel(QString("%1s").arg(item->showTimeSec, 0, 'f', 1));
        durationLabel->setObjectName("ltMeta");
        durationLabel->setStyleSheet("font-size: 10px; font-weight: 600;");
        durationLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        durationLabel->setFixedWidth(42);
        layout->addWidget(durationLabel, 0, Qt::AlignRight | Qt::AlignVCenter);

        listItem->setSizeHint(QSize(0, Layout::PanelListItemHeightWithControls));
        m_itemList->setItemWidget(listItem, widget);
    }

    updateRowVisualStates();
}

void LowerThirdPanel::updateRowVisualStates() {
    if (!m_itemList) return;

    for (int i = 0; i < m_itemList->count(); ++i) {
        QListWidgetItem* item = m_itemList->item(i);
        QWidget* rowWidget = m_itemList->itemWidget(item);
        if (!item || !rowWidget) continue;

        const QString rowId = item->data(Qt::UserRole).toString();
        const bool selected = item->isSelected();
        const bool hovered = !selected && (rowId == m_hoveredItemId);

        QString bg = "rgba(255,255,255,0.00)";
        QString border = "rgba(255,255,255,0.00)";
        QString titleColor = "#c0caf5";
        QString metaColor = "#565f89";

        if (selected) {
            bg = "rgba(122,162,247,0.22)";
            border = "rgba(122,162,247,0.70)";
            titleColor = "#dbe7ff";
            metaColor = "#b8c7e6";
        } else if (hovered) {
            bg = "rgba(122,162,247,0.12)";
            border = "rgba(122,162,247,0.45)";
            titleColor = "#c9d6f8";
            metaColor = "#90a0c8";
        }

        rowWidget->setStyleSheet(QString(
            "QWidget#ltCard { "
            "  background: %1; border: 1px solid %2; border-radius: 8px; "
            "} "
            "QLabel#ltTitle { color: %3; } "
            "QLabel#ltMeta { color: %4; }"
        ).arg(bg, border, titleColor, metaColor));
    }
}

bool LowerThirdPanel::eventFilter(QObject* watched, QEvent* event) {
    if (m_itemList && watched == m_itemList->viewport() && event->type() == QEvent::Leave) {
        m_hoveredItemId.clear();
        updateRowVisualStates();
    }
    return QWidget::eventFilter(watched, event);
}

void LowerThirdPanel::onAddItem() {
    auto* item = new LowerThirdItem();
    item->id = QUuid::createUuid().toString();
    item->name = QString("Lower Third %1").arg(++m_nextItemId);
    item->mainText = "New Text";
    item->subtitle = "Subtitle";
    item->showTimeSec = 5.0;
    
    m_items.append(item);
    refreshList();
    
    // Select the new item
    m_itemList->setCurrentRow(m_items.size() - 1);
    onItemClicked(m_itemList->currentItem());
}

void LowerThirdPanel::onRemoveItem() {
    QListWidgetItem* currentItem = m_itemList->currentItem();
    if (!currentItem) return;
    
    QString itemId = currentItem->data(Qt::UserRole).toString();
    
    for (int i = 0; i < m_items.size(); i++) {
        if (m_items[i]->id == itemId) {
            delete m_items[i];
            m_items.removeAt(i);
            break;
        }
    }
    
    refreshList();
    
    if (m_items.isEmpty()) {
        m_currentItem = nullptr;
        m_removeButton->setEnabled(false);
    } else if (m_itemList->count() > 0) {
        m_itemList->setCurrentRow(0);
        onItemClicked(m_itemList->currentItem());
    }
}

void LowerThirdPanel::onItemClicked(QListWidgetItem* item) {
    if (!item) return;
    
    QString itemId = item->data(Qt::UserRole).toString();
    m_currentItem = findItem(itemId);
    
    if (m_currentItem) {
        m_removeButton->setEnabled(true);
    }
}

void LowerThirdPanel::onItemDoubleClicked(QListWidgetItem* item) {
    if (!item) return;
    
    QString itemId = item->data(Qt::UserRole).toString();
    LowerThirdItem* lowerThird = findItem(itemId);
    
    if (lowerThird) {
        LowerThirdSettingsDialog dialog(lowerThird, this);
        if (dialog.exec() == QDialog::Accepted) {
            refreshList();
            emit lowerThirdChanged(lowerThird->id);
        }
    }
}

void LowerThirdPanel::onPlayItem(const QString& itemId) {
    qDebug() << "===================================================";
    qDebug() << "LowerThirdPanel::onPlayItem called with ID:" << itemId;
    qDebug() << "===================================================";
    
    LowerThirdItem* item = findItem(itemId);
    if (!item) {
        qDebug() << "  ERROR: Item not found! Available items:";
        for (auto* i : m_items) {
            qDebug() << "    -" << i->id << i->name;
        }
        return;
    }
    
    m_activeItemId = itemId;
    
    qDebug() << "  ✓ Found item:" << item->name;
    qDebug() << "  Main:" << item->mainText;
    qDebug() << "  Subtitle:" << item->subtitle;
    qDebug() << "  Duration:" << item->showTimeSec << "seconds";
    qDebug() << "  Position:" << item->position;
    qDebug() << "  Animation:" << item->animation;
    qDebug() << "  Program enabled:" << item->enabledForProgram;
    
    qDebug() << "  >>> Emitting lowerThirdPlayed signal...";
    emit lowerThirdPlayed(itemId);
    qDebug() << "  >>> Signal emitted successfully!";
    qDebug() << "===================================================";
}

void LowerThirdPanel::onToggleProgramState(const QString& itemId, bool enabled) {
    LowerThirdItem* item = findItem(itemId);
    if (!item) {
        return;
    }
    
    qDebug() << "Lower third" << item->name 
             << (enabled ? "ENABLED for program/recording" : "DISABLED (preview only)");
    emit lowerThirdProgramStateChanged(itemId, enabled);
}

LowerThirdItem* LowerThirdPanel::getCurrentItem() {
    return m_currentItem;
}

LowerThirdItem* LowerThirdPanel::findItem(const QString& id) {
    for (auto* item : m_items) {
        if (item->id == id) {
            return item;
        }
    }
    return nullptr;
}

} // namespace UI
