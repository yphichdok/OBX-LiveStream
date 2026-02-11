#pragma once

#include <QDialog>

namespace UI {

/**
 * @brief Professional About dialog for commercial-grade presentation
 */
class AboutDialog : public QDialog {
    Q_OBJECT

public:
    explicit AboutDialog(QWidget* parent = nullptr);
};

} // namespace UI
