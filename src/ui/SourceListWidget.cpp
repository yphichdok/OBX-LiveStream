#include "SourceListWidget.h"
#include "AppIcons.h"

namespace UI {

SourceListItemWidget::SourceListItemWidget(std::shared_ptr<Core::Source> source, QWidget* parent)
    : QWidget(parent)
    , m_source(source)
{
    setupUI();
}

void SourceListItemWidget::setupUI() {
    setFixedHeight(36);
    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 0, 6, 0);
    layout->setSpacing(6);
    layout->setAlignment(Qt::AlignVCenter);

    m_nameLabel = new QLabel(getTypeEmoji() + " " + m_source->name());
    m_nameLabel->setStyleSheet("QLabel { padding: 0 4px; }");
    m_nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->addWidget(m_nameLabel, 1);

    m_visibilityButton = new QPushButton();
    m_visibilityButton->setIcon(m_source->isVisible() ? AppIcons::eye() : AppIcons::eyeOff());
    m_visibilityButton->setIconSize(QSize(18, 18));
    m_visibilityButton->setFixedSize(28, 28);
    m_visibilityButton->setFlat(true);
    m_visibilityButton->setToolTip(m_source->isVisible() ? "Hide source" : "Show source");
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
        bool newState = !m_source->isVisible();
        m_source->setVisible(newState);
        emit visibilityToggled(m_source->id(), newState);
        updateDisplay();
    });
    layout->addWidget(m_visibilityButton);
    
    m_lockButton = new QPushButton();
    m_lockButton->setIcon(m_source->isLocked() ? AppIcons::lock() : AppIcons::unlock());
    m_lockButton->setIconSize(QSize(18, 18));
    m_lockButton->setFixedSize(28, 28);
    m_lockButton->setFlat(true);
    m_lockButton->setToolTip(m_source->isLocked() ? "Unlock source" : "Lock source");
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
        bool newState = !m_source->isLocked();
        m_source->setLocked(newState);
        emit lockToggled(m_source->id(), newState);
        updateDisplay();
    });
    layout->addWidget(m_lockButton);
}

void SourceListItemWidget::updateDisplay() {
    // Update name label
    QString displayName = getTypeEmoji() + " " + m_source->name();
    m_nameLabel->setText(displayName);
    
    m_visibilityButton->setIcon(m_source->isVisible() ? AppIcons::eye() : AppIcons::eyeOff());
    m_visibilityButton->setToolTip(m_source->isVisible() ? "Hide source" : "Show source");
    
    // Update lock button
    m_lockButton->setIcon(m_source->isLocked() ? AppIcons::lock() : AppIcons::unlock());
    m_lockButton->setToolTip(m_source->isLocked() ? "Unlock source" : "Lock source");
    
    // Update styling based on state
    if (!m_source->isVisible()) {
        m_nameLabel->setStyleSheet("QLabel { color: #888; padding: 2px; }");
    } else {
        m_nameLabel->setStyleSheet("QLabel { padding: 2px; }");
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

QString SourceListItemWidget::getTypeEmoji() const {
    switch (m_source->type()) {
        case Core::SourceType::VideoCapture: return "📹";
        case Core::SourceType::ScreenCapture: return "🖥️";
        case Core::SourceType::Image: return "🖼️";
        case Core::SourceType::Text: return "📝";
        case Core::SourceType::Color: return "🎨";
        default: return "";
    }
}

} // namespace UI
