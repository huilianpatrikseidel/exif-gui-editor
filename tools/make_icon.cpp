#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QImage>
#include <QFile>
#include <QDataStream>
#include <QByteArray>
#include <QBuffer>
#include <QtMath>

// Generates app-icon.ico with multi-size PNG payloads (Windows Vista+ format).
QImage renderIcon(int size) {
    QImage img(size, size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    const qreal s = size;
    const qreal pad = s * 0.06;
    const qreal radius = s * 0.22;

    // Outer rounded card
    QPainterPath card;
    card.addRoundedRect(QRectF(pad, pad, s - 2 * pad, s - 2 * pad), radius, radius);

    QLinearGradient bg(pad, pad, s - pad, s - pad);
    bg.setColorAt(0.0, QColor(0, 120, 215));   // Fluent accent blue
    bg.setColorAt(1.0, QColor(118, 38, 203));  // Fluent violet
    p.fillPath(card, bg);

    // Subtle inner stroke
    p.setPen(QPen(QColor(255, 255, 255, 60), s * 0.015));
    p.drawPath(card);

    // Camera body / aperture
    const qreal cx = s * 0.5;
    const qreal cy = s * 0.5;
    const qreal rOuter = s * 0.28;

    p.setPen(QPen(QColor(255, 255, 255, 230), s * 0.04));
    p.drawEllipse(QPointF(cx, cy), rOuter, rOuter);

    // Aperture blades
    const int blades = 6;
    p.setPen(QPen(QColor(255, 255, 255, 200), s * 0.025));
    for (int i = 0; i < blades; ++i) {
        qreal angle = i * (2.0 * M_PI / blades);
        qreal x1 = cx + (rOuter * 0.4) * qCos(angle);
        qreal y1 = cy + (rOuter * 0.4) * qSin(angle);
        qreal x2 = cx + rOuter * qCos(angle + M_PI / 4.0);
        qreal y2 = cy + rOuter * qSin(angle + M_PI / 4.0);
        p.drawLine(QPointF(x1, y1), QPointF(x2, y2));
    }

    // Center lens glint
    p.setBrush(QColor(255, 255, 255, 240));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(cx, cy), rOuter * 0.25, rOuter * 0.25);

    // Tag / metadata badge in top-right corner
    const qreal badgeR = s * 0.16;
    const qreal bx = s - pad - badgeR * 0.8;
    const qreal by = pad + badgeR * 0.8;
    p.setBrush(QColor(16, 124, 65)); // Fluent Green badge
    p.setPen(QPen(Qt::white, s * 0.02));
    p.drawEllipse(QPointF(bx, by), badgeR, badgeR);

    // Small clock hands or "EXIF" mark in badge
    p.setPen(QPen(Qt::white, s * 0.025, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(bx, by), QPointF(bx, by - badgeR * 0.55));
    p.drawLine(QPointF(bx, by), QPointF(bx + badgeR * 0.45, by));

    p.end();
    return img;
}

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);

    const QVector<int> sizes = {256, 128, 64, 48, 32, 16};
    struct IconEntry {
        int size;
        QByteArray pngData;
    };
    QVector<IconEntry> entries;

    for (int sz : sizes) {
        QImage img = renderIcon(sz);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        img.save(&buffer, "PNG");
        entries.append({sz, png});
    }

    QFile outFile("assets/icons/app-icon.ico");
    if (!outFile.open(QIODevice::WriteOnly)) return 1;

    QDataStream out(&outFile);
    out.setByteOrder(QDataStream::LittleEndian);

    // Header
    out << quint16(0); // Reserved
    out << quint16(1); // ICO type
    out << quint16(entries.size()); // Count

    quint32 offset = 6 + entries.size() * 16;
    for (const auto& entry : entries) {
        quint8 w = (entry.size == 256) ? 0 : static_cast<quint8>(entry.size);
        quint8 h = (entry.size == 256) ? 0 : static_cast<quint8>(entry.size);
        out << w;
        out << h;
        out << quint8(0); // Color palette count
        out << quint8(0); // Reserved
        out << quint16(1); // Color planes
        out << quint16(32); // Bits per pixel
        out << quint32(entry.pngData.size());
        out << offset;
        offset += entry.pngData.size();
    }

    for (const auto& entry : entries) {
        outFile.write(entry.pngData);
    }

    outFile.close();
    return 0;
}
