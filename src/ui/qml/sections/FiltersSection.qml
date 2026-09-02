import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Narrows the batch. Writes nothing.
//
// A filtered-out file is hidden from the grid *and* skipped by the batch, from
// the same decision - so what is on screen is always what Export will touch.
ColumnLayout {
    id: root
    spacing: theme.spacingS

    // Mirrors FileFilter::Kinds.
    readonly property int kindsEverything: 0
    readonly property int kindsPhotos: 1
    readonly property int kindsVideos: 2

    RowLayout {
        Layout.fillWidth: true
        spacing: theme.spacingS

        Label {
            text: qsTr("Show")
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
        }
        ComboBox {
            Layout.fillWidth: true
            font.pixelSize: theme.bodySize
            Accessible.name: qsTr("Show")
            model: [qsTr("Photos and videos"), qsTr("Photos only"), qsTr("Videos only")]
            currentIndex: app.filterKinds
            onActivated: app.filterKinds = currentIndex
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: theme.spacingS

        Label {
            text: qsTr("Camera")
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
        }
        ComboBox {
            id: cameraBox
            Layout.fillWidth: true
            font.pixelSize: theme.bodySize
            Accessible.name: qsTr("Camera")
            // Built from what is loaded, so it names the cameras this batch
            // actually contains rather than a fixed list.
            model: [qsTr("Any camera")].concat(app.camerasPresent)
            currentIndex: {
                const at = app.camerasPresent.indexOf(app.filterCamera)
                return app.filterCamera.length === 0 || at < 0 ? 0 : at + 1
            }
            onActivated: app.filterCamera = currentIndex === 0
                         ? "" : app.camerasPresent[currentIndex - 1]
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: theme.spacingS

        Label {
            text: qsTr("Name contains")
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
        }
        TextField {
            Layout.fillWidth: true
            font.pixelSize: theme.bodySize
            Accessible.name: qsTr("Name contains")
            text: app.filterName
            onEditingFinished: app.filterName = text
        }
    }

    // Dates as text rather than a calendar popup: a range is usually typed from
    // something already known, and two calendars would fill the column.
    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: theme.spacingS
        rowSpacing: theme.spacingXs

        Label {
            text: qsTr("Taken from")
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
        }
        TextField {
            id: fromField
            Layout.fillWidth: true
            font.pixelSize: theme.bodySize
            Accessible.name: qsTr("Taken from")
            placeholderText: qsTr("yyyy-mm-dd")
            text: app.filterFrom.toString() === "Invalid Date"
                  ? "" : Qt.formatDate(app.filterFrom, "yyyy-MM-dd")
            onEditingFinished: app.filterFrom = Date.fromLocaleDateString(
                                   Qt.locale(), text, "yyyy-MM-dd")
        }

        Label {
            text: qsTr("Taken to")
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
        }
        TextField {
            Layout.fillWidth: true
            font.pixelSize: theme.bodySize
            Accessible.name: qsTr("Taken to")
            placeholderText: qsTr("yyyy-mm-dd")
            text: app.filterTo.toString() === "Invalid Date"
                  ? "" : Qt.formatDate(app.filterTo, "yyyy-MM-dd")
            onEditingFinished: app.filterTo = Date.fromLocaleDateString(
                                   Qt.locale(), text, "yyyy-MM-dd")
        }
    }

    Label {
        Layout.fillWidth: true
        visible: app.filterFrom.toString() !== "Invalid Date" ||
                 app.filterTo.toString() !== "Invalid Date"
        wrapMode: Text.WordWrap
        font.pixelSize: theme.captionSize
        opacity: theme.textTertiaryOpacity
        text: qsTr("A file with no date cannot match a date range, so it is left out.")
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: theme.spacingXs

        Label {
            Layout.fillWidth: true
            visible: app.filterStatus.length > 0
            text: app.filterStatus
            wrapMode: Text.WordWrap
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
        }
        Button {
            text: qsTr("Clear")
            font.pixelSize: theme.bodySize
            onClicked: app.clearFilters()
        }
    }
}
