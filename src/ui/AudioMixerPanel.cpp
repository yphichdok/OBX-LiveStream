#include "AudioMixerPanel.h"
#include "AppStyle.h"
#include "AppIcons.h"
#include <QHBoxLayout>
#include <QGroupBox>
#include <QScrollArea>

namespace UI {

//=============================================================================
// AudioChannelStrip Implementation
//=============================================================================

AudioChannelStrip::AudioChannelStrip(const QString& name, QWidget* parent)
    : QWidget(parent)
    , m_name(name)
{
    setupUI();
}

void AudioChannelStrip::setupUI() {
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setSpacing(UI::Layout::PanelSpacing);
    layout->setContentsMargins(UI::Layout::PanelMargin, UI::Layout::PanelMargin, UI::Layout::PanelMargin, UI::Layout::PanelMargin);
    
    // Channel name
    m_nameLabel = new QLabel(m_name);
    m_nameLabel->setAlignment(Qt::AlignCenter);
    m_nameLabel->setStyleSheet("font-weight: 600; font-size: 11px; color: #a9b1d6;");
    m_nameLabel->setWordWrap(true);
    m_nameLabel->setMaximumHeight(40);
    layout->addWidget(m_nameLabel);
    
    // Level meter (vertical progress bar)
    m_levelMeter = new QProgressBar();
    m_levelMeter->setOrientation(Qt::Vertical);
    m_levelMeter->setRange(0, 100);
    m_levelMeter->setValue(0);
    m_levelMeter->setTextVisible(false);
    m_levelMeter->setMinimumHeight(150); // Taller meter
    m_levelMeter->setFixedWidth(12);    // Slimmer, more professional
    m_levelMeter->setStyleSheet(
        "QProgressBar { border: 1px solid #24283b; border-radius: 2px; background: #1a1b26; padding: 1px; } "
        "QProgressBar::chunk { "
        "  background: qlineargradient(x1:0, y1:1, x2:0, y2:0, "
        "    stop:0 #73daca, stop:0.6 #73daca, " // Green (increased range)
        "    stop:0.65 #e0af68, stop:0.85 #e0af68, " // Orange
        "    stop:0.9 #f7768e, stop:1 #ff0000); " // Red/Crimson
        "  border-radius: 1px; }"
    );
    
    QHBoxLayout* meterLayout = new QHBoxLayout();
    meterLayout->addStretch();
    meterLayout->addWidget(m_levelMeter);
    meterLayout->addStretch();
    layout->addLayout(meterLayout);
    
    // Volume slider (vertical)
    m_volumeSlider = new QSlider(Qt::Vertical);
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setValue(100);
    m_volumeSlider->setMinimumHeight(100);
    m_volumeSlider->setMaximumWidth(30);
    m_volumeSlider->setStyleSheet(
        "QSlider::groove:vertical { width: 6px; background: #414868; border-radius: 3px; } "
        "QSlider::handle:vertical { "
        "  background: #7aa2f7; height: 14px; margin: 0 -4px; border-radius: 7px; } "
        "QSlider::handle:vertical:hover { background: #89b4fa; }"
    );
    
    connect(m_volumeSlider, &QSlider::valueChanged, this, [this](int value) {
        m_volumeLabel->setText(QString("%1%").arg(value));
        if (!m_muted) {
            emit volumeChanged(value);
        }
    });
    
    QHBoxLayout* sliderLayout = new QHBoxLayout();
    sliderLayout->addStretch();
    sliderLayout->addWidget(m_volumeSlider);
    sliderLayout->addStretch();
    layout->addLayout(sliderLayout);
    
    // Volume label
    m_volumeLabel = new QLabel("100%");
    m_volumeLabel->setAlignment(Qt::AlignCenter);
    m_volumeLabel->setStyleSheet("font-size: 10px;");
    layout->addWidget(m_volumeLabel);
    
    // Controls layout for mute and filter buttons
    QHBoxLayout* controlsLayout = new QHBoxLayout();
    controlsLayout->setSpacing(UI::Layout::PanelSpacing / 2);
    controlsLayout->setContentsMargins(0, 0, 0, 0);

    // Mute button
    m_muteButton = new QPushButton("🔊");
    m_muteButton->setCheckable(true);
    m_muteButton->setFixedSize(32, 24);
    m_muteButton->setStyleSheet("QPushButton { font-size: 14px; padding: 4px; } QPushButton:checked { background: #f7768e; border: none; color: #1a1b26; }");
    connect(m_muteButton, &QPushButton::toggled, this, &AudioChannelStrip::setMuted);
    controlsLayout->addWidget(m_muteButton);

    m_filterButton = new QPushButton("Filters");
    m_filterButton->setMinimumWidth(50);
    m_filterButton->setFixedHeight(24);
    m_filterButton->setToolTip("Audio Filters & Properties");
    m_filterButton->setStyleSheet("background: #565f89; border: none; border-radius: 4px; color: white; font-weight: bold; font-size: 10px;");
    connect(m_filterButton, &QPushButton::clicked, this, &AudioChannelStrip::filterButtonClicked);
    controlsLayout->addWidget(m_filterButton);

    layout->addLayout(controlsLayout);
    
    layout->addStretch();
    
    setMinimumWidth(100);
    setMaximumWidth(150);
}

void AudioChannelStrip::setVolume(int volume) {
    m_volumeSlider->setValue(volume);
}

void AudioChannelStrip::setMuted(bool muted) {
    m_muted = muted;
    updateMuteButton();
    emit muteToggled(muted);
}

void AudioChannelStrip::setLevel(float level) {
    // 1. Logarithmic mapping (dB)
    // Range: -50dB (0.003) to 0dB (1.0)
    float db = (level > 0.00316f) ? 20.0f * std::log10(level) : -50.0f;
    
    // Normalize -50dB..0dB to 0..100
    float targetLevel = std::max(0.0f, (db + 50.0f) * (100.0f / 50.0f));
    
    // 2. Decay logic (Attack is immediate, Decay is smooth)
    if (targetLevel > m_currentLevel) {
        m_currentLevel = targetLevel; // Immediate attack
    } else {
        // Slightly slower decay for better visibility
        m_currentLevel = m_currentLevel * 0.92f + targetLevel * 0.08f; 
    }
    
    if (m_currentLevel < 1.0f) m_currentLevel = 0.0f;
    
    m_levelMeter->setValue(static_cast<int>(m_currentLevel));
}

void AudioChannelStrip::updateMuteButton() {
    if (m_muted) {
        m_muteButton->setText("🔇");
        m_muteButton->setChecked(true);
        m_volumeSlider->setEnabled(false);
    } else {
        m_muteButton->setText("🔊");
        m_muteButton->setChecked(false);
        m_volumeSlider->setEnabled(true);
    }
}

//=============================================================================
// AudioMixerPanel Implementation
//=============================================================================

AudioMixerPanel::AudioMixerPanel(QWidget* parent)
    : QWidget(parent)
{
    setupUI();
}

AudioMixerPanel::~AudioMixerPanel() = default;

void AudioMixerPanel::setupUI() {
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(UI::Layout::PanelMargin, UI::Layout::PanelMargin, UI::Layout::PanelMargin, UI::Layout::PanelMargin);
    mainLayout->setSpacing(UI::Layout::PanelSpacing);

    // Content area: same content box style as other docks
    QScrollArea* scrollArea = new QScrollArea();
    scrollArea->setMinimumHeight(140);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setStyleSheet("QScrollArea { " + UI::PanelStyles::contentBox() + " }");

    QWidget* channelsWidget = new QWidget();
    channelsWidget->setStyleSheet("background: transparent;");
    QHBoxLayout* channelsHLayout = new QHBoxLayout(channelsWidget);
    channelsHLayout->setSpacing(UI::Layout::PanelSpacing);
    channelsHLayout->setContentsMargins(UI::Layout::PanelMargin, UI::Layout::PanelMargin, UI::Layout::PanelMargin, UI::Layout::PanelMargin);

    m_channelsLayout = new QHBoxLayout();
    m_channelsLayout->setSpacing(UI::Layout::PanelSpacing);

    addChannel("Desktop Audio");
    addChannel("Microphone");

    QFrame* separator = new QFrame();
    separator->setFrameShape(QFrame::VLine);
    separator->setStyleSheet("background: #414868;");
    separator->setLineWidth(2);
    m_channelsLayout->addWidget(separator);

    m_masterStrip = new AudioChannelStrip("Master");
    m_masterStrip->setStyleSheet("background: #24283b; border: 1px solid #414868; border-radius: 6px;");
    connect(m_masterStrip, &AudioChannelStrip::volumeChanged,
            this, &AudioMixerPanel::masterVolumeChanged);
    connect(m_masterStrip, &AudioChannelStrip::muteToggled,
            this, &AudioMixerPanel::masterMuteToggled);
    m_channelsLayout->addWidget(m_masterStrip);

    m_channelsLayout->addStretch();

    channelsHLayout->addLayout(m_channelsLayout);
    scrollArea->setWidget(channelsWidget);

    mainLayout->addWidget(scrollArea, 1);

    QHBoxLayout* bottomLayout = new QHBoxLayout();
    m_monitoringCheckbox = new QCheckBox("Monitor Audio");
    m_monitoringCheckbox->setToolTip("Enable audio monitoring through speakers");
    bottomLayout->addWidget(m_monitoringCheckbox);

    bottomLayout->addStretch();

    m_configButton = new QPushButton(this);
    m_configButton->setIcon(AppIcons::settings());
    m_configButton->setIconSize(QSize(20, 20));
    m_configButton->setText(" Configuration");
    m_configButton->setToolTip("Audio settings");
    m_configButton->setMinimumHeight(36);
    m_configButton->setStyleSheet(UI::PanelStyles::dockButton());
    connect(m_configButton, &QPushButton::clicked, this, &AudioMixerPanel::onConfigurationClicked);
    bottomLayout->addWidget(m_configButton);

    mainLayout->addLayout(bottomLayout);
}

void AudioMixerPanel::onConfigurationClicked() {
    emit audioConfigurationRequested();
}

void AudioMixerPanel::addChannel(const QString& name) {
    // Check if already exists
    if (findChannel(name)) {
        return; // Channel with this name already exists, do nothing.
    }
    
    AudioChannelStrip* strip = new AudioChannelStrip(name);
    connect(strip, &AudioChannelStrip::volumeChanged, this, [this, name](int volume) {
        emit channelVolumeChanged(name, volume);
    });
    connect(strip, &AudioChannelStrip::muteToggled, this, [this, name](bool muted) {
        emit channelMuteToggled(name, muted);
    });
    connect(strip, &AudioChannelStrip::filterRequested, this, [this, name]() {
        emit channelFilterRequested(name);
    });
    
    m_channels.append(strip);
    
    // Insert before separator and master
    if (m_channelsLayout) {
        m_channelsLayout->insertWidget(m_channels.size() - 1, strip);
    }
}

void AudioMixerPanel::removeChannel(const QString& name) {
    for (int i = 0; i < m_channels.size(); ++i) {
        if (m_channels[i]->channelName() == name) {
            AudioChannelStrip* strip = m_channels.takeAt(i);
            strip->deleteLater();
            break;
        }
    }
}

void AudioMixerPanel::setChannelVolume(const QString& name, int volume) {
    AudioChannelStrip* strip = findChannel(name);
    if (strip) {
        strip->setVolume(volume);
    }
}

void AudioMixerPanel::setChannelLevel(const QString& name, float level) {
    AudioChannelStrip* strip = findChannel(name);
    if (strip) {
        strip->setLevel(level);
    }
}

void AudioMixerPanel::setMasterVolume(int volume) {
    if (m_masterStrip) {
        m_masterStrip->setVolume(volume);
    }
}

int AudioMixerPanel::masterVolume() const {
    return m_masterStrip ? m_masterStrip->volume() : 100;
}

void AudioMixerPanel::setMasterMuted(bool muted) {
    if (m_masterStrip) {
        m_masterStrip->setMuted(muted);
    }
}

bool AudioMixerPanel::isMasterMuted() const {
    return m_masterStrip ? m_masterStrip->isMuted() : false;
}

AudioChannelStrip* AudioMixerPanel::findChannel(const QString& name) {
    for (auto* strip : m_channels) {
        if (strip->channelName() == name) {
            return strip;
        }
    }
    return nullptr;
}

void AudioChannelStrip::filterButtonClicked() {
    emit filterRequested();
}

} // namespace UI
