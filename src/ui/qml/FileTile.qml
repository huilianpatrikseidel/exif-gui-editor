import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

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

    // Kept parallel to FileGridModel::BadgeKind, and drawn from the WinUI system
    // fill colours so they stay legible when the scheme changes - a fixed red
    // chosen for a dark window is unreadable on a light one.
    readonly property color badgeColor: badgeKind === 3 ? theme.critical    // Error
                                      : badgeKind === 4 ? theme.caution     // Blocked
                                      : badgeKind === 2 ? theme.caution     // Read-only
                                      : theme.attention

    Rectangle {
        anchors.fill: parent
        radius: theme.surfaceRadius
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
            radius: theme.controlRadius
            color: Qt.rgba(palette.base.r, palette.base.g, palette.base.b, 0.55)
            visible: thumbnail.status !== Image.Ready || thumbnail.paintedWidth === 0

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 4

                SvgIcon {
                    visible: tile.badgeKind === 1
                    Layout.alignment: Qt.AlignHCenter
                    width: 28
                    height: 28
                    source: "qrc:/icons/video.svg"
                    color: palette.text
                    opacity: 0.6
                }

                Label {
                    Layout.alignment: Qt.AlignHCenter
                    opacity: theme.textSecondaryOpacity
                    font.pixelSize: theme.captionSize
                    font.weight: Font.DemiBold
                    text: {
                        const dot = tile.filePath.lastIndexOf(".")
                        return dot < 0 ? "" : tile.filePath.substring(dot + 1).toUpperCase()
                    }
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

        // Play indicator overlay on video thumbnails
        Rectangle {
            visible: tile.badgeKind === 1 && thumbnail.status === Image.Ready && thumbnail.paintedWidth > 0
            anchors { left: parent.left; bottom: parent.bottom; margins: 6 }
            width: 22
            height: 22
            radius: 11
            color: Qt.rgba(0, 0, 0, 0.65)

            SvgIcon {
                anchors.centerIn: parent
                width: 10
                height: 10
                source: "qrc:/icons/play.svg"
                color: "#FFFFFF"
            }
        }

        // A pending position, marked where it cannot compete with the date line
        // for the tile's one text row.
        Rectangle {
            visible: tile.pendingGeo
            anchors { left: parent.left; bottom: parent.bottom; margins: 4 }
            width: 20; height: 20; radius: width / 2
            color: theme.attention
            Label {
                anchors.centerIn: parent
                text: "◉"
                color: theme.textOnAccent
                font.pixelSize: theme.captionSize
            }
        }

        Rectangle {
            visible: tile.badge.length > 0
            anchors { right: parent.right; top: parent.top; margins: 4 }
            width: badgeRow.implicitWidth + 10
            height: badgeRow.implicitHeight + 4
            radius: theme.controlRadius
            color: tile.badgeColor

            RowLayout {
                id: badgeRow
                anchors.centerIn: parent
                spacing: 4

                SvgIcon {
                    visible: tile.badgeKind === 1
                    width: 11
                    height: 11
                    source: "qrc:/icons/video.svg"
                    color: theme.textOnAccent
                    Layout.alignment: Qt.AlignVCenter
                }

                Label {
                    id: badgeLabel
                    text: tile.badge
                    color: theme.textOnAccent
                    font.pixelSize: theme.captionSize
                    font.bold: true
                    Layout.alignment: Qt.AlignVCenter
                }
            }
        }
    }

    Label {
        id: nameLabel
        anchors { left: parent.left; right: parent.right; top: artwork.bottom }
        anchors.leftMargin: 8; anchors.rightMargin: 8; anchors.topMargin: 4
        text: tile.fileName
        elide: Text.ElideMiddle
        font.pixelSize: theme.bodySize
    }

    Label {
        id: secondaryLabel
        anchors { left: nameLabel.left; right: nameLabel.right; top: nameLabel.bottom }
        text: tile.secondaryText
        elide: Text.ElideRight
        font.pixelSize: theme.captionSize
        // A pending change is worth pointing at; an error more so.
        color: tile.errorText.length > 0 ? theme.critical
             : tile.willChange ? palette.highlight
             : palette.text
        opacity: tile.errorText.length > 0 || tile.willChange
                 ? 1.0 : theme.textSecondaryOpacity
    }

    // Where the file was, in words. Reverse-geocoded offline and never written
    // into the file - it is here to make a wrong track log or a mismatched day
    // obvious at a glance, which coordinates alone do not.
    Label {
        anchors { left: nameLabel.left; right: nameLabel.right; top: secondaryLabel.bottom }
        visible: tile.place.length > 0
        text: tile.place
        elide: Text.ElideRight
        font.pixelSize: theme.captionSize
        opacity: theme.textTertiaryOpacity
    }
}
