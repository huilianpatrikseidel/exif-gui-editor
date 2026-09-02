import QtQuick
import QtQuick.Controls

// One file tile: thumbnail, name, and the line underneath that carries the
// current capture date or what is about to replace it.
Item {
    id: tile

    required property string fileName
    required property string secondaryText
    required property string badge
    required property int badgeKind
    required property string thumbnailUrl
    required property string errorText
    required property string tooltip
    required property bool willChange
    required property string filePath
    required property bool pendingGeo
    required property string geoText
    required property string place

    property bool selected: false
    signal clicked()

    // Kept parallel to FileGridModel::BadgeKind. Matching on the badge text
    // would break the moment the UI is translated.
    readonly property color badgeColor: badgeKind === 3 ? "#d9534f"   // ErrorBadge
                                      : badgeKind === 4 ? "#b0562a"   // BlockedBadge
                                      : badgeKind === 2 ? "#c28b2a"   // ReadOnlyBadge
                                      : palette.highlight

    Rectangle {
        anchors.fill: parent
        radius: 6
        color: tile.selected ? Qt.rgba(palette.highlight.r, palette.highlight.g,
                                       palette.highlight.b, 0.24)
             : hover.hovered ? Qt.rgba(palette.highlight.r, palette.highlight.g,
                                       palette.highlight.b, 0.11)
             : "transparent"
        border.width: tile.selected ? 1 : 0
        border.color: palette.highlight
    }

    HoverHandler { id: hover }
    TapHandler { onTapped: tile.clicked() }

    ToolTip.visible: hover.hovered && tile.tooltip.length > 0
    ToolTip.text: tile.geoText.length > 0
                  ? tile.tooltip + "

" + qsTr("Location: %1").arg(tile.geoText)
                  : tile.tooltip
    ToolTip.delay: 600

    Item {
        id: artwork
        x: 8; y: 8
        width: parent.width - 16
        height: 112

        // Shown until the thumbnail arrives, and for anything the platform
        // cannot render at all, so a tile is never simply blank.
        Rectangle {
            anchors.fill: parent
            radius: 4
            color: Qt.rgba(palette.base.r, palette.base.g, palette.base.b, 0.55)
            visible: thumbnail.status !== Image.Ready

            Label {
                anchors.centerIn: parent
                opacity: 0.6
                text: {
                    const dot = tile.filePath.lastIndexOf(".")
                    return dot < 0 ? "" : tile.filePath.substring(dot + 1).toUpperCase()
                }
            }
        }

        Image {
            id: thumbnail
            anchors.fill: parent
            source: tile.thumbnailUrl
            asynchronous: true          // decoded off the GUI thread by the provider
            cache: true
            fillMode: Image.PreserveAspectFit
            sourceSize.width: parent.width
            sourceSize.height: parent.height
        }

        // A pending position, marked where it cannot compete with the date line
        // for the tile's one text row.
        Rectangle {
            visible: tile.pendingGeo
            anchors { left: parent.left; bottom: parent.bottom; margins: 4 }
            width: 20; height: 20; radius: 10
            color: palette.highlight
            Label {
                anchors.centerIn: parent
                text: "◉"
                color: "white"
                font.pixelSize: 11
            }
        }

        Rectangle {
            visible: tile.badge.length > 0
            anchors { right: parent.right; top: parent.top; margins: 4 }
            width: badgeLabel.implicitWidth + 10
            height: badgeLabel.implicitHeight + 4
            radius: 3
            color: tile.badgeColor

            Label {
                id: badgeLabel
                anchors.centerIn: parent
                text: tile.badge
                color: "white"
                font.pixelSize: 10
                font.bold: true
            }
        }
    }

    Label {
        id: nameLabel
        anchors { left: parent.left; right: parent.right; top: artwork.bottom }
        anchors.leftMargin: 8; anchors.rightMargin: 8; anchors.topMargin: 4
        text: tile.fileName
        elide: Text.ElideMiddle
        font.pixelSize: 12
    }

    Label {
        id: secondaryLabel
        anchors { left: nameLabel.left; right: nameLabel.right; top: nameLabel.bottom }
        text: tile.secondaryText
        elide: Text.ElideRight
        font.pixelSize: 11
        // A pending change is worth pointing at; an error more so.
        color: tile.errorText.length > 0 ? "#d9534f"
             : tile.willChange ? palette.highlight
             : palette.text
        opacity: tile.errorText.length > 0 || tile.willChange ? 1.0 : 0.65
    }

    // Where the file was, in words. Reverse-geocoded offline and never written
    // into the file - it is here to make a wrong track log or a mismatched day
    // obvious at a glance, which coordinates alone do not.
    Label {
        anchors { left: nameLabel.left; right: nameLabel.right; top: secondaryLabel.bottom }
        visible: tile.place.length > 0
        text: tile.place
        elide: Text.ElideRight
        font.pixelSize: 10
        opacity: 0.55
    }
}
