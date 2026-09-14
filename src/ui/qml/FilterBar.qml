import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Lightroom-style horizontal filter bar sitting above the file grid.
Rectangle {
    id: root

    implicitHeight: 44
    clip: true
    color: theme.layerFill
    border.color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.08)
    border.width: 1
    radius: theme.surfaceRadius

    readonly property bool hasDateFilter: root.dateToKey(app.filterFrom) > 0 ||
                                          root.dateToKey(app.filterTo) > 0

    readonly property bool hasActiveFilters: app.filterKinds !== 0 ||
                                            app.filterCamera.length > 0 ||
                                            app.filterName.length > 0 ||
                                            hasDateFilter

    function dateToKey(d) {
        if (!d || isNaN(d) || d.toString() === "Invalid Date") return 0
        return parseInt(Qt.formatDate(d, "yyyyMMdd"), 10)
    }

    function dateYear(d) {
        if (!d || isNaN(d) || d.toString() === "Invalid Date") return new Date().getFullYear()
        return parseInt(Qt.formatDate(d, "yyyy"), 10)
    }

    function dateMonth0(d) {
        if (!d || isNaN(d) || d.toString() === "Invalid Date") return new Date().getMonth()
        return parseInt(Qt.formatDate(d, "M"), 10) - 1
    }

    RowLayout {
        id: layout
        anchors {
            left: parent.left
            right: parent.right
            verticalCenter: parent.verticalCenter
            leftMargin: theme.spacingS
            rightMargin: theme.spacingS
        }
        spacing: theme.spacingS

        // --- Kinds filter (Segmented buttons) ---
        RowLayout {
            spacing: 1

            Button {
                text: qsTr("All")
                font.pixelSize: theme.captionSize
                implicitHeight: 28
                flat: app.filterKinds !== 0
                highlighted: app.filterKinds === 0
                onClicked: app.filterKinds = 0
            }
            Button {
                text: qsTr("Photos")
                font.pixelSize: theme.captionSize
                implicitHeight: 28
                flat: app.filterKinds !== 1
                highlighted: app.filterKinds === 1
                onClicked: app.filterKinds = 1
            }
            Button {
                text: qsTr("Videos")
                font.pixelSize: theme.captionSize
                implicitHeight: 28
                flat: app.filterKinds !== 2
                highlighted: app.filterKinds === 2
                onClicked: app.filterKinds = 2
            }
        }

        Rectangle {
            width: 1
            height: 18
            color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.15)
        }

        // --- Camera dropdown ---
        ComboBox {
            id: cameraBox
            Layout.preferredWidth: 125
            Layout.maximumWidth: 140
            implicitHeight: 28
            font.pixelSize: theme.captionSize
            Accessible.name: qsTr("Camera")
            model: [qsTr("Any camera")].concat(app.camerasPresent)
            currentIndex: {
                const at = app.camerasPresent.indexOf(app.filterCamera)
                return app.filterCamera.length === 0 || at < 0 ? 0 : at + 1
            }
            onActivated: app.filterCamera = currentIndex === 0 ? "" : app.camerasPresent[currentIndex - 1]
        }

        // --- Search text filter ---
        TextField {
            id: searchField
            Layout.fillWidth: true
            Layout.minimumWidth: 80
            implicitHeight: 28
            font.pixelSize: theme.captionSize
            placeholderText: qsTr("Search name…")
            text: app.filterName
            onEditingFinished: app.filterName = text

            ToolButton {
                anchors {
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                    margins: 2
                }
                visible: searchField.text.length > 0
                implicitWidth: 20
                implicitHeight: 20
                contentItem: SvgIcon {
                    width: 10
                    height: 10
                    source: "qrc:/icons/dismiss.svg"
                    color: palette.text
                    opacity: 0.7
                }
                onClicked: {
                    searchField.text = ""
                    app.filterName = ""
                }
            }
        }

        // --- Date Range Filter Popover Button ---
        Button {
            id: dateFilterBtn
            implicitHeight: 28
            highlighted: root.hasDateFilter
            flat: !root.hasDateFilter
            Accessible.name: qsTr("Filter by date")

            property int targetTab: 0

            contentItem: RowLayout {
                spacing: 5
                SvgIcon {
                    width: 14
                    height: 14
                    source: "qrc:/icons/calendar.svg"
                    color: root.hasDateFilter ? theme.textOnAccent : palette.text
                    Layout.alignment: Qt.AlignVCenter
                }
                Label {
                    text: {
                        if (!root.hasDateFilter) return qsTr("Date")
                        const fromValid = root.dateToKey(app.filterFrom) > 0
                        const toValid = root.dateToKey(app.filterTo) > 0
                        const fromStr = fromValid ? Qt.formatDate(app.filterFrom, "yyyy-MM-dd") : ""
                        const toStr = toValid ? Qt.formatDate(app.filterTo, "yyyy-MM-dd") : ""
                        if (fromValid && toValid) return fromStr + " – " + toStr
                        if (fromValid) return "≥ " + fromStr
                        return "≤ " + toStr
                    }
                    font.pixelSize: theme.captionSize
                    font.weight: root.hasDateFilter ? Font.DemiBold : Font.Normal
                    color: root.hasDateFilter ? theme.textOnAccent : palette.text
                    Layout.alignment: Qt.AlignVCenter
                }
                SvgIcon {
                    width: 10
                    height: 10
                    source: "qrc:/icons/chevron_down.svg"
                    opacity: 0.7
                    color: root.hasDateFilter ? theme.textOnAccent : palette.text
                    Layout.alignment: Qt.AlignVCenter
                }
            }

            onClicked: datePopup.opened ? datePopup.close() : datePopup.open()

            Popup {
                id: datePopup
                parent: dateFilterBtn
                y: dateFilterBtn.height + 4
                x: Math.min(0, root.width - width - dateFilterBtn.x)
                width: 320
                topPadding: 16
                bottomPadding: theme.spacingM
                leftPadding: theme.spacingM
                rightPadding: theme.spacingM
                modal: false
                focus: true
                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

                onAboutToShow: {
                    const activeDate = (dateFilterBtn.targetTab === 0) ? app.filterFrom : app.filterTo
                    if (root.dateToKey(activeDate) > 0) {
                        monthGrid.year = root.dateYear(activeDate)
                        monthGrid.month = root.dateMonth0(activeDate)
                    } else {
                        const today = new Date()
                        monthGrid.year = today.getFullYear()
                        monthGrid.month = today.getMonth()
                    }
                }

                background: Item {
                    // Callout Beak (pointer triangle) rendered within background bounds
                    Canvas {
                        id: beak
                        z: 10
                        width: 14
                        height: 8
                        y: 0
                        x: Math.max(16, Math.min(parent.width - 30, -datePopup.x + (dateFilterBtn.width / 2) - 7))

                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            ctx.beginPath()
                            ctx.moveTo(0, height + 1)
                            ctx.lineTo(width / 2, 0)
                            ctx.lineTo(width, height + 1)
                            ctx.closePath()
                            ctx.fillStyle = theme.dark ? "#262626" : "#FFFFFF"
                            ctx.fill()

                            ctx.strokeStyle = Qt.rgba(palette.text.r, palette.text.g, palette.text.b, theme.dark ? 0.22 : 0.12)
                            ctx.lineWidth = 1
                            ctx.beginPath()
                            ctx.moveTo(0, height + 1)
                            ctx.lineTo(width / 2, 0)
                            ctx.lineTo(width, height + 1)
                            ctx.stroke()
                        }
                        Connections {
                            target: theme
                            function onDarkChanged() { beak.requestPaint() }
                        }
                    }

                    // Main popup card surface starting right at beak base
                    Rectangle {
                        anchors.fill: parent
                        anchors.topMargin: 7
                        color: theme.dark ? "#262626" : "#FFFFFF"
                        radius: theme.surfaceRadius
                        border.color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, theme.dark ? 0.22 : 0.12)
                        border.width: 1
                    }
                }

                ColumnLayout {
                    anchors.fill: parent
                    spacing: theme.spacingS

                    Label {
                        text: qsTr("Filter by Date")
                        font.pixelSize: theme.bodySize
                        font.weight: Font.DemiBold
                    }

                    // Tab selector for From vs To (manual tabs kept as requested)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Button {
                            Layout.fillWidth: true
                            implicitHeight: 28
                            highlighted: dateFilterBtn.targetTab === 0
                            flat: dateFilterBtn.targetTab !== 0
                            font.pixelSize: theme.captionSize
                            text: {
                                const has = root.dateToKey(app.filterFrom) > 0
                                return qsTr("From: ") + (has ? Qt.formatDate(app.filterFrom, "yyyy-MM-dd") : qsTr("Any"))
                            }
                            onClicked: {
                                dateFilterBtn.targetTab = 0
                                if (root.dateToKey(app.filterFrom) > 0) {
                                    monthGrid.year = root.dateYear(app.filterFrom)
                                    monthGrid.month = root.dateMonth0(app.filterFrom)
                                }
                            }
                        }

                        Button {
                            Layout.fillWidth: true
                            implicitHeight: 28
                            highlighted: dateFilterBtn.targetTab === 1
                            flat: dateFilterBtn.targetTab !== 1
                            font.pixelSize: theme.captionSize
                            text: {
                                const has = root.dateToKey(app.filterTo) > 0
                                return qsTr("To: ") + (has ? Qt.formatDate(app.filterTo, "yyyy-MM-dd") : qsTr("Any"))
                            }
                            onClicked: {
                                dateFilterBtn.targetTab = 1
                                if (root.dateToKey(app.filterTo) > 0) {
                                    monthGrid.year = root.dateYear(app.filterTo)
                                    monthGrid.month = root.dateMonth0(app.filterTo)
                                }
                            }
                        }
                    }

                    // Quick action links directly below From / To tabs (centered under From and To)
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
                                const today = new Date()
                                const noonToday = new Date(today.getFullYear(), today.getMonth(), today.getDate(), 12, 0, 0)
                                if (dateFilterBtn.targetTab === 0) {
                                    app.filterFrom = noonToday
                                    monthGrid.year = today.getFullYear()
                                    monthGrid.month = today.getMonth()
                                    if (root.dateToKey(app.filterTo) === 0 || root.dateToKey(app.filterTo) < root.dateToKey(noonToday)) {
                                        dateFilterBtn.targetTab = 1
                                    }
                                } else {
                                    if (root.dateToKey(app.filterFrom) > 0 && root.dateToKey(noonToday) < root.dateToKey(app.filterFrom)) {
                                        app.filterFrom = noonToday
                                    } else {
                                        app.filterTo = noonToday
                                    }
                                    monthGrid.year = today.getFullYear()
                                    monthGrid.month = today.getMonth()
                                }
                            }
                        }

                        Button {
                            Layout.fillWidth: true
                            implicitHeight: 26
                            text: qsTr("Clear")
                            flat: true
                            font.pixelSize: theme.captionSize
                            enabled: root.hasDateFilter
                            onClicked: {
                                app.filterFrom = new Date(NaN)
                                app.filterTo = new Date(NaN)
                            }
                        }
                    }

                    // Month navigation row (< Month Year >)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        ToolButton {
                            implicitWidth: 28
                            implicitHeight: 28
                            contentItem: SvgIcon {
                                width: 12
                                height: 12
                                source: "qrc:/icons/chevron_left.svg"
                                color: palette.text
                            }
                            onClicked: {
                                if (monthGrid.month === 0) {
                                    monthGrid.year -= 1
                                    monthGrid.month = 11
                                } else {
                                    monthGrid.month -= 1
                                }
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: monthGrid.title
                            font.pixelSize: theme.bodySize
                            font.weight: Font.DemiBold
                        }

                        ToolButton {
                            implicitWidth: 28
                            implicitHeight: 28
                            contentItem: SvgIcon {
                                width: 12
                                height: 12
                                source: "qrc:/icons/chevron_right.svg"
                                color: palette.text
                            }
                            onClicked: {
                                if (monthGrid.month === 11) {
                                    monthGrid.year += 1
                                    monthGrid.month = 0
                                } else {
                                    monthGrid.month += 1
                                }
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
                        id: monthGrid
                        Layout.fillWidth: true
                        locale: Qt.locale()
                        spacing: 0

                        readonly property int currentFromKey: root.dateToKey(app.filterFrom)
                        readonly property int currentToKey: root.dateToKey(app.filterTo)

                        delegate: Item {
                            id: dayCell
                            required property var date
                            required property var model
                            implicitWidth: 38
                            implicitHeight: 30

                            readonly property int cellKey: model.year * 10000 + (model.month + 1) * 100 + model.day
                            readonly property bool hasFrom: monthGrid.currentFromKey > 0
                            readonly property bool hasTo: monthGrid.currentToKey > 0
                            readonly property bool isFrom: hasFrom && cellKey === monthGrid.currentFromKey
                            readonly property bool isTo: hasTo && cellKey === monthGrid.currentToKey
                            readonly property bool inRange: hasFrom && hasTo &&
                                                            monthGrid.currentToKey >= monthGrid.currentFromKey &&
                                                            cellKey > monthGrid.currentFromKey &&
                                                            cellKey < monthGrid.currentToKey
                            readonly property bool isEndpoint: isFrom || isTo
                            readonly property bool hasValidRange: hasFrom && hasTo && monthGrid.currentToKey > monthGrid.currentFromKey

                            // Continuous range connection strip
                            Rectangle {
                                z: 1
                                visible: inRange || (isFrom && hasValidRange) || (isTo && hasValidRange)
                                anchors.verticalCenter: parent.verticalCenter
                                height: 28
                                anchors.left: isFrom ? parent.horizontalCenter : parent.left
                                anchors.right: isTo ? parent.horizontalCenter : parent.right
                                color: Qt.rgba(palette.highlight.r, palette.highlight.g, palette.highlight.b, theme.dark ? 0.28 : 0.16)
                            }

                            // Day circle badge
                            Rectangle {
                                id: dayBadge
                                z: 2
                                anchors.centerIn: parent
                                width: 28
                                height: 28
                                radius: 14

                                color: dayCell.isEndpoint ? palette.highlight
                                     : calHover.hovered ? Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.08)
                                     : "transparent"

                                border.width: (!dayCell.isEndpoint && model.today) ? 1 : 0
                                border.color: palette.highlight

                                Label {
                                    anchors.centerIn: parent
                                    text: model.day
                                    font.pixelSize: theme.captionSize
                                    font.weight: dayCell.isEndpoint ? Font.DemiBold : (model.today ? Font.Medium : Font.Normal)
                                    color: dayCell.isEndpoint ? theme.textOnAccent
                                         : model.today ? palette.highlight
                                         : palette.text
                                    opacity: model.month === monthGrid.month ? 1.0 : 0.35
                                }
                            }

                            HoverHandler { id: calHover }

                            TapHandler {
                                onTapped: {
                                    const picked = new Date(model.year, model.month, model.day, 12, 0, 0)
                                    if (model.month !== monthGrid.month) {
                                        monthGrid.year = model.year
                                        monthGrid.month = model.month
                                    }
                                    if (dateFilterBtn.targetTab === 0) {
                                        app.filterFrom = picked
                                        if (monthGrid.currentToKey === 0 || monthGrid.currentToKey < dayCell.cellKey) {
                                            dateFilterBtn.targetTab = 1
                                        }
                                    } else {
                                        if (monthGrid.currentFromKey > 0 && dayCell.cellKey < monthGrid.currentFromKey) {
                                            app.filterFrom = picked
                                        } else {
                                            app.filterTo = picked
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Bottom footer: ONLY the Done button (as requested)
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: theme.spacingXS

                        Button {
                            Layout.fillWidth: true
                            implicitHeight: 30
                            text: qsTr("Done")
                            highlighted: true
                            font.pixelSize: theme.captionSize
                            font.weight: Font.DemiBold
                            onClicked: datePopup.close()
                        }
                    }
                }
            }
        }

        // --- Clear button ---
        Button {
            id: clearButton
            text: qsTr("Clear")
            font.pixelSize: theme.captionSize
            implicitHeight: 28
            enabled: root.hasActiveFilters
            opacity: root.hasActiveFilters ? 1.0 : 0.4
            onClicked: {
                app.clearFilters()
                searchField.text = ""
            }
        }
    }
}
