#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QPoint>
#include <QList>
#include <QMap>
#include <QVariant>
#include <memory>
#include "Scene.h"

namespace Core {

/**
 * @brief Rule types for automatic scene switching
 */
enum class SwitchRuleType {
    MouseMonitor,       // Switch when mouse moves to different monitor
    Inactivity,         // Switch after no mouse movement for X seconds
    ActiveWindow,       // Switch when specific window becomes active
    Hotkey,            // Switch on hotkey press
    TimeOfDay,         // Switch at specific time
    Cycle,             // Automatically cycle through scenes
    Custom             // Custom rule logic
};

/**
 * @brief Represents a single switching rule
 */
class SwitchRule {
public:
    SwitchRule(SwitchRuleType type, const QString& targetSceneId);
    
    SwitchRuleType type() const { return m_type; }
    QString targetSceneId() const { return m_targetSceneId; }
    QString id() const { return m_id; }
    
    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled) { m_enabled = enabled; }
    
    // Rule parameters
    void setParameter(const QString& key, const QVariant& value);
    QVariant parameter(const QString& key) const;
    
    // Evaluation
    bool evaluate() const;

private:
    SwitchRuleType m_type;
    QString m_id;
    QString m_targetSceneId;
    bool m_enabled = true;
    QMap<QString, QVariant> m_parameters;
    
    QString generateId() const;
};

/**
 * @brief Automatic scene switching logic
 * 
 * Monitors system events and switches scenes based on configurable rules:
 * - Mouse position/movement
 * - Active window
 * - Hotkeys
 * - Inactivity timeout
 * - Custom triggers
 */
class AutoSwitcher : public QObject {
    Q_OBJECT

public:
    explicit AutoSwitcher(QObject* parent = nullptr);
    ~AutoSwitcher();

    /**
     * @brief Enable/disable auto switching
     */
    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    /**
     * @brief Add a switching rule
     */
    void addRule(std::shared_ptr<SwitchRule> rule);

    /**
     * @brief Remove a rule by ID
     */
    void removeRule(const QString& ruleId);

    /**
     * @brief Get all rules
     */
    QList<std::shared_ptr<SwitchRule>> rules() const { return m_rules; }

    /**
     * @brief Get rule by ID
     */
    std::shared_ptr<SwitchRule> getRule(const QString& ruleId) const;

    /**
     * @brief Set available scenes for switching
     */
    void setAvailableScenes(const QList<std::shared_ptr<Scene>>& scenes);

    /**
     * @brief Set current active scene
     */
    void setCurrentScene(const QString& sceneId) { m_currentSceneId = sceneId; }
    QString currentScene() const { return m_currentSceneId; }

    /**
     * @brief Set inactivity timeout (seconds)
     */
    void setInactivityTimeout(int seconds) { m_inactivityTimeout = seconds; }
    int inactivityTimeout() const { return m_inactivityTimeout; }

    /**
     * @brief Set cycle interval (seconds)
     */
    void setCycleInterval(int seconds) { m_cycleInterval = seconds; }
    int cycleInterval() const { return m_cycleInterval; }

    /**
     * @brief Enable/disable automatic scene cycling
     */
    void setCycleEnabled(bool enabled);
    bool isCycleEnabled() const { return m_cycleEnabled; }

    /**
     * @brief Manual override - temporarily disable auto switching
     */
    void setOverrideEnabled(bool enabled) { m_overrideEnabled = enabled; }
    bool isOverrideEnabled() const { return m_overrideEnabled; }

signals:
    /**
     * @brief Emitted when auto switcher wants to change scene
     */
    void switchToScene(const QString& sceneId, const QString& reason);

    /**
     * @brief Emitted when a rule is triggered
     */
    void ruleTriggered(const QString& ruleId);

private slots:
    void checkRules();
    void onMouseMoved();
    void onMouseIdle();
    void onCycleTimeout();

private:
    bool m_enabled = false;
    bool m_overrideEnabled = false;
    QString m_currentSceneId;
    QList<std::shared_ptr<SwitchRule>> m_rules;
    QList<std::shared_ptr<Scene>> m_availableScenes;
    
    // Monitoring
    QTimer* m_checkTimer = nullptr;
    QTimer* m_inactivityTimer = nullptr;
    int m_inactivityTimeout = 30;  // seconds
    QPoint m_lastMousePos;
    
    // Cycling
    QTimer* m_cycleTimer = nullptr;
    int m_cycleInterval = 5;      // seconds
    bool m_cycleEnabled = false;
    
    // Platform-specific event monitoring
    class EventMonitor;
    std::unique_ptr<EventMonitor> m_eventMonitor;
    
    void startMonitoring();
    void stopMonitoring();
    void evaluateRules();
};

} // namespace Core
