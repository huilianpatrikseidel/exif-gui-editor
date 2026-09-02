import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The Date and time controls.
//
// Four mutually exclusive modes, matching what the original tool offered, with
// the inputs for each shown only while that mode is selected. Everything binds
// straight to app.dateChange, and the grid preview follows from that - the
// preview and the write come from one DateChange.
ColumnLayout {
    id: root
    spacing: 6

    // Mirrors DateChangeController::Mode.
    readonly property int modeNone: 0
    readonly property int modeShift: 1
    readonly property int modeAbsolute: 2
    readonly property int modeFromFilename: 3

    ButtonGroup { id: modes }

    RadioButton {
        text: qsTr("Leave dates alone")
        checked: true
        ButtonGroup.group: modes
        onCheckedChanged: if (checked) app.dateChange.mode = root.modeNone
    }

    RadioButton {
        id: shiftMode
        text: qsTr("Adjust by")
        ButtonGroup.group: modes
        onCheckedChanged: if (checked) app.dateChange.mode = root.modeShift
    }

    // Two by two rather than one row of four: four spin boxes side by side
    // overflow the options column, which then forces the whole panel wider.
    GridLayout {
        visible: shiftMode.checked
        Layout.leftMargin: theme.spacingXl
        columns: 2
        columnSpacing: 6
        rowSpacing: theme.spacingXs

        OffsetBox { label: qsTr("Days");    suffix: qsTr(" d")
                   onValueEdited: (v) => app.dateChange.days = v }
        OffsetBox { label: qsTr("Hours");   suffix: qsTr(" h")
                   onValueEdited: (v) => app.dateChange.hours = v }
        OffsetBox { label: qsTr("Minutes"); suffix: qsTr(" m")
                   onValueEdited: (v) => app.dateChange.minutes = v }
        OffsetBox { label: qsTr("Seconds"); suffix: qsTr(" s")
                   onValueEdited: (v) => app.dateChange.seconds = v }
    }

    RadioButton {
        id: absoluteMode
        text: qsTr("Set to")
        ButtonGroup.group: modes
        onCheckedChanged: if (checked) app.dateChange.mode = root.modeAbsolute
    }

    GridLayout {
        visible: absoluteMode.checked
        Layout.leftMargin: theme.spacingXl
        columns: 2
        columnSpacing: 6

        CheckBox {
            text: qsTr("Date")
            checked: true
            onCheckedChanged: app.dateChange.applyDate = checked
        }
        TextField {
            Layout.fillWidth: true
            placeholderText: "dd/mm/yyyy"
            text: Qt.formatDate(app.dateChange.date, "dd/MM/yyyy")
            // Parsed rather than bound so a half-typed date never reaches the
            // planner and blanks the whole preview mid-keystroke.
            onEditingFinished: {
                const parsed = Date.fromLocaleDateString(Qt.locale(), text, "dd/MM/yyyy")
                if (!isNaN(parsed.getTime())) app.dateChange.date = parsed
            }
        }

        CheckBox {
            text: qsTr("Time")
            checked: true
            onCheckedChanged: app.dateChange.applyTime = checked
        }
        TextField {
            Layout.fillWidth: true
            placeholderText: "hh:mm:ss"
            text: Qt.formatTime(app.dateChange.time, "HH:mm:ss")
            onEditingFinished: {
                const parsed = Date.fromLocaleTimeString(Qt.locale(), text, "HH:mm:ss")
                if (!isNaN(parsed.getTime())) app.dateChange.time = parsed
            }
        }
    }

    RadioButton {
        id: filenameMode
        text: qsTr("Read from the filename")
        ButtonGroup.group: modes
        onCheckedChanged: if (checked) app.dateChange.mode = root.modeFromFilename
    }

    Label {
        visible: filenameMode.checked
        Layout.leftMargin: theme.spacingXl
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        opacity: theme.textSecondaryOpacity
        font.pixelSize: theme.captionSize
        text: qsTr("Recognises: %1").arg(app.dateChange.knownFilenamePatterns.join(", "))
    }

    RowLayout {
        Layout.topMargin: 4
        Label {
            text: qsTr("Add per file")
            ToolTip.visible: incrementHover.hovered
            ToolTip.text: qsTr("Spreads files that share one timestamp into a " +
                               "sequence, in grid order.")
            HoverHandler { id: incrementHover }
        }
        OffsetBox {
            label: qsTr("Add per file")
            from: 0
            suffix: qsTr(" s")
            onValueEdited: (v) => app.dateChange.incrementSeconds = v
        }
        Item { Layout.fillWidth: true }
    }

    CheckBox {
        text: qsTr("Also set the file's modified date")
        onCheckedChanged: app.dateChange.setFileModified = checked
    }
    CheckBox {
        text: qsTr("Also set the file's created date")
        onCheckedChanged: app.dateChange.setFileCreated = checked
    }
}
