#pragma once
#include <QColor>
#include <QDateTime>
#include <QImage>
#include <QString>
#include "imaging/ImagingLibExport.h"

class IMAGINGLIB_EXPORT WatermarkRenderer {
public:
    enum Position {
        BottomRight = 0,
        BottomLeft = 1,
        TopRight = 2,
        TopLeft = 3,
        Center = 4
    };

    struct Options {
        bool enabled = false;
        QString text = "{date}";
        Position position = BottomRight;
        int sizePercent = 3;         // 1% to 10% of image height/width
        QColor color = Qt::white;
        qreal opacity = 0.9;
        bool dropShadow = true;
    };

    // Checks whether the given file extension supports watermarking (JPEG photos).
    static bool isSupported(const QString& filePath);

    // Formats text by substituting known tokens:
    // {date}, {time}, {datetime}, {caption}, {copyright}, {camera}.
    static QString formatText(const QString& pattern,
                              const QDateTime& dateTime,
                              const QString& caption = QString(),
                              const QString& copyright = QString(),
                              const QString& camera = QString());

    // Renders the watermark onto the given QImage. Returns true on success.
    static bool render(QImage& image, const Options& options, const QString& formattedText);

    // Reads sourcePath, applies the watermark, and saves to targetPath as JPEG.
    // Preserves image dimensions and visual orientation.
    static bool applyToFile(const QString& sourcePath,
                            const QString& targetPath,
                            const Options& options,
                            const QString& formattedText,
                            int quality = 95);
};
