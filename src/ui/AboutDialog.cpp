#include "AboutDialog.h"
#include <QVBoxLayout>
#include <QLabel>
#include <QDialogButtonBox>
#include <QFont>
#include <QFrame>

namespace UI {

AboutDialog::AboutDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("About OBX LIVESTREAM");
    setFixedSize(480, 420);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    QVBoxLayout* lay = new QVBoxLayout(this);
    lay->setSpacing(16);
    lay->setContentsMargins(32, 28, 32, 24);

    QLabel* titleLabel = new QLabel("OBX LIVESTREAM");
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(22);
    titleFont.setWeight(QFont::Bold);
    titleLabel->setFont(titleFont);
    titleLabel->setStyleSheet("color: #bb9af7;");
    titleLabel->setAlignment(Qt::AlignCenter);
    lay->addWidget(titleLabel);

    QLabel* versionLabel = new QLabel("Version 1.0.0");
    versionLabel->setStyleSheet("color: #7aa2f7; font-size: 12px;");
    versionLabel->setAlignment(Qt::AlignCenter);
    lay->addWidget(versionLabel);

    QLabel* taglineLabel = new QLabel("Professional Broadcast Studio");
    taglineLabel->setStyleSheet("color: #c0caf5; font-size: 13px; margin-top: 4px;");
    taglineLabel->setAlignment(Qt::AlignCenter);
    taglineLabel->setWordWrap(true);
    lay->addWidget(taglineLabel);

    QFrame* line = new QFrame();
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    line->setStyleSheet("color: #414868; margin: 8px 0;");
    lay->addWidget(line);

    QLabel* descLabel = new QLabel(
        "Enterprise-grade live streaming and recording software for "
        "broadcasters, content creators, and professional studios.\n\n"
        "• Studio Mode with Preview/Program workflow\n"
        "• Unlimited scenes with custom transitions\n"
        "• Multi-source composition (Camera, Screen, Media, Image, Text)\n"
        "• Lower thirds and graphics overlays\n"
        "• RTMP streaming to YouTube, Twitch, Facebook\n"
        "• Broadcast-quality recording (H.264, H.265, ProRes)\n"
        "• Advanced audio mixer with ducking\n"
        "• Auto-scene switcher"
    );
    descLabel->setStyleSheet("color: #a9b1d6; font-size: 11px; line-height: 1.5;");
    descLabel->setWordWrap(true);
    descLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    lay->addWidget(descLabel, 1);

    QLabel* techLabel = new QLabel("Built with Qt 6 • FFmpeg • OpenGL");
    techLabel->setStyleSheet("color: #565f89; font-size: 10px;");
    techLabel->setAlignment(Qt::AlignCenter);
    lay->addWidget(techLabel);

    QDialogButtonBox* bbox = new QDialogButtonBox(QDialogButtonBox::Ok);
    connect(bbox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    lay->addWidget(bbox);
}

} // namespace UI
