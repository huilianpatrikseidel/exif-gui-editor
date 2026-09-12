import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Lightroom-style horizontal filter bar sitting above the file grid.
Rectangle {
    id: root

    implicitHeight: layout.implicitHeight + theme.spacingS * 2
    color: theme.layerFill
    border.color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.08)
    border.width: 1
    radius: theme.surfaceRadius

    readonly property bool hasActiveFilters: app.filterKinds !== 0 ||
                                            app.filterCamera.length > 0 ||
                                            app.filterName.length > 0 ||
                                            (app.filterFrom.toString() !== "Invalid Date" && !isNaN(app.filterFrom)) ||
                                            (app.filterTo.toString() !== "Invalid Date" && !isNaN(app.filterTo))

    RowLayout {
        id: layout
        anchors {
            left: parent.left
            right: parent.right
            verticalCenter: parent.verticalCenter
            leftMargin: theme.spacingM
            rightMargin: theme.spacingM
        }
        spacing: theme.spacingS

        // --- Kinds filter (Segmented buttons) ---
        RowLayout {
            spacing: 2

            Button {
                text: qsTr("All")
                font.pixelSize: theme.captionSize
                flat: app.filterKinds !== 0
                highlighted: app.filterKinds === 0
                onClicked: app.filterKinds = 0
            }
            Button {
                text: qsTr("Photos")
                font.pixelSize: theme.captionSize
                flat: app.filterKinds !== 1
                highlighted: app.filterKinds === 1
                onClicked: app.filterKinds = 1
            }
            Button {
                text: qsTr("Videos")
                font.pixelSize: theme.captionSize
                flat: app.filterKinds !== 2
                highlighted: app.filterKinds === 2
                onClicked: app.filterKinds = 2
            }
        }

        Rectangle {
            width: 1
            height: 20
            color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.15)
        }

        // --- Camera dropdown ---
        ComboBox {
            id: cameraBox
            implicitWidth: 150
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
            Layout.minimumWidth: 120
            font.pixelSize: theme.captionSize
            placeholderText: qsTr("Search by name…")
            text: app.filterName
            onEditingFinished: app.filterName = text

            ToolButton {
                anchors {
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                    margins: 2
                }
                visible: searchField.text.length > 0
                text: "✕"
                font.pixelSize: 10
                onClicked: {
                    searchField.text = ""
                    app.filterName = ""
                }
            }
        }

        // --- Date Range ---
        Label {
            text: qsTr("From:")
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
        }
        TextField {
            id: fromField
            implicitWidth: 95
            font.pixelSize: theme.captionSize
            placeholderText: qsTr("yyyy-mm-dd")
            text: app.filterFrom.toString() === "Invalid Date" ? "" : Qt.formatDate(app.filterFrom, "yyyy-MM-dd")
            onEditingFinished: {
                if (text.length === 0) app.filterFrom = new Date(NaN)
                else {
                    const d = Date.fromLocaleDateString(Qt.locale(), text, "yyyy-MM-dd")
                    app.filterFrom = isNaN(d) ? new Date(NaN) : d
                }
            }
        }

        Label {
            text: qsTr("To:")
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
        }
        TextField {
            id: toField
            implicitWidth: 95
            font.pixelSize: theme.captionSize
            placeholderText: qsTr("yyyy-mm-dd")
            text: app.filterTo.toString() === "Invalid Date" ? "" : Qt.formatDate(app.filterTo, "yyyy-MM-dd")
            onEditingFinished: {
                if (text.length === 0) app.filterTo = new Date(NaN)
                else {
                    const d = Date.fromLocaleDateString(Qt.locale(), text, "yyyy-MM-dd")
                    app.filterTo = isNaN(d) ? new Date(NaN) : d
                }
            }
        }

        // --- Clear button ---
        Button {
            text: qsTr("Clear")
            font.pixelSize: theme.captionSize
            enabled: root.hasActiveFilters
            opacity: root.hasActiveFilters ? 1.0 : 0.4
            onClicked: {
                app.clearFilters()
                searchField.text = ""
                fromField.text = ""
                toField.text = ""
            }
        }

        // --- Match count / status ---
        Label {
            text: app.filterStatus
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
            visible: app.filterStatus.length > 0
        }
    }
}
