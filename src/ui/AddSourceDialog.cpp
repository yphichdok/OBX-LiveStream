#include "AddSourceDialog.h"
#include "../core/VideoCapture.h"
#include "../core/ScreenCapture.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QFontDialog>
#include <QColorDialog>
#include <QTextEdit>
#include <QMessageBox>
#include <QCheckBox>

namespace UI {

//=============================================================================
// SourceTypeDialog Implementation
//=============================================================================

SourceTypeDialog::SourceTypeDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUI();
}

void SourceTypeDialog::setupUI() {
    setWindowTitle("Add Source");
    setMinimumSize(500, 400);
    
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    
    // Title
    QLabel* titleLabel = new QLabel("Select Source Type");
    titleLabel->setStyleSheet("font-size: 15px; font-weight: 700; color: #bb9af7; letter-spacing: 0.5px;");
    mainLayout->addWidget(titleLabel);
    
    // Source type list
    m_typeList = new QListWidget();
    m_typeList->setIconSize(QSize(32, 32));
    m_typeList->setStyleSheet(
        "QListWidget::item { padding: 10px 12px; border-radius: 8px; margin: 2px 4px; } "
        "QListWidget::item:selected { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #bb9af7, stop:1 #7aa2f7); color: #0f111a; }"
    );
    
    connect(m_typeList, &QListWidget::currentItemChanged, this, [this]() {
        updateDescription();
    });
    connect(m_typeList, &QListWidget::itemDoubleClicked, 
            this, &SourceTypeDialog::onItemDoubleClicked);
    
    // Add source types
    addSourceType(Core::SourceType::VideoCapture, "Video Capture Device",
                  "", "Capture from webcam or external camera");
    addSourceType(Core::SourceType::ScreenCapture, "Screen Capture",
                  "", "Capture your screen or a specific window");
    addSourceType(Core::SourceType::Image, "Image",
                  "", "Add a static image file");
    addSourceType(Core::SourceType::Media, "Media Source (Video)",
                  "", "Add a video file (MP4, MOV, etc.) with optional loop");
    addSourceType(Core::SourceType::Text, "Text",
                  "", "Add custom text overlay");
    addSourceType(Core::SourceType::Color, "Color Source",
                  "", "Add a solid color background");
    
    mainLayout->addWidget(m_typeList);
    
    // Description area
    m_descriptionLabel = new QLabel();
    m_descriptionLabel->setWordWrap(true);
    m_descriptionLabel->setStyleSheet(
        "QLabel { background: rgba(36, 40, 59, 0.4); padding: 12px; border-radius: 10px; color: #c0caf5; border: 1px solid rgba(65, 72, 104, 0.3); }"
    );
    mainLayout->addWidget(m_descriptionLabel);
    
    // Buttons
    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &SourceTypeDialog::onOkClicked);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);
    
    // Select first item
    if (m_typeList->count() > 0) {
        m_typeList->setCurrentRow(0);
        updateDescription();
    }
}

void SourceTypeDialog::addSourceType(Core::SourceType type, const QString& name,
                                      const QString& icon, const QString& description) {
    QListWidgetItem* item = new QListWidgetItem(icon.isEmpty() ? name : icon + "  " + name);
    item->setData(Qt::UserRole, static_cast<int>(type));
    item->setData(Qt::UserRole + 1, description);
    m_typeList->addItem(item);
}

void SourceTypeDialog::updateDescription() {
    QListWidgetItem* item = m_typeList->currentItem();
    if (item) {
        QString description = item->data(Qt::UserRole + 1).toString();
        m_descriptionLabel->setText(description);
    }
}

void SourceTypeDialog::onItemDoubleClicked(QListWidgetItem* item) {
    if (item) {
        onOkClicked();
    }
}

void SourceTypeDialog::onOkClicked() {
    QListWidgetItem* item = m_typeList->currentItem();
    if (item) {
        m_selectedType = static_cast<Core::SourceType>(item->data(Qt::UserRole).toInt());
        m_accepted = true;
        accept();
    }
}

//=============================================================================
// VideoCaptureConfigDialog Implementation
//=============================================================================

VideoCaptureConfigDialog::VideoCaptureConfigDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUI();
    loadDevices();
}

void VideoCaptureConfigDialog::setupUI() {
    setWindowTitle("Add Video Capture Device");
    setMinimumSize(550, 400);
    
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    
    // Header
    QLabel* headerLabel = new QLabel("📹 Video Capture Device");
    headerLabel->setStyleSheet("font-size: 16px; font-weight: 700; padding: 8px; color: #bb9af7;");
    mainLayout->addWidget(headerLabel);
    
    QLabel* subtitleLabel = new QLabel("Select a camera device and configure capture settings");
    subtitleLabel->setStyleSheet("color: #7aa2f7; padding: 0 8px 8px 8px; font-weight: 600; font-size: 11px;");
    mainLayout->addWidget(subtitleLabel);
    
    QFormLayout* formLayout = new QFormLayout();
    formLayout->setSpacing(8);
    formLayout->setContentsMargins(8, 8, 8, 8);
    
    // Source name
    m_nameEdit = new QLineEdit("Camera");
    m_nameEdit->setPlaceholderText("Enter a name for this source");
    formLayout->addRow("Source Name:", m_nameEdit);
    
    // Device selection with refresh
    QHBoxLayout* deviceLayout = new QHBoxLayout();
    m_deviceCombo = new QComboBox();
    m_deviceCombo->setMinimumWidth(350);
    m_deviceCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    deviceLayout->addWidget(m_deviceCombo);
    
    QPushButton* refreshBtn = new QPushButton("🔄 Refresh");
    refreshBtn->setToolTip("Refresh camera device list");
    connect(refreshBtn, &QPushButton::clicked, this, [this]() {
        m_deviceCombo->clear();
        m_devices.clear();
        loadDevices();
    });
    deviceLayout->addWidget(refreshBtn);
    
    formLayout->addRow("Camera Device:", deviceLayout);
    
    // Resolution
    m_resolutionCombo = new QComboBox();
    m_resolutionCombo->addItem("1920x1080 (Full HD 1080p)", QSize(1920, 1080));
    m_resolutionCombo->addItem("1280x720 (HD 720p)", QSize(1280, 720));
    m_resolutionCombo->addItem("960x540 (qHD)", QSize(960, 540));
    m_resolutionCombo->addItem("640x480 (VGA)", QSize(640, 480));
    m_resolutionCombo->addItem("640x360 (nHD)", QSize(640, 360));
    m_resolutionCombo->setCurrentIndex(0);
    formLayout->addRow("Resolution:", m_resolutionCombo);
    
    // FPS
    m_fpsCombo = new QComboBox();
    m_fpsCombo->addItem("60 FPS (Smooth)", 60);
    m_fpsCombo->addItem("30 FPS (Standard)", 30);
    m_fpsCombo->addItem("24 FPS (Cinematic)", 24);
    m_fpsCombo->addItem("15 FPS (Low)", 15);
    m_fpsCombo->setCurrentIndex(1); // Default to 30 FPS
    formLayout->addRow("Frame Rate:", m_fpsCombo);
    
    mainLayout->addLayout(formLayout);
    
    // Preset buttons
    QGroupBox* presetGroup = new QGroupBox("Quick Presets");
    QHBoxLayout* presetLayout = new QHBoxLayout(presetGroup);
    
    QPushButton* webcamBtn = new QPushButton("📷 Webcam\n720p @ 30fps");
    webcamBtn->setToolTip("Standard webcam quality");
    connect(webcamBtn, &QPushButton::clicked, this, [this]() {
        m_resolutionCombo->setCurrentIndex(1); // 720p
        m_fpsCombo->setCurrentIndex(1); // 30 fps
    });
    presetLayout->addWidget(webcamBtn);
    
    QPushButton* hdBtn = new QPushButton("🎥 High Quality\n1080p @ 30fps");
    hdBtn->setToolTip("High quality capture");
    connect(hdBtn, &QPushButton::clicked, this, [this]() {
        m_resolutionCombo->setCurrentIndex(0); // 1080p
        m_fpsCombo->setCurrentIndex(1); // 30 fps
    });
    presetLayout->addWidget(hdBtn);
    
    QPushButton* streamBtn = new QPushButton("🚀 Smooth\n720p @ 60fps");
    streamBtn->setToolTip("Smooth motion for gaming/streaming");
    connect(streamBtn, &QPushButton::clicked, this, [this]() {
        m_resolutionCombo->setCurrentIndex(1); // 720p
        m_fpsCombo->setCurrentIndex(0); // 60 fps
    });
    presetLayout->addWidget(streamBtn);
    
    mainLayout->addWidget(presetGroup);
    mainLayout->addStretch();
    
    // Info label
    QLabel* infoLabel = new QLabel("💡 Tip: Higher resolutions and frame rates require more CPU/GPU power");
    infoLabel->setStyleSheet("color: #565f89; font-style: italic; padding: 8px;");
    infoLabel->setWordWrap(true);
    mainLayout->addWidget(infoLabel);
    
    // Buttons
    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton* okBtn = buttonBox->button(QDialogButtonBox::Ok);
    okBtn->setText("Add Camera");
    okBtn->setDefault(true);
    
    connect(buttonBox, &QDialogButtonBox::accepted, this, [this]() {
        if (deviceId().isEmpty()) {
            QMessageBox::warning(this, "No Camera Selected",
                "Please select a camera device from the list.");
            return;
        }
        accept();
    });
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);
}

void VideoCaptureConfigDialog::loadDevices() {
    auto devices = Core::VideoCapture::getAvailableDevices();
    
    qDebug() << "VideoCaptureConfigDialog: Found" << devices.size() << "camera devices";
    
    if (devices.isEmpty()) {
        m_deviceCombo->addItem("❌ No cameras detected", QString());
        m_deviceCombo->setEnabled(false);
        
        QLabel* warningLabel = new QLabel("⚠️ No video capture devices found.\nPlease connect a camera and click Refresh.");
        warningLabel->setStyleSheet("color: #f7768e; padding: 10px; background: rgba(247, 118, 142, 0.1); border: 1px solid rgba(247, 118, 142, 0.3); border-radius: 8px;");
        warningLabel->setAlignment(Qt::AlignCenter);
        
        // Insert warning after header if layout is QVBoxLayout
        if (QVBoxLayout* vbox = qobject_cast<QVBoxLayout*>(layout())) {
            vbox->insertWidget(2, warningLabel);
        }
        return;
    }
    
    m_deviceCombo->setEnabled(true);
    
    // Group devices by type
    QList<Core::VideoCapture::DeviceInfo> internalDevices;
    QList<Core::VideoCapture::DeviceInfo> externalDevices;
    
    for (const auto& dev : devices) {
        qDebug() << "  Device:" << dev.name << "ID:" << dev.id << "Desc:" << dev.description;
        
        // Determine if internal or external based on description or name
        bool isInternal = dev.description.contains("Front", Qt::CaseInsensitive) || 
                         dev.description.contains("Back", Qt::CaseInsensitive) ||
                         dev.name.contains("FaceTime", Qt::CaseInsensitive) ||
                         dev.name.contains("Built-in", Qt::CaseInsensitive);
        
        if (isInternal) {
            internalDevices.append(dev);
        } else {
            externalDevices.append(dev);
        }
    }
    
    // Add internal cameras first
    if (!internalDevices.isEmpty()) {
        for (const auto& dev : internalDevices) {
            QString displayName = QString("📱 %1").arg(dev.name);
            if (!dev.description.isEmpty() && dev.description != " Camera") {
                displayName += QString(" (%1)").arg(dev.description);
            }
            displayName += " [Internal]";
            
            m_deviceCombo->addItem(displayName, dev.id);
            m_devices.append({dev.id, dev.name});
        }
    }
    
    // Add external cameras
    if (!externalDevices.isEmpty()) {
        if (!internalDevices.isEmpty()) {
            m_deviceCombo->insertSeparator(m_deviceCombo->count());
        }
        
        for (const auto& dev : externalDevices) {
            QString displayName = QString("📹 %1").arg(dev.name);
            if (!dev.description.isEmpty() && dev.description != " Camera") {
                displayName += QString(" (%1)").arg(dev.description);
            }
            displayName += " [External]";
            
            m_deviceCombo->addItem(displayName, dev.id);
            m_devices.append({dev.id, dev.name});
        }
    }
    
    qDebug() << "VideoCaptureConfigDialog: Loaded" << m_deviceCombo->count() << "devices into combo";
}

QString VideoCaptureConfigDialog::sourceName() const {
    return m_nameEdit->text();
}

QString VideoCaptureConfigDialog::deviceId() const {
    return m_deviceCombo->currentData(Qt::UserRole).toString();
}

QString VideoCaptureConfigDialog::deviceName() const {
    return m_deviceCombo->currentText();
}

QSize VideoCaptureConfigDialog::resolution() const {
    return m_resolutionCombo->currentData().toSize();
}

int VideoCaptureConfigDialog::fps() const {
    return m_fpsCombo->currentData().toInt();
}

//=============================================================================
// ScreenCaptureConfigDialog Implementation
//=============================================================================

ScreenCaptureConfigDialog::ScreenCaptureConfigDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUI();
    loadDisplays();
}

void ScreenCaptureConfigDialog::setupUI() {
    setWindowTitle("Add Screen Capture");
    setMinimumSize(450, 200);
    
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    QFormLayout* formLayout = new QFormLayout();
    
    // Source name
    m_nameEdit = new QLineEdit("Screen");
    formLayout->addRow("Source Name:", m_nameEdit);
    
    // Display selection
    m_displayCombo = new QComboBox();
    formLayout->addRow("Display:", m_displayCombo);
    
    // Capture mode
    m_captureModeCombo = new QComboBox();
    m_captureModeCombo->addItem("Capture Entire Screen", 0);
    m_captureModeCombo->addItem("Capture Specific Window", 1);
    m_captureModeCombo->setCurrentIndex(0);
    formLayout->addRow("Capture Mode:", m_captureModeCombo);
    
    mainLayout->addLayout(formLayout);
    mainLayout->addStretch();
    
    // Buttons
    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);
}

void ScreenCaptureConfigDialog::loadDisplays() {
    auto displays = Core::ScreenCapture::getAvailableDisplays();
    
    for (const auto& disp : displays) {
        DisplayInfo info;
        info.id = disp.displayId;
        info.name = disp.name;
        info.geometry = disp.geometry;
        
        QString label = QString("%1 (%2x%3)%4")
            .arg(disp.name)
            .arg(disp.geometry.width())
            .arg(disp.geometry.height())
            .arg(disp.isPrimary ? " [Primary]" : "");
        
        m_displayCombo->addItem(label, disp.displayId);
        m_displays.append(info);
    }
}

QString ScreenCaptureConfigDialog::sourceName() const {
    return m_nameEdit->text();
}

int ScreenCaptureConfigDialog::displayId() const {
    return m_displayCombo->currentData().toInt();
}

QString ScreenCaptureConfigDialog::displayName() const {
    return m_displayCombo->currentText();
}

bool ScreenCaptureConfigDialog::captureFullScreen() const {
    return m_captureModeCombo->currentData().toInt() == 0;
}

QRect ScreenCaptureConfigDialog::captureRegion() const {
    int idx = m_displayCombo->currentIndex();
    if (idx >= 0 && idx < m_displays.size()) {
        return m_displays[idx].geometry;
    }
    return QRect();
}

//=============================================================================
// ImageSourceConfigDialog Implementation
//=============================================================================

ImageSourceConfigDialog::ImageSourceConfigDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUI();
}

void ImageSourceConfigDialog::setupUI() {
    setWindowTitle("Add Image");
    setMinimumSize(450, 300);
    
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    QFormLayout* formLayout = new QFormLayout();
    
    // Source name
    m_nameEdit = new QLineEdit("Image");
    formLayout->addRow("Source Name:", m_nameEdit);
    
    // File path
    QHBoxLayout* pathLayout = new QHBoxLayout();
    m_pathEdit = new QLineEdit();
    m_pathEdit->setReadOnly(true);
    pathLayout->addWidget(m_pathEdit);
    
    m_browseButton = new QPushButton("Browse...");
    connect(m_browseButton, &QPushButton::clicked, this, &ImageSourceConfigDialog::browseImage);
    pathLayout->addWidget(m_browseButton);
    
    formLayout->addRow("Image File:", pathLayout);
    
    mainLayout->addLayout(formLayout);
    
    // Preview
    QGroupBox* previewGroup = new QGroupBox("Preview");
    QVBoxLayout* previewLayout = new QVBoxLayout(previewGroup);
    
    m_previewLabel = new QLabel("No image selected");
    m_previewLabel->setAlignment(Qt::AlignCenter);
    m_previewLabel->setMinimumHeight(150);
    m_previewLabel->setStyleSheet("QLabel { background: #0f111a; border: 1px solid #2a2d42; border-radius: 10px; }");
    m_previewLabel->setScaledContents(false);
    previewLayout->addWidget(m_previewLabel);
    
    mainLayout->addWidget(previewGroup);
    
    // Buttons
    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);
}

void ImageSourceConfigDialog::browseImage() {
    QString fileName = QFileDialog::getOpenFileName(this, "Select Image",
        QString(),
        "Images (*.png *.jpg *.jpeg *.bmp *.gif *.webp)");
    
    if (!fileName.isEmpty()) {
        m_pathEdit->setText(fileName);
        updatePreview();
    }
}

void ImageSourceConfigDialog::updatePreview() {
    QString path = m_pathEdit->text();
    if (path.isEmpty()) {
        m_previewLabel->setText("No image selected");
        return;
    }
    
    QPixmap pixmap(path);
    if (pixmap.isNull()) {
        m_previewLabel->setText("Invalid image file");
        return;
    }
    
    // Scale pixmap to fit
    QPixmap scaled = pixmap.scaled(m_previewLabel->size(), 
                                   Qt::KeepAspectRatio, 
                                   Qt::SmoothTransformation);
    m_previewLabel->setPixmap(scaled);
}

QString ImageSourceConfigDialog::sourceName() const {
    return m_nameEdit->text();
}

QString ImageSourceConfigDialog::imagePath() const {
    return m_pathEdit->text();
}

//=============================================================================
// TextSourceConfigDialog Implementation
//=============================================================================

TextSourceConfigDialog::TextSourceConfigDialog(QWidget* parent)
    : QDialog(parent)
    , m_selectedFont("Arial", 24)
    , m_selectedColor(Qt::white)
{
    setupUI();
}

void TextSourceConfigDialog::setupUI() {
    setWindowTitle("Add Text");
    setMinimumSize(450, 350);
    
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    QFormLayout* formLayout = new QFormLayout();
    
    // Source name
    m_nameEdit = new QLineEdit("Text");
    formLayout->addRow("Source Name:", m_nameEdit);
    
    mainLayout->addLayout(formLayout);
    
    // Text content
    QLabel* textLabel = new QLabel("Text:");
    mainLayout->addWidget(textLabel);
    
    m_textEdit = new QTextEdit();
    m_textEdit->setPlainText("Enter your text here");
    m_textEdit->setMaximumHeight(100);
    mainLayout->addWidget(m_textEdit);
    
    // Font and color
    QHBoxLayout* styleLayout = new QHBoxLayout();
    
    m_fontButton = new QPushButton("Choose Font...");
    connect(m_fontButton, &QPushButton::clicked, this, &TextSourceConfigDialog::chooseFont);
    styleLayout->addWidget(m_fontButton);
    
    m_colorButton = new QPushButton("Choose Color...");
    connect(m_colorButton, &QPushButton::clicked, this, &TextSourceConfigDialog::chooseColor);
    styleLayout->addWidget(m_colorButton);
    
    mainLayout->addLayout(styleLayout);
    mainLayout->addStretch();
    
    // Buttons
    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);
}

void TextSourceConfigDialog::chooseFont() {
    bool ok;
    QFont font = QFontDialog::getFont(&ok, m_selectedFont, this);
    if (ok) {
        m_selectedFont = font;
    }
}

void TextSourceConfigDialog::chooseColor() {
    QColor color = QColorDialog::getColor(m_selectedColor, this);
    if (color.isValid()) {
        m_selectedColor = color;
    }
}

QString TextSourceConfigDialog::sourceName() const {
    return m_nameEdit->text();
}

QString TextSourceConfigDialog::text() const {
    return m_textEdit->toPlainText();
}

QFont TextSourceConfigDialog::font() const {
    return m_selectedFont;
}

QColor TextSourceConfigDialog::color() const {
    return m_selectedColor;
}

//=============================================================================
// MediaSourceConfigDialog Implementation
//=============================================================================

MediaSourceConfigDialog::MediaSourceConfigDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUI();
}

void MediaSourceConfigDialog::setupUI() {
    setWindowTitle("Add Media Source (Video)");
    setMinimumSize(500, 200);

    QVBoxLayout* mainLayout = new QVBoxLayout(this);

    QLabel* headerLabel = new QLabel("Media Source (Video)");
    headerLabel->setStyleSheet("font-size: 16px; font-weight: 700; padding: 8px; color: #bb9af7;");
    mainLayout->addWidget(headerLabel);

    QFormLayout* formLayout = new QFormLayout();

    m_nameEdit = new QLineEdit("Video");
    m_nameEdit->setPlaceholderText("Enter a name for this source");
    formLayout->addRow("Source Name:", m_nameEdit);

    QHBoxLayout* pathLayout = new QHBoxLayout();
    m_pathEdit = new QLineEdit();
    m_pathEdit->setReadOnly(true);
    pathLayout->addWidget(m_pathEdit);

    m_browseButton = new QPushButton("Browse...");
    connect(m_browseButton, &QPushButton::clicked, this, &MediaSourceConfigDialog::browseMedia);
    pathLayout->addWidget(m_browseButton);

    formLayout->addRow("Video File:", pathLayout);

    m_loopCheck = new QCheckBox("Loop video");
    m_loopCheck->setChecked(true);
    formLayout->addRow("", m_loopCheck);

    mainLayout->addLayout(formLayout);

    QLabel* hintLabel = new QLabel("Supported formats: MP4, MOV, WebM, AVI, MKV");
    hintLabel->setStyleSheet("color: #565f89; font-style: italic; padding: 8px;");
    mainLayout->addWidget(hintLabel);

    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttonBox, &QDialogButtonBox::accepted, this, [this]() {
        if (m_pathEdit->text().isEmpty()) {
            QMessageBox::warning(this, "No Video Selected",
                "Please select a video file.");
            return;
        }
        accept();
    });
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);
}

void MediaSourceConfigDialog::browseMedia() {
    QString fileName = QFileDialog::getOpenFileName(this, "Select Video File",
        QString(),
        "Video Files (*.mp4 *.mov *.webm *.avi *.mkv *.m4v);;All Files (*)");

    if (!fileName.isEmpty()) {
        m_pathEdit->setText(fileName);
    }
}

QString MediaSourceConfigDialog::sourceName() const {
    return m_nameEdit->text();
}

QString MediaSourceConfigDialog::mediaPath() const {
    return m_pathEdit->text();
}

bool MediaSourceConfigDialog::loop() const {
    return m_loopCheck->isChecked();
}

//=============================================================================
// ColorSourceConfigDialog Implementation
//=============================================================================

ColorSourceConfigDialog::ColorSourceConfigDialog(QWidget* parent)
    : QDialog(parent)
    , m_selectedColor(Qt::black)
{
    setupUI();
}

void ColorSourceConfigDialog::setupUI() {
    setWindowTitle("Add Color Source");
    setMinimumSize(400, 200);
    
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    QFormLayout* formLayout = new QFormLayout();
    
    // Source name
    m_nameEdit = new QLineEdit("Color");
    formLayout->addRow("Source Name:", m_nameEdit);
    
    // Color selection
    QHBoxLayout* colorLayout = new QHBoxLayout();
    
    m_colorPreview = new QWidget();
    m_colorPreview->setFixedSize(50, 30);
    m_colorPreview->setStyleSheet("background: #1a1b26; border: 1px solid #414868; border-radius: 4px;");
    colorLayout->addWidget(m_colorPreview);
    
    m_colorButton = new QPushButton("Choose Color...");
    connect(m_colorButton, &QPushButton::clicked, this, &ColorSourceConfigDialog::chooseColor);
    colorLayout->addWidget(m_colorButton);
    
    colorLayout->addStretch();
    
    formLayout->addRow("Color:", colorLayout);
    
    mainLayout->addLayout(formLayout);
    mainLayout->addStretch();
    
    // Buttons
    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttonBox);
}

void ColorSourceConfigDialog::chooseColor() {
    QColor color = QColorDialog::getColor(m_selectedColor, this);
    if (color.isValid()) {
        m_selectedColor = color;
        updatePreview();
    }
}

void ColorSourceConfigDialog::updatePreview() {
    m_colorPreview->setStyleSheet(
        QString("background: %1; border: 1px solid #414868; border-radius: 4px;")
        .arg(m_selectedColor.name()));
}

QString ColorSourceConfigDialog::sourceName() const {
    return m_nameEdit->text();
}

QColor ColorSourceConfigDialog::color() const {
    return m_selectedColor;
}

} // namespace UI
