#pragma once

#include <QDialog>
#include <QLineEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QSlider>
#include <QLabel>
#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QGroupBox>
#include <memory>
#include "../core/Scene.h"

namespace UI {

/**
 * @brief Properties dialog for editing source settings
 * 
 * Shows detailed options for:
 * - Name and visibility
 * - Transform (position, size, rotation)
 * - Appearance (opacity)
 * - Source-specific settings
 */
class SourcePropertiesDialog : public QDialog {
    Q_OBJECT

public:
    explicit SourcePropertiesDialog(std::shared_ptr<Core::Source> source, std::shared_ptr<Core::Scene> scene = nullptr, QWidget* parent = nullptr);
    ~SourcePropertiesDialog();

    /**
     * @brief Apply changes to the source
     */
    void applyChanges();

signals:
    void propertiesChanged(const QString& sourceId);
    void filtersChanged(const QString& sourceId, int skin, int b, int c, int s, int e, int g, int pink, int cine, bool mono, int grind, int qualityStrength, int qualityLowLight);

private:
    std::shared_ptr<Core::Source> m_source;
    std::shared_ptr<Core::Scene> m_scene;
    
    // General
    QLineEdit* m_nameEdit = nullptr;
    QCheckBox* m_visibleCheckbox = nullptr;
    
    // Transform
    QSpinBox* m_xSpin = nullptr;
    QSpinBox* m_ySpin = nullptr;
    QSpinBox* m_widthSpin = nullptr;
    QSpinBox* m_heightSpin = nullptr;
    
    // Appearance
    QSlider* m_opacitySlider = nullptr;
    QLabel* m_opacityLabel = nullptr;
    
    // Source-specific
    QWidget* m_sourceSpecificWidget = nullptr;
    
    void setupUI();
    void setupGeneralGroup();
    void setupTransformGroup();
    void setupAppearanceGroup();
    void setupFiltersTab();
    void setupSourceSpecificGroup();
    void loadValues();
    void onFilterSliderChanged();
    
    QGroupBox* createGeneralGroup();
    QGroupBox* createTransformGroup();
    QGroupBox* createAppearanceGroup();
    QGroupBox* createFiltersGroup();
    QGroupBox* createSourceSpecificGroup();

    // Filters
    QSlider* m_skinSmoothSlider = nullptr;
    QSlider* m_brightnessSlider = nullptr;
    QSlider* m_contrastSlider = nullptr;
    QSlider* m_saturationSlider = nullptr;
    QSlider* m_exposureSlider = nullptr;
    QSlider* m_gammaSlider = nullptr;
    
    QLabel* m_skinSmoothValLabel = nullptr;
    QLabel* m_brightnessValLabel = nullptr;
    QLabel* m_contrastValLabel = nullptr;
    QLabel* m_saturationValLabel = nullptr;
    QLabel* m_exposureValLabel = nullptr;
    QLabel* m_gammaValLabel = nullptr;
    
    // Specialized Filters
    QSlider* m_pinkSlider = nullptr;
    QLabel* m_pinkValLabel = nullptr;
    QSlider* m_cineSlider = nullptr;
    QLabel* m_cineValLabel = nullptr;
    QCheckBox* m_monoCheckbox = nullptr;
    QSlider* m_grindSlider = nullptr;
    QLabel* m_grindValLabel = nullptr;

    // Quality / 4K Enhance
    QSlider* m_qualityStrengthSlider = nullptr;
    QSlider* m_qualityLowLightSlider = nullptr;
    QLabel* m_qualityStrengthValLabel = nullptr;
    QLabel* m_qualityLowLightValLabel = nullptr;
};

} // namespace UI
