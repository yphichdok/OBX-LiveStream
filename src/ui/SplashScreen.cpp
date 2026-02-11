#include "SplashScreen.h"
#include <QApplication>
#include <QFont>
#include <QPainter>

namespace UI {

static QPixmap createSplashPixmap() {
    const int w = 480;
    const int h = 320;
    QPixmap pixmap(w, h);
    pixmap.fill(Qt::transparent);

    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    QLinearGradient bgGrad(0, 0, w, h);
    bgGrad.setColorAt(0, QColor(15, 17, 26));
    bgGrad.setColorAt(0.5, QColor(26, 28, 59));
    bgGrad.setColorAt(1, QColor(15, 17, 26));
    p.fillRect(0, 0, w, h, bgGrad);

    QPen borderPen(QColor(65, 72, 104), 2);
    p.setPen(borderPen);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(2, 2, w - 4, h - 4, 12, 12);

    QFont titleFont("SF Pro Display", 28, QFont::Bold);
    if (titleFont.family() != "SF Pro Display") titleFont = QFont("Helvetica Neue", 28, QFont::Bold);
    p.setFont(titleFont);
    p.setPen(QColor(187, 154, 247));
    p.drawText(QRect(0, 70, w, 50), Qt::AlignCenter, "OBX LIVESTREAM");

    p.setFont(QFont("Helvetica Neue", 12));
    p.setPen(QColor(192, 202, 245));
    p.drawText(QRect(0, 125, w, 24), Qt::AlignCenter, "Professional Broadcast Studio");

    p.setFont(QFont("Helvetica Neue", 10));
    p.setPen(QColor(126, 162, 247));
    p.drawText(QRect(0, 155, w, 20), Qt::AlignCenter, "Version 1.0.0");

    p.end();
    return pixmap;
}

SplashScreen::SplashScreen(QWidget* parent)
    : QSplashScreen(createSplashPixmap(), Qt::SplashScreen | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
{
    const int w = 480;
    const int h = 320;

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setFixedSize(w - 60, 8);
    m_progressBar->setTextVisible(false);
    m_progressBar->setStyleSheet(
        "QProgressBar { background: rgba(36, 40, 59, 0.8); border: none; border-radius: 4px; } "
        "QProgressBar::chunk { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #7aa2f7, stop:1 #bb9af7); border-radius: 4px; }"
    );
    m_progressBar->move(30, h - 40);

    QFont msgFont("Helvetica Neue", 9);
    m_messageLabel = new QLabel("Initializing...", this);
    m_messageLabel->setFont(msgFont);
    m_messageLabel->setStyleSheet("color: #565f89; background: transparent;");
    m_messageLabel->setAlignment(Qt::AlignCenter);
    m_messageLabel->setGeometry(0, h - 70, w, 22);
}

void SplashScreen::setProgress(int percent) {
    if (m_progressBar) {
        m_progressBar->setValue(qBound(0, percent, 100));
        QApplication::processEvents();
    }
}

void SplashScreen::setMessage(const QString& message) {
    if (m_messageLabel)
        m_messageLabel->setText(message);
    QApplication::processEvents();
}

} // namespace UI
