#pragma once

#include <QSplashScreen>
#include <QProgressBar>
#include <QLabel>

namespace UI {

/**
 * @brief Professional splash screen shown during application startup
 */
class SplashScreen : public QSplashScreen {
    Q_OBJECT

public:
    explicit SplashScreen(QWidget* parent = nullptr);
    void setProgress(int percent);
    void setMessage(const QString& message);

private:
    QProgressBar* m_progressBar = nullptr;
    QLabel* m_messageLabel = nullptr;
};

} // namespace UI
