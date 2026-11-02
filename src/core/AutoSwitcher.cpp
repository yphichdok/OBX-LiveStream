#include "AutoSwitcher.h"
#include <QDebug>
#include <QUuid>
#include <QCursor>
#include <QGuiApplication>
#include <QScreen>

namespace Core {

//=============================================================================
// SwitchRule Implementation
//=============================================================================

SwitchRule::SwitchRule(SwitchRuleType type, const QString& targetSceneId)
    : m_type(type)
    , m_id(QUuid::createUuid().toString(QUuid::WithoutBraces))
    , m_targetSceneId(targetSceneId)
{
}

void SwitchRule::setParameter(const QString& key, const QVariant& value) {
    m_parameters[key] = value;
}

QVariant SwitchRule::parameter(const QString& key) const {
    return m_parameters.value(key);
}

bool SwitchRule::evaluate() const {
    if (!m_enabled) {
        return false;
    }
    
    // Placeholder evaluation logic
    // Actual evaluation would check system state
    return false;
}

//=============================================================================
// EventMonitor Implementation (stub)
//=============================================================================

class AutoSwitcher::EventMonitor {
public:
    void start() {}
    void stop() {}
    QPoint getMousePosition() const {
        return QCursor::pos();
    }
    int getCurrentDisplay() const {
        QPoint pos = QCursor::pos();
        const auto screens = QGuiApplication::screens();
        for (int i = 0; i < screens.size(); ++i) {
            if (screens[i]->geometry().contains(pos)) {
                return i;
            }
        }
        return 0;
    }
};

//=============================================================================
// AutoSwitcher Implementation
//=============================================================================

AutoSwitcher::AutoSwitcher(QObject* parent)
    : QObject(parent)
    , m_eventMonitor(std::make_unique<EventMonitor>())
{
    // Setup timers
    m_checkTimer = new QTimer(this);
    connect(m_checkTimer, &QTimer::timeout, this, &AutoSwitcher::checkRules);
    
    m_inactivityTimer = new QTimer(this);
    m_inactivityTimer->setSingleShot(true);
    connect(m_inactivityTimer, &QTimer::timeout, this, &AutoSwitcher::onMouseIdle);
    
    m_cycleTimer = new QTimer(this);
    connect(m_cycleTimer, &QTimer::timeout, this, &AutoSwitcher::onCycleTimeout);
}

AutoSwitcher::~AutoSwitcher() {
    stopMonitoring();
}

void AutoSwitcher::setEnabled(bool enabled) {
    if (m_enabled == enabled) {
        return;
    }
    
    m_enabled = enabled;
    
    if (m_enabled) {
        startMonitoring();
    } else {
        stopMonitoring();
    }
    
    qDebug() << "AutoSwitcher:" << (m_enabled ? "enabled" : "disabled");
}

void AutoSwitcher::setCycleEnabled(bool enabled) {
    if (m_cycleEnabled == enabled) {
        return;
    }
    
    m_cycleEnabled = enabled;
    
    if (m_enabled && m_cycleEnabled) {
        m_cycleTimer->start(m_cycleInterval * 1000);
    } else {
        m_cycleTimer->stop();
    }
    
    qDebug() << "AutoSwitcher Cycle:" << (m_cycleEnabled ? "enabled" : "disabled") 
             << "Interval:" << m_cycleInterval << "s";
}

void AutoSwitcher::addRule(std::shared_ptr<SwitchRule> rule) {
    if (!rule) {
        return;
    }
    
    m_rules.append(rule);
    qDebug() << "AutoSwitcher: added rule" << rule->id();
}

void AutoSwitcher::removeRule(const QString& ruleId) {
    for (int i = 0; i < m_rules.size(); ++i) {
        if (m_rules[i]->id() == ruleId) {
            m_rules.removeAt(i);
            qDebug() << "AutoSwitcher: removed rule" << ruleId;
            return;
        }
    }
}

std::shared_ptr<SwitchRule> AutoSwitcher::getRule(const QString& ruleId) const {
    for (const auto& rule : m_rules) {
        if (rule->id() == ruleId) {
            return rule;
        }
    }
    return nullptr;
}

void AutoSwitcher::setAvailableScenes(const QList<std::shared_ptr<Scene>>& scenes) {
    m_availableScenes = scenes;
    qDebug() << "AutoSwitcher: available scenes set (" << scenes.size() << ")";
}

void AutoSwitcher::startMonitoring() {
    m_checkTimer->start(100);
    if (m_inactivityTimeout > 0) {
        m_inactivityTimer->start(m_inactivityTimeout * 1000);
    }
    m_eventMonitor->start();
    m_lastMousePos = m_eventMonitor->getMousePosition();
    if (m_cycleEnabled && m_cycleInterval > 0) {
        m_cycleTimer->start(m_cycleInterval * 1000);
    }
    qDebug() << "AutoSwitcher: monitoring started (inactivity:" << m_inactivityTimeout << "s, cycle:" << (m_cycleEnabled ? m_cycleInterval : 0) << "s)";
}

void AutoSwitcher::stopMonitoring() {
    m_checkTimer->stop();
    m_inactivityTimer->stop();
    m_cycleTimer->stop();
    m_eventMonitor->stop();
    
    qDebug() << "AutoSwitcher: monitoring stopped";
}

void AutoSwitcher::checkRules() {
    if (!m_enabled || m_overrideEnabled) {
        return;
    }
    
    // Check for mouse movement
    QPoint currentPos = m_eventMonitor->getMousePosition();
    if (currentPos != m_lastMousePos) {
        onMouseMoved();
        m_lastMousePos = currentPos;
    }
    
    // Evaluate all rules
    evaluateRules();
}

void AutoSwitcher::evaluateRules() {
    for (const auto& rule : m_rules) {
        if (!rule->isEnabled()) {
            continue;
        }
        
        bool triggered = false;
        
        switch (rule->type()) {
            case SwitchRuleType::MouseMonitor: {
                // Check if mouse moved to different monitor
                int currentDisplay = m_eventMonitor->getCurrentDisplay();
                int ruleDisplay = rule->parameter("displayId").toInt();
                if (currentDisplay == ruleDisplay) {
                    triggered = true;
                }
                break;
            }
            
            case SwitchRuleType::Inactivity:
                // Handled by timer
                break;
                
            case SwitchRuleType::ActiveWindow:
                // TODO: Check active window
                break;
                
            case SwitchRuleType::Hotkey:
                // TODO: Check hotkey state
                break;
                
            case SwitchRuleType::Custom:
                triggered = rule->evaluate();
                break;
                
            default:
                break;
        }
        
        if (triggered) {
            QString targetSceneId = rule->targetSceneId();
            if (targetSceneId != m_currentSceneId) {
                emit switchToScene(targetSceneId, "Rule triggered: " + rule->id());
                emit ruleTriggered(rule->id());
                qDebug() << "AutoSwitcher: triggered rule" << rule->id() 
                         << "-> switch to" << targetSceneId;
            }
        }
    }
}

void AutoSwitcher::onMouseMoved() {
    // Reset inactivity timer
    m_inactivityTimer->stop();
    m_inactivityTimer->start(m_inactivityTimeout * 1000);
}

void AutoSwitcher::onMouseIdle() {
    if (!m_enabled || m_overrideEnabled || m_availableScenes.isEmpty()) {
        return;
    }
    QString targetSceneId;
    QString matchedRuleId;
    for (const auto& rule : m_rules) {
        if (rule->isEnabled() && rule->type() == SwitchRuleType::Inactivity) {
            targetSceneId = rule->targetSceneId();
            matchedRuleId = rule->id();
            break;
        }
    }
    if (targetSceneId.isEmpty()) {
        targetSceneId = m_availableScenes.first()->id();
    }
    if (targetSceneId != m_currentSceneId) {
        emit switchToScene(targetSceneId, "Inactivity timeout");
        if (!matchedRuleId.isEmpty()) {
            emit ruleTriggered(matchedRuleId);
        }
        qDebug() << "AutoSwitcher: inactivity timeout -> switch to" << targetSceneId;
    }
}

void AutoSwitcher::onCycleTimeout() {
    if (!m_enabled || m_overrideEnabled || !m_cycleEnabled || m_availableScenes.isEmpty()) {
        return;
    }
    
    // Find index of current scene
    int currentIndex = -1;
    for (int i = 0; i < m_availableScenes.size(); ++i) {
        if (m_availableScenes[i]->id() == m_currentSceneId) {
            currentIndex = i;
            break;
        }
    }
    
    // Switch to next scene (wrap around)
    int nextIndex = (currentIndex + 1) % m_availableScenes.size();
    QString nextSceneId = m_availableScenes[nextIndex]->id();
    
    if (nextSceneId != m_currentSceneId) {
        qInfo() << "AutoSwitcher: Cycling scene from" << m_currentSceneId << "to" << nextSceneId;
        emit switchToScene(nextSceneId, "Auto cycle");
        qDebug() << "AutoSwitcher: cycle timeout -> switch to" << nextSceneId;
    } else {
        qDebug() << "AutoSwitcher: cycle timeout, but next scene is the same as current:" << m_currentSceneId;
    }
}

} // namespace Core
