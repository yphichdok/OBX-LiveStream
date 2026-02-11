#pragma once

#include <QWidget>
#include <QListWidget>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <QProgressBar>
#include <QVBoxLayout>
#include <QCheckBox>
#include <memory>

namespace UI {

/**
 * @brief Audio channel strip widget with volume control and level meter
 */
class AudioChannelStrip : public QWidget {
    Q_OBJECT

public:
    explicit AudioChannelStrip(const QString& name, QWidget* parent = nullptr);
    
    void setVolume(int volume); // 0-100
    int volume() const { return m_volumeSlider->value(); }
    
    void setMuted(bool muted);
    bool isMuted() const { return m_muted; }
    
    void setLevel(float level); // 0.0-1.0 for meter display
    
    QString channelName() const { return m_name; }

signals:
    void volumeChanged(int volume);
    void muteToggled(bool muted);
    void filterRequested();

private:
    QPushButton* m_filterButton = nullptr;
    QString m_name;
    bool m_muted = false;
    float m_currentLevel = 0.0f; // Track for smooth decay
    
    QLabel* m_nameLabel = nullptr;
    QSlider* m_volumeSlider = nullptr;
    QLabel* m_volumeLabel = nullptr;
    QPushButton* m_muteButton = nullptr;
    QProgressBar* m_levelMeter = nullptr;
    
    void setupUI();
    void updateMuteButton();

private slots:
    void filterButtonClicked();
};

/**
 * @brief Audio mixer panel for controlling audio levels
 * 
 * Provides:
 * - Master volume control
 * - Individual audio source controls
 * - Level meters for each source
 * - Mute/unmute buttons
 * - Audio monitoring options
 */
class AudioMixerPanel : public QWidget {
    Q_OBJECT

public:
    explicit AudioMixerPanel(QWidget* parent = nullptr);
    ~AudioMixerPanel();

    /**
     * @brief Add an audio channel
     */
    void addChannel(const QString& name);

    /**
     * @brief Remove an audio channel
     */
    void removeChannel(const QString& name);

    /**
     * @brief Set volume for a channel (0-100)
     */
    void setChannelVolume(const QString& name, int volume);

    /**
     * @brief Set audio level for visualization (0.0-1.0)
     */
    void setChannelLevel(const QString& name, float level);

    /**
     * @brief Set master volume (0-100)
     */
    void setMasterVolume(int volume);
    int masterVolume() const;

    /**
     * @brief Mute/unmute master
     */
    void setMasterMuted(bool muted);
    bool isMasterMuted() const;

signals:
    void masterVolumeChanged(int volume);
    void channelVolumeChanged(const QString& name, int volume);
    void channelMuteToggled(const QString& name, bool muted);
    void channelFilterRequested(const QString& name);
    void masterMuteToggled(bool muted);
    /** Emitted when user clicks Configuration to open audio settings */
    void audioConfigurationRequested();
    /** Emitted when Monitor Audio checkbox is toggled */
    void monitoringToggled(bool enabled);

private:
    QHBoxLayout* m_channelsLayout = nullptr;
    AudioChannelStrip* m_masterStrip = nullptr;
    QList<AudioChannelStrip*> m_channels;
    
    QCheckBox* m_monitoringCheckbox = nullptr;
    QPushButton* m_configButton = nullptr;

    void setupUI();
    void onConfigurationClicked();
    AudioChannelStrip* findChannel(const QString& name);
};

} // namespace UI
