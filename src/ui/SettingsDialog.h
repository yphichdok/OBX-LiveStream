#pragma once

#include <QDialog>
#include <QTabWidget>
#include <QSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QCheckBox>
#include <QPushButton>
#include "../core/Recorder.h"
#include "../core/Streamer.h"
#include "../core/AudioCapture.h"

namespace UI {

/**
 * @brief Settings dialog for application configuration
 * 
 * Tabbed dialog with settings for:
 * - Video: resolution, fps, codec, bitrate
 * - Audio: sample rate, channels, bitrate
 * - Recording: output path, format
 * - Auto-switcher: rules, timeouts
 * - General: UI preferences, hotkeys
 */
class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget* parent = nullptr);
    ~SettingsDialog();

    /**
     * @brief Get current recorder settings
     */
    Core::Recorder::Settings getRecorderSettings() const;

    /**
     * @brief Set recorder settings (loads into UI)
     */
    void setRecorderSettings(const Core::Recorder::Settings& settings);

    /**
     * @brief Get output/canvas size based on selected aspect ratio (for preview and recording)
     * Default is 16:9 landscape.
     */
    QSize getOutputSize() const;

    /**
     * @brief Get streamer settings (platform + URL) for Go Live
     */
    Core::Streamer::Settings getStreamerSettings() const;

    /**
     * @brief Get auto-switcher enabled state
     */
    bool isAutoSwitcherEnabled() const;
    void setAutoSwitcherEnabled(bool enabled);

    /**
     * @brief Get inactivity timeout
     */
    int getInactivityTimeout() const;
    void setInactivityTimeout(int seconds);

    /**
     * @brief Get current theme id (default, pink, light, blue, green)
     */
    QString getThemeId() const;
    void setThemeId(const QString& themeId);

    /**
     * @brief Get auto-cycle enabled state
     */
    bool isAutoCycleEnabled() const;
    void setAutoCycleEnabled(bool enabled);

    /**
     * @brief Get cycle interval
     */
    int getCycleInterval() const;
    void setCycleInterval(int seconds);

    /**
     * @brief Get show FPS in preview
     */
    bool getShowFPS() const;

    /**
     * @brief Switch to the Audio tab (e.g. when opening from Audio dock Configuration)
     */
    void showAudioTab();

    /**
     * @brief Switch to the Streaming tab (e.g. when Go Live is clicked but URL not set)
     */
    void showStreamingTab();

signals:
    void settingsChanged();
    void themeChanged(const QString& themeId);

private slots:
    void onAccepted();
    void onBrowseOutputPath();
    void onCodecChanged(int index);
    void onRestoreDefaults();

private:
    QTabWidget* m_tabWidget = nullptr;
    
    // Video settings
    QComboBox* m_aspectRatioCombo = nullptr;
    QComboBox* m_resolutionCombo = nullptr;
    QSpinBox* m_fpsSpinBox = nullptr;
    QComboBox* m_codecCombo = nullptr;
    QSpinBox* m_videoBitrateSpinBox = nullptr;
    QComboBox* m_videoQualityPresetCombo = nullptr;
    
    // Video Filters
    
    // Audio settings
    QComboBox* m_micDeviceCombo = nullptr;
    QComboBox* m_sampleRateCombo = nullptr;
    QComboBox* m_channelsCombo = nullptr;
    QSpinBox* m_audioBitrateSpinBox = nullptr;
    
    // Recording settings
    QLineEdit* m_outputPathEdit = nullptr;
    QPushButton* m_browseButton = nullptr;

    // Streaming settings
    QComboBox* m_streamPlatformCombo = nullptr;
    QLineEdit* m_streamServerEdit = nullptr;
    QLineEdit* m_streamKeyEdit = nullptr;
    QLineEdit* m_streamCustomUrlEdit = nullptr;
    QWidget* m_streamPresetWidget = nullptr;
    QWidget* m_streamCustomWidget = nullptr;
    
    // Auto-switcher settings
    QCheckBox* m_autoSwitchEnabledCheck = nullptr;
    QSpinBox* m_inactivityTimeoutSpinBox = nullptr;
    QCheckBox* m_switchOnMonitorChangeCheck = nullptr;
    QCheckBox* m_switchOnWindowChangeCheck = nullptr;
    QCheckBox* m_autoCycleEnabledCheck = nullptr;
    QSpinBox* m_cycleIntervalSpinBox = nullptr;
    
    // General settings
    QComboBox* m_themeCombo = nullptr;
    QCheckBox* m_showFPSCheck = nullptr;
    QCheckBox* m_hardwareAccelCheck = nullptr;
    
    void setupUI();
    void setupVideoTab();
    void setupAudioTab();
    void setupRecordingTab();
    void setupStreamingTab();
    void setupAutoSwitcherTab();
    void setupGeneralTab();
    void setupHotkeysTab();

    void loadSettings();
    void saveSettings();
    void refreshMicDeviceList(const QString& selectDeviceId = QString());

    Core::Recorder::Settings m_recorderSettings;
};

} // namespace UI
