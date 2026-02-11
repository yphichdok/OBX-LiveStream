#pragma once

#include <QDialog>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QCheckBox>
#include <QFileDialog>
#include <QTextEdit>
#include <QGroupBox>
#include <memory>
#include "../core/Source.h"

namespace UI {

/**
 * @brief Source type selection dialog (first step)
 * 
 * Shows a list of all available source types with icons and descriptions.
 * User selects a type, then opens specific configuration dialog.
 */
class SourceTypeDialog : public QDialog {
    Q_OBJECT

public:
    explicit SourceTypeDialog(QWidget* parent = nullptr);
    
    Core::SourceType selectedType() const { return m_selectedType; }
    bool wasAccepted() const { return m_accepted; }

private slots:
    void onItemDoubleClicked(QListWidgetItem* item);
    void onOkClicked();

private:
    QListWidget* m_typeList = nullptr;
    QPushButton* m_okButton = nullptr;
    QPushButton* m_cancelButton = nullptr;
    QLabel* m_descriptionLabel = nullptr;
    
    Core::SourceType m_selectedType = Core::SourceType::VideoCapture;
    bool m_accepted = false;
    
    void setupUI();
    void addSourceType(Core::SourceType type, const QString& name, 
                      const QString& icon, const QString& description);
    void updateDescription();
};

/**
 * @brief Video capture (camera) configuration dialog
 */
class VideoCaptureConfigDialog : public QDialog {
    Q_OBJECT

public:
    explicit VideoCaptureConfigDialog(QWidget* parent = nullptr);
    
    QString sourceName() const;
    QString deviceId() const;
    QString deviceName() const;
    QSize resolution() const;
    int fps() const;

private:
    QLineEdit* m_nameEdit = nullptr;
    QComboBox* m_deviceCombo = nullptr;
    QComboBox* m_resolutionCombo = nullptr;
    QComboBox* m_fpsCombo = nullptr;
    
    QList<QPair<QString, QString>> m_devices; // id, name pairs
    
    void setupUI();
    void loadDevices();
};

/**
 * @brief Screen capture configuration dialog
 */
class ScreenCaptureConfigDialog : public QDialog {
    Q_OBJECT

public:
    explicit ScreenCaptureConfigDialog(QWidget* parent = nullptr);
    
    QString sourceName() const;
    int displayId() const;
    QString displayName() const;
    bool captureFullScreen() const;
    QRect captureRegion() const;

private:
    QLineEdit* m_nameEdit = nullptr;
    QComboBox* m_displayCombo = nullptr;
    QComboBox* m_captureModeCombo = nullptr;
    
    struct DisplayInfo {
        int id;
        QString name;
        QRect geometry;
    };
    QList<DisplayInfo> m_displays;
    
    void setupUI();
    void loadDisplays();
};

/**
 * @brief Image source configuration dialog
 */
class ImageSourceConfigDialog : public QDialog {
    Q_OBJECT

public:
    explicit ImageSourceConfigDialog(QWidget* parent = nullptr);
    
    QString sourceName() const;
    QString imagePath() const;

private:
    QLineEdit* m_nameEdit = nullptr;
    QLineEdit* m_pathEdit = nullptr;
    QPushButton* m_browseButton = nullptr;
    QLabel* m_previewLabel = nullptr;
    
    void setupUI();
    void browseImage();
    void updatePreview();
};

/**
 * @brief Text source configuration dialog
 */
class TextSourceConfigDialog : public QDialog {
    Q_OBJECT

public:
    explicit TextSourceConfigDialog(QWidget* parent = nullptr);
    
    QString sourceName() const;
    QString text() const;
    QFont font() const;
    QColor color() const;

private:
    QLineEdit* m_nameEdit = nullptr;
    QTextEdit* m_textEdit = nullptr;
    QPushButton* m_fontButton = nullptr;
    QPushButton* m_colorButton = nullptr;
    
    QFont m_selectedFont;
    QColor m_selectedColor;
    
    void setupUI();
    void chooseFont();
    void chooseColor();
};

/**
 * @brief Media (video file) source configuration dialog
 */
class MediaSourceConfigDialog : public QDialog {
    Q_OBJECT

public:
    explicit MediaSourceConfigDialog(QWidget* parent = nullptr);

    QString sourceName() const;
    QString mediaPath() const;
    bool loop() const;

private:
    QLineEdit* m_nameEdit = nullptr;
    QLineEdit* m_pathEdit = nullptr;
    QPushButton* m_browseButton = nullptr;
    QCheckBox* m_loopCheck = nullptr;

    void setupUI();
    void browseMedia();
};

/**
 * @brief Color source configuration dialog
 */
class ColorSourceConfigDialog : public QDialog {
    Q_OBJECT

public:
    explicit ColorSourceConfigDialog(QWidget* parent = nullptr);
    
    QString sourceName() const;
    QColor color() const;

private:
    QLineEdit* m_nameEdit = nullptr;
    QPushButton* m_colorButton = nullptr;
    QWidget* m_colorPreview = nullptr;
    
    QColor m_selectedColor;
    
    void setupUI();
    void chooseColor();
    void updatePreview();
};

} // namespace UI
