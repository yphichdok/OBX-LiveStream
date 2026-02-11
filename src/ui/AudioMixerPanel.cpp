#include "AudioMixerPanel.h"
#include "AppStyle.h"
#include "AppIcons.h"
#include <QHBoxLayout>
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
    layout->setSpacing(8);
    layout->setContentsMargins(8, 8, 8, 8);
    setStyleSheet(UI::PanelStyles::contentBox());

    // Channel name
    m_nameLabel = new QLabel(m_name);
    m_nameLabel->setAlignment(Qt::AlignCenter);
    m_nameLabel->setObjectName(UI::PanelObjectNames::PanelListItemLabel);
    m_nameLabel->setStyleSheet("font-weight: 700; font-size: 11px;");
    m_nameLabel->setWordWrap(true);
    m_nameLabel->setMinimumHeight(28);
    layout->addWidget(m_nameLabel);

    // Bars area: waveform on left, adjustment bar on right (parallel).
    QHBoxLayout* barsLayout = new QHBoxLayout();
    barsLayout->setSpacing(6);
    barsLayout->setContentsMargins(0, 0, 0, 0);

    // Waveform/level meter (vertical)
    m_levelMeter = new QProgressBar();
    m_levelMeter->setOrientation(Qt::Vertical);
    m_levelMeter->setRange(0, 100);
    m_levelMeter->setValue(0);
    m_levelMeter->setTextVisible(false);
    m_levelMeter->setFixedWidth(12);
    m_levelMeter->setFixedHeight(118);
    m_levelMeter->setStyleSheet(
        "QProgressBar { border: 1px solid rgba(65, 72, 104, 0.4); border-radius: 4px; background: #0f111a; padding: 0px; } "
        "QProgressBar::chunk { "
        "  background: qlineargradient(x1:0, y1:1, x2:0, y2:0, "
        "    stop:0 #73daca, stop:0.55 #c3e88d, "
        "    stop:0.75 #ff9e64, stop:0.9 #f7768e, stop:1 #ff007c); "
        "  border-radius: 2px; }"
    );
    barsLayout->addStretch();
    barsLayout->addWidget(m_levelMeter);

    // Adjustment bar next to waveform (vertical)
    m_volumeSlider = new QSlider(Qt::Vertical);
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setValue(100);
    m_volumeSlider->setFixedWidth(18);
    m_volumeSlider->setFixedHeight(118);
    m_volumeSlider->setStyleSheet(
        "QSlider::groove:vertical { width: 5px; background: #414868; border-radius: 2px; } "
        "QSlider::handle:vertical { "
        "  background: #7aa2f7; height: 12px; margin: 0 -4px; border-radius: 6px; } "
        "QSlider::handle:vertical:hover { background: #89b4fa; }"
    );

    connect(m_volumeSlider, &QSlider::valueChanged, this, [this](int value) {
        m_volumeLabel->setText(QString("%1%").arg(value));
        if (!m_muted) {
            emit volumeChanged(value);
        }
    });
    barsLayout->addWidget(m_volumeSlider);
    barsLayout->addStretch();
    layout->addLayout(barsLayout);

    // Volume label
    m_volumeLabel = new QLabel("100%");
    m_volumeLabel->setAlignment(Qt::AlignCenter);
    m_volumeLabel->setStyleSheet(
        "font-size: 11px; color: #9aa5ce; "
        "background: transparent; border: none; padding: 0px;"
    );
    m_volumeLabel->setFixedHeight(18);
    layout->addWidget(m_volumeLabel);

    // Button bar (parallel controls)
    QHBoxLayout* controlsLayout = new QHBoxLayout();
    controlsLayout->setSpacing(4);
    controlsLayout->setContentsMargins(0, 0, 0, 0);

    // Mute button
    m_muteButton = new QPushButton("Mute");
    m_muteButton->setCheckable(true);
    m_muteButton->setFixedHeight(26);
    m_muteButton->setFixedWidth(50);
    m_muteButton->setStyleSheet("QPushButton { padding: 4px 8px; border-radius: 6px; font-size: 10px; font-weight: 600; }");
    connect(m_muteButton, &QPushButton::toggled, this, &AudioChannelStrip::setMuted);
    controlsLayout->addWidget(m_muteButton);

    m_filterButton = new QPushButton("Filters");
    m_filterButton->setFixedWidth(56);
    m_filterButton->setFixedHeight(26);
    m_filterButton->setToolTip("Audio Filters & Properties");
    m_filterButton->setStyleSheet("QPushButton { padding: 4px 8px; border-radius: 6px; font-size: 10px; font-weight: 600; }");
    connect(m_filterButton, &QPushButton::clicked, this, &AudioChannelStrip::filterButtonClicked);
    controlsLayout->addWidget(m_filterButton);

    layout->addLayout(controlsLayout);
    layout->addStretch();

    setMinimumWidth(124);
    setMaximumWidth(124);
}

void AudioChannelStrip::setVolume(int volume) {
    m_volumeSlider->setValue(volume);
}

void AudioChannelStrip::setMuted(bool muted) {
    m_muted = muted;
    updateMuteButton();
    if (m_muted) {
        m_currentLevel = 0.0f;
        m_levelMeter->setValue(0);
    }
    emit muteToggled(muted);
}

void AudioChannelStrip::setLevel(float level) {
    // When muted, meter must show no activity (soundwave off)
    if (m_muted) {
        level = 0.0f;
    }
    // 1. Logarithmic mapping (dB)
    // Range: -50dB (0.003) to 0dB (1.0)
    float db = (level > 0.00316f) ? 20.0f * std::log10(level) : -50.0f;
    // Normalize -50dB..0dB to 0..100
    float targetLevel = std::max(0.0f, (db + 50.0f) * (100.0f / 50.0f));
    // 2. Decay logic (Attack is immediate, Decay is smooth)
    if (targetLevel > m_currentLevel) {
        m_currentLevel = targetLevel;
    } else {
        m_currentLevel = m_currentLevel * 0.92f + targetLevel * 0.08f;
    }
    if (m_currentLevel < 1.0f) m_currentLevel = 0.0f;
    m_levelMeter->setValue(static_cast<int>(m_currentLevel));
}

void AudioChannelStrip::updateMuteButton() {
    if (m_muted) {
        m_muteButton->setText("Muted");
        m_muteButton->setChecked(true);
        m_volumeSlider->setEnabled(false);
    } else {
        m_muteButton->setText("Mute");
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

    // Content area: uses global theme #panelScrollArea
    QScrollArea* scrollArea = new QScrollArea();
    scrollArea->setObjectName(UI::PanelObjectNames::PanelScrollArea);
    scrollArea->setMinimumHeight(UI::Layout::ListMinHeight);
    scrollArea->setWidgetResizable(true);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setFrameShape(QFrame::NoFrame);

    QWidget* channelsWidget = new QWidget();
    channelsWidget->setStyleSheet("background: transparent;");
    QHBoxLayout* channelsHLayout = new QHBoxLayout(channelsWidget);
    channelsHLayout->setSpacing(8);
    channelsHLayout->setContentsMargins(8, 8, 8, 8);

    m_channelsLayout = new QHBoxLayout();
    m_channelsLayout->setSpacing(8);

    addChannel("Microphone");
    addChannel("Desktop Audio");

    m_masterStrip = new AudioChannelStrip("MASTER");
    m_masterStrip->setStyleSheet(
        QString("%1 QLabel#%2 { font-weight: 800; }")
            .arg(UI::PanelStyles::contentBox())
            .arg(UI::PanelObjectNames::PanelListItemLabel)
    );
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
    bottomLayout->setSpacing(UI::Layout::ControlSpacing);
    bottomLayout->setContentsMargins(0, UI::Layout::PanelSpacing, 0, 0);

    m_monitoringCheckbox = new QCheckBox("Monitor Audio");
    m_monitoringCheckbox->setToolTip("Enable audio monitoring through speakers");
    connect(m_monitoringCheckbox, &QCheckBox::toggled, this, &AudioMixerPanel::monitoringToggled);
    bottomLayout->addWidget(m_monitoringCheckbox);

    bottomLayout->addStretch();

    m_configButton = new QPushButton(this);
    m_configButton->setIcon(AppIcons::settings());
    m_configButton->setIconSize(QSize(16, 16));
    m_configButton->setText("Configuration");
    m_configButton->setToolTip("Audio settings");
    m_configButton->setMinimumHeight(28);
    m_configButton->setStyleSheet("QPushButton { padding: 6px 10px; border-radius: 7px; font-weight: 600; }");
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
