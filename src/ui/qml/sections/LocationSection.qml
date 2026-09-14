import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// Where the files were.
//
// Two sources for now; the pin on a map arrives with the map itself. Both feed
// the same resolver, so the tiles preview whichever is chosen the same way.
ColumnLayout {
    id: root
    spacing: 6

    // Mirrors AppController::GeoMode.
    readonly property int modeNone: 0
    readonly property int modeTrack: 1
    readonly property int modeNeighbours: 2
    readonly property int modeManual: 3

    ButtonGroup { id: sources }

    RadioButton {
        text: qsTr("Leave locations alone")
        checked: true
        ButtonGroup.group: sources
        onCheckedChanged: if (checked) app.geoMode = root.modeNone
    }

    RadioButton {
        id: neighbours
        text: qsTr("Fill gaps from neighbouring files")
        ButtonGroup.group: sources
        onCheckedChanged: if (checked) app.geoMode = root.modeNeighbours
    }

    Label {
        visible: neighbours.checked
        Layout.leftMargin: theme.spacingXl
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        opacity: theme.textSecondaryOpacity
        font.pixelSize: theme.captionSize
        // Explicit '+': adjacent string literals concatenate in C++, not in
        // JavaScript. Without it this is a QML syntax error, and QML is parsed at
        // run time - the build succeeds and the window simply never appears.
        text: qsTr("Files that already carry a position become the reference points. " +
                   "Files without one are placed between them, by time. Nothing that " +
                   "already has a position is touched.")
    }

    RadioButton {
        id: track
        text: qsTr("From a GPS track log")
        ButtonGroup.group: sources
        onCheckedChanged: if (checked) app.geoMode = root.modeTrack
    }

    RowLayout {
        visible: track.checked
        Layout.leftMargin: theme.spacingXl
        Layout.fillWidth: true

        TextField {
            id: trackField
            Layout.fillWidth: true
            placeholderText: qsTr("no track chosen")
            text: app.trackFile
            onEditingFinished: app.trackFile = text
        }
        Button {
            text: qsTr("Choose…")
            onClicked: trackDialog.open()
        }
    }

    RadioButton {
        id: pin
        text: qsTr("Pin a position on the map")
        ButtonGroup.group: sources
        checked: app.geoMode === root.modeManual
        onCheckedChanged: {
            if (checked) {
                app.geoMode = root.modeManual
                // Choosing this and then hunting for the map would be silly.
                app.mapVisible = true
            }
        }
    }

    ColumnLayout {
        visible: pin.checked
        Layout.leftMargin: theme.spacingXl
        Layout.fillWidth: true
        spacing: 4

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            opacity: theme.textSecondaryOpacity
            font.pixelSize: theme.captionSize
            text: qsTr("Click the map to drop a pin. Every file without a position " +
                       "of its own is placed there; files that already have one " +
                       "are left alone, as with the other sources.")
        }

        Label {
            Layout.fillWidth: true
            visible: app.hasPin
            wrapMode: Text.WordWrap
            font.pixelSize: theme.captionSize
            text: app.pinPlaceName.length > 0
                  ? qsTr("%1  (%2, %3)").arg(app.pinPlaceName)
                        .arg(app.pinLatitude.toFixed(5)).arg(app.pinLongitude.toFixed(5))
                  : qsTr("%1, %2").arg(app.pinLatitude.toFixed(5))
                                  .arg(app.pinLongitude.toFixed(5))
        }
    }

    // Tolerances. Not shown for the pin: a fixed position has no timestamp, so
    // there is no window to be inside or outside of.
    GridLayout {
        visible: track.checked || neighbours.checked
        Layout.leftMargin: theme.spacingXl
        Layout.fillWidth: true
        columns: 2
        columnSpacing: theme.spacingS
        rowSpacing: theme.spacingXs

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Between two fixes, at most")
            font.pixelSize: theme.captionSize
        }
        SpinBox {
            from: 0; to: 86400; stepSize: 60
            value: app.geoMaxInterpolationSecs
            textFromValue: (v, l) => Math.round(v / 60) + qsTr(" min")
            valueFromText: (t, l) => (parseInt(t, 10) || 0) * 60
            onValueChanged: app.geoMaxInterpolationSecs = value
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Beyond the ends, at most")
            font.pixelSize: theme.captionSize
        }
        SpinBox {
            from: 0; to: 86400; stepSize: 60
            value: app.geoMaxExtrapolationSecs
            textFromValue: (v, l) => Math.round(v / 60) + qsTr(" min")
            valueFromText: (t, l) => (parseInt(t, 10) || 0) * 60
            onValueChanged: app.geoMaxExtrapolationSecs = value
        }
    }

    // Reverse geocoding, kept apart from the three write modes above by the
    // separator: it changes nothing on disk. Note the explicit '+' - adjacent
    // string literals concatenate in C++, not in JavaScript, and QML is parsed
    // at run time, so getting this wrong builds cleanly and never opens.
    MenuSeparator {
        Layout.fillWidth: true
        Layout.topMargin: 4
    }

    CheckBox {
        text: qsTr("Show the map")
        checked: app.mapVisible
        onToggled: app.mapVisible = checked
    }

    CheckBox {
        text: qsTr("Show place names in the grid")
        checked: app.showPlaceNames
        onToggled: app.showPlaceNames = checked
        ToolTip.visible: hovered
        ToolTip.delay: 600
        ToolTip.text: qsTr("Looks up the town each position falls in, using the " +
                           "database bundled with ExifTool. Nothing is written " +
                           "into the files, and nothing is sent over the network.")
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: theme.spacingXl
        visible: app.geoStatus.length > 0
        text: app.geoStatus
        wrapMode: Text.WordWrap
        font.pixelSize: theme.captionSize
        opacity: theme.textSecondaryOpacity
    }

    FileDialog {
        id: trackDialog
        title: qsTr("Choose a track log")
        nameFilters: [
            qsTr("GPS track logs (*.gpx *.kml *.tcx *.log *.txt *.csv *.json)"),
            qsTr("All files (*)")
        ]
        onAccepted: {
            app.trackFile = selectedFile
            trackField.text = app.trackFile
        }
    }
}
