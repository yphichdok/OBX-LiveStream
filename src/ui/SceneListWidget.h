#pragma once

#include <QWidget>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QListWidget>
#include <memory>
#include "../core/Scene.h"

namespace UI {

/**
 * @brief Custom widget for scene list items with inline controls
 * 
 * Each item shows:
 * - Scene name
 * - Visibility toggle button (eye icon) - for preview
 * - Lock toggle button (padlock icon) - prevents editing
 */
class SceneListItemWidget : public QWidget {
    Q_OBJECT

public:
    SceneListItemWidget(std::shared_ptr<Core::Scene> scene, QWidget* parent = nullptr);
    
    std::shared_ptr<Core::Scene> scene() const { return m_scene; }
    void updateDisplay();

signals:
    void visibilityToggled(const QString& sceneId, bool visible);
    void lockToggled(const QString& sceneId, bool locked);

private:
    std::shared_ptr<Core::Scene> m_scene;
    QLabel* m_nameLabel = nullptr;
    QPushButton* m_visibilityButton = nullptr;
    QPushButton* m_lockButton = nullptr;
    
    void setupUI();
};

} // namespace UI
