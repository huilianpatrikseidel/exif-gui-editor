#pragma once
#include <QColor>
#include <QObject>
#include "ui/AppLibExport.h"

// The design tokens WinUI 3 defines, in one place.
//
// The FluentWinUI3 style draws the *controls* correctly on its own. Everything
// this app paints by hand - tiles, badges, separators, map overlays - was using
// invented sizes and colours, which is what made the UI only half Fluent. These
// are the published values, so a number typed into a QML file can be checked
// against something rather than argued about.
//
// Exposed to QML as the context property `theme`, alongside `app`. A C++ object
// rather than a QML singleton because a singleton in a .qrc needs a qmldir and
// an import path, and because the light/dark half of this is worth testing.
class APPLIB_EXPORT UiTheme : public QObject {
    Q_OBJECT

    // --- type ramp -----------------------------------------------------------
    // WinUI 3 names these Caption / Body / Body Strong / Subtitle / Title. Sizes
    // are fixed; nothing in this app should invent one in between.
    Q_PROPERTY(int captionSize READ captionSize CONSTANT)
    Q_PROPERTY(int bodySize READ bodySize CONSTANT)
    Q_PROPERTY(int bodyLargeSize READ bodyLargeSize CONSTANT)
    Q_PROPERTY(int subtitleSize READ subtitleSize CONSTANT)
    Q_PROPERTY(int titleSize READ titleSize CONSTANT)

    // --- shape ---------------------------------------------------------------
    Q_PROPERTY(int controlRadius READ controlRadius CONSTANT)
    Q_PROPERTY(int surfaceRadius READ surfaceRadius CONSTANT)

    // --- spacing, on the 4 px grid -------------------------------------------
    Q_PROPERTY(int spacingXs READ spacingXs CONSTANT)
    Q_PROPERTY(int spacingS READ spacingS CONSTANT)
    Q_PROPERTY(int spacingM READ spacingM CONSTANT)
    Q_PROPERTY(int spacingL READ spacingL CONSTANT)
    Q_PROPERTY(int spacingXl READ spacingXl CONSTANT)

    // --- colour --------------------------------------------------------------
    // These four are the WinUI system fill colours. They change with the scheme,
    // which is the whole reason a literal like "#d9534f" was wrong: it was a
    // fixed red chosen for a dark window, unreadable on a light one.
    Q_PROPERTY(QColor critical READ critical NOTIFY schemeChanged)
    Q_PROPERTY(QColor caution READ caution NOTIFY schemeChanged)
    Q_PROPERTY(QColor success READ success NOTIFY schemeChanged)
    Q_PROPERTY(QColor attention READ attention NOTIFY schemeChanged)

    // TextOnAccentFillColorPrimary: text sitting on a filled accent or system
    // colour, where contrast decides it rather than the palette - white on the
    // light scheme's dark fills, black on the dark scheme's light ones.
    Q_PROPERTY(QColor textOnAccent READ textOnAccent NOTIFY schemeChanged)

    // LayerFillColorDefault and CardBackgroundFillColorDefault. Both are
    // translucent by design: with a backdrop behind the window, content sits on
    // a layer rather than straight on it, and that is what keeps text readable
    // over what is underneath a blurred photograph.
    Q_PROPERTY(QColor layerFill READ layerFill NOTIFY schemeChanged)
    Q_PROPERTY(QColor cardFill READ cardFill NOTIFY schemeChanged)

    Q_PROPERTY(QColor divider READ divider NOTIFY schemeChanged)
    Q_PROPERTY(QColor cardStroke READ cardStroke NOTIFY schemeChanged)

    // Fluent's secondary and tertiary text are one colour at a set alpha, and
    // the alpha differs between schemes. Replaces the ad-hoc 0.55 / 0.65 / 0.7 /
    // 0.8 opacities that were scattered through the QML.
    Q_PROPERTY(qreal textSecondaryOpacity READ textSecondaryOpacity NOTIFY schemeChanged)
    Q_PROPERTY(qreal textTertiaryOpacity READ textTertiaryOpacity NOTIFY schemeChanged)

    Q_PROPERTY(bool dark READ isDark NOTIFY schemeChanged)

public:
    explicit UiTheme(QObject* parent = nullptr);

    int captionSize() const { return 12; }
    int bodySize() const { return 14; }
    int bodyLargeSize() const { return 18; }
    int subtitleSize() const { return 20; }
    int titleSize() const { return 28; }

    int controlRadius() const { return 4; }
    int surfaceRadius() const { return 8; }

    int spacingXs() const { return 4; }
    int spacingS() const { return 8; }
    int spacingM() const { return 12; }
    int spacingL() const { return 16; }
    int spacingXl() const { return 20; }

    bool isDark() const;

    QColor critical() const { return criticalFor(isDark()); }
    QColor caution() const { return cautionFor(isDark()); }
    QColor success() const { return successFor(isDark()); }
    QColor attention() const { return attentionFor(isDark()); }
    QColor textOnAccent() const { return textOnAccentFor(isDark()); }
    QColor layerFill() const { return layerFillFor(isDark()); }
    QColor cardFill() const { return cardFillFor(isDark()); }
    QColor divider() const { return dividerFor(isDark()); }
    QColor cardStroke() const { return cardStrokeFor(isDark()); }
    qreal textSecondaryOpacity() const { return textSecondaryOpacityFor(isDark()); }
    qreal textTertiaryOpacity() const { return textTertiaryOpacityFor(isDark()); }

    // --- exposed for tests ----------------------------------------------------
    //
    // The interesting part of this class is which value belongs to which scheme,
    // and that is a pure function of one bool. Kept separate from isDark()
    // because the offscreen platform ignores setColorScheme() entirely - the
    // scheme cannot be changed under ctest, so anything reached only through
    // QStyleHints is untestable there.
    static QColor criticalFor(bool dark);
    static QColor cautionFor(bool dark);
    static QColor successFor(bool dark);
    static QColor attentionFor(bool dark);
    static QColor textOnAccentFor(bool dark);
    static QColor layerFillFor(bool dark);
    static QColor cardFillFor(bool dark);
    static QColor dividerFor(bool dark);
    static QColor cardStrokeFor(bool dark);
    static qreal textSecondaryOpacityFor(bool dark);
    static qreal textTertiaryOpacityFor(bool dark);

signals:
    void schemeChanged();
};
