#pragma once

#include <QIcon>
#include <QStyle>
#include <QApplication>
#include <QFile>
#include <QImage>
#include <QPixmap>
#include <QPainter>
#include <QSvgRenderer>

namespace UI {

/**
 * Central icon provider for a consistent, professional look.
 * Uses bundled SVG icons; eye/lock are rendered with explicit color so they are always visible.
 */
namespace AppIcons {

/** Renders an SVG from resource with explicit color (replaces currentColor) so icon is always visible. */
inline QIcon svgIconWithColor(const QString& resourcePath, const QString& colorHex, int size = 24) {
    QFile f(resourcePath);
    if (!f.open(QIODevice::ReadOnly)) return QIcon(resourcePath);
    QByteArray data = f.readAll();
    f.close();
    QString svg = QString::fromUtf8(data);
    svg.replace(QLatin1String("currentColor"), colorHex);
    QSvgRenderer renderer(svg.toUtf8());
    if (!renderer.isValid()) return QIcon(resourcePath);
    QImage img(size, size, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    renderer.render(&p);
    p.end();
    QIcon icon;
    icon.addPixmap(QPixmap::fromImage(img));
    return icon;
}

inline QIcon plus() {
    return QIcon(":/icons/plus.svg");
}
inline QIcon minus() {
    return QIcon(":/icons/minus.svg");
}
inline QIcon eye() {
    return svgIconWithColor(":/icons/eye.svg", "#c0caf5");
}
inline QIcon eyeOff() {
    return svgIconWithColor(":/icons/eye-off.svg", "#c0caf5");
}
inline QIcon lock() {
    return svgIconWithColor(":/icons/lock.svg", "#c0caf5");
}
inline QIcon unlock() {
    return svgIconWithColor(":/icons/unlock.svg", "#c0caf5");
}
inline QIcon play() {
    return QIcon(":/icons/play.svg");
}
inline QIcon settings() {
    return QIcon(":/icons/settings.svg");
}
inline QIcon trash() {
    QStyle* s = QApplication::style();
    if (s) {
        QIcon std = s->standardIcon(QStyle::SP_TrashIcon);
        if (!std.isNull()) return std;
    }
    return QIcon(":/icons/trash.svg");
}
inline QIcon circle() {
    return QIcon(":/icons/circle.svg");
}
inline QIcon circleOutline() {
    return QIcon(":/icons/circle-outline.svg");
}

} // namespace AppIcons
} // namespace UI
