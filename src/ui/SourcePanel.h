#pragma once

#include <QWidget>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QComboBox>
#include <memory>
#include "../core/Scene.h"

namespace UI {

/**
 * @brief Source list panel for managing sources in the current scene
 * 
 * Displays sources in the selected scene and allows:
 * - Adding sources (camera, screen, image, text)
 * - Removing sources
 * - Reordering sources (layers)
 * - Showing/hiding sources
 * - Configuring source properties
 */
class SourcePanel : public QWidget {
    Q_OBJECT

public:
    explicit SourcePanel(QWidget* parent = nullptr);
    ~SourcePanel();

    /**
     * @brief Set the current scene to display sources from
     */
    void setScene(std::shared_ptr<Core::Scene> scene);

    /**
     * @brief Get current scene
     */
    std::shared_ptr<Core::Scene> currentScene() const { return m_currentScene; }

    /**
     * @brief Set capture manager for starting captures
     */
    void setCaptureManager(std::shared_ptr<Core::CaptureManager> captureManager) {
        m_captureManager = captureManager;
        if (m_currentScene && m_captureManager)
            m_currentScene->setCaptureManager(m_captureManager.get());
    }

    /**
     * @brief Refresh the source list
     */
    void refresh();

    /**
     * @brief Set the selected source by ID (e.g. when selection comes from preview). Highlights the list item.
     */
    void setSelectedSourceId(const QString& sourceId);

signals:
    void sourceSelected(const QString& sourceId);
    void sourceVisibilityChanged(const QString& sourceId, bool visible);
    void sourcePropertiesRequested(const QString& sourceId);
    void sourcePropertiesApplied(const QString& sourceId);
    void filtersChanged(const QString& sourceId, int skin, int b, int c, int s, int e, int g, int pink, int cine, bool mono, int grind, int qualityStrength, int qualityLowLight);

private slots:
    void onSelectionChanged();
    void onAddSource();
    void onRemoveSource();
    void onMoveUp();
    void onMoveDown();
    void onToggleVisibility();
    void onShowProperties();
    void onProperties();
    void onContextMenu(const QPoint& pos);

private:
    QListWidget* m_sourceList = nullptr;
    QPushButton* m_addButton = nullptr;
    QPushButton* m_removeButton = nullptr;
    QPushButton* m_propertiesButton = nullptr;
    
    std::shared_ptr<Core::Scene> m_currentScene;
    std::shared_ptr<Core::CaptureManager> m_captureManager;
    
    void setupUI();
    void updateButtonStates();
    void showAddSourceDialog();
    std::shared_ptr<Core::Source> getSelectedSource() const;
    QIcon getSourceIcon(Core::SourceType type) const;
    QString getSourceTypeName(Core::SourceType type) const;
};

} // namespace UI
