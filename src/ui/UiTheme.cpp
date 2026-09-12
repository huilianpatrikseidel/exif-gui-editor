#include "UiTheme.h"

#include <QGuiApplication>
#include <QStyleHints>

// The published WinUI 3 system fill colours. Each pair is light, then dark -
// they are not the same hue at a different lightness, which is why deriving one
// from the other would be wrong.
namespace {

constexpr const char* kCriticalLight = "#C42B1C";
constexpr const char* kCriticalDark = "#FF99A4";
constexpr const char* kCautionLight = "#9D5D00";
constexpr const char* kCautionDark = "#FCE100";
constexpr const char* kSuccessLight = "#0F7B0F";
constexpr const char* kSuccessDark = "#6CCB5F";
constexpr const char* kAttentionLight = "#005FB8";
constexpr const char* kAttentionDark = "#60CDFF";

}  // namespace

UiTheme::UiTheme(QObject* parent) : QObject(parent) {
    // The scheme can change while the app is open - the user switches Windows to
    // dark, or the app's own theme setting changes - and every colour below
    // moves with it.
    if (QStyleHints* hints = QGuiApplication::styleHints()) {
        connect(hints, &QStyleHints::colorSchemeChanged, this, &UiTheme::schemeChanged);
    }
}

bool UiTheme::isDark() const {
    const QStyleHints* hints = QGuiApplication::styleHints();
    return hints && hints->colorScheme() == Qt::ColorScheme::Dark;
}

QColor UiTheme::criticalFor(bool dark) {
    return QColor(dark ? kCriticalDark : kCriticalLight);
}

QColor UiTheme::cautionFor(bool dark) {
    return QColor(dark ? kCautionDark : kCautionLight);
}

QColor UiTheme::successFor(bool dark) {
    return QColor(dark ? kSuccessDark : kSuccessLight);
}

QColor UiTheme::attentionFor(bool dark) {
    return QColor(dark ? kAttentionDark : kAttentionLight);
}

QColor UiTheme::textOnAccentFor(bool dark) {
    return dark ? QColor(0, 0, 0) : QColor(255, 255, 255);
}

QColor UiTheme::layerFillFor(bool dark) {
    // Dark: rich midnight-slate (#181C24 at ~78% opacity) to preserve deep contrast
    // and prevent washing out to flat dull grey when positioned over white backgrounds.
    // Light: crisp luminous slate (#F5F7FA at ~80% opacity).
    return dark ? QColor(24, 28, 36, 198) : QColor(245, 247, 250, 204);
}

QColor UiTheme::cardFillFor(bool dark) {
    // CardBackgroundFillColorDefault: white at 6% on dark, 70% on light.
    return dark ? QColor(255, 255, 255, 15) : QColor(255, 255, 255, 179);
}

QColor UiTheme::dividerFor(bool dark) {
    // DividerStrokeColorDefault: white at 8% on dark, black at 10% on light.
    // Deliberately not QPalette::Mid - that resolves to a near-background grey
    // under the dark scheme and has made hand-painted things invisible twice in
    // this project.
    return dark ? QColor(255, 255, 255, 21) : QColor(0, 0, 0, 26);
}

QColor UiTheme::cardStrokeFor(bool dark) {
    // CardStrokeColorDefault.
    return dark ? QColor(255, 255, 255, 18) : QColor(0, 0, 0, 15);
}

qreal UiTheme::textSecondaryOpacityFor(bool dark) {
    // TextFillColorSecondary: #FFFFFFC5 on dark, #0000009B on light.
    return dark ? 0.77 : 0.61;
}

qreal UiTheme::textTertiaryOpacityFor(bool dark) {
    // TextFillColorTertiary: #FFFFFF87 on dark, #00000073 on light.
    return dark ? 0.53 : 0.45;
}
