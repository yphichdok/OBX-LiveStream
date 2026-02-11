#pragma once

#include <QWidget>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QListWidget>
#include <QResizeEvent>
#include <memory>
#include "../core/Scene.h"

namespace UI {

/**
 * @brief Custom widget for source list items with inline controls
 * 
 * Each item shows:
 * - Source type icon and name
 * - Visibility toggle button (eye icon)
 * - Lock toggle button (padlock icon)
 */
class SourceListItemWidget : public QWidget {
    Q_OBJECT

public:
    SourceListItemWidget(std::shared_ptr<Core::Source> source, QWidget* parent = nullptr);
    
    std::shared_ptr<Core::Source> source() const { return m_source; }
    void updateDisplay();

signals:
    void visibilityToggled(const QString& sourceId, bool visible);
    void lockToggled(const QString& sourceId, bool locked);

private:
    std::shared_ptr<Core::Source> m_source;
    QLabel* m_nameLabel = nullptr;
    QPushButton* m_visibilityButton = nullptr;
    QPushButton* m_lockButton = nullptr;
    bool m_adjustingNameFont = false;
    
    void setupUI();
    QString getTypeEmoji() const;
    void adjustNameFontToFit();
    void resizeEvent(QResizeEvent* event) override;
};

} // namespace UI
