#include "SourceListWidget.h"
#include "AppIcons.h"
#include "AppStyle.h"
#include <QFontMetrics>

namespace UI {

SourceListItemWidget::SourceListItemWidget(std::shared_ptr<Core::Source> source, QWidget* parent)
    : QWidget(parent)
    , m_source(source)
{
    setupUI();
}

void SourceListItemWidget::setupUI() {
    setMinimumHeight(Layout::PanelListItemHeight);
    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(Layout::ListItemPadding, Layout::ListItemPadding / 2, Layout::ListItemPadding, Layout::ListItemPadding / 2);
    layout->setSpacing(Layout::ListItemSpacing);
    layout->setAlignment(Qt::AlignVCenter);

    m_nameLabel = new QLabel(getTypeEmoji() + " " + m_source->name());
    m_nameLabel->setObjectName(PanelObjectNames::PanelListItemLabel);
    m_nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->addWidget(m_nameLabel, 1);

    m_visibilityButton = new QPushButton();
    m_visibilityButton->setObjectName(PanelObjectNames::PanelListItemIconBtn);
    m_visibilityButton->setIcon(m_source->isVisible() ? AppIcons::eye() : AppIcons::eyeOff());
    m_visibilityButton->setIconSize(QSize(18, 18));
    m_visibilityButton->setFixedSize(30, 30);
    m_visibilityButton->setFlat(true);
    m_visibilityButton->setToolTip(m_source->isVisible() ? "Hide source" : "Show source");
    connect(m_visibilityButton, &QPushButton::clicked, this, [this]() {
        bool newState = !m_source->isVisible();
        m_source->setVisible(newState);
        emit visibilityToggled(m_source->id(), newState);
        updateDisplay();
    });
    layout->addWidget(m_visibilityButton);
    
    m_lockButton = new QPushButton();
    m_lockButton->setObjectName(PanelObjectNames::PanelListItemIconBtn);
    m_lockButton->setIcon(m_source->isLocked() ? AppIcons::lock() : AppIcons::unlock());
    m_lockButton->setIconSize(QSize(18, 18));
    m_lockButton->setFixedSize(30, 30);
    m_lockButton->setFlat(true);
    m_lockButton->setToolTip(m_source->isLocked() ? "Unlock source" : "Lock source");
    connect(m_lockButton, &QPushButton::clicked, this, [this]() {
        bool newState = !m_source->isLocked();
        m_source->setLocked(newState);
        emit lockToggled(m_source->id(), newState);
        updateDisplay();
    });
    layout->addWidget(m_lockButton);

    adjustNameFontToFit();
}

void SourceListItemWidget::updateDisplay() {
    // Update name label
    QString displayName = getTypeEmoji() + " " + m_source->name();
    m_nameLabel->setText(displayName);
    adjustNameFontToFit();
    
    m_visibilityButton->setIcon(m_source->isVisible() ? AppIcons::eye() : AppIcons::eyeOff());
    m_visibilityButton->setToolTip(m_source->isVisible() ? "Hide source" : "Show source");
    
    // Update lock button
    m_lockButton->setIcon(m_source->isLocked() ? AppIcons::lock() : AppIcons::unlock());
    m_lockButton->setToolTip(m_source->isLocked() ? "Unlock source" : "Lock source");
    
    // Update styling based on state (muted = theme textMuted; else use global theme)
    if (!m_source->isVisible()) {
        QString mutedColor = UI::StyleManager::currentColors().textMuted;
        m_nameLabel->setStyleSheet(QString("QLabel#panelListItemLabel { color: %1; }").arg(mutedColor));
    } else {
        m_nameLabel->setStyleSheet(QString());
    }
    
    if (m_source->isLocked()) {
        QFont font = m_nameLabel->font();
        font.setItalic(true);
        m_nameLabel->setFont(font);
    } else {
        QFont font = m_nameLabel->font();
        font.setItalic(false);
        m_nameLabel->setFont(font);
    }
}

void SourceListItemWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    adjustNameFontToFit();
}

void SourceListItemWidget::adjustNameFontToFit() {
    if (!m_nameLabel || !m_source || m_adjustingNameFont) {
        return;
    }
    m_adjustingNameFont = true;

    const QString displayName = getTypeEmoji() + " " + m_source->name();
    if (displayName.isEmpty()) {
        return;
    }

    QFont font = m_nameLabel->font();
    int startPx = 14;
    const int minPx = 9;

    // Keep room for eye/lock icon buttons and paddings.
    int availableWidth = width() - 92;
    availableWidth = qMax(40, availableWidth);

    int targetPx = minPx;
    for (int px = startPx; px >= minPx; --px) {
        font.setPixelSize(px);
        QFontMetrics fm(font);
        if (fm.horizontalAdvance(displayName) <= availableWidth) {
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

QString SourceListItemWidget::getTypeEmoji() const {
    switch (m_source->type()) {
        case Core::SourceType::VideoCapture: return "📹";
        case Core::SourceType::ScreenCapture: return "🖥️";
        case Core::SourceType::Image: return "🖼️";
        case Core::SourceType::Media: return "🎬";
        case Core::SourceType::Text: return "📝";
        case Core::SourceType::Color: return "🎨";
        default: return "";
    }
}

} // namespace UI
