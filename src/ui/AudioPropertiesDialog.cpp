#include "AudioPropertiesDialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QSettings>

namespace UI {

AudioPropertiesDialog::AudioPropertiesDialog(const QString& channelName, Core::AudioCapture* capture, QWidget* parent)
    : QDialog(parent)
    , m_channelName(channelName)
    , m_audioCapture(capture)
{
    setWindowTitle(QString("Audio Properties - %1").arg(channelName));
    setMinimumSize(400, 500);

    // Initialize/Find filters in capture
    auto filters = capture->filters();
    for (auto& f : filters) {
        if (auto g = std::dynamic_pointer_cast<Core::GainFilter>(f)) m_gainFilter = g;
        else if (auto e = std::dynamic_pointer_cast<Core::EQFilter>(f)) m_eqFilter = e;
        else if (auto d = std::dynamic_pointer_cast<Core::DynamicsFilter>(f)) m_dynamicsFilter = d;
        else if (auto n = std::dynamic_pointer_cast<Core::NoiseFilter>(f)) m_noiseFilter = n;
        else if (auto p = std::dynamic_pointer_cast<Core::PanFilter>(f)) m_panFilter = p;
    }

    // Create filters if they don't exist
    if (!m_gainFilter) { m_gainFilter = std::make_shared<Core::GainFilter>(); m_audioCapture->addFilter(m_gainFilter); }
    if (!m_eqFilter) { m_eqFilter = std::make_shared<Core::EQFilter>(); m_audioCapture->addFilter(m_eqFilter); }
    if (!m_dynamicsFilter) { m_dynamicsFilter = std::make_shared<Core::DynamicsFilter>(); m_audioCapture->addFilter(m_dynamicsFilter); }
    if (!m_noiseFilter) { m_noiseFilter = std::make_shared<Core::NoiseFilter>(); m_audioCapture->addFilter(m_noiseFilter); }
    if (!m_panFilter) { m_panFilter = std::make_shared<Core::PanFilter>(); m_audioCapture->addFilter(m_panFilter); }

    setupUI();
}

AudioPropertiesDialog::~AudioPropertiesDialog() = default;

void AudioPropertiesDialog::setupUI() {
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    QTabWidget* tabs = new QTabWidget(this);

    auto createSliderRow = [this](QFormLayout* layout, const QString& label, QSlider*& slider, QLabel*& valueLabel, double min, double max, const QString& suffix = "") {
        QWidget* row = new QWidget();
        QHBoxLayout* hLayout = new QHBoxLayout(row);
        hLayout->setContentsMargins(0, 0, 0, 0);

        slider = new QSlider(Qt::Horizontal);
        slider->setRange(0, 1000);
        valueLabel = new QLabel("0.0" + suffix);
        valueLabel->setMinimumWidth(60);
        valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

        hLayout->addWidget(slider);
        hLayout->addWidget(valueLabel);
        layout->addRow(label, row);

        connect(slider, &QSlider::valueChanged, this, [this, slider, valueLabel, min, max, suffix]() {
            double val = sliderToVal(slider->value(), min, max);
            valueLabel->setText(QString::number(val, 'f', 1) + suffix);
            saveSettings(); // Direct feedback
        });
    };

    // General Tab
    QWidget* generalTab = new QWidget();
    QFormLayout* generalForm = new QFormLayout(generalTab);
    createSliderRow(generalForm, "Input Gain:", m_inputGainSlider, m_inputGainLabel, -30.0, 30.0, " dB");
    createSliderRow(generalForm, "Pan (L/R):", m_panSlider, m_panLabel, -1.0, 1.0);
    tabs->addTab(generalTab, "General");

    // EQ Tab
    QWidget* eqTab = new QWidget();
    QFormLayout* eqForm = new QFormLayout(eqTab);
    createSliderRow(eqForm, "Low (Bass):", m_eqLowSlider, m_eqLowLabel, -15.0, 15.0, " dB");
    createSliderRow(eqForm, "Mid:", m_eqMidSlider, m_eqMidLabel, -15.0, 15.0, " dB");
    createSliderRow(eqForm, "High (Treble):", m_eqHighSlider, m_eqHighLabel, -15.0, 15.0, " dB");
    tabs->addTab(eqTab, "EQ");

    // Dynamics Tab
    QWidget* dynTab = new QWidget();
    QFormLayout* dynForm = new QFormLayout(dynTab);
    createSliderRow(dynForm, "Threshold:", m_compThresholdSlider, m_compThresholdLabel, -60.0, 0.0, " dB");
    createSliderRow(dynForm, "Ratio:", m_compRatioSlider, m_compRatioLabel, 1.0, 20.0, " :1");
    m_limiterEnabledCheck = new QCheckBox("Enable Limiter");
    connect(m_limiterEnabledCheck, &QCheckBox::toggled, this, &AudioPropertiesDialog::saveSettings);
    dynForm->addRow(m_limiterEnabledCheck);
    tabs->addTab(dynTab, "Dynamics");

    // Noise Tab
    QWidget* noiseTab = new QWidget();
    QFormLayout* noiseForm = new QFormLayout(noiseTab);
    createSliderRow(noiseForm, "Gate Threshold:", m_gateThresholdSlider, m_gateThresholdLabel, -60.0, 0.0, " dB");
    tabs->addTab(noiseTab, "Noise");

    mainLayout->addWidget(tabs);

    QDialogButtonBox* buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok, this);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    mainLayout->addWidget(buttonBox);

    loadSettings();
}

int AudioPropertiesDialog::valToSlider(double val, double min, double max) const {
    return static_cast<int>((val - min) / (max - min) * 1000.0);
}

double AudioPropertiesDialog::sliderToVal(int sliderPos, double min, double max) const {
    return min + (static_cast<double>(sliderPos) / 1000.0) * (max - min);
}

void AudioPropertiesDialog::loadSettings() {
    QSettings s;
    s.beginGroup("AudioFilters/" + m_channelName);
    
    auto setSlider = [this](QSlider* slider, double val, double min, double max) {
        slider->setValue(valToSlider(val, min, max));
    };

    // Broadcast-quality defaults: clean, crisp, no noise
    setSlider(m_inputGainSlider, s.value("inputGain", 0.0).toDouble(), -30.0, 30.0);
    setSlider(m_panSlider, s.value("pan", 0.0).toDouble(), -1.0, 1.0);
    setSlider(m_eqLowSlider, s.value("eqLow", 0.0).toDouble(), -15.0, 15.0);
    setSlider(m_eqMidSlider, s.value("eqMid", 0.0).toDouble(), -15.0, 15.0);
    setSlider(m_eqHighSlider, s.value("eqHigh", 1.5).toDouble(), -15.0, 15.0);   // Slight high for clarity
    setSlider(m_compThresholdSlider, s.value("compThreshold", -18.0).toDouble(), -60.0, 0.0);  // Gentle compression
    setSlider(m_compRatioSlider, s.value("compRatio", 3.0).toDouble(), 1.0, 20.0);            // 3:1
    m_limiterEnabledCheck->setChecked(s.value("limiterEnabled", true).toBool());
    setSlider(m_gateThresholdSlider, s.value("gateThreshold", -45.0).toDouble(), -60.0, 0.0);  // Cut room noise
    
    s.endGroup();
    saveSettings(); 
}

void AudioPropertiesDialog::saveSettings() {
    double inputGain = sliderToVal(m_inputGainSlider->value(), -30.0, 30.0);
    double pan = sliderToVal(m_panSlider->value(), -1.0, 1.0);
    double eqLow = sliderToVal(m_eqLowSlider->value(), -15.0, 15.0);
    double eqMid = sliderToVal(m_eqMidSlider->value(), -15.0, 15.0);
    double eqHigh = sliderToVal(m_eqHighSlider->value(), -15.0, 15.0);
    double compThreshold = sliderToVal(m_compThresholdSlider->value(), -60.0, 0.0);
    double compRatio = sliderToVal(m_compRatioSlider->value(), 1.0, 20.0);
    double gateThreshold = sliderToVal(m_gateThresholdSlider->value(), -60.0, 0.0);

    QSettings s;
    s.beginGroup("AudioFilters/" + m_channelName);
    s.setValue("inputGain", inputGain);
    s.setValue("pan", pan);
    s.setValue("eqLow", eqLow);
    s.setValue("eqMid", eqMid);
    s.setValue("eqHigh", eqHigh);
    s.setValue("compThreshold", compThreshold);
    s.setValue("compRatio", compRatio);
    s.setValue("limiterEnabled", m_limiterEnabledCheck->isChecked());
    s.setValue("gateThreshold", gateThreshold);
    s.endGroup();

    if (m_gainFilter) m_gainFilter->setInputGain(inputGain);
    if (m_panFilter) m_panFilter->setPan(pan);
    if (m_eqFilter) {
        m_eqFilter->setLowGain(eqLow);
        m_eqFilter->setMidGain(eqMid);
        m_eqFilter->setHighGain(eqHigh);
    }
    if (m_dynamicsFilter) {
        m_dynamicsFilter->setThreshold(compThreshold);
        m_dynamicsFilter->setRatio(compRatio);
        m_dynamicsFilter->setLimiterEnabled(m_limiterEnabledCheck->isChecked());
    }
    if (m_noiseFilter) {
        m_noiseFilter->setThreshold(gateThreshold);
    }
}

} // namespace UI
