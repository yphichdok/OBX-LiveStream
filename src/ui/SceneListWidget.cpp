#include "SceneListWidget.h"
#include "AppIcons.h"

namespace UI {

SceneListItemWidget::SceneListItemWidget(std::shared_ptr<Core::Scene> scene, QWidget* parent)
    : QWidget(parent)
    , m_scene(scene)
{
    setupUI();
}

void SceneListItemWidget::setupUI() {
    setFixedHeight(36);
    setMinimumWidth(120);
    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 0, 6, 0);
    layout->setSpacing(6);
    layout->setAlignment(Qt::AlignVCenter);

    m_nameLabel = new QLabel(m_scene->name());
    m_nameLabel->setStyleSheet("QLabel { color: #c0caf5; padding: 0 4px; }");
    m_nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_nameLabel->setMinimumWidth(60);
    layout->addWidget(m_nameLabel, 1);

    m_visibilityButton = new QPushButton();
    m_visibilityButton->setIcon(AppIcons::eye());
    m_visibilityButton->setIconSize(QSize(18, 18));
    m_visibilityButton->setFixedSize(28, 28);
    m_visibilityButton->setFlat(true);
    m_visibilityButton->setToolTip("Toggle scene visibility");
    m_visibilityButton->setStyleSheet(
        "QPushButton { "
        "  border: none; "
        "  background: transparent; "
        "  font-size: 16px; "
        "} "
        "QPushButton:hover { "
        "  background-color: rgba(255, 255, 255, 0.1); "
        "  border-radius: 4px; "
        "}"
    );
    connect(m_visibilityButton, &QPushButton::clicked, this, [this]() {
        // For scenes, visibility could control preview/program transition availability
        // For now, just emit signal
        emit visibilityToggled(m_scene->id(), true);
        updateDisplay();
    });
    layout->addWidget(m_visibilityButton);
    
    m_lockButton = new QPushButton();
    m_lockButton->setIcon(AppIcons::unlock());
    m_lockButton->setIconSize(QSize(18, 18));
    m_lockButton->setFixedSize(28, 28);
    m_lockButton->setFlat(true);
    m_lockButton->setToolTip("Lock scene to prevent editing");
    m_lockButton->setStyleSheet(
        "QPushButton { "
        "  border: none; "
        "  background: transparent; "
        "  font-size: 16px; "
        "} "
        "QPushButton:hover { "
        "  background-color: rgba(255, 255, 255, 0.1); "
        "  border-radius: 4px; "
        "}"
    );
    connect(m_lockButton, &QPushButton::clicked, this, [this]() {
        // Toggle lock state
        // Note: Scene class doesn't have lock yet, would need to add it similar to Source
        emit lockToggled(m_scene->id(), true);
        updateDisplay();
    });
    layout->addWidget(m_lockButton);
}

void SceneListItemWidget::updateDisplay() {
    m_nameLabel->setText(m_scene->name());
    
    // For future: update button states based on scene lock/visibility states
    // Currently scenes don't have these properties, but buttons are ready
}

} // namespace UI
