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
#include <QClipboard>
#include <QMimeData>
#include <QApplication>
#include <QDebug>

namespace UI {

static const char kSceneClipboardMimeType[] = "application/x-obx-scene-id";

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

    // List container: takes all vertical space, consistent min height
    m_sceneList = new QListWidget(this);
    m_sceneList->setObjectName(PanelObjectNames::PanelList);
    m_sceneList->setMinimumHeight(Layout::ListMinHeight);
    m_sceneList->setSpacing(0);
    m_sceneList->setUniformItemSizes(true);
    m_sceneList->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    m_sceneList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_sceneList->setContextMenuPolicy(Qt::CustomContextMenu);
    // Inline rename is handled by SceneListItemWidget on double-click; no list edit trigger
    m_sceneList->setEditTriggers(QAbstractItemView::NoEditTriggers);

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
    mainLayout->addWidget(m_sceneList, 1);

    // Button bar: fixed spacing and min height for consistency
    QHBoxLayout* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(Layout::ControlSpacing);
    buttonLayout->setContentsMargins(0, Layout::PanelSpacing, 0, 0);

    m_addButton = new QPushButton(this);
    m_addButton->setIcon(AppIcons::plus());
    m_addButton->setIconSize(QSize(20, 20));
    m_addButton->setText("Add");
    m_addButton->setToolTip("Add Scene");
    m_addButton->setMinimumHeight(Layout::PanelButtonBarHeight);
    m_addButton->setStyleSheet(PanelStyles::dockButton());
    connect(m_addButton, &QPushButton::clicked, this, &ScenePanel::onAddScene);
    buttonLayout->addWidget(m_addButton);

    m_removeButton = new QPushButton(this);
    m_removeButton->setIcon(AppIcons::minus());
    m_removeButton->setIconSize(QSize(20, 20));
    m_removeButton->setText("Remove");
    m_removeButton->setToolTip("Remove Scene");
    m_removeButton->setMinimumHeight(Layout::PanelButtonBarHeight);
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
        item->setData(Qt::DisplayRole, QString());
        item->setSizeHint(QSize(0, Layout::PanelListItemHeight));
        m_sceneList->addItem(item);

        SceneListItemWidget* itemWidget = new SceneListItemWidget(scene, m_sceneList);
        itemWidget->setFixedHeight(Layout::PanelListItemHeight);
        
        // Connect signals
        connect(itemWidget, &SceneListItemWidget::visibilityToggled, 
                this, [this](const QString& sceneId, bool visible) {
            qDebug() << "Scene" << sceneId << "visibility toggled:" << visible;
        });
        
        connect(itemWidget, &SceneListItemWidget::lockToggled,
                this, [this](const QString& sceneId, bool locked) {
            qDebug() << "Scene" << sceneId << "lock toggled:" << locked;
        });

        connect(itemWidget, &SceneListItemWidget::renameRequested,
                this, [this, item](const QString& sceneId, const QString& newName) {
            item->setData(Qt::DisplayRole, QString());
            emit sceneRenamed(sceneId, newName);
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

void ScenePanel::onCopy() {
    QString sceneId = selectedSceneId();
    if (sceneId.isEmpty()) {
        return;
    }
    QMimeData* mime = new QMimeData();
    mime->setData(kSceneClipboardMimeType, sceneId.toUtf8());
    QApplication::clipboard()->setMimeData(mime);
}

void ScenePanel::onPaste() {
    const QMimeData* mime = QApplication::clipboard()->mimeData();
    if (!mime || !mime->hasFormat(kSceneClipboardMimeType)) {
        return;
    }
    QString sceneId = QString::fromUtf8(mime->data(kSceneClipboardMimeType));
    if (sceneId.isEmpty() || !getSceneById(sceneId)) {
        return;
    }
    emit sceneDuplicated(sceneId);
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
    connect(copyAction, &QAction::triggered, this, &ScenePanel::onCopy);

    // Paste (only when clipboard has a scene that still exists)
    const QMimeData* clipMime = QApplication::clipboard()->mimeData();
    QString pastedId = clipMime && clipMime->hasFormat(kSceneClipboardMimeType)
        ? QString::fromUtf8(clipMime->data(kSceneClipboardMimeType)) : QString();
    bool canPaste = !pastedId.isEmpty() && getSceneById(pastedId);
    QAction* pasteAction = menu.addAction("Paste");
    pasteAction->setShortcut(QKeySequence::Paste);
    pasteAction->setEnabled(canPaste);
    connect(pasteAction, &QAction::triggered, this, &ScenePanel::onPaste);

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
