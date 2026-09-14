import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ".."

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
        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            TextField {
                id: dateField
                Layout.fillWidth: true
                placeholderText: "dd/MM/yyyy"
                text: Qt.formatDate(app.dateChange.date, "dd/MM/yyyy")
                // Parsed rather than bound so a half-typed date never reaches the
                // planner and blanks the whole preview mid-keystroke.
                onEditingFinished: {
                    const parsed = Date.fromLocaleDateString(Qt.locale(), text, "dd/MM/yyyy")
                    if (!isNaN(parsed.getTime())) app.dateChange.date = parsed
                }

                Connections {
                    target: app.dateChange
                    function onDateChanged() {
                        if (!dateField.activeFocus) {
                            dateField.text = Qt.formatDate(app.dateChange.date, "dd/MM/yyyy")
                        }
                    }
                }
            }

            Button {
                id: calBtn
                implicitWidth: 32
                implicitHeight: 32
                flat: true
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Select from calendar")
                contentItem: SvgIcon {
                    width: 16
                    height: 16
                    source: "qrc:/icons/calendar.svg"
                    color: palette.text
                    Layout.alignment: Qt.AlignVCenter
                }
                onClicked: calPopup.opened ? calPopup.close() : calPopup.open()

                Popup {
                    id: calPopup
                    y: calBtn.height + 4
                    x: Math.min(0, root.width - width - calBtn.x)
                    width: 290
                    padding: theme.spacingM
                    modal: false
                    focus: true
                    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

                    background: Rectangle {
                        color: theme.dark ? "#262626" : "#FFFFFF"
                        radius: theme.surfaceRadius
                        border.color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, theme.dark ? 0.22 : 0.12)
                        border.width: 1
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: theme.spacingS

                        // Month Navigation (< MMMM yyyy >)
                        RowLayout {
                            Layout.fillWidth: true
                            ToolButton {
                                implicitWidth: 28; implicitHeight: 28
                                contentItem: SvgIcon { width: 12; height: 12; source: "qrc:/icons/chevron_left.svg"; color: palette.text }
                                onClicked: {
                                    if (secMonthGrid.month === 0) { secMonthGrid.year -= 1; secMonthGrid.month = 11 }
                                    else secMonthGrid.month -= 1
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: secMonthGrid.title
                                font.pixelSize: theme.bodySize
                                font.weight: Font.DemiBold
                            }
                            ToolButton {
                                implicitWidth: 28; implicitHeight: 28
                                contentItem: SvgIcon { width: 12; height: 12; source: "qrc:/icons/chevron_right.svg"; color: palette.text }
                                onClicked: {
                                    if (secMonthGrid.month === 11) { secMonthGrid.year += 1; secMonthGrid.month = 0 }
                                    else secMonthGrid.month += 1
                                }
                            }
                        }

                        DayOfWeekRow {
                            Layout.fillWidth: true
                            locale: Qt.locale()
                            font.pixelSize: 10
                            opacity: theme.textSecondaryOpacity
                        }

                        MonthGrid {
                            id: secMonthGrid
                            Layout.fillWidth: true
                            locale: Qt.locale()
                            spacing: 0

                            year: {
                                const d = app.dateChange.date
                                return (d && !isNaN(d.getTime())) ? d.getFullYear() : new Date().getFullYear()
                            }
                            month: {
                                const d = app.dateChange.date
                                return (d && !isNaN(d.getTime())) ? d.getMonth() : new Date().getMonth()
                            }

                            delegate: Item {
                                id: dayItem
                                required property var date
                                required property var model
                                implicitWidth: 36
                                implicitHeight: 30

                                readonly property bool isSelected: {
                                    const cur = app.dateChange.date
                                    if (!cur || isNaN(cur.getTime())) return false
                                    return model.year === cur.getFullYear() &&
                                           model.month === cur.getMonth() &&
                                           model.day === cur.getDate()
                                }
                                readonly property bool isCurrentMonth: model.month === secMonthGrid.month

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 28; height: 28
                                    radius: 14
                                    color: dayItem.isSelected ? palette.highlight :
                                           dayMouse.containsMouse ? Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.1) : "transparent"
                                }

                                Label {
                                    anchors.centerIn: parent
                                    text: model.day
                                    font.pixelSize: theme.captionSize
                                    font.weight: dayItem.isSelected ? Font.DemiBold : Font.Normal
                                    color: dayItem.isSelected ? theme.textOnAccent :
                                           dayItem.isCurrentMonth ? palette.text :
                                           Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.3)
                                }

                                MouseArea {
                                    id: dayMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        const chosen = new Date(model.year, model.month, model.day, 12, 0, 0)
                                        app.dateChange.date = chosen
                                        dateField.text = Qt.formatDate(chosen, "dd/MM/yyyy")
                                        calPopup.close()
                                    }
                                }
                            }
                        }

                        // Quick buttons: Today, Close
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Button {
                                Layout.fillWidth: true
                                implicitHeight: 26
                                text: qsTr("Today")
                                flat: true
                                font.pixelSize: theme.captionSize
                                onClicked: {
                                    const now = new Date()
                                    const today = new Date(now.getFullYear(), now.getMonth(), now.getDate(), 12, 0, 0)
                                    app.dateChange.date = today
                                    dateField.text = Qt.formatDate(today, "dd/MM/yyyy")
                                    secMonthGrid.year = today.getFullYear()
                                    secMonthGrid.month = today.getMonth()
                                    calPopup.close()
                                }
                            }
                            Button {
                                Layout.fillWidth: true
                                implicitHeight: 26
                                text: qsTr("Close")
                                flat: true
                                font.pixelSize: theme.captionSize
                                onClicked: calPopup.close()
                            }
                        }
                    }
                }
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
