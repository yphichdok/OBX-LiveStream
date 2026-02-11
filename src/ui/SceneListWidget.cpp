#include "SceneListWidget.h"
#include "AppIcons.h"
#include "AppStyle.h"
#include <QMouseEvent>
#include <QKeyEvent>
#include <QFontMetrics>

namespace UI {

SceneListItemWidget::SceneListItemWidget(std::shared_ptr<Core::Scene> scene, QWidget* parent)
    : QWidget(parent)
    , m_scene(scene)
{
    setupUI();
}

void SceneListItemWidget::setupUI() {
    setMinimumHeight(Layout::PanelListItemHeight);
    setMinimumWidth(120);
    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(Layout::ListItemPadding, Layout::ListItemPadding / 2, Layout::ListItemPadding, Layout::ListItemPadding / 2);
    layout->setSpacing(Layout::ListItemSpacing);
    layout->setAlignment(Qt::AlignVCenter);

    m_nameStack = new QStackedWidget(this);
    m_nameStack->setStyleSheet("QStackedWidget { background: transparent; border: none; }");
    m_nameLabel = new QLabel(m_scene->name());
    m_nameLabel->setObjectName(PanelObjectNames::PanelListItemLabel);
    m_nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_nameLabel->setMinimumWidth(60);
    m_nameStack->addWidget(m_nameLabel);

    m_renameEdit = new QLineEdit(this);
    m_renameEdit->setObjectName(PanelObjectNames::PanelListItemLabel);
    m_renameEdit->setMinimumWidth(60);
    m_renameEdit->setStyleSheet(
        "QLineEdit { background: transparent; border: 1px solid transparent; border-radius: 4px; padding: 0 6px; }"
        "QLineEdit:focus { border: 1px solid palette(highlight); }"
    );
    m_renameEdit->hide();
    connect(m_renameEdit, &QLineEdit::editingFinished, this, &SceneListItemWidget::commitInlineRename);
    connect(m_renameEdit, &QLineEdit::returnPressed, this, &SceneListItemWidget::commitInlineRename);
    m_renameEdit->installEventFilter(this);
    m_nameStack->addWidget(m_renameEdit);

    layout->addWidget(m_nameStack, 1);

    m_visibilityButton = new QPushButton();
    m_visibilityButton->setObjectName(PanelObjectNames::PanelListItemIconBtn);
    m_visibilityButton->setIcon(AppIcons::eye());
    m_visibilityButton->setIconSize(QSize(18, 18));
    m_visibilityButton->setFixedSize(30, 30);
    m_visibilityButton->setFlat(true);
    m_visibilityButton->setToolTip("Toggle scene visibility");
    connect(m_visibilityButton, &QPushButton::clicked, this, [this]() {
        // For scenes, visibility could control preview/program transition availability
        // For now, just emit signal
        emit visibilityToggled(m_scene->id(), true);
        updateDisplay();
    });
    layout->addWidget(m_visibilityButton);
    
    m_lockButton = new QPushButton();
    m_lockButton->setObjectName(PanelObjectNames::PanelListItemIconBtn);
    m_lockButton->setIcon(AppIcons::unlock());
    m_lockButton->setIconSize(QSize(18, 18));
    m_lockButton->setFixedSize(30, 30);
    m_lockButton->setFlat(true);
    m_lockButton->setToolTip("Lock scene to prevent editing");
    connect(m_lockButton, &QPushButton::clicked, this, [this]() {
        // Toggle lock state
        // Note: Scene class doesn't have lock yet, would need to add it similar to Source
        emit lockToggled(m_scene->id(), true);
        updateDisplay();
    });
    layout->addWidget(m_lockButton);

    adjustNameFontToFit();
}

void SceneListItemWidget::updateDisplay() {
    if (m_nameStack->currentWidget() != m_renameEdit) {
        m_nameLabel->setText(m_scene->name());
        adjustNameFontToFit();
    }
    // For future: update button states based on scene lock/visibility states
    // Currently scenes don't have these properties, but buttons are ready
}

void SceneListItemWidget::startInlineRename() {
    m_renameEdit->setText(m_scene->name());
    m_renameEdit->selectAll();
    m_nameStack->setCurrentWidget(m_renameEdit);
    m_renameEdit->setFont(m_nameLabel->font());
    m_renameEdit->setFocus(Qt::MouseFocusReason);
}

void SceneListItemWidget::commitInlineRename() {
    if (m_nameStack->currentWidget() != m_renameEdit) {
        return;
    }
    QString newName = m_renameEdit->text().trimmed();
    m_nameStack->setCurrentWidget(m_nameLabel);
    m_renameEdit->clearFocus();
    if (!newName.isEmpty() && newName != m_scene->name()) {
        m_nameLabel->setText(newName);
        emit renameRequested(m_scene->id(), newName);
    } else {
        m_nameLabel->setText(m_scene->name());
    }
}

void SceneListItemWidget::cancelInlineRename() {
    if (m_nameStack->currentWidget() != m_renameEdit) {
        return;
    }
    m_nameStack->setCurrentWidget(m_nameLabel);
    m_renameEdit->clearFocus();
    m_renameEdit->setText(m_scene->name());
}

bool SceneListItemWidget::eventFilter(QObject* obj, QEvent* event) {
    if (obj == m_renameEdit && event->type() == QEvent::KeyPress) {
        auto* keyEvent = static_cast<QKeyEvent*>(event);
        if (keyEvent->key() == Qt::Key_Escape) {
            cancelInlineRename();
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}

void SceneListItemWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        // Only start rename when double-clicking on the name area (left part of the row)
        if (m_nameStack->geometry().contains(event->pos())) {
            startInlineRename();
            event->accept();
            return;
        }
    }
    QWidget::mouseDoubleClickEvent(event);
}

void SceneListItemWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    adjustNameFontToFit();
}

void SceneListItemWidget::adjustNameFontToFit() {
    if (!m_nameLabel || m_adjustingNameFont) {
        return;
    }
    m_adjustingNameFont = true;

    const QString text = m_scene ? m_scene->name() : m_nameLabel->text();
    if (text.isEmpty()) {
        m_adjustingNameFont = false;
        return;
    }

    QFont font = m_nameLabel->font();
    int startPx = 14;
    const int minPx = 9;

    int availableWidth = m_nameStack ? m_nameStack->width() - 12 : width() - 12;
    availableWidth = qMax(40, availableWidth);

    int targetPx = minPx;
    for (int px = startPx; px >= minPx; --px) {
        font.setPixelSize(px);
        QFontMetrics fm(font);
        if (fm.horizontalAdvance(text) <= availableWidth) {
            targetPx = px;
            break;
        }
    }

    const int currentPx = m_nameLabel->font().pixelSize() > 0 ? m_nameLabel->font().pixelSize() : startPx;
    if (currentPx != targetPx) {
        font.setPixelSize(targetPx);
        m_nameLabel->setFont(font);
    }
    m_adjustingNameFont = false;
}

} // namespace UI
