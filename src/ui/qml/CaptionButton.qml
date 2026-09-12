import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One of the three window caption buttons.
//
// Sized and coloured to Windows' own: 46x40, square corners, a subtle hover
// wash, and red only on close. The glyphs come from Segoe Fluent Icons, the
// font Windows itself uses for them, rather than drawn shapes - so they stay
// crisp at any scaling and match the rest of the desktop exactly.
//
// Hover is driven by `forceHover` as well as the pointer, because the Snap
// Layouts flyout is opened by Windows rather than by Qt: when it appears over
// the maximise button, Qt sees no pointer at all and the button would otherwise
// look unhovered while a menu hangs off it.
Item {
    id: root

    property string glyph: ""
    property string accessibleName: ""
    property bool danger: false
    property bool forceHover: false
    property int fontSize: 10
    readonly property bool showingHover: hover.hovered || root.forceHover
    signal triggered()

    Layout.preferredWidth: 46
    Layout.fillHeight: true

    Accessible.role: Accessible.Button
    Accessible.name: root.accessibleName
    Accessible.onPressAction: root.triggered()

    ToolTip.visible: hover.hovered && root.accessibleName.length > 0
    ToolTip.text: root.accessibleName
    ToolTip.delay: 600

    Rectangle {
        anchors.fill: parent
        color: !root.showingHover ? "transparent"
             : root.danger ? theme.critical
             // SubtleFillColorSecondary: the wash every other Fluent control
             // uses for hover.
             : Qt.rgba(palette.text.r, palette.text.g, palette.text.b,
                       theme.dark ? 0.06 : 0.04)
    }

    Label {
        anchors.centerIn: parent
        text: root.glyph
        font.family: "Segoe Fluent Icons"
        font.pixelSize: root.fontSize
        color: (root.danger && root.showingHover) ? theme.textOnAccent : palette.text
        opacity: root.showingHover ? 1.0 : theme.textSecondaryOpacity
    }

    HoverHandler { id: hover }
    TapHandler { onTapped: root.triggered() }
}
