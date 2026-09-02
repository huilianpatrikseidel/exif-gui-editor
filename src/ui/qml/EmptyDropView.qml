import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// The landing screen: one large drop target, plus explicit buttons for people
// who would rather browse than drag.
Item {
    id: root

    // Drawn with a Canvas because Qt Quick has no dashed-border primitive.
    Canvas {
        id: zone
        anchors.fill: parent
        anchors.margins: 40
        property bool active: dropArea.containsDrag

        onActiveChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.setLineDash([8, 6])
            ctx.lineWidth = active ? 3 : 2
            ctx.strokeStyle = active ? palette.highlight : theme.cardStroke
            if (active) {
                ctx.fillStyle = Qt.rgba(palette.highlight.r, palette.highlight.g,
                                        palette.highlight.b, 0.12)
                ctx.fillRect(0, 0, width, height)
            }
            ctx.strokeRect(1, 1, width - 2, height - 2)
        }
    }

    DropArea {
        id: dropArea
        anchors.fill: zone
        onEntered: (drag) => { drag.accepted = drag.hasUrls; zone.requestPaint() }
        onExited: zone.requestPaint()
        onDropped: (drop) => {
            zone.requestPaint()
            if (drop.hasUrls) app.openUrls(drop.urls)
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        spacing: theme.spacingS

        Label {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Drop photos or videos here")
            font.pixelSize: theme.titleSize
            font.weight: Font.DemiBold
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            horizontalAlignment: Text.AlignHCenter
            opacity: theme.textSecondaryOpacity
            font.pixelSize: theme.bodySize
            text: qsTr("Folders are scanned; sub-folders are included.\n" +
                       "JPEG, HEIC, raw, MP4 and MOV are read and written.")
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: theme.spacingL
            spacing: theme.spacingS

            Button {
                text: qsTr("Open folder…")
                highlighted: true
                onClicked: folderDialog.open()
            }
            Button {
                text: qsTr("Open files…")
                onClicked: fileDialog.open()
            }
        }
    }

    FolderDialog {
        id: folderDialog
        title: qsTr("Choose a folder")
        onAccepted: app.openUrls([selectedFolder])
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Choose files")
        fileMode: FileDialog.OpenFiles
        nameFilters: [
            qsTr("Photos and videos (*.jpg *.jpeg *.heic *.tif *.tiff *.png *.dng " +
                 "*.cr2 *.cr3 *.nef *.arw *.orf *.rw2 *.raf *.mp4 *.mov *.m4v *.3gp)"),
            qsTr("All files (*)")
        ]
        onAccepted: app.openUrls(selectedFiles)
    }
}
