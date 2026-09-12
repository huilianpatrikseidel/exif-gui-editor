#include "WatermarkRenderer.h"

#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontMetrics>
#include <QImageReader>
#include <QPainter>

bool WatermarkRenderer::isSupported(const QString& filePath) {
    const QString ext = QFileInfo(filePath).suffix().toLower();
    return ext == "jpg" || ext == "jpeg";
}

QString WatermarkRenderer::formatText(const QString& pattern,
                                      const QDateTime& dateTime,
                                      const QString& caption,
                                      const QString& copyright,
                                      const QString& camera) {
    QString result = pattern;
    const QString dateStr = dateTime.isValid() ? dateTime.toString("yyyy-MM-dd") : QString();
    const QString timeStr = dateTime.isValid() ? dateTime.toString("HH:mm:ss") : QString();
    const QString dtStr = dateTime.isValid() ? dateTime.toString("yyyy-MM-dd HH:mm:ss") : QString();

    result.replace("{datetime}", dtStr, Qt::CaseInsensitive);
    result.replace("{date}", dateStr, Qt::CaseInsensitive);
    result.replace("{time}", timeStr, Qt::CaseInsensitive);
    result.replace("{caption}", caption, Qt::CaseInsensitive);
    result.replace("{copyright}", copyright, Qt::CaseInsensitive);
    result.replace("{camera}", camera, Qt::CaseInsensitive);

    return result.trimmed();
}

bool WatermarkRenderer::render(QImage& image, const Options& options, const QString& formattedText) {
    if (image.isNull()) return false;
    const QString text = formattedText.trimmed();
    if (text.isEmpty()) return true;

    // Ensure the image format supports QPainter drawing
    if (image.format() != QImage::Format_RGB32 && image.format() != QImage::Format_ARGB32 &&
        image.format() != QImage::Format_ARGB32_Premultiplied) {
        image = image.convertToFormat(QImage::Format_RGB32);
    }

    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    const int minDim = qMin(image.width(), image.height());
    const int percent = qBound(1, options.sizePercent, 15);
    const int pixelSize = qMax(12, (minDim * percent) / 100);

    QFont font("Segoe UI");
    font.setPixelSize(pixelSize);
    font.setBold(true);
    p.setFont(font);

    QFontMetrics fm(font);
    const int textWidth = fm.horizontalAdvance(text);
    const int textHeight = fm.height();
    const int textAscent = fm.ascent();

    const int margin = qMax(10, minDim * 2 / 100);

    int x = 0;
    int y = 0;

    switch (options.position) {
    case BottomRight:
        x = image.width() - textWidth - margin;
        y = image.height() - margin - (textHeight - textAscent);
        break;
    case BottomLeft:
        x = margin;
        y = image.height() - margin - (textHeight - textAscent);
        break;
    case TopRight:
        x = image.width() - textWidth - margin;
        y = margin + textAscent;
        break;
    case TopLeft:
        x = margin;
        y = margin + textAscent;
        break;
    case Center:
        x = (image.width() - textWidth) / 2;
        y = (image.height() + textAscent) / 2;
        break;
    }

    // Keep within bounds
    x = qBound(0, x, qMax(0, image.width() - textWidth));

    const qreal opacity = qBound(0.0, options.opacity, 1.0);

    if (options.dropShadow) {
        // Multi-point subtle shadow/outline for contrast on any background
        QColor shadow(0, 0, 0, static_cast<int>(180 * opacity));
        p.setPen(shadow);
        const int offset = qMax(1, pixelSize / 16);
        p.drawText(x + offset, y + offset, text);
        p.drawText(x - offset, y + offset, text);
        p.drawText(x + offset, y - offset, text);
        p.drawText(x - offset, y - offset, text);
    }

    QColor textColor = options.color;
    textColor.setAlphaF(opacity);
    p.setPen(textColor);
    p.drawText(x, y, text);
    p.end();

    return true;
}

bool WatermarkRenderer::applyToFile(const QString& sourcePath,
                                    const QString& targetPath,
                                    const Options& options,
                                    const QString& formattedText,
                                    int quality) {
    QImageReader reader(sourcePath);
    reader.setAutoTransform(true);
    QImage img = reader.read();
    if (img.isNull()) return false;

    if (!render(img, options, formattedText)) return false;

    const QFileInfo targetInfo(targetPath);
    QDir targetDir = targetInfo.dir();
    if (!targetDir.exists()) {
        targetDir.mkpath(".");
    }

    return img.save(targetPath, "JPEG", quality);
}
