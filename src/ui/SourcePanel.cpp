#include "SourcePanel.h"
#include "AddSourceDialog.h"
#include "AppIcons.h"
#include "AppStyle.h"
#include "SourceListWidget.h"
#include "SourcePropertiesDialog.h"
#include "../core/VideoCapture.h"
#include "../core/ScreenCapture.h"
#include "../core/CaptureManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QInputDialog>
#include <QMessageBox>
#include <QMenu>
#include <QSizePolicy>
#include <QDebug>

namespace UI {

SourcePanel::SourcePanel(QWidget* parent)
    : QWidget(parent)
{
    setupUI();
}

SourcePanel::~SourcePanel() = default;

void SourcePanel::setupUI() {
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(Layout::PanelMargin, Layout::PanelMargin, Layout::PanelMargin, Layout::PanelMargin);
    mainLayout->setSpacing(Layout::PanelSpacing);
    
    m_sourceList = new QListWidget(this);
    m_sourceList->setMinimumHeight(140);
    m_sourceList->setSpacing(0);
    m_sourceList->setUniformItemSizes(true);
    m_sourceList->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    m_sourceList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_sourceList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_sourceList->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    
    // Enable drag and drop reordering
    m_sourceList->setDragEnabled(true);
    m_sourceList->setAcceptDrops(true);
    m_sourceList->setDropIndicatorShown(true);
    m_sourceList->setDefaultDropAction(Qt::MoveAction);
    m_sourceList->setDragDropMode(QAbstractItemView::InternalMove);

    connect(m_sourceList->model(), &QAbstractItemModel::rowsMoved, this, [this]() {
        if (!m_currentScene) return;
        
        // Collect new order of source IDs
        QStringList sourceIds;
        for (int i = 0; i < m_sourceList->count(); ++i) {
            sourceIds << m_sourceList->item(i)->data(Qt::UserRole).toString();
        }
        
        m_currentScene->reorderSources(sourceIds);
    });
    m_sourceList->setStyleSheet(
        "QListWidget { " + PanelStyles::contentBox() + " } "
        "QListWidget::item { " + PanelStyles::listItemBase() + " } "
        "QListWidget::item:hover { background: #363b54; } "
        "QListWidget::item:selected { background: #7aa2f7; color: #1a1b26; } "
        "QListWidget::item:selected:hover { background: #7aa2f7; color: #1a1b26; }"
    );
    connect(m_sourceList, &QListWidget::itemSelectionChanged,
            this, &SourcePanel::onSelectionChanged);
    connect(m_sourceList, &QListWidget::customContextMenuRequested,
            this, &SourcePanel::onContextMenu);
    
    // Connect double-click for properties
    connect(m_sourceList, &QListWidget::itemDoubleClicked,
            this, &SourcePanel::onShowProperties);
    
    connect(m_sourceList, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
        QString sourceId = item->data(Qt::UserRole).toString();
        QString newName = item->text().trimmed();
        if (!m_currentScene || sourceId.isEmpty() || newName.isEmpty()) return;
        auto source = m_currentScene->getSource(sourceId);
        if (source && newName != source->name()) {
            source->setName(newName);
            refresh();
        }
    });
    mainLayout->addWidget(m_sourceList);
    
    // Button layout at bottom (same style as Scenes / Lower Third)
    QHBoxLayout* buttonLayout = new QHBoxLayout();
    m_addButton = new QPushButton(this);
    m_addButton->setIcon(AppIcons::plus());
    m_addButton->setIconSize(QSize(20, 20));
    m_addButton->setText(" Add");
    m_addButton->setToolTip("Add Source");
    m_addButton->setMinimumHeight(36);
    m_addButton->setStyleSheet(PanelStyles::dockButton());
    connect(m_addButton, &QPushButton::clicked, this, &SourcePanel::onAddSource);
    buttonLayout->addWidget(m_addButton);

    m_removeButton = new QPushButton(this);
    m_removeButton->setIcon(AppIcons::minus());
    m_removeButton->setIconSize(QSize(20, 20));
    m_removeButton->setText(" Remove");
    m_removeButton->setToolTip("Remove Source");
    m_removeButton->setMinimumHeight(36);
    m_removeButton->setStyleSheet(PanelStyles::dockButton());
    connect(m_removeButton, &QPushButton::clicked, this, &SourcePanel::onRemoveSource);
    buttonLayout->addWidget(m_removeButton);

    m_propertiesButton = new QPushButton("Properties", this);
    m_propertiesButton->setToolTip("Source Properties");
    m_propertiesButton->setMinimumHeight(36);
    m_propertiesButton->setStyleSheet(PanelStyles::dockButton());
    connect(m_propertiesButton, &QPushButton::clicked, this, &SourcePanel::onProperties);
    buttonLayout->addWidget(m_propertiesButton);
    
    buttonLayout->addStretch();
    
    mainLayout->addLayout(buttonLayout);
    
    updateButtonStates();
}

void SourcePanel::setScene(std::shared_ptr<Core::Scene> scene) {
    m_currentScene = scene;
    refresh();
}

void SourcePanel::refresh() {
    m_sourceList->clear();
    
    if (!m_currentScene) {
        updateButtonStates();
        return;
    }
    
    const auto sources = m_currentScene->sources();
    for (const auto& source : sources) {
        // Create list item
        QListWidgetItem* item = new QListWidgetItem();
        item->setData(Qt::UserRole, source->id());
        item->setSizeHint(QSize(0, 36));
        
        m_sourceList->addItem(item);
        
        // Create custom widget with inline controls
        SourceListItemWidget* itemWidget = new SourceListItemWidget(source, m_sourceList);
        
        // Connect signals
        connect(itemWidget, &SourceListItemWidget::visibilityToggled, 
                this, [this](const QString& sourceId, bool visible) {
            emit sourceVisibilityChanged(sourceId, visible);
        });
        
        connect(itemWidget, &SourceListItemWidget::lockToggled,
                this, [this](const QString& sourceId, bool locked) {
            qDebug() << "Source" << sourceId << (locked ? "locked" : "unlocked");
        });
        
        m_sourceList->setItemWidget(item, itemWidget);
    }
    
    updateButtonStates();
}

void SourcePanel::onSelectionChanged() {
    updateButtonStates();
    
    auto source = getSelectedSource();
    if (source) {
        emit sourceSelected(source->id());
    }
}

void SourcePanel::onAddSource() {
    if (!m_currentScene) {
        QMessageBox::warning(this, "No Scene", "Please select a scene first.");
        return;
    }
    
    // Step 1: Show source type selection dialog
    SourceTypeDialog typeDialog(this);
    if (typeDialog.exec() != QDialog::Accepted || !typeDialog.wasAccepted()) {
        return;
    }
    
    Core::SourceType type = typeDialog.selectedType();
    
    // Step 2: Show type-specific configuration dialog
    if (type == Core::SourceType::VideoCapture) {
        // Video Capture configuration
        VideoCaptureConfigDialog configDialog(this);
        if (configDialog.exec() != QDialog::Accepted) {
            return;
        }
        
        QString name = configDialog.sourceName();
        QString deviceId = configDialog.deviceId();
        QString deviceName = configDialog.deviceName();
        QSize resolution = configDialog.resolution();
        int fps = configDialog.fps();
        
        auto source = std::make_shared<Core::Source>(type, name);
        source->setData("deviceId", deviceId);
        source->setData("deviceName", deviceName);
        source->setBounds(QRect(1280, 720, 640, 360));
        
        // Start actual camera capture
        if (m_captureManager && !deviceId.isEmpty()) {
            QString captureId = m_captureManager->startVideoCapture(
                deviceId, resolution.width(), resolution.height(), fps);
            if (!captureId.isEmpty()) {
                source->setData("captureId", captureId);
                qDebug() << "Started camera capture:" << captureId << "for" << deviceName;
            }
        }
        
        m_currentScene->addSource(source);
        refresh();
        return;
    }
    
    if (type == Core::SourceType::ScreenCapture) {
        // Screen Capture configuration
        ScreenCaptureConfigDialog configDialog(this);
        if (configDialog.exec() != QDialog::Accepted) {
            return;
        }
        
        QString name = configDialog.sourceName();
        int displayId = configDialog.displayId();
        QRect region = configDialog.captureRegion();
        
        auto source = std::make_shared<Core::Source>(type, name);
        source->setData("displayId", displayId);
        source->setData("geometry", region);
        source->setBounds(QRect(0, 0, 1920, 1080));
        
        m_currentScene->addSource(source);
        refresh();
        // Start screen capture asynchronously (avoids crash when Screen Recording permission not yet granted)
        if (m_captureManager) {
            m_captureManager->startScreenCaptureAsync(displayId, region, 30, [this, source](const QString& captureId) {
                if (!captureId.isEmpty()) {
                    source->setData("captureId", captureId);
                    qDebug() << "Started screen capture:" << captureId;
                    refresh();
                }
            });
        }
        return;
    }
    
    if (type == Core::SourceType::Image) {
        // Image configuration
        ImageSourceConfigDialog configDialog(this);
        if (configDialog.exec() != QDialog::Accepted) {
            return;
        }
        
        QString name = configDialog.sourceName();
        QString imagePath = configDialog.imagePath();
        
        if (imagePath.isEmpty()) {
            QMessageBox::warning(this, "No Image", "Please select an image file.");
            return;
        }
        
        auto source = std::make_shared<Core::Source>(type, name);
        source->setData("imagePath", imagePath);
        source->setBounds(QRect(640, 360, 640, 360));
        
        m_currentScene->addSource(source);
        refresh();
        return;
    }
    
    if (type == Core::SourceType::Text) {
        // Text configuration
        TextSourceConfigDialog configDialog(this);
        if (configDialog.exec() != QDialog::Accepted) {
            return;
        }
        
        QString name = configDialog.sourceName();
        QString text = configDialog.text();
        QFont font = configDialog.font();
        QColor color = configDialog.color();
        
        auto source = std::make_shared<Core::Source>(type, name);
        source->setData("text", text);
        source->setData("font", font);
        source->setData("color", color);
        int px = font.pixelSize();
        if (px <= 0) px = font.pointSize() > 0 ? static_cast<int>(font.pointSize() * 4.0 / 3.0) : 24;
        source->setData("fontSize", px);
        source->setBounds(QRect(50, 50, 800, 200));
        
        m_currentScene->addSource(source);
        refresh();
        return;
    }
    
    if (type == Core::SourceType::Color) {
        // Color configuration
        ColorSourceConfigDialog configDialog(this);
        if (configDialog.exec() != QDialog::Accepted) {
            return;
        }
        
        QString name = configDialog.sourceName();
        QColor color = configDialog.color();
        
        auto source = std::make_shared<Core::Source>(type, name);
        source->setData("color", color);
        source->setBounds(QRect(0, 0, 1920, 1080));
        
        m_currentScene->addSource(source);
        refresh();
        return;
    }
}

void SourcePanel::onRemoveSource() {
    auto source = getSelectedSource();
    if (!source || !m_currentScene) {
        return;
    }
    
    QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        "Remove Source",
        QString("Remove source '%1'?").arg(source->name()),
        QMessageBox::Yes | QMessageBox::No
    );
    
    if (reply == QMessageBox::Yes) {
        m_currentScene->removeSource(source->id());
        refresh();
    }
}

void SourcePanel::onMoveUp() {
    auto source = getSelectedSource();
    if (source && m_currentScene) {
        m_currentScene->moveSourceUp(source->id());
        refresh();
    }
}

void SourcePanel::onMoveDown() {
    auto source = getSelectedSource();
    if (source && m_currentScene) {
        m_currentScene->moveSourceDown(source->id());
        refresh();
    }
}

void SourcePanel::onToggleVisibility() {
    auto source = getSelectedSource();
    if (source) {
        bool newVisibility = !source->isVisible();
        source->setVisible(newVisibility);
        emit sourceVisibilityChanged(source->id(), newVisibility);
        refresh();
    }
}

void SourcePanel::onProperties() {
    auto source = getSelectedSource();
    if (source) {
        emit sourcePropertiesRequested(source->id());
        
        // Simple properties dialog
        QMessageBox::information(this, "Source Properties",
            QString("Name: %1\nType: %2\nBounds: %3,%4 %5x%6\nOpacity: %7")
                .arg(source->name())
                .arg(getSourceTypeName(source->type()))
                .arg(source->bounds().x())
                .arg(source->bounds().y())
                .arg(source->bounds().width())
                .arg(source->bounds().height())
                .arg(source->opacity()));
    }
}

void SourcePanel::onContextMenu(const QPoint& pos) {
    QListWidgetItem* item = m_sourceList->itemAt(pos);
    
    if (!item) {
        // Right-clicked on empty area - show add menu
        QMenu menu(this);
        QAction* addAction = menu.addAction("Add Source");
        connect(addAction, &QAction::triggered, this, &SourcePanel::onAddSource);
        menu.exec(m_sourceList->mapToGlobal(pos));
        return;
    }
    
    // Right-clicked on source item
    auto source = getSelectedSource();
    if (!source) {
        return;
    }
    
    QMenu menu(this);
    
    // Visibility toggle
    QAction* toggleVisAction = menu.addAction(
        source->isVisible() ? "Hide" : "Show");
    toggleVisAction->setCheckable(true);
    toggleVisAction->setChecked(source->isVisible());
    connect(toggleVisAction, &QAction::triggered, 
            this, &SourcePanel::onToggleVisibility);
    
    // Lock toggle
    QAction* toggleLockAction = menu.addAction(
        source->isLocked() ? "Unlock" : "Lock");
    toggleLockAction->setCheckable(true);
    toggleLockAction->setChecked(source->isLocked());
    connect(toggleLockAction, &QAction::triggered, this, [this, source]() {
        source->setLocked(!source->isLocked());
        refresh();
    });
    
    menu.addSeparator();
    
    // Rename
    QAction* renameAction = menu.addAction("Rename");
    renameAction->setShortcut(Qt::Key_F2);
    connect(renameAction, &QAction::triggered, this, [this, source]() {
        bool ok;
        QString newName = QInputDialog::getText(this, "Rename Source",
                                               "New name:", QLineEdit::Normal,
                                               source->name(), &ok);
        if (ok && !newName.isEmpty() && newName != source->name()) {
            source->setName(newName.trimmed());
            refresh();
        }
    });
    
    // Duplicate
    QAction* duplicateAction = menu.addAction("Duplicate");
    duplicateAction->setShortcut(QKeySequence("Ctrl+D"));
    connect(duplicateAction, &QAction::triggered, this, [this, source]() {
        if (!m_currentScene) return;
        
        // Create a copy of the source
        auto newSource = std::make_shared<Core::Source>(source->type(), 
                                                        source->name() + " Copy");
        newSource->setBounds(source->bounds().adjusted(20, 20, 20, 20)); // Offset slightly
        newSource->setOpacity(source->opacity());
        newSource->setVisible(source->isVisible());
        
        // Copy data
        // Note: This is simplified - in production you'd copy all data
        if (source->type() == Core::SourceType::VideoCapture) {
            newSource->setData("deviceId", source->data("deviceId"));
            newSource->setData("deviceName", source->data("deviceName"));
            // Would need to start a new capture instance
        }
        
        m_currentScene->addSource(newSource);
        refresh();
    });
    
    // Copy
    QAction* copyAction = menu.addAction("Copy");
    copyAction->setShortcut(QKeySequence::Copy);
    connect(copyAction, &QAction::triggered, this, [source]() {
        // TODO: Implement copy to clipboard
        qDebug() << "Copy source:" << source->name();
    });
    
    menu.addSeparator();
    
    // Transform submenu
    QMenu* transformMenu = menu.addMenu("🔄 Transform");
    
    QAction* resetTransformAction = transformMenu->addAction("Reset Transform");
    connect(resetTransformAction, &QAction::triggered, this, [source]() {
        source->setBounds(QRect(0, 0, 1920, 1080));
        source->setOpacity(1.0f);
    });
    
    QAction* fitToScreenAction = transformMenu->addAction("Fit to Screen");
    connect(fitToScreenAction, &QAction::triggered, this, [source]() {
        source->setBounds(QRect(0, 0, 1920, 1080));
    });
    
    QAction* centerAction = transformMenu->addAction("Center to Screen");
    connect(centerAction, &QAction::triggered, this, [source]() {
        QRect bounds = source->bounds();
        int x = (1920 - bounds.width()) / 2;
        int y = (1080 - bounds.height()) / 2;
        source->setBounds(QRect(x, y, bounds.width(), bounds.height()));
    });
    
    // Order submenu
    QMenu* orderMenu = menu.addMenu("📐 Order");
    
    int currentIndex = -1;
    if (m_currentScene) {
        const auto sources = m_currentScene->sources();
        for (int i = 0; i < sources.size(); ++i) {
            if (sources[i]->id() == source->id()) {
                currentIndex = i;
                break;
            }
        }
    }
    
    QAction* moveUpAction = orderMenu->addAction("Move Up");
    moveUpAction->setShortcut(QKeySequence("Ctrl+Up"));
    moveUpAction->setEnabled(currentIndex > 0);
    connect(moveUpAction, &QAction::triggered, this, &SourcePanel::onMoveUp);
    
    QAction* moveDownAction = orderMenu->addAction("Move Down");
    moveDownAction->setShortcut(QKeySequence("Ctrl+Down"));
    moveDownAction->setEnabled(currentIndex >= 0 && m_currentScene && 
                               currentIndex < m_currentScene->sources().size() - 1);
    connect(moveDownAction, &QAction::triggered, this, &SourcePanel::onMoveDown);
    
    orderMenu->addSeparator();
    
    QAction* moveToTopAction = orderMenu->addAction("Move to Top");
    moveToTopAction->setEnabled(!source->isLocked());
    connect(moveToTopAction, &QAction::triggered, this, [this, source]() {
        // Move to top of layer order
        if (!m_currentScene || source->isLocked()) return;
        while (true) {
            int idx = -1;
            const auto sources = m_currentScene->sources();
            for (int i = 0; i < sources.size(); ++i) {
                if (sources[i]->id() == source->id()) {
                    idx = i;
                    break;
                }
            }
            if (idx <= 0) break;
            m_currentScene->moveSourceUp(source->id());
        }
        refresh();
    });
    
    QAction* moveToBottomAction = orderMenu->addAction("Move to Bottom");
    moveToBottomAction->setEnabled(!source->isLocked());
    connect(moveToBottomAction, &QAction::triggered, this, [this, source]() {
        // Move to bottom of layer order
        if (!m_currentScene || source->isLocked()) return;
        while (true) {
            int idx = -1;
            const auto sources = m_currentScene->sources();
            for (int i = 0; i < sources.size(); ++i) {
                if (sources[i]->id() == source->id()) {
                    idx = i;
                    break;
                }
            }
            if (idx < 0 || idx >= sources.size() - 1) break;
            m_currentScene->moveSourceDown(source->id());
        }
        refresh();
    });
    
    menu.addSeparator();
    
    // Filters (placeholder)
    QAction* filtersAction = menu.addAction("Filters...");
    filtersAction->setEnabled(false);
    filtersAction->setToolTip("Coming soon");
    
    // Properties
    QAction* propertiesAction = menu.addAction("Properties");
    connect(propertiesAction, &QAction::triggered, this, &SourcePanel::onProperties);
    
    menu.addSeparator();
    
    // Remove
    QAction* removeAction = menu.addAction("Remove");
    removeAction->setShortcut(Qt::Key_Delete);
    removeAction->setEnabled(!source->isLocked());
    if (source->isLocked()) {
        removeAction->setToolTip("Unlock source first");
    }
    connect(removeAction, &QAction::triggered, this, &SourcePanel::onRemoveSource);
    
    menu.exec(m_sourceList->mapToGlobal(pos));
}

void SourcePanel::updateButtonStates() {
    bool hasSelection = m_sourceList->currentItem() != nullptr;
    bool hasScene = m_currentScene != nullptr;
    
    m_addButton->setEnabled(hasScene);
    m_removeButton->setEnabled(hasSelection && hasScene);
    m_propertiesButton->setEnabled(hasSelection);
}

void SourcePanel::showAddSourceDialog() {
    // Implemented in onAddSource
}

std::shared_ptr<Core::Source> SourcePanel::getSelectedSource() const {
    QListWidgetItem* item = m_sourceList->currentItem();
    if (!item || !m_currentScene) {
        return nullptr;
    }
    
    QString sourceId = item->data(Qt::UserRole).toString();
    return m_currentScene->getSource(sourceId);
}

QIcon SourcePanel::getSourceIcon(Core::SourceType type) const {
    // Simple placeholder icons using text
    // In a real app, you'd use actual icons
    return QIcon();
}

QString SourcePanel::getSourceTypeName(Core::SourceType type) const {
    switch (type) {
        case Core::SourceType::VideoCapture: return "Video Capture";
        case Core::SourceType::ScreenCapture: return "Screen Capture";
        case Core::SourceType::Image: return "Image";
        case Core::SourceType::Text: return "Text";
        case Core::SourceType::Color: return "Color";
        default: return "Unknown";
    }
}

void SourcePanel::onShowProperties() {
    auto source = getSelectedSource();
    if (!source) {
        return;
    }
    
    SourcePropertiesDialog dialog(source, this);
    connect(&dialog, &SourcePropertiesDialog::propertiesChanged,
            this, [this](const QString& sourceId) {
        emit sourcePropertiesApplied(sourceId);
        refresh();
    });
    
    connect(&dialog, &SourcePropertiesDialog::filtersChanged,
            this, &SourcePanel::filtersChanged);
    
    dialog.exec();
}

} // namespace UI
