import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The file grid.
//
// A plain GridView over the C++ model, which recycles delegates itself - the
// reason the move to QML cost no performance work. Thumbnails come from
// ThumbnailImageProvider and load asynchronously, so only the tiles on screen
// are ever produced.
GridView {
    id: grid

    // The proxy, not the model: filtered rows are hidden, and the batch skips
    // exactly the same ones.
    model: app.visibleFiles
    cellWidth: 184
    cellHeight: 188
    leftMargin: theme.spacingS
    rightMargin: theme.spacingS
    topMargin: theme.spacingXs
    bottomMargin: theme.spacingM
    clip: true
    focus: true
    boundsBehavior: Flickable.StopAtBounds

    ScrollBar.vertical: ScrollBar {}

    delegate: FileTile {
        width: grid.cellWidth - 8
        height: grid.cellHeight - 8
        selected: GridView.isCurrentItem
        onClicked: grid.currentIndex = index
    }

    // A busy strip rather than a spinner over the grid: rows are usable while
    // metadata is still arriving, and hiding them would be a lie.
    ProgressBar {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        indeterminate: true
        visible: app.loading
        z: 1
    }

    // Empty state when filters hide all files
    ColumnLayout {
        anchors.centerIn: parent
        visible: app.hasFiles && grid.count === 0 && !app.loading
        spacing: theme.spacingM
        z: 2

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            width: 64
            height: 64
            radius: 32
            color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.05)
            border.color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.1)
            border.width: 1

            SvgIcon {
                anchors.centerIn: parent
                width: 26
                height: 26
                source: "qrc:/icons/search.svg"
                color: palette.text
                opacity: 0.75
            }
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("No matching files")
            font.pixelSize: theme.subtitleSize
            font.weight: Font.DemiBold
            color: palette.text
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("No files match the current filter criteria.\nNothing will be written during export.")
            font.pixelSize: theme.bodySize
            opacity: theme.textSecondaryOpacity
        }

        Button {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: theme.spacingXs
            text: qsTr("Clear filters")
            highlighted: true
            onClicked: app.clearFilters()
        }
    }
}
