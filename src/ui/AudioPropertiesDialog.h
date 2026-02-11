#pragma once

#include <QDialog>
#include <QTabWidget>
#include <QSlider>
#include <QLabel>
#include <QCheckBox>
#include <memory>
#include "../core/AudioCapture.h"
#include "../core/AudioFilters.h"

namespace UI {

class AudioPropertiesDialog : public QDialog {
    Q_OBJECT

public:
    explicit AudioPropertiesDialog(const QString& channelName, Core::AudioCapture* capture, QWidget* parent = nullptr);
    ~AudioPropertiesDialog();

private:
    void setupUI();
    void loadSettings();
    void saveSettings();

    // Mapping helpers
    int valToSlider(double val, double min, double max) const;
    double sliderToVal(int sliderPos, double min, double max) const;

    QString m_channelName;
    Core::AudioCapture* m_audioCapture;

    // Filters
    std::shared_ptr<Core::GainFilter> m_gainFilter;
    std::shared_ptr<Core::EQFilter> m_eqFilter;
    std::shared_ptr<Core::DynamicsFilter> m_dynamicsFilter;
    std::shared_ptr<Core::NoiseFilter> m_noiseFilter;
    std::shared_ptr<Core::PanFilter> m_panFilter;

    // UI elements - Sliders & Labels
    QSlider* m_inputGainSlider;
    QLabel* m_inputGainLabel;
    
    QSlider* m_panSlider;
    QLabel* m_panLabel;
    
    QSlider* m_eqLowSlider;
    QLabel* m_eqLowLabel;
    QSlider* m_eqMidSlider;
    QLabel* m_eqMidLabel;
    QSlider* m_eqHighSlider;
    QLabel* m_eqHighLabel;

    QSlider* m_compThresholdSlider;
    QLabel* m_compThresholdLabel;
    QSlider* m_compRatioSlider;
    QLabel* m_compRatioLabel;
    QCheckBox* m_limiterEnabledCheck;

    QSlider* m_gateThresholdSlider;
    QLabel* m_gateThresholdLabel;
};

} // namespace UI
