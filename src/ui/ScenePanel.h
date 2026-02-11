#pragma once

#include <QWidget>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <memory>
#include "../core/Scene.h"

namespace UI {

/**
 * @brief Scene list panel for scene management
 * 
 * Displays all available scenes and allows:
 * - Selecting active scene
 * - Adding/removing scenes
 * - Renaming scenes
 * - Reordering scenes
 */
class ScenePanel : public QWidget {
    Q_OBJECT

public:
    explicit ScenePanel(QWidget* parent = nullptr);
    ~ScenePanel();

    /**
     * @brief Set the list of scenes to display
     */
    void setScenes(const QList<std::shared_ptr<Core::Scene>>& scenes);

    /**
     * @brief Get current selected scene ID
     */
    QString selectedSceneId() const;

    /**
     * @brief Set the active scene (highlights it)
     */
    void setActiveScene(const QString& sceneId);

    /**
     * @brief Refresh the scene list
     */
    void refresh();

signals:
    void sceneSelected(const QString& sceneId);
    void sceneAdded(const QString& name);
    void sceneRemoved(const QString& sceneId);
    void sceneRenamed(const QString& sceneId, const QString& newName);
    void sceneDuplicated(const QString& sceneId);
    void scenesReordered(const QStringList& sceneIds);

private slots:
    void onSelectionChanged();
    void onAddScene();
    void onRemoveScene();
    void onRenameScene();
    void onDuplicateScene();
    void onCopy();
    void onPaste();
    void onMoveUp();
    void onMoveDown();
    void onContextMenu(const QPoint& pos);

private:
    QListWidget* m_sceneList = nullptr;
    QPushButton* m_addButton = nullptr;
    QPushButton* m_removeButton = nullptr;
    
    QList<std::shared_ptr<Core::Scene>> m_scenes;
    QString m_activeSceneId;
    
    void setupUI();
    void updateButtonStates();
    std::shared_ptr<Core::Scene> getSceneById(const QString& sceneId) const;
};

} // namespace UI
