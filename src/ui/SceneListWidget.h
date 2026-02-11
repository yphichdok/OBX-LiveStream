#pragma once

#include <QWidget>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QStackedWidget>
#include <QPushButton>
#include <QListWidget>
#include <QMouseEvent>
#include <QResizeEvent>
#include <memory>
#include "../core/Scene.h"

namespace UI {

/**
 * @brief Custom widget for scene list items with inline controls
 *
 * Each item shows:
 * - Scene name (double-click to rename inline)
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
    void renameRequested(const QString& sceneId, const QString& newName);

private:
    std::shared_ptr<Core::Scene> m_scene;
    QStackedWidget* m_nameStack = nullptr;
    QLabel* m_nameLabel = nullptr;
    QLineEdit* m_renameEdit = nullptr;
    QPushButton* m_visibilityButton = nullptr;
    QPushButton* m_lockButton = nullptr;
    bool m_adjustingNameFont = false;

    void setupUI();
    void startInlineRename();
    void commitInlineRename();
    void cancelInlineRename();
    void adjustNameFontToFit();
    bool eventFilter(QObject* obj, QEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
};


} // namespace UI
