#include "SourcePanel.h"
#include "AddSourceDialog.h"
#include "AppIcons.h"
#include "AppStyle.h"
#include "SourceListWidget.h"
#include "SourcePropertiesDialog.h"
#include "../core/VideoCapture.h"
#include "../core/ScreenCapture.h"
#include "../core/CaptureManager.h"
#include "../core/Source.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QInputDialog>
#include <QMessageBox>
#include <QMenu>
#include <QSizePolicy>
#include <QSet>
#include <QDebug>

namespace UI {

static QString makeUniqueSourceName(const QString& base, const QList<std::shared_ptr<Core::Source>>& sources, const QString& excludeSourceId = QString()) {
    QSet<QString> names;
    for (const auto& s : sources) {
        if (s->id() != excludeSourceId) {
            names.insert(s->name().trimmed());
        }
    }
    QString candidate = base.trimmed();
    if (candidate.isEmpty()) candidate = "Source";
    if (!names.contains(candidate)) return candidate;
    for (int n = 2; n < 1000; ++n) {
        QString next = candidate + " " + QString::number(n);
        if (!names.contains(next)) return next;
    }
    return candidate + " " + QString::number(999);
}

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
    m_sourceList->setObjectName(PanelObjectNames::PanelList);
    m_sourceList->setMinimumHeight(Layout::ListMinHeight);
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
            QString uniqueName = makeUniqueSourceName(newName, m_currentScene->sources(), sourceId);
            source->setName(uniqueName);
            if (uniqueName != newName) {
                m_sourceList->blockSignals(true);
                item->setText(uniqueName);
                m_sourceList->blockSignals(false);
            }
            refresh();
        }
    });
    mainLayout->addWidget(m_sourceList, 1);

    // Button bar: same layout as Scenes panel
    QHBoxLayout* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(Layout::ControlSpacing);
    buttonLayout->setContentsMargins(0, Layout::PanelSpacing, 0, 0);

    m_addButton = new QPushButton(this);
    m_addButton->setIcon(AppIcons::plus());
    m_addButton->setIconSize(QSize(20, 20));
    m_addButton->setText("Add");
    m_addButton->setToolTip("Add Source");
    m_addButton->setMinimumHeight(Layout::PanelButtonBarHeight);
    m_addButton->setStyleSheet(PanelStyles::dockButton());
    connect(m_addButton, &QPushButton::clicked, this, &SourcePanel::onAddSource);
    buttonLayout->addWidget(m_addButton);

    m_removeButton = new QPushButton(this);
    m_removeButton->setIcon(AppIcons::minus());
    m_removeButton->setIconSize(QSize(20, 20));
    m_removeButton->setText("Remove");
    m_removeButton->setToolTip("Remove Source");
    m_removeButton->setMinimumHeight(Layout::PanelButtonBarHeight);
    m_removeButton->setStyleSheet(PanelStyles::dockButton());
    connect(m_removeButton, &QPushButton::clicked, this, &SourcePanel::onRemoveSource);
    buttonLayout->addWidget(m_removeButton);

    m_propertiesButton = new QPushButton("Properties", this);
    m_propertiesButton->setToolTip("Source Properties");
    m_propertiesButton->setMinimumHeight(Layout::PanelButtonBarHeight);
    m_propertiesButton->setStyleSheet(PanelStyles::dockButton());
    connect(m_propertiesButton, &QPushButton::clicked, this, &SourcePanel::onProperties);
    buttonLayout->addWidget(m_propertiesButton);

    buttonLayout->addStretch();
    mainLayout->addLayout(buttonLayout);
    
    updateButtonStates();
}

void SourcePanel::setScene(std::shared_ptr<Core::Scene> scene) {
    m_currentScene = scene;
    if (m_currentScene && m_captureManager) {
        m_currentScene->setCaptureManager(m_captureManager.get());
    }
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
        item->setSizeHint(QSize(0, Layout::PanelListItemHeight));

        m_sourceList->addItem(item);

        // Create custom widget (height matches item so hover/selection aligns)
        SourceListItemWidget* itemWidget = new SourceListItemWidget(source, m_sourceList);
        itemWidget->setFixedHeight(Layout::PanelListItemHeight);
        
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

void SourcePanel::setSelectedSourceId(const QString& sourceId) {
    if (sourceId.isEmpty()) {
        m_sourceList->setCurrentRow(-1);
        return;
    }
    for (int i = 0; i < m_sourceList->count(); ++i) {
        QListWidgetItem* item = m_sourceList->item(i);
        if (item->data(Qt::UserRole).toString() == sourceId) {
            m_sourceList->blockSignals(true);
            m_sourceList->setCurrentRow(i);
            m_sourceList->blockSignals(false);
            updateButtonStates();
            return;
        }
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
        
        QString name = makeUniqueSourceName(configDialog.sourceName(), m_currentScene->sources());
        QMap<QString, QVariant> data;
        data["deviceId"] = configDialog.deviceId();
        data["deviceName"] = configDialog.deviceName();
        data["resolution"] = configDialog.resolution();
        data["fps"] = configDialog.fps();
        auto source = Core::SourceFactory::create(type, name, data);
        source->setBounds(QRect(1280, 720, 640, 360));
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
        
        QString name = makeUniqueSourceName(configDialog.sourceName(), m_currentScene->sources());
        QMap<QString, QVariant> data;
        data["displayId"] = configDialog.displayId();
        data["geometry"] = configDialog.captureRegion();
        data["fps"] = 30;
        auto source = Core::SourceFactory::create(type, name, data);
        source->setBounds(QRect(0, 0, 1920, 1080));
        m_currentScene->addSource(source);
    }
    
    if (type == Core::SourceType::Image) {
        // Image configuration
        ImageSourceConfigDialog configDialog(this);
        if (configDialog.exec() != QDialog::Accepted) {
            return;
        }
        
        QString name = makeUniqueSourceName(configDialog.sourceName(), m_currentScene->sources());
        QString imagePath = configDialog.imagePath();
        
        if (imagePath.isEmpty()) {
            QMessageBox::warning(this, "No Image", "Please select an image file.");
            return;
        }
        QMap<QString, QVariant> data;
        data["imagePath"] = imagePath;
        auto source = Core::SourceFactory::create(type, name, data);
        source->setBounds(QRect(640, 360, 640, 360));
        m_currentScene->addSource(source);
        refresh();
        return;
    }

    if (type == Core::SourceType::Media) {
        MediaSourceConfigDialog configDialog(this);
        if (configDialog.exec() != QDialog::Accepted) {
            return;
        }

        QString name = makeUniqueSourceName(configDialog.sourceName(), m_currentScene->sources());
        QString mediaPath = configDialog.mediaPath();
        bool loop = configDialog.loop();

        if (mediaPath.isEmpty()) {
            QMessageBox::warning(this, "No Video", "Please select a video file.");
            return;
        }
        QMap<QString, QVariant> data;
        data["mediaPath"] = mediaPath;
        data["loop"] = loop;
        auto source = Core::SourceFactory::create(type, name, data);
        source->setBounds(QRect(0, 0, 1920, 1080));
        m_currentScene->addSource(source);
    }
    
    if (type == Core::SourceType::Text) {
        // Text configuration
        TextSourceConfigDialog configDialog(this);
        if (configDialog.exec() != QDialog::Accepted) {
            return;
        }
        
        QString name = makeUniqueSourceName(configDialog.sourceName(), m_currentScene->sources());
        QFont font = configDialog.font();
        int px = font.pixelSize();
        if (px <= 0) px = font.pointSize() > 0 ? static_cast<int>(font.pointSize() * 4.0 / 3.0) : 24;
        QMap<QString, QVariant> data;
        data["text"] = configDialog.text();
        data["font"] = font;
        data["color"] = configDialog.color();
        data["fontSize"] = px;
        auto source = Core::SourceFactory::create(type, name, data);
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
        
        QString name = makeUniqueSourceName(configDialog.sourceName(), m_currentScene->sources());
        QMap<QString, QVariant> data;
        data["color"] = configDialog.color();
        auto source = Core::SourceFactory::create(type, name, data);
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
        m_currentScene->removeSource(source->id());  // destroy() stops capture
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
    onShowProperties();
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
        if (ok && !newName.isEmpty() && newName.trimmed() != source->name()) {
            QString uniqueName = makeUniqueSourceName(newName.trimmed(), m_currentScene->sources(), source->id());
            source->setName(uniqueName);
            refresh();
        }
    });
    
    // Duplicate
    QAction* duplicateAction = menu.addAction("Duplicate");
    duplicateAction->setShortcut(QKeySequence("Ctrl+D"));
    connect(duplicateAction, &QAction::triggered, this, [this, source]() {
        if (!m_currentScene) return;
        
        QString copyName = makeUniqueSourceName(source->name() + " Copy", m_currentScene->sources());
        QMap<QString, QVariant> data;
        for (auto it = source->allData().constBegin(); it != source->allData().constEnd(); ++it) {
            if (it.key() != QStringLiteral("captureId")) data[it.key()] = it.value();
        }
        auto newSource = Core::SourceFactory::create(source->type(), copyName, data);
        newSource->setBounds(source->bounds().adjusted(20, 20, 20, 20));
        newSource->setOpacity(source->opacity());
        newSource->setVisible(source->isVisible());
        newSource->setLocked(source->isLocked());
        m_currentScene->addSource(newSource);  // init() starts capture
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
    
    // Filters (open source properties where the Filters tab is available for video/screen)
    QAction* filtersAction = menu.addAction("Filters...");
    const bool hasVideoFilters = source->type() == Core::SourceType::VideoCapture ||
                                 source->type() == Core::SourceType::ScreenCapture;
    filtersAction->setEnabled(hasVideoFilters);
    if (!hasVideoFilters) {
        filtersAction->setToolTip("Available for Camera and Screen sources");
    }
    connect(filtersAction, &QAction::triggered, this, &SourcePanel::onShowProperties);
    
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
        case Core::SourceType::Media: return "Media";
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
    
    SourcePropertiesDialog dialog(source, m_currentScene, this);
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
