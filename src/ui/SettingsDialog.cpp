#include "SettingsDialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QStandardPaths>
#include <QSettings>

namespace UI {

SettingsDialog::SettingsDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("Settings");
    setMinimumSize(600, 500);
    
    setupUI();
    loadSettings();
}

SettingsDialog::~SettingsDialog() = default;

void SettingsDialog::setupUI() {
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    
    m_tabWidget = new QTabWidget(this);
    
    setupVideoTab();
    setupAudioTab();
    setupRecordingTab();
    setupAutoSwitcherTab();
    setupGeneralTab();
    
    mainLayout->addWidget(m_tabWidget);
    
    // Dialog buttons
    QDialogButtonBox* buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults,
        this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &SettingsDialog::onAccepted);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttonBox->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked,
            this, &SettingsDialog::onRestoreDefaults);
    mainLayout->addWidget(buttonBox);
}

void SettingsDialog::setupVideoTab() {
    QWidget* videoTab = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(videoTab);
    
    QGroupBox* videoGroup = new QGroupBox("Video Settings");
    QFormLayout* formLayout = new QFormLayout();
    
    // Output / Canvas aspect ratio (camera and preview default: landscape 16:9)
    m_aspectRatioCombo = new QComboBox();
    m_aspectRatioCombo->addItem("16:9 Landscape (default)", QSize(1920, 1080));
    m_aspectRatioCombo->addItem("9:16 Portrait", QSize(1080, 1920));
    m_aspectRatioCombo->addItem("1:1 Square", QSize(1080, 1080));
    m_aspectRatioCombo->addItem("4:3", QSize(1920, 1440));
    m_aspectRatioCombo->addItem("3:4", QSize(1440, 1920));
    m_aspectRatioCombo->setToolTip("Output and preview canvas format. Camera is shown in this aspect ratio.");
    formLayout->addRow("Output format:", m_aspectRatioCombo);
    
    // Resolution (for recording; can match output or be overridden)
    m_resolutionCombo = new QComboBox();
    m_resolutionCombo->addItem("1920x1080 (Full HD)", QSize(1920, 1080));
    m_resolutionCombo->addItem("1280x720 (HD)", QSize(1280, 720));
    m_resolutionCombo->addItem("3840x2160 (4K)", QSize(3840, 2160));
    m_resolutionCombo->addItem("1080x1920 (Portrait)", QSize(1080, 1920));
    m_resolutionCombo->addItem("1080x1080 (Square)", QSize(1080, 1080));
    formLayout->addRow("Recording resolution:", m_resolutionCombo);
    
    // FPS
    m_fpsSpinBox = new QSpinBox();
    m_fpsSpinBox->setRange(15, 60);
    m_fpsSpinBox->setValue(30);
    m_fpsSpinBox->setSuffix(" fps");
    formLayout->addRow("Frame Rate:", m_fpsSpinBox);
    
    // Codec
    m_codecCombo = new QComboBox();
    m_codecCombo->addItem("H.264", static_cast<int>(Core::Recorder::Codec::H264));
    m_codecCombo->addItem("H.265", static_cast<int>(Core::Recorder::Codec::H265));
#ifdef PLATFORM_MACOS
    m_codecCombo->addItem("H.264 (VideoToolbox)", static_cast<int>(Core::Recorder::Codec::H264_VIDEOTOOLBOX));
    m_codecCombo->addItem("H.265 (VideoToolbox)", static_cast<int>(Core::Recorder::Codec::H265_VIDEOTOOLBOX));
#endif
    connect(m_codecCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsDialog::onCodecChanged);
    formLayout->addRow("Codec:", m_codecCombo);
    
    // Video bitrate
    m_videoBitrateSpinBox = new QSpinBox();
    m_videoBitrateSpinBox->setRange(1000, 100000); // Up to 100 Mbps
    m_videoBitrateSpinBox->setValue(10000); // 10 Mbps default for professional look
    m_videoBitrateSpinBox->setSuffix(" kbps");
    m_videoBitrateSpinBox->setSingleStep(1000);
    
    // Quick bitrate presets
    m_videoQualityPresetCombo = new QComboBox();
    m_videoQualityPresetCombo->addItem("Standard (5 Mbps)", 5000);
    m_videoQualityPresetCombo->addItem("High (10 Mbps)", 10000);
    m_videoQualityPresetCombo->addItem("Pro (25 Mbps)", 25000);
    m_videoQualityPresetCombo->addItem("Master (50 Mbps)", 50000);
    m_videoQualityPresetCombo->addItem("Custom", -1);
    m_videoQualityPresetCombo->setCurrentIndex(1); // High default
    
    connect(m_videoQualityPresetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        int bitrate = m_videoQualityPresetCombo->itemData(index).toInt();
        if (bitrate > 0) {
            m_videoBitrateSpinBox->setValue(bitrate);
        }
    });
    
    formLayout->addRow("Video Bitrate:", m_videoBitrateSpinBox);
    formLayout->addRow("Quality Preset:", m_videoQualityPresetCombo);
    
    videoGroup->setLayout(formLayout);
    layout->addWidget(videoGroup);
    layout->addStretch();
    
    m_tabWidget->addTab(videoTab, "Video");
}

void SettingsDialog::setupAudioTab() {
    QWidget* audioTab = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(audioTab);

    QGroupBox* audioGroup = new QGroupBox("Audio Settings");
    QFormLayout* formLayout = new QFormLayout();

    // Microphone device (real-time capture source)
    m_micDeviceCombo = new QComboBox();
    m_micDeviceCombo->setToolTip("Microphone used for recording. Quality uses the sample rate and channels below.");
    refreshMicDeviceList();
    formLayout->addRow("Microphone:", m_micDeviceCombo);

    // Sample rate (quality: 48 kHz recommended for capture)
    m_sampleRateCombo = new QComboBox();
    m_sampleRateCombo->addItem("44100 Hz", 44100);
    m_sampleRateCombo->addItem("48000 Hz", 48000);
    m_sampleRateCombo->setCurrentIndex(1);
    m_sampleRateCombo->setToolTip("Higher sample rate improves capture quality. 48 kHz is recommended.");
    formLayout->addRow("Sample Rate:", m_sampleRateCombo);

    // Channels (stereo for quality)
    m_channelsCombo = new QComboBox();
    m_channelsCombo->addItem("Mono", 1);
    m_channelsCombo->addItem("Stereo", 2);
    m_channelsCombo->setCurrentIndex(1);
    formLayout->addRow("Channels:", m_channelsCombo);
    
    // Audio bitrate (256 kbps = broadcast-quality default)
    m_audioBitrateSpinBox = new QSpinBox();
    m_audioBitrateSpinBox->setRange(64, 320);
    m_audioBitrateSpinBox->setValue(256);
    m_audioBitrateSpinBox->setSuffix(" kbps");
    m_audioBitrateSpinBox->setSingleStep(32);
    m_audioBitrateSpinBox->setToolTip("Higher bitrate = cleaner sound. 256 kbps recommended for broadcast.");
    formLayout->addRow("Audio Bitrate:", m_audioBitrateSpinBox);
    
    audioGroup->setLayout(formLayout);
    layout->addWidget(audioGroup);
    layout->addStretch();
    
    m_tabWidget->addTab(audioTab, "Audio");
}

void SettingsDialog::setupRecordingTab() {
    QWidget* recordingTab = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(recordingTab);
    
    QGroupBox* recordingGroup = new QGroupBox("Recording Settings");
    QFormLayout* formLayout = new QFormLayout();
    
    // Output path
    QHBoxLayout* pathLayout = new QHBoxLayout();
    m_outputPathEdit = new QLineEdit();
    QString defaultPath = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    m_outputPathEdit->setText(defaultPath);
    m_outputPathEdit->setPlaceholderText("Recording output directory");
    pathLayout->addWidget(m_outputPathEdit);
    
    m_browseButton = new QPushButton("Browse...");
    connect(m_browseButton, &QPushButton::clicked, this, &SettingsDialog::onBrowseOutputPath);
    pathLayout->addWidget(m_browseButton);
    
    formLayout->addRow("Output Path:", pathLayout);
    
    recordingGroup->setLayout(formLayout);
    layout->addWidget(recordingGroup);
    layout->addStretch();
    
    m_tabWidget->addTab(recordingTab, "Recording");
}

void SettingsDialog::setupAutoSwitcherTab() {
    QWidget* autoSwitchTab = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(autoSwitchTab);
    
    QGroupBox* autoSwitchGroup = new QGroupBox("Auto-Switcher Settings");
    QVBoxLayout* groupLayout = new QVBoxLayout();
    
    m_autoSwitchEnabledCheck = new QCheckBox("Enable auto-switching");
    groupLayout->addWidget(m_autoSwitchEnabledCheck);
    
    QFormLayout* formLayout = new QFormLayout();
    
    // Inactivity timeout
    m_inactivityTimeoutSpinBox = new QSpinBox();
    m_inactivityTimeoutSpinBox->setRange(5, 300);
    m_inactivityTimeoutSpinBox->setValue(30);
    m_inactivityTimeoutSpinBox->setSuffix(" seconds");
    formLayout->addRow("Inactivity Timeout:", m_inactivityTimeoutSpinBox);
    
    groupLayout->addLayout(formLayout);
    
    // Rule options
    m_switchOnMonitorChangeCheck = new QCheckBox("Switch scene when mouse moves to different monitor");
    m_switchOnMonitorChangeCheck->setChecked(true);
    groupLayout->addWidget(m_switchOnMonitorChangeCheck);
    
    m_switchOnWindowChangeCheck = new QCheckBox("Switch scene when active window changes");
    groupLayout->addWidget(m_switchOnWindowChangeCheck);
    
    QFrame* separator = new QFrame();
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Sunken);
    groupLayout->addWidget(separator);
    
    m_autoCycleEnabledCheck = new QCheckBox("Auto-cycle through all scenes");
    groupLayout->addWidget(m_autoCycleEnabledCheck);
    
    QFormLayout* cycleFormLayout = new QFormLayout();
    m_cycleIntervalSpinBox = new QSpinBox();
    m_cycleIntervalSpinBox->setRange(1, 3600);
    m_cycleIntervalSpinBox->setValue(5);
    m_cycleIntervalSpinBox->setSuffix(" seconds");
    cycleFormLayout->addRow("Cycle Interval:", m_cycleIntervalSpinBox);
    groupLayout->addLayout(cycleFormLayout);
    
    autoSwitchGroup->setLayout(groupLayout);
    layout->addWidget(autoSwitchGroup);
    layout->addStretch();
    
    m_tabWidget->addTab(autoSwitchTab, "Auto-Switcher");
}

void SettingsDialog::setupGeneralTab() {
    QWidget* generalTab = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(generalTab);
    
    QGroupBox* generalGroup = new QGroupBox("General Settings");
    QVBoxLayout* groupLayout = new QVBoxLayout();
    
    m_showFPSCheck = new QCheckBox("Show FPS counter in preview");
    groupLayout->addWidget(m_showFPSCheck);
    
    m_hardwareAccelCheck = new QCheckBox("Use hardware acceleration (GPU)");
    m_hardwareAccelCheck->setChecked(true);
    groupLayout->addWidget(m_hardwareAccelCheck);
    
    generalGroup->setLayout(groupLayout);
    layout->addWidget(generalGroup);
    layout->addStretch();
    
    m_tabWidget->addTab(generalTab, "General");
}

Core::Recorder::Settings SettingsDialog::getRecorderSettings() const {
    Core::Recorder::Settings settings;
    
    // Video settings
    QSize resolution = m_resolutionCombo->currentData().toSize();
    settings.width = resolution.width();
    settings.height = resolution.height();
    settings.fps = m_fpsSpinBox->value();
    settings.videoBitrate = m_videoBitrateSpinBox->value() * 1000; // Convert to bps
    settings.codec = static_cast<Core::Recorder::Codec>(m_codecCombo->currentData().toInt());
    
    // Audio settings
    settings.audioInputDeviceId = m_micDeviceCombo->currentData().toString();
    if (settings.audioInputDeviceId.isEmpty())
        settings.audioInputDeviceId = QStringLiteral("default");
    settings.audioSampleRate = m_sampleRateCombo->currentData().toInt();
    settings.audioChannels = m_channelsCombo->currentData().toInt();
    settings.audioBitrate = m_audioBitrateSpinBox->value() * 1000; // Convert to bps

    // Output path
    settings.outputPath = m_outputPathEdit->text();
    
    return settings;
}

void SettingsDialog::setRecorderSettings(const Core::Recorder::Settings& settings) {
    // Find matching resolution
    for (int i = 0; i < m_resolutionCombo->count(); ++i) {
        QSize size = m_resolutionCombo->itemData(i).toSize();
        if (size.width() == settings.width && size.height() == settings.height) {
            m_resolutionCombo->setCurrentIndex(i);
            break;
        }
    }
    
    m_fpsSpinBox->setValue(settings.fps);
    m_videoBitrateSpinBox->setValue(settings.videoBitrate / 1000);
    if (m_micDeviceCombo) {
        int idx = m_micDeviceCombo->findData(settings.audioInputDeviceId);
        if (idx >= 0) m_micDeviceCombo->setCurrentIndex(idx);
        else if (m_micDeviceCombo->count() > 0) m_micDeviceCombo->setCurrentIndex(0);
    }
    m_audioBitrateSpinBox->setValue(settings.audioBitrate / 1000);
    m_outputPathEdit->setText(settings.outputPath);
}

bool SettingsDialog::isAutoSwitcherEnabled() const {
    return m_autoSwitchEnabledCheck->isChecked();
}

void SettingsDialog::setAutoSwitcherEnabled(bool enabled) {
    m_autoSwitchEnabledCheck->setChecked(enabled);
}

int SettingsDialog::getInactivityTimeout() const {
    return m_inactivityTimeoutSpinBox->value();
}

void SettingsDialog::setInactivityTimeout(int seconds) {
    m_inactivityTimeoutSpinBox->setValue(seconds);
}

bool SettingsDialog::isAutoCycleEnabled() const {
    return m_autoCycleEnabledCheck->isChecked();
}

void SettingsDialog::setAutoCycleEnabled(bool enabled) {
    m_autoCycleEnabledCheck->setChecked(enabled);
}

int SettingsDialog::getCycleInterval() const {
    return m_cycleIntervalSpinBox->value();
}

void SettingsDialog::setCycleInterval(int seconds) {
    m_cycleIntervalSpinBox->setValue(seconds);
}

QSize SettingsDialog::getOutputSize() const {
    // Use recording resolution so canvas, preview, and recording all match
    if (m_resolutionCombo && m_resolutionCombo->currentIndex() >= 0) {
        QSize r = m_resolutionCombo->currentData().toSize();
        if (r.width() > 0 && r.height() > 0) return r;
    }
    if (m_aspectRatioCombo && m_aspectRatioCombo->currentIndex() >= 0) {
        return m_aspectRatioCombo->currentData().toSize();
    }
    return QSize(1920, 1080); // default 16:9 landscape
}

void SettingsDialog::onAccepted() {
    saveSettings();
    emit settingsChanged();
    accept();
}

void SettingsDialog::onBrowseOutputPath() {
    QString dir = QFileDialog::getExistingDirectory(
        this,
        "Select Output Directory",
        m_outputPathEdit->text(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
    );
    
    if (!dir.isEmpty()) {
        m_outputPathEdit->setText(dir);
    }
}

void SettingsDialog::onCodecChanged(int index) {
    // Adjust bitrate recommendations based on codec
    Core::Recorder::Codec codec = static_cast<Core::Recorder::Codec>(
        m_codecCombo->currentData().toInt());
    
    if (codec == Core::Recorder::Codec::H265 || 
        codec == Core::Recorder::Codec::H265_VIDEOTOOLBOX) {
        // H.265 can use lower bitrate for same quality
        if (m_videoBitrateSpinBox->value() >= 5000) {
            m_videoBitrateSpinBox->setValue(3000);
        }
    }
}

void SettingsDialog::onRestoreDefaults() {
    if (m_aspectRatioCombo) m_aspectRatioCombo->setCurrentIndex(0); // 16:9 landscape
    m_resolutionCombo->setCurrentIndex(0);
    m_fpsSpinBox->setValue(30);
    m_videoQualityPresetCombo->setCurrentIndex(2); // High (10 Mbps)
    m_videoBitrateSpinBox->setValue(10000);
    if (m_micDeviceCombo && m_micDeviceCombo->count() > 0) m_micDeviceCombo->setCurrentIndex(0);
    m_sampleRateCombo->setCurrentIndex(1);
    m_channelsCombo->setCurrentIndex(1);
    m_audioBitrateSpinBox->setValue(256);
    m_inactivityTimeoutSpinBox->setValue(30);
    m_autoSwitchEnabledCheck->setChecked(false);
    m_autoCycleEnabledCheck->setChecked(false);
    m_cycleIntervalSpinBox->setValue(5);
    m_showFPSCheck->setChecked(false);
    m_hardwareAccelCheck->setChecked(true);
}

void SettingsDialog::showAudioTab() {
    if (m_tabWidget) {
        QSettings s;
        QString savedId = s.value("Audio/micDeviceId", "default").toString();
        refreshMicDeviceList(savedId);
        m_tabWidget->setCurrentIndex(1);
    }
}

void SettingsDialog::refreshMicDeviceList(const QString& selectDeviceId) {
    if (!m_micDeviceCombo) return;
    m_micDeviceCombo->clear();
    const auto devices = Core::AudioCapture::getAvailableDevices();
    for (const auto& dev : devices) {
        m_micDeviceCombo->addItem(dev.name, dev.id);
    }
    if (m_micDeviceCombo->count() == 0) {
        m_micDeviceCombo->addItem("Default", QStringLiteral("default"));
    }
    int idx = selectDeviceId.isEmpty() ? 0 : m_micDeviceCombo->findData(selectDeviceId);
    if (idx < 0) idx = 0;
    m_micDeviceCombo->setCurrentIndex(idx);
}

void SettingsDialog::loadSettings() {
    QSettings s;

    s.beginGroup("Video");
    int aspectIndex = s.value("outputFormat", 0).toInt();
    if (aspectIndex == 2) aspectIndex = 0;
    if (m_aspectRatioCombo && aspectIndex >= 0 && aspectIndex < m_aspectRatioCombo->count())
        m_aspectRatioCombo->setCurrentIndex(aspectIndex);
    if (m_resolutionCombo) {
        int i = s.value("resolution", 0).toInt();
        if (i >= 0 && i < m_resolutionCombo->count()) m_resolutionCombo->setCurrentIndex(i);
    }
    if (m_fpsSpinBox) m_fpsSpinBox->setValue(s.value("fps", 30).toInt());
    if (m_codecCombo) {
        int i = s.value("codec", 0).toInt();
        if (i >= 0 && i < m_codecCombo->count()) m_codecCombo->setCurrentIndex(i);
    }
    if (m_videoBitrateSpinBox) m_videoBitrateSpinBox->setValue(s.value("videoBitrate", 10000).toInt());
    if (m_videoQualityPresetCombo) m_videoQualityPresetCombo->setCurrentIndex(s.value("videoQualityPreset", 2).toInt());
    s.endGroup();

    s.beginGroup("Audio");
    if (m_micDeviceCombo) {
        QString savedId = s.value("micDeviceId", "default").toString();
        int idx = m_micDeviceCombo->findData(savedId);
        if (idx >= 0) m_micDeviceCombo->setCurrentIndex(idx);
        else if (m_micDeviceCombo->count() > 0) m_micDeviceCombo->setCurrentIndex(0);
    }
    if (m_sampleRateCombo) {
        int i = s.value("sampleRate", 1).toInt();
        if (i >= 0 && i < m_sampleRateCombo->count()) m_sampleRateCombo->setCurrentIndex(i);
    }
    if (m_channelsCombo) {
        int i = s.value("channels", 1).toInt();
        if (i >= 0 && i < m_channelsCombo->count()) m_channelsCombo->setCurrentIndex(i);
    }
    if (m_audioBitrateSpinBox) m_audioBitrateSpinBox->setValue(s.value("audioBitrate", 256).toInt());
    s.endGroup();

    s.beginGroup("Recording");
    if (m_outputPathEdit) {
        QString path = s.value("outputPath").toString();
        if (!path.isEmpty()) m_outputPathEdit->setText(path);
    }
    s.endGroup();

    s.beginGroup("AutoSwitcher");
    if (m_autoSwitchEnabledCheck) m_autoSwitchEnabledCheck->setChecked(s.value("enabled", false).toBool());
    if (m_inactivityTimeoutSpinBox) m_inactivityTimeoutSpinBox->setValue(s.value("inactivityTimeout", 30).toInt());
    if (m_switchOnMonitorChangeCheck) m_switchOnMonitorChangeCheck->setChecked(s.value("switchOnMonitorChange", true).toBool());
    if (m_switchOnWindowChangeCheck) m_switchOnWindowChangeCheck->setChecked(s.value("switchOnWindowChange", false).toBool());
    if (m_autoCycleEnabledCheck) m_autoCycleEnabledCheck->setChecked(s.value("autoCycleEnabled", false).toBool());
    if (m_cycleIntervalSpinBox) m_cycleIntervalSpinBox->setValue(s.value("cycleInterval", 5).toInt());
    s.endGroup();

    s.beginGroup("General");
    if (m_showFPSCheck) m_showFPSCheck->setChecked(s.value("showFPS", false).toBool());
    if (m_hardwareAccelCheck) m_hardwareAccelCheck->setChecked(s.value("hardwareAccel", true).toBool());
    s.endGroup();

}

void SettingsDialog::saveSettings() {
    QSettings s;

    s.beginGroup("Video");
    if (m_aspectRatioCombo) s.setValue("outputFormat", m_aspectRatioCombo->currentIndex());
    if (m_resolutionCombo) s.setValue("resolution", m_resolutionCombo->currentIndex());
    if (m_fpsSpinBox) s.setValue("fps", m_fpsSpinBox->value());
    if (m_codecCombo) s.setValue("codec", m_codecCombo->currentIndex());
    if (m_videoBitrateSpinBox) s.setValue("videoBitrate", m_videoBitrateSpinBox->value());
    if (m_videoQualityPresetCombo) s.setValue("videoQualityPreset", m_videoQualityPresetCombo->currentIndex());
    s.endGroup();

    s.beginGroup("Audio");
    if (m_micDeviceCombo) {
        QString id = m_micDeviceCombo->currentData().toString();
        s.setValue("micDeviceId", id.isEmpty() ? QStringLiteral("default") : id);
    }
    if (m_sampleRateCombo) s.setValue("sampleRate", m_sampleRateCombo->currentIndex());
    if (m_channelsCombo) s.setValue("channels", m_channelsCombo->currentIndex());
    if (m_audioBitrateSpinBox) s.setValue("audioBitrate", m_audioBitrateSpinBox->value());
    s.endGroup();

    s.beginGroup("Recording");
    if (m_outputPathEdit) s.setValue("outputPath", m_outputPathEdit->text());
    s.endGroup();

    s.beginGroup("AutoSwitcher");
    if (m_autoSwitchEnabledCheck) s.setValue("enabled", m_autoSwitchEnabledCheck->isChecked());
    if (m_inactivityTimeoutSpinBox) s.setValue("inactivityTimeout", m_inactivityTimeoutSpinBox->value());
    if (m_switchOnMonitorChangeCheck) s.setValue("switchOnMonitorChange", m_switchOnMonitorChangeCheck->isChecked());
    if (m_switchOnWindowChangeCheck) s.setValue("switchOnWindowChange", m_switchOnWindowChangeCheck->isChecked());
    if (m_autoCycleEnabledCheck) s.setValue("autoCycleEnabled", m_autoCycleEnabledCheck->isChecked());
    if (m_cycleIntervalSpinBox) s.setValue("cycleInterval", m_cycleIntervalSpinBox->value());
    s.endGroup();

    s.beginGroup("General");
    if (m_showFPSCheck) s.setValue("showFPS", m_showFPSCheck->isChecked());
    if (m_hardwareAccelCheck) s.setValue("hardwareAccel", m_hardwareAccelCheck->isChecked());
    s.endGroup();

}

} // namespace UI
