#include "ScenePanel.h"
#include "SceneListWidget.h"
#include "AppIcons.h"
#include "AppStyle.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QMessageBox>
#include <QMenu>
#include <QSizePolicy>
#include <QDebug>

namespace UI {

ScenePanel::ScenePanel(QWidget* parent)
    : QWidget(parent)
{
    setupUI();
}

ScenePanel::~ScenePanel() = default;

void ScenePanel::setupUI() {
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(Layout::PanelMargin, Layout::PanelMargin, Layout::PanelMargin, Layout::PanelMargin);
    mainLayout->setSpacing(Layout::PanelSpacing);
    
    m_sceneList = new QListWidget(this);
    m_sceneList->setMinimumHeight(140);
    m_sceneList->setSpacing(0);
    m_sceneList->setUniformItemSizes(true);
    m_sceneList->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    m_sceneList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_sceneList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_sceneList->setStyleSheet(
        "QListWidget { " + PanelStyles::contentBox() + " } "
        "QListWidget::item { " + PanelStyles::listItemBase() + " } "
        "QListWidget::item:hover { background: #363b54; } "
        "QListWidget::item:selected { background: #7aa2f7; color: #1a1b26; } "
        "QListWidget::item:selected:hover { background: #7aa2f7; color: #1a1b26; }"
    );
    m_sceneList->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    
    // Enable drag and drop reordering
    m_sceneList->setDragEnabled(true);
    m_sceneList->setAcceptDrops(true);
    m_sceneList->setDropIndicatorShown(true);
    m_sceneList->setDefaultDropAction(Qt::MoveAction);
    m_sceneList->setDragDropMode(QAbstractItemView::InternalMove);

    connect(m_sceneList->model(), &QAbstractItemModel::rowsMoved, this, [this]() {
        // Collect new order of scene IDs
        QStringList sceneIds;
        QList<std::shared_ptr<Core::Scene>> newScenes;
        
        for (int i = 0; i < m_sceneList->count(); ++i) {
            QString id = m_sceneList->item(i)->data(Qt::UserRole).toString();
            sceneIds << id;
            
            // Find shared_ptr in original list
            for (const auto& scene : m_scenes) {
                if (scene->id() == id) {
                    newScenes.append(scene);
                    break;
                }
            }
        }
        
        m_scenes = newScenes;
        emit scenesReordered(sceneIds);
    });
    connect(m_sceneList, &QListWidget::itemSelectionChanged,
            this, &ScenePanel::onSelectionChanged);
    connect(m_sceneList, &QListWidget::customContextMenuRequested,
            this, &ScenePanel::onContextMenu);
    connect(m_sceneList, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
        // Handle inline rename
        QString sceneId = item->data(Qt::UserRole).toString();
        QString newName = item->text();
        auto scene = getSceneById(sceneId);
        if (scene && !newName.isEmpty() && newName != scene->name()) {
            emit sceneRenamed(sceneId, newName);
        }
    });
    mainLayout->addWidget(m_sceneList);
    
    // Button layout
    QHBoxLayout* buttonLayout = new QHBoxLayout();
    
    m_addButton = new QPushButton(this);
    m_addButton->setIcon(AppIcons::plus());
    m_addButton->setIconSize(QSize(20, 20));
    m_addButton->setText(" Add");
    m_addButton->setToolTip("Add Scene");
    m_addButton->setMinimumHeight(36);
    m_addButton->setStyleSheet(PanelStyles::dockButton());
    connect(m_addButton, &QPushButton::clicked, this, &ScenePanel::onAddScene);
    buttonLayout->addWidget(m_addButton);

    m_removeButton = new QPushButton(this);
    m_removeButton->setIcon(AppIcons::minus());
    m_removeButton->setIconSize(QSize(20, 20));
    m_removeButton->setText(" Remove");
    m_removeButton->setToolTip("Remove Scene");
    m_removeButton->setMinimumHeight(36);
    m_removeButton->setStyleSheet(PanelStyles::dockButton());
    connect(m_removeButton, &QPushButton::clicked, this, &ScenePanel::onRemoveScene);
    buttonLayout->addWidget(m_removeButton);
    
    buttonLayout->addStretch();
    
    mainLayout->addLayout(buttonLayout);
    
    updateButtonStates();
}

void ScenePanel::setScenes(const QList<std::shared_ptr<Core::Scene>>& scenes) {
    m_scenes = scenes;
    refresh();
}

QString ScenePanel::selectedSceneId() const {
    QListWidgetItem* item = m_sceneList->currentItem();
    if (!item) {
        return QString();
    }
    return item->data(Qt::UserRole).toString();
}

void ScenePanel::setActiveScene(const QString& sceneId) {
    m_activeSceneId = sceneId;
    refresh();
}

void ScenePanel::refresh() {
    m_sceneList->clear();
    
    for (const auto& scene : m_scenes) {
        // Create list item
        QListWidgetItem* item = new QListWidgetItem();
        item->setData(Qt::UserRole, scene->id());
        item->setSizeHint(QSize(0, 36));
        item->setFlags(item->flags() | Qt::ItemIsEditable);
        item->setText(scene->name());
        if (scene->id() == m_activeSceneId) {
            item->setBackground(QColor(0x36, 0x3b, 0x54));
        }
        m_sceneList->addItem(item);

        SceneListItemWidget* itemWidget = new SceneListItemWidget(scene, m_sceneList);
        itemWidget->setFixedHeight(36);
        
        // Connect signals
        connect(itemWidget, &SceneListItemWidget::visibilityToggled, 
                this, [this](const QString& sceneId, bool visible) {
            qDebug() << "Scene" << sceneId << "visibility toggled:" << visible;
        });
        
        connect(itemWidget, &SceneListItemWidget::lockToggled,
                this, [this](const QString& sceneId, bool locked) {
            qDebug() << "Scene" << sceneId << "lock toggled:" << locked;
        });
        
        m_sceneList->setItemWidget(item, itemWidget);
    }
    
    updateButtonStates();
}

void ScenePanel::onSelectionChanged() {
    updateButtonStates();
    
    QString sceneId = selectedSceneId();
    if (!sceneId.isEmpty()) {
        emit sceneSelected(sceneId);
    }
}

void ScenePanel::onAddScene() {
    bool ok;
    QString name = QInputDialog::getText(this, "Add Scene",
                                        "Scene name:", QLineEdit::Normal,
                                        "New Scene", &ok);
    if (ok && !name.isEmpty()) {
        emit sceneAdded(name);
    }
}

void ScenePanel::onRemoveScene() {
    QString sceneId = selectedSceneId();
    if (sceneId.isEmpty()) {
        return;
    }
    
    auto scene = getSceneById(sceneId);
    if (!scene) {
        return;
    }
    
    QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        "Remove Scene",
        QString("Remove scene '%1'?").arg(scene->name()),
        QMessageBox::Yes | QMessageBox::No
    );
    
    if (reply == QMessageBox::Yes) {
        emit sceneRemoved(sceneId);
    }
}

void ScenePanel::onRenameScene() {
    QString sceneId = selectedSceneId();
    if (sceneId.isEmpty()) {
        return;
    }
    
    auto scene = getSceneById(sceneId);
    if (!scene) {
        return;
    }
    
    bool ok;
    QString newName = QInputDialog::getText(this, "Rename Scene",
                                           "New name:", QLineEdit::Normal,
                                           scene->name(), &ok);
    if (ok && !newName.isEmpty() && newName != scene->name()) {
        emit sceneRenamed(sceneId, newName);
    }
}

void ScenePanel::onDuplicateScene() {
    QString sceneId = selectedSceneId();
    if (!sceneId.isEmpty()) {
        emit sceneDuplicated(sceneId);
    }
}

void ScenePanel::onMoveUp() {
    int row = m_sceneList->currentRow();
    if (row > 0) {
        QListWidgetItem* item = m_sceneList->takeItem(row);
        m_sceneList->insertItem(row - 1, item);
        m_sceneList->setCurrentRow(row - 1);
    }
}

void ScenePanel::onMoveDown() {
    int row = m_sceneList->currentRow();
    if (row >= 0 && row < m_sceneList->count() - 1) {
        QListWidgetItem* item = m_sceneList->takeItem(row);
        m_sceneList->insertItem(row + 1, item);
        m_sceneList->setCurrentRow(row + 1);
    }
}

void ScenePanel::onContextMenu(const QPoint& pos) {
    QListWidgetItem* item = m_sceneList->itemAt(pos);
    if (!item) {
        // Right-clicked on empty area - show add menu
        QMenu menu(this);
        QAction* addAction = menu.addAction("Add Scene");
        connect(addAction, &QAction::triggered, this, &ScenePanel::onAddScene);
        menu.exec(m_sceneList->mapToGlobal(pos));
        return;
    }
    
    // Right-clicked on scene item
    QMenu menu(this);
    
    QString sceneId = item->data(Qt::UserRole).toString();
    auto scene = getSceneById(sceneId);
    bool isActive = (sceneId == m_activeSceneId);
    
    // Rename
    QAction* renameAction = menu.addAction("Rename");
    renameAction->setShortcut(Qt::Key_F2);
    connect(renameAction, &QAction::triggered, this, &ScenePanel::onRenameScene);
    
    // Duplicate
    QAction* duplicateAction = menu.addAction("Duplicate");
    duplicateAction->setShortcut(QKeySequence("Ctrl+D"));
    connect(duplicateAction, &QAction::triggered, this, &ScenePanel::onDuplicateScene);
    
    // Copy
    QAction* copyAction = menu.addAction("Copy");
    copyAction->setShortcut(QKeySequence::Copy);
    connect(copyAction, &QAction::triggered, this, [this, sceneId]() {
        // TODO: Implement scene copy to clipboard
        qDebug() << "Copy scene:" << sceneId;
    });
    
    menu.addSeparator();
    
    // Reorder
    int currentRow = m_sceneList->currentRow();
    QAction* moveUpAction = menu.addAction("Move Up");
    moveUpAction->setShortcut(QKeySequence("Ctrl+Up"));
    moveUpAction->setEnabled(currentRow > 0);
    connect(moveUpAction, &QAction::triggered, this, &ScenePanel::onMoveUp);
    
    QAction* moveDownAction = menu.addAction("Move Down");
    moveDownAction->setShortcut(QKeySequence("Ctrl+Down"));
    moveDownAction->setEnabled(currentRow < m_sceneList->count() - 1);
    connect(moveDownAction, &QAction::triggered, this, &ScenePanel::onMoveDown);
    
    menu.addSeparator();
    
    // Filters (placeholder for future)
    QAction* filtersAction = menu.addAction("Filters...");
    filtersAction->setEnabled(false);
    filtersAction->setToolTip("Coming soon");
    
    // Properties
    QAction* propertiesAction = menu.addAction("Properties");
    connect(propertiesAction, &QAction::triggered, this, [this, scene]() {
        if (scene) {
            QString info = QString("Scene: %1\n\nID: %2\nSources: %3\nCanvas: %4x%5")
                .arg(scene->name())
                .arg(scene->id())
                .arg(scene->sources().size())
                .arg(scene->canvasSize().width())
                .arg(scene->canvasSize().height());
            QMessageBox::information(this, "Scene Properties", info);
        }
    });
    
    menu.addSeparator();
    
    // Remove
    QAction* removeAction = menu.addAction("Remove");
    removeAction->setShortcut(Qt::Key_Delete);
    removeAction->setEnabled(!isActive || m_scenes.size() > 1);
    if (isActive && m_scenes.size() == 1) {
        removeAction->setToolTip("Cannot remove the only scene");
    }
    connect(removeAction, &QAction::triggered, this, &ScenePanel::onRemoveScene);
    
    menu.exec(m_sceneList->mapToGlobal(pos));
}

void ScenePanel::updateButtonStates() {
    bool hasSelection = m_sceneList->currentItem() != nullptr;
    bool multipleScenes = m_scenes.size() > 1;
    m_removeButton->setEnabled(hasSelection && multipleScenes);
}

std::shared_ptr<Core::Scene> ScenePanel::getSceneById(const QString& sceneId) const {
    for (const auto& scene : m_scenes) {
        if (scene->id() == sceneId) {
            return scene;
        }
    }
    return nullptr;
}

} // namespace UI
