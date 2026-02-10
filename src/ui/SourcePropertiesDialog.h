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
    explicit SourcePropertiesDialog(std::shared_ptr<Core::Source> source, QWidget* parent = nullptr);
    ~SourcePropertiesDialog();

    /**
     * @brief Apply changes to the source
     */
    void applyChanges();

signals:
    void propertiesChanged(const QString& sourceId);

private:
    std::shared_ptr<Core::Source> m_source;
    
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
    void setupSourceSpecificGroup();
    void loadValues();
    
    QGroupBox* createGeneralGroup();
    QGroupBox* createTransformGroup();
    QGroupBox* createAppearanceGroup();
    QGroupBox* createSourceSpecificGroup();
};

} // namespace UI
