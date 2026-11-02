#include "SourcePropertiesDialog.h"
#include "../core/VideoCapture.h"
#include "../core/ScreenCapture.h"
#include <QSet>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QTabWidget>
#include <QColorDialog>
#include <QFileDialog>
#include <QDebug>

namespace UI {

static QString makeUniqueSourceName(const QString& base, const QList<std::shared_ptr<Core::Source>>& sources, const QString& excludeSourceId = QString()) {
    QSet<QString> names;
    for (const auto& s : sources) {
        if (s->id() != excludeSourceId)
            names.insert(s->name().trimmed());
    }
    QString candidate = base.trimmed();
    if (candidate.isEmpty()) candidate = "Source";
    if (!names.contains(candidate)) return candidate;
    for (int n = 2; n < 1000; ++n) {
        QString next = candidate + " " + QString::number(n);
        if (!names.contains(next)) return next;
    }
    return candidate + " 999";
}

SourcePropertiesDialog::SourcePropertiesDialog(std::shared_ptr<Core::Source> source, std::shared_ptr<Core::Scene> scene, QWidget* parent)
    : QDialog(parent)
    , m_source(source)
    , m_scene(scene)
{
    setWindowTitle("Source Properties: " + m_source->name());
    setMinimumSize(500, 600);
    
    setupUI();
    loadValues();
}

SourcePropertiesDialog::~SourcePropertiesDialog() = default;

void SourcePropertiesDialog::setupUI() {
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    
    // Tab widget for organized properties
    QTabWidget* tabWidget = new QTabWidget();
    
    // General tab
    QWidget* generalTab = new QWidget();
    QVBoxLayout* generalLayout = new QVBoxLayout(generalTab);
    generalLayout->addWidget(createGeneralGroup());
    generalLayout->addWidget(createTransformGroup());
    generalLayout->addWidget(createAppearanceGroup());
    generalLayout->addStretch();
    tabWidget->addTab(generalTab, "General");
    
    // Source-specific tab
    QWidget* sourceTab = new QWidget();
    QVBoxLayout* sourceLayout = new QVBoxLayout(sourceTab);
    sourceLayout->addWidget(createSourceSpecificGroup());
    sourceLayout->addStretch();
    tabWidget->addTab(sourceTab, "Source Settings");

    // Filters tab (only for video/screen sources)
    if (m_source->type() == Core::SourceType::VideoCapture || 
        m_source->type() == Core::SourceType::ScreenCapture) {
        QWidget* filterTab = new QWidget();
        QVBoxLayout* filterLayout = new QVBoxLayout(filterTab);
        filterLayout->addWidget(createFiltersGroup());
        
        // Add specialized effects group
        QGroupBox* specializedGroup = new QGroupBox("Specialized Filters");
        QFormLayout* specializedLayout = new QFormLayout();
        
        auto createSpecSlider = [this, specializedLayout](const QString& label, QSlider** slider, QLabel** valLabel, int min, int max) {
            *slider = new QSlider(Qt::Horizontal);
            (*slider)->setRange(min, max);
            *valLabel = new QLabel("0");
            (*valLabel)->setMinimumWidth(30);
            QHBoxLayout* hl = new QHBoxLayout();
            hl->addWidget(*slider);
            hl->addWidget(*valLabel);
            specializedLayout->addRow(label, hl);
            connect(*slider, &QSlider::valueChanged, this, &SourcePropertiesDialog::onFilterSliderChanged);
        };
        
        createSpecSlider("Warm Cute Pink:", &m_pinkSlider, &m_pinkValLabel, 0, 100);
        createSpecSlider("Cinematic:", &m_cineSlider, &m_cineValLabel, 0, 100);
        
        m_monoCheckbox = new QCheckBox("Mono Color (Grayscale)");
        specializedLayout->addRow("", m_monoCheckbox);
        connect(m_monoCheckbox, &QCheckBox::checkStateChanged, this, &SourcePropertiesDialog::onFilterSliderChanged);
        
        createSpecSlider("Grind (Grain):", &m_grindSlider, &m_grindValLabel, 0, 100);
        
        specializedGroup->setLayout(specializedLayout);
        filterLayout->addWidget(specializedGroup);
        
        filterLayout->addStretch();
        tabWidget->addTab(filterTab, "Filters");
    }
    mainLayout->addWidget(tabWidget);
    
    // Buttons
    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Apply | QDialogButtonBox::Cancel);
    
    connect(buttonBox, &QDialogButtonBox::accepted, this, [this]() {
        applyChanges();
        accept();
    });
    
    connect(buttonBox->button(QDialogButtonBox::Apply), &QPushButton::clicked,
            this, &SourcePropertiesDialog::applyChanges);
    
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    
    mainLayout->addWidget(buttonBox);
}

QGroupBox* SourcePropertiesDialog::createGeneralGroup() {
    QGroupBox* group = new QGroupBox("General");
    QFormLayout* layout = new QFormLayout(group);
    
    // Name
    m_nameEdit = new QLineEdit();
    layout->addRow("Name:", m_nameEdit);
    
    // Visibility
    m_visibleCheckbox = new QCheckBox("Visible");
    layout->addRow("Visibility:", m_visibleCheckbox);
    
    // Type (read-only)
    QString typeName;
    switch (m_source->type()) {
        case Core::SourceType::VideoCapture: typeName = "📹 Camera"; break;
        case Core::SourceType::ScreenCapture: typeName = "🖥️ Screen Capture"; break;
        case Core::SourceType::Image: typeName = "🖼️ Image"; break;
        case Core::SourceType::Media: typeName = "🎬 Media (Video)"; break;
        case Core::SourceType::Text: typeName = "📝 Text"; break;
        case Core::SourceType::Color: typeName = "🎨 Color"; break;
    }
    QLabel* typeLabel = new QLabel(typeName);
    typeLabel->setObjectName("sourceTypeLabel");
    typeLabel->setStyleSheet("QLabel#sourceTypeLabel { font-style: italic; font-weight: 600; }");
    layout->addRow("Type:", typeLabel);
    
    return group;
}

QGroupBox* SourcePropertiesDialog::createTransformGroup() {
    QGroupBox* group = new QGroupBox("Transform");
    QFormLayout* layout = new QFormLayout(group);
    
    // Position
    QHBoxLayout* posLayout = new QHBoxLayout();
    m_xSpin = new QSpinBox();
    m_xSpin->setRange(-9999, 9999);
    m_xSpin->setSuffix(" px");
    posLayout->addWidget(new QLabel("X:"));
    posLayout->addWidget(m_xSpin);
    
    m_ySpin = new QSpinBox();
    m_ySpin->setRange(-9999, 9999);
    m_ySpin->setSuffix(" px");
    posLayout->addWidget(new QLabel("Y:"));
    posLayout->addWidget(m_ySpin);
    layout->addRow("Position:", posLayout);
    
    // Size
    QHBoxLayout* sizeLayout = new QHBoxLayout();
    m_widthSpin = new QSpinBox();
    m_widthSpin->setRange(1, 9999);
    m_widthSpin->setSuffix(" px");
    sizeLayout->addWidget(new QLabel("W:"));
    sizeLayout->addWidget(m_widthSpin);
    
    m_heightSpin = new QSpinBox();
    m_heightSpin->setRange(1, 9999);
    m_heightSpin->setSuffix(" px");
    sizeLayout->addWidget(new QLabel("H:"));
    sizeLayout->addWidget(m_heightSpin);
    layout->addRow("Size:", sizeLayout);
    
    // Quick actions
    QHBoxLayout* actionsLayout = new QHBoxLayout();
    
    QPushButton* centerBtn = new QPushButton("Center");
    connect(centerBtn, &QPushButton::clicked, this, [this]() {
        m_xSpin->setValue(1920/2 - m_widthSpin->value()/2);
        m_ySpin->setValue(1080/2 - m_heightSpin->value()/2);
    });
    actionsLayout->addWidget(centerBtn);
    
    QPushButton* fitBtn = new QPushButton("Fit to Screen");
    connect(fitBtn, &QPushButton::clicked, this, [this]() {
        m_xSpin->setValue(0);
        m_ySpin->setValue(0);
        m_widthSpin->setValue(1920);
        m_heightSpin->setValue(1080);
    });
    actionsLayout->addWidget(fitBtn);
    
    actionsLayout->addStretch();
    layout->addRow("Quick Actions:", actionsLayout);
    
    return group;
}

QGroupBox* SourcePropertiesDialog::createAppearanceGroup() {
    QGroupBox* group = new QGroupBox("Appearance");
    QFormLayout* layout = new QFormLayout(group);
    
    // Opacity
    QHBoxLayout* opacityLayout = new QHBoxLayout();
    m_opacitySlider = new QSlider(Qt::Horizontal);
    m_opacitySlider->setRange(0, 100);
    m_opacityLabel = new QLabel("100%");
    m_opacityLabel->setMinimumWidth(50);
    
    connect(m_opacitySlider, &QSlider::valueChanged, this, [this](int value) {
        m_opacityLabel->setText(QString("%1%").arg(value));
    });
    
    opacityLayout->addWidget(m_opacitySlider);
    opacityLayout->addWidget(m_opacityLabel);
    layout->addRow("Opacity:", opacityLayout);
    
    return group;
}

QGroupBox* SourcePropertiesDialog::createSourceSpecificGroup() {
    QGroupBox* group = new QGroupBox("Source-Specific Settings");
    QVBoxLayout* layout = new QVBoxLayout(group);
    
    switch (m_source->type()) {
        case Core::SourceType::VideoCapture: {
            QFormLayout* form = new QFormLayout();
            
            QString deviceId = m_source->data("deviceId").toString();
            QString deviceName = m_source->data("deviceName").toString();
            
            // Device selection (allow changing)
            QComboBox* deviceCombo = new QComboBox();
            deviceCombo->setMinimumWidth(300);
            
            // Load all available devices
            auto devices = Core::VideoCapture::getAvailableDevices();
            
            if (devices.isEmpty()) {
                deviceCombo->addItem("❌ No cameras detected", QString());
                deviceCombo->setEnabled(false);
            } else {
                // Group devices
                QList<Core::VideoCapture::DeviceInfo> internalDevices;
                QList<Core::VideoCapture::DeviceInfo> externalDevices;
                
                for (const auto& dev : devices) {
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
                
                // Add internal cameras
                int selectedIndex = -1;
                int currentIndex = 0;
                
                if (!internalDevices.isEmpty()) {
                    for (const auto& dev : internalDevices) {
                        QString displayName = QString("📱 %1 [Internal]").arg(dev.name);
                        deviceCombo->addItem(displayName, dev.id);
                        
                        if (dev.id == deviceId) {
                            selectedIndex = currentIndex;
                        }
                        currentIndex++;
                    }
                }
                
                // Add external cameras
                if (!externalDevices.isEmpty()) {
                    if (!internalDevices.isEmpty()) {
                        deviceCombo->insertSeparator(deviceCombo->count());
                        currentIndex++;
                    }
                    
                    for (const auto& dev : externalDevices) {
                        QString displayName = QString("📹 %1 [External]").arg(dev.name);
                        deviceCombo->addItem(displayName, dev.id);
                        
                        if (dev.id == deviceId) {
                            selectedIndex = currentIndex;
                        }
                        currentIndex++;
                    }
                }
                
                // Set current device
                if (selectedIndex >= 0) {
                    deviceCombo->setCurrentIndex(selectedIndex);
                }
            }
            
            // Add refresh button
            QHBoxLayout* deviceLayout = new QHBoxLayout();
            deviceLayout->addWidget(deviceCombo);
            
            QPushButton* refreshBtn = new QPushButton("🔄");
            refreshBtn->setToolTip("Refresh device list");
            refreshBtn->setMaximumWidth(35);
            connect(refreshBtn, &QPushButton::clicked, this, [deviceCombo, deviceId]() {
                deviceCombo->clear();
                auto devices = Core::VideoCapture::getAvailableDevices();
                
                if (devices.isEmpty()) {
                    deviceCombo->addItem("❌ No cameras detected", QString());
                    deviceCombo->setEnabled(false);
                    return;
                }
                
                deviceCombo->setEnabled(true);
                int selectedIndex = -1;
                int idx = 0;
                
                for (const auto& dev : devices) {
                    QString displayName = QString("📹 %1").arg(dev.name);
                    deviceCombo->addItem(displayName, dev.id);
                    if (dev.id == deviceId) {
                        selectedIndex = idx;
                    }
                    idx++;
                }
                
                if (selectedIndex >= 0) {
                    deviceCombo->setCurrentIndex(selectedIndex);
                }
            });
            deviceLayout->addWidget(refreshBtn);
            
            form->addRow("Camera Device:", deviceLayout);
            
            // Store device combo for later access
            connect(deviceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), 
                    this, [this, deviceCombo](int index) {
                QString newDeviceId = deviceCombo->currentData(Qt::UserRole).toString();
                if (!newDeviceId.isEmpty()) {
                    m_source->setData("deviceId", newDeviceId);
                    m_source->setData("deviceName", deviceCombo->currentText());
                    qDebug() << "Camera device changed to:" << deviceCombo->currentText();
                }
            });
            
            // Resolution selector
            QComboBox* resCombo = new QComboBox();
            resCombo->addItem("1920x1080 (Full HD)", QSize(1920, 1080));
            resCombo->addItem("1280x720 (HD)", QSize(1280, 720));
            resCombo->addItem("📷 960x540 (qHD)", QSize(960, 540));
            resCombo->addItem("📱 640x480 (VGA)", QSize(640, 480));
            resCombo->addItem("📹 640x360 (nHD)", QSize(640, 360));
            
            int width = m_source->data("width").toInt();
            int height = m_source->data("height").toInt();
            
            // Select current resolution
            for (int i = 0; i < resCombo->count(); i++) {
                QSize size = resCombo->itemData(i).toSize();
                if (size.width() == width && size.height() == height) {
                    resCombo->setCurrentIndex(i);
                    break;
                }
            }
            
            connect(resCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                    this, [this, resCombo](int index) {
                QSize size = resCombo->currentData().toSize();
                m_source->setData("width", size.width());
                m_source->setData("height", size.height());
                qDebug() << "Resolution changed to:" << size;
            });
            
            form->addRow("Resolution:", resCombo);
            
            // FPS selector
            QComboBox* fpsCombo = new QComboBox();
            fpsCombo->addItem("60 FPS (Smooth)", 60);
            fpsCombo->addItem("30 FPS (Standard)", 30);
            fpsCombo->addItem("24 FPS (Cinematic)", 24);
            fpsCombo->addItem("15 FPS (Low)", 15);
            
            int currentFps = m_source->data("fps").toInt();
            for (int i = 0; i < fpsCombo->count(); i++) {
                if (fpsCombo->itemData(i).toInt() == currentFps) {
                    fpsCombo->setCurrentIndex(i);
                    break;
                }
            }
            
            connect(fpsCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                    this, [this, fpsCombo](int index) {
                int fps = fpsCombo->currentData().toInt();
                m_source->setData("fps", fps);
                qDebug() << "FPS changed to:" << fps;
            });
            
            form->addRow("Frame Rate:", fpsCombo);
            
            // Flip Vertical: ON = fix upside-down (default for MacBook). OFF = undo if camera already correct.
            QCheckBox* flipCheck = new QCheckBox("Flip Vertical (fix upside-down camera)");
            bool flipVal = m_source->data("flipVertical").toBool();
            if (!m_source->data("flipVertical").isValid()) {
                flipVal = true;  // default ON for MacBook cameras
                m_source->setData("flipVertical", true);
            }
            flipCheck->setChecked(flipVal);
            flipCheck->setToolTip("ON = fix upside-down (default). Turn OFF if your camera appears inverted.");
            connect(flipCheck, &QCheckBox::toggled, this, [this](bool checked) {
                m_source->setData("flipVertical", checked);
            });
            form->addRow("", flipCheck);
            
            // Current status info
            QLabel* infoLabel = new QLabel(QString("Current: %1 x %2 @ %3 fps")
                .arg(width).arg(height).arg(currentFps));
            infoLabel->setStyleSheet("QLabel { color: #7aa2f7; font-style: italic; padding-top: 8px; font-weight: 600; }");
            form->addRow("", infoLabel);
            
            // Note about applying changes
            QLabel* noteLabel = new QLabel("💡 Note: Click 'Apply' to restart capture with new settings");
            noteLabel->setObjectName("settingsNote");
            noteLabel->setWordWrap(true);
            layout->addWidget(noteLabel);
            
            layout->addLayout(form);
            break;
        }
        
        case Core::SourceType::ScreenCapture: {
            QFormLayout* form = new QFormLayout();
            
            int displayId = m_source->data("displayId").toInt();
            
            // Display selection
            QComboBox* displayCombo = new QComboBox();
            auto displays = Core::ScreenCapture::getAvailableDisplays();
            
            if (displays.isEmpty()) {
                displayCombo->addItem("❌ No displays detected", -1);
                displayCombo->setEnabled(false);
            } else {
                int selectedIndex = 0;
                for (int i = 0; i < displays.size(); i++) {
                    const auto& display = displays[i];
                    QString displayName = QString("🖥️ Display %1 (%2x%3)")
                        .arg(display.displayId)
                        .arg(display.geometry.width())
                        .arg(display.geometry.height());
                    
                    if (display.isPrimary) {
                        displayName += " [Primary]";
                    }
                    
                    displayCombo->addItem(displayName, display.displayId);
                    
                    if (display.displayId == displayId) {
                        selectedIndex = i;
                    }
                }
                displayCombo->setCurrentIndex(selectedIndex);
            }
            
            connect(displayCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                    this, [this, displayCombo](int index) {
                int newDisplayId = displayCombo->currentData().toInt();
                m_source->setData("displayId", newDisplayId);
                qDebug() << "Display changed to:" << newDisplayId;
            });
            
            form->addRow("Display:", displayCombo);
            
            // Capture mode
            QComboBox* modeCombo = new QComboBox();
            modeCombo->addItem("🖥️ Full Screen", "fullscreen");
            modeCombo->addItem("🪟 Specific Window", "window");
            
            QString mode = m_source->data("captureMode").toString();
            if (mode == "window") {
                modeCombo->setCurrentIndex(1);
            }
            
            connect(modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                    this, [this, modeCombo](int index) {
                QString mode = modeCombo->currentData().toString();
                m_source->setData("captureMode", mode);
                qDebug() << "Capture mode changed to:" << mode;
            });
            
            form->addRow("Capture Mode:", modeCombo);
            
            layout->addLayout(form);
            break;
        }
        
        case Core::SourceType::Image: {
            QFormLayout* form = new QFormLayout();
            
            QString imagePath = m_source->data("imagePath").toString();
            QLineEdit* pathEdit = new QLineEdit(imagePath);
            pathEdit->setReadOnly(true);
            
            QPushButton* browseBtn = new QPushButton("Browse...");
            connect(browseBtn, &QPushButton::clicked, this, [this, pathEdit]() {
                QString path = QFileDialog::getOpenFileName(this, "Select Image",
                    QString(), "Images (*.png *.jpg *.jpeg *.bmp *.gif)");
                if (!path.isEmpty()) {
                    pathEdit->setText(path);
                    m_source->setData("imagePath", path);
                }
            });
            
            QHBoxLayout* pathLayout = new QHBoxLayout();
            pathLayout->addWidget(pathEdit);
            pathLayout->addWidget(browseBtn);
            
            form->addRow("Image File:", pathLayout);
            layout->addLayout(form);
            break;
        }

        case Core::SourceType::Media: {
            QFormLayout* form = new QFormLayout();

            QString mediaPath = m_source->data("mediaPath").toString();
            QLineEdit* pathEdit = new QLineEdit(mediaPath);
            pathEdit->setReadOnly(true);

            QPushButton* browseBtn = new QPushButton("Browse...");
            connect(browseBtn, &QPushButton::clicked, this, [this, pathEdit]() {
                QString path = QFileDialog::getOpenFileName(this, "Select Video File",
                    QString(), "Video Files (*.mp4 *.mov *.webm *.avi *.mkv);;All Files (*)");
                if (!path.isEmpty()) {
                    pathEdit->setText(path);
                    m_source->setData("mediaPath", path);
                    emit propertiesChanged(m_source->id());
                }
            });

            QHBoxLayout* pathLayout = new QHBoxLayout();
            pathLayout->addWidget(pathEdit);
            pathLayout->addWidget(browseBtn);

            form->addRow("Video File:", pathLayout);
            layout->addLayout(form);
            break;
        }
        
        case Core::SourceType::Text: {
            QFormLayout* form = new QFormLayout();
            
            QString text = m_source->data("text").toString();
            QLineEdit* textEdit = new QLineEdit(text);
            connect(textEdit, &QLineEdit::textChanged, this, [this](const QString& text) {
                m_source->setData("text", text);
            });
            form->addRow("Text:", textEdit);
            
            QPushButton* fontBtn = new QPushButton("Choose Font...");
            form->addRow("Font:", fontBtn);
            
            QPushButton* colorBtn = new QPushButton("Choose Color...");
            connect(colorBtn, &QPushButton::clicked, this, [this]() {
                QColor color = m_source->data("color").value<QColor>();
                color = QColorDialog::getColor(color, this, "Choose Text Color");
                if (color.isValid()) {
                    m_source->setData("color", color);
                }
            });
            form->addRow("Color:", colorBtn);
            
            layout->addLayout(form);
            break;
        }
        
        case Core::SourceType::Color: {
            QFormLayout* form = new QFormLayout();
            
            QColor color = m_source->data("color").value<QColor>();
            QPushButton* colorBtn = new QPushButton("Choose Color...");
            colorBtn->setStyleSheet(QString("background: %1; border: 1px solid #414868; border-radius: 4px;").arg(color.name()));
            
            connect(colorBtn, &QPushButton::clicked, this, [this, colorBtn]() {
                QColor color = m_source->data("color").value<QColor>();
                color = QColorDialog::getColor(color, this, "Choose Color");
                if (color.isValid()) {
                    m_source->setData("color", color);
                    colorBtn->setStyleSheet(QString("background: %1; border: 1px solid #414868; border-radius: 4px;").arg(color.name()));
                }
            });
            
            form->addRow("Color:", colorBtn);
            layout->addLayout(form);
            break;
        }
    }
    
    return group;
}

QGroupBox* SourcePropertiesDialog::createFiltersGroup() {
    QGroupBox* group = new QGroupBox("Video Enhancement Filters");
    QVBoxLayout* mainLayout = new QVBoxLayout(group);

    // Beauty / Skin Smoothing
    QGroupBox* beautyGroup = new QGroupBox("Beauty");
    QFormLayout* beautyLayout = new QFormLayout();
    m_skinSmoothSlider = new QSlider(Qt::Horizontal);
    m_skinSmoothSlider->setRange(0, 100);
    m_skinSmoothSlider->setMinimumWidth(220);
    m_skinSmoothValLabel = new QLabel("0");
    m_skinSmoothValLabel->setMinimumWidth(30);
    QWidget* skinRow = new QWidget();
    QHBoxLayout* skinLayout = new QHBoxLayout(skinRow);
    skinLayout->setContentsMargins(0, 0, 0, 0);
    skinLayout->addWidget(m_skinSmoothSlider);
    skinLayout->addWidget(m_skinSmoothValLabel);
    beautyLayout->addRow("Skin Smoothing:", skinRow);
    beautyGroup->setLayout(beautyLayout);
    mainLayout->addWidget(beautyGroup);

    // Color Grading
    QGroupBox* colorGroup = new QGroupBox("Color Grading");
    QFormLayout* colorLayout = new QFormLayout();
    
    auto createSliderRow = [this](QFormLayout* targetLayout, const QString& label, QSlider** slider, QLabel** valLabel, int min, int max) {
        *slider = new QSlider(Qt::Horizontal);
        (*slider)->setRange(min, max);
        (*slider)->setMinimumWidth(220);
        *valLabel = new QLabel("0");
        (*valLabel)->setMinimumWidth(30);
        QWidget* rowWidget = new QWidget();
        QHBoxLayout* hl = new QHBoxLayout(rowWidget);
        hl->setContentsMargins(0, 0, 0, 0);
        hl->addWidget(*slider);
        hl->addWidget(*valLabel);
        targetLayout->addRow(label, rowWidget);
        connect(*slider, &QSlider::valueChanged, this, &SourcePropertiesDialog::onFilterSliderChanged);
    };

    createSliderRow(colorLayout, "Brightness:", &m_brightnessSlider, &m_brightnessValLabel, -100, 100);
    createSliderRow(colorLayout, "Contrast:", &m_contrastSlider, &m_contrastValLabel, -100, 100);
    createSliderRow(colorLayout, "Saturation:", &m_saturationSlider, &m_saturationValLabel, -100, 100);
    colorGroup->setLayout(colorLayout);
    mainLayout->addWidget(colorGroup);

    // Lighting
    QGroupBox* lightGroup = new QGroupBox("Lighting");
    QFormLayout* lightLayout = new QFormLayout();
    createSliderRow(lightLayout, "Exposure:", &m_exposureSlider, &m_exposureValLabel, -100, 100);
    
    m_gammaSlider = new QSlider(Qt::Horizontal);
    m_gammaSlider->setRange(50, 150);
    m_gammaSlider->setMinimumWidth(220);
    m_gammaValLabel = new QLabel("100");
    m_gammaValLabel->setMinimumWidth(30);
    QWidget* gammaRow = new QWidget();
    QHBoxLayout* gammaLayout = new QHBoxLayout(gammaRow);
    gammaLayout->setContentsMargins(0, 0, 0, 0);
    gammaLayout->addWidget(m_gammaSlider);
    gammaLayout->addWidget(m_gammaValLabel);
    lightLayout->addRow("Gamma:", gammaRow);
    lightGroup->setLayout(lightLayout);
    mainLayout->addWidget(lightGroup);

    connect(m_skinSmoothSlider, &QSlider::valueChanged, this, &SourcePropertiesDialog::onFilterSliderChanged);
    connect(m_gammaSlider, &QSlider::valueChanged, this, &SourcePropertiesDialog::onFilterSliderChanged);

    // Quality / 4K Enhance (denoise + sharpening + low light)
    QGroupBox* qualityGroup = new QGroupBox("Quality / 4K Enhance");
    QFormLayout* qualityLayout = new QFormLayout();
    m_qualityStrengthSlider = new QSlider(Qt::Horizontal);
    m_qualityStrengthSlider->setRange(0, 100);
    m_qualityStrengthSlider->setMinimumWidth(220);
    m_qualityStrengthSlider->setToolTip("Sharpening and denoising for a crisp 4K look.");
    m_qualityStrengthValLabel = new QLabel("0");
    m_qualityStrengthValLabel->setMinimumWidth(30);
    QWidget* qualityStrengthRow = new QWidget();
    QHBoxLayout* qualityStrengthLayout = new QHBoxLayout(qualityStrengthRow);
    qualityStrengthLayout->setContentsMargins(0, 0, 0, 0);
    qualityStrengthLayout->addWidget(m_qualityStrengthSlider);
    qualityStrengthLayout->addWidget(m_qualityStrengthValLabel);
    qualityLayout->addRow("Strength (sharpness + denoise):", qualityStrengthRow);

    m_qualityLowLightSlider = new QSlider(Qt::Horizontal);
    m_qualityLowLightSlider->setRange(0, 100);
    m_qualityLowLightSlider->setMinimumWidth(220);
    m_qualityLowLightSlider->setToolTip("Extra denoise and brightness lift for low-light video.");
    m_qualityLowLightValLabel = new QLabel("0");
    m_qualityLowLightValLabel->setMinimumWidth(30);
    QWidget* qualityLowLightRow = new QWidget();
    QHBoxLayout* qualityLowLightLayout = new QHBoxLayout(qualityLowLightRow);
    qualityLowLightLayout->setContentsMargins(0, 0, 0, 0);
    qualityLowLightLayout->addWidget(m_qualityLowLightSlider);
    qualityLowLightLayout->addWidget(m_qualityLowLightValLabel);
    qualityLayout->addRow("Low light boost:", qualityLowLightRow);

    qualityGroup->setLayout(qualityLayout);
    mainLayout->addWidget(qualityGroup);
    connect(m_qualityStrengthSlider, &QSlider::valueChanged, this, &SourcePropertiesDialog::onFilterSliderChanged);
    connect(m_qualityLowLightSlider, &QSlider::valueChanged, this, &SourcePropertiesDialog::onFilterSliderChanged);

    // Reset button
    QPushButton* resetBtn = new QPushButton("Restore Filter Defaults");
    connect(resetBtn, &QPushButton::clicked, this, [this]() {
        m_skinSmoothSlider->setValue(0);
        m_brightnessSlider->setValue(0);
        m_contrastSlider->setValue(0);
        m_saturationSlider->setValue(0);
        m_exposureSlider->setValue(0);
        m_gammaSlider->setValue(100);
        if (m_qualityStrengthSlider) m_qualityStrengthSlider->setValue(0);
        if (m_qualityLowLightSlider) m_qualityLowLightSlider->setValue(0);
    });
    mainLayout->addWidget(resetBtn);

    return group;
}

void SourcePropertiesDialog::onFilterSliderChanged() {
    if (m_skinSmoothValLabel) m_skinSmoothValLabel->setText(QString::number(m_skinSmoothSlider->value()));
    if (m_brightnessValLabel) m_brightnessValLabel->setText(QString::number(m_brightnessSlider->value()));
    if (m_contrastValLabel) m_contrastValLabel->setText(QString::number(m_contrastSlider->value()));
    if (m_saturationValLabel) m_saturationValLabel->setText(QString::number(m_saturationSlider->value()));
    if (m_exposureValLabel) m_exposureValLabel->setText(QString::number(m_exposureSlider->value()));
    if (m_gammaValLabel) m_gammaValLabel->setText(QString::number(m_gammaSlider->value()));
    
    if (m_pinkValLabel) m_pinkValLabel->setText(QString::number(m_pinkSlider->value()));
    if (m_cineValLabel) m_cineValLabel->setText(QString::number(m_cineSlider->value()));
    if (m_grindValLabel) m_grindValLabel->setText(QString::number(m_grindSlider->value()));
    if (m_qualityStrengthValLabel) m_qualityStrengthValLabel->setText(QString::number(m_qualityStrengthSlider ? m_qualityStrengthSlider->value() : 0));
    if (m_qualityLowLightValLabel) m_qualityLowLightValLabel->setText(QString::number(m_qualityLowLightSlider ? m_qualityLowLightSlider->value() : 0));

    if (m_skinSmoothSlider) {
        int qStrength = m_qualityStrengthSlider ? m_qualityStrengthSlider->value() : 0;
        int qLowLight = m_qualityLowLightSlider ? m_qualityLowLightSlider->value() : 0;
        emit filtersChanged(m_source->id(),
            m_skinSmoothSlider->value(),
            m_brightnessSlider->value(),
            m_contrastSlider->value(),
            m_saturationSlider->value(),
            m_exposureSlider->value(),
            m_gammaSlider->value(),
            m_pinkSlider->value(),
            m_cineSlider->value(),
            m_monoCheckbox->isChecked(),
            m_grindSlider->value(),
            qStrength,
            qLowLight);
    }
}

void SourcePropertiesDialog::loadValues() {
    // General
    m_nameEdit->setText(m_source->name());
    m_visibleCheckbox->setChecked(m_source->isVisible());
    
    // Transform
    QRect bounds = m_source->bounds();
    m_xSpin->setValue(bounds.x());
    m_ySpin->setValue(bounds.y());
    m_widthSpin->setValue(bounds.width());
    m_heightSpin->setValue(bounds.height());
    
    // Appearance
    int opacity = static_cast<int>(m_source->opacity() * 100);
    m_opacitySlider->setValue(opacity);
    m_opacityLabel->setText(QString("%1%").arg(opacity));

    // Filters
    if (m_skinSmoothSlider) {
        m_skinSmoothSlider->setValue(m_source->data("skinSmoothing").toInt());
        m_brightnessSlider->setValue(m_source->data("brightness").toInt());
        m_contrastSlider->setValue(m_source->data("contrast").toInt());
        m_saturationSlider->setValue(m_source->data("saturation").toInt());
        m_exposureSlider->setValue(m_source->data("exposure").toInt());
        int gamma = m_source->data("gamma").toInt();
        m_gammaSlider->setValue(gamma == 0 ? 100 : gamma);
        
        m_pinkSlider->setValue(m_source->data("warmPink").toInt());
        m_cineSlider->setValue(m_source->data("cinematic").toInt());
        m_monoCheckbox->setChecked(m_source->data("monoColor").toBool());
        m_grindSlider->setValue(m_source->data("grind").toInt());
        if (m_qualityStrengthSlider) m_qualityStrengthSlider->setValue(m_source->data("qualityStrength").toInt());
        if (m_qualityLowLightSlider) m_qualityLowLightSlider->setValue(m_source->data("qualityLowLight").toInt());

        onFilterSliderChanged(); // Update labels
    }
}

void SourcePropertiesDialog::applyChanges() {
    // Apply general settings (ensure unique name)
    QString newName = m_nameEdit->text().trimmed();
    if (!newName.isEmpty() && newName != m_source->name()) {
        QString uniqueName = m_scene ? makeUniqueSourceName(newName, m_scene->sources(), m_source->id()) : newName;
        m_source->setName(uniqueName);
    }
    m_source->setVisible(m_visibleCheckbox->isChecked());
    
    // Apply transform
    QRect newBounds(
        m_xSpin->value(),
        m_ySpin->value(),
        m_widthSpin->value(),
        m_heightSpin->value()
    );
    m_source->setBounds(newBounds);
    
    // Apply appearance
    float opacity = m_opacitySlider->value() / 100.0f;
    m_source->setOpacity(opacity);

    // Apply filters
    if (m_skinSmoothSlider) {
        m_source->setData("skinSmoothing", m_skinSmoothSlider->value());
        m_source->setData("brightness", m_brightnessSlider->value());
        m_source->setData("contrast", m_contrastSlider->value());
        m_source->setData("saturation", m_saturationSlider->value());
        m_source->setData("exposure", m_exposureSlider->value());
        m_source->setData("gamma", m_gammaSlider->value());
        
        m_source->setData("warmPink", m_pinkSlider->value());
        m_source->setData("cinematic", m_cineSlider->value());
        m_source->setData("monoColor", m_monoCheckbox->isChecked());
        m_source->setData("grind", m_grindSlider->value());
        if (m_qualityStrengthSlider) m_source->setData("qualityStrength", m_qualityStrengthSlider->value());
        if (m_qualityLowLightSlider) m_source->setData("qualityLowLight", m_qualityLowLightSlider->value());
    }

    emit propertiesChanged(m_source->id());
}

} // namespace UI
