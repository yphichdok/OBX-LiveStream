#include "StudioModeWidget.h"
#include "PreviewWidget.h"
#include "InteractivePreviewWidget.h"
#include "AppStyle.h"
#include <QGroupBox>
#include <QFrame>
#include <QSettings>
#include <QActionGroup>

namespace UI {

StudioModeWidget::StudioModeWidget(QWidget* parent)
    : QWidget(parent)
{
    setupUI();
}

StudioModeWidget::~StudioModeWidget() = default;

void StudioModeWidget::setupUI() {
    QHBoxLayout* mainLayout = new QHBoxLayout(this);
    mainLayout->setSpacing(8);
    mainLayout->setContentsMargins(8, 8, 8, 8);
    
    // Left: Preview Monitor
    QVBoxLayout* previewLayout = new QVBoxLayout();
    previewLayout->setSpacing(8);
    
    m_previewLabel = new QLabel("PREVIEW");
    m_previewLabel->setAlignment(Qt::AlignCenter);
    m_previewLabel->setFixedHeight(36);
    m_previewLabel->setStyleSheet(
        "QLabel { "
        "  background: #24283b; "
        "  color: #9ece6a; "
        "  font-weight: 600; "
        "  font-size: 12px; "
        "  padding: 6px 8px; "
        "  border: 1px solid #414868; "
        "  border-radius: 6px; "
        "}"
    );
    previewLayout->addWidget(m_previewLabel);
    
    m_previewMonitor = new InteractivePreviewWidget(this);
    m_previewMonitor->setMinimumSize(480, 270);
    m_previewMonitor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_previewMonitor->setInteractive(true);
    previewLayout->addWidget(m_previewMonitor, 1);
    
    // Connect interactive signals
    connect(m_previewMonitor, &InteractivePreviewWidget::sourceSelected,
            this, &StudioModeWidget::sourceSelected);
    connect(m_previewMonitor, &InteractivePreviewWidget::sourceBoundsChanged,
            this, &StudioModeWidget::sourceBoundsChanged);
    
    mainLayout->addLayout(previewLayout, 1);

    // Center: Transition panel (nicer container + main button + 3-dots menu)
    QFrame* transitionFrame = new QFrame(this);
    transitionFrame->setObjectName("transitionFrame");
    transitionFrame->setStyleSheet(
        "#transitionFrame { "
        "  background: #24283b; "
        "  border: 1px solid #414868; "
        "  border-radius: 12px; "
        "  min-width: 120px; "
        "}"
    );
    QVBoxLayout* controlsLayout = new QVBoxLayout(transitionFrame);
    controlsLayout->setSpacing(10);
    controlsLayout->setContentsMargins(16, 20, 16, 16);
    controlsLayout->addStretch();

    // Main transition button — primary action
    m_transitionButton = new QPushButton(this);
    m_transitionButton->setText("▶\nGO LIVE");
    m_transitionButton->setFixedSize(88, 88);
    m_transitionButton->setCursor(Qt::PointingHandCursor);
    m_transitionButton->setStyleSheet(
        "QPushButton { "
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, "
        "    stop:0 #3b4261, stop:1 #24283b); "
        "  color: #9ece6a; "
        "  font-weight: 700; "
        "  font-size: 13px; "
        "  letter-spacing: 0.5px; "
        "  border: 2px solid #414868; "
        "  border-radius: 44px; "
        "} "
        "QPushButton:hover { "
        "  background: qlineargradient(x1:0, y1:0, x2:0, y2:1, "
        "    stop:0 #414868, stop:1 #363b54); "
        "  border-color: #9ece6a; "
        "  color: #c0caf5; "
        "} "
        "QPushButton:pressed { "
        "  background: #9ece6a; "
        "  color: #1a1b26; "
        "  border-color: #9ece6a; "
        "}"
    );
    m_transitionButton->setToolTip("Transition Preview to Program (T)");
    connect(m_transitionButton, &QPushButton::clicked,
            this, &StudioModeWidget::transitionRequested);
    controlsLayout->addWidget(m_transitionButton, 0, Qt::AlignCenter);

    QLabel* shortcutLabel = new QLabel("T", this);
    shortcutLabel->setAlignment(Qt::AlignCenter);
    shortcutLabel->setStyleSheet("color: #565f89; font-size: 10px; font-weight: 600;");
    shortcutLabel->setToolTip("Keyboard shortcut");
    controlsLayout->addWidget(shortcutLabel, 0, Qt::AlignCenter);

    // 3-dots button — transition style menu
    m_transitionMenuButton = new QPushButton(this);
    m_transitionMenuButton->setText("⋮");
    m_transitionMenuButton->setFixedSize(36, 36);
    m_transitionMenuButton->setCursor(Qt::PointingHandCursor);
    m_transitionMenuButton->setStyleSheet(
        "QPushButton { "
        "  background: transparent; "
        "  color: #a9b1d6; "
        "  font-size: 18px; "
        "  font-weight: 600; "
        "  border: 1px solid #414868; "
        "  border-radius: 18px; "
        "} "
        "QPushButton:hover { "
        "  background: #414868; "
        "  color: #7aa2f7; "
        "  border-color: #565f89; "
        "} "
        "QPushButton:pressed { "
        "  background: #565f89; "
        "}"
    );
    m_transitionMenuButton->setToolTip("Transition style");
    m_transitionMenu = new QMenu(this);
    m_transitionMenu->setStyleSheet(
        "QMenu { background: #24283b; border: 1px solid #414868; border-radius: 8px; padding: 4px; } "
        "QMenu::item { padding: 8px 24px; border-radius: 4px; } "
        "QMenu::item:selected { background: #414868; color: #7aa2f7; } "
    );
    buildTransitionMenu();
    connect(m_transitionMenuButton, &QPushButton::clicked, this, [this]() {
        m_transitionMenu->popup(m_transitionMenuButton->mapToGlobal(QPoint(0, m_transitionMenuButton->height())));
    });
    controlsLayout->addWidget(m_transitionMenuButton, 0, Qt::AlignCenter);

    controlsLayout->addStretch();
    mainLayout->addWidget(transitionFrame, 0, Qt::AlignCenter);

    // Restore saved transition style
    QSettings s;
    int saved = s.value("studio/transitionStyle", 0).toInt();
    if (saved >= 0 && saved <= static_cast<int>(TransitionStyle::SlideRight))
        m_transitionStyle = static_cast<TransitionStyle>(saved);
    buildTransitionMenu();

    // Right: Program Monitor
    QVBoxLayout* programLayout = new QVBoxLayout();
    programLayout->setSpacing(8);
    
    m_programLabel = new QLabel("PROGRAM (Live)");
    m_programLabel->setAlignment(Qt::AlignCenter);
    m_programLabel->setFixedHeight(36);
    m_programLabel->setStyleSheet(
        "QLabel { "
        "  background: #24283b; "
        "  color: #f7768e; "
        "  font-weight: 600; "
        "  font-size: 12px; "
        "  padding: 6px 8px; "
        "  border: 1px solid #414868; "
        "  border-radius: 6px; "
        "}"
    );
    programLayout->addWidget(m_programLabel);
    
    m_programMonitor = new PreviewWidget(this);
    m_programMonitor->setMinimumSize(480, 270);
    m_programMonitor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    programLayout->addWidget(m_programMonitor, 1);
    
    mainLayout->addLayout(programLayout, 1);
}

void StudioModeWidget::setPreviewScene(std::shared_ptr<Core::Scene> scene) {
    m_previewScene = scene;
    m_previewMonitor->setScene(scene);
    
    if (scene) {
        m_previewLabel->setText(QString("PREVIEW: %1 - Click to Edit").arg(scene->name()));
    } else {
        m_previewLabel->setText("PREVIEW (No Scene)");
    }
    
    emit previewSceneChanged(scene);
}

void StudioModeWidget::setProgramScene(std::shared_ptr<Core::Scene> scene) {
    m_programScene = scene;
    
    if (scene) {
        m_programLabel->setText(QString("PROGRAM: %1").arg(scene->name()));
    } else {
        m_programLabel->setText("PROGRAM (No Scene)");
    }
}

void StudioModeWidget::updatePreviewFrame(const QImage& frame) {
    m_previewMonitor->updateFrame(frame);
}

void StudioModeWidget::updateProgramFrame(const QImage& frame) {
    m_programMonitor->updateFrame(frame);
}

void StudioModeWidget::buildTransitionMenu() {
    m_transitionMenu->clear();
    QActionGroup* group = new QActionGroup(this);
    group->setExclusive(true);
    auto addAction = [this, group](const QString& label, TransitionStyle style) {
        QAction* a = m_transitionMenu->addAction(label);
        a->setCheckable(true);
        a->setChecked(m_transitionStyle == style);
        a->setData(static_cast<int>(style));
        group->addAction(a);
    };
    addAction("Cut", TransitionStyle::Cut);
    addAction("Fade", TransitionStyle::Fade);
    addAction("Wipe Left", TransitionStyle::WipeLeft);
    addAction("Wipe Right", TransitionStyle::WipeRight);
    addAction("Slide Left", TransitionStyle::SlideLeft);
    addAction("Slide Right", TransitionStyle::SlideRight);
    connect(group, &QActionGroup::triggered, this, &StudioModeWidget::onTransitionStyleTriggered);
}

void StudioModeWidget::onTransitionStyleTriggered(QAction* action) {
    if (!action) return;
    bool ok = false;
    int v = action->data().toInt(&ok);
    if (!ok) return;
    setTransitionStyle(static_cast<TransitionStyle>(v));
}

void StudioModeWidget::setTransitionStyle(TransitionStyle style) {
    if (m_transitionStyle == style) return;
    m_transitionStyle = style;
    buildTransitionMenu(); // refresh checkmarks
    QSettings s;
    s.setValue("studio/transitionStyle", static_cast<int>(style));
    emit transitionStyleChanged(style);
}

} // namespace UI
